"""An effect started, its emitters made (src/game/effect/effect_start.cpp; docs/effects.md, "An effect started"), against the original after
the whole start, in the game's own effect system with the player's own effect file (tests/objects/startup_effect_start.py). Every effect of
the file is started; those that have between them all there is in it are drawn, frame by frame, until nothing of them is left. Every member
of the set, its emitters, their particles and trails is compared after each, with the system's lists and counts, the random numbers,
the commands written, and the shapes and buffers they are drawn from."""
import random
import struct

import startup_run
import test_effect_particles as tp

from check import test
from test_startup import NORMAL, WHOLE_START

ME = ['tests/differential/test_effect_start.py', 'tests/differential/test_effect_particles.py', 'tests/differential/test_startup.py']
FUNCTIONS = [(0x00111F1C, 0x328), (0x00112394, 180), (0x00112448, 128), (0x001124C8, 0x85C), (0x00112D2C, 64), (0x00112F38, 48), (0x00112F68, 12),
             (0x00112F74, 152), (0x0011300C, 112), (0x0011307C, 120), (0x001130F4, 0x1B8), (0x001132C0, 12), (0x001132CC, 28), (0x00113A34, 0x3E8),
             (0x00113E2C, 0x2DC)]
START = WHOLE_START + ['fdblock 0', 'fgfill', 'fxstate 0']
# A set's or an emitter's place is never null; a shape's kept commands are done with whenever an array or a constant of it is set, as its color
# always is just before; the matrix is made once, its guard asked for only when it isn't, and the first of two askings has made it. The search for a
# shape looks at one alone, when there is an odd number of them, and then at two at a time
WAIVE = [(0x112710, 'held'), (0x112A68, 'held'), (0x1123FC, 'held'), (0x1124BC, 'held'), (0x112968, 'held'), (0x112CA4, 'held'), (0x1131B8, 'held'), (0x113210, 'failed')] + [
    (a, 'run') for a in range(0x113214, 0x113264, 4)]
F = lambda v: '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
ALL = 'ffffffff'


class File:
    """The player's effect file: its sets, each a list of where its emitters are."""
    def __init__(self):
        _, self.d = tp.effect_file()
        self.sets = [[self.w(self.w(0x5C + 0x1C * n) + 8 * k) for k in range(self.w(0x58 + 0x1C * n))] for n in range(self.w(8))]

    def w(self, at):
        return struct.unpack_from('<I', self.d, at)[0]

    def has(self, n):
        """What there is in a set."""
        out, w = set(), self.w
        for e in self.sets[n]:
            h = lambda at: struct.unpack_from('<H', self.d, e + at)[0]
            child = w(e) == 1 and w(e + 0x548) & 1
            simple = w(e + 4) >> 22 & 1
            out |= {('kind', w(e), child, simple), ('shape', w(e + 0x250)), ('as', w(e + 0x324)), ('trail', w(e + 0x328)), ('own', w(e + 0x190)),
                    ('drawn', self.d[e + 0x180]), ('lasts', w(e + 0x31C) == 0x7FFFFFFF), ('curves', w(e + 0x140) != 0), ('distance', self.d[e + 0x181]),
                    ('seed', min(w(e + 8), 1) if w(e + 8) != 0xFFFFFFFF else -1), ('fields', h(0x54C)), ('jitters', self.d[e + 0x183])}
            if child:
                out |= {('child as', w(e + 0x5A0)), ('child flags', w(e + 0x548))}
        return out

    def pick(self):
        """Sets that have between them all there is in the file, the fewest emitters first."""
        order = sorted(range(len(self.sets)), key=lambda n: (len(self.sets[n]), n))
        have, out = {n: self.has(n) for n in order}, []
        left = set().union(*have.values())
        while left:
            best = max(order, key=lambda n: (len(have[n] & left) / (len(self.sets[n]) or 1), -n))
            out.append(best)
            left -= have[best]
        return out


def every(file):
    """Each of the file's effects started, in one group or another, and its first frame."""
    return [['fgset 0 %x %x %s %x' % (n, n % 64, ALL, n), 'fgdraw 0 1', 'fgend 0'] for n in range(len(file.sets))]


