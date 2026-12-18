#!/usr/bin/env python3
"""A 3DS emulator as a reference for our tests (docs/emulator.md): runs the player's own dump in Azahar with no window
and no sound, stops the game at code addresses through Azahar's GDB stub, and saves registers and memory for a test to
compare. Never part of the game.

    emu_probe.py run --break 0x004ECA48 --dump 0x00700000:0x100000 --out <scratch folder>

The emulator comes from ALBW_EMU (the azahar executable), the dump from ALBW_DUMP, and the emulator's own user folder
(settings, its save data) from ALBW_EMU_HOME: a scratch folder, never anyone's real one. Nothing here holds the game's
bytes; what it saves goes to --out, outside the repo.
"""
import argparse
import json
import os
import random
import select
import socket
import struct
import subprocess
import sys
import threading
import time
from pathlib import Path

DEFAULT_PORT = 24689
DEFAULT_RPC_PORT = 45987


class GdbError(RuntimeError):
    pass


class Gdb:
    """A small client for the GDB remote serial protocol, as Azahar's stub speaks it."""

    def __init__(self, port, host="127.0.0.1", timeout=120.0, connect_for=60.0):
        deadline = time.monotonic() + connect_for
        while True:
            try:
                self.sock = socket.create_connection((host, port), timeout=5)
                break
            except OSError:
                if time.monotonic() > deadline:
                    raise GdbError(f"no GDB stub on port {port}")
                time.sleep(0.5)
        self.sock.settimeout(timeout)
        self.buf = b""

    def _byte(self):
        while not self.buf:
            chunk = self.sock.recv(65536)
            if not chunk:
                raise GdbError("the emulator closed the connection")
            self.buf += chunk
        b, self.buf = self.buf[:1], self.buf[1:]
        return b

    def _send(self, body):
        data = body.encode()
        packet = b"$" + data + b"#" + f"{sum(data) & 0xFF:02x}".encode()
        for _ in range(5):
            self.sock.sendall(packet)
            ack = self._byte()
            while ack not in (b"+", b"-"):
                ack = self._byte()
            if ack == b"+":
                return
        raise GdbError(f"packet refused: {body[:40]}")

    def _receive(self):
        while self._byte() != b"$":
            pass
        body = bytearray()
        while True:
            b = self._byte()
            if b == b"#":
                break
            body += b
        check = self._byte() + self._byte()
        if int(check, 16) != sum(body) & 0xFF:
            self.sock.sendall(b"-")
            return self._receive()
        self.sock.sendall(b"+")
        return body.decode(errors="replace")

    def ask(self, body):
        self._send(body)
        return self._receive()

    def registers(self):
        """r0 to r15 and the CPSR, from the 'g' packet (little-endian words)."""
        raw = bytes.fromhex(self.ask("g"))
        words = [int.from_bytes(raw[i:i + 4], "little") for i in range(0, len(raw) - len(raw) % 4, 4)]
        regs = {f"r{i}": words[i] for i in range(16)}
        if len(words) > 16:
            regs["cpsr"] = words[-1]
        return regs

    def read(self, address, size, chunk=0x800):
        out = bytearray()
        while size > 0:
            n = min(chunk, size)
            reply = self.ask(f"m{address:x},{n:x}")
            if reply.startswith("E") and len(reply) == 3:
                raise GdbError(f"read refused at 0x{address:08X} ({reply})")
            out += bytes.fromhex(reply)
            address += n
            size -= n
        return bytes(out)

    def set_break(self, address):
        if self.ask(f"Z0,{address:x},4") != "OK":
            raise GdbError(f"breakpoint refused at 0x{address:08X}")

    def clear_break(self, address):
        self.ask(f"z0,{address:x},4")

    def resume(self, over=None):
        """Continues and waits for the next stop; answers the stop packet. The stub does not step past a breakpoint
        it stopped on, so `over` (the address of the one just hit) is lifted for one step first."""
        if over is not None:
            self.clear_break(over)
            self._send("s")
            self._receive()
            self.set_break(over)
        self._send("c")
        return self._receive()


