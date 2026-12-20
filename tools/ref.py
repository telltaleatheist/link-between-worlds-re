#!/usr/bin/env python3
"""The dossier: everything we know about one function, in one place (docs/reference-tools.md).

    python3 tools/ref.py 00394E74 [--json] [--source] [--disasm] [--decompile] [--xrefs] [--footprint]

Read-only. It joins the tables of this repository (docs/port-inventory.tsv, docs/ported.tsv, shared/*.tsv), upstream's tree (extern/albw-decomp-ai,
tools/upstream_root.py) and the Ghidra export's call graph (analysis-output/edges.txt, ALBW_ANALYSIS names its folder). It gathers and shows
evidence and never writes code for the game (#837). Addresses and file names only: no game bytes are kept; --disasm reads the player's own code.bin
(ALBW_CODE_BIN) at the moment it is asked and prints to the screen.

The decompile, --xrefs and --footprint come from REA's session (tools/rea_session.py serve, started once) when one is running. ALBW_REF_DECOMPILE, a command
with {addr} in it, names another back end for the decompile instead. With neither, the dossier says so and --disasm is the fallback.
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import rea_session  # noqa: E402
import upstream_root  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ADDR = re.compile(r"^[0-9A-Fa-f]{1,8}$")


def norm(addr):
    """'394e74', '0x00394E74' -> '00394E74'."""
    a = addr.strip().lower()
    if a.startswith("0x"):
        a = a[2:]
    if not ADDR.match(a):
        raise ValueError("not a function address: %r" % addr)
    return a.upper().rjust(8, "0")


def read_tsv(path):
    """The rows of a tsv as dicts, skipping '#' lines; [] when the file is not there."""
    if not os.path.isfile(path):
        return []
    rows, cols = [], None
    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.rstrip("\n")
        if not line or line.startswith("#"):
            continue
        f = line.split("\t")
        if cols is None:
            cols = f
            continue
        rows.append(dict(zip(cols, f + [""] * (len(cols) - len(f)))))
    return rows


def vtable_groups(slots):
    """Consecutive slots (4 bytes apart) are one table: [[(slot, function), ...], ...] from sorted (slot, function) pairs."""
    groups, cur = [], []
    for slot, fn in sorted(slots):
        if cur and slot - cur[-1][0] > 4:
            groups.append(cur)
            cur = []
        cur.append((slot, fn))
    if cur:
        groups.append(cur)
    return groups


class Data:
    """The tables, loaded when first asked for. Every folder can be given, so the tests run on made-up ones."""

    def __init__(self, repo=None, upstream=None, analysis=None, code_bin=None):
        self.repo = repo or REPO
        self.upstream = upstream or upstream_root.UPSTREAM
        self.analysis = analysis or os.environ.get("ALBW_ANALYSIS") or os.path.join(self.repo, "analysis-output")
        self.code_bin = code_bin or os.environ.get("ALBW_CODE_BIN") or os.path.join(self.repo, "code.bin")
        self._c = {}

    def _cached(self, key, make):
        if key not in self._c:
            self._c[key] = make()
        return self._c[key]

    def table(self, rel, key="address"):
        return self._cached(rel, lambda: {r[key]: r for r in read_tsv(os.path.join(self.repo, rel)) if r.get(key)})

    @property
    def inventory(self):
        return self.table("docs/port-inventory.tsv")

    @property
    def ported(self):
        return self.table("docs/ported.tsv")

    @property
    def arith(self):
        return self.table("shared/arith_patterns.tsv")

    @property
    def hand_ported(self):
        return self.table("shared/hand_ported.tsv")

    @property
    def linked(self):
        return self.table("shared/upstream_linked.tsv")

    @property
    def excluded(self):
        return self.table("shared/upstream_excluded.tsv")

    @property
    def globals_table(self):
        return self.table("shared/game_globals.tsv")

    @property
    def global_users(self):
        return self.table("shared/global_users.tsv")

    @property
    def blockers(self):
        return self.table("shared/blocker_notes.tsv")

    def edges(self):
        """(callers, callees, data_refs_to, slots): from edges.txt, 'a b C|D' between functions and '@slot function V' for a pointer in data."""
        def load():
            callers, callees = collections.defaultdict(set), collections.defaultdict(set)
            data_to, slots = collections.defaultdict(set), []
            path = os.path.join(self.analysis, "edges.txt")
            if os.path.isfile(path):
                for line in open(path):
                    p = line.split()
                    if len(p) != 3:
                        continue
                    a, b, k = p
                    if a.startswith("@"):
                        slots.append((int(a[1:], 16), b.upper()))
                    elif k == "C":
                        callees[a.upper()].add(b.upper())
                        callers[b.upper()].add(a.upper())
                    elif k == "D":
                        data_to[b.upper()].add(a.upper())
            return callers, callees, data_to, sorted(slots)
        return self._cached("edges", load)

    @property
    def tables(self):
        """The vtables: [[(slot, function), ...]]."""
        return self._cached("tables", lambda: vtable_groups(self.edges()[3]))

    def glitches(self):
        path = os.path.join(self.repo, "docs", "glitches.md")
        return open(path, encoding="utf-8").read().splitlines() if os.path.isfile(path) else []


def status_of(data, addr):
    """ported (a full row), replaced (a replacement row: our platform code does its job), else upstream's status."""
    r = data.inventory.get(addr)
    if not r:
        return "not in the inventory"
    p = data.ported.get(addr)
    if p and p["status"] == "replacement":
        return "replaced"
    if r["ported_where"]:
        return "ported"
    return r["upstream_status"] or "unknown"


