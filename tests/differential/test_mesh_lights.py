"""A material's lights written for the GPU (src/game/graphics/mesh_lights.cpp; docs/lighting-setup.md, "A material's lights, step by
step") against the original, after the whole start: each piece on made-up rows of lights, then the two ways a mesh's material gives
its lights (0x005655D0, 0x00564C14) on the game's own models, materials and light sets and on made-up ones."""
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import MINI, NORMAL, full  # noqa: E402
from test_light_calc import VIEW  # noqa: E402
from test_mesh_draw import FAIRY, MADE, ME as MESH, TITLE  # noqa: E402
from test_model_instance import BASE, HOLDER, QUICKSAND, WATER  # noqa: E402

ME = ['tests/differential/test_mesh_lights.py'] + MESH
PIECES = [(0x00564DA0, 912), (0x005626C0, 600), (0x00562930, 72), (0x00562978, 272), (0x0056497C, 236)]
WHOLE = [(0x005655D0, 816), (0x00564C14, 392)]
START = BASE + HOLDER + ['rasset', 'rlight']
SETS = 'World/Environment/LightSet/%s.bch'

draw = random.Random(378)
FLAGS = list(range(0x168, 0x170)) + list(range(0x170, 0x196))   # each light on; then the switches, a light's or the row's
NAN, INF, NEG_ZERO, DENORMAL = 0x7FC00000, 0x7F800000, 0x80000000, 1
DEPTHS = [0, NEG_ZERO, DENORMAL, 0x80000001, NAN, 0xFFC00001, INF, 0xFF800000, 0x3F800000, 0xC0000000, 0x7F7FFFFF, 0x00800000, 0x1F000000,
          0x5F800000, 0xDF123456]


def fbits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


def some(n):
    return bytes(draw.randrange(256) for _ in range(n))


def row(r, on, switches=None):
    """Row r of the lights, anything in it but which lights are on; `switches` every switch's byte, else each 0, 1 or anything. Three of
    four hold only what the game can have there, so that what our renderer is told of them can be compared too (mesh_lights_ops.h)."""
    v = bytearray(some(0x278))
    for at in FLAGS:
        v[at] = draw.choice((0, 0, 1, draw.randrange(256))) if switches is None else switches
    if draw.randrange(4):
        for i in range(8):
            part = 8 + 0x2C * i
            v[part] = i
            v[part + 0x18] &= 1
            for at, bits in ((0x14, 0xFFFF), (0x1C, 0xFFFFF), (0x20, 0xFFFFF), (0x24, 0x1FFF1FFF), (0x28, 0x1FFF)):
                v[part + at:part + at + 4] = (int.from_bytes(v[part + at:part + at + 4], 'little') & bits).to_bytes(4, 'little')
        v[0x188] &= 0xF
        v[0x1A0] &= 7
        v[0x1A2] &= 7
        v[0x189:0x18D] = bytes(b & 3 for b in v[0x189:0x18D])
    v[0x168:0x170] = bytes(draw.choice((1, 1, 0xFF)) if i in on else 0 for i in range(8))
    return 'mlrow %x 0 %s' % (r, v.hex())


def picked(n):
    return sorted(draw.sample(range(8), n))


def state(i, flags, r=0, which=0, kept=None):
    ops = ['mlst %x 0 %s' % (i, struct.pack('<H', flags).hex()), 'mlst %x 20 %s' % (i, struct.pack('<H', r).hex()), 'mlst %x 1c %02x' % (i, which),
           'mlst %x 3c %s' % (i, some(20).hex())]
    return ops if kept is None else ops + ['mlst %x c %s' % (i, struct.pack('<I', kept).hex())]


def parameters(i, switches=None, depth=None, given=None):
    if given is None:
        given = bytes(b & m for b, m in zip(some(4), (0xF, 3, 3, 3))) if draw.randrange(4) else some(4)
    return ['mlpar %x 6 %02x' % (i, draw.randrange(256) if switches is None else switches), 'mlpar %x a4 %s' % (i, given.hex())] + \
        ([] if depth is None else ['mlpar %x c4 %s' % (i, struct.pack('<I', depth).hex())])


def depths(format, far=100.0, near=1.0):
    return ['mlbuf 50 %x' % format, 'mlbuf 58 %x' % fbits(far), 'mlbuf 5c %x' % fbits(near)]


COLORS_DEAD = [(a, 'held') for a in (0x005650B8, 0x005650EC, 0x00565120)]   # a sum of two bytes, below 0
# the padding is 2 words or none: all that goes into a list is an even number of them
GIVE_DEAD = [(a, 'held') for a in (0x005657D0, 0x005657DC, 0x005657E4, 0x005657F4)]


