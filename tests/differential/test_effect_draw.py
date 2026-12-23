"""The effects' drawing (docs/effects.md, "The drawing"): the holder's draw (0x002E39E8), a set's (0x003F8250) and what they are
made of, against the original after the whole start, on made-up sets, emitters and pools (tests/objects/startup_effect_draw.py).
What draws the particles is tested elsewhere (test_effect_plain.py), so the three handlers are answered on both sides: which was called, for which emitter, held or
not, and where its commands go are compared in the order they come."""
import random
import struct

import startup_run

from check import test
from test_startup import NORMAL, WHOLE_START, _w

ME = ['tests/differential/test_effect_draw.py', 'tests/differential/test_startup.py']
F = lambda v: '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
FS = lambda *v: ' '.join(F(x) for x in v)
FUNCTIONS = [(0x002E39E8, 0x3CC), (0x003F8250, 544), (0x003F8470, 144), (0x00689C8C, 364), (0x003EF0F8, 0x140), (0x003CBA0C, 0x30), (0x0012E7EC, 0x68),
             (0x0051E92C, 20), (0x002E361C, 708)]
START = WHOLE_START + ['fdblock 0', 'fdfresh']
A, B, C = 1, 2, 3


def fxset(i, g=0, live=1, n=None, gen=5, held=0, b283=0, emitters=()):
    """Set i with these emitters: (number, handler, generation, rate's word, data's kind, child flags)."""
    ops = ['fxset %x %x %x %x %x %x %x' % (i, g, live & 0xFFFFFFFF, len(emitters) if n is None else n & 0xFFFFFFFF, gen, held, b283)]
    return ops + ['fxemit %x %x %x %x %x %x %x %x' % ((i, k) + e) for k, e in enumerate(emitters)]


def sets():
    """0x003F8250 and 0x003F8470: each way a set is left out, each an emitter is, the counts, the lists' ends."""
    ops = ['fxon', 'fxcount 1 3 50 700', 'fxcount 2 b 60 800', 'fxcount 3 fffffff0 70 900', 'fxstate 11']
    both = lambda i: ['fxdraw %x 0' % i, 'fxdraw %x 1' % i]
    many = tuple((e, (A, B, C)[e % 3], 5, e & 1, (1, 0, 1, 2, 1)[e % 5], (1, 1, 0, 1, 3)[e % 5]) for e in range(16))
    ops += fxset(0, emitters=many) + both(0) + ['fxdraw 0 3', 'fxdraw 0 80000000']
    # one emitter: counted or not, with child particles or without, of the set's generation or not, with no handler
    for h in (A, B, C):
        for gen, rate, kind, child in ((5, 1, 1, 1), (5, 0, 1, 1), (5, 0x80000000, 1, 2), (5, 1, 0, 1), (5, 1, 2, 1), (4, 1, 1, 1), (0xFFFFFFFF, 1, 1, 1)):
            for b283 in (0, 1):
                ops += fxset(1, b283=b283, emitters=((3, h, gen, rate, kind, child),)) + both(1)
    ops += fxset(1, emitters=((3, 0, 5, 1, 1, 1), (4, B, 5, 1, 1, 1))) + both(1)
    # the set's own two bytes
    for held in (0, 1, 0x80, 0xFF):
        for b283 in (0, 1, 0x80):
            ops += fxset(2, held=held, b283=b283, emitters=((1, B, 5, 1, 1, 1),)) + both(2)
    # an emitter its own step ends: not drawn, but counted among the stepped
    ops += fxset(3, emitters=((5, A, 5, 1, 1, 1), (6, C, 5, 1, 1, 1))) + ['fxends 6'] + both(3) + fxset(3, emitters=((5, A, 5, 1, 1, 1),)) + ['fxends 5', 'fxdraw 3 1', 'fxdraw 3 0', 'fxends']
    # its step leaves the set with none alive: the rest drawn all the same, then off its list
    ops += fxset(3, emitters=((5, A, 5, 1, 1, 1), (6, C, 5, 1, 1, 1))) + fxset(2) + ['fxlink 0 3 2', 'fxspent 6 3', 'fxdraw 3 1', 'fxdraw 3 0', 'fxlink 0', 'fxspent ff 0']
    # none alive, or no places
    for live, n in ((0, 1), (-1, 1), (1, 0), (1, -3), (0, 0), (-0x80000000, 1)):
        ops += fxset(4, live=live, n=n, emitters=((7, A, 5, 1, 1, 1),)) + ['fxdraw 4 0', 'fxlink 0 4', 'fxdraw 4 0']
        for at in (0, 1, 2):   # with neighbors: taken off the list from its head, middle and tail
            order = [5, 6]
            order.insert(at, 4)
            ops += fxset(5) + fxset(6) + fxset(4, live=live, n=n, emitters=((7, A, 5, 1, 1, 1),)) + ['fxlink 0 ' + ' '.join('%x' % i for i in order), 'fxdraw 4 1', 'fxlink 0']
    # held out of the counts, with none alive: left where it is
    ops += fxset(5) + fxset(4, live=0, held=1, b283=1) + ['fxlink 0 4 5', 'fxdraw 4 0', 'fxlink 0']
    return ops


