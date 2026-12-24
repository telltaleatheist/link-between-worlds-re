"""The map of the actors (tools/actor_map.py): made-up code, calls and tables, no game bytes (tools/test_actor_map.py).

Not a differential test: nothing here runs the original. Each unittest method of tools/test_actor_map.py is registered as its own
ledger test, `actormap_<method>`, with the tool and the tests as sources. The file also still runs alone with python3."""
import contextlib
import importlib.util
import io
import os
import sys
import unittest

import native
from check import test

SOURCES = ['tools/actor_map.py', 'tools/test_actor_map.py']
_tools = os.path.join(str(native.ROOT), 'tools')
if _tools not in sys.path:
    sys.path.insert(0, _tools)     # the tests import actor_map by name
# the tools file is loaded by path under its own name, whatever else is on sys.path
_spec = importlib.util.spec_from_file_location('actor_map_unittests', os.path.join(_tools, 'test_actor_map.py'))
_impl = importlib.util.module_from_spec(_spec)
sys.modules['actor_map_unittests'] = _impl
_spec.loader.exec_module(_impl)


def _t(cls, method):
    @test('actormap_' + method[len('test_'):], sources=SOURCES)
    def _run(c, cls=cls, method=method):
        buf = io.StringIO()
        with contextlib.redirect_stdout(buf), contextlib.redirect_stderr(buf):
            res = unittest.TextTestRunner(stream=io.StringIO(), verbosity=0).run(unittest.TestSuite([cls(method)]))
        c.check(res.testsRun == 1, 'the test did not run')
        for _, tb in res.failures + res.errors:
            c.check(False, method + ': ' + tb.strip().splitlines()[-1])
    return _run


for _m in sorted(unittest.TestLoader().getTestCaseNames(_impl.ActorMapTests)):
    _t(_impl.ActorMapTests, _m)
