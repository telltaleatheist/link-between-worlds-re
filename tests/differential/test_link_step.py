"""Link's own step (src/game/player/player_step.cpp; docs/link.md, "His step, as ported"), against the original in Unicorn, on the Link the
player's files make: everything it calls in order with what it is given and where he is then, and every byte of him and of his parts after
it. The collision, the search for a wall and what is his as a painting are answered; the game's own stand-in for that search is run beside
an original that finds none, and one that finds a wall."""
import itertools
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_body import NORMAL  # noqa: E402
from test_link_frame import INF, ME as FRAME, NAN, NEG_INF, ODD, ONE, b, number, still  # noqa: E402
from test_link_made import DRAWN, FILES, WORLD, start  # noqa: E402
from test_link_models import ITEMS  # noqa: E402

ME = ['tests/differential/test_link_step.py'] + FRAME
# The models of what he uses are read too, each in its first version: they take their colors from the ground
READY = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5', 'lm scene'] + ['lm level %x 1' % i for i in ITEMS] + ['lm items'] + WORLD + [
    'lk make', 'lk effects', 'lf on', 'lst on', 'lst colors 55']
NEG = 0x80000000
MOST, LEAST = 0x7F7FFFFF, 0xFF7FFFFF


def f3(name, x, y, z):
    """The three floats at the offset `name` ends in; a number above 0xFF is one's bits."""
    head, at = name[0], int(name[1:], 16)
    return {'%s%x' % (head, at + 4 * i): v if isinstance(v, int) and v > 0xFF else b(v) for i, v in enumerate((x, y, z))}


# A step on level ground in which nothing pushes him, falling, so that no wall is looked for; from it each group changes what it is about.
PLAIN = dict(free=ONE, state=7, previous=0, fixed=0, nowall=0, nowall2=0, wall0=0, wall2=0, wall3=0, wall14=0x77, clothes=0, way=0x12345678, atx=b(10), aty=b(2),
             atz=b(-7), lastx=b(9.5), lasty=b(2), lastz=b(-6.75), speedx=b(0.25), speedy=b(-0.025), speedz=b(-0.125), pairx=0, pairy=0, pairz=0,
             m4d4=0, m4f0=0x10000000, m4d0=ONE, m4fc=ONE, m500=ONE, m52a=0, m52b=0, m52c=0, m52e=0, m530=ONE, m534=0, m30=0, m54=ONE, m58=b(0.5), m5c=0,
             m168=0, m4b9=0, m3cc=0, foundword=0x1234, found=0, ground=5, groundis=0, groundkind=0, m325=0, m338=0, m340=b(1.5), m344=0, m300=0, m301=0, m304=0, m314=0,
             m318=0, m31c=b(1.5), m320=0, **f3('m158', 0.5, 1, 0), **f3('m510', 0, 0, 0), **f3('m51c', 0, 0, 0), **f3('m4d8', 0, 0, 0), **f3('m32c', 0, 1, 0),
             **f3('m308', 0, 1, 0), c3b5c=b(0.5), c3bac=0x1F)


def put(**fields):
    return 'lst put ' + ' '.join('%s %x' % (n, v & 0xFFFFFFFF) for n, v in fields.items())


# What the step forgets before anything is asked of the collision, and its answers then say: the ground, what he is in, a push and a dash
GIVEN = ('ground', 'groundis', 'groundkind', 'm325', 'm168', 'm534', 'm4b9', 'm3cc', 'm51c', 'm520', 'm524')


def step(how=0, says=(), **fields):
    """The step, `says` what is answered ('call words'); the first call of the collision says of the ground what `fields` do."""
    at = {**PLAIN, **fields}
    first = 'faces' if at['free'] == ONE else 'flatmove'
    given = first + ' ' + ' '.join('%s %x' % (n, at[n] & 0xFFFFFFFF) for n in GIVEN)
    own = [s.partition(' ')[2] for s in says if s.split()[0] == first]
    return ['lst quiet'] + ['lst say ' + s for s in [' '.join([given] + own)] + [s for s in says if s.split()[0] != first]] + [put(**at), 'lst step %x' % how]


