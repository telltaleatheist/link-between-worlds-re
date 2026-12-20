#!/usr/bin/env python3
"""REA as the dossier's decompiler: one long-lived REA session over code.bin, asked by address (docs/reference-tools.md).

    python3 tools/rea_session.py serve [--mem-gb 5] [--idle-min 30]   # start it, in its own terminal or in the background
    python3 tools/rea_session.py decompile 0040DB4C                   # the pseudocode, on stdout
    python3 tools/rea_session.py xrefs 0040DB4C                       # the addresses that refer to it, one a line
    python3 tools/rea_session.py callers|callees 0040DB4C
    python3 tools/rea_session.py footprint 0040DB4C                   # what it reads, writes, calls and returns, as JSON
    python3 tools/rea_session.py stop

REA (rea.tools, a separate install) opens code.bin as a raw ARM image at 0x100000, the way analysis-output's Ghidra import
does, and Ghidra analyses it once: about three minutes and 2 GB on first use, after which each question takes well under a
second. A one-shot `rea decompile` would pay the three minutes every time (its snapshots keep answers, not Ghidra's
database), hence the session. The function starts of docs/port-inventory.tsv are given to Ghidra as seeds; without them
it finds about 15,500 of the 26,000 (nothing reaches a function that only a table points at).

Read-only: code.bin is read by REA, nothing is written beside it, and nothing from it is kept once the session ends.
The server runs under a memory cap counted over its whole process tree (REA starts Ghidra's JVM in a process group of its
own, which `ps -g` does not see), and stops by itself after --idle-min minutes without a question.

Settings: ALBW_REA, the command that starts REA (default `rea`); ALBW_CODE_BIN; ALBW_REA_SOCKET, where the session
listens (default: albw-rea-<uid>.sock in the temp folder; under 104 bytes). Ghidra's own settings (GHIDRA_INSTALL_DIR, JAVA_HOME,
GHIDRA_HEADLESS_MAXMEM, REA_GHIDRA_STARTUP_TIMEOUT_MS) are REA's, passed through. Exit codes of the client: 0 answered,
1 REA refused the question (the reason on stderr), 3 no session running.

Setup: REA 7.2 (npm's rea-agents) on Node 24.22.1 or newer, Ghidra 12.2 (the official zip has no macOS decompiler; REA's
installation guide builds it from the zip's source) and a JDK 25 (macOS's /usr/bin/java is only a stub). xrefs asks for
detail=complete, which REA 6.7 refuses. serve reads where they are from tools/rea.local.toml (keys and format in
tools/rea.example.toml; the file is not committed): this checkout's, else the main checkout's, so every worktree of a
machine shares one, or the file ALBW_REA_CONFIG names. A setting already in the environment wins over the file's
(rea -> ALBW_REA, code_bin -> ALBW_CODE_BIN, ghidra_install_dir -> GHIDRA_INSTALL_DIR, java_home -> JAVA_HOME,
node_bin -> ALBW_REA_NODE_BIN, put first on REA's PATH). `rea doctor --provider ghidra` checks them; when REA will not
open code.bin, serve runs it and prints what it found missing.
"""
import argparse
import json
import os
import re
import select
import shlex
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BASE = 0x100000
MAX_REPLY = 64 << 20   # one REA reply or one client reply; larger is refused rather than buffered without end
MAX_REQUEST = 4096
SOCKET_PATH_LIMIT = 104   # macOS's sockaddr_un holds 104 bytes with the ending 0 (Linux's 108): one limit on every host
OPS = {"decompile": "procedure_pseudo_code", "callers": "procedure_callers", "callees": "procedure_callees", "xrefs": "xrefs",
       "footprint": "analyze_function"}


CONFIG_KEYS = {"rea": "ALBW_REA", "code_bin": "ALBW_CODE_BIN", "ghidra_install_dir": "GHIDRA_INSTALL_DIR",
               "java_home": "JAVA_HOME", "node_bin": "ALBW_REA_NODE_BIN"}


