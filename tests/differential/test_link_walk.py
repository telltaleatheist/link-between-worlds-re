"""What Link's machine and kind 0 ask as he stands and walks (src/game/player/link_walk, docs/link.md, "As he stands and
walks"), each run alone as the original's own code and as ours in the state machine's world (test_link_state_machine.py)
with its command

    l5 ADDRESS ARG...   the function at ADDRESS with its arguments in the original's order (a float as its bit pattern)

What a function calls that another story or another test answers for is answered; its own leaves (0x0028F1FC,
0x0028F2B8, 0x00352198, 0x0053F5F4, 0x005299E4, 0x005569EC, 0x00589A74) run as the original's."""
import random
import struct

from check import test
import test_link_action_wait as wait
import test_link_state_machine as sm

SRC = sm.SRC + ['tests/differential/test_link_walk.py', 'src/game/player/link_walk.h', 'src/game/player/link_walk.cpp',
                'src/game/player/state_action.h', 'src/game/player/action_wait.h', 'src/game/player/player_states.h']


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


NAN, NEG_NAN, INF = 0x7FC00000, 0xFFC00000, 0x7F800000
ZEROS = [0, 0x80000000]
ODD = ZEROS + [NAN, NEG_NAN, INF, 0xFF800000, 0x7F800001, 0x00000001]


def around(b):
    return [b - 1, b, b + 1]


def f32(rnd, edges, lo=-100.0, hi=100.0):
    k = rnd.random()
    if k < 0.4:
        return rnd.choice(edges + ODD)
    if k < 0.9:
        return bits(rnd.uniform(lo, hi))
    return rnd.getrandbits(32)


# The Player as the functions read him: how he moves (@Gnd), his speed (@Spd) and the wall (@Wal).
WORLD = sm.WORLD + '''
block Spd Vec3
block Wal Wall
set Wal m4 3F800000
set Gnd m44 @Spd
set Gnd m4C @Wal
set Player m614 @M
'''


def case(c, label, lines, setup=''):
    sm.run_case(c, label, WORLD + setup + '\n' + '\n'.join(lines))


@test('link_walk_moving', sources=SRC)
def moving(c):
    """0x00552FDC: each of the ground's flags, the number asked about around 0 (NaN of either sign), +0x4CC 0, -0, NaN
    or not, and a speed around the length 0.048 (its bits, so NaN is above it), drawn."""
    rnd = random.Random(552)
    lines = []
    for flags in (0, 1, 8, 9, 2, 0xF6):
        for below in (0xBF800000, 0x80000000, 0, 0x3F800000, NAN, NEG_NAN, 0x3F4CCCCD):
            lines += ['set Gnd m324 %X' % flags, 'set Gnd m4CC 3F800000', 'set Spd x 3F800000', 'l5 552FDC @Gnd %X' % below]
    lines += ['set Gnd m324 1']
    for m4cc in ODD + [0x3F800000]:
        for x in around(0x3D449BA6) + [0, 0xBD449BA7] + ODD:
            lines += ['set Gnd m4CC %X' % m4cc, 'set Spd x %X' % x, 'set Spd y 0', 'set Spd z 0', 'l5 552FDC @Gnd 3F4CCCCD']
    for _ in range(300):
        lines += ['set Gnd m4CC %X' % f32(rnd, [0x3F800000]),
                  'set Spd x %X' % f32(rnd, [], -0.1, 0.1), 'set Spd y %X' % f32(rnd, [], -0.1, 0.1),
                  'set Spd z %X' % f32(rnd, [], -0.1, 0.1), 'l5 552FDC @Gnd 3F4CCCCD']
    case(c, 'on a floor, moving', lines)


