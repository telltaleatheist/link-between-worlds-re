"""Kind 18 of Link's state actions (src/game/player/action_door, docs/link.md, "Doors"): OpenDoorSuccess (0x78),
OpenDoorFailure (0x79) and DoorMove (0x7A). The kind's constructor (0x002DADA4), enter (0x002DA530) and frame
(0x002DA848) handlers, run as the original's own code and as ours through the state machine's world
(test_link_state_machine.py). A state is entered from Wait (or from the state a case names), its frame handler run
with `frame M STATE 0`, and left back to Wait (the destructor, the base's)."""
from check import test
import test_link_state_machine as sm

SRC = sm.SRC + ['tests/differential/test_link_action_door.py', 'src/game/player/action_door.h',
                'src/game/player/action_door.cpp', 'src/game/player/state_action.h']

# The machine's world with what kind 18 reads: both type objects' guards set (made already), [0x0070B728] busy with
# nothing, and a door: its place and its way.
DWORLD = sm.WORLD + '''global 726A60 1
global 7260C4 1
block Busy Busy
global 70B728 @Busy
block Door Actor
set Door m3D0 f:4
set Door m3D4 f:0.5
set Door m3D8 f:-3
set Door m3E8 40000000
set Player m3D0 f:1.5
set Player m3D4 f:-0.5
set Player m3D8 f:2.25
set Player m3E8 12345678
set Player m3DC f:0.25
set Player m3E0 f:-0.75
set Player m3E4 f:0.125
'''

DOOR = 'ret actorById @Door\nret actorType0 1\n'
SPEEDS = ['f:0.5', 'f:0', 'f:nan']


def into(state, setup='', params='9', via=None):
    """Kind 18 entered at `state` from Wait, or from `via` (entered from Wait first)."""
    pre = '' if via is None else 'request M %s\nchange M\n' % via
    return DWORLD + setup + '\n' + pre + 'request M %s %s\nchange M\n' % (state, params)


def frame(state, before='', setup='', params='9'):
    return into(state, setup, params) + before + '\nframe M %s 0\ndump\n' % state


@test('link_door_enter', sources=SRC)
def door_enter(c):
    """0x002DADA4, 0x002DA530: each state entered and left; OpenDoorSuccess and OpenDoorFailure (with
    SE_PL_OPEN_DOOR_NG) taking the door's number from the request, the door none, not of the type at 0x00726A64, or
    of it: Link's way the door's turned half round, the start 0.7 along the door's own way from it (0x004D80A4, its y
    cleared); DoorMove's door (the number kept from before, or the constructor's 0) none, not of the type, or of it:
    the end 3.0 along the turned way, +0x94 and +0x98 cleared."""
    for st in ('78', '79', '7A'):
        sm.run_case(c, 'enter %s, leave' % st, into(st) + 'request M 0\nchange M\ndump\n')
    for st in ('78', '79'):
        sm.run_case(c, '%s, no door' % st, into(st) + 'dump\n')
        sm.run_case(c, '%s, not of the type' % st, into(st, 'ret actorById @Door') + 'dump\n')
        for way, facing in (('40000000', '3F000000 3F800000 BF000000'), ('0', '0 0 0'),
                            ('C0000000', 'BF333333 7FC00000 3E99999A'), ('80000000', '7FC00000 0 7F800000'),
                            ('FFFFFFFF', '3F333333 C0000000 0')):
            sm.run_case(c, '%s, door, way %s' % (st, way),
                        into(st, DOOR + 'set Door m3E8 %s\nret facing %s' % (way, facing)) + 'dump\n')
    sm.run_case(c, '7A, no door', into('7A') + 'dump\n')
    sm.run_case(c, '7A from 78, no door', DWORLD + 'request M 78 21\nchange M\nset Buf k18m98 5\nset Buf k18m94 1\n'
                'request M 7A\nchange M\ndump\n')
    sm.run_case(c, '7A, not of the type', into('7A', 'ret actorById @Door') + 'dump\n')
    for way, facing in (('40000000', '3F000000 3F800000 BF000000'), ('C0000000', 'C0400000 7FC00000 3E99999A'),
                        ('80000000', '7FC00000 0 7F800000')):
        sm.run_case(c, '7A, door, way %s' % way,
                    into('7A', DOOR + 'set Door m3E8 %s\nret facing %s' % (way, facing)) + 'dump\n')
    sm.run_case(c, '7A from 78, +0x94 and +0x98 set', DWORLD + 'request M 78 21\nchange M\nset Buf k18m98 5\n'
                'set Buf k18m94 1\n' + DOOR + 'ret facing 40400000 0 0\nrequest M 7A\nchange M\ndump\n')
    sm.run_case(c, '7A from 78', into('7A', DOOR + 'ret facing 3F000000 3F800000 BF000000\n' + DOOR +
                                      'ret facing 40400000 0 0', params='', via='78 21') + 'dump\n')