def lived(n, frames=60):
    """An effect from its start to its end: moved on the way, then faded out; what lasts all the same is ended."""
    return ['fgfill', 'fgset 0 %x 5 %s %x' % (n, ALL, n + 1), 'fgdraw 0 %x' % (frames // 2), 'fgat 0 %x' % (n + 7), 'fgdraw 0 %x' % (frames // 2), 'fgfade 0',
            'fgdraw 0 %x' % frames, 'fgend 0']


ODD = ['0', '80000000', '7fc00000', F(1.0), F(-0.5), F(2.0)]


def drawn(file, seed):
    """Effects whose emitters have the test's own numbers, some of them none, started and drawn a little."""
    r = random.Random(seed)
    odd = lambda: r.choice(ODD) if r.random() < 0.5 else F(r.uniform(-3, 3))
    whole = lambda *v: '%x' % (r.choice(v) & 0xFFFFFFFF)
    ops = ['fgcursors %x %x' % (r.randrange(128), r.randrange(128)), 'fgrand ' + ' '.join('%x' % r.getrandbits(32) for _ in range(4))]
    for _ in range(8):
        n = r.choice([n for n, s in enumerate(file.sets) if s])
        for i in range(len(file.sets[n])):
            poke = lambda at, *v: ops.append('fgpokes %x %x %x %s' % (n, i, at, ' '.join(v)))
            poke(8, whole(0, -1, 1, -0x80000000, 0x12345678))
            poke(0x2D0, whole(0, 3, 0x7FFFFFFF, -0x80000000, -2), whole(0, 5, -5, 0x7FFFFFFF, -0x80000000))
            poke(0x188, '%x' % r.getrandbits(14))
            if r.random() < 0.6:
                poke(0x300, r.choice((F(1.0), F(0.9), '7fc00000', '0')), *(r.choice(('0', '80000000', '0', odd())) for _ in range(3)))
            if r.random() < 0.6:
                poke(0x374, *(r.choice(('0', '0', '80000000', '7fc00000', F(0.25))) for _ in range(2)))
                poke(0x38C, *(r.choice(('0', '0', '0', odd())) for _ in range(2)))
                poke(0x3A4, r.choice(('0', '0', odd())))
            if r.random() < 0.5:
                poke(0x190, whole(0, 1, 2, 3))
            if r.random() < 0.5:
                poke(0x208, *(odd() for _ in range(9)))
            if r.random() < 0.4:
                poke(0x284, *(odd() for _ in range(6)))
                poke(0x2A0, *(odd() for _ in range(5)))
                poke(0x2D8, odd(), odd())
            if r.random() < 0.3:
                poke(0x31C, whole(0x7FFFFFFF, 1, 0, -1))
        ops += ['fgset %x %x %x %s %x' % (r.randrange(8), n, r.randrange(64), r.choice((ALL, ALL, '%x' % r.getrandbits(10))), r.randrange(1 << 20)), 'fgset 0 %x 0 0 0' % n]
    return ops


@test('effect_start', sources=startup_run.SOURCES + ME)
def effect_start(c):
    """Every effect of the file started, and those that have all there is in it played to their end."""
    file = File()
    each = every(file)
    cases = []
    case = lambda ops, *stop: cases.append((NORMAL, START + ops, *stop))
    for i in range(0, len(each), 98):
        case([x for ops in each[i:i + 98] for x in ops])
    picked = file.pick()
    for i in range(0, len(picked), 6):
        case([x for n in picked[i:i + 6] for x in lived(n)])
    for seed in range(24):
        case(drawn(file, seed))
    many = max(range(len(file.sets)), key=lambda n: len(file.sets[n]))
    size = len(file.sets[many])
    first = lambda what, n: next((n_, i) for n_, s in enumerate(file.sets) for i, e in enumerate(s) if what(e) and n_ >= n)
    shaped = lambda e: file.w(e + 0x324) == 1 and file.d[e + 0x180]
    child = lambda e: file.w(e) == 1 and file.w(e + 0x548) & 1
    a, b = first(shaped, 0), first(shaped, 100)
    # The file has no such effect, or is not there; too few emitters free, just enough, and none that is; every set in use, and all but one
    last = len(file.sets) - 1
    case(['fgset 0 %x 0 %s 0' % (last, ALL), 'fgset 0 %x 0 %s 0' % (last + 1, ALL), 'fgfile 5', 'fgset 0 5 0 %s 0' % ALL, 'fgset 0 4 0 %s 0' % ALL, 'fgfile 80000000', 'fgset 0 0 0 %s 0' % ALL,
          'fgset 0 0 0 %s 0 1' % ALL])
    case(['fgnofile 0', 'fgset 0 0 0 %s 0' % ALL])
    case(['fgfree %x' % (size - 1), 'fgset 0 %x 0 %s 0' % (many, ALL), 'fgfree %x' % size, 'fgset 1 %x 0 %s 0' % (many, ALL), 'fgcount 3 ffffffff', 'fgset 2 3 0 %s 0' % ALL])
    case(['fgbusy e 0 7f', 'fgset 0 %x 0 %s 0' % (many, ALL)])
    case(['fgbusy e 0 7d', 'fgset 0 %x 0 %s 0' % (many, ALL)])
    case(['fgbusy s 0 7f', 'fgset 0 0 0 %s 0' % ALL])
    case(['fgbusy s 0 7e', 'fgcursors 7f 7f', 'fgset 0 0 0 %s 0' % ALL, 'fgset 1 1 0 %s 0' % ALL])
    # Where a larger one was before, somewhere else
    case(['fgset 0 %x 0 %s 3' % (many, ALL), 'fgend 0', 'fgwas 1', 'fgwas 2', 'fgcursors 0 0', 'fgset 1 0 0 %s 5' % ALL])
    case(['fgcount 0 0', 'fgset 0 0 3f %s 0' % ALL, 'fgset 1 1 3f %s 0' % ALL])
    # Shapes: one the file has not, a file with none of it, one drawn for a while, an emitter started again with another's data and its own
    case(['fgset 0 %x 1 %s 0' % (a[0], ALL), 'fgdraw 0 4'] + ['fgemit 0 %x %x %x 0 1 7' % (len(file.sets[a[0]]) - 1 - a[1], *n) for n in (b, a, (0, 0), b)] + ['fgdraw 0 3'])
    case(['fgset 0 %x 1 %s 0' % (a[0], ALL), 'fgemit 0 0 %x %x 0 0 7' % b, 'fgend 0', 'fgset 0 %x 1 %s 0' % (a[0], ALL)])
    case(['fgpoke %x %x 14c ffffffff' % a, 'fgset 0 %x 1 %s 0' % (a[0], ALL)])
    case(['fgshape %x %x' % (a[0], file.w(file.sets[a[0]][a[1]] + 0x14C)), 'fgset 0 %x 1 %s 0' % (a[0], ALL)])
    case(['fgheap', 'fgset 0 %x 1 %s 0' % (a[0], ALL)])
    # Children that are shapes, of an emitter that is one and one that is not
    for n in (first(child, 0), first(child, 200)):
        case(['fgpoke %x %x 594 0' % n, 'fgpoke %x %x 5a0 1' % n, 'fgset 0 %x 1 %s 0' % (n[0], ALL), 'fgdraw 0 2'])
        case(['fgpoke %x %x 594 ffff' % n, 'fgpoke %x %x 5a0 1' % n, 'fgset 0 %x 1 %s 0' % (n[0], ALL)])
    # Few shapes in the file, some of them not there: an emitter's, then its children's
    for n, at in ((a, '14c'), (first(child, 0), '594')):
        for count, gone, ask in ((1, (), 0), (1, (), 1), (1, (0,), 0), (3, (), 0), (3, (), 1), (3, (), 2), (3, (0, 1, 2), 1), (4, (0,), 3), (4, (3, 1), 3), (4, (), 1), (0, (), 0)):
            case(['fgpoke %x %x %s %x' % (*n, at, ask), 'fgshapes %x %x' % (n[0], count), *['fgshape %x %x' % (n[0], k) for k in gone],
                  *(['fgpoke %x %x 5a0 1' % n] if at == '594' else []), 'fgset 0 %x 1 %s 0' % (n[0], ALL), 'fgdraw 0 1'])
        # one of each of its arrays gone, then all of them
        for gone in ((0,), (1,), (2,), (3,), (0, 1, 2, 3)):
            case(['fgpoke %x %x %s 5' % (*n, at)] + ['fgpart %x 5 %x' % (n[0], k) for k in gone] + (['fgpoke %x %x 5a0 1' % n] if at == '594' else []) +
                 ['fgset 0 %x 1 %s 0' % (n[0], ALL)])
        # started again and again: what it had its commands in goes back
        case(['fgpoke %x %x %s 5' % (*n, at)] + (['fgpoke %x %x 5a0 1' % n] if at == '594' else []) + ['fgroom', 'fgset 0 %x 1 %s 0' % (n[0], ALL), 'fgroom'] +
             ['fgemit 0 %x %x %x 0 1 7' % (len(file.sets[n[0]]) - 1 - n[1], *n), 'fgroom'] * 2 + ['fgmake 0 0 40 0', 'fgmake 0 0 400 0', 'fgroom', 'fgmake 0 0 1000 1', 'fgroom'])
    case(['fgpoke 0 0 208 80000000', 'fgset 0 0 0 %s 0' % ALL])   # a size of -0, to which 0 is added
    # The matrix they start with made by the first of them; curves, but none in the list
    case(['fgguard', 'fgset 0 0 0 %s 0' % ALL])
    n, i = first(lambda e: file.w(e + 0x140), 0)
    table = file.w(0x24) + file.w(file.sets[n][i] + 0x13C)   # its curves
    at = lambda off: (table + off - file.sets[n][i]) & 0xFFFFFFFF
    case(['fgpoke %x %x %x 0' % (n, i, at(4)), 'fgset 0 %x 0 %s 0' % (n, ALL)])
    # What the original goes past
    case(['fgset 0 ffffffff 0 %s 0' % ALL], 'ours@111f8c')
    case(['fgset 0 0 0 %s 0 16' % ALL], 'ours@111f40')
    case(['fgset 0 0 9a %s 0' % ALL], 'ours@112d34')
    case(['fgcount 0 11', 'fgset 0 0 0 %s 0' % ALL], 'ours@1121b8')
    case(['fgpoke 0 0 0 3', 'fgset 0 0 0 %s 0' % ALL], 'ours@11254c')
    case(['fgpoke 0 0 544 ffff', 'fgset 0 0 0 %s 0' % ALL], 'ours@1132e0')
    # one curve more than there is room for, each the first
    case(['fgpoke %x %x %x 1a' % (n, i, at(4)), 'fgpoke %x %x %x 0' % (n, i, at(0x18)), 'fgset 0 %x 0 %s 0' % (n, ALL)], 'ours@113be0')
    case(['fgfull', 'fgset 0 %x 1 %s 0' % (a[0], ALL)], 'fault@10e4d8')
    startup_run.run(c, 'effect_start', cases, functions=FUNCTIONS, waive=WAIVE, start=START)
