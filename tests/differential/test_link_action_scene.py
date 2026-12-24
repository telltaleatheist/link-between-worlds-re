"""Kind 20 of Link's state actions (src/game/player/action_scene, docs/link.md, "What a scene does with him"): its constructor
(0x002DA3A4), destructor (0x002DA4B8), enter handler (0x002D7168) and the length of a rail (0x005469FC), run through the machine
(test_link_state_machine.py) as the original's own code and as ours: every call out in order, and every field after. What they call
of Link is tests/differential/test_link_scene.py's."""
import importlib.util
import sys

import native
from check import test

spec = importlib.util.spec_from_file_location('test_link_state_machine', native.ROOT / 'tests' / 'differential' / 'test_link_state_machine.py')
sm = sys.modules.get('test_link_state_machine') or importlib.util.module_from_spec(spec)
if 'test_link_state_machine' not in sys.modules:
    spec.loader.exec_module(sm)
    sys.modules['test_link_state_machine'] = sm
SRC = sm.SRC + ['tests/differential/test_link_action_scene.py']

PLACE = 'set Player m3D0 f:1.5\nset Player m3D4 f:-0.25\nset Player m3D8 f:3.75\n'
SPEED = 'set Player m3DC f:0.5\nset Player m3E0 f:0.25\nset Player m3E4 f:-0.5\n'
WARP = 'block Act Warp\nset Act m3D0 f:7\nset Act m3D4 f:2\nset Act m3D8 f:-4\n'


def enter(state, params='', setup=''):
    return sm.change_case(sm.SCENE + PLACE + SPEED + setup, state, params)


@test('link_scene_motions', sources=SRC)
def motions(c):
    """OneAnm (0x7E): each motion a scene gives him, with what he holds put away and not; and CrossResult's (0x8E)."""
    known = ['0', '53', '70', '72', '73', '74', '89', '8F', '90', '9B', 'AA', 'AB', 'AF']
    for m in known + ['1', '52', '71', '8E', '91', '9C', 'A9', 'AC', 'FFFF', '1FFFF', '10000', '10072']:
        sm.run_case(c, 'motion %s' % m, enter('7E', m))
    for m in known:
        sm.run_case(c, 'motion %s, his things put away' % m, enter('7E', '%s 1' % m))
    for water, kind in ((0x80, 0xC), (0x80, 0xB), (0x7F, 0xC), (0, 0)):
        sm.run_case(c, 'a fall into %X %X' % (water, kind),
                    enter('7E', '72', 'set Gnd m328 %X\nset Gnd m33C %X\n' % (water, kind)))
    sm.run_case(c, 'something held', enter('7E', '74', 'set Player m620 5\n'))
    sm.run_case(c, 'his effects there', enter('7E', '89 1', 'set Player m344 1234\n'))
    sm.run_case(c, 'after DemoNoMainGame', enter('7E', '0', 'request M 90\nchange M\n'))
    for m in ('89', '93', '94', '0', '92', '95', 'FFFFFF89', '10089'):
        sm.run_case(c, 'a cross, motion %s' % m, enter('8E', m))


@test('link_scene_warps', sources=SRC)
def warps(c):
    """The warps' states (0x83 to 0x88): with no actor, with one of each type and of none, and the place a cover brings him to."""
    sm.run_case(c, 'no hole', enter('83', '0 0 77'))
    for types in ('0 0 0', '1 0 0', '0 1 0', '0 0 1', '1 1 1'):
        for state in (0, 1, 2):
            sm.run_case(c, 'a hole, types %s, +0x478 %d' % (types, state),
                        enter('83', '0 0 77', WARP + 'set Act m478 %d\nret actorById @Act @Act @Act\nret actorType0 %s\n' % (state, types)))
    for byte in ('0', '100', 'FF00', '1'):
        for kind in ('0', '1'):
            sm.run_case(c, 'a floor, +5 of %s, type %s' % (byte, kind),
                        enter('85', '0 %s 77 @Way' % byte, WARP + 'block Way Entrance\nret actorById @Act\nret actorType0 %s\nret animRate 3FC00000\n' % kind))
    sm.run_case(c, 'no floor', enter('85', '0 100 77 0'))
    for state in ('84', '86', '87', '88'):
        sm.run_case(c, 'state %s' % state, enter(state))
    sm.run_case(c, 'up from a floor, half of +0xA8 taken off, facing as the kind began',
                enter('86', '', 'request M 85 0 0 0 0\nchange M\nset Buf k20mA8 f:3\nset Buf k20mAC f:-1\nset Buf k20mB0 f:0.5\nset Player m3E8 99\n'))


