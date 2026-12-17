"""Upstream's linked functions (shared/upstream_linked.tsv, docs/upstream-linked.md): each runs as the original code in Unicorn
and as upstream's matched source built by our native build, on cases drawn until they reach every instruction and both ways of
every condition of the original, compared result for result and buffer for buffer.

One ledger test per group of up to 60 functions (upstream_run.groups) of a subsystem, in address order, so a run stays short and a change to one
upstream source reruns only its group (each test's sources are its functions' sources and their callees')."""
import importlib.util
import os

from check import test


def _load(name):   # the helper lives in tests/upstream (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'upstream', name + '.py')
    spec = importlib.util.spec_from_file_location(name, path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


up = _load('upstream_run')


def register(name, addrs, rows):
    srcs = ['tests/differential/test_upstream_linked.py'] + up.ME + up.sources_of(addrs, rows)

    @test(name, sources=srcs)
    def run(c):
        lib, cli, canon = up.build(addrs)
        partial = []
        for a in addrs:
            n, miss = up.test_function(c, a, rows[a], cli, lib, canon[a], globals_=up.globals_with_spans([a], rows))
            if miss:
                partial.append('%s (%s)' % (a, '; '.join(miss[:4])))
        # every instruction and both ways of every condition reached: the test's claim for each function it lists
        c.check(not partial, 'not covered: ' + ', '.join(partial[:8]) + (' and %d more' % (len(partial) - 8) if len(partial) > 8 else ''))


_rows = up.rows()
for _name, _addrs in up.groups(_rows).items():
    register(_name, _addrs, _rows)
