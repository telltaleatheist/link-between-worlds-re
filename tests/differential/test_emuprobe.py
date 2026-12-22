"""How tools/emu_probe.py ends an emulator (tools/test_emu_probe.py): the process it means, and the idle clock; and that it
sends nothing to a scripting port another process holds.

Not a differential test: nothing here runs the original or an emulator. Each unittest method is registered as its own ledger
test, `emuprobe_<method>`, with the tool, its settings file and the tests as sources. The file also runs alone with python3."""
import contextlib
import importlib.util
import io
import os
import sys
import unittest

import native
from check import test

SOURCES = ['tools/emu_probe.py', 'tools/emu_probe.toml', 'tools/test_emu_probe.py']
_tools = os.path.join(str(native.ROOT), 'tools')
if _tools not in sys.path:
    sys.path.insert(0, _tools)     # the tests import emu_probe by name
_spec = importlib.util.spec_from_file_location('emu_probe_unittests', os.path.join(_tools, 'test_emu_probe.py'))
_impl = importlib.util.module_from_spec(_spec)
sys.modules['emu_probe_unittests'] = _impl
_spec.loader.exec_module(_impl)


def _t(cls, method):
    @test('emuprobe_' + method[len('test_'):], sources=SOURCES)
    def _run(c, cls=cls, method=method):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(buf):
            res = unittest.TextTestRunner(stream=io.StringIO(), verbosity=0).run(unittest.TestSuite([cls(method)]))
        c.check(res.testsRun == 1, 'the test did not run')
        for _, tb in res.failures + res.errors:
            c.check(False, method + ': ' + tb.strip().splitlines()[-1])
    return _run


for _cls in (_impl.Processes, _impl.Idle, _impl.ScriptingPort):
    for _m in sorted(unittest.TestLoader().getTestCaseNames(_cls)):
        _t(_cls, _m)