def wall(r, found=1, **more):
    """A search's answer: what it writes of a wall."""
    at = {'c%x' % a: number(r, 0, 1) for a in range(0x3B40, 0x3BA0, 4)}
    at.update({'c3ba4': r.getrandbits(32), 'c3ba8': r.getrandbits(32), 'c3bac': r.choice((0x1F, 0x1E3, 0x7E5, 0x1C1)), 'c3bae': found})
    at.update(more)
    return ' '.join('%s %x' % (n, v) for n, v in at.items())


def steps(r):
    """The lists of ops, each a case from READY, by what of the step they are about."""
    out = {}
    three = lambda name, *near: f3(name, *(number(r, *near) for _ in range(3)))
    # Turned by what carries him; and held where he is
    ops = []
    for carried, fixed, state, free in itertools.product((0, 1), (0, 1), (7, 0x67), (ONE, 0, b(0.5))):
        ops += step(m4d4=carried, fixed=fixed, state=state, free=free, m4f0=0xF0000001)
    out['turned'] = ops
    # His speed: the ground, ice, deep water, a jump, a scroll; the pushes; and for each way his state may move him
    ops = []
    way = dict(pairx=b(0.3), pairy=b(9), pairz=b(-0.2))
    for how in (0, 1, 2):
        for ground, stood in ((1, 0), (8, 0), (0, 1), (6, 0)):
            for flags, kind in ((0, 0), (2, 9), (2, 0xC), (0x80, 0xC), (0x80, 9), (0x82, 9), (0x82, 0xC)):
                for jumps, scrolls in ((0, 0), (1, 0), (0, 1), (1, 1)) if not how else ((0, 0),):
                    ops += step(how, ground=ground, m168=stood, groundis=flags, groundkind=kind, m52b=jumps, m52c=scrolls, **way)
    for how in (0, 1):
        for _ in range(12):
            ops += step(how, free=r.choice((ONE, ONE, 0)), **three('m510'), **three('m51c'), **three('m158', 0, 1), m530=number(r, 1), pairx=number(r), pairz=number(r), speedx=number(r), speedy=number(r), speedz=number(r))
    out['speed'] = ops
    # Along the ground: level, gentle, steep, both ways up and down, and what a slope can't be
    ops = []
    for normal in ((0, 1, 0), (0.3, 0.9, 0), (-0.3, 0.9, 0.2), (0.8, 0.5, -0.33), (0, 0.6, 0.8), (1, 0, 0), (0, -1, 0), (NAN, 1, 0), (0, NAN, 0), (0, 1, NAN), (INF, 1, 0), (NEG, 1, NEG), (1, 1, 1)):
        for flags in (1, 3, 5, 7):
            for sx, sz in ((0.25, -0.125), (-0.25, 0.125), (0, 0.3), (0.2, 0.2)):
                ops += step(ground=flags, **f3('m32c', *normal), speedx=b(sx), speedz=b(sz), **f3('m4d8', 0.01, 0.02, -0.03), **f3('m158', 0.75, 0.25, 0))
    for sx, sz, px, pz in itertools.product((0, NEG, NAN, b(0.1)), (0, NEG, NAN), (0, NEG, NAN, b(0.1)), (0, NEG, NAN)):
        for flags in (0, 1):
            ops += step(ground=flags, speedx=sx, speedz=sz, m4d8=px, m4e0=pz, m4dc=b(0.5), **f3('m158', 0, 1, 0), **f3('m32c', 0.5, 0.8, 0.1))
    for _ in range(40):
        ops += step(ground=r.choice((0, 1, 1, 3, 5)), **three('m32c', 0, 1), **three('m4d8'), **three('m158', 0, 1), speedx=number(r), speedy=number(r), speedz=number(r), atx=number(r), aty=number(r), atz=number(r))
    # Straight across a slope that doesn't pull him: up it or down it by how two products are rounded
    for x, z in ((0.1, 0.3), (0.3, 0.7), (0.7, 0.1), (0.2, 0.9), (0.6, 0.35), (0.45, 0.55)):
        for turn in (1, -1):
            ops += step(ground=3, **f3('m32c', x, 0.7, z), speedx=b(z * turn), speedz=b(-x * turn), **f3('m158', 0.5, 0, 0))
    out['slopes'] = ops
    # Below the world, or just not
    ops = []
    for y in (0xC19FFFFF, 0xC1A00000, 0xC1A00001, NEG_INF, INF, NAN, 0, NEG, 0xFFC12345, b(-100)):
        ops += step(aty=y, speedy=0) + step(aty=y, speedy=0, free=0) + step(1, aty=y, speedy=0)
    out['below'] = ops
    # Taken along by his state: the floor, near and far, his stairs, and flat
    ops = []
    for state in (0x58, 0x59, 0x5A, 0x5D, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x88, 0x89, 0x8A):
        for hit, floor in ((0, b(2)), (1, b(2.25)), (1, b(1.9))):
            ops += step(1, ['line ret %x m1d8 %x' % (hit, floor), 'stand m324 5 m33c 5'], state=state, speedy=0, m300=3, m301=2, m304=0x55, m314=0x400012, m318=7, m31c=b(0.5), m320=1, **f3('m308', 1, 2, 3), **f3('m32c', 0.3, 0.5, 0.1))
    y = b(2)
    for floor in (y, y + 1, y - 1, b(2.5), b(2.5) - 1, b(2.5) + 1, NAN, INF, NEG_INF, LEAST):
        ops += step(1, ['line ret 1 m1d8 %x' % floor], state=0x58, speedy=0)
    for y in (NAN, INF, NEG, LEAST):
        ops += step(1, ['line ret 1 m1d8 %x' % b(2)], state=0x58, aty=y, speedy=0) + step(1, ['line ret 1 m1d8 %x' % NAN], state=0x58, aty=y, speedy=0)
    for state in (0x58, 0x64):
        ops += step(1, ['line ret 0', 'flatmove state 66', 'balls state 63'], state=state, free=0) + step(1, ['line ret 0', 'balls state 63'], state=state)
    out['taken'] = ops
    # Where a wall is looked for
    ops = []
    for state in (0, 1, 0x4D, 0x4E, 0x50, 0x51, 0x5E, 0x5F, 0x60, 0x61, 0x62, 0x63, 0xAA, 0xAB, 0xAC, 0xAD, 0x27, 0xFFFF):
        for free, (nowall, nowall2) in itertools.product((ONE, 0), ((0, 0), (1, 0), (0, 1))):
            ops += step(2, state=state, free=free, nowall=nowall, nowall2=nowall2, ground=1)
    for state, free, ground, stood, speed in itertools.product((0, 1), (ONE, 0), (1, 8, 6), (0, 1), (0, NEG, b(0.1), b(-0.1), NAN)):
        ops += step(2, state=state, free=free, ground=ground, m168=stood, speedy=speed)
    out['looks'] = ops
    # The search, and what is found, while he is free
    ops = []
    for n, flags, kind, room in itertools.product((0, 1), (0, 1, 2), (0, 0xC), (5, 0xE, 0x14)):
        ops += ['lf room %x 1' % room] + step(2, ['search ' + (wall(r) if n else 'c3bae 0')], state=0, groundis=flags, groundkind=kind)
    for how in (0, 1, 2):
        ops += ['lf room 5 107', 'lst things 3 2 7', 'lst nodes 3 2'] + step(how, ['search ' + wall(r)], state=0, m30=0x12, m52e=3, wall3=2)
        ops += ['lst nodes 0 1', 'lst things 1 0 1'] + step(how, ['search c3bae 0'], state=0, m30=0x12, m52e=0xFF, wall3=2)
    for v in ODD + [b(0.5), ONE - 1, ONE + 1]:
        for found, kind in ((1, 0x1E1), (2, 0x7E1), (3, 0x1F)):
            ops += step(2, ['search ' + wall(r, found, c3b5c=v, c3bac=kind)], state=0)
    out['search'] = ops
    # The flat Link's other body, in two kinds of room
    ops = []
    for room, clothes, read in itertools.product((5, 0xE, 0x14), (2, 3, 4), (0, 1, 0xFF)):
        ops += ['lf room %x 1' % room, 'lst third 1', put(clothes=clothes, flatkind=read), 'lst body 1', 'lst body 1', 'lst body 0']
    out['bodies'] = ops + [put(clothes=3, flatkind=0), 'lst bare %x' % ONE, 'lst body 1', 'lst bare %x' % NEG, 'lst body 1']
    # Flat on a wall: what is asked, his place and turn by the wall found, the second search, and out of it
    ops = []
    flat = dict(free=0, m52a=1, m30=0x9988)
    for how, state, side in itertools.product((0, 1, 2), (0, 0x5F, 0x4E), (0, 1, 0xFF)):
        ops += step(how, ['search ' + wall(r), 'turn out %x %x %x' % (b(1), b(2), b(3)), 'ahead ret %x out %x %x %x' % (r.getrandbits(1), b(0.5), b(1), b(-0.25))],
                    state=state, wall0=side, m52e=r.choice((0, 1, 0xFF)), **flat)
    for sx in (0, NEG, 0x34000000, 0x34000001, 0xB4000000, 0xB4000001, NAN, b(0.3), b(-0.3)):
        for share in (b(-1), b(0.25), b(2), NAN):
            ops += step(2, ['search ' + wall(r, 1, c3b5c=share)], state=0, pairx=sx, **flat)
    for sx, sy in itertools.product((0, NEG, NAN, b(0.2)), (0, NEG, NAN, b(-0.2))):
        for first in (0, 1, 2, 3):
            ops += step(2, ['search ' + wall(r, first), 'search ' + wall(r, 0)], state=0, pairx=sx, speedy=sy, **flat)
    for passed in (0, 1, 2, 3, 0xFE, 0xFF):
        ops += ['lst put m30 0'] + step(2, ['search c3bae 0'], state=0, wall3=passed, tofree=0, request=0, **flat)
    ops += step(0, ['flatmove free 3f800000', 'search ' + wall(r)], state=0, free=0) + step(2, ['search free 3f800000 ' + wall(r)], state=0, free=0) + step(2, ['search free 0 ' + wall(r)], state=0)
    out['flat'] = ops
    return out


