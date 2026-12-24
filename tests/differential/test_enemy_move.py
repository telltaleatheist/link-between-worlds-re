"""An enemy moved by its speed, put on the ground, kept out of walls and pushed out of others (src/game/enemies/enemy_move.cpp,
src/game/actor/placed_move.cpp; docs/enemies.md, "How one moves"), against the original in Unicorn: the class alone, made as enemy_made's is, stepped over the
player's own collision files and over made-up floors, walls, slopes and others. After each step every byte of it, and in order whom it told of what."""
import math
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_collision import ONE, words  # noqa: E402
from test_collision_hits import aim  # noqa: E402
from test_collision_rooms import Floors, file_of  # noqa: E402
from test_collision_shapes import WIDE  # noqa: E402
from test_collision_tree import ALL, LARGEST, NAN, NORMAL, SPECIAL  # noqa: E402
from test_enemy_made import KINDS, NONE, ready, spec  # noqa: E402

ME = ['tests/differential/test_enemy_move.py', 'tests/differential/test_enemy_made.py', 'tests/differential/test_collision_hits.py',
      'tests/differential/test_collision_rooms.py', 'tests/differential/test_collision_ball.py', 'tests/differential/test_collision_gather.py',
      'tests/differential/test_collision_moved.py', 'tests/differential/test_collision_pairs.py', 'tests/differential/test_collision_shapes.py',
      'tests/differential/test_collision_line.py', 'tests/differential/test_collision_tree.py', 'tests/differential/test_collision.py',
      'tests/differential/test_actor_life.py', 'tests/differential/test_link_body.py', 'tests/differential/test_link_models.py',
      'tests/differential/test_stage_file.py', 'tests/objects/kcl_file.py', 'tools/szs_reader.py']
# The functions without the words that stand between their instructions.
MOVE, EASE, OUT, BELOW = (0x004F48F0, 0xAC), (0x004F7D3C, 0xB0), (0x0014FA44, 0x98), (0x005211A0, 0x18)
STAND = [(0x004F5588, 0x40C), (0x004F59B4, 0x208)]
BALLS = [(0x0014EEC8, 0x1D4), (0x0014F5A8, 0x1D4), (0x0014FFEC, 0x1C8), (0x001503F4, 0x1C8)]
# Its fields: where each is, and how many words it has.
FIELDS = {'room': (0x54, 1), 'number': (0x2CC, 1), 'was': (0x368, 3), 'told': (0x397, 1), 'layers': (0x3B8, 1), 'at': (0x3D0, 3), 'way': (0x3DC, 3), 'angle': (0x3E8, 1), 'middle': (0x4B8, 3),
          'wanted': (0x4C4, 1), 'radius': (0x4C8, 1), 'share': (0x4CC, 1), 'turn': (0x4FC, 1), 'angle2': (0x500, 1), 'turn2': (0x504, 1), 'sunk': (0x57C, 1), 'sinks': (0x580, 1),
          'others': (0x588, 1), 'mask': (0x58C, 1), 'pushes': (0x590, 3), 'how': (0x59C, 1), 'bits': (0x5A0, 1), 'small': (0x656, 1), 'keeps': (0x657, 1), 'first': (0x748, 4),
          'second': (0x758, 4), 'points': (0x768, 1), 'stood': (0x76C, 1), 'push': (0x79C, 3), 'extra': (0x7A8, 3), 'mode': (0x7FC, 1)}
STANDS, PUSHED, FAR, SINKS = 0x10, 0x20, 0x400000, 0x1000000
KIND = 'WirtBody'
# What each step sets out from unless it says otherwise: a little into the ground, 0.4 wide, going nowhere.
STILL = {'at': (0.0, -0.02, 0.0), 'was': (0.0, 0.0, 0.0), 'way': (0.0, 0.0, 0.0), 'extra': (0.0, 0.0, 0.0), 'layers': 0x3F, 'middle': (0.0, 0.4, 0.0), 'wanted': 0.4, 'radius': 0.4,
         'share': 1.0, 'sunk': 0.0, 'others': 1, 'mask': ALL, 'how': STANDS, 'bits': 0x3000, 'small': 0, 'keeps': 0, 'points': 0, 'stood': 0, 'mode': 0, 'told': 0}