def main_checkout():
    """The repository's main checkout (where a worktree's .git points), or this one when git cannot say."""
    try:
        r = subprocess.run(["git", "-C", REPO, "rev-parse", "--path-format=absolute", "--git-common-dir"],
                           capture_output=True, text=True, timeout=30)
    except (OSError, subprocess.TimeoutExpired):
        return REPO
    common = r.stdout.strip()
    return os.path.dirname(common) if r.returncode == 0 and common else REPO


def config_path(environ):
    if environ.get("ALBW_REA_CONFIG"):
        return environ["ALBW_REA_CONFIG"]
    for root in (REPO, main_checkout()):
        path = os.path.join(root, "tools", "rea.local.toml")
        if os.path.isfile(path):
            return path
    return None


def read_config(path):
    """The settings file: TOML's `key = "value"` lines and # comments only, so any Python 3 reads it (tomllib is 3.11's)."""
    conf = {}
    with open(path, encoding="utf-8") as f:
        for n, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            m = re.fullmatch(r'([A-Za-z_][A-Za-z0-9_]*)\s*=\s*"([^"\\]*)"\s*(#.*)?', line)
            if not m or m.group(1) in conf:
                raise ValueError("line %d: expected key = \"value\" once per key: %s" % (n, line))
            conf[m.group(1)] = m.group(2)
    return conf


def settings(environ):
    """(the environment serve gives REA, the config file read or None): the file's settings under those set already."""
    env = dict(environ)
    path = config_path(environ)
    if path is None:
        return env, None
    try:
        conf = read_config(path)
    except (OSError, ValueError) as e:
        sys.exit("%s: %s" % (path, e))
    unknown = sorted(set(conf) - set(CONFIG_KEYS))
    if unknown:
        sys.exit("%s: unknown setting %s (known: %s)" % (path, ", ".join(unknown), ", ".join(CONFIG_KEYS)))
    for key, var in CONFIG_KEYS.items():
        if key in conf and not env.get(var):
            env[var] = os.path.expanduser(str(conf[key]))
    if env.get("ALBW_REA_NODE_BIN"):
        env["PATH"] = env["ALBW_REA_NODE_BIN"] + os.pathsep + env.get("PATH", "")
    return env, path


def socket_path():
    return os.environ.get("ALBW_REA_SOCKET") or os.path.join(tempfile.gettempdir(), "albw-rea-%d.sock" % os.getuid())


def norm(addr):
    """'40db4c', '0x0040DB4C' -> '0x40db4c' (REA's address form)."""
    a = addr.strip().lower()
    a = a[2:] if a.startswith("0x") else a
    if not a or len(a) > 8 or any(ch not in "0123456789abcdef" for ch in a):
        raise ValueError("not an address: %r" % addr)
    return "0x%x" % int(a, 16)


def seed_lines(inventory):
    """REA_GHIDRA_SEED_FILE lines, one function start per ARM inventory row (Thumb and padding rows left out)."""
    out = ["# function starts from docs/port-inventory.tsv"]
    cols = None
    for line in open(inventory, encoding="utf-8"):
        if not line.strip() or line.startswith("#"):
            continue
        f = line.rstrip("\n").split("\t")
        if cols is None:
            cols = f
            continue
        kind = f[cols.index("kind")] if "kind" in cols and len(f) > cols.index("kind") else ""
        if kind in ("", "veneer"):   # a Thumb start or padding seeded as ARM would be decoded wrongly
            out.append("%s\tfunction" % norm(f[0]))
    return out


