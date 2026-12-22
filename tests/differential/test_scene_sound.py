"""The sound at a scene change (0x004EB6BC and what only it calls) and the buttons' sounds (0x00587BE0, 0x0025BE98,
0x00588004), src/game/sound/scene_sound.cpp; docs/sound.md, "A scene change" and "The buttons' sounds". Each is called
after main on the sound system the game makes, with music and sounds made up on both sides (tests/objects/
startup_soundcmd.py, SCENE_OPS), against the original in Unicorn: the calls to nw::snd in order with their arguments, the
lists the machines and sounds end in, and every word a call may change."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools'), _HERE):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_scene_sound.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x004EB6BC, 0xAC), (0x00296BD0, 0x20), (0x0029450C, 0x138), (0x002DEBA0, 0xAC), (0x0025B398, 0x1C4),
             (0x004EAC54, 0xC8), (0x004EB9F4, 0x2C), (0x00297648, 0x2C), (0x00533078, 0x14), (0x00587BE0, 0x108),
             (0x0025BE98, 0xC8), (0x00588004, 0x44)]
DEAD = [(0x004EACB4, 'failed'), (0x004EACCC, 'failed'), (0x004EAD04, 'failed'),   # a depth of 4 or more has left at 0x004EAC58
        (0x00587C94, 'failed')]   # with no record given it is the stack's own (0x00587C78)
CREDITS = 'BGM_STAFF_CREDIT'
OPEN = ['bsing 4000', 'popen 1 1 5 0 0 0 0 0', 'sinfo 4000003 0', 'slevels 3 5 7 9']


def f(v):
    return '%x' % struct.unpack('<I', struct.pack('<f', v))[0]


def rooms(kind, *groups):
    """The kind's rows, one for each sound group."""
    return 'smap %x %x %x 1 %s' % (kind, len(groups), len(groups), ' '.join('%x' % g for g in groups))


def levels(*v):
    return 'slevels ' + ' '.join('%x' % (x & 0xFFFFFFFF) for x in v)


def scene_cases():
    go = 'schange'
    out = []
    # no scene object; the credits' music playing (kept, but with +0x81), other music, none; held machines
    out.append(([go, go], None))
    out.append((['sid %s 9' % CREDITS, 'sm3h 0 9', 'smove 0 0', go, 'ssys 81 1', go, go], None))
    out.append((['sid %s 9' % CREDITS, 'sm3h 0 8', 'smove 0 0', 'sm3h 1 9', 'smove 1 0', go, 'ssys 81 1', go], None))
    out.append((['sid %s 9' % CREDITS, 'sm3h 0 8', 'smove 0 0', 'sm3 0 6a 1', 'sm3h 1 7', 'smove 1 0', 'sm3 1 38 4', go], None))
    # machines in the second and third lists, one, more, none, playing and not
    for second, third in (((0,), ()), ((), (0,)), ((0, 1, 2), (3, 4)), ((2, 0), (1,))):
        ops = ['sm3h 0 6', 'sm3h 3 7'] + ['smove %x 1' % k for k in second] + ['smove %x 2' % k for k in third]
        out.append((ops + ['sm3 0 40 5', 'sm3 0 64 1', go], None))
    # the sounds in play: in use by their handle or their mark, or not; the player 2 kept
    pool = ['spool 1 5 5 1', 'spool 0 0 6 0', 'spool 0 0 7 1', 'spool 1 8 8 0', 'sringl 1 9 9 0 1', 'sringl 0 0 a 0 0']
    for player in (0x4000002, 0x4000001, 0x4000003, 0xFFFFFFFF):
        out.append((pool + ['sinfo %x 0' % player, go, go], None))
        out.append((pool + ['sinfo %x 0' % player, 'spstop 0', 'spstop 0', 'spstop ffffffff'], None))
    # the engine's +0x25 on each side of 2 and 3, in each state of the first machine
    for state in (0, 1, 3, 0x12, 0xFF):
        for engine in (0, 1, 2, 3, 4, 0xFF, 0x82):
            out.append((['sscene 1 2 0', 'snext 3 1', rooms(3, 0, 4, 0xB), 'sm1w 3c 4', 'sm1w 44 1', 'sm1w 50 2',
                         'sm1w d8 01010101', 'seng %x' % engine, 'sm1st %x' % state, go], None))
    # each kind of the next room and of this one
    for a in range(0, 0x40, 8):
        ops = ['sscene 1 2 0']
        for k in range(a, a + 8):
            ops += ['snext %x 1' % k, rooms(k, 0, 4, 0xB), 'sm1w 3c 5', levels(3, 5, 7, 9), go]
        out.append((ops, None))
        ops = []
        for k in range(a, a + 8):
            ops += ['sscene %x 2 0' % k, 'snext 3 1', rooms(3, 0, 4, 0xB), 'sm1w 3c 5', levels(3, 5, 7, 9), go]
        out.append((ops, None))
    out.append((['sscene 88 0 0', 'snext a6 0', rooms(2, 4), go, 'snext 88 0', go], None))
    # the next room's sound group against the first machine's: 0xB, 0x1A, the same, another; +0x81
    for mark in (0, 1):
        ops = ['sscene 1 2 0']
        for group in (0, 4, 0xA, 0xB, 0xC, 0x1A):
            for now in (0, 4, 0xB, 0x1A, 0x1B):
                ops += ['snext 3 1', rooms(3, 1, group), 'sm1w 3c %x' % now, 'ssys 81 %x' % mark, levels(3, 5, 7, 9), go]
        out.append((ops, None))
    # the same group from room 0x1E of kind 1, and its neighbors
    ops = []
    for here in ('1 1e 2', '0 1e 2', '1 1d 2', '1 1f 2', '1 1e 1', '1 1e 3', '1 1e 10002', '2 1e 2'):
        ops += ['sscene ' + here, 'snext 3 0', rooms(3, 4), 'sm1w 3c 4', levels(3, 5, 7, 9), go]
    out.append((ops, None))
    # a row number past the rows, below 0; a kind with no rows (FIX (A)); no map at all
    out.append((['sscene 1 2 0', rooms(3, 0xB, 4), 'snext 3 7', go, levels(3, 5, 7, 9), 'snext 3 ffffffff', go], None))
    out.append((['sscene 1 2 0', 'snext 3 0', 'smap 3 1 1 0 0', go], 'fault@25b4a4'))
    out.append((['sscene 1 2 0', 'snext 3 0', 'smap ffffffff', go], 'fault@582278'))
    # kind 0x15's music, by the save's flag, with no save, and in state 0
    for ops in ([], ['ssave 1'], ['ssave 1', 'sflag 2d2 1']):
        base = ['slab x', 'ssave ffffffff'] + ops + ['sid &12 21', 'sid &13 22', 'sscene 1 2 0', 'snext 15 0', rooms(0x15, 4)]
        out.append((base + ['sm1st 1', go, go], None))
    out.append((['sm1st 1', go], None))
    out.append((['sobjs 0', go], None))
    # lists that hold nothing and count one
    out.append((['slcount 1 1', 'slcount 2 1', 'slcount 5 1', go], None))
    # what the game's own state holds missing
    for n, stop in ((0x4C, '540a84'), (0x40, '4eb748'), (0x38, '297648')):
        out.append((['ssysn %x' % n, go], 'fault@' + stop))
    # the heap's levels: each depth, with each level kept or not
    for a in (-1, 0, 3):
        ops = []
        for b in (-1, 0, 5):
            for c in (-1, 7):
                for depth in (0, 1, 2, 3):
                    ops += [levels(a, b, c, 9 if depth & 1 else -1), 'slevel %x' % depth]
        out.append((ops + ['slevel 4', 'slevel ffffffff', 'slevel 80000001', levels(a, 1, 2, 3), 'sstart'], None))
    return out