def unlinks():
    """0x003F8470 on lists of one to four, from every place, and on lists whose ends do not name what they should."""
    ops = []
    for g in (0, 7, 11, 0x3F):
        for n in range(1, 5):
            for at in range(n):
                ops += [x for i in range(n) for x in fxset(i, g=g)] + ['fxlink %x %s' % (g, ' '.join('%x' % i for i in range(n))), 'fxunlink %x' % at, 'fxunlink %x' % at, 'fxlink %x' % g]
    # a set linked in one group's list and naming another's, whose ends it is not
    return ops + fxset(0, g=2) + fxset(1, g=2) + fxset(2, g=2) + ['fxlink 1 0 1 2', 'fxunlink 0', 'fxlink 1 0 1 2', 'fxunlink 1', 'fxlink 1 0 1 2', 'fxunlink 2', 'fxlink 1']


EYES = ['fxeye 0 3 ' + FS(1.0, 900.0, 0.4, -0.4, -0.7, 0.6), 'fxeye 1 3 ' + FS(0.5, 700.0),
        'fxeye 2 3 ' + ' '.join(F((k % 5 == 0) * 1.5 + k * 0.125) for k in range(16))]


def played():
    """Pools 0 to 2 (and numbers past the four): the camera's constants for each eye, the fog, the commands played back."""
    ops = ['fxon'] + ['fxpool %x 1 40 100' % p for p in range(3)]
    n = 0
    play = lambda p, left=1, rest='0 0 0 0': 'fxplay %x %x %s' % (p, left, rest)
    for k, e in enumerate(EYES):
        for p in (0, 1, 2):
            for left in (1, 0):
                n += 1
                ops += ['fxfill %x' % n, e, play(p, left)]
        ops += ['fxeye %x 2' % k, play(1), 'fxeye %x 0' % k, play(1)]   # the finished one alone to be made, and neither
    for i, fog in enumerate(('0 0 11 22 33', '1 0 44 55 66', '0 1 77 88 99', 'ff 80 0 ff aa', '1 1 1 2 3')):
        ops += ['fxfog %s %x' % (fog, i), play(0), play(0, 0), play(1)]
    for words, at in ((0, '-'), (0x40, '-'), (0, '200'), (1, '200'), (3, '204'), (0x1FFFF, '0'), (0x40000001, '10')):
        ops += [y for p in (0, 1, 2) for y in ('fxpool %x 2 %x %s' % (p, words, at), play(p))]
    ops += [play(p, left) for p in (4, 5, 0x80000000, 0xFFFFFFFF) for left in (0, 1)]   # drawn as pool 0 is, with no camera
    # nothing: an empty pool, or the drawing held; and what holds only the step
    for hold in (1, 2, 3, 0xFFFFFFFD, 4):
        ops += [play(p, 1, '0 0 0 %x' % hold) for p in (0, 1, 2)]
    ops += ['fxpool 1 0 40 100', 'fxpool 2 ffffffff 40 100', play(1), play(2), 'fxpool 0 0 40 100', play(0), play(4)]
    return ops + ['fxpool 1 1 40 100', 'fxpool 0 1 40 100', play(0, 1, '1 1 1 0'), 'fxnone 6', play(0), play(1)]