class Rpc:
    """Azahar's scripting server (UDP): reset (a local patch, docs/emulator.md), save and load states."""

    VERSION = 2
    RESET, SAVE, LOAD, SET_INPUT = 82, 9, 10, 11
    TAKE_SCREENSHOT, READ_SCREENSHOT = 5, 6
    BOTTOM = 1   # ScreenshotFlags::SecondaryWindow
    CIRCLE_PAD, PAD_MAX = 1 << 3, 0x9A   # InputFlags::CirclePad; the pad's reach in raw HID units

    def __init__(self, port=DEFAULT_RPC_PORT, host="127.0.0.1"):
        self.addr = (host, port)

    def request(self, kind, a=0, b=0, timeout=20.0):
        """The reply's data (after its 16-byte header), or None with no reply in time."""
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.settimeout(timeout)
        rid = random.getrandbits(32)
        body = struct.pack("<II", a, b)
        s.sendto(struct.pack("<IIII", self.VERSION, rid, kind, len(body)) + body, self.addr)
        try:
            while True:
                reply = s.recv(65536)
                _, got, _, _ = struct.unpack("<IIII", reply[:16])
                if got == rid:
                    return reply[16:]
        except socket.timeout:
            return None
        finally:
            s.close()

    def ask(self, kind, a=0, b=0, timeout=20.0):
        data = self.request(kind, a, b, timeout)
        return data is not None and len(data) >= 4 and struct.unpack("<I", data[:4])[0] != 0

    def reset(self, timeout=20.0):
        return self.ask(self.RESET, timeout=timeout)

    def screenshot(self, bottom=False, timeout=15.0):
        """A PNG of the top screen (or the bottom one) as the software renderer last drew it (the local patch,
        docs/emulator.md), or None. The first request makes it; the second kind reads it back in pieces."""
        info = self.request(self.TAKE_SCREENSHOT, 1, self.BOTTOM if bottom else 0, timeout)
        if info is None or len(info) < 16:
            return None
        result, _w, _h, size = struct.unpack("<IIII", info[:16])
        if result != 0:
            return None
        data = b""
        while len(data) < size:
            piece = self.request(self.READ_SCREENSHOT, len(data), min(0x8000, size - len(data)), timeout)
            if not piece:
                return None
            data += piece
        return data

    def save_shots(self, out, name):
        """<out>/<name>_top.png and _bottom.png; the names of those saved."""
        saved = []
        for bottom, which in ((False, "top"), (True, "bottom")):
            png = self.screenshot(bottom)
            if png:
                path = Path(out) / f"{name}_{which}.png"
                path.write_bytes(png)
                saved.append(path.name)
        return saved

    def set_input(self, buttons=0, pad=None, timeout=5.0):
        """Holds the given HID pad bits, and the circle pad at `pad` (x, y from -1 to 1) if given, until the next call
        (0 and no pad release everything). The reply carries no data."""
        s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        s.settimeout(timeout)
        rid = random.getrandbits(32)
        flags, x, y = 0, 0, 0
        if pad is not None:
            flags = self.CIRCLE_PAD
            x, y = (round(max(-1.0, min(1.0, v)) * self.PAD_MAX) for v in pad)
        body = struct.pack("<IIHHhh", buttons, flags, 0, 0, x, y)
        s.sendto(struct.pack("<IIII", self.VERSION, rid, self.SET_INPUT, len(body)) + body, self.addr)
        try:
            while True:
                _, got, _, _ = struct.unpack("<IIII", s.recv(65536)[:16])
                if got == rid:
                    return True
        except socket.timeout:
            return False
        finally:
            s.close()


# The 3DS's HID pad bits, as Azahar's SetInput takes them.
BUTTONS = {"A": 0, "B": 1, "SELECT": 2, "START": 3, "RIGHT": 4, "LEFT": 5, "UP": 6, "DOWN": 7, "R": 8, "L": 9,
           "X": 10, "Y": 11}


def parse_buttons(text):
    bits = 0
    for name in text.upper().split("+"):
        if name not in BUTTONS:
            raise argparse.ArgumentTypeError(f"unknown button {name} (known: {', '.join(BUTTONS)})")
        bits |= 1 << BUTTONS[name]
    return bits