def neighbor(data, addr):
    r = data.inventory.get(addr, {})
    return {"address": addr, "status": status_of(data, addr), "subsystem": r.get("subsystem", ""), "size": int(r["size"]) if r.get("size") else None}


def dossier(data, addr, with_source=False):
    """Everything the tables hold about the function at addr, as a dict."""
    addr = norm(addr)
    out = {"address": addr}
    inv = data.inventory.get(addr)
    out["inventory"] = dict(inv) if inv else None
    out["pointer_class"] = inv["pointer_class"] if inv else ""
    a = data.arith.get(addr)
    out["arith"] = {k: v for k, v in a.items() if k != "address"} if a else None
    blocked = []
    if a and a.get("blocked_by") not in (None, "", "-", "0"):
        blocked.append(a["blocked_by"])
    if addr in data.blockers:
        blocked.append(data.blockers[addr]["note"])
    out["blocked_by"] = blocked
    p = data.ported.get(addr)
    out["ported"] = {k: p[k] for k in ("status", "ported_where", "story", "note", "reaching_tests")} if p else None
    h = data.hand_ported.get(addr)
    out["hand_ported"] = dict(h) if h else None
    src = (inv or {}).get("upstream_source", "") or (a or {}).get("source", "")
    out["upstream"] = None
    if src:
        path = os.path.join(data.upstream, src)
        out["upstream"] = {"source": src, "present": os.path.isfile(path)}
        if with_source and os.path.isfile(path):
            out["upstream"]["text"] = open(path, encoding="utf-8", errors="replace").read()
    if addr in data.excluded:
        out["excluded_from_linking"] = dict(data.excluded[addr])
    callers, callees, data_to, _ = data.edges()
    out["callers"] = [neighbor(data, c) for c in sorted(callers.get(addr, ()))]
    # A function that runs on into this one (the inventory's falls_into) reaches it with no call: it and its callers
    # are callers too (docs/function-starts.md).
    seen = {n["address"] for n in out["callers"]}
    for a, r in sorted(data.inventory.items()):
        if r.get("falls_into") == addr:
            for c, how in [(a, "falls in")] + [(c, "through " + a) for c in sorted(callers.get(a, ()))]:
                if c not in seen:
                    seen.add(c)
                    out["callers"].append(dict(neighbor(data, c), how=how))
    out["callees"] = [neighbor(data, c) for c in sorted(callees.get(addr, ()))]
    out["data_references_from"] = sorted(data_to.get(addr, ()))
    gl = []
    link = data.linked.get(addr)
    if link and link.get("globals") not in ("", "-"):
        for g in link["globals"].split(","):
            ga, _, sym = g.partition("=")
            row = data.globals_table.get(ga, {})
            gl.append({"address": ga, "symbol": sym, "region": row.get("region", ""), "verdict": row.get("verdict", "")})
    out["globals"] = gl
    gu = data.global_users.get(addr)
    out["global_verdict"] = gu["verdict"] if gu else ""
    tests = []
    for t in ((inv or {}).get("reaching_tests", ""), (p or {}).get("reaching_tests", "")):
        for name in t.split(","):
            if name and name not in tests:
                tests.append(name)
    out["tests"] = tests
    vt = []
    for gi, table in enumerate(data.tables):
        for idx, (slot, fn) in enumerate(table):
            if fn == addr:
                vt.append({"slot": "%08X" % slot, "table": "%08X" % table[0][0], "index": idx, "table_slots": len(table)})
    out["vtable"] = vt
    out["glitches"] = [line.strip() for line in data.glitches() if addr in line.upper()]
    return out