@test('link_walk_edge', sources=SRC)
def edge(c):
    """0x005531F8 and 0x001DCD60: +0x4C0's x and z 0, -0, NaN or drawn, the way drawn, and the angle between the two
    answered around 140 degrees (compared unsigned); 0x001DCD60 with 0x00552FDC no and yes."""
    rnd = random.Random(5531)
    lines = []
    sizes = around(0x638E38E3) + [0, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]
    for x in (0, 0x80000000, 0x3F800000, NAN):
        for z in (0, 0x80000000, 0xBF800000, NEG_NAN):
            for size in sizes:
                lines += ['set Gnd m4C0 %X' % x, 'set Gnd m4C8 %X' % z]
                if not (x in ZEROS and z in ZEROS):   # with no way there is nothing to ask
                    lines.append('ret call58E2B8 %X' % size)
                lines.append('l5 5531F8 @Gnd 12345678')
    case(c, 'edges of the way', lines)
    lines = []
    for _ in range(300):
        lines += ['set Gnd m4C0 %X' % f32(rnd, [0]), 'set Gnd m4C8 %X' % f32(rnd, [0]),
                  'ret call58E2B8 %X' % rnd.choice(sizes + [rnd.getrandbits(32)]),
                  'l5 5531F8 @Gnd %X' % rnd.getrandbits(32)]
    # an answer left over by a call with no way is taken by the next, the same on both sides
    case(c, 'drawn ways', lines)
    lines = []
    for flags in (0, 1):
        for below in (0xBF800000, 0x3F4CCCCD, NAN):
            for size in (0, 0x7FFFFFFF):
                lines += ['set Gnd m324 %X' % flags, 'set Gnd m4CC 3F800000', 'set Spd x 3F800000',
                          'set Gnd m4C0 3F800000', 'ret call58E2B8 %X' % size, 'l5 1DCD60 @Player 1000 %X' % below]
    case(c, 'jumping off', lines)


@test('link_walk_motion', sources=SRC)
def motion(c):
    """0x0028D7A4 on both animators, and 0x0053EE40 for every order of the frame now, before and last and the one asked
    about: from a small set with 0, -0, NaN and equal values all exhaustively, then drawn."""
    setup = 'block An ModelAnim\nblock Fr AnimFrame\nset An frame @Fr\nset Mdl m4C @An\nset Mdl m6C @An\n'
    lines = []
    for rate in ODD + [0x3F800000, 0x41200000]:
        lines += ['l5 28D7A4 @Mdl+m3C %X' % rate, 'dump', 'l5 28D7A4 @Mdl+m5C %X' % (rate ^ 1)]
    case(c, 'rate', lines + ['dump'], setup)
    values = [0, 0x80000000, bits(5), bits(16), bits(46), NAN, bits(-1)]
    lines = []
    for now in values:
        lines.append('set Fr m08 %X' % now)
        for before in values:
            lines.append('set Fr m0C %X' % before)
            for last in (0, bits(16), bits(46), NAN):
                lines.append('set Fr m14 %X' % last)
                lines += ['l5 53EE40 @Mdl+m5C %X' % at for at in values]
    case(c, 'every order', lines, setup)
    rnd = random.Random(5380)
    lines = []
    for _ in range(600):
        pool = [f32(rnd, [bits(1), bits(30)], 0, 50) for _ in range(3)]
        lines += ['set Fr m08 %X' % rnd.choice(pool), 'set Fr m0C %X' % rnd.choice(pool),
                  'set Fr m14 %X' % rnd.choice(pool), 'l5 53EE40 @Mdl+m3C %X' % rnd.choice(pool + [f32(rnd, [], 0, 50)])]
    case(c, 'drawn frames', lines, setup)


@test('link_walk_speed', sources=SRC)
def speed(c):
    """0x002900EC: both of the flat's speeds by the stick's push, with nothing held, an actor gone, one that isn't of the
    rate's type and one that is, drawn."""
    rnd = random.Random(2900)
    lines = []
    for flat in (0, 1, 0x80):
        for push in ODD + [bits(0.5), bits(1.0)] + [f32(rnd, [], 0, 1) for _ in range(20)]:
            held = rnd.choice([0, 1])
            lines += ['set Sword m24 %X' % push, 'set Player m620 %X' % held, 'l5 2900EC @M %X' % flat]
        for found, kind in (('0', 0), ('@Act', 0), ('@Act', 1), ('@Act', 1), ('@Act', 1)):
            lines += ['set Player m620 5', 'ret actorById %s' % found, 'set Sword m24 3F000000']
            if found != '0':
                lines.append('ret actorType0 %X' % kind)
            if kind:
                lines.append('rate f:%s' % rnd.choice([0.1, 1.5, -2.0, 0.0]))
            lines.append('l5 2900EC @M %X' % flat)
    case(c, 'walking speed', lines, 'block Act Actor')