def put(**fields):
    out = []
    for name, v in fields.items():
        at, n = FIELDS[name]
        v = v if isinstance(v, (tuple, list)) else (v,)
        assert len(v) == n, name
        out += ['%x %s' % (at + 4 * i, words(x) if isinstance(x, float) else '%x' % (x & ALL)) for i, x in enumerate(v)]
    return 'em put ' + ' '.join(out)


def shaped(m23=0):
    """The profile of its kind with four balls for its shapes; `m23` 0: the models of one take the ground's colors."""
    return 'lvprof %x %x 0 0' % (KINDS[KIND][0], m23) + ' 6,3f000000,3f000000,3f000000' * 4


def here(*more, m23=0, second=0):
    """An enemy made, with two shapes for what it stands in, or one, among nothing yet."""
    return ready(KIND, shaped(m23), room=0) + [spec(4, 0, (0, 0, 0, NONE, second)), 'en make', 'col on', 'col mem', 'col link 0', 'col rooms', 'em on'] + list(more)


def box(i, at, size, turn=ONE, layer=1, room=0, kind=0):
    """A collider with a box."""
    return ['col bare', 'col plain %x 8 %x 0 0 ' % (i, 0x20 | kind) + words(*WIDE, *at, *size, *turn), 'col as %x %x 1 %x 0' % (i, 5 + i, i), 'col room %x %x' % (i, room & 0xFFFF), 'col last %x %x' % (i, layer)]


def leaning(angle):
    c, s = math.cos(angle), math.sin(angle)
    return [c, -s, 0.0, s, c, 0.0, 0.0, 0.0, 1.0]


# A floor whose top is at 0, a wall at x 2, a slope up from x -2, a low roof over z 4 on, a step at z -2, a roof of the kind 5 over x 6, and
# past x 8 nothing
SCENE = box(0, (0.0, -0.5, 0.0), (16.0, 1.0, 16.0)) + box(1, (2.5, 2.0, 0.0), (1.0, 4.0, 16.0), layer=2) + box(2, (-4.0, 0.0, 0.0), (6.0, 1.0, 16.0), leaning(-0.5), layer=0) + box(
    3, (0.0, 1.5, 6.0), (4.0, 1.0, 4.0), layer=5) + box(4, (0.0, 0.1, -4.0), (4.0, 0.2, 4.0), layer=3, room=NONE) + box(
    5, (6.0, 1.8, 0.0), (2.0, 1.0, 4.0), kind=5)
STEPS = ['em move', 'em stand']
# A height that isn't below the world, where one is taken away
HIGH = [v for v in SPECIAL if v <= 0xC2960000]
# Radii with which the floor pushes one that far down
WIDEST = (LARGEST, 0x4F000000)


def near(value):
    """The number and those a step of a float to each side."""
    v, = struct.unpack('<I', struct.pack('<f', value))
    return [v - 1, v, v + 1]


def moves(r):
    """0x004F48F0, 0x004F7D3C and 0x005211A0: drawn, and each number that does not compare."""
    ops = []
    drawn = lambda: r.choice(SPECIAL) if r.random() < 0.15 else r.uniform(-3, 3)
    for k in range(120):
        three = lambda: [drawn() for _ in range(3)]
        ops += [put(at=three(), way=three(), extra=three(), angle=r.getrandbits(32), turn=r.getrandbits(32), angle2=r.getrandbits(32), turn2=r.getrandbits(32)),
                'em reacts %x ' % r.choice((0, 0, 1, 7, 0xFF)) + words(*three()), 'em move']
    ops.append('em reacts 0 0 0 0')
    sizes = [0.4, 0.2, *near(0.2), 0.5, 1.0, -0.4, *SPECIAL]
    for wanted in sizes:
        for radius in sizes:
            ops += [put(wanted=wanted, radius=radius, middle=(1.0, 2.0, 3.0), small=0, keeps=0), 'em ease']
    for small, keeps in ((1, 0), (0xFF, 0), (1, 1), (0, 1)):
        for wanted in sizes:
            ops += [put(wanted=wanted, radius=0.7, middle=(1.0, 2.0, 3.0), small=small, keeps=keeps), 'em ease']
    ops += [put(wanted=0.9, radius=0.3, small=0)] + ['em ease'] * 20 + [put(wanted=0.25)] + ['em ease'] * 20
    return ops + ['em below %x' % v for v in near(-75.0) + SPECIAL + [0xC2C80000, 0x42960000, 0x3F800000]]