def slowing(r):
    """The same, for how fast he slows."""
    out = {}
    three = lambda name, *near: f3(name, *(number(r, *near) for _ in range(3)))
    slow = dict(speedx=b(0.2), speedy=b(0.3), speedz=b(-0.1), pairx=0, pairy=0, pairz=0)
    ops = []
    # What he stands on, and the states that leave him be
    for state in (0, 4, 5, 7, 0x3B, 0x3D, 0x45, 0x4E, 0x43):
        for scrolls in (0, 1):
            for flags, kind in ((0, 0), (0x80, 0xC), (0x80, 9), (2, 9), (2, 0xC)):
                ops += step(0, state=state, nowall=1, m52c=scrolls, groundis=flags, groundkind=kind, ground=1, m500=b(3), m4fc=b(2), **slow)
    for how, ground, stood, jumps in itertools.product((0, 1), (0, 1, 2, 3, 4, 5, 6, 7, 8, 0xA), (0, 1), (0, 1)):
        ops += step(how, ['line ret 0'], ground=ground, nowall=1, m168=stood, m52b=jumps, m4d0=b(0.8), **slow)
    # Asked to go on, or pushed, or neither
    for x, y, z in ((0, 0, 0), (NEG, NEG, NEG), (b(0.1), 0, 0), (0, b(0.1), 0), (0, 0, b(0.1)), (NAN, 0, 0), (0, NAN, 0), (0, 0, NAN)):
        for more in (dict(m52c=1, state=0x45), dict(m52c=1), dict(groundis=2, groundkind=9), {}):
            ops += step(0, nowall=1, **{**slow, 'pairx': x, 'pairy': y, 'pairz': z, 'speedx': b(0.001), 'speedz': 0, **more})
        ops += step(0, nowall=1, **f3('m51c', x, y, z), **slow) + step(0, nowall=1, ground=0, **f3('m4d8', x, y, z), **slow)
        ops += step(0, nowall=1, state=0x43, **f3('m4d8', x, y, z), **slow)
    # In the air after a dash
    for state, before, flag in itertools.product((7, 8), (0x45, 0x44), (0, 1)):
        ops += step(0, state=state, previous=before, m4b9=flag, ground=1, nowall=1, **slow) + step(0, state=state, previous=before, m4b9=flag, ground=0, nowall=1, **slow)
    # Too steep, or not
    for ground, more in itertools.product((1, 3, 5, 7, 2), (dict(m52c=1, state=0x45), dict(m52c=1), {})):
        ops += step(1, ['line ret 0'], ground=ground, m300=ground, nowall=1, **{**slow, **more})
    out['slows'] = ops
    # Hardly moving: 0.0125 of how hard he slows
    ops = []
    for share in (ONE, 0, NAN, b(4)):
        least = b(0.0125 * 0.5 * (1 if share in (0, NAN) else 4 if share == b(4) else 1))
        for more in (dict(m52c=1, state=0x45), dict(m52c=1), {}):
            for sx in (least - 4, least - 1, least, least + 1, least + 4, 0, NAN, b(1)):
                ops += step(1 if not more else 0, ['line ret 0', 'balls speedx %x speedz 0' % sx, 'edge speedx %x speedz 0' % sx], nowall=1, m4d0=share, ground=5, speedy=b(0.1), pairx=0, pairy=0, pairz=0, **more)
            ops += step(1 if not more else 0, ['line ret 0', 'balls speedx %x speedz %x m4d8 %x m4e0 %x' % (b(1), b(2), b(1), b(2)), 'edge speedx %x speedz %x m4d8 %x m4e0 %x' % (b(1), b(2), b(1), b(2))], nowall=1, m4d0=share, speedy=b(0.1), **more)
    out['hardly'] = ops
    # Round a corner; what he touches made level; the ground told to all that are his
    ops = []
    for state in (0, 1, 2, 3, 0x43, 0x4E, 7):
        for ground, stood in ((1, 0), (8, 0), (6, 0), (6, 1)):
            ops += step(0, state=state, nowall=1, ground=ground, m168=stood)
    for count in (0, 1, 3, 10):
        touched = {'m%x' % (0x348 + 4 * i): number(r, 0, 1) for i in range(30)}
        ops += step(2, ['balls ', 'faces m3cc %x' % count, ], **{n: v for n, v in touched.items()}) + step(2, ['faces m3cc %x ' % count + ' '.join('%s %x' % t for t in touched.items())])
    for kind, light, what in ((0, 0, 0), (0x19, 4, 6), (0x1A, 5, 0xC), (0xFF, 0xFF, 1), (3, 2, 0xC)):
        for how in (0, 1, 2):
            ops += step(how, ['line ret 0', 'faces m33c %x m325 %x m534 %x' % (kind, light, what), 'balls m33c %x m325 %x' % (kind, light)], m300=1)
    for a in (0, 1, 4, 5, 0x18, 0x19, 0x1A, 0xFFFFFFFF, NEG, 0x7FFFFFFF):
        ops += ['lst light %x %x' % (a, a), 'lst light 3 %x' % a]
    out['ends'] = ops
    # The splash where he stands
    ops = ['lst quiet', put(**PLAIN)]
    for on, what in itertools.product((0, 1), (0xC, 6, 0, 1)):
        for entry in (None, 0, 1):
            for own in (1, 0):
                for bits, lives, same in ((0, 0, 1), (4, 0, 1), (0x40, 0, 1), (0x3B, 1, 1), (0, 1, 0), (0, 2, 1), (0, 0xFFFFFFFF, 1)):
                    if entry is None and (bits or lives):
                        continue
                    if entry == 1 and not bits and lives == 1 and own:   # with no effect of its own
                        ops += ['lf entry 1 700 0 n 5', 'lst splash 1 700', 'lst splashin %x %x' % (on, what)]
                    ops += ['lnemit 0 5 %x' % lives] if entry is not None else []
                    ops += ['lf entry %x 700 %x 0 %x' % (entry, bits, 5 if same else 4)] if entry is not None else []
                    ops += ['lst splash %s %x' % ('n' if entry is None else '%x' % entry, 0x700 if own else 0x701), 'lst splashin %x %x' % (on, what)]
    out['splash'] = ops
    # Everything at once
    ops = []
    floats = ['speedx', 'speedy', 'speedz', 'atx', 'aty', 'atz', 'lastx', 'lasty', 'lastz', 'pairx', 'pairy', 'pairz', 'm4d0', 'm4fc', 'm500', 'm530', 'm58'] + ['m%x' % (a + 4 * i) for a in (0x158, 0x510, 0x51C, 0x4D8, 0x32C, 0x308) for i in range(3)]
    for _ in range(150):
        at = {n: number(r) for n in floats if r.random() < 0.4}
        at.update(free=r.choice((ONE, ONE, ONE, 0)), state=r.randrange(0xB2), previous=r.choice((0, 0x45)), ground=r.getrandbits(4), groundis=r.choice((0, 2, 0x80, 0x82)), groundkind=r.choice((0, 5, 9, 0xC)),
                  m168=r.random() < 0.2, m4d4=r.random() < 0.3, fixed=r.random() < 0.05, m52b=r.random() < 0.2, m52c=r.random() < 0.2, m4b9=r.getrandbits(1), wall0=r.getrandbits(1), wall3=r.randrange(2), wall14=r.getrandbits(32),
                  m534=r.choice((0, 0, 6, 0xC)), m52a=r.getrandbits(1), m300=r.getrandbits(4), m3cc=r.randrange(4))
        ops += step(r.choice((0, 0, 1)), ['search ' + wall(r, r.randrange(3)), 'search ' + wall(r, r.randrange(2)), 'line ret %x m1d8 %x' % (r.getrandbits(1), number(r, 2)),
                                           'edge aty %x m324 %x m33c %x' % (b(r.uniform(-3, 3)), r.getrandbits(4), r.choice((0, 9, 0xC))), 'ahead ret %x out 0 0 3f800000' % r.getrandbits(1)], **at)
    out['all'] = ops
    return out


