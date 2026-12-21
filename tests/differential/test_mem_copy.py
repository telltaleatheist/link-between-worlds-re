"""Differential tests of the game's memory clear (0x110490), copy (0x110D44) and the C library's memcpy (0x10E3C4 with
0x10E524, 0x10E5D0 and 0x10E66C), src/game/common/mem_copy.cpp: each is run as the original's machine code in Unicorn and as
ours on the same bytes, for every length up to 140 and random longer ones, with source and destination overlapping both ways, every instruction and both outcomes of every
condition reached (tests/leaf/leaf_run.py). Where 0x10E3C4 and 0x1163A0 fault with their destination or source not mapped is
compared with src/crt/arm_memcpy.h's answers (mem_copy_faults)."""
import importlib.util
import os
import random

import arm_original


def _load_leaf_run():   # the helper lives in tests/leaf (not a harness folder): it is a source of these tests only
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'leaf', 'leaf_run.py')
    spec = importlib.util.spec_from_file_location('leaf_run', path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


leaf_run = _load_leaf_run()
from check import test

SRC = ['tests/differential/test_mem_copy.py', 'tests/leaf/leaf_run.py', 'tests/assets/leaf_cli.cpp', 'tests/native/quiet_faults.h', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
       'src/game/common/mem_copy.h', 'src/game/common/mem_copy.cpp', 'src/crt/arm_memcpy.h']


@test('mem_copy_clear', sources=SRC)
def mem_routines(c):
    rng = random.Random(0x3E3)
    # 0x110490 clears n bytes (word aligned start); the bytes after them stay
    cases = []
    for n in list(range(0, 140)) + [rng.randrange(140, 400) for _ in range(60)]:
        cases.append({'ints': [0, n, 0, 0], 'bufs': [bytes(rng.getrandbits(8) for _ in range(n + 8))], 'ptr_regs': [0]})
    leaf_run.run(c, 0x110490, 'mem_clear', [], cases, regs=(), fbuf=False, size=84)
    # 0x110D44 copies n bytes from src to dst, both word aligned; ranges may overlap (the copy is forward, in blocks read whole before they are written)
    cases = []
    for n in list(range(0, 140)) + [rng.randrange(140, 400) for _ in range(60)]:
        d = bytes(rng.getrandbits(8) for _ in range(n + 8))
        s = bytes(rng.getrandbits(8) for _ in range(n + 8))
        cases.append({'ints': [0, 0, n, 0], 'bufs': [d, s], 'ptr_regs': [0, 1]})
    for n in range(1, 120, 3):
        for off in (4, 8, 12, 16, 20, 32, 36, 64):
            big = bytes(rng.getrandbits(8) for _ in range(n + off + 8))
            cases.append({'ints': [0, 0, n, 0], 'bufs': [big, b''], 'ptr_regs': [0, 1], 'alias': {1: (0, off)}})     # src after dst
            cases.append({'ints': [0, 0, n, 0], 'bufs': [big, b''], 'ptr_regs': [1, 0], 'alias': {1: (0, off)}})     # dst after src
    # the two pld instructions (prefetch hints, encoded in the condition field's never space) have no condition to fail
    leaf_run.run(c, 0x110D44, 'mem_copy', [], cases, regs=(), fbuf=False, size=116, waive=[(0x110D54, 'held'), (0x110D6C, 'held')])



@test('mem_cpy', sources=SRC)
def mem_cpy(c):
    """0x10E3C4: every length to 80 at every pair of offsets within a word (dst and src), random longer ones, and
    overlapping ranges both ways at every distance to 40 bytes; the whole buffers compared, the bytes before dst too."""
    rng = random.Random(0x10E3C4)
    cases = []
    lengths = list(range(0, 81)) + [rng.randrange(81, 400) for _ in range(40)]
    for n in lengths:
        for do in range(4):
            for so in range(4):
                d = bytes(rng.getrandbits(8) for _ in range(n + 12))
                s = bytes(rng.getrandbits(8) for _ in range(n + 12))
                # the buffers are placed through slots past the four registers (not passed); r0 and r1 point into them
                cases.append({'ints': [0, 0, n, 0], 'bufs': [d, s], 'ptr_regs': [4, 5, 0, 1],
                              'alias': {2: (0, do), 3: (1, so)}})
    for n in list(range(1, 100, 3)) + [rng.randrange(100, 300) for _ in range(10)]:
        for gap in list(range(1, 41)):
            for base in range(4):
                big = bytes(rng.getrandbits(8) for _ in range(n + gap + 12))
                # src after dst, then dst after src, in one buffer
                cases.append({'ints': [0, 0, n, 0], 'bufs': [big], 'ptr_regs': [4, 0, 1],
                              'alias': {1: (0, base), 2: (0, base + gap)}})
                cases.append({'ints': [0, 0, n, 0], 'bufs': [big], 'ptr_regs': [4, 0, 1],
                              'alias': {1: (0, base + gap), 2: (0, base)}})
    # The pld (a prefetch hint, encoded in the condition field's never space) has no condition to hold. The three
    # shifting loops' bodies (0x10E54C, 0x10E5E8, 0x10E684 to their subsge) are conditional on "ge" but run only when
    # the subtraction before them or their own last one left "ge" set: those conditions cannot fail.
    waive = [(0x10E4D0, 'held')] + [(a + 4 * i, 'failed') for a in (0x10E54C, 0x10E5E8, 0x10E684) for i in range(19)]
    leaf_run.run(c, 0x10E3C4, 'mem_cpy', [], cases, regs=(), fbuf=False, size=904, waive=waive)


# A missing side's address: low memory below the code (0x00100000), which nothing maps, at the given offset in a word
MISSING = 0x00000000


@test('mem_copy_faults', sources=SRC)
def mem_copy_faults(c):
    """0x10E3C4 and 0x1163A0 with their destination, then their source, not mapped: every length to 80 and longer ones,
    at every offset within a word of both sides. The original runs until it faults, and the faulting instruction's
    address (0 when it returns, touching nothing) is compared with arm_memcpy.h's memcpyFirstAccess and
    memcpy1163A0FirstAccess."""
    from unicorn import arm_const as A
    o = arm_original.original()
    rng = random.Random(0x1163A0)
    lengths = list(range(0, 81)) + [rng.randrange(81, 300) for _ in range(12)]
    # every instruction each helper gives (0 a copy that touches nothing): the sizes up to 8 (or 3), the bytes that
    # bring the source (or destination) to a word boundary, the unaligned paths and the blocks
    reach = {0x10E3C4: {0, 0x10E408, 0x10E404, 0x10E43C, 0x10E438, 0x10E3F0, 0x10E3E8, 0x10E448, 0x10E444, 0x10E458, 0x10E450,
                        0x10E46C, 0x10E464, 0x10E424, 0x10E41C, 0x10E480, 0x10E478, 0x10E498, 0x10E494, 0x10E4AC, 0x10E4A4,
                        0x10E534, 0x10E54C, 0x10E5A8, 0x10E5D0, 0x10E5E8, 0x10E644, 0x10E66C, 0x10E684, 0x10E6E0,
                        0x10E4D8, 0x10E4C8, 0x10E4EC, 0x10E4E8, 0x10E4F4, 0x10E4F0},
             0x1163A0: {0, 0x116418, 0x11640C, 0x116420, 0x116414, 0x1163C0, 0x1163B0, 0x1163F0, 0x1163E4, 0x116400, 0x1163FC,
                        0x110D5C, 0x110D50, 0x110D80, 0x110D7C, 0x110D88, 0x110D84, 0x110D98, 0x110D94}}
    try:
        for addr, name in ((0x10E3C4, 'memcpy_fault_10e3c4'), (0x1163A0, 'memcpy_fault_1163a0')):
            _faults(c, o, rng, lengths, reach, addr, name)
    finally:
        # The emulator is shared: code translated here, with no coverage hook, would run again in a later test and
        # hide these functions' first instructions from its coverage (mem_cpy's, run after this one).
        o.uc.ctl_flush_tb()


def _faults(c, o, rng, lengths, reach, addr, name):
    """mem_copy_faults for one helper."""
    from unicorn import arm_const as A
    cases, want = [], []
    for side in (0, 1):
        for n in lengths:
            for do in range(4):
                for so in range(4):
                    o.reset_heap()
                    buf = o.alloc(n + 64)
                    o.write(buf, bytes(rng.getrandbits(8) for _ in range(n + 64)))
                    dst = (MISSING if side == 0 else buf) + do
                    src = (buf if side == 0 else MISSING) + so
                    try:
                        o.call(addr, [dst, src, n])
                        pc = 0
                    except RuntimeError:
                        pc = o.uc.reg_read(A.UC_ARM_REG_PC)
                    cases.append((dst, src, n, side))
                    want.append(pc)
    got = leaf_run.ours([], name, [{'ints': list(k)} for k in cases])
    bad = [(k, w, int(g[0], 16)) for k, w, g in zip(cases, want, got) if int(g[0], 16) != w]
    c.check(not bad, '0x%X: the faulting instruction for %d copies with a side not mapped%s' % (
        addr, len(cases), ''.join('\n   dst %08x src %08x count %d %s missing: original %08x, ours %08x'
                                  % (k[0], k[1], k[2], 'src' if k[3] else 'dst', w, g) for k, w, g in bad[:20])))
    seen = set(want)
    c.check(seen == reach[addr], '0x%X: every answer the helper gives is reached, and no other: missing %s, more %s'
            % (addr, sorted('%x' % x for x in reach[addr] - seen), sorted('%x' % x for x in seen - reach[addr])))
