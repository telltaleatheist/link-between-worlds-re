"""Differential tests of two leaves the model instance of type 2 calls (docs/bch.md, "Type 2"): the command list walk
(0x003FAFD8, src/game/sdk/command_iterator.cpp) over lists of drawn headers from drawn places, and the three arrays'
set-up (0x00432EC0, src/game/graphics/model_instance2.h) with drawn places, counts and limits. Each is run as the
original's machine code in Unicorn and as ours on the same bytes, every instruction and both outcomes of every
condition reached (tests/leaf/leaf_run.py)."""
import importlib.util
import os
import random
import struct


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
from check import test

SRC = ['tests/differential/test_instance_two_leaves.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp',
       'tests/native/quiet_faults.h', 'src/game/sdk/command_iterator.h', 'src/game/sdk/command_iterator.cpp',
       'src/game/graphics/model_instance2.h']
HEAP = 0x20000000   # the test heap: the first buffer's place (tests/differential/arm_original.py)


def _list(rng, words):
    """Command words: parameters and headers of drawn registers, masks, extra counts (mostly small) and bit 31."""
    out = []
    while len(out) < words:
        extra = rng.choice([0, 0, 1, 2, 3, 4, rng.randrange(256)])
        header = rng.getrandbits(16) | rng.randrange(16) << 16 | extra << 20 | rng.getrandbits(1) << 31
        out += [rng.getrandbits(32), header] + [rng.getrandbits(32) for _ in range(min(extra, 6))]
    return out[:words]


@test('instance_two_leaves', sources=SRC)
def instance_two_leaves(c):
    rng = random.Random(0x3FAFD8)
    cases = []
    for k in range(800):
        start = rng.randrange(4)                            # the list's first word in the buffer
        count = rng.choice([0, 1, 2, 3, 4, rng.randrange(4, 40)])
        words = _list(rng, start + count + 4)               # a header past the end is the buffer's next words
        at = rng.choice([0, rng.randrange(count + 1), count, rng.randrange(count + 1)])
        it = struct.pack('<III', HEAP + 4 * start, count, HEAP + 4 * (start + at)) + \
            bytes(rng.randrange(256) for _ in range(0x10))
        cases.append({'ints': [0, 0, 0, 0], 'ptr_regs': [1, 0],
                      'bufs': [struct.pack('<%dI' % len(words), *words), it]})
    leaf_run.run(c, 0x003FAFD8, 'command_next', [], cases, regs=(), size=172)
    cases = []
    for k in range(400):
        obj = bytes(rng.randrange(256) for _ in range(0x24))
        if rng.random() < 0.5:   # rooms near the limit
            obj = bytearray(obj)
            for i in range(3):
                struct.pack_into('<i', obj, 12 * i + 4, rng.randrange(-2, 8))
            obj = bytes(obj)
        places = [rng.choice([0, rng.getrandbits(32) | 1]) for _ in range(3)]
        count = rng.choice([0, 1, 0x5A, -1, rng.randrange(-2**31, 2**31)])
        limit = rng.choice([0, 0, rng.randrange(8), rng.getrandbits(32)])
        cases.append({'ints': [0] + places, 'stack': [count & 0xFFFFFFFF, limit], 'ptr_regs': [0],
                      'bufs': [obj, struct.pack('<II', count & 0xFFFFFFFF, limit)]})
    leaf_run.run(c, 0x00432EC0, 'three_arrays', [], cases, regs=(), size=136)