def standins(r):
    """(ops, stop): the game's own answer for the search, beside an original that finds none and one by a wall, for steps on end; then
    with the flag on, where it stops; and his whole frame with the step in it."""
    walk = dict(state=0, ground=5, pairx=b(0.1), pairz=b(-0.05))
    ops = ['lf flag fa 0', 'lst standin 1']
    for found, how in itertools.product((None, wall(r), wall(r, 1, c3bac=0x1E3), wall(r, 1), None), (0, 1)):
        for state in (0, 0x4E):
            for n in (1, 3):
                ops += ['lst standin %d' % (1 if found else 3)]
                ops += step(how, (['search c3bb4 0 ' + found] if found else []) + ['line ret 1 m1d8 %x' % b(2)], **{**walk, 'state': state, **({} if found else dict(found=1, c3ba8=7, c3bb4=7))})[:-1] + ['lst step %x %x' % (how, n)]
    ops += ['lst standin 3']
    for v in ODD:
        ops += step(0, atx=v, aty=b(1), atz=number(r), state=0) + step(0, aty=v, atz=v, state=0)
    for state in (7, 0x67):   # not looked for
        ops += step(0, **{**walk, 'state': state, 'nowall': 1})
    out = [(ops, None)]
    out.append((['lf flag fa 1', 'lst standin 2'] + step(0, **walk), 'notported@1ea96c'))
    ops = still() + ['lst joined', 'lst say search c3bae 0']
    for state in (0, 1, 7):
        ops += [put(**{**PLAIN, **walk, 'state': state}), 'lf calc', 'lf stick %x %x' % (b(0.5), b(-0.5)), 'lf calc', 'lf calc']
    out.append((ops, None))
    for what, state, at in (('machine', 0, 0x342C54), ('contacts', 0, 0x343864), ('contacts', 7, 0x1FE4D4), ('world', 0, 0x2D2A80), ('instance', 0, 0x343758), ('hismodel', 0, 0x340460), ('model', 7, 0x28C3F0),
                            ('flat', 0, 0x2D2AD8), ('walls', 0, 0x343BC0), ('slot', 7, 0x2D41B8), ('set', 7, 0x4D01C0), ('colors', 7, 0x4D01D0)):
        out.append((step(0, state=state, nowall=state == 7)[:-1] + ['lst gone ' + what, 'lst step 0'], 'fault@%x' % at))
    out.append((['lf room e 1', put(clothes=3, flatkind=0), 'lst body 1'], 'fault@1689b0'))
    return out