@test('link_walk_walking', sources=SRC)
def walking(c):
    """0x002D5350: speed 0, -0 (both standing), NaN of either sign, and around 0.035 and 0.065 (their bits, with
    0x0028F1FC and 0x0028F2B8 run), negative and drawn; with and without the upper body; the second walk's two
    motions; the upper body's motion 4 to 7; on the flat or a wall; something held or not."""
    rnd = random.Random(2350)
    speeds = ZEROS + [NAN, NEG_NAN, 0x7F800001, INF, 0xBF800000, 0x3F800000] + around(0x3D0F5C29) + around(0x3D851EB8)
    lines = []
    for s in speeds:
        for walk in (0, 1):
            lines.append('l5 2D5350 @M %X 7 %X' % (walk, s))
    for held in (0, 1):
        lines.append('set Player m620 %X' % held)
        for wall in (0x3F800000, 0, 0x3F800001, NAN):
            lines.append('set Player m5B0 %X' % wall)
            for upper in (4, 5, 6, 7, 0xFFFF):
                lines.append('set Mdl m52 %X' % upper)
                for s in (0, bits(0.02), bits(0.05), bits(0.1)):
                    lines.append('l5 2D5350 @M %X %X %X' % (rnd.choice([0, 1]), rnd.choice([7, 0x30]), s))
    case(c, 'walking', lines)
    lines = []
    for _ in range(300):
        lines += ['set Player m620 %X' % rnd.choice([0, 1]), 'set Player m5B0 %X' % rnd.choice([0x3F800000, 0]),
                  'set Mdl m52 %X' % rnd.choice([0, 5, 6]),
                  'l5 2D5350 @M %X 7 %X' % (rnd.choice([0, 1]), f32(rnd, [], 0, 0.1))]
    case(c, 'drawn speeds', lines)


@test('link_walk_aiming', sources=SRC)
def aiming(c):
    """0x002D56A8: the stick let go, below 0, a NaN and pushed; every way he faces and goes, and the edges of forward and sideways; the scale, drawn."""
    rnd = random.Random(2568)
    lines = ['set Mdl m52 12']

    def goes(push, way, faces, scale=0x3F800000):
        return ['set Sword m24 %X' % push, 'ret call54C998 %X' % way, 'ret facing ' + ' '.join('%X' % v for v in faces), 'l5 2D56A8 @M %X' % scale, 'dump']
    ahead = (0, 0x3F800000, 0x3F800000)   # its y is not read
    for push in ODD + [0xBF800000, 0x3F800000, 0x3DCCCCCD]:
        lines += goes(push, 0x20000000, ahead)
    for k in range(64):
        lines += goes(0x3F800000, k << 26, ahead)
    # What he faces scaled, so that the two together are about 0.7071, either sign
    for sign in (1, -1):
        for size in around(0x3F350565) + around(0x3F350481) + [NAN, NEG_NAN, INF]:
            lines += goes(0x3F800000, 0, (0, 0, size ^ (0 if sign > 0 else 0x80000000)))
    for _ in range(200):
        lines += goes(f32(rnd, [0x3F800000], 0, 1), rnd.getrandbits(32), [f32(rnd, [], -1, 1) for _ in range(3)], f32(rnd, [0x3F800000], 0, 2))
    case(c, 'aiming', lines)