@test('link_scene_carried', sources=SRC)
def carried(c):
    """What takes him along: a pull (0x80), an actor (0x81), a bandit (0x82), the broom (0x89 to 0x8D), and a walk (0x8F)."""
    for state in ('80', '81', '82', '89', '8A', '8B', '8D', '90'):
        sm.run_case(c, 'state %s' % state, enter(state, '0 0 77'))
    for kind in ('0', '1'):
        sm.run_case(c, 'a bandit, type %s' % kind,
                    enter('82', '0 0 77', WARP.replace('Warp', 'Actor') + 'ret actorById @Act\nret actorType0 %s\nret call68C690 12345678\n' % kind))
    sm.run_case(c, 'a walk to a place', enter('8F', '1 2 3 4 3FC00000 BF800000 40400000 87654321'))
    lights = '''block L1 BB18E 3
block Lp Ptr 3
block Lx Raw 3
set Lp.0 p @L1.0
set Lp.1 p @L1.1
set Lp.2 p @L1.2
set BB m98 @Lp
set L1.0 m20 @Lx.0
set L1.1 m24 @Lx.1
set L1.2 m20 @Lx.2
set L1.2 m24 @Lx.0
'''
    for n in ('0', '1', '2', '3', 'FFFFFFFF'):
        sm.run_case(c, 'the broom comes, %s lights' % n, enter('8C', '0 0 77', lights + 'set BB m90 %s\n' % n))
    sm.run_case(c, 'the broom comes, no way-in event', enter('8C', '0 0 77', lights + 'set M part4 0\n'))


POINTS = [(0, 0, 0, 1, 2, 0, 0.5, 0, 2), (4, 1, -2, 3, 3, 3, 5, -1, 0), (10.25, 0.5, 6, 8, 0, 6, 12, 4, 1), (1e-3, 0, 0, 0, 0, 0, 0, 1e-3, 0),
          (300, -20, 4000, 250, 0, 3000, 310, 5, 4100)]


def rails(of):   # each rail's points, by their numbers above; None for a place with no rail
    text = 'block Rs SRails\nblock Rl Ptr %d\nset Rs count %X\nset Rs list @Rl\nblock Pt SRailPt %d\n' % (max(len(of), 2), len(of), len(POINTS))
    for i, p in enumerate(POINTS):
        text += ''.join('set Pt.%d m%X f:%r\n' % (i, 0x18 + 4 * k, float(v)) for k, v in enumerate(p))
    for i, points in enumerate(of):
        if points is None:
            continue
        text += 'block R%d SRail\nset Rl.%d p @R%d\nset R%d count %X\n' % (i, i, i, i, len(points))
        if points:
            text += 'block Rp%d Ptr %d\nset R%d list @Rp%d\n' % (i, max(len(points), 2), i, i)
            text += ''.join('set Rp%d.%d p @Pt.%d\n' % (i, k, p) for k, p in enumerate(points))
    return text + 'ret hasRails 1\nret rails @Rs\n'


@test('link_scene_rail', sources=SRC)
def rail(c):
    """RailWalk (0x7F): the rail its parameters name, or none; and how long it is, by either pair of handles."""
    sm.run_case(c, 'a stage with no rails', enter('7F', '10000'))
    three = rails([[0, 1], [2, 1, 4], None, [3], [4, 0, 2, 1], [1, 3]])
    for n in range(8):
        for which in (0, 1, 2):
            sm.run_case(c, 'rail %d, handles %d' % (n, which), enter('7F', '%X' % (n << 16 | which << 24), three))


@test('link_scene_left', sources=SRC)
def left(c):
    """The constructor and the destructor: his way and place kept, and what he gets back as he goes on to another kind, or not
    while the machine's +0xC8 is set; and a state of the kind after another, which keeps the action."""
    before = 'set Gnd m166 0\nset Player m6C6 1\nset Mdl m100 f:0\n'
    for state in ('7E', '8A', '90'):
        for kept in ('0', '1'):
            sm.run_case(c, 'left from %s, +0xC8 %s' % (state, kept), enter(
                '0', '', before + 'request M %s 1\nchange M\ndump\nset Gnd m166 0\nset Player m6C6 1\nset Mdl m100 f:0\nset M mC8 %s\n' % (state, kept)))
    for first, then in (('85', '86'), ('89', '8C'), ('8C', '8B'), ('90', '7E'), ('90', '8F'), ('81', '80')):
        sm.run_case(c, '%s, then %s' % (first, then), enter(then, '1 2 3 4 5 6 7 8', 'request M %s 0 0 9\nchange M\ndump\n' % first))