# What no input can do: the ground's flags are read twice with nothing written between (0x00342E84, 0x00342F14); and where a wall is looked for
# (0x0053F608) his state is one of the kinds 0, 11, 14 and 23, never 15
DEAD = [(0x00342F28, 'held'), (0x0034354C, 'held'), (0x003436D8, 'held'), (0x003436DC, 'held')]
SEEN = [(0x00342C24, 0x342F80 - 0x342C24), (0x00342F98, 0x34334C - 0x342F98), (0x0034336C, 0x343830 - 0x34336C), (0x00343858, 0x343D14 - 0x343858), (0x00343D3C, 0x3441C0 - 0x343D3C), (0x003441CC, 12)]
OF_EFFECTS = [(0x001DDB70, 0x140), (0x0035227C, 32)]
SMALL = [(0x001DE0E8, 64), (0x0028C3E8, 36), (0x002D2A74, 116), (0x002D3428, 136), (0x002D41B0, 36), (0x004D0194, 68), (0x004D0268, 64),
         (0x0053ECEC, 12), (0x0053F608, 200), (0x0053F72C, 44), (0x0053FB04, 28), (0x00540084, 64), (0x001FE4C0, 32)]


def run(c, name, groups, more=(), functions=(), dead=()):
    startup_run.run(c, name, [(NORMAL, READY + g, None) for g in groups] + list(more), functions=list(functions), dead=dead, start=READY)


# The groups whose cases reach every branch
WHOLE = ('turned', 'speed', 'slopes', 'below', 'taken', 'looks', 'search', 'bodies', 'flat', 'slows', 'ends')


def groups():
    return {**steps(random.Random(466)), **slowing(random.Random(467))}


@test('link_step', sources=startup_run.SOURCES + ME)
def link_step(c):
    own = groups()
    run(c, 'link_step', [own[k] for k in WHOLE], [(NORMAL, READY + ops, at) for ops, at in standins(random.Random(468))], SEEN + SMALL, DEAD)


@test('link_step_drawn', sources=startup_run.SOURCES + ME)
def link_step_drawn(c):
    run(c, 'link_step_drawn', [ops for k, ops in groups().items() if k not in WHOLE + ('splash',)])


@test('link_step_splash', sources=startup_run.SOURCES + ME)
def link_step_splash(c):
    gone = [['lst gone ' + what] + step(0) + ['lst splashin 1 c', 'lst splashin 1 6'] for what in ('sounds', 'effects')]
    run(c, 'link_step_splash', [groups()['splash'] + step(0)] + gone, functions=OF_EFFECTS)