@test('startup_light_words', sources=startup_run.SOURCES + ME)
def light_words(c):
    base = START + full(TITLE) + [MADE]
    colors, words = [], []
    for n in range(9):
        for switches in (0, 1, None, None, None):
            r = draw.randrange(0x33)
            words += [row(r, picked(n), switches), 'mlhead %x 0' % r, 'mlhead %x 1' % r, 'mlall %x' % r, 'mlone %x %x' % (r, draw.randrange(8))]
            colors += [row(r, picked(n))] + state(0, 1, r) + parameters(0) + ['mlcolor 0']
    for own in (b'\0' * 20, b'\xFF' * 20):   # nothing, and white: the sums past 255
        colors += [row(2, range(8)), 'mlrow 2 1b4 ' + 'ff' * 0x84] + state(0, 1, 2) + ['mlst 0 3c ' + own.hex(), 'mlpar 0 6 00', 'mlcolor 0']
    for bits in (0, 1, 0x10, 0x18, 0x1F, 0x20, 0x21, 0x7F):   # a depth of no bits divides by 0; past 31 the shift gives 0, so by -1
        for top in (0, 0x80):
            words += depths((top | bits) << 24 | 0x1234, *draw.choice(((100.0, 1.0), (1.0, 0.0), (0.0, 1.0), (5.0, 5.0))))
            words += ['mldepth %x' % v for v in DEPTHS] + ['mldepth %x' % fbits(draw.uniform(-9, 9)) for _ in range(3)]
    for far, near in ((float('nan'), 1.0), (float('inf'), float('inf')), (1e38, -3e38), (1e-39, 1e-40)):
        words += depths(0x18001234, far, near) + ['mldepth %x' % v for v in DEPTHS]
    cases = [(NORMAL, base + colors, None), (NORMAL, base + words, None),
             (NORMAL, base + state(0, 1) + ['mlcut 0 P', 'mlcolor 0'], 'fault@564dc4'),
             (NORMAL, base + state(0, 1) + ['mlpar 0 6 10', 'mlbuf 0 0', 'mlcolor 0'], 'fault@564dd4'),
             (NORMAL, base + state(0, 1) + ['mlpar 0 6 00', 'mlbuf 0 0', 'mlcolor 0'], 'fault@564f14'),
             (NORMAL, base + state(0, 1, 0x7FFF) + ['mlpar 0 6 10', 'mlcolor 0'], 'ours@564dd4')]
    startup_run.run(c, 'startup_light_words', cases, functions=PIECES, dead=COLORS_DEAD, start=START)


def given(name, lights, path, materials, archive=None):
    """Every material of a model with a light set of the game's: the list made anew, called again, and given the other way."""
    ops = START + ['rqfill', VIEW] + full(SETS % name)
    ops += ['mllight %x %x %x %x %s' % (r, i, i % lights, r & 1, ' '.join('%x' % fbits(draw.uniform(-20, 20)) for _ in range(3)))
            for r in range(3) for i in range(r + 1)]
    ops += (['brec 2 %s.szs' % archive] + full(path, dev='a2') if archive else full(path)) + [MADE, 'fdkeep 0 1 0', 'mlfresh']
    for i in range(materials):
        ops += ['mlst %x 20 %02x00' % (i, i % 3), 'mlgive %x' % i, 'mlgive %x' % i, 'mlkept %x' % i]
    return NORMAL, ops, None


@test('startup_mesh_lights', sources=startup_run.SOURCES + ME)
def mesh_lights(c):
    ready = ['fdkeep 0 1 0', 'mlfresh']
    base, twelve = START + full(TITLE) + [MADE] + ready, START + full(MINI) + [MADE] + ready
    cases = [given('title_triforce', 1, TITLE, 2), given('darkness_field_dark', 5, FAIRY, 2), given('bg_dgn_Mini', 1, MINI, 12),
             given('bg_dgn_Water', 1, WATER, 1, 'DungeonWater2'), given('bg_dgn_Sand', 1, QUICKSAND, 1, 'DungeonSand1')]
    made = list(twelve)
    for n in range(9):   # past three lights a list runs on over the next ones, up to 12 lists here
        for flags in (1, 0x121, 0x1F7F, 0, 0x20):
            i, r, which = draw.randrange(9), draw.randrange(0x33), draw.randrange(2)
            made += depths(draw.choice((0x18, 0x98, 0x10)) << 24 | 0x1234) + [row(r, picked(n))] + state(i, flags, r, which)
            made += parameters(i, depth=draw.choice(DEPTHS + [0x3F000000] * 6)) + ['mlgive %x' % i, 'mlgive %x' % i, 'mlkept %x' % i]
    cases.append((NORMAL, made, None))
    cut = list(base)
    for flags in (0x81, 0, 0x20):   # nothing kept to call, then each of the file's lists gone
        cut += [row(1, picked(3))] + state(0, flags, 1, kept=0) + ['mlgive 0', 'mlkept 0']
    for w in 'po012':
        cut += ['mlcut 0 ' + w, 'mlgive 0', 'mlkept 0']
    cases.append((NORMAL, cut, None))
    for n in (4, 6, 8):   # the last list of the block
        i = 1
        cases.append((NORMAL, base + [row(1, picked(n))] + state(i, 1, 1, 1) + parameters(i) + ['mlspill 1 0', 'mlspill 1 1', 'mlspill 1 0'], None))
    three = [row(1, picked(3))] + state(0, 1, 1)
    for ops, stop in ((three + ['mlcut 0 w', 'mlgive 0'], 'fault@5627bc'), (three + ['mlst 0 1c 02', 'mlgive 0'], 'fault@5627bc'),
                      (state(0, 0) + ['mlcut 0 P', 'mlgive 0'], 'fault@565898'), (state(0, 0) + ['mlcut 0 P', 'mlkept 0'], 'fault@564d34'),
                      (state(0, 0x20) + ['mlcut 0 P', 'mlgive 0'], 'fault@565870'), (state(0, 0x20) + ['mlcut 0 P', 'mlkept 0'], 'fault@564d04'),
                      (state(0, 1, 0x7FFF) + ['mlgive 0'], 'ours@56564c'), (state(0, 1, 0x7FFF) + ['mlkept 0'], 'ours@564c80')):
        cases.append((NORMAL, base + ops, stop))
    startup_run.run(c, 'startup_mesh_lights', cases, functions=WHOLE, dead=GIVE_DEAD, start=START)