def compared():
    """The ground: each of its compares, a step of a float to each side and with what does not compare."""
    ops = []

    def case(says='1 100 0 0 0 0', **fields):
        ops.extend(['em says ' + says, put(**dict(STILL, **fields)), 'em stand'])
    rising, falling = dict(at=(0.0, 0.3, 0.0)), dict(at=(0.0, -0.1, 0.0))
    both = dict(points=3, first=(0.5, 0.3, 0.4, 0.0), second=(0.8, -0.3, 0.6, 0.2))
    bases = [{}, rising, falling, dict(rising, **both), dict(falling, **both)]
    for base in bases:
        for how in (STANDS, STANDS | FAR, STANDS | SINKS, 0, SINKS):
            for wanted in (0.4, 0.6):
                case(how=how, wanted=wanted, **base)
        for v in SPECIAL + near(0.4) + near(0.55) + near(0.2):
            case(radius=v, **base)
            case(wanted=v, **base)
            if v not in WIDEST:   # so wide that the floor pushes it out of the world: enemy_move_stops
                case(radius=v, wanted=v, **base)
            if 'at' in base:
                case(**dict(base, was=(0.0, v, 0.0)))
                case(**dict(base, was=(0.0, v, 0.0), how=STANDS | FAR))
                for y in SPECIAL[:6] * (v in HIGH or v < 0x7F800000):
                    case(**dict(base, was=(0.0, y, 0.0), at=(0.0, v, 0.0)))
        for mode in (0, 1, 2, 3):
            for bits in ('0', '40000', '40100', '100', '400', '8000', '1000000', '10000000', 'ffffffff'):
                case(says='1 %s 0 0 0 0' % bits, mode=mode, **base)
                case(says='0 %s 0 0 0 0' % bits, mode=mode, **base)
    # As it rises, 0.7 of the radius parts what is far
    for y in near(0.28) + near(0.2800000309944153) + [0.27, 0.29]:
        case(at=(0.0, y, 0.0))
        for mask in (0x1F, ALL):
            case(at=(6.0, y, 0.0), was=(6.0, 0.0, 0.0), mask=mask)
            case(at=(6.0, y, 0.0), was=(6.0, 0.0, 0.0), mask=mask, how=STANDS | FAR)
    # Going down and left higher than it was: how fast, and where
    for y in [-0.05, 0.0, -0.0, 1e-30, -1e-30] + HIGH:
        case(says='1 40000 0 0 0 0', at=(0.0, y, 0.0))
        case(says='1 40000 0 0 0 0', at=(0.0, y, 0.0), was=(0.0, 0.1, 0.0))
        case(says='1 40000 0 0 0 0', at=(1.7, y, 0.0), was=(1.7, 0.02, 0.0))
    # The points: which are there, how high the first is as it rises, and where one is no higher than 2
    for points in (1, 2, 3, 4, 0xFF):
        for base in (rising, falling, {}):
            case(**dict(both, points=points, **base))
    for v in SPECIAL + near(0.3) + near(0.0) + near(1.0) + near(2.0) + near(0.9) + [1.2, 1.7, -1.0]:
        for base in (rising, falling, {}):
            case(points=1, first=(0.5, 0.0, v, 0.0), **base)
            case(points=2, second=(0.9, 0.0, v, 0.0), **base)
            case(points=1, first=(v, 0.0, 1.1, 0.0), **base)
            case(points=1, first=(v, 0.0, 0.2, 0.0), **base)
    # On ground for how long, and how far it is in
    for stood in (0, 1, 0x7F, 0x80, 0x81, 0xFF):
        for bits in ('100', '0'):
            case(says='1 %s 0 0 0 0' % bits, stood=stood)
            case(says='1 %s 0 0 0 0' % bits, stood=stood, at=(0.0, 0.01, 0.0))
    for sunk in SPECIAL + near(-0.25) + [-0.1, 0.3]:
        for bits in ('100', '8100'):
            case(says='1 %s 0 0 0 0' % bits, sunk=sunk, how=STANDS | SINKS)
    ops.append('em says')
    return ops