@test('link_walk_steps', sources=SRC)
def steps(c):
    """0x002D57FC: every motion from -1 to 15 on a floor by each of the flags and +0x168, on the flat and not, with the
    first frame passed, the second, or neither (the second asked only when the first was not)."""
    lines = []
    for anim in [0xFFFFFFFF, 0x80000000] + list(range(16)):
        for answers in ('0 0', '1', '0 1'):
            lines += ['set Gnd m324 1', 'ret call53EE40 %s' % answers, 'l5 2D57FC @M %X 3FC00000' % anim]
    case(c, 'motions', lines)
    for anim in (5, 7, 0xA, 0xD, 0xE):
        lines = []
        for wall in (0x3F800000, 0):
            for flags, m168 in ((0, 0), (1, 0), (8, 0), (0, 1), (0xF6, 0), (0, 0x80)):
                lines += ['set Player m5B0 %X' % wall, 'set Gnd m324 %X' % flags, 'set Gnd m168 %X' % m168,
                          'l5 2D57FC @M %X 40000000' % anim]
        # each case its own answers: none are left over when a step isn't looked at
        case(c, 'floors, motion %X' % anim, lines, 'ret call53EE40 1 1 1 1 1 1')


@test('link_walk_ground', sources=SRC)
def ground(c):
    """0x002D55E8 (with 0x00352198 and 0x0052EE94 run): every ground kind the three answers turn on and those beside
    them, wet and not, with and without the flippers, the state asked for and the splash logged."""
    lines = []
    for m04 in (0, 0x80, 0x7F, 0xFFFFFFFF):
        for kind in (0, 5, 6, 7, 0xA, 0xB, 0xC, 0xD, 0xFF):
            for flippers in (0, 1, 0x100):
                lines += ['set Gnd m328 %X' % m04, 'set Gnd m33C %X' % kind, 'set Player m4A4 %X' % flippers,
                          'set Buf request FFFF', 'l5 2D55E8 @M', 'dump']
    case(c, 'into water and sand', lines)


@test('link_walk_drop', sources=SRC)
def drop(c):
    """0x002D5A38: on a floor or not, his speed up around -0.16 (its bits compared unsigned, so every positive number
    and -0 pass too), something under him or nothing."""
    rnd = random.Random(2538)
    lines = []
    for flags, m168 in ((0, 0), (1, 0), (8, 0), (0, 1), (0xF6, 0)):
        for y in around(0xBE23D70A) + ODD + [0, 0x3F800000, 0xBF800000]:
            lines += ['set Gnd m324 %X' % flags, 'set Gnd m168 %X' % m168, 'set Player m3E0 %X' % y]
            lines += ['set Buf request 0', 'l5 2D5A38 @M', 'dump']
    # one answer a call that asks; the same list on both sides
    case(c, 'dropping', lines, 'ret call52E454 ' + ' '.join(rnd.choice(['0', '1']) for _ in range(120)))


@test('link_walk_size', sources=SRC)
def size(c):
    """0x002D5AB0: the model's size from 0, -0, NaN, infinities, denormals and drawn values."""
    rnd = random.Random(25)
    lines = []
    for s in ODD + [0x3F800000, 0x3FC00000] + [f32(rnd, [], -2, 3) for _ in range(150)]:
        lines += ['set Mdl mFC %X' % s, 'l5 2D5AB0 @M', 'dump']
    case(c, 'size', lines)


@test('link_walk_sword', sources=SRC)
def sword(c):
    """0x005466E8: off a floor nothing is asked; on one the button's answer 0 gives 0x2A, and 1 or -1 give 0, the way
    written by the button either way."""
    lines = []
    for flags, m168 in ((0, 0), (1, 0), (8, 0), (0, 1)):
        for answer in ('0', '1', 'FFFFFFFF'):
            lines += ['set Gnd m324 %X' % flags, 'set Gnd m168 %X' % m168, 'ret call54CB00 %s' % answer,
                      'ret turn 40000000', 'l5 5466E8 @M 11111111 22222222']
    case(c, 'the sword', lines)


HITS = '''
block Rct0 Raw
block Rct1 Raw
block World Raw
global 709D28 @World
set P608 m10 @Player
set P608 m5C8 @Rct0
set P608 m5CC @Rct1
set P608 m278 1234
'''