POOL_OFFSET = re.compile(r"\[pc(?:, #(-?(?:0x[0-9a-f]+|\d+)))?\]")


def pool_note(insn, word_at):
    """For a pc-relative load, the pool address it reads and the value there, as ' ; [ADDR] = VALUE'; '' otherwise.

    The decompile folds these loads into the constants they hold, but devs cite a constant by its pool address (#202)."""
    from capstone import arm
    sizes = {arm.ARM_INS_LDR: 4, arm.ARM_INS_LDRB: 1, arm.ARM_INS_LDRSB: 1, arm.ARM_INS_LDRH: 2,
             arm.ARM_INS_LDRSH: 2, arm.ARM_INS_LDRD: 8, arm.ARM_INS_VLDR: 4}
    m = POOL_OFFSET.search(insn.op_str)
    if insn.id not in sizes or m is None:
        return ""
    size = 8 if insn.id == arm.ARM_INS_VLDR and insn.op_str.startswith("d") else sizes[insn.id]
    pool = ((insn.address + 8) & ~3) + (int(m.group(1), 0) if m.group(1) else 0)
    value = word_at(pool, size)
    return "  ; [%08X]%s" % (pool, "" if value is None else " = 0x%0*X" % (size * 2, value))


def disassemble(data, addr, size):
    """The function's instructions from the player's code.bin, as text; None when code.bin or capstone is missing.

    An inline literal pool shows as .byte rather than ending the listing, and each pc-relative load names its pool."""
    try:
        from capstone import CS_ARCH_ARM, CS_MODE_ARM, Cs
    except ImportError:
        return None
    if not os.path.isfile(data.code_bin):
        return None
    with open(data.code_bin, "rb") as f:
        image = f.read()

    def word_at(address, n):
        off = address - 0x100000
        return int.from_bytes(image[off:off + n], "little") if 0 <= off and off + n <= len(image) else None

    off = int(addr, 16) - 0x100000
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.skipdata = True
    return "\n".join("%08X  %-8s %s%s" % (i.address, i.mnemonic, i.op_str, pool_note(i, word_at))
                     for i in md.disasm(image[off:off + size], int(addr, 16)))


def from_rea(op, addr):
    """(text, how) from REA's session (tools/rea_session.py), or (None, why not)."""
    try:
        rep = rea_session.client({"op": op, "addr": addr})
    except ConnectionError as e:
        return None, "%s; --disasm shows the machine code" % e
    if not rep.get("ok"):
        return None, "REA: %s" % rep.get("error")
    return rep["text"], "REA (Ghidra), seeded with the inventory's starts"


def decompile(addr):
    """The decompile, as (text, how): from the command ALBW_REF_DECOMPILE names, else from REA's session."""
    cmd = os.environ.get("ALBW_REF_DECOMPILE")
    if not cmd:
        return from_rea("decompile", addr)
    r = subprocess.run(cmd.replace("{addr}", addr), shell=True, capture_output=True, text=True, timeout=120)
    if r.returncode:
        return None, "the back end failed (%d): %s" % (r.returncode, (r.stderr or r.stdout).strip()[:200])
    return r.stdout, "from the back end"


def xrefs(addr):
    """Every address REA's analysis has referring to addr (calls, jumps, data words), as ([address, ...], how)."""
    text, how = from_rea("xrefs", addr)
    return (None if text is None else [a[2:].upper().rjust(8, "0") for a in text.split()]), how


def footprint(addr):
    """REA's footprint of the function (everything it reads, writes, calls and returns, coverage first), as (dict, how)."""
    text, how = from_rea("footprint", addr)
    return (None if text is None else json.loads(text)), how


