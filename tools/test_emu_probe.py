"""Tests for how tools/emu_probe.py ends an emulator (which process it means, and when one is idle) and for its check of
who holds the scripting port. No emulator and no game: the processes here are small Python programs that the tests start.

    python3 tools/test_emu_probe.py
"""
import contextlib
import io
import json
import os
import signal
import socket
import subprocess
import sys
import tempfile
import threading
import time
import types
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import emu_probe  # noqa: E402

PID, GDB_PORT, RPC_PORT = 4321, 24689, 45987
HEAD = "Active Internet connections (including servers)\nProto Recv-Q Send-Q  Local Address  Foreign Address\n"


def tcp(local, remote, state, pid=PID):
    return (f"tcp4       0      0  {local:<22} {remote:<22} {state:<11}            0            0  408300  146988"
            f"         azahar:{pid:<5}  00002 00000000 000000000329fbc1 00000080 01000800      2      0 000000\n")


def udp(local, received, pid=PID, name="azahar"):
    return (f"udp4       0      0  {local:<22} *.*                                {received:>12}            0  786896"
            f"    9216   {name}:{pid:<5}  00100 00000000 0000000002010226 00000001 00000800      1      0 000000\n")


LISTENING = tcp(f"*.{GDB_PORT}", "*.*", "LISTEN")
REQUESTS = udp(f"*.{RPC_PORT}", 64)


def traffic(*rows):
    return emu_probe.parse_traffic(HEAD + "".join(rows), PID, GDB_PORT)