@test('link_walk_hits', sources=SRC)
def hits(c):
    """0x003617B0: the last hit cleared, then the body, the head, both or neither tried, with what a contact leaves at
    +0x33F answered as a signed byte."""
    lines = []
    for body in (0, 1, 0x80):
        for head in (0, 1):
            for mark in ('', '0 1', '7F', '80', 'FF 3'):
                lines += ['set P608 m340 f:1.5', 'set P608 m348 f:2', 'set P608 m34C 7', 'set P608 m350 @Rct0',
                          'set P608 m354 f:3', 'set P608 m35C f:4', 'set P608 m360 f:5', 'set P608 m368 f:6',
                          'set P608 m33F 9', 'set P608 m5D0 9', 'set P608 m5D1 9']
                if mark:
                    lines.append('ret hitMark %s' % mark)
                lines += ['l5 3617B0 @P608 %X %X' % (body, head), 'dump']
    case(c, 'hits', lines, HITS)


@test('link_walk_shield', sources=SRC)
def shield(c):
    """0x00361910 and 0x0052E58C (with 0x0053F5F4 run): the shield not in hand, a state of another kind, the kind
    before 2 or not with 19, 20 and 0xFFFFFFFF frames, and flat on a wall; the query's words and what the world
    answers."""
    lines = []
    for hand, kind in (('0', '3'), ('1', '0'), ('1', '3')):
        for previous in (0xFFFF, 0, 1, 2, 3, 0x17, 0x31):
            for frames in (0, 0x13, 0x14, 0xFFFFFFFF):
                lines += ['set M previous %X' % previous, 'set M frames %X' % frames, 'ret call54000C %s' % hand]
                if hand != '0':
                    lines.append('ret call53F5E0 %s' % kind)
                lines.append('l5 52E58C @Player')
    case(c, 'ready', lines, HITS)
    lines = []
    for hand in ('0', '1'):
        for wall in (0x3F800000, 0, 0x3F7FFFFF):
            for answer in ('0', '1', '80000000'):
                lines += ['set Player m5B0 %X' % wall, 'set Player m2CC 4321', 'set P608 m1B4 1', 'set P608 m1B8 101',
                          'ret call54000C %s' % hand]
                if hand != '0':
                    lines.append('ret call53F5E0 3')
                    if wall == 0x3F800000:
                        lines.append('ret call4A9640 %s' % answer)
                lines += ['set M previous 0', 'l5 361910 @P608', 'dump']
    case(c, 'the shield ahead', lines, HITS)


@test('link_walk_previous', sources=SRC)
def previous(c):
    """0x0053F5F4: the kind of each of the 178 states, and of none (-1)."""
    lines = []
    for state in [0xFFFF] + list(range(178)):
        lines += ['set M previous %X' % state, 'l5 53F5F4 @M']
    case(c, 'previous kinds', lines)


# An actor at a height with a box, and Link's place.
INSIDE = '''
block O O70FB60
block Pos Vec3
global 70FB60 @O
set O m1C @Pos
block Act Pit 3
block A410 A410
block Box AShape
block Box2 AShape
set Act m410 @A410
set A410 m18 @Box
'''
BOX = (0x34, 0x38, 0x3C, 0x40, 0x44, 0x48)


def box(name, values):
    return ['set %s m%X %X' % (name, at, v) for at, v in zip(BOX, values)]


