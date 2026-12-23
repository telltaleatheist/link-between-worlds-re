"""What can hit Link: the object with the six shapes around him (src/game/player/hit_receiver.cpp), made, moved with his joints and
his state and taken apart, against the original in Unicorn after main. docs/link.md, "What can hit Link"."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_actor_life import BOOT, b, record, world  # noqa: E402
from test_stage_file import NORMAL  # noqa: E402

ME = ['tests/differential/test_link_hit_shapes.py', 'tests/differential/test_actor_life.py', 'tests/differential/test_stage_file.py',
      'tests/objects/byaml_file.py']
FUNCTIONS = [(0x003623F8, 1040), (0x00361C34, 880), (0x00362808, 40), (0x003623E8, 16), (0x00432F48, 44), (0x00433694, 56), (0x004EDEA0, 60), (0x004D8054, 80),
             (0x0052E860, 64), (0x0052EEA4, 96), (0x0053ECB4, 28), (0x0053ECF8, 28), (0x0054012C, 108), (0x004D80A4, 72), (0x0068B294, 72)]
OWN_FIELD = 'the address of a field of its own against 0'
DEAD = [(0x00362640, 'held')]   # OWN_FIELD
STATES = 178
SWIM_DIVE, DASH_BREAK = 0x42, 0x46
FREE, WALLED = 0x3F800000, 0
SPECIAL = ('NAN', '-NAN', 'INF', 0.0, -0.0, 1e-41, -1e-41, 3e38, -3e38, 1e-30)


def actors():
    """His number's actor is 1 in the room 0, or 400002 in the room 1."""
    return world() + ['lvunits 2', record(), 'lvspawn 2', record(room=1), 'lvspawn 2']


class Draw:
    def __init__(self, seed):
        self.rng = random.Random(seed)

    def plain(self):
        return self.rng.uniform(-60, 60)

    def any(self):
        return self.rng.choice(SPECIAL) if self.rng.random() < 0.3 else self.plain()

    def around(self, value):
        """His place, the way he faces and where his joints are."""
        r = self.rng
        return ['htat %s %x' % (b(value(), value(), value()), r.getrandbits(32)),
                'htjoint c %x %s' % (r.randrange(32), b(value(), value(), value())),
                'htjoint h %x %s' % (r.randrange(32, 64), b(value(), value(), value())),
                'htwall %s' % b(value()), 'htdash %s' % b(value(), value()), 'hthearts %x %x' % (r.randrange(60), 4 * r.randrange(3, 21))]


def state(number, frames=5, free=FREE):
    return 'htstate %x %x %x' % (number & 0xFFFF, frames, free)


def made(case):
    """Made for a Player who is among the actors, or is not; with others in the same lists; and taken apart."""
    d = Draw(1)
    for number in (1, 0x400002, 9, 0, 0x400001):
        for value in (d.plain, d.any, d.any, d.any):
            others = ['lvtarget %x %x ffffffff 9 1 0 0 %s' % (k, l, b(0, 0, 0, 0, 0, 0)) for k, l in ((0, 8), (1, 14), (2, 0))]
            case(actors() + others + ['htwho %x' % number] + d.around(value) + ['htmake', state(0), 'htstep', 'htfound', 'htstep', 'lvtarget 3 8 ffffffff 9 1 0 0 ' +
                                                                                b(0, 0, 0, 0, 0, 0), 'htdrop', 'htmake', 'htdrop'])
    case(actors() + ['htwho 1', 'htmake none'], 'fault@362434')
    case(actors() + ['htwho 1', 'lvmgr 0', 'htmake'], 'fault@10f1dc')
    case(actors() + ['htwho 1', 'lvgone actors', 'htmake'], 'fault@52fba8')
    case(actors() + ['htwho 0', 'lvgone actors', 'htmake'])