def tree_rss_kb(root):
    """Resident size of root and every descendant (by parent pid, so other process groups count), and their pids."""
    ps = subprocess.run(["ps", "-axo", "pid=,ppid=,rss="], capture_output=True, text=True).stdout
    kids, rss = {}, {}
    for line in ps.splitlines():
        f = line.split()
        if len(f) == 3 and all(x.isdigit() for x in f):
            pid, ppid, kb = map(int, f)
            kids.setdefault(ppid, []).append(pid)
            rss[pid] = kb
    seen, todo = set(), [root]
    while todo:
        p = todo.pop()
        if p not in seen:
            seen.add(p)
            todo.extend(kids.get(p, []))
    return sum(rss.get(p, 0) for p in seen), seen


class Rea:
    """One REA MCP server over stdio: requests answered in order, one at a time."""

    def __init__(self, cmd, env):
        self.p = subprocess.Popen(cmd + ["--mcp"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, env=env)
        self.buf, self.nid = b"", 0
        try:
            self.call("initialize", {"protocolVersion": "2025-06-18", "capabilities": {}, "clientInfo": {"name": "albw-ref", "version": "1"}})
        except BaseException:
            self.p.kill()
            self.p.wait()
            raise
        self._send({"jsonrpc": "2.0", "method": "notifications/initialized"})

    def _send(self, msg):
        self.p.stdin.write((json.dumps(msg) + "\n").encode())
        self.p.stdin.flush()

    def call(self, method, params, secs=1800):
        self.nid += 1
        want = self.nid
        self._send({"jsonrpc": "2.0", "id": want, "method": method, "params": params})
        end = time.time() + secs
        while True:
            while b"\n" in self.buf:
                line, self.buf = self.buf.split(b"\n", 1)
                if line.strip():
                    m = json.loads(line)
                    if m.get("id") == want:
                        return m
            left = end - time.time()
            if left <= 0:
                raise TimeoutError("REA gave no answer in %d s" % secs)
            if select.select([self.p.stdout], [], [], min(left, 5))[0]:
                chunk = os.read(self.p.stdout.fileno(), 1 << 20)
                if not chunk:
                    raise EOFError("REA exited")
                self.buf += chunk
                if len(self.buf) > MAX_REPLY:
                    raise MemoryError("a reply from REA over %d bytes" % MAX_REPLY)

    def tool(self, name, args):
        """(value, None) or (None, reason): the tool's normalized result, or why REA refused."""
        m = self.call("tools/call", {"name": name, "arguments": args})
        if "error" in m:
            return None, m["error"].get("message", "REA error")
        res = m.get("result") or {}
        text = "".join(c.get("text", "") for c in res.get("content", []))
        if res.get("isError"):
            return None, refusal(text)
        sc = res.get("structuredContent")
        if sc is None:
            sc = json.loads(text)
        return sc.get("normalized_result"), None

    def close(self):
        try:
            self.p.stdin.close()
            self.p.wait(60)
        except (OSError, subprocess.TimeoutExpired):
            self.p.kill()


def refusal(text):
    """REA's reason in one line. When no function holds the address, REA retries it as a file offset and names that
    address instead (0x4eca48 -> 'file offset maps to 0x5eca48'); that is said plainly here."""
    try:
        err = json.loads(text)["error"]
        msgs = [i.get("message", "") for i in err.get("details", {}).get("issues", [])] or [err.get("message", "")]
    except (ValueError, KeyError, TypeError):
        return text.strip()[:300]
    m = msgs[0]
    if "no procedure starts at or contains" in m or m.startswith("No procedure exists at"):
        return "no function at this address in REA's analysis (not a seeded start, and nothing in Ghidra's analysis reaches it)"
    return m[:300]


def doctor(cmd, env):
    """What `rea doctor --provider ghidra` finds missing, a line each with its fix; empty when it finds nothing or cannot run."""
    try:
        r = subprocess.run(cmd + ["doctor", "--provider", "ghidra", "--format", "json"], env=env, stdin=subprocess.DEVNULL,
                           capture_output=True, timeout=120)
        d = json.loads(r.stdout[:MAX_REPLY])
    except (OSError, ValueError, subprocess.TimeoutExpired):
        return ""
    bad = [c for c in d.get("scope_checks", []) + d.get("informational_checks", [])
           if c.get("ok") is False and (c.get("name") == "node" or str(c.get("name", "")).startswith("ghidra"))]
    return "".join("\n  %s: %s\n    fix: %s" % (c["name"], c.get("detail", ""), c.get("remediation", "")) for c in bad)


def footprint(rea, addr):
    """REA's footprint view of the function (our REA build, tools/rea.example.toml): analyze_function keeps its dossier as
    evidence, and the view reads that evidence back as one item, its coverage first."""
    dossier, why = rea.tool("analyze_function", {"procedure": addr})
    if why:
        return {"ok": False, "error": why}
    view, why = rea.tool("inspect_analysis_view", {
        "source": {"kind": "retained-evidence", "evidence_id": (dossier or {}).get("parent_evidence_id", "")},
        "view": {"kind": "native", "facet": "footprint", "offset": 0, "limit": 1}})
    if why:
        return {"ok": False, "error": why if "footprint" not in why else "%s (the footprint needs our REA build: rea in tools/rea.local.toml)" % why}
    return {"ok": True, "text": json.dumps((view or {}).get("item")) + "\n"}


def answer(rea, op, addr):
    if op == "footprint":
        return footprint(rea, addr)
    value, why = rea.tool(OPS[op], {"procedure": addr} if op != "xrefs" else {"address": addr, "detail": "complete"})
    if why:
        return {"ok": False, "error": why}
    if op == "decompile":
        return {"ok": True, "text": value or ""}
    return {"ok": True, "text": "".join("%s\n" % a for a in value or [])}


def serve(a):
    env, conf = settings(os.environ)
    code_bin = os.path.abspath(env.get("ALBW_CODE_BIN") or os.path.join(REPO, "code.bin"))
    if not os.path.isfile(code_bin):
        sys.exit("no code.bin at %s: set code_bin in tools/rea.local.toml, or ALBW_CODE_BIN" % code_bin)
    path = socket_path()
    if len(os.fsencode(path)) >= SOCKET_PATH_LIMIT:   # before REA starts: bind would refuse it after the whole analysis
        sys.exit("the session's socket path is %d bytes long, and a socket's must be under %d: set ALBW_REA_SOCKET to a "
                 "shorter one (%s)" % (len(os.fsencode(path)), SOCKET_PATH_LIMIT, path))
    if os.path.exists(path):
        try:
            client({"op": "ping"}, quiet=True)
            sys.exit("a session is already running at %s" % path)
        except ConnectionError:
            os.unlink(path)   # left by a session that died
    work = tempfile.mkdtemp(prefix="albw-rea-")
    seeds = os.path.join(work, "seeds.tsv")
    with open(seeds, "w") as f:
        f.write("\n".join(seed_lines(os.path.join(REPO, "docs", "port-inventory.tsv"))) + "\n")
    env["REA_GHIDRA_SEED_FILE"] = seeds
    env.setdefault("REA_GHIDRA_STARTUP_TIMEOUT_MS", "1800000")
    cmd = shlex.split(env.get("ALBW_REA", "rea"))

    def tidy():   # what serve made: the socket and the seed folder
        for f in (path, seeds):
            if os.path.exists(f):
                os.unlink(f)
        if os.path.isdir(work):
            os.rmdir(work)

    try:
        rea = Rea(cmd, env)
    except FileNotFoundError:
        tidy()
        sys.exit("REA not found (%s): set rea (and node_bin) in tools/rea.local.toml, or ALBW_REA to rea's "
                 "full path" % cmd[0])
    except BaseException:
        tidy()
        raise
    over = threading.Event()

    def watch():   # the cap: polled twice a second over the whole tree; past it, everything REA started is killed
        while not over.is_set():
            kb, pids = tree_rss_kb(rea.p.pid)
            if kb > a.mem_gb * 1048576:
                sys.stderr.write("rea_session: %.2f GB is over the %.1f GB cap; stopping\n" % (kb / 1048576, a.mem_gb))
                for q in pids:
                    try:
                        os.kill(q, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                tidy()
                os._exit(125)
            over.wait(0.5)

    threading.Thread(target=watch, daemon=True).start()
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    try:
        t0 = time.time()
        opened, why = rea.tool("open_binary", {"path": code_bin, "format": "raw-binary", "architecture": "arm",
                                               "entry_point": "0x%x" % BASE, "provider_id": "ghidra"})
        if why:
            sys.exit("REA would not open code.bin: %s%s" % (why, doctor(cmd, env)))
        # The first question waits for Ghidra's analysis; asked here, so no client waits for it.
        rea.tool("list_segments", {})
        sys.stderr.write("rea_session: ready in %.0f s, listening at %s (settings: %s)\n" % (time.time() - t0, path, conf or "environment"))
        old = os.umask(0o177)
        srv.bind(path)
        os.umask(old)
        srv.listen(4)
        srv.settimeout(60)
        last = time.time()
        while time.time() - last < a.idle_min * 60:
            try:
                conn, _ = srv.accept()
            except socket.timeout:
                continue
            last = time.time()
            with conn:
                conn.settimeout(30)
                req = b""
                while b"\n" not in req and len(req) < MAX_REQUEST:
                    chunk = conn.recv(MAX_REQUEST)
                    if not chunk:
                        break
                    req += chunk
                try:
                    q = json.loads(req.split(b"\n")[0])
                    if q.get("op") == "ping":
                        rep = {"ok": True, "text": ""}
                    elif q.get("op") == "stop":
                        conn.sendall(b'{"ok": true, "text": ""}\n')
                        break
                    elif q.get("op") in OPS:
                        rep = answer(rea, q["op"], norm(q.get("addr", "")))
                    else:
                        rep = {"ok": False, "error": "unknown question %r" % q.get("op")}
                except (ValueError, TypeError) as e:
                    rep = {"ok": False, "error": str(e)}
                conn.sendall((json.dumps(rep) + "\n").encode())
    finally:
        over.set()
        srv.close()
        rea.close()
        tidy()


def client(req, quiet=False):
    s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    s.settimeout(120)
    try:
        s.connect(socket_path())
    except (FileNotFoundError, ConnectionRefusedError) as e:
        raise ConnectionError("no REA session at %s: start one with `python3 tools/rea_session.py serve`" % socket_path()) from e
    with s:
        s.sendall((json.dumps(req) + "\n").encode())
        buf = b""
        while not buf.endswith(b"\n"):
            chunk = s.recv(1 << 20)
            if not chunk:
                break
            buf += chunk
            if len(buf) > MAX_REPLY:
                raise ConnectionError("reply over %d bytes" % MAX_REPLY)
    return json.loads(buf)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("op", choices=["serve", "stop"] + sorted(OPS))
    ap.add_argument("address", nargs="?")
    ap.add_argument("--mem-gb", type=float, default=5.0, help="memory cap over REA and Ghidra together (serve)")
    ap.add_argument("--idle-min", type=float, default=30.0, help="stop after this many minutes without a question (serve)")
    a = ap.parse_args(argv)
    if a.op == "serve":
        serve(a)
        return 0
    if a.op != "stop" and not a.address:
        ap.error("%s needs an address" % a.op)
    try:
        rep = client({"op": a.op, "addr": a.address or ""})
    except ConnectionError as e:
        sys.stderr.write("%s\n" % e)
        return 3
    if not rep.get("ok"):
        sys.stderr.write("%s\n" % rep.get("error"))
        return 1
    sys.stdout.write(rep["text"])
    return 0


if __name__ == "__main__":
    sys.exit(main())