@test('link_walk_inside', sources=SRC)
def inside(c):
    """0x005299E4 (with 0x00589A74 run): his height against the actor's less a half, no box holder, either box, and each
    side of the box at, below and above the place raised by 0.2 (NaN in every place), then drawn."""
    unit = [bits(-1), bits(-1), bits(-1), bits(1), bits(1), bits(1)]
    lines = box('Box', unit) + box('Box2', [bits(v) for v in (-9, -9, -9, -8, -8, -8)])
    for y in [bits(v) for v in (0.5, 0.0, -0.5, 1.0)] + [NAN, NEG_NAN, INF]:
        for high in [bits(v) for v in (0.5, 1.0, 10.0, -1.0)] + [NAN]:
            lines += ['set Pos y %X' % y, 'set Act m3D4 %X' % high, 'l5 5299E4 @Act']
    lines += ['set Pos y 0', 'set Act m3D4 41200000', 'set Act m410 0', 'l5 5299E4 @Act', 'set Act m410 @A410',
              'set A410 m10 @Box2', 'l5 5299E4 @Act', 'set A410 m10 0']
    for axis, place in (('x', 0.0), ('y', 0.2), ('z', 0.0)):
        at = bits(place)
        for side in range(6):
            for v in around(at) + [NAN, NEG_NAN]:
                changed = list(unit)
                changed[side] = v
                lines += box('Box', changed) + ['l5 5299E4 @Act']
    case(c, 'edges', lines, INSIDE)
    rnd = random.Random(52999)
    lines = []
    for _ in range(300):
        lines += ['set Pos %s %X' % (n, f32(rnd, [], -2, 2)) for n in 'xyz']
        lines += ['set Act m3D4 %X' % f32(rnd, [], -2, 3)]
        lines += box('Box', [f32(rnd, [], -2, 0.5) for _ in range(3)] + [f32(rnd, [], -0.5, 2) for _ in range(3)])
        lines.append('l5 5299E4 @Act')
    case(c, 'drawn', lines, INSIDE)


@test('link_walk_falls', sources=SRC)
def falls(c):
    """0x005530A4: flat on a wall, the place's kind and number, the room's number, and the actors' table walked: empty,
    gaps, an actor not of the type, one he isn't inside and one he is."""
    setup = INSIDE + '''
block Rm Room
global 709DF8 @Rm
block Ent Entry 6
set Ent.1 e @Act.0
set Ent.2 e @Act.1
set Ent.3 e @Act.2
set Act.1 m410 @A410
set Act.2 m410 @A410
set Act.1 m3D4 41200000
set Act.2 m3D4 41200000
set Game m3DBC0 @Ent.0
set Game m3DBC8 @Ent.5
''' + '\n'.join(box('Box', [bits(v) for v in (-1, -1, -1, 1, 1, 1)])) + '\n'
    walk = 'ret call5841A8 @Ent.0 @Ent.1 @Ent.2 @Ent.3 @Ent.5'
    for label, lines in (
            ('on a wall', ['set Wal m4 0', 'l5 5530A4 @Gnd']),
            ('another kind', ['set Rm m18 9', 'l5 5530A4 @Gnd']),
            ('another number', ['set Rm m18 A', 'set Rm m1C 1', 'l5 5530A4 @Gnd']),
            ('another room', ['set Rm m18 A', 'ret call581D60 2', 'l5 5530A4 @Gnd']),
            ('none to see', ['set Rm m18 A', 'ret call581D60 3', 'ret call5841A8 @Ent.5', 'l5 5530A4 @Gnd']),
            ('none of the type', ['set Rm m18 A', 'ret call581D60 3', walk, 'ret actorType0 0 0', 'l5 5530A4 @Gnd']),
            ('inside none', ['set Rm m18 A', 'ret call581D60 3', walk, 'ret actorType0 1 1', 'l5 5530A4 @Gnd']),
            ('inside the second', ['set Act.2 m3D4 41200000', 'set Act.0 m410 0', 'set Rm m18 A', 'ret call581D60 3', walk,
                                   'ret actorType0 0 1 1', 'set Pos y 0', 'l5 5530A4 @Gnd'])):
        case(c, label, lines, setup)