@test('link_door_open', sources=SRC)
def door_open(c):
    """0x002DA848 for OpenDoorSuccess and OpenDoorFailure: the turn to +0x78 at 0.2; the animation ended or not.
    Success, ended: the door (type 0x007260C8) none, not of the type, or of kind 0xAE, 0xAF or another (0x00588BE4
    asked again when not 0xAE), [0x0070B728]'s +0x44 busy or not, the door's answer (+0x74) 2 or not, the stick for
    Wait or Move. Not ended: 0x0053EE40 with 10.0 no or yes, the door (type 0x00726A64) none, not of the type, or asked
    through its vtable +0x50 (its answer's low byte kept, the Player's +0x620 cleared). Failure, ended: Wait or Move.
    Another state does nothing."""
    ended = 'ret call53EDBC 1\n'
    for sp in SPEEDS:
        stick = 'set Sword m24 %s\n' % sp
        sm.run_case(c, '78, ended, no door, %s' % sp, frame('78', ended + stick))
        sm.run_case(c, '78, ended, not of the type, %s' % sp, frame('78', ended + stick + 'ret actorById @Door'))
        sm.run_case(c, '78, ended, door of another kind, %s' % sp,
                    frame('78', ended + stick + DOOR + 'ret call588BE4 AD B0'))
        sm.run_case(c, '79, ended, %s' % sp, frame('79', ended + stick))
    for kinds in ('AE', 'AD AF', 'AF AE'):
        for busy in ('', 'set Busy m44 @Door\n'):
            sm.run_case(c, '78, ended, kinds %s, %s' % (kinds, 'busy' if busy else 'free'),
                        frame('78', ended + busy + DOOR + 'ret call588BE4 %s' % kinds))
    for answer in ('2', '1', '0'):
        for busy in ('', 'set Busy m44 @Door\n'):
            sm.run_case(c, '78, ended, answered %s, %s' % (answer, 'busy' if busy else 'free'),
                        frame('78', ended + busy + 'set Buf k18m74 %s\nset Sword m24 f:0.5' % answer))
    for way in ('0', '80000000', '12345678', 'FFFFFFFF'):
        sm.run_case(c, '78, turning to %s' % way, frame('78', 'set Buf k18m78 %s' % way))
        sm.run_case(c, '79, turning to %s' % way, frame('79', 'set Buf k18m78 %s' % way))
    at10 = 'ret call53EE40 1\n'
    sm.run_case(c, '78, at 10, no door', frame('78', at10))
    sm.run_case(c, '78, at 10, not of the type', frame('78', at10 + 'ret actorById @Door'))
    for answer in ('0', '2', '102', 'FFFFFFFF'):
        sm.run_case(c, '78, at 10, door answers %s' % answer,
                    frame('78', at10 + DOOR + 'ret actor50 %s\nset Player m620 3' % answer))
    sm.run_case(c, 'another state', into('78') + 'frame M 77 0\nframe M 7B 0\ndump\n')


@test('link_door_move', sources=SRC)
def door_move(c):
    """0x002DA848 for DoorMove: the door (type 0x007260C8) none, not of the type, or of it with its +0x494 set or
    not; still closed: the model's animation 0 on both channels; open: the turn to +0x78 at 0.1, the place +0x88 to
    +0x7C by +0x98 fifteenths (at most 1.0 as the float's bits compare: frames 14, 15, 16, negative, the most), the
    gap across the ground to it above 0.1 (Link turned toward it, 0x004D80EC, at speed 0.1), at most 0.1 or NaN; his
    speed set by the way (0x00115154) and 0x002D5350; the end after frame 15 at the place, by the stick."""
    for label, before in (('no door', ''), ('not of the type', 'ret actorById @Door'),
                          ('closed', DOOR), ('opening', DOOR + 'set Door m494 1')):
        sm.run_case(c, '7A, %s' % label, frame('7A', before))
    sm.run_case(c, '7A, open before, no door', frame('7A', 'set Buf k18m94 1'))
    far = 'set Buf k18m94 1\nset Buf k18m7C f:5\nset Buf k18m80 f:1\nset Buf k18m84 f:-6\n' \
          'set Buf k18m88 f:2\nset Buf k18m8C f:0\nset Buf k18m90 f:1\n'
    for frames in ('0', '1', '7', 'E', 'F', '10', '1E', 'FFFFFFFF', '80000000', '7FFFFFFF'):
        sm.run_case(c, '7A, far, frame %s' % frames, frame('7A', far + 'set Buf k18m98 %s\nret call4D80EC 9ABCDEF0' % frames))
    here = 'set Buf k18m94 1\nset Buf k18m7C f:1.5\nset Buf k18m80 f:-0.5\nset Buf k18m84 f:2.25\n' \
           'set Buf k18m88 f:1.5\nset Buf k18m8C f:-0.5\nset Buf k18m90 f:2.25\n'
    for frames in ('0', 'E', 'F', '10', '7FFFFFFF'):
        for sp in SPEEDS:
            sm.run_case(c, '7A, there, frame %s, %s' % (frames, sp),
                        frame('7A', here + 'set Buf k18m98 %s\nset Sword m24 %s' % (frames, sp)))
    # the gap on each side of 0.1, and NaN
    for x in ('f:1.6', 'f:1.59', 'f:1.61', 'f:1.4', 'f:1.5', 'f:nan'):
        sm.run_case(c, '7A, gap to x %s' % x,
                    frame('7A', here + 'set Buf k18m98 F\nset Buf k18m7C %s\nset Buf k18m88 %s\nret call4D80EC 40000000'
                          % (x, x)))
    sm.run_case(c, '7A, gap on z', frame('7A', here + 'set Buf k18m98 10\nset Buf k18m84 f:2.36\nset Buf k18m90 f:2.36'))
    # 1/15 as the float 0x3D888889 times the frame, not the frame over 15: places where the two fall on each side
    # of 0.1 (found by search; z level, Link at x 1.5)
    for frames, x in (('7', '3FDB6DB7'), ('3', '3FFFFFFD'), ('E', '3FCDB6DB')):
        sm.run_case(c, '7A, frame %s, x %s' % (frames, x),
                    frame('7A', here + 'set Buf k18m98 %s\nset Buf k18m7C %s' % (frames, x)))
    sm.run_case(c, '7A, turning', frame('7A', here + 'set Buf k18m78 80000000\nset Buf k18m98 3'))
    sm.run_case(c, '7A, Link at NaN', frame('7A', here + 'set Player m3D8 f:nan\nset Buf k18m98 10'))
