"""00103CBC: the C string length (a string helper), a byte loop up to a 4-byte boundary then a word at a time.

Run at every start alignment, with string lengths around the word steps, and with bytes that tempt a word-at-a-time
search wrongly: 0x01, 0x80 and 0xFF."""
import ctypes
import random

import arm_original
import native
from check import test

ADDR = 0x00103CBC
SRC = native.UP + '/src/work8/lead/matched_1020/00103CBC.c'


@test('strlen_00103CBC', sources=[SRC, 'tests/native/arm_intrinsics.h', 'src/crt/arm_float.h'])
def strlen_(c):
    o = arm_original.original()
    lib = native.load()
    rng = random.Random(4)
    tempting = [0x01, 0x80, 0xFF, 0x7F, 0x02, 0x41]
    cases = []
    for length in list(range(0, 40)) + [63, 64, 65, 255, 256, 1000]:
        for start in range(4):
            body = bytes(rng.choice(tempting) for _ in range(length))
            cases.append((start, body))
    for _ in range(300):
        cases.append((rng.randrange(4), bytes(rng.randrange(1, 256) for _ in range(rng.randrange(0, 300)))))
    for start, body in cases:
        o.reset_heap()
        # The original reads whole aligned words, so it may look at up to 3 bytes past the terminator: slack after it.
        base = o.alloc(len(body) + 16 + 8, align=16)
        data = b'\x55' * start + body + b'\x00' + b'\xFF' * 8
        o.write(base, data.ljust(len(data) + 8, b'\xFF'))
        r0, _, _, _ = o.call(ADDR, [base + start])
        buf = ctypes.create_string_buffer(data.ljust(len(data) + 8, b'\xFF'), len(data) + 8)
        got = lib.albw_t_strlen(ctypes.addressof(buf) + start)
        c.check(got == r0 == len(body), 'strlen(len %d at +%d): original %d, ours %d' % (len(body), start, r0, got))