def _sites(row):
    more = row["site_count"] - len(row["sites"])
    return ", ".join(row["sites"]) + (" +%d" % more if more > 0 else "")


def render_footprint(fp, how):
    """The footprint as text: the count of instructions whose accesses it misses first, then what it found, then what it cannot say.
    Ghidra's type names come as paths ('/int *'); the leading slash goes."""
    if fp is None:
        return ["-- footprint: %s --" % how]
    cov = fp["coverage"]
    L = ["-- footprint (%s): %d instructions' accesses NOT in it --" % (how, cov["uncovered_instruction_count"]), cov["summary"]]
    L += ["  missing: %s  %s" % (u["address"], u["instruction"]) for u in cov["uncovered_instructions"]]
    if cov["uncovered_omitted"]:
        L.append("  missing: %d more" % cov["uncovered_omitted"])
    L += ["param %d %s %s" % (p["ordinal"], p["data_type"].lstrip("/"), p["name"]) for p in fp["parameters"]]
    for a in fp["accesses"]:
        values = " <- %s" % ", ".join(a["values"]) if a["values"] else ""
        L.append("%-10s %-28s %s bytes%s  (%s; at %s)" % (a["access"], a["address"], a["width"] if a["width"] is not None else "?",
                                                         values, a["source"], _sites(a)))
    for r in fp["data_references"]:
        L.append("data %-10s %s%s%s  (at %s)" % (r["access"], r["address"], " " + r["name"] if r["name"] else "",
                                                  " -> " + ", ".join(r["pointer_to"]) if r["pointer_to"] else "", _sites(r)))
    for k in fp["calls"]:
        L.append("call %-8s %s%s  (%s; at %s)" % (k["kind"], k["target"], " " + k["name"] if k["name"] else "", k["source"], _sites(k)))
    for k in fp["call_arguments"]:
        L.append("  args at %s: %s" % (k["site"], ", ".join("%s=%s" % (a["register"], a["value"]) for a in k["arguments"])))
    if fp["call_arguments_omitted"]:
        L.append("  args: %d more call sites" % fp["call_arguments_omitted"])
    for r in fp["returns"]:
        L.append("return at %s: %s=%s" % (r["site"], r["register"], r["value"]))
    for b in fp["dead_branches"]:
        into = "; ".join("%s %s (%s)" % (e["site"], e["instruction"] or "?", e["edge"]) for e in b["entered_from"])
        L.append("dead %s..%s (%d instructions), never entered from: %s" % (b["start"], b["end"] or "?", b["instruction_count"], into or "removed blocks only"))
    if fp["dead_branches_omitted"]:
        L.append("dead: %d more blocks" % fp["dead_branches_omitted"])
    L += ["branch at %s: %s" % (b["site"], b["condition"]) for b in fp["branches"]]
    L += ["string %s %r  (at %s)" % (t["address"], t["value"], _sites(t)) for t in fp["strings"]]
    L += ["unknown: " + u for u in cov["unknowns"]]
    return L