def parse_script(path):
    """A drive script: one step a line, '#' starts a comment.
        wait SECONDS            let the game run
        tap BUTTONS [SECONDS]   hold (A, DOWN, A+B ...) for 0.15 s or the time given, then release
        pad X Y [SECONDS]       hold the circle pad at X, Y (-1 to 1; Y up) for 0.5 s or the time given, then release
        shot NAME               save both screens as <out>/<step>_<NAME>_top.png and _bottom.png
    Returns [(line number, kind, arguments)]; a bad line stops before anything runs."""
    steps = []
    for number, line in enumerate(Path(path).read_text().splitlines(), 1):
        words = line.split("#", 1)[0].split()
        if not words:
            continue
        kind, rest = words[0].lower(), words[1:]
        try:
            if kind == "wait" and len(rest) == 1:
                steps.append((number, kind, (float(rest[0]),)))
            elif kind == "tap" and len(rest) in (1, 2):
                steps.append((number, kind, (parse_buttons(rest[0]), float(rest[1]) if len(rest) == 2 else 0.15)))
            elif kind == "pad" and len(rest) in (2, 3):
                steps.append((number, kind, (float(rest[0]), float(rest[1]), float(rest[2]) if len(rest) == 3 else 0.5)))
            elif kind == "shot" and len(rest) == 1:
                steps.append((number, kind, (rest[0],)))
            else:
                raise ValueError("expected: wait SECONDS, tap BUTTONS [SECONDS], pad X Y [SECONDS] or shot NAME")
        except (ValueError, argparse.ArgumentTypeError) as e:
            sys.exit(f"{path}:{number}: {e}")
    return steps


def play(rpc, steps, out, log, stop):
    """Runs a drive script's steps in order (until `stop` is set), noting each in `log`."""
    for i, (number, kind, a) in enumerate(steps):
        if stop.is_set():
            break
        t = time.monotonic()
        if kind == "wait":
            stop.wait(a[0])
            note = f"wait {a[0]:g}"
        elif kind == "tap":
            rpc.set_input(a[0])
            time.sleep(a[1])
            rpc.set_input(0)
            note = f"tap {a[0]:#x} {a[1]:g}"
        elif kind == "pad":
            rpc.set_input(0, pad=(a[0], a[1]))
            time.sleep(a[2])
            rpc.set_input(0)
            note = f"pad {a[0]:g} {a[1]:g} {a[2]:g}"
        else:
            saved = rpc.save_shots(out, f"{i:03d}_{a[0]}")
            note = f"shot {a[0]}: {', '.join(saved) or 'none (no frame, or the game is stopped)'}"
        log.append({"line": number, "step": note, "seconds": round(time.monotonic() - t, 2)})
        print(f"[{number}] {note}", flush=True)
    rpc.set_input(0)


def tapper(rpc, taps, every, hold, stop):
    """Taps each button set in turn, one every `every` seconds, until `stop` is set; releases everything at the end."""
    i = 0
    while not stop.wait(every):
        rpc.set_input(taps[i % len(taps)])
        time.sleep(hold)
        rpc.set_input(0)
        i += 1
    rpc.set_input(0)


def emulator_env(home, offscreen):
    env = dict(os.environ)
    if offscreen:
        env["QT_QPA_PLATFORM"] = "offscreen"   # no window at all: nothing can take focus
    env["SDL_AUDIODRIVER"] = "dummy"
    env.setdefault("ALBW_EMU_KEYBOARD_TEXT", "Link")   # the keyboard answers at once (the local patch)
    env.setdefault("ALBW_EMU_SW_THREADS", "1")   # the software renderer draws in place (the local patch): far faster
    env["ALBW_EMU_GDB_WAIT"] = "1"   # each boot waits for the debugger (the local patch, docs/emulator.md)
    env["HOME"] = str(home)   # the emulator's settings and data go under <home>/Library, never a real user's
    return env


