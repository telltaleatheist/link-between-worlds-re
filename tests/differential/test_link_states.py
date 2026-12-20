"""Link's state table (src/game/player/player_states, docs/link.md, "Link's state machine"). The original's static
initializer 0x005C88D4 runs in Unicorn over rows whose names and statics are first filled with drawn bytes; then each
row (kind, the byte after it, the halfword, flags, the SafeString's vtable and text) and the other statics are printed
and compared with what tests/player/state_table_dump.cpp prints of ours."""
import random
import struct
import subprocess
import sys

import native
from arm_original import original
from check import test

ROOT = native.ROOT
SRC = ['src/game/player/player_states.h', 'src/game/player/player_states.cpp', 'src/game/sead/safe_string.h',
       'tests/player/state_table_dump.cpp', 'tests/differential/test_link_states.py']
TABLE, COUNT = 0x007111A8, 178
SAFE_STRING_VTABLE = 0x006F5988


def ours():
    out = native.build_dir()
    out.mkdir(parents=True, exist_ok=True)
    exe = out / ('state_table_dump.exe' if sys.platform == 'win32' else 'state_table_dump')
    cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-I' + str(ROOT / 'src')] + \
          [str(ROOT / s) for s in SRC if s.endswith('.cpp')] + ['-o', str(exe)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError('state_table_dump did not build:\n' + r.stderr[-1500:])
    return subprocess.run([str(exe)], capture_output=True, text=True, check=True).stdout.splitlines()


def theirs(c):
    o = original()
    rng = random.Random(223)
    saved = [(a, o.read(a, n)) for a, n in ((TABLE, 16 * COUNT), (0x00711198, 16), (0x0079654C, 32))]
    for i in range(COUNT):   # the words the initializer writes: drawn first, so each must be written
        o.write(TABLE + 16 * i + 8, bytes(rng.getrandbits(8) for _ in range(8)))
    o.write(0x00711198, bytes(rng.getrandbits(8) for _ in range(16)))
    o.write(0x0079654C, bytes(rng.getrandbits(8) for _ in range(32)))
    try:
        o.call(0x005C88D4)

        def text(p):
            s = bytearray()
            while True:
                b = o.read(p + len(s), 1)
                if b == b'\0':
                    return s.decode()
                s += b

        def safe(a):
            vt, p = struct.unpack('<II', o.read(a, 8))
            c.check(vt == SAFE_STRING_VTABLE, 'a SafeString at 0x%08X: vtable 0x%08X' % (a, vt))
            return text(p)

        lines = []
        for i in range(COUNT):
            r = TABLE + 16 * i
            kind, pad, m2, flags = struct.unpack('<BBHI', o.read(r, 8))
            c.check(pad == 0, 'row %d: the byte after the kind is %d' % (i, pad))
            lines.append('row %d kind %u m2 %u flags 0x%X name %s' % (i, kind, m2, flags, safe(r + 8)))
        lines.append('711198 %d %d' % struct.unpack('<ii', o.read(0x00711198, 8)))
        lines.append('7111A0 %d %d' % struct.unpack('<ii', o.read(0x007111A0, 8)))
        lines += ['arrow ' + safe(0x0079654C + 8 * j) for j in range(4)]
        return lines
    finally:
        for a, b in saved:
            o.write(a, b)


@test('link_state_table', sources=SRC)
def _state_table(c):
    a, b = theirs(c), ours()
    c.check(len(a) == len(b) == COUNT + 6, 'line counts: original %d, ours %d' % (len(a), len(b)))
    for x, y in zip(a, b):
        c.check(x == y, 'original %r, ours %r' % (x, y))