class Processes(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = Path(folder.name)

    def start(self, code="print('up', flush=True); import time; time.sleep(60)"):
        proc = subprocess.Popen([sys.executable, "-c", code], stdout=subprocess.PIPE)

        def end():
            if proc.poll() is None:
                proc.kill()
            proc.wait()
            proc.stdout.close()
        self.addCleanup(end)
        proc.stdout.readline()
        return proc

    def record(self, value):
        (self.home / "emulator.pid").write_text(value if isinstance(value, str) else json.dumps(value))

    def stop(self):
        emu_probe.cmd_stop(types.SimpleNamespace(emu="emu", dump_file="dump", home=str(self.home)))

    def test_stop_ends_the_recorded_process(self):
        proc = self.start()
        self.record(emu_probe.identity(proc.pid))
        self.stop()
        self.assertEqual(proc.wait(timeout=5), -signal.SIGTERM)
        self.assertFalse((self.home / "emulator.pid").exists())

    def test_stop_refuses_another_process_with_the_pid(self):
        proc = self.start()
        mine = emu_probe.identity(proc.pid)
        for wrong in ({"started": "Mon Jan 5 00:00:00 2026"}, {"command": "/elsewhere/azahar -g 24689 game.3ds"}):
            self.record({**mine, **wrong})
            with self.assertRaisesRegex(SystemExit, "another process"):
                self.stop()
            time.sleep(0.2)   # a signal's effect takes a moment to show
            self.assertIsNone(proc.poll())

    def test_stop_refuses_a_record_without_an_identity(self):
        proc = self.start()
        for text in (str(proc.pid), "", "{}", json.dumps({"pid": proc.pid})):
            self.record(text)
            with self.assertRaisesRegex(SystemExit, "does not say which process"):
                self.stop()
            time.sleep(0.2)   # a signal's effect takes a moment to show
            self.assertIsNone(proc.poll())

    def test_a_record_never_names_a_process_group(self):
        for pid in (0, -1, 1, True, "12", None):
            self.record({"pid": pid, "started": "x", "command": "y"})
            self.assertIsNone(emu_probe.read_record(self.home), pid)

    def test_a_process_that_ignores_sigterm_is_killed(self):
        proc = self.start("import signal, time; signal.signal(signal.SIGTERM, signal.SIG_IGN); print('up', flush=True);"
                          "time.sleep(60)")
        self.assertTrue(emu_probe.end_process(proc.pid, lambda: proc.poll() is None, grace=0.5))
        self.assertEqual(proc.returncode, -signal.SIGKILL)

    def test_an_ended_process_is_not_signaled(self):
        proc = self.start()
        self.assertTrue(emu_probe.end_process(proc.pid, lambda: False))
        with self.assertRaises(subprocess.TimeoutExpired):
            proc.wait(timeout=0.5)

    def test_a_started_emulator_has_no_parent_and_runs_once_in_its_home(self):
        emulator = self.home / "emulator"
        emulator.write_text("#!/bin/sh\nexec sleep 60\n")
        emulator.chmod(0o755)
        record = emu_probe.start_emulator(str(emulator), "dump", self.home, GDB_PORT)
        try:
            self.assertEqual(record["command"], "sleep 60")
            self.assertEqual(emu_probe.read_record(self.home), record)
            parent = subprocess.run(["ps", "-o", "ppid=", "-p", str(record["pid"])], capture_output=True, text=True)
            self.assertEqual(parent.stdout.strip(), "1")
            with self.assertRaisesRegex(SystemExit, "already runs"):
                emu_probe.start_emulator(str(emulator), "dump", self.home, GDB_PORT)
        finally:
            self.assertTrue(emu_probe.end_process(record["pid"], lambda: emu_probe.is_running(record)))

    def start_seen_as(self, commands):
        """start_emulator with ps answering these commands in turn, the last one from then on: the record it returns, or
        its message when it gives up, and how many processes it ended. Nothing is started."""
        seen, ended = list(commands), []

        def identity(pid):
            return {"pid": pid, "started": "x", "command": seen.pop(0) if len(seen) > 1 else seen[0]}
        with mock.patch.multiple(emu_probe, launch=lambda *_: PID, identity=identity, SETTLE_SECS=0.3,
                                 end_process=lambda pid, alive: ended.append(pid)):
            try:
                return emu_probe.start_emulator("emu", "dump", self.home, GDB_PORT), ended
            except SystemExit as stop:
                return str(stop), ended

    def test_a_process_that_changes_programs_is_not_recorded_yet(self):
        record, ended = self.start_seen_as(["/bin/sh -c x", "(sh)", "/bin/sh /emulator", "(bash)", "azahar -g 1 (US)"])
        self.assertEqual(record["command"], "azahar -g 1 (US)")
        self.assertEqual(emu_probe.read_record(self.home), record)
        self.assertEqual(ended, [])

    def test_a_process_that_never_becomes_the_emulator_is_ended(self):
        for command in ("(sh)", "/bin/sh /emulator"):
            message, ended = self.start_seen_as([command])
            self.assertIn("still starting", message)
            self.assertEqual(ended, [PID])
            self.assertFalse((self.home / "emulator.pid").exists())

    def test_a_newer_record_is_kept(self):
        self.record({"pid": 12, "started": "x", "command": "y"})
        emu_probe.forget(self.home, {"pid": 11, "started": "x", "command": "y"})
        self.assertTrue((self.home / "emulator.pid").exists())


class Idle(unittest.TestCase):
    def test_the_clock_starts_again_at_each_use(self):
        quiet, asked = (False, [("udp", 64)]), (False, [("udp", 88)])
        clock = emu_probe.IdleClock(30, 100)
        self.assertFalse(clock.spent(False, quiet, 100))
        self.assertFalse(clock.spent(False, quiet, 129))
        self.assertFalse(clock.spent(False, asked, 130))
        self.assertFalse(clock.spent(False, asked, 159))
        self.assertTrue(clock.spent(False, asked, 160))

    def test_an_emulator_in_use_is_never_idle(self):
        quiet = (False, [])
        for held, seen in ((True, quiet), (False, (True, [])), (False, None)):
            clock = emu_probe.IdleClock(30, 0)
            self.assertFalse(clock.spent(False, quiet, 0))
            self.assertFalse(clock.spent(held, seen, 1000), (held, seen))
            self.assertFalse(clock.spent(False, quiet, 1029))
            self.assertTrue(clock.spent(False, quiet, 1030))

    def test_a_connected_debugger_is_use(self):
        client = f"127.0.0.1.{GDB_PORT}", "127.0.0.1.60315"
        self.assertFalse(traffic(LISTENING, REQUESTS)[0])
        self.assertTrue(traffic(tcp(*client, "ESTABLISHED"), REQUESTS)[0])
        self.assertFalse(traffic(tcp(*client, "CLOSE_WAIT"), REQUESTS)[0])
        self.assertFalse(traffic(tcp(*client, "ESTABLISHED", pid=99), REQUESTS)[0])

    def test_a_request_or_a_short_connection_changes_the_trace(self):
        before = traffic(LISTENING, REQUESTS)
        self.assertEqual(before, traffic(LISTENING, REQUESTS))
        self.assertNotEqual(before, traffic(LISTENING, udp(f"*.{RPC_PORT}", 88)))
        self.assertNotEqual(before, traffic(LISTENING, REQUESTS,
                                            tcp(f"127.0.0.1.{GDB_PORT}", "127.0.0.1.60315", "TIME_WAIT")))

    def test_other_sockets_are_not_use(self):
        other = udp(f"*.{RPC_PORT}", 999, pid=99, name="Some Program He"), udp("*.65088", 999)
        self.assertEqual(traffic(LISTENING, REQUESTS), traffic(LISTENING, REQUESTS, *other))

    def test_text_that_cannot_be_read_says_so(self):
        self.assertIsNone(emu_probe.parse_traffic("", PID, GDB_PORT))
        self.assertIsNone(emu_probe.parse_traffic("tcp        0      0 0.0.0.0:22   0.0.0.0:*   LISTEN\n", PID, GDB_PORT))
        self.assertIsNone(traffic(LISTENING, REQUESTS, f"udp4 changed azahar:{PID} columns\n"))

    def test_the_settings_file(self):
        self.assertEqual(emu_probe.idle_minutes(), 30)
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "settings.toml"
            self.assertEqual(emu_probe.idle_minutes(path), 30)
            for text, want in (("# idle_minutes = 5\nother = 1\n", 30), ("idle_minutes = 2.5  # short\n", 2.5)):
                path.write_text(text)
                self.assertEqual(emu_probe.idle_minutes(path), want)
            path.write_text("idle_minutes = 0\n")
            with self.assertRaises(SystemExit):
                emu_probe.idle_minutes(path)


class ScriptingPort(unittest.TestCase):
    """The commands run whole against a real UDP listener on a free port, which counts what reaches it; only the socket
    list is made up."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.home = Path(folder.name)
        self.received = []
        self.accept = True   # whether the listener says yes to a reset
        self.udp = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.udp.bind(("127.0.0.1", 0))
        self.port = self.udp.getsockname()[1]
        thread = threading.Thread(target=self.answer)
        thread.start()

        def end():
            with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
                s.sendto(b"end", ("127.0.0.1", self.port))
            thread.join()
            self.udp.close()
        self.addCleanup(end)
        # The emulator this home means: the test's own process.
        self.pid = os.getpid()
        (self.home / "emulator.pid").write_text(json.dumps(emu_probe.identity(self.pid)))

    def answer(self):
        while True:
            data, sender = self.udp.recvfrom(65536)
            if data == b"end":
                return
            self.received.append(int.from_bytes(data[8:12], "little"))
            self.udp.sendto(data[:16] + (b"\1" if self.accept else b"\0") * 16, sender)

    def sockets(self, *pids):
        return HEAD + LISTENING + udp("*.65088", 0, pid=7) + "".join(udp(f"*.{self.port}", 64, pid=p) for p in pids)

    def run_with(self, texts, call, *args, **kwargs):
        """Runs `call` with each socket list in turn, the last one from then on. Returns (why it stopped or None, what it
        printed to stderr)."""
        texts = list(texts)
        err = io.StringIO()
        with mock.patch.object(emu_probe, "read_sockets", lambda: texts.pop(0) if len(texts) > 1 else texts[0]), \
                contextlib.redirect_stderr(err), contextlib.redirect_stdout(io.StringIO()):
            try:
                call(*args, **kwargs)
            except SystemExit as e:
                return str(e), err.getvalue()
        return None, err.getvalue()

    def args(self, **more):
        return types.SimpleNamespace(**{**dict(
            rpc_port=self.port, home=str(self.home), out=str(self.home / "out"), name="now", emu="emu", dump_file="dump",
            script=None, attach=True, port=1, window=False, connect_for=0.0, wait=1.0, breaks=[], taps=[], dumps=[],
            hits=0), **more})

    def test_who_holds_the_scripting_port(self):
        def holders(*rows):
            return emu_probe.port_holders(HEAD + LISTENING + "".join(rows), RPC_PORT)
        other = udp("*.65088", 0, pid=7)
        self.assertEqual(holders(REQUESTS), {PID})
        self.assertEqual(holders(other), set())
        self.assertEqual(holders(REQUESTS, udp(f"127.0.0.1.{RPC_PORT}", 0, pid=99, name="Some Program He")), {PID, 99})
        self.assertEqual(holders(other, tcp(f"*.{RPC_PORT}", "*.*", "LISTEN", pid=99)), set())
        self.assertEqual(holders(udp(f"*.1{RPC_PORT}", 0, pid=99)), set())

    def test_a_socket_list_that_cannot_be_read_names_nobody(self):
        self.assertIsNone(emu_probe.port_holders("", RPC_PORT))
        self.assertIsNone(emu_probe.port_holders(HEAD + LISTENING, RPC_PORT))
        self.assertIsNone(emu_probe.port_holders(f"udp   0   0 0.0.0.0:{RPC_PORT}   0.0.0.0:*\n", RPC_PORT))
        self.assertIsNone(emu_probe.port_holders(HEAD + LISTENING + udp("*.65088", 0) + f"udp4 new *.{RPC_PORT} columns\n",
                                                 RPC_PORT))

    def test_a_shot_goes_only_to_its_own_emulator(self):
        for pids in ((99,), (self.pid, 99)):
            stopped, _ = self.run_with([self.sockets(*pids)], emu_probe.cmd_shot, self.args())
            self.assertIn("belongs to pid 99, not to this home's emulator, pid %d" % self.pid, stopped)
            self.assertEqual(self.received, [])
        self.run_with([self.sockets(self.pid)], emu_probe.cmd_shot, self.args())
        self.assertEqual(set(self.received), {emu_probe.Rpc.TAKE_SCREENSHOT})

    def test_a_home_without_a_running_emulator_owns_no_port(self):
        (self.home / "emulator.pid").unlink()
        stopped, _ = self.run_with([self.sockets(self.pid)], emu_probe.cmd_shot, self.args())
        self.assertIn(f"belongs to pid {self.pid}, not to an emulator of this home", stopped)
        with mock.patch.dict(os.environ):
            os.environ.pop("ALBW_EMU_HOME", None)
            stopped, _ = self.run_with([self.sockets()], emu_probe.cmd_shot, self.args(home=None))
        self.assertIn("ALBW_EMU_HOME", stopped)
        self.assertEqual(self.received, [])

    def test_an_unreadable_list_is_said_once_and_the_run_goes_on(self):
        self.accept = False
        stopped, err = self.run_with([""], emu_probe.cmd_run, self.args(connect_for=1.5))
        self.assertIn("refused the reset", stopped)
        self.assertGreater(len(self.received), 1)
        self.assertEqual(err.count("not checked"), 1)

    def test_an_attached_run_resets_only_its_own_emulator(self):
        for fresh in (False, True):   # just served, it needs no reset, but the debugger's port may be another's too
            if fresh:
                (self.home / "emulator.fresh").write_text("")
            stopped, _ = self.run_with([self.sockets(99)], emu_probe.cmd_run, self.args())
            self.assertIn("belongs to pid 99", stopped)
        self.assertTrue((self.home / "emulator.fresh").exists())
        self.assertEqual(self.received, [])

    def test_the_port_is_looked_at_again_before_each_reset(self):
        self.accept = False
        stopped, _ = self.run_with([self.sockets(self.pid), self.sockets(99)], emu_probe.cmd_run,
                                   self.args(connect_for=30.0))
        self.assertIn("belongs to pid 99", stopped)
        self.assertEqual(self.received, [emu_probe.Rpc.RESET])

    def test_a_run_of_its_own_starts_no_emulator_when_the_port_is_taken(self):
        stopped, _ = self.run_with([self.sockets(self.pid)], emu_probe.cmd_run, self.args(attach=False))
        self.assertIn("already runs in this home", stopped)
        (self.home / "emulator.pid").unlink()
        emulator = self.home / "emulator"
        emulator.write_text(f"#!/bin/sh\ntouch '{self.home}/started'\n")
        emulator.chmod(0o755)
        stopped, _ = self.run_with([self.sockets(99)], emu_probe.cmd_run, self.args(attach=False, emu=str(emulator)))
        time.sleep(0.2)   # a started program takes a moment to show
        self.assertIn("belongs to pid 99, not to an emulator of this home", stopped)
        self.assertFalse((self.home / "started").exists())
        self.assertEqual(self.received, [])

    def test_a_port_lost_at_the_boot_stops_the_run_before_the_debugger_speaks(self):
        with socket.create_server(("127.0.0.1", 0)) as gdb:
            args = self.args(port=gdb.getsockname()[1])
            Path(args.out).mkdir()
            stopped, _ = self.run_with([self.sockets(), self.sockets(99)], emu_probe.probe, args, Path(args.out), [],
                                       emu_probe.PortCheck(self.port), self.pid)
            self.assertIn("belongs to pid 99", stopped)
            connection = gdb.accept()[0]
            connection.settimeout(2)
            self.assertEqual(connection.recv(100), b"")
            connection.close()
        self.assertEqual(self.received, [])


if __name__ == "__main__":
    unittest.main()
