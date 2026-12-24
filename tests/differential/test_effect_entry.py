"""An effect a link has going (0x00111AA0, 0x004A2934, 0x004A2828 and 0x004A323C in src/game/effect/effect_played.cpp; docs/effects.md, "An
effect started"), against the original after the whole start, with the player's own files of links and effects: where each effect there is
is put, and effects started, stepped and drawn as their things come into view and go out of it, stand on other ground and have them ended.
tests/objects/startup_effect_entry.py has the operations: every member of the links, their entries and the effect system is compared."""
import os
import random
import struct
import sys

import startup_run
import test_effect_particles as tp

from check import test
from test_startup import NORMAL, WHOLE_START

ME = ['tests/differential/test_effect_entry.py', 'tests/differential/test_effect_particles.py', 'tests/differential/test_startup.py']
FUNCTIONS = [(0x00111AA0, 440), (0x004A2828, 268), (0x004A2934, 1000), (0x004A323C, 1220)]
START = WHOLE_START + ['fdblock 0', 'fgfill', 'fxstate 0', 'jheap 100000', 'fjread']
F = lambda v: '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
NOBODY = 'ffffffff'
ODD = ['0', '80000000', '7fc00000', '7f800000', 'ff800000', '1', F(1.0), F(-2.5), F(3e30), F(1e-30)]