def start_emulator(emu, dump, home, port, offscreen=True):
    home = Path(home)
    home.mkdir(parents=True, exist_ok=True)
    log = open(home / "emulator.log", "wb")
    proc = subprocess.Popen([emu, "-g", str(port), str(dump)], cwd=home, env=emulator_env(home, offscreen),
                            stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
    (home / "emulator.pid").write_text(str(proc.pid))
    (home / "emulator.fresh").write_text("")
    return proc


def parse_range(text):
    start, _, size = text.partition(":")
    return int(start, 0), int(size, 0)


def settings(args):
    emu = args.emu or os.environ.get("ALBW_EMU")
    dump = args.dump_file or os.environ.get("ALBW_DUMP")
    home = args.home or os.environ.get("ALBW_EMU_HOME")
    if not (emu and dump and home):
        sys.exit("needs ALBW_EMU, ALBW_DUMP and ALBW_EMU_HOME (or --emu, --dump-file, --home)")
    return emu, dump, home


def cmd_serve(args):
    """Starts the emulator and leaves it running; later runs attach and reset it."""
    emu, dump, home = settings(args)
    proc = start_emulator(emu, dump, home, args.port, offscreen=not args.window)
    print(f"emulator running, pid {proc.pid} (stop it with: emu_probe.py stop)")


def cmd_stop(args):
    _, _, home = settings(args)
    pid_file = Path(home) / "emulator.pid"
    if not pid_file.exists():
        sys.exit("no emulator started by emu_probe.py")
    pid = int(pid_file.read_text())
    try:
        os.kill(pid, 15)
        for _ in range(50):
            os.kill(pid, 0)
            time.sleep(0.1)
        os.kill(pid, 9)
    except ProcessLookupError:
        pass
    pid_file.unlink()
    print(f"stopped {pid}")


def cmd_shot(args):
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    saved = Rpc(args.rpc_port).save_shots(out, args.name)
    print(", ".join(saved) if saved else "no screenshot (is the emulator running, on the software renderer?)")
    if not saved:
        sys.exit(1)


def next_stop(gdb, script_thread, wait):
    """The next stop packet. While a drive script plays, the game runs as long as the script does; after it, up to
    `wait` seconds. socket.timeout when none comes."""
    deadline = None
    while True:
        if script_thread is None or not script_thread.is_alive():
            if deadline is None:
                deadline = time.monotonic() + wait
            left = deadline - time.monotonic()
            if left <= 0:
                raise socket.timeout()
        else:
            left = 0.5
        if gdb.buf or select.select([gdb.sock], [], [], min(left, 0.5))[0]:
            return gdb._receive()


def cmd_run(args):
    emu, dump, home = settings(args)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
    steps = parse_script(args.script) if args.script else []
    proc = None
    fresh = Path(home) / "emulator.fresh"
    if args.attach and fresh.exists():
        fresh.unlink()   # just started by serve: it waits at its first boot already, no reset needed
    elif args.attach:
        # The running emulator powers the 3DS off and on (the same game from its start), and the new boot waits
        # for the debugger again.
        deadline = time.monotonic() + args.connect_for
        while not Rpc(args.rpc_port).reset(timeout=5):
            if time.monotonic() > deadline:
                sys.exit("the emulator refused the reset (is it running, with the scripting server on?)")
            time.sleep(1)
        time.sleep(2)
    else:
        proc = start_emulator(emu, dump, home, args.port, offscreen=not args.window)
    report = {"breaks": []}
    try:
        gdb = Gdb(args.port, timeout=args.wait, connect_for=args.connect_for)
        gdb.ask("?")   # the stub attaches to the game's process on the first packet; breakpoints need that
        for addr in args.breaks:
            gdb.set_break(addr)
        stop_taps = threading.Event()
        if args.taps:
            # Input through the scripting server while the game runs (the window, if any, never gets keys).
            threading.Thread(target=tapper, args=(Rpc(args.rpc_port), args.taps, args.every, 0.15, stop_taps),
                             daemon=True).start()
        script = None
        if steps:
            report["script"] = []
            if not args.breaks:
                # Nothing to stop at: the debugger lets go and the script plays while the game runs.
                gdb.ask("D")
                play(Rpc(args.rpc_port), steps, out, report["script"], stop_taps)
                stop_taps.set()
                (out / "report.json").write_text(json.dumps(report, indent=2))
                return
            script = threading.Thread(target=play, args=(Rpc(args.rpc_port), steps, out, report["script"],
                                                         stop_taps), daemon=True)
        last = None
        for hit in range(args.hits):
            try:
                if last is not None:
                    gdb.clear_break(last)
                    gdb._send("s")
                    gdb._receive()
                    gdb.set_break(last)
                gdb._send("c")
                if script is not None and not script.is_alive() and script.ident is None:
                    script.start()   # once the game runs: the script's waits are the game's running time
                stop = next_stop(gdb, script, args.wait)
            except socket.timeout:
                print(f"no stop within {args.wait:g} s after {hit} stop(s)", flush=True)
                report["timed_out_after"] = hit
                break
            regs = gdb.registers()
            entry = {"stop": stop, "registers": {k: f"0x{v:08X}" for k, v in regs.items()}}
            pc = regs["r15"]
            for start, size in args.dumps:
                name = f"hit{hit}_{pc:08X}_{start:08X}.bin"
                (out / name).write_bytes(gdb.read(start, size))
                entry.setdefault("memory", []).append({"start": f"0x{start:08X}", "size": size, "file": name})
            report["breaks"].append(entry)
            print(f"stop {hit}: pc=0x{pc:08X} ({stop})", flush=True)
            last = pc if pc in args.breaks else None
            if args.once_each and last is not None:
                gdb.clear_break(pc)
                last = None
        stop_taps.set()
        Rpc(args.rpc_port).set_input(0)
        (out / "report.json").write_text(json.dumps(report, indent=2))
        if "timed_out_after" not in report:   # a timed-out stub is still running the game and answers nothing more
            for addr in args.breaks:
                gdb.clear_break(addr)
            gdb.ask("D")   # detach: the game runs on until the next reset
    finally:
        if proc is not None:
            proc.terminate()
            try:
                proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill()


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)

    def common(p):
        p.add_argument("--port", type=int, default=DEFAULT_PORT, help="the GDB stub's port")
        p.add_argument("--emu")
        p.add_argument("--dump-file")
        p.add_argument("--home")
        p.add_argument("--window", action="store_true", help="show the emulator's window (offscreen otherwise)")

    serve = sub.add_parser("serve", help="start the emulator and leave it running")
    common(serve)
    serve.set_defaults(func=cmd_serve)
    stop = sub.add_parser("stop", help="stop the emulator serve started")
    common(stop)
    stop.set_defaults(func=cmd_stop)
    run = sub.add_parser("run", help="run to breakpoints and save registers and memory")
    common(run)
    run.add_argument("--attach", action="store_true", help="reset the running emulator instead of starting one")
    run.add_argument("--rpc-port", type=int, default=DEFAULT_RPC_PORT)
    run.add_argument("--connect-for", type=float, default=180.0, help="seconds to wait for the GDB stub")
    run.add_argument("--break", dest="breaks", type=lambda s: int(s, 0), action="append", default=[],
                     help="a code address to stop at (repeatable)")
    run.add_argument("--dump", dest="dumps", type=parse_range, action="append", default=[],
                     help="START:SIZE of memory to save at each stop (repeatable)")
    run.add_argument("--wait", type=float, default=120.0, help="seconds to wait for each stop (default 120)")
    run.add_argument("--tap", dest="taps", type=parse_buttons, action="append", default=[],
                     help="a button or buttons (A, START, A+B ...) to tap while waiting, in turn with other --tap")
    run.add_argument("--every", type=float, default=3.0, help="seconds between taps (default 3)")
    run.add_argument("--hits", type=int, default=1, help="how many stops to take before quitting")
    run.add_argument("--once-each", action="store_true", help="clear each breakpoint after its first stop")
    run.add_argument("--script", help="a drive script of waits, taps and screenshots, played from the first "
                                      "continue (see parse_script); with no --break it plays to its end and detaches")
    run.add_argument("--out", required=True, help="a scratch folder for what is saved")
    run.set_defaults(func=cmd_run)
    shot = sub.add_parser("shot", help="save both screens of the running emulator as PNGs")
    shot.add_argument("--rpc-port", type=int, default=DEFAULT_RPC_PORT)
    shot.add_argument("--name", default="shot", help="the files' names: <name>_top.png and <name>_bottom.png")
    shot.add_argument("--out", required=True, help="a scratch folder for the PNGs")
    shot.set_defaults(func=cmd_shot)
    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
