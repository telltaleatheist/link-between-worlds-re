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
import socket
import struct
import subprocess
import sys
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
    RESET, SAVE, LOAD = 82, 9, 10

    def __init__(self, port=DEFAULT_RPC_PORT, host="127.0.0.1"):
        self.addr = (host, port)

    def ask(self, kind, a=0, b=0, timeout=20.0):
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
                    return len(reply) >= 20 and struct.unpack("<I", reply[16:20])[0] != 0
        except socket.timeout:
            return False
        finally:
            s.close()

    def reset(self, timeout=20.0):
        return self.ask(self.RESET, timeout=timeout)


def emulator_env(home, offscreen):
    env = dict(os.environ)
    if offscreen:
        env["QT_QPA_PLATFORM"] = "offscreen"   # no window at all: nothing can take focus
    env["SDL_AUDIODRIVER"] = "dummy"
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


def cmd_run(args):
    emu, dump, home = settings(args)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)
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
        last = None
        for hit in range(args.hits):
            try:
                stop = gdb.resume(over=last)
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
    run.add_argument("--hits", type=int, default=1, help="how many stops to take before quitting")
    run.add_argument("--once-each", action="store_true", help="clear each breakpoint after its first stop")
    run.add_argument("--out", required=True, help="a scratch folder for what is saved")
    run.set_defaults(func=cmd_run)
    args = ap.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
