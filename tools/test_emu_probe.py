"""Tests for how tools/emu_probe.py ends an emulator: which process it means, and when one is idle. No emulator and no
game: the processes here are small Python programs that the tests start.

    python3 tools/test_emu_probe.py
"""
import json
import os
import signal
import subprocess
import sys
import tempfile
import time
import types
import unittest
from pathlib import Path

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


if __name__ == "__main__":
    unittest.main()