def every_state(case):
    """Every state there is, and numbers past them, with his joints somewhere else each time: free, then a painting."""
    d = Draw(2)
    for free in (FREE, WALLED):
        for part in range(4):
            ops = actors() + ['htwho 1'] + d.around(d.plain) + ['htmake']
            for s in list(range(part, STATES, 4)) + [-1, 0x7FFF, -0x8000 + 0x2C]:
                ops += d.around(d.plain) + [state(s, d.rng.randrange(5), free), 'htstep']
            case(ops)


def drawn(case):
    """Places and joints that do not compare or are lost, in the states told apart and beside them."""
    d = Draw(3)
    for free in (FREE, WALLED, 0x3F800001, 0xBF800000, 0x7FC00000):
        ops = actors() + ['htwho 400002'] + d.around(d.plain) + ['htmake']
        for i in range(60):
            s = d.rng.choice((0, 0x2B, 0x2C, 0x41, SWIM_DIVE, 0x43, 0x44, 0x45, DASH_BREAK, 0x47, 0x95, 0x96, 0x97, 0x98))
            ops += d.around(d.any) + [state(s, d.rng.choice((0, 1, 2, 3)), free), 'htstep']
        case(ops)


def dash_break(case):
    """When he can be touched in DashBreak: by the action's two heights, his own and its frames."""
    d = Draw(4)
    ops = actors() + ['htwho 1'] + d.around(d.plain) + ['htmake']
    for feet in (0, -1, 'NAN'):
        for p, q in ((1, 1), (1, 0.5), (0, 1), (2, 3), (0.999, 1), (1.001, 2), ('NAN', 1), (1, 'NAN'), (-5, 'NAN'), (-0.0, 0.0), (0.0, -0.0)):
            for frames in (0, 1, 2, 3, 0x80000000, 0xFFFFFFFF):
                ops += ['htat %s 0' % b(1, feet, 2), 'htdash ' + b(p, q), state(DASH_BREAK, frames), 'htstep']
    case(ops)


def small(case):
    """Whether his hearts are low, for every number of hearts there is and is not; and a place moved along the ground."""
    ops = actors() + ['htwho 1']
    for most in list(range(0, 0x60)) + [0x80, 0x8C, 0xFF]:
        for now in (0, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0x80, 0xFF):
            ops += ['hthearts %x %x' % (now, most), 'htlow']
    d = Draw(5)
    for i in range(400):
        v = d.any if i % 2 else d.plain
        ops += ['htmove %s %x %s' % (b(v(), v(), v()), d.rng.choice((0, 0x40000000, 0x80000000, 0xC0000000, d.rng.getrandbits(32))), b(v()))]
    case(ops)


def missing(case):
    """What he hasn't: the original faults where it reads it, and only then."""
    d = Draw(6)

    def at(gone, stop, s=0, free=FREE, first=()):
        case(actors() + ['htwho 1'] + d.around(d.plain) + ['htmake', state(s, 5, free)] + list(first) + ['htgone ' + gone, 'htstep'], stop)

    near = ['htat %s 0' % b(0, 0, 0), 'htdash ' + b(0, 1)]
    for gone, stop in (('model', 0x53ECB4), ('instance', 0x53ECBC), ('skeleton', 0x53ECC4), ('joints', 0x361C74), ('machine', 0x52E868)):
        for free in (FREE, WALLED):
            at(gone, 'fault@%x' % stop, free=free)
    at('action', 'fault@540154', DASH_BREAK)
    at('feet', 'fault@540170', DASH_BREAK, first=near)
    at('wall', 'fault@361ebc', free=WALLED)
    at('action', None)
    at('action', None, DASH_BREAK, WALLED)
    at('feet', None, DASH_BREAK, first=['htdash ' + b(2, 1)])
    at('wall', None)


def hit_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, BOOT + list(ops), stop))

    for f in (made, every_state, drawn, dash_break, small, missing):
        f(case)
    return out


@test('link_hit_shapes', sources=startup_run.SOURCES + ME)
def link_hit_shapes(c):
    """What can hit Link: every byte of the object with its shapes and its two targets, and the collision's lists, after each step."""
    startup_run.run(c, 'link_hit_shapes', hit_cases(), dead=DEAD, functions=FUNCTIONS)
