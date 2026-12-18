"""The archive reader (tools/szs_reader.py): Yaz0 streams and SARC archives made in the tests, no game bytes (tools/test_szs_reader.py).

Not a differential test: nothing here runs the original. Each unittest method of tools/test_szs_reader.py is registered as its own
ledger test, `szsreader_<method>`, with the reader, the dump checker it uses and the tests as sources. The file also still runs alone with python3."""
import contextlib
import importlib.util
import io
import os
import sys
import unittest

import native
from check import test

SOURCES = ['tools/szs_reader.py', 'tools/test_szs_reader.py', 'tools/dump_check.py']
_tools = os.path.join(str(native.ROOT), 'tools')
if _tools not in sys.path:
    sys.path.insert(0, _tools)     # the tests import szs_reader by name
# the tools file is loaded by path under its own name, whatever else is on sys.path
_spec = importlib.util.spec_from_file_location('szs_reader_unittests', os.path.join(_tools, 'test_szs_reader.py'))
_impl = importlib.util.module_from_spec(_spec)
sys.modules['szs_reader_unittests'] = _impl
_spec.loader.exec_module(_impl)


def _t(cls, method):
    @test('szsreader_' + method[len('test_'):], sources=SOURCES)
    def _run(c, cls=cls, method=method):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(buf):
            res = unittest.TextTestRunner(stream=io.StringIO(), verbosity=0).run(unittest.TestSuite([cls(method)]))
        c.check(res.testsRun == 1, 'the test did not run')
        for _, tb in res.failures + res.errors:
            c.check(False, method + ': ' + tb.strip().splitlines()[-1])
    return _run


for _cls in (_impl.SarcTests, _impl.Yaz0Tests, _impl.PlayersDump):
    for _m in sorted(unittest.TestLoader().getTestCaseNames(_cls)):
        _t(_cls, _m)