@test('link_walk_look', sources=SRC)
def look(c):
    """0x0054682C and 0x0055365C: the places of kind 7 and 0x25 (the kind a signed byte) and others, nothing held, an
    actor gone, of kind 0x6E and not; in states 2 and 3 his height against the one the jump began at (NaN too)."""
    setup = 'block Rm Room\nglobal 709DF8 @Rm\nblock Act Actor\n'
    lines = []
    for kind in (0, 6, 7, 8, 0x25, 0x26, 0x87, 0xFF):
        for found, actor in (('0', None), ('@Act', '6E'), ('@Act', '6D'), ('@Act', '16E')):
            lines += ['set Rm m18 %X' % kind, 'set Player m620 3']
            if kind not in (7, 0x25):
                lines.append('ret actorById %s' % found)
                if actor:
                    lines.append('ret call588BE4 %s' % actor)
            lines.append('l5 54682C @M 3')
    case(c, 'what he holds', lines, setup)
    lines = []
    for state in (0, 1, 2, 3, 4, 0xFFFF):
        for y in [bits(v) for v in (1.0, 2.0, 3.0, -0.0)] + [NAN, NEG_NAN]:
            for m88 in (bits(2.0), 0, NAN):
                lines += ['set M current %X' % state, 'set Player m3D0 3F800000', 'set Player m3D4 %X' % y,
                          'set Player m3D8 40000000', 'set Buf m88 %X' % m88, 'set Player m620 0', 'l5 55365C @M']
        for held, actor in ((1, '6E'), (1, '6D'), (0, None)):
            lines += ['set Player m620 %X' % held]
            if held and state not in (2, 3):
                lines += ['ret actorById @Act', 'ret call588BE4 %s' % actor]
            lines.append('l5 55365C @M')
    case(c, 'where the camera looks', lines, setup)


# ---- kind 0 and the machine with these run on both sides, no longer answered ----

# How he moves, with a speed and a wall to read, and an animator under each half of him.
MOVES = '''
block Spd Vec3
block Wal Wall
set Wal m4 3F800000
set Gnd m44 @Spd
set Gnd m4C @Wal
block An ModelAnim
block Fr AnimFrame
set An frame @Fr
set Mdl m4C @An
set Mdl m6C @An
'''
# Standing still off the ground; and on it, pushed, with a step's frame just passed and an edge behind him.
FLOORS = (('off the floor', ''),
          ('on the floor', 'set Gnd m324 1\nset Gnd m4CC 3F800000\nset Spd x f:0.1\nset Gnd m4C0 3F800000\n'
                           'set Fr m0C f:10\nset Fr m08 f:20\nset Fr m14 f:60\n'))
KIND_0 = (0x001DCD60, 0x0028D7A4, 0x002900EC, 0x002D5350, 0x002D55E8, 0x002D57FC, 0x002D5A38, 0x002D5AB0, 0x0053EE40,
          0x005466E8)


def with_real(c, addresses, setup, tests):
    """Another test's cases, each with `addresses` run as ported on both sides."""
    for floor, extra in FLOORS:
        def run(c_, label, text, floor=floor, extra=extra):
            lines = 'real %s\n%s%s' % (' '.join('%X' % a for a in addresses), MOVES + setup, extra)
            run_case(c_, '%s, %s' % (label, floor), text.replace('machine M @Player\n', 'machine M @Player\n' + lines, 1))
        run_case, sm.run_case = sm.run_case, run
        try:
            for t in tests:
                t(c)
        finally:
            sm.run_case = run_case


@test('link_walk_kind0', sources=SRC + wait.SRC)
def kind0(c):
    """0x00349214's cases (test_link_action_wait.py's early, buttons and states) with what it asks as he stands and
    walks run, on the floor and off it."""
    with_real(c, KIND_0, '', (wait.wait_frame_early, wait.wait_frame_buttons, wait.wait_frame_states))


@test('link_walk_machine', sources=SRC)
def machine(c):
    """0x002927A0's hit cases (test_link_state_machine.py's) with 0x003617B0 and 0x00361910 run: the hit they find is
    the one the case has the world's query leave.
    With body and head both asked, each leaves it."""
    with_real(c, (0x003617B0, 0x00361910, 0x0052E58C), 'block Rct0 Raw\nset Hits m10 @Player\nset Hits m5C8 @Rct0\n'
              'ret hitMark 1 1\nret hitFound @Hit @Hit\n', (sm.machine_hits,))