def button_cases():
    out = []
    b = lambda w, x=0.0, p=0.0, r=0, name='x': 'sbutton %s %x %s %s %x' % (name, w, f(x), f(p), r)
    # every way the pane can be missing, with and without a record, and each answer about 3D
    for info in ('ffffffff', '0', '4', 'fffffffb', '6'):
        out.append((['sinfo3 ' + info] + [b(w, 100.0, 20.0, r) for w in (0, 1, 3, 4, 5) for r in (0, 1)], None))
        out.append((['sinfo3 ' + info, 'ssnd 2 0 0'] + [b(5, 100.0, 20.0, r) for r in (0, 1)], None))
    out.append(([b(2, r=1)], 'fault@587cb4'))
    # where the pane is: the middle, each side, on and past the ends, no number, denormal
    nan, inf = float('nan'), float('inf')
    xs = (0.0, -0.0, 1.0, -120.0, 200.0, 239.9, 240.0, 240.1, -239.9, -240.0, -240.1, 1e9, -1e9, nan, inf, -inf, 1e-40)
    for i in range(0, len(xs), 6):
        out.append(([b(4, x, 0.0, 1) for x in xs[i:i + 6]], None))
        out.append(([b(5, x, p, 1) for x in xs[i:i + 6] for p in (-60.0, nan)], None))
    # no such sound; refused by the ring; the pool run out; two at once
    out.append((['sid none ffffffff', b(4, name='none'), 'sring 0 0', 'sinfo 4000001 0', b(4), b(4, r=1)], None))
    out.append((['spool 0 0 6 1'] * 0x7F + [b(4, 50.0, 0.0, 1), b(4, 50.0), b(4, 50.0, 0.0, 1)], None))
    out.append(([b(4, 50.0), 'sid y 6', b(4, -50.0, 0.0, 1, 'y'), b(4, 50.0, 0.0, 1), 'schange', b(4, 50.0)], None))
    out.append((['srstart ffffffff', 'srstart 5', 'srstart ffffffff'], None))   # no sound: the entry given back
    # the first free sounds still in a list of the ring's kind, by either link or both, up to every one of them
    out.append((['sering 0 1 0', 'sering 1 0 1', 'sering 2 1 1', b(4, 50.0, 0.0, 1), b(0)], None))
    out.append((['sering %x 1 1' % i for i in range(0x80)] + [b(4, 50.0)], None))
    out.append((['ssysn 40', b(0)], 'fault@25b97c'))
    return out


@test('scene_sound_change', sources=startup_run.SOURCES + ME)
def scene_change(c):
    startup_run.run(c, 'scene_sound_change', [(NORMAL, OPEN[1:] + ['schange'], 'fault@25b3ac')] +
                    [(NORMAL, OPEN + o, s) for o, s in scene_cases() + button_cases()],
                    functions=FUNCTIONS, dead=DEAD)