def drawn(r, n, special=0.0):
    """Drawn steps about the scene, what it is told answered anew each time."""
    ops = []
    spoil = lambda v, of=SPECIAL: r.choice(of) if r.random() < special else v
    for _ in range(n):
        at = [r.choice((r.uniform(-6, 3), 1.6, -1.0)), r.choice((0.0, r.uniform(-0.3, 1.0), r.uniform(0, 3))), r.uniform(-6, 6)]
        was = [v + r.choice((0.0, r.uniform(-0.3, 0.3), r.uniform(-0.3, 0.3))) for v in at]
        radius = r.choice((0.4, 0.4, 0.3, 0.6, 1.1))
        point = lambda: [r.uniform(0.1, 1.2), r.uniform(-0.6, 0.6), r.uniform(-0.2, 1.7), r.uniform(-0.6, 0.6)]
        says = []
        for _ in range(r.randint(1, 5)):
            says += [r.random() < 0.8, r.choice((0x100, 0x400, 0x40000, 0x40100, 0x8100, r.getrandbits(32))), r.choice((0, 0x80, r.getrandbits(32))), r.random() < 0.3, r.random() < 0.3, r.getrandbits(24)]
        ops += ['em says ' + ' '.join('%x' % v for v in says),
                put(at=[spoil(v, HIGH) if k == 1 else v for k, v in enumerate(at)], was=[spoil(v) if k == 1 else v for k, v in enumerate(was)], radius=spoil(radius),
                    wanted=spoil(r.choice((radius, radius, 0.5))), middle=(0.0, r.choice((radius, radius, 0.2)), 0.0), small=r.random() < 0.2, keeps=r.random() < 0.2, first=[spoil(v) for v in point()],
                    second=[spoil(v) for v in point()], points=r.choice((0, 0, 1, 2, 3)), how=STANDS | r.choice((0, FAR)) | r.choice((0, SINKS)), mask=r.choice((ALL, ALL, 1, 0x60, 0)),
                    mode=r.randrange(4), told=r.getrandbits(8), sunk=spoil(r.uniform(-0.3, 0.0)), stood=r.choice((0, 5, 0x80)), bits=r.getrandbits(32), layers=r.choice((0x3F, 0x3F, 7, 0)),
                    room=r.choice((0, 0, 0, 0xFF, 1)), way=[r.uniform(-0.2, 0.2) for _ in range(3)], extra=[r.uniform(-0.1, 0.1) for _ in range(3)])]
        ops += r.choice((['em stand'], ['em stand'], STEPS, ['em frame 3']))
    return ops


def told():
    """One ball, by each of the four: what it says of the ground to its effects and its models' colors."""
    ops = [put(**STILL)]
    for bits in (0, 0x80, 0xFFFFFFFF):
        for water, lava in ((0, 0), (1, 0), (0, 1), (1, 1)):
            for told_ in range(8):
                ops += ['em says 1 100 %x %x %x 30201' % (bits, water, lava), put(told=told_), 'em ball %x %s ffffffff ' % ((told_ + water + 2 * lava) % 4, words(0.4)) + words(0.0, 0.3, 0.0)]
    for k in range(4):
        ball = 'em ball %x %s ffffffff ' % (k, words(0.4))
        for told_ in (0, 1, 2, 4, 5, 7):
            for water, lava in ((0, 0), (1, 0), (0, 1)):
                ops += ['em says 1 100 80 %x %x 30201' % (water, lava), put(told=told_), ball + words(0.0, 0.3, 0.0)]
            ops += ['em says 1 100 0 1 0 30201', put(told=told_), ball + words(0.0, 0.3, 0.0), ball + words(0.0, 9.0, 0.0)]
    ops += ['en set 34c 4 0'] + ['em ball %x %s ffffffff ' % (k, words(0.4)) + words(0.0, 0.3, 0.0) for k in range(4)]
    return ops