class Links:
    """The player's file of links: each user's name, and what it has."""
    def __init__(self):
        sys.path.insert(0, os.path.join(str(tp.tf.ROOT), 'tools'))
        import szs_reader
        archive = szs_reader.open_dump(os.environ['ALBW_DUMP']).open_szs('US/RegionBoot.szs')
        self.d = next(d for d in (bytes(archive.read(e)) for e in archive.entries) if d[:4] == b'eflk')
        w = self.w
        self.users = {}
        for u in range(w(8)):
            h = w(0x10 + 8 * u)
            calls = h + 0x1C
            groups = calls + (0x68 + 4 * w(h + 0x18)) * w(h + 4)
            values = groups + 0x14 * w(h + 0xC)
            self.users[self.text(w(0xC) + w(0x14 + 8 * u))] = (
                [calls + 0x68 * i for i in range(w(h + 4))], [groups + 0x14 * i for i in range(w(h + 0xC))], [values + 0x3C * i for i in range(w(h + 8))])

    def w(self, at):
        return struct.unpack_from('<I', self.d, at)[0]

    def text(self, at):
        return self.d[at:self.d.index(b'\0', at)].decode()

    def group(self, user, c):
        """The first group that has a call, and what to ask it for."""
        calls, groups, _ = self.users[user]
        for i, g in enumerate(groups):
            first, last = struct.unpack_from('<2h', self.d, g + 0x10)
            if first <= c <= last:
                return i
        return None

    def pick(self, most=3):
        """Some of the calls of each kind."""
        kinds = {}
        for name, (calls, _, _) in self.users.items():
            for i, c in enumerate(calls):
                b = self.d
                for kind in ((0x30, b[c + 0x30], b[c + 0x31], b[c + 0x32]), (0x37, b[c + 0x37]), ('ahead', struct.unpack_from('<h', b, c + 0x38)[0])):
                    if self.group(name, i) is not None:
                        kinds.setdefault(kind, []).append((name, i))
        out = []
        for kind in sorted(kinds, key=str):
            all_ = kinds[kind]
            out += [a for a in (all_[k * (len(all_) - 1) // max(most - 1, 1)] for k in range(most)) if a not in out]
        return out


def put(links):
    """Every call there is put where it goes, and for each value one of its thing's."""
    out = []
    for n, (name, (calls, _, values)) in enumerate(links.users.items()):
        ops = ['fjlink 0 %s %s %s %s' % (name, *(('n', '1', '2')[n % 3], ('n', '3')[n % 2], ('n', '4', '5')[n // 3 % 3]))]
        ops += ['fjput 0 %x n' % c for c in range(len(calls))]
        ops += ['fjput 0 %x %x' % (v % len(calls), v) for v in range(len(values)) if calls]
        out.append(ops)
    return out


def drawn_places(seed):
    """Calls and values of the test's own numbers, some that are none, put on every kind of place."""
    r = random.Random(seed)
    odd = lambda: r.choice(ODD) if r.random() < 0.25 else F(r.uniform(-4, 4))
    ops = ['fjplace %x %x' % (i, r.randrange(1, 1 << 24)) for i in range(8)]
    ops += ['fjplace %x %x %x %s' % (i, r.randrange(1 << 24), r.randrange(12), r.choice(ODD)) for i in range(6, 8)]
    ops += ['fjlink 0 EnemyHagureBoss %s %s %s' % (r.choice('n16'), r.choice('n2'), r.choice('n37'))]
    for _ in range(60):
        ops += ['fjcall 0 1 30 %x' % (r.randrange(5) | r.randrange(2) << 8 | r.randrange(2) << 16 | 0xFF000000)]
        ops += ['fjcall 0 1 %x %s' % (off, odd()) for off in range(0x3C, 0x58, 4) if r.random() < 0.6]
        ops += ['fjat 0 1 %s %s' % r.choice((('n', 'n'), ('n', '4'), ('5', 'n'), ('6', '7'), ('7', 'n')))]
        ops += ['fjvalue 0 2 18 %x' % r.choice((0, r.randrange(0x100), 1 << r.randrange(8)))]
        ops += ['fjvalue 0 2 %x %s' % (off, odd()) for off in range(0x20, 0x3C, 4) if r.random() < 0.6]
        ops += ['fjval 0 2 %s' % r.choice('n0156')]
        ops += ['fjput 0 1 2', 'fjput 0 1 n']
    return ops


def lived(links, name, c):
    """An effect from its start on: seen, not seen, seen again, moved, told to end while it isn't seen."""
    asks = ['fjcall 0 %x %x %x' % (c, off, v) for off, v in ((0xC, 7), (0x14, 5), (0x1C, 3))]   # so that it fits best
    return ['fgfill', 'fjlink 0 %s 1 n 2' % name] + asks + [
        'fjstart 0 %x 7 5 3' % links.group(name, c), 'fjstep 0', 'fjdraw 0 2', 'fjplace 1 %x' % (c + 77), 'fjplace 2 %x' % (c + 78), 'fjstep 0', 'fjdraw 0 2',
        'fjword 0 42 1', 'fjstep 0', 'fjdraw 0 1', 'fjstep 0', 'fjword 0 42 0', 'fjstep 0', 'fjdraw 0 1', 'fjstep 0', 'fjword 0 42 1', 'fjentry 0 3c 8', 'fjstep 0']


def asked(links, seed):
    """What an entry may be asked for in a row, with its call's own bytes changed."""
    r = random.Random(seed)
    user = r.choice(['PlayerObject', 'EnemyHinox', 'MapField', 'EnemyBiri', 'ObjTriForce'])
    calls, groups, values = links.users[user]
    ops = ['fjlink 0 %s 1 %s 2' % (user, r.choice('n3')), 'fjlink 1 %s n n n' % user]
    ops += ['fjdeaf'] * (seed % 5 == 4) + ['fjunmade'] * (seed % 4 == 1)
    made = 0
    for _ in range(36):
        k, c, n = r.randrange(2), r.randrange(len(calls)), r.random()
        g = links.group(user, c)
        if g is None:
            continue
        e = r.randrange(made) if made else 0
        if n < 0.4 or not made:
            ops += ['fjgroup 0 %x c %x' % (g, r.randrange(2)), 'fjcall 0 %x 34 %x' % (c, r.randrange(4) << 24 | r.randrange(2)),
                    'fjcall 0 %x 30 %x' % (c, r.randrange(5) | r.randrange(2) << 8 | r.randrange(2) << 16 | r.choice((0xFF, 0xFF, 3)) << 24),
                    'fjcall 0 %x 38 %x' % (c, r.choice((0, 0, 5, 0xFFFF)))]
            ops += ['fjcall 0 %x %x %x' % (c, off, r.choice((-1, 0, 1)) & 0xFFFFFFFF) for off in (0xC, 0x14)]
            ops += ['fjstart %x %x %x %x %x%s' % (k, g, r.randrange(2), r.randrange(2), r.randrange(3), ' %x' % r.randrange(len(values)) if values and r.random() < 0.4 else '')]
            made += 1
        elif n < 0.5:
            ops.append('fjword %x 42 %x' % (k, r.randrange(2)))
        elif n < 0.6:
            ops.append('fjword %x %x %x' % (k, r.choice((0x24, 0x28)), r.randrange(-1, 2) & 0xFFFFFFFF))
        elif n < 0.65:
            ops.append('fjword %x 34 %x' % (k, r.randrange(12)))
        elif n < 0.75:
            ops += ['fjentry 0 %x %s' % (0x28 + 4 * i, r.choice(ODD)) for i in range(4)] + ['fjentry 0 3c b1', 'fjcolor 0']
        ops += ['fjstep %x' % k] if n < 0.9 else ['fjstep 0', 'fjstep 1']
    return ops


def one(b37, endless=0):
    """An effect of a call of these, going."""
    return ['fjlink 0 PlayerObject 1 n 2'] + ['fjcall 0 0 %x %x' % (off, v) for off, v in ((0xC, 7), (0x14, 5), (0x1C, 3), (0x34, b37 << 24 | endless))] + [
        'fjgroup 0 {g} c %x' % endless, 'fjstart 0 {g} 7 5 3', 'fjstep 0']


# The object at the pool's +0x38 always says yes (0x004A274C); the identity is made once, and the guard asked for only when it isn't
WAIVE = [(0x111B24, 'held'), (0x111B6C, 'held')]
# The set is there, is its own and has emitters alive since 0x004A2BBC to 0x004A2C14
WAIVE += [(0x4A2C88, 'held'), (0x4A2C98, 'held'), (0x4A2CA4, 'failed')]
# A way to go by past the five there are: the original goes on with what its stack held; ours as it is (FIX (A)). Then the table's own words
WAIVE += [(0x4A3550, 'failed'), (0x4A3554, 'run')] + [(a, 'run') for a in range(0x4A355C, 0x4A356C, 4)]


@test('effect_entry', sources=startup_run.SOURCES + ME)
def effect_entry(c):
    links = Links()
    cases = []
    case = lambda ops, *stop: cases.append((NORMAL, START + ops, *stop))
    all_ = put(links)
    for i in range(6):
        case([o for ops in all_[i::6] for o in ops])
    for seed in range(8):
        case(drawn_places(seed))
    for name, n in links.pick():
        case(lived(links, name, n))
    for seed in range(40):
        case(asked(links, seed))
    # A set that is another's by now, or none: while its thing isn't seen, as the ground changes, and as it is told to end
    given = lambda ops: case([o.replace('{g}', '%x' % links.group('PlayerObject', 0)) for o in ops])
    for gone in ('fjentry 0 24 7777', 'fjentry 0 20 n'):
        for b37 in range(4):
            given(one(b37) + [gone, 'fjstep 0', 'fjstep 0'])
            given(one(b37) + [gone, 'fjword 0 42 1', 'fjstep 0', 'fjstep 0'])
            given(one(b37) + [gone, 'fjword 0 42 1', 'fjentry 0 3c 8', 'fjone 0', 'fjstep 0'])
            given(one(b37, 1) + [gone, 'fjword 0 24 2', 'fjone 0', 'fjstep 0'])
    # Waiting for a ground that fits, then told to end; one whose set no file has, started again
    given(one(2, 1) + ['fjentry 0 c n', 'fjentry 0 3c 48', 'fjone 0'])
    given(one(2, 1) + ['fjentry 0 c n', 'fjentry 0 3c 40', 'fjword 0 24 2', 'fjone 0', 'fjword 0 24 7', 'fjone 0'])
    given(one(2) + ['fjcall 0 0 24 ffff0000', 'fjentry 0 3c 4', 'fjone 0', 'fjone 0'])
    given(one(2) + ['fjentry 0 3c 9', 'fjone 0', 'fjone 0'])   # told to end while it is seen
    # The call found again by all three of the link's; told to end while its emitters are still wanted
    for light in (3, 4):
        given(one(2, 1) + ['fjword 0 24 7', 'fjword 0 28 5', 'fjword 0 2c %x' % light, 'fjentry 0 c n', 'fjentry 0 3c 40', 'fjone 0', 'fjone 0'])
    given(one(2) + ['fjentry 0 3c c', 'fjone 0', 'fjone 0'])
    given(one(3) + ['fjword 0 42 1', 'fjentry 0 3c c', 'fjone 0', 'fjone 0'])
    # Its color alone, its alpha alone, both and none; with no set, and nobody's
    given(one(2) + [o for v in (0x10, 0x20, 0x30, 0) for o in ('fjentry 0 28 %s' % F(0.5 + v), 'fjentry 0 34 %s' % F(0.25 + v), 'fjentry 0 3c %x' % v, 'fjcolor 0')] +
          ['fjentry 0 20 n', 'fjentry 0 3c 30', 'fjcolor 0'])
    given(one(2) + ['fjentry 0 18 n', 'fjentry 0 3c 10', 'fjcolor 0'])
    startup_run.run(c, 'effect_entry', cases, functions=FUNCTIONS, waive=WAIVE, start=START)
