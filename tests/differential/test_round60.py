"""00429F94: seconds to frames, a float to an int: value * 60, then half added (away from zero), then truncated.

The conversion saturates at the int limits and gives 0 for NaN (the VFP's VCVT). The original's source casts with a plain
(s32), which does the same on an ARM64 host but not on x86-64; the native side here is that source with
albw_f32_to_s32 (src/crt/arm_float.h). Every input class is drawn: zeros, denormals, the int limits, infinities and
NaNs."""
import struct

import arm_original
import native
from check import float_inputs, test

ADDR = 0x00429F94
SRC = 'tests/native/harness.cpp'


@test('round60_00429F94', sources=[SRC, 'src/crt/arm_float.h'])
def round60(c):
    o = arm_original.original()
    lib = native.load()
    for b in float_inputs(4000, 3):
        r0, _, _, _ = o.call(ADDR, floats=[b])
        want = r0 - (1 << 32) if r0 & 0x80000000 else r0
        got = lib.albw_t_round60(struct.unpack('<f', struct.pack('<I', b))[0])
        c.check(got == want, 'round60(%08X = %r): original %d, ours %d'
                % (b, struct.unpack('<f', struct.pack('<I', b))[0], want, got))