def tinted():
    """A profile of the kind whose models take the ground's colors, one that isn't, and none at all."""
    balls = ['em ball %x %s ffffffff ' % (k, words(0.4)) + words(0.0, 0.3, 0.0) for k in range(4)]
    out = []
    for m23 in (0, 2):
        out.append((NORMAL, here(*SCENE, m23=m23) + [put(**STILL), 'em says 1 100 0 0 0 30201'] + balls, None))
    out.append((NORMAL, here(*SCENE) + [put(**STILL), 'em says 1 100 0 0 0 30201', 'em gone profile'] + balls, None))
    return out


def others():
    """Three others it may stand in."""
    ops = []
    for i, at in enumerate(((0.5, 0.4, 0.0), (0.0, 0.5, 0.6), (-0.5, 0.2, -0.3))):
        n = 6 + i
        ops += ['col bare', 'col plain %x 6 3f %x 0 ' % (n, i) + words(*WIDE, *at, 0.5), 'col target', aim(i, n, 0x40 + i, told=0, weapon=(4, 0, 9)[i], room=(0, NONE & 0xFFFF, 0)[i]), 'col into %x %x' % (i, (0, 0, 3)[i])]
    return ops


def pushes(r, n):
    """0x0014FA44, and the ground of one that is pushed by others: which of its two shapes, on which lists, how much of it."""
    ops = [put(**STILL)]
    for which in (0, 1):
        for lists in (1, 8, 9, 0, 0x7FFF):
            for first in (0, 1):
                for reaction in (0, 1, 2, 3, 0xFF):
                    for place in (0, 1):
                        ops += ['em shape %x ' % which + words(0.1, 0.4, 0.1, 0.4), 'em out %x %x %x %x %x' % (which, lists, first, reaction, place)]
    ops += ['em hears 0 3f800000 9', 'em out 0 9 1 ff 1', 'em hears 1 3f800000 9 0 3f800000 9', 'em out 0 9 1 ff 1']
    # One that is touched by others than its own reaction names is refused; who asks without one takes all
    aimed = lambda **of: aim(0, 6, 0x40, told=0, weapon=4, room=0, **of)
    ops += [aimed(groups=0), 'em out 0 1 1 ff 1', 'em out 0 1 1 0 1', put(number=0x3F), 'em takes 0', 'em out 0 1 1 ff 1', aimed(), 'em out 0 1 1 ff 1', 'em takes ff', put(number=0)]
    for _ in range(n):
        hears = ' '.join('%x %s %x' % (r.random() < 0.8, r.choice((words(1.0), words(0.5), '0', '80000000', '7fc00000')) if r.random() < 0.4 else words(1.0), r.choice((9, 9, 1, 0))) for _ in range(r.randint(1, 4)))
        ops += ['em hears ' + hears] + ['em shape %x ' % k + words(*(r.uniform(-0.6, 0.6) for _ in range(3)), r.choice((0.3, 0.5, 0.1))) for k in (0, 1)]
        ops += [put(**dict(STILL, how=PUSHED | r.choice((0, 0, STANDS)), share=r.choice((1.0, 1.0, 0.5, -1.0, 0.0, -0.0, *SPECIAL)), others=r.choice((9, 9, 1, 8, 0, ALL)), at=(r.uniform(-1, 1), 0.0, r.uniform(-1, 1)))),
                'em stand']
    ops.append('em hears')
    return ops


def cased(ops, size):
    """The operations in several cases: what is kept of the start is used by each."""
    return [ops[i:i + size] for i in range(0, len(ops), size)]