def bottom():
    """Pool 3, stepped and written there and then: sorted, each set by its group's flag, group 7's own for the drawing alone."""
    rng = random.Random(368)
    ops = ['fxon', 'fxfill 5', 'fxcount 1 1 2 3', 'fxcount 2 10 20 30', 'fxcount 3 100 200 300', 'fxstate 0']
    play = lambda rest='0 0 0 0', left=1: ['fxplay 3 %x %s' % (left, rest)]
    pool = lambda *entries: 'fxpool 3 %x 0 -%s' % (len(entries), ''.join(' %x %s' % (i, F(d) if not isinstance(d, str) else d) for i, d in entries))
    for i in range(8):
        ops += fxset(i, g=0xAB00 | 7, emitters=tuple(((2 * i + k) % 16, rng.choice((A, B, C)), 5, rng.randrange(2), rng.randrange(2), 1) for k in range(2)))
    ops += [pool((0, 1.0))] + play() + play(left=0)
    # held by the engine's +0x22, by the holder's +0xA0, by both, and whatever the flag was before
    for flag in (0, 1, 2, 0x80, 0xFF):
        ops += ['fxuse 7 %x' % flag] + play('1 0 0 0') + play('0 1 0 0') + play('80 80 0 0') + play()
    ops += ['fxuse 7 1']
    # orders: every count to nine, equal depths, both zeros and a NaN
    for n in range(1, 10):
        for _ in range(3):
            ops += [pool(*[(rng.randrange(8), rng.choice((0.0, -0.0, 1.0, rng.uniform(-900, 900)))) for _ in range(n)])] + play()
    ops += [pool(*[(k % 8, '7fc00000' if k in (2, 5) else float(-k)) for k in range(8)])] + play()
    ops += [pool(*[(k % 8, rng.uniform(-9, 9)) for k in range(0x20)])] + play()
    # sets of other groups: their own flag, and past the twelve the first group's
    for g, use, flag in ((3, 3, 0), (3, 3, 1), (3, 3, 2), (3, 3, 0xFF), (0x0C, 0, 0), (0xFF, 0, 1), (0x0B, 0xB, 0)):
        ops += ['fxuse %x %x' % (use, flag)] + fxset(1, g=0xAB00 | g, emitters=((1, A, 5, 1, 1, 1),)) + fxset(2, g=7, emitters=((2, B, 5, 1, 1, 1),))
        ops += [pool((1, 1.0), (2, 2.0))] + play() + play('1 0 0 0') + ['fxuse %x 1' % use]
    # +0xA1: only what its file's record marks is held
    ops += ['rkerec 0 40000', 'rkerec 1 fffbffff']
    for record in (0, 1):
        ops += ['fxuse 3 0', 'rkeset 1 3 0 %x 0 0 0' % record, 'fxlink 3'] + fxset(1, g=3, emitters=((1, A, 5, 1, 1, 1),)) + [pool((1, 1.0))]
        ops += play('0 0 1 0') + play('1 0 1 0') + play() + ['fxuse 3 1'] + play('0 0 1 0')
    # a set with none alive leaves its list; no sets, none by the count, no entries; the drawing held
    ops += fxset(4, g=7, live=0) + fxset(5, g=7, emitters=((4, C, 5, 1, 0, 0),)) + ['fxlink 7 5 4', pool((4, 1.0), (5, 0.0))] + play() + ['fxlink 7']
    ops += ['fxpool 3 0 0 -'] + play() + ['fxpool 3 ffffffff 0 -'] + play() + [pool((5, 1.0))] + play('0 0 0 2') + play('0 0 0 1')
    return ops + ['fxnone 8'] + play()


