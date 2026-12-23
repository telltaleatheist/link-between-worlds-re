"""Link's own frame (src/game/player/player_frame.cpp; docs/link.md, "Link's own frame"), against the original in Unicorn, on the Link
the player's files make: everything it calls in order with what it is given, and every byte of him and of his parts after it. What it
calls that isn't ported (his step, what is shown of him, and what they share) is answered, and so is his machine's own frame."""
import itertools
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
from test_link_made import ME as MADE, READY as MADE_READY  # noqa: E402
from test_link_body import NORMAL  # noqa: E402
from test_startup import POPEN  # noqa: E402

ME = ['tests/differential/test_link_frame.py', 'tests/differential/test_startup.py'] + MADE
READY = MADE_READY + ['lk make', 'lk effects', 'lf on']
BREAK = 0x46   # hopping back from what he dashed into: a state whose action what can hit him reads, but while he is flat
NAN, INF, NEG_INF, ONE = 0x7FC00000, 0x7F800000, 0xFF800000, 0x3F800000
ODD = [0, 0x80000000, 1, ONE, 0xBF800000, INF, NEG_INF, NAN, 0x7F800001, 0xFFC12345, 0x7F7FFFFF, 0xFF7FFFFF]


def b(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


# A frame in which nothing asks for anything: on the ground, awake, free of the wall, whole of heart, the gauge full.
STILL = dict(quiet=0, way=0x12345678, held=0, free=ONE, tofree=ONE, wallnow=0, wallx=0, wallz=ONE, hearts=0x0C, most=0x0C, looks=0, taken=0,
             calm=0, nowall=0, nowall2=0, pull=b(0.07), item26=0, left=b(600), use=ONE, warned=0, wait=0, filling=0, fillto=0, fillnow=0, big=0, used=0,
             dead=0, slow=0, slowof=0, addx=0, addy=0, ground=1, groundis=0, groundkind=0, weight=ONE, stood=0, state=0, m20=0, m7c=0, mcd=0, found=0,
             foundword=0x55AA, nohow=0, isplace=0, atx=b(10), aty=b(2), atz=b(-7), speedx=b(0.5), speedy=0, speedz=b(-0.25), lookx=0, looky=0, lookz=0,
             pairx=ONE, pairy=ONE, pairz=ONE, wallatx=ONE, wallaty=b(2), wallatz=b(3), wallwayx=0, wallwayy=0, wallwayz=ONE)
QUIET = ['lf stick 0 0', 'lf yaw 0', 'lf event n', 'lf flag fa 0', 'lf flag f2 0', 'lf room 5 107', 'lf held -', 'lf run n 0', 'lf say wall 0',
         'lf say kind 0', 'lf say place 0 0 0 0', 'lf say way 0 0 0']


def put(**fields):
    return 'lf put ' + ' '.join('%s %x' % (n, v & 0xFFFFFFFF) for n, v in fields.items())


def still():
    return [put(**STILL)] + QUIET


def number(r, *near):
    """A float's bits: an odd one, one of `near` or right beside it, or any."""
    k = r.random()
    if k < 0.2:
        return r.choice(ODD)
    if near and k < 0.6:
        return (b(r.choice(near)) + r.choice((0, 0, 1, -1))) & 0xFFFFFFFF
    return b(r.uniform(-2, 2)) if k < 0.85 else r.getrandbits(32)


def frames(r):
    """The lists of ops, each a case from READY, by what of the frame they are about."""
    out = {}
    # His buttons: what is asked for each, beside what the three have, and either byte that takes it though another has it
    ops = still()
    asked = (0xFE, 0xFF, 0, 1, 2, 0x16, 0x17, 0x80, 0x7F)
    for i in range(3):
        for want in asked:
            for has in ((0, 1, 2), (want, want, want), (1, want, 2), (2, 1, want), (want, 0xFF, 0xFF)):
                for a, c in ((0, 0), (1, 0), (0, 1)):
                    ops += [put(**{'b0has': has[0], 'b1has': has[1], 'b2has': has[2], 'b%dask' % i: want, 'b%da' % i: a, 'b%db' % i: c}), 'lf calc']
    for n in (0, 1, 2, 3, 0xFF):
        ops += [put(b1n=n, b1ask=want, b1has=5) + ' b2has 4 b0has 4' for want in (3,)] + ['lf calc']
    ops += [put(b1n=1, b2has=9, b1has=1, b1ask=9), 'lf button 1 0', 'lf calc', 'lf button 1 1']
    ops += ['lf slot %x' % v for v in (0, 1, 2, 9, 0xFFFFFFFF, 0xFF, 0x16)] + [put(b0has=9, b1has=9, b2has=9), 'lf slot 9', put(b0has=0xFF), 'lf slot ffffffff', 'lf slot 9', put(b1has=3), 'lf slot 9']
    ops += [put(b2n=2, b2has=1, b2ask=7), 'lf calc']
    for state in range(0x4B, 0x55):   # those in which they keep what they have
        ops += [put(state=state, b2ask=8 + state % 2), 'lf calc']
    out['buttons'] = ops
    # How far he is in a wall, toward where he is to be
    ops = still()
    for now, to in itertools.product([0, 0x80000000, 1, b(0.25), b(0.5), b(0.5) + 1, b(0.5) - 1, ONE, b(-1), b(1e9), INF, NAN], repeat=2):
        ops += [put(free=now, tofree=to, left=b(300), item26=now & 1), 'lf calc']
    out['into'] = ops
    # The gauge being filled
    ops = still()
    for _ in range(150):
        ops += [put(filling=r.choice((1, 5, 0x7FFFFFFF)), left=number(r, 600, 0), fillnow=number(r, 0, 1, 10, 11, 100), fillto=number(r, 0, 1, 10, 11, 100, 600), free=r.choice((0, ONE)),
                    tofree=0, warned=r.getrandbits(4), used=r.getrandbits(1)), 'lf calc']
    ops += [put(filling=3, fillnow=b(100), fillto=b(101)), 'lf calc', put(filling=3, fillnow=b(0), fillto=b(35))] + ['lf calc'] * 12
    ops += [put(filling=1, fillnow=0xFF7FFFFF, fillto=0x7F7FFFFF), 'lf calc', put(filling=1, fillnow=b(1e30), fillto=b(1e30 * 1.01)), 'lf calc']
    ops += [put(filling=1, fillnow=NEG_INF, fillto=b(5)), 'lf calc', put(filling=1, fillnow=b(5), fillto=NEG_INF), 'lf calc', put(filling=1, fillnow=b(1e30), fillto=b(5)), 'lf calc']
    out['filled'] = ops
    # By itself, off the wall; used there though he isn't on one; and not at all
    ops = still()
    for _ in range(120):
        big = r.getrandbits(1)
        ops += [put(filling=r.choice((0, 0, 0x80000000, 0xFFFFFFFF)), big=big, left=number(r, 599, 600, 899, 900, 0, 1), use=number(r, 1, 0.5), warned=r.getrandbits(8), used=r.random() < 0.3,
                    wait=r.choice((0, 0, 0, 1, 2, 0xFFFFFFFF, 0x80000000)), free=r.choice((0, ONE, ONE, ONE, b(0.5), ONE - 1, ONE + 1, NAN)), tofree=r.choice((0, ONE, ONE)), item26=r.getrandbits(1)), 'lf calc']
    for state in list(range(0xB2)) + [0xFFFF]:
        if state != BREAK:
            ops += [put(filling=0, left=b(5), use=ONE, used=0, wait=0, free=ONE, tofree=ONE, state=state), 'lf calc']
    ops += ['lf event o', put(state=0), 'lf calc', put(free=0, tofree=0, left=ONE), 'lf calc']
    out['gauge'] = ops
    # On the wall: used, with its two warnings, and at its end put out of the wall, where the state lets it
    ops = still() + [put(free=0, tofree=0)]
    shares = (0.1, 0.3, 1.0)
    for _ in range(200):
        big = r.getrandbits(1)
        ops += [put(big=big, left=number(r, *(v * (900 if big else 600) for v in shares), 1, 0), use=number(r, 1, 0, 0.5), warned=r.choice((0, 1, 7, 8, 15, 16, 24, 0xFFFFFFFF)),
                    wallnow=r.random() < 0.2, state=r.choice((0, 1, 0x69, 0x5D, 0x5E, 0x5F, 0x60, 0x61, 0x62, 0x63)), free=0, tofree=r.choice((0, 0, 1, ONE))), 'lf calc']
    for big, share in ((0, 600), (1, 900)):
        for edge in shares:
            for d in range(-3, 4):
                ops += [put(big=big, left=b(edge * share + 1) + d, use=ONE, warned=0, wallnow=0, state=0), 'lf calc']
    for state in list(range(0xB2)) + [0xFFFF]:
        ops += [put(free=0, tofree=r.choice((0, ONE)), left=(b(0.5), ONE, NAN, ONE)[state % 4], use=ONE, wallnow=0, warned=1, state=state), 'lf calc']   # less left than a frame takes, and just as much
    out['onwall'] = ops
    # The stick off the wall: how far and which way, the two counts that hold it back, and what is added to it
    ops = still()
    for i in range(260):
        x, y = number(r, 0, 1, 0.7071068, 0.25), number(r, 0, 1, 0.7071068, -1)
        if i % 3 == 0:
            x, y = b(r.uniform(-1, 1)), b(r.uniform(-1, 1))
        of = r.choice((0, 1, 5, 30, 0xFFFFFFFF))
        ops += [put(dead=r.choice((0, 0, 0, 1, 2, 9)), slow=r.choice((0, 0, 1, 2, 3, 5, 6, 30, 31, 0xFFFFFFFF)), slowof=of, addx=r.choice((0, 0, number(r))), addy=r.choice((0, 0, number(r))),
                    free=r.choice((ONE, ONE, ONE, 0))), 'lf yaw %x' % r.getrandbits(32), 'lf stick %x %x' % (x, y), 'lf calc']
    out['stick'] = ops
    # On the wall: every angle, close about 45 and 75 degrees off the level; the wall's own way
    ops = still() + [put(free=0, tofree=0)]
    import math
    for i in range(330):
        side = r.choice((0, 180))
        d = side + r.choice((1, -1)) * r.choice((r.uniform(0, 90), 45 + r.uniform(-0.2, 0.2), 75 + r.uniform(-0.2, 0.2), r.uniform(45, 75)))
        x, y = b(math.cos(math.radians(d)) * r.uniform(0.2, 1.2)), b(math.sin(math.radians(d)))
        if i % 11 == 0:
            x, y = r.choice(ODD), r.choice(ODD)
        ops += [put(free=0, tofree=0, left=b(500), dead=r.choice((0, 0, 0, 2)), slow=r.choice((0, 0, 3)), slowof=5, wallx=number(r, 1, 0), wallz=number(r, 1, 0), addx=r.choice((0, 0, b(0.125))),
                    addy=r.choice((0, 0, b(-0.125))), far=ONE, side=ONE), 'lf stick %x %x' % (x, y), 'lf yaw %x' % r.getrandbits(32), 'lf calc']
    for steep, level in ((ONE, ONE), (0x30000000, 0x10000000), (0x20000000, 0x10000000), (0x20000008, 0x1FFFFFF8)):   # the two angles, made up
        ops += [put(dead=0, slow=0, addx=0, addy=0), 'lf corners %x %x' % (steep, level)] + [o for v in (0.1, 0.5, 1, 2) for o in ('lf stick %x %x' % (ONE, b(v)), 'lf calc')]
    out['along'] = ops + ['lf corners 35555560 20000000', 'lf calc']
    # His weight
    ops = still()
    for flags in range(16):
        for wall in (0, ONE):
            for speed in (0, b(-0.474), b(-0.475), b(-0.4751), b(-0.5), b(-3), b(0.3), INF, NEG_INF, NAN, 0x7F7FFFFF, 0x80000000):
                ops += [put(ground=flags, free=wall, tofree=wall, left=b(500), speedy=speed, weight=r.choice((0, ONE, b(0.5), b(0.5), NAN))), 'lf calc']
    for d in range(-3, 4):   # close about the fastest he falls, with no weight
        ops += [put(ground=0, free=ONE, tofree=ONE, speedy=0xBF000000 + d, weight=0), 'lf calc']
    out['weight'] = ops
    # Where he looks
    ops = still()
    for i in range(120):
        head = [r.uniform(-20, 20) for _ in range(3)]
        look = [number(r, h, h + 0.25, h + 0.5) for h in head]
        head = [b(h) for h in head]
        if r.random() < 0.15:
            head[r.randrange(3)] = r.choice(ODD)
        ops += [put(looks=i % 8 != 0 and r.choice((1, 0xFF)), lookx=look[0], looky=look[1], lookz=look[2], pull=number(r, 0.07), way=r.getrandbits(32)), 'lf head %x %x %x' % tuple(head),
                'lf say way %x %x %x' % (number(r), number(r), number(r)), 'lf calc']
    out['looks'] = ops
    # What it asks his machine and gives his step; the place he may act on; his frame while another moves him
    ops = still()
    for state in (0, 1, 2, BREAK, 0x4D, 0xB1):
        for m20 in (0, 7, 8, 9):
            ops += [put(state=state, free=0 if state == BREAK else ONE, tofree=0 if state == BREAK else ONE, m20=m20, nohow=r.choice((0, 0, 1, 2)), isplace=r.getrandbits(8)), 'lf say place %x %x %x %x' % (r.choice((0, 1, 0xFF)), number(r), number(r), number(r)), 'lf calc']
    ops += [put(quiet=1), 'lf calc', 'lf event o', 'lf calc', put(quiet=0xFF), 'lf calc']
    out['asked'] = ops
    # How few hearts are few, by how many there are; not in an event, nor when he is calm
    ops = still()
    for most in (0, 4, 8, 0x0B, 0x0C, 0x0D, 0x10, 0x12, 0x14, 0x18, 0x1A, 0x1C, 0x1E, 0x20, 0x22, 0x24, 0x28, 0x50, 0x80, 0xFF):
        for hearts in (0, 1, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 0x80, 0xFF):
            ops += [put(most=most, hearts=hearts), 'lf calc']
    ops += [put(most=0x0C, hearts=1, calm=1), 'lf calc', put(calm=0), 'lf event o', 'lf calc', put(calm=1), 'lf calc']
    out['hearts'] = ops
    # "Run": begun once he is on the ground, left to go on, and let go
    ops = still()
    for ground, stood, kind, state in ((0, 0, 0, 0), (1, 0, 0, 0), (8, 0, 0, 0), (6, 0, 0, 0), (0, 1, 0, 0), (1, 0, 8, 0), (1, 0, 7, 0), (1, 0, 0, BREAK), (1, 0, 0, 0x45), (9, 1, 3, 1)):
        for entry in ('n 0', '1 7', '1 8'):
            for word, flags, of, serial, set_, alive in ((7, 0, 'n', 1, 1, 1), (7, 4, 'n', 1, 1, 1), (7, 0x40, '1', 1, 2, 1), (7, 0xFFFFFFBB, '1', 1, 1, 1), (7, 0xFFFFFFFF, '1', 1, 1, 1), (7, 0, '1', 1, 1, 0),
                                                         (7, 0, '1', 1, 2, 1), (7, 0, '1', 1, 1, 0xFFFFFFFF)):
                ops += [put(ground=ground, stood=stood, state=state, free=0 if state == BREAK else ONE, tofree=0 if state == BREAK else ONE), 'lf say kind %x' % kind, 'lnemit 1 %x %x' % (set_, alive), 'lf entry 1 %x %x %s %x' % (word, flags, of, serial), 'lf run ' + entry, 'lf calc']
    ops += [put(ground=1, state=0), 'lf say kind 0', 'lf gone effects', 'lf run 1 7', 'lf entry 1 8 4 n 0', 'lf calc', 'lf run 1 8', 'lf calc', 'lf run n 5', 'lf calc', put(ground=0), 'lf calc']
    out['run'] = ops
    # The wall he may go into, asked by itself and by the empty gauge
    ops = still()
    good = dict(nowall=0, nowall2=0, tofree=ONE, ground=1, stood=0, speedy=b(-1), groundis=0, groundkind=0, found=1, wallatx=b(4), wallaty=b(5), wallatz=b(6), wallwayx=b(0.6), wallwayy=0,
                wallwayz=b(0.8), foundword=0x1234, wallnow=0, nohow=5)
    ways = [{}, {'nowall': 1}, {'nowall2': 1}, {'tofree': ONE - 1}, {'tofree': 0}, {'tofree': 0, 'wallnow': 1}, {'ground': 0}, {'ground': 6}, {'ground': 8}, {'ground': 0, 'stood': 1}, {'ground': 0, 'speedy': 0},
            {'ground': 0, 'speedy': 0x80000000}, {'ground': 0, 'speedy': NAN}, {'ground': 0, 'speedy': 0x80000001}, {'groundis': 0x80, 'groundkind': 0xC}, {'groundis': 0x80, 'groundkind': 0xB},
            {'groundis': 0x7F, 'groundkind': 0xC}, {'groundis': 2, 'groundkind': 9}, {'groundis': 2, 'groundkind': 0xC}, {'groundis': 0, 'groundkind': 0xC}, {'found': 0}, {'found': 2}, {'found': 0xFF}]
    ways += [{'wallwayy': y, 'wallwayx': number(r), 'wallwayz': number(r)} for y in ODD for _ in range(2)] + [{'wallwayy': b(1), 'wallwayx': 0, 'wallwayz': 0}]
    for at in ways:
        for blocked in ('0', '1', '0 1', '0 0'):
            for on in (1, 0):
                if on == 0 and blocked != '0':
                    continue
                ops += [put(**{**good, **at}), 'lf flag fa %x' % on, 'lf say wall ' + blocked, 'lf ahead 0', 'lf say wall ' + blocked, 'lf ahead 1', 'lf say wall ' + blocked, 'lf ask 1 0',
                        'lf say wall ' + blocked, 'lf ask 0 0', 'lf say wall ' + blocked, 'lf ask 0 1']
    ops += ['lf flag fa 1', put(**good), put(tofree=0, request=0x5F), 'lf ask 1 0', put(request=0x5E), 'lf ask 1 0', 'lf ask 1 0', put(tofree=0), 'lf ask 1 0', 'lf ask 0 0', put(tofree=0, free=0, left=0, use=ONE, state=0x5F), 'lf calc']
    for state in range(0x55, 0x70):
        for at in ({}, {'tofree': 0}):
            ops += [put(**{**good, **at}, free=0, left=0, use=ONE, state=state), 'lf say wall 0', 'lf calc']
    out['walls'] = ops
    # An event that takes him, by the state he is in; and the four rooms and a kind that keep something of his
    ops = still()
    for state in (0, 0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x23, 0x24, 0x25):
        for event in 'n24o':
            for taken in (0, 1):
                ops += [put(state=state, taken=taken, speedx=ONE, speedy=b(2), speedz=b(3), looks=0, nowall2=1), 'lf event ' + event, 'lf calc']
    ops += still()
    for kind, n in ((0, 0x2A), (0, 0x29), (5, 9), (5, 8), (0x16, 2), (0x16, 1), (4, 0xE), (4, 0xD), (2, 0), (2, 1), (1, 0x2A), (3, 9), (6, 9), (0x15, 2), (0x17, 2), (0xFF, 0x2A), (0x80, 0), (7, 0)):
        for flag in (0, 1):
            ops += [put(m7c=0, mcd=5), 'lf flag f2 %x' % flag, 'lf room %x %x' % (kind, n), 'lf calc']
    out['taken'] = ops
    # Whom he holds: there, of another class, another number, or let go
    ops = still()
    for c in 'amh':
        for n, mine in ((0x400001, 0x400001), (0x400002, 0x400001)):
            for keeps in (0, 1, 0xFF):
                ops += ['lf held %s %x %x' % (c, n, keeps), put(held=mine), 'lf calc']
    ops += ['lf held -', put(held=0x400001), 'lf calc', 'lf calc']
    out['holds'] = ops
    # Everything at once
    ops = still()
    floats = [n for n in STILL if n in ('left', 'use', 'fillto', 'fillnow', 'addx', 'addy', 'weight', 'pull') or n[:-1] in ('at', 'speed', 'look', 'pair', 'wallat', 'wallway')]
    for _ in range(120):
        at = {n: number(r) for n in floats}
        at.update(quiet=0, free=r.choice((0, ONE, ONE, b(0.5))), tofree=r.choice((0, ONE)), wallx=number(r), wallz=number(r), hearts=r.randrange(16), most=r.choice((0xC, 0x10, 0x1C, 0x28)), looks=r.getrandbits(1),
                  taken=r.getrandbits(1), calm=r.random() < 0.2, nowall=r.random() < 0.1, nowall2=r.random() < 0.1, warned=r.getrandbits(4), wait=r.choice((0, 0, 3)), filling=r.choice((0, 0, 0, 1)),
                  big=r.getrandbits(1), used=r.getrandbits(1), dead=r.choice((0, 0, 4)), slow=r.randrange(6), slowof=5, ground=r.getrandbits(4), stood=r.getrandbits(1), state=r.randrange(0xB2),
                  groundis=r.getrandbits(8), groundkind=r.choice((0, 9, 0xC)), m20=r.choice((0, 8)), found=r.randrange(3), nohow=r.randrange(3), wallnow=r.random() < 0.2, way=r.getrandbits(32),
                  b0ask=r.choice((0xFE, 0, 0xFF)), b1ask=r.choice((0xFE, 0xFF, 3, 4)), b2ask=r.choice((0xFE, 3, 4, 5)))
        if at['state'] == BREAK:
            at.update(free=0, tofree=0)
        ops += [put(**at), 'lf stick %x %x' % (number(r), number(r)), 'lf yaw %x' % r.getrandbits(32), 'lf event ' + r.choice('nnnn24o'), 'lf flag fa %x' % r.getrandbits(1), 'lf flag f2 %x' % r.getrandbits(1),
                'lf room %x %x' % r.choice(((0, 0x2A), (2, 0), (5, 1), (0x16, 2))), 'lf say wall %x %x' % (r.getrandbits(1), r.getrandbits(1)), 'lf say kind %x' % r.choice((0, 8)),
                'lf say way %x %x %x' % (number(r), number(r), number(r)), 'lf calc']
    out['all'] = ops
    return out


def nulls():
    """(ops, where the original stops): what is not there, each just before his frame, or before a question of it."""
    frame = still() + ['lf calc']
    out = [(frame[:-1] + ['lf gone ' + w, 'lf calc'], at) for w, at in (
        ('machine', 0x540048), ('gauge', 0x2D3CEC), ('stick', 0x31E338), ('input', 0x31E388), ('moves', 0x3426E4), ('camera', 0x54D0E8), ('view', 0x54D0EC), ('events', 0x53F4C4), ('world', 0x1DE88C),
        ('place', 0x2D12FC), ('model', 0x28C920))]
    out += [(still() + [put(looks=1), 'lf gone model', 'lf calc'], 0x53ECB4), (still() + [put(hearts=1), 'lf gone sound', 'lf calc'], 0x587B54),
            (still() + [put(held=0x400001), 'lf gone actors', 'lf calc'], 0x52FBA8), 
            (still() + ['lf flag fa 1', 'lf gone contacts', 'lf ahead 0'], 0x52E6EC),
            (still() + ['lf gone events', 'lf ahead 0'], 0x584BB0), (still() + ['lf flag fa 1', put(tofree=ONE), 'lf gone moves', 'lf ahead 0'], 0x52E67C),
            (still() + ['lf flag fa 1', put(tofree=ONE), 'lf gone moves', 'lf ahead 1'], 0x52E6CC), (still() + [put(tofree=0), 'lf gone machine', 'lf ask 1 0'], 0x53F98C), (still() + [put(tofree=0), 'lf gone action', 'lf ask 1 0'], 0x53F990),
            (still() + [put(tofree=0), 'lf gone place', 'lf ask 1 0'], 0x1DCF14), (still() + ['lf flag fa 1', put(tofree=ONE, found=1), 'lf gone machine', 'lf ask 1 0'], 0x28F7B0),
            (still() + ['lf flag fa 1', put(tofree=ONE, found=1), 'lf gone action', 'lf ask 1 0'], 0x2D55D8)]
    return out


ASKED = 'the machine is asked for a state here, a number in the code, and 0x0028F7B0 gives nothing for -1 and -2 alone'
STEP = 'the step is above 0, so a number less it is never above the number, nor the number above itself and it'
RECORD = "a type's record is made on the first ask: 0x00100174 answers not 0 then"
EVENTS = 'with no events 0x001DE61C has stopped before'
WAIVED = {(0x001DCE7C, 'held'): ASKED, (0x001DCF04, 'held'): ASKED, (0x001DE4B4, 'held'): RECORD, (0x001DE578, 'held'): STEP, (0x001DE5A0, 'failed'): STEP,
          (0x002D3D7C, 'held'): STEP, (0x002D3DA4, 'failed'): STEP, (0x001DE740, 'failed'): EVENTS, (0x001DE744, 'failed'): EVENTS}


def run(c, name, groups, functions, more=()):
    drawn = frames(random.Random(461))
    cases = [(NORMAL, READY + drawn[g], None) for g in groups] + list(more)
    dead = [w for w in WAIVED if any(a <= w[0] < a + n for a, n in functions)]
    startup_run.run(c, name, cases, functions=functions, dead=dead, start=READY)


@test('link_frame', sources=startup_run.SOURCES + ME)
def link_frame(c):
    """The frame's own order; the buttons; how far he is in a wall; the low-hearts sound; the events and rooms; what is not there."""
    run(c, 'link_frame', ('buttons', 'into', 'asked', 'hearts', 'taken', 'holds', 'all'),
        [(0x001DE420, 0x3FC), (0x001DE858, 252), (0x001DDAF0, 72), (0x002D12F8, 80), (0x002D4460, 80), (0x002D450C, 80), (0x0053F910, 28), (0x00540048, 20), (0x00540074, 16)],
        [(NORMAL, READY + ops, 'fault@%x' % at) for ops, at in nulls()])


@test('link_frame_gauge', sources=startup_run.SOURCES + ME)
def link_frame_gauge(c):
    run(c, 'link_frame_gauge', ('filled', 'gauge', 'onwall'), [(0x002D3CD4, 0x2F4), (0x0053F4BC, 52), (0x0053F998, 28)])


@test('link_frame_stick', sources=startup_run.SOURCES + ME)
def link_frame_stick(c):
    """The stick, free and on a wall; his weight; and where he looks."""
    run(c, 'link_frame_stick', ('stick', 'along', 'weight', 'looks'), [(0x0031E324, 432), (0x0054D04C, 176), (0x003426E4, 112), (0x001DD1D8, 324), (0x0028C920, 52)])


@test('link_frame_wall', sources=startup_run.SOURCES + ME)
def link_frame_wall(c):
    """The wall he may go into, or comes out of; and the effect "Run"."""
    run(c, 'link_frame_wall', ('walls', 'run'), [(0x001DCE44, 228), (0x001DCF58, 356), (0x0052E620, 424), (0x0053F98C, 12)])


@test('link_frame_sound', sources=startup_run.SOURCES + ME)
def link_frame_sound(c):
    """0x00587B50, which holds a sound by its name: a new one, the same again, with the record and without, no such name, and none left."""
    start = [POPEN % 5, 'sring 1', 'ssnd 0 0 1', 'sid x 5', 'sid y 6', 'sid none ffffffff']
    cases = [(NORMAL, start + ops) for ops in (['sname x 1', 'sname x 1', 'sname y 0', 'sname none 1', 'sname x 0', 'ssnd 3 0 1', 'sname y 1'], ['sname x 0', 'sname y 1'], ['setake'] * 0x81 + ['sname x 1'])]
    cases.append((NORMAL, start + ['ssysn 40', 'sname x 1'], 'fault@25baf0'))
    startup_run.run(c, 'link_frame_sound', cases, functions=[(0x00587B50, 44)])
