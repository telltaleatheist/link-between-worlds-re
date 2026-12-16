"""The dump checker (tools/dump_check.py): made-up NCCH images and product codes, no game bytes (tools/test_dump_check.py).

Not a differential test: nothing here runs the original. Each unittest method of tools/test_dump_check.py is registered as its own
ledger test, `dumpcheck_<method>`, with the checker and its tests as sources. The file also still runs alone with python3."""
import contextlib
import importlib.util
import io
import os
import sys
import unittest

import native
from check import test

SOURCES = ['tools/dump_check.py', 'tools/test_dump_check.py']
_tools = os.path.join(str(native.ROOT), 'tools')
if _tools not in sys.path:
    sys.path.insert(0, _tools)     # the tests import dump_check by name
# the tools file is loaded by path under its own name, whatever else is on sys.path
_spec = importlib.util.spec_from_file_location('dump_check_unittests', os.path.join(_tools, 'test_dump_check.py'))
_impl = importlib.util.module_from_spec(_spec)
sys.modules['dump_check_unittests'] = _impl
_spec.loader.exec_module(_impl)


def _t(cls, method):
    @test('dumpcheck_' + method[len('test_'):], sources=SOURCES)
    def _run(c, cls=cls, method=method):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(buf):
            res = unittest.TextTestRunner(stream=io.StringIO(), verbosity=0).run(unittest.TestSuite([cls(method)]))
        c.check(res.testsRun == 1, 'the test did not run')
        for _, tb in res.failures + res.errors:
            c.check(False, method + ': ' + tb.strip().splitlines()[-1])
    return _run


for _cls in (_impl.IdentifyGame, _impl.DumpCheck):
    for _m in sorted(unittest.TestLoader().getTestCaseNames(_cls)):
        _t(_cls, _m)