FAILED = lambda *a: [(pc, 'failed') for pc in a]
HELD = lambda *a: [(pc, 'held') for pc in a]
DEAD = (
    _w('the cursor was begun here, so no piece waits for its length and this call ends the first one', (0x002E3BF8, 'failed'), (0x002E3C28, 'held'),
       *[(pc, 'run') for pc in (0x002E3BFC, 0x002E3C00, 0x002E3C04, 0x002E3C08, 0x002E3C0C)]) +
    _w('pool 3\'s count read again: it was not 0 at the start', *HELD(0x002E3C6C)) +
    _w('the loop runs below the count', *FAILED(0x002E3CCC)) +
    _w('0x003CBA0C has always written something', *HELD(0x002E3D78)) +
    _w('the sort\'s, of two or more: half of them is at least one, twice that no more than all', *HELD(0x00689CCC, 0x00689CE8, 0x00689D58)))


def wraps():
    """0x002E361C: the first camera set by its look-at camera and its perspective, or its direct ones with places near each edge in
    the screen's own units; every margin, both edges of both axes, and numbers that are no place."""
    rng = random.Random(0x2E361C)
    ops = []
    one = lambda k, n: ' '.join(F(k if i % (n // (3 if n == 12 else 4) + 1) == 0 else 0.0) for i in range(n))
    drawn = lambda k: ' '.join(F(rng.uniform(-1, 1) if i % 5 else 1.0) for i in range(k))
    for eye in (1, 2):
        for v in range(4):   # nothing turned at first, then matrices of any kind
            ops += [EYES[1] if eye == 1 else 'fxeye 2 3 ' + (one(1.0, 16) if not v else drawn(16))]
            ops += ['fxview %x %s' % (k, (one(1.0, n) if not v else drawn(n))) for k, n in ((0, 12), (1, 12), (2, 12), (3, 16))]
            for size in (0.0, -0.0, 0.45, 1.0, -2.0, 1e30, float('inf'), float('nan')):
                at = []
                for _ in range(12):
                    at += [rng.choice((-1, 1)) * rng.choice((h, h + 9.0, h + 20.0, h + 20.5, 3 * h, 0.0, rng.uniform(0, 2 * h))) for h in (240.0, 200.0)]
                    at += [rng.choice((0.0, 1.0, rng.uniform(-60, 60)))]
                ops += ['fxwrap %s %s' % (F(size), FS(*at))]
            ops += ['fxwrap %s %s' % (F(1.0), FS(*[rng.choice((float('nan'), float('inf'), float('-inf'), -0.0, 1e38, 230.0, -230.0)) for _ in range(36)]))]
    return ops + ['fxwrap 0']


def in_parts(ops, size=36):
    """The ops as cases of at most `size` drawings: a frame block holds only so many. What set the case up is played again before
    each: every op that is no drawing."""
    parts, set_up, count = [[]], [], 0
    for x in ops:
        if x.startswith('fxplay'):
            count += 1
            if count > size:
                parts.append(list(set_up))
                count = 1
        else:
            set_up.append(x)
        parts[-1].append(x)
    return parts


@test('startup_effect_draw', sources=startup_run.SOURCES + ME)
def effect_draw(c):
    """Sets drawn and taken off their lists; pools played back for each eye with the fog; the bottom screen's drawn there and
    then; each null pointer read through; and each handler's own slots, which stop where they have no port."""
    cases = [(NORMAL, START + x) for x in (sets(), unlinks(), ['fxstencil 0', 'fxstencil 1'], wraps(), *in_parts(played()), *in_parts(bottom()))]
    # the three screens' draws, with nothing of the scene's but the effects: each of the seven calls
    # (the eyes told apart again before each: the faders' nodes make both anew, the same with the slider down)
    cases.append((NORMAL, START + ['fxon', 'fxfill 7', EYES[0], 'fxfog 1 0 1 2 3 4', 'fxpool 0 1 40 100', 'fxpool 1 1 48 200', 'fxpool 2 1 50 300', 'fxpool 3 1 0 - 0 0'] +
                  fxset(0, g=7, emitters=((0, A, 5, 1, 1, 1), (4, B, 5, 1, 1, 1))) +
                  ['fdtask 214 3', 'fdtask 218 3', 'fdtask 21c 3', 'fdtask 220 3', 'fxfrom', 'fdslot 0', 'fxfill 8', 'fdslot 1', 'fxfill 9', 'fdslot 2', 'fxunlink 0', 'fdtask 218 7', 'fdslot 1']))
    one = fxset(0, emitters=((0, A, 5, 1, 1, 1),))
    ready = ['fxon', 'fxpool 0 1 40 100', 'fxpool 1 1 40 100', 'fxpool 2 1 40 100', 'fxpool 3 1 0 - 0 0', EYES[0]] + one
    cases += [(NORMAL, START + ready + x, stop) for x, stop in (
        (['fxplay 0 1 0 0 0 0 1'], 'fault@2e3a1c'), (['fxnone 0', 'fxplay 0 1 0 0 0 0'], 'fault@51e934'), (['fxnone 1', 'fxplay 1 1 0 0 0 0'], 'fault@2e3a7c'),
        (['fxnone 2', 'fxplay 0 1 0 0 0 0'], 'fault@57d5cc'), (['fxnone 3', 'fxplay 1 0 0 0 0 0'], 'fault@3ef1cc'), (['fxnone 5', 'fxplay 0 1 0 0 0 0'], 'fault@2e3af0'),
        (['fxnone 4', 'fxplay 2 1 0 0 0 0'], 'fault@3ef14c'), (['fxnone 4', 'fxplay 3 1 0 0 0 0'], 'fault@12e82c'), (['fxnone 7', 'fxplay 3 1 0 0 0 0'], 'fault@2e3c40'),
        (['fdcam 2', 'fxplay 3 1 0 0 0 0'], 'ours@3ef1cc'), (['fxlack 0 0', 'fxdraw 0 0'], 'fault@3f8358'), (['fxlack 0 1', 'fxdraw 0 1'], 'fault@3f837c'),
        (['fxemit 0 0 ff 0 0 0 0 0', 'fxdraw 0 0'], 'fault@3f82f0'), (fxset(1, n=17) + ['fxdraw 1 0'], 'fault@3f82f0'))]
    cases += [(NORMAL, START + ['fxnone 0', 'fxwrap 0'], 'fault@51e6b4'), (NORMAL, START + ['fxnone 1', 'fxwrap 0'], 'fault@51e6b8')]
    # the handlers' own slots
    # (the first's and the third's draws of an emitter with no particles: nothing written. test_effect_plain.py has the rest)
    slots = lambda h: ['fxcall %x c 0' % h] + ['fxcall %x %s %x' % (h, slot, held) for slot in ('10', '14') for held in (0, 1) if h != B]
    cases.append((NORMAL, START + one + [x for h in (A, B, C) for x in slots(h)] +
                  [x for h in (A, B, C) for x in fxset(0, emitters=((0, h, 5, 1, 0, 0),)) + ['fxstate 0', 'fxkill 0 1', 'fxdraw 0 0', 'fxkill 0 1', 'fxcall %x 8 0' % h]]))
    cases += [(NORMAL, START + fxset(0, emitters=((0, h, 5, 1, 1, 1),)) + [x], 'notported@' + at) for h, x, at in (
        (B, 'fxdraw 0 1', '3f5498'), (B, 'fxcall 2 14 1', '3f5734'))]
    startup_run.run(c, 'startup_effect_draw', cases, functions=FUNCTIONS, dead=DEAD, start=START)