def render(d, show_source=False, disasm_text=None, decomp=None, refs=None, foot=None):
    L = []
    inv = d["inventory"]
    L.append("== %s ==" % d["address"])
    if inv:
        L.append("size %s bytes, subsystem %s (%s)" % (inv["size"], inv["subsystem"], inv["evidence"]))
        L.append("upstream: %s%s" % (inv["upstream_status"] or "none", ", source " + inv["upstream_source"] if inv["upstream_source"] else ""))
    else:
        L.append("not in docs/port-inventory.tsv (not a function start we know)")
    L.append("pointer class: %s" % (d["pointer_class"] or "not measured"))
    if d["arith"]:
        pats = ["%s=%s" % (k, v) for k, v in d["arith"].items() if k not in ("class", "source", "hand", "blocked_by") and v not in ("0", "")]
        L.append("arithmetic patterns: %s; helper to hand-port: %s" % (", ".join(pats) or "none", d["arith"].get("hand", "-")))
    L.append("blocked by: %s" % ("; ".join(d["blocked_by"]) if d["blocked_by"] else "nothing recorded"))
    p = d["ported"]
    if p:
        L.append("ported (%s) in %s, story %s%s" % (p["status"], p["ported_where"], p["story"] or "?", ": " + p["note"] if p["note"] else ""))
    else:
        L.append("ported: no row in docs/ported.tsv")
    if d["hand_ported"]:
        L.append("replaces upstream's source with ours: %s (callers to switch: %s)" % (d["hand_ported"]["ours"], d["hand_ported"]["callers_to_switch"]))
    if d.get("excluded_from_linking"):
        L.append("left out of the linked batch: %s" % d["excluded_from_linking"].get("reason", ""))
    up = d["upstream"]
    if up:
        L.append("upstream source: extern/albw-decomp-ai/%s (%s)" % (up["source"], "present" if up["present"] else "NOT FOUND: run git submodule update --init"))
    for key, title in (("callers", "callers"), ("callees", "callees")):
        L.append("%s (%d): %s" % (title, len(d[key]), "; ".join("%s %s%s" % (n["address"], n["status"], " (%s)" % n["how"] if n.get("how") else "") for n in d[key][:30]) + (" ..." if len(d[key]) > 30 else "")))
    if d["data_references_from"]:
        L.append("referenced as data from: %s" % ", ".join(d["data_references_from"][:20]))
    if d["globals"]:
        L.append("globals: " + "; ".join("%s %s [%s] %s" % (g["address"], g["symbol"], g["region"], g["verdict"] or "verdict not recorded") for g in d["globals"]))
    L.append("global use verdict: %s" % (d["global_verdict"] or "none recorded"))
    L.append("tests reaching it: %s" % (", ".join(d["tests"]) or "none"))
    if d["vtable"]:
        L.append("vtable slots: " + "; ".join("slot %s (index %d of %d in the table at %s)" % (v["slot"], v["index"], v["table_slots"], v["table"]) for v in d["vtable"]))
    else:
        L.append("vtable slots: none")
    L.append("glitch entries: %s" % ("; ".join(d["glitches"]) if d["glitches"] else "none"))
    if refs is not None and refs[0] is None:
        L.append("references to it: %s" % refs[1])
    elif refs is not None:
        L.append("references to it (%d, %s): %s" % (len(refs[0]), refs[1], ", ".join(refs[0]) or "none"))
    if foot is not None:
        L += render_footprint(*foot)
    if decomp is not None:
        L.append("-- decompile (%s) --" % decomp[1])
        if decomp[0]:
            L.append(decomp[0].rstrip())
    if disasm_text is not None:
        L.append("-- machine code --")
        L.append(disasm_text)
    if show_source and up and up.get("text"):
        L.append("-- upstream source --")
        L.append(up["text"].rstrip())
    return "\n".join(L)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("address")
    ap.add_argument("--json", action="store_true", help="the dossier as JSON")
    ap.add_argument("--source", action="store_true", help="include upstream's source text")
    ap.add_argument("--disasm", action="store_true", help="include the machine code (reads code.bin)")
    ap.add_argument("--decompile", action="store_true", help="include the decompile (REA's session, or ALBW_REF_DECOMPILE)")
    ap.add_argument("--xrefs", action="store_true", help="include every reference to it in REA's analysis (REA's session)")
    ap.add_argument("--footprint", action="store_true", help="include what it reads, writes, calls and returns (REA's session, our REA build)")
    a = ap.parse_args(argv)
    data = Data()
    d = dossier(data, a.address, with_source=a.source)
    disasm_text = None
    if a.disasm:
        size = int(d["inventory"]["size"]) if d["inventory"] else 0
        disasm_text = disassemble(data, d["address"], size) or "(no machine code: code.bin or capstone is missing)"
    decomp = decompile(d["address"]) if a.decompile else None
    refs = xrefs(d["address"]) if a.xrefs else None
    foot = footprint(d["address"]) if a.footprint else None
    if a.json:
        if disasm_text is not None:
            d["disasm"] = disasm_text
        if decomp is not None:
            d["decompile"] = {"text": decomp[0], "how": decomp[1]}
        if refs is not None:
            d["xrefs"] = {"addresses": refs[0], "how": refs[1]}
        if foot is not None:
            d["footprint"] = {"footprint": foot[0], "how": foot[1]}
        print(json.dumps(d, indent=1))
    else:
        print(render(d, a.source, disasm_text, decomp, refs, foot))
    return 0


if __name__ == "__main__":
    sys.exit(main())