@test('enemy_move_alone', sources=startup_run.SOURCES + ME)
def enemy_move_alone(c):
    """Moved by its speed or by what its reaction says, the ball of its walls growing and shrinking to what is wanted, and what is below the world."""
    start = here()
    cases = [(NORMAL, start + moves(random.Random(510)), None), (NORMAL, start + ['em reacts 1 0 0 0', 'em move', 'em gone reactions', 'em move'], 'fault@4f4908')]
    startup_run.run(c, 'enemy_move_alone', cases, functions=[MOVE, EASE, BELOW], start=start)


@test('enemy_move_ground', sources=startup_run.SOURCES + ME)
def enemy_move_ground(c):
    """Put on a made-up floor: every compare to each side and with what does not compare; then drawn steps about a wall, a slope, a step and a roof."""
    r = random.Random(5101)
    start = here(*SCENE)
    cases = [(NORMAL, start + compared(), None), (NORMAL, start + others() + pushes(r, 60), None), (NORMAL, start + drawn(r, 150), None), (NORMAL, start + drawn(r, 150, 0.04), None),
             (NORMAL, start + [put(**dict(STILL, at=(30.0, -75.1, 0.0))), 'em stand'], None),
             (NORMAL, here(*SCENE, second=NONE) + others() + ['em shape 0 ' + words(0.1, 0.4, 0.1, 0.4), put(**dict(STILL, how=PUSHED, others=9)), 'em stand'], None)]
    startup_run.run(c, 'enemy_move_ground', cases, functions=STAND, start=start)


@test('enemy_move_balls', sources=startup_run.SOURCES + ME)
def enemy_move_balls(c):
    """The four that move a ball, one by one, and what each tells the effects of the ground; and pushed out of others."""
    r = random.Random(5102)
    start = here(*SCENE)
    ops = []
    for _ in range(160):
        at = [r.uniform(-6, 6), r.uniform(-0.2, 0.6), r.uniform(-6, 6)]
        ops += [put(**dict(STILL, at=at, was=[v + r.uniform(-0.5, 0.5) for v in at], room=r.choice((0, 0, 1, 0xFF, NONE)), layers=r.choice((0x3F, 0x3F, r.getrandbits(6))))),
                'em ball %x %s %x ' % (r.randrange(4), words(r.choice((0.4, 0.2, 1.0))), r.choice((ALL, ALL, 1, 0))) + words(r.uniform(-0.2, 0.2), r.uniform(0.0, 0.5), r.uniform(-0.2, 0.2))]
    cases = [(NORMAL, start + told(), None), (NORMAL, start + ops, None), (NORMAL, start + others() + pushes(r, 10), None)] + tinted()
    startup_run.run(c, 'enemy_move_balls', cases, functions=BALLS + [OUT], start=start)


@test('enemy_move_stops', sources=startup_run.SOURCES + ME)
def enemy_move_stops(c):
    """What is not ported yet and what is not there: it is told of another it stands in, and one that falls out of the world, gone; no manager, no shape."""
    start = here(*SCENE)
    low = lambda y: [put(**dict(STILL, at=(30.0, y, 0.0), was=(30.0, 0.0, 0.0))), 'em stand']
    cases = [(NORMAL, start + ['em own', put(**dict(STILL, how=0)), 'em stand'], None),
             (NORMAL, start + others() + ['em own', 'em shape 0 ' + words(0.1, 0.4, 0.1, 0.4), put(**dict(STILL, how=PUSHED)), 'em stand'], 'notported@4f7bb8'),
             (NORMAL, start + ['em says 1 100 0 0 0 0', put(**dict(STILL, radius=LARGEST, wanted=LARGEST)), 'em stand'], None),
             (NORMAL, start + low(-75.0) + low(NAN) + low(-75.1), None)]
    startup_run.run(c, 'enemy_move_stops', cases, functions=(), start=start)


class Ground(Floors):
    """The faces of a room's file by what they are."""

    def faces(self):
        """Each face: its three corners, its normal, its type."""
        out = []
        for i in range(1, self.count + 1):
            height, corner, *ways, kind = struct.unpack_from('<f6H', self.data, self.places[2] + 16 * i)
            normal, first, second, last = (self.triple(1, w) for w in ways)
            at, sides = self.triple(0, corner), [self.triple(0, corner)]
            for side in (first, second):
                edge = [side[(k + 1) % 3] * normal[(k + 2) % 3] - side[(k + 2) % 3] * normal[(k + 1) % 3] for k in range(3)]
                along = sum(a * b for a, b in zip(edge, last))
                sides.append([p + e * height / along for p, e in zip(at, edge)] if abs(along) > 1e-6 else at)
            out.append((sides, normal, kind & 0x1F, kind >> 5 & 0x3F))
        return out


def walks(r, faces, what):
    """One that walks on: from where, and how far each step takes it."""
    while True:
        corners, normal, kind, _ = r.choice(faces)
        up = normal[1]
        if {'floor': up > 0.95 and kind != 10, 'slope': 0.2 < up <= 0.95, 'wall': abs(up) <= 0.2, 'edge': up > 0.95 and kind != 10, 'water': up > 0.95 and kind in (10, 11)}[what]:
            break
    a, b = sorted((r.random(), r.random()))
    parts = (a, b - a, 1 - b) if what != 'edge' else r.choice(((a, 1 - a, 0.0), (0.0, a, 1 - a), (a, 0.0, 1 - a)))
    place = [sum(p * v[k] for p, v in zip(parts, corners)) for k in range(3)]
    angle, fast = r.uniform(0, 2 * math.pi), r.choice((0.03, 0.08, 0.2))
    way = [fast * math.cos(angle), r.choice((-0.05, -0.05, -0.2, 0.0, 0.08)), fast * math.sin(angle)]
    if what == 'wall':   # at it from half a step off, and partly along it
        place = [p + 0.55 * n for p, n in zip(place, normal)]
        way = [w - 0.1 * n for w, n in zip(way, normal)]
    else:
        place[1] += r.choice((0.0, 0.0, 0.05, 0.4))
        if what == 'edge':   # over it, from its inside
            middle = [sum(v[k] for v in corners) / 3 for k in range(3)]
            out = [p - m for p, m in zip(place, middle)]
            long = math.hypot(out[0], out[2]) or 1.0
            way = [fast * out[0] / long, way[1], fast * out[2] / long]
    return place, way


def in_room(data):
    """An enemy in a room with a collision file's floors and walls."""
    return here('col still Actor/NotThere.kcl', 'col read ' + data.hex(), 'col file 0 r', 'col place 0 0 0 0', 'col update 0', 'col as 0 1 1 1 0', 'col room 0 0', 'col last 0 0')


def in_files(c, part):
    r = random.Random('enemy %d' % part)
    which = ('00', '03')[part & 1]
    data = file_of('DungeonWater1', 'dgn_Water1F' + which).data
    faces = Ground(data).faces()
    start = in_room(data)
    cases = []
    for what in ('floor', 'slope', 'wall', 'edge', 'water'):
        ops = ['em own']
        for _ in range(4):
            place, way = walks(r, faces, what)
            radius = r.choice((0.4, 0.4, 0.3, 0.7))
            more = r.choice(({}, {}, {'points': 1, 'first': (0.3, 0.2, 0.2, 0.1)}, {'points': 3, 'first': (0.4, 0.3, 0.3, 0.0), 'second': (0.4, -0.3, 0.3, 0.0)}))
            ops.append(put(**dict(STILL, at=place, was=place, way=way, radius=radius, wanted=r.choice((radius, radius, 0.5)), middle=(0.0, radius, 0.0),
                                  mask=r.choice((ALL, ALL, 0x41F)), how=STANDS | r.choice((0, FAR)) | r.choice((0, SINKS)), **more)))
            ops += ['em frame 1'] * 10
        cases.append((NORMAL, start + ops, None))
    startup_run.run(c, 'enemy_move_files_%d' % part, cases, functions=(), start=start)


for _part in range(4):
    def _run(c, part=_part):
        in_files(c, part)
    _run.__doc__ = "Enemies walked over the floors, slopes and edges of one of the player's rooms, against its walls and into its water, step by step."
    test('enemy_move_files_%d' % _part, sources=startup_run.SOURCES + ME)(_run)
