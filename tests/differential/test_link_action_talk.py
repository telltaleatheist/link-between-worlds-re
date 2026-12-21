"""Kind 21 of Link's state actions (src/game/player/action_talk, docs/link.md, "Talking, reading and following a
path"): Talk, Read, Look, Check and Touch (0x91 to 0x95), AnmFromFlow (0x96) and FlowRailMove (0x97). The kind's
constructor (0x002DE8E4), destructor (0x002DE970), enter (0x002DD5B0) and frame (0x002DDEFC) handlers with the
helpers only they call (0x002DD4B0, 0x002DD8F8, 0x002DDBA0, 0x002DDCE0, 0x001E6720), run as the original's own code
and as ours through the state machine's world (test_link_state_machine.py). A state is entered from Wait (or from
the state a case names), its frame handler run with `frame M STATE 0`, and left back to Wait (the destructor)."""
import struct

from check import test
import test_link_state_machine as sm

SRC = sm.SRC + ['tests/differential/test_link_action_talk.py', 'src/game/player/action_talk.h',
                'src/game/player/action_talk.cpp', 'src/game/player/action_items.h', 'src/game/player/action_wait.h',
                'src/game/player/state_action.h', 'src/game/sead/mathf.h', 'src/game/sead/mathf.cpp']

# The machine's world with what kind 21 reads: the type object's guard set (made already), the room, the Player's
# +0x610 (what Link looks at), his rail at +0x6E4 with one point, and two actors.
TWORLD = sm.WORLD + '''global 726A60 1
block Room Room
global 709DF8 @Room
block Look P610
set Player m610 @Look
block Act Actor 2
set Act.0 m3D0 f:3
set Act.0 m3D4 f:1
set Act.0 m3D8 f:-4
block Rl Rail
block RlP Ptr
block Pt RailPt
set Pt m18 f:7
set Pt m1C f:2.5
set Pt m20 f:-1
set RlP p @Pt
set Rl m28 @RlP
set Rl m20 1
set Player m6E4 @Rl
set Player m3D0 f:1.5
set Player m3D4 f:-0.5
set Player m3D8 f:2.25
'''

FLAGS_KEEP = 'ret mapFlag 1 0\n'   # 0x8A set and 0x8B clear: 0x001DC3C4 not called


def into(state, setup='', params='', via=None):
    """Kind 21 entered at `state` from Wait, or from `via` (entered from Wait first)."""
    pre = '' if via is None else 'request M %s\nchange M\n' % via
    return TWORLD + setup + '\n' + pre + 'request M %s %s\nchange M\n' % (state, params)


def frame(state, before='', setup='', frames=None, params=''):
    f = 'set M frames %X\n' % frames if frames is not None else ''
    return into(state, setup, params) + before + '\n' + f + 'frame M %s 0\ndump\n' % state


def leave(state, setup='', before=''):
    return into(state, setup) + before + '\nrequest M 0\nchange M\ndump\n'


NAN = float('nan')


def _bits(f):
    return '%X' % struct.unpack('<I', struct.pack('<f', f))[0]


SPEEDS = ['f:0.5', 'f:0', 'f:nan']   # the +0x5FC part's +0x24: Move above 0, else Wait (NaN too)


@test('link_talk_enter', sources=SRC)
def talk_enter(c):
    """0x002DE8E4, 0x002DD5B0, 0x002DE970: each state entered and left; the flags 0x8A and 0x8B (bank 3) choosing
    0x001DC3C4; Talk to Touch's actor (none, not of the type, of it: its way from 0x004D80EC plus an eighth, cut to
    eighths), the machine's +0xCB kept as +0x8B, kind 0x13 and kind 0x15 before; AnmFromFlow's two animations (each
    animation's mode from 0x0028C8EC, frames 0 while the model plays 0xAC), from itself or not; FlowRailMove's rail
    (0x001E6778's two bytes), the room 0x10 with its rail's height (no rail, a negative +0x20, no points, no point
    list, no first point), from 0x96 with an animation 10, from 0x58, from kind 0x15, from itself, the machine's +0xCC
    and the speed asked (above 0 or not, NaN)."""
    for st in ('91', '92', '93', '94', '95', '96', '97'):
        sm.run_case(c, 'enter %s, leave' % st, leave(st, FLAGS_KEEP))
    sm.run_case(c, 'leave, +0xC7 clear', leave('97', FLAGS_KEEP, 'set M mC7 0\nset Player m6C6 1'))
    for flags in ('0 0', '0 1', '1 0', '1 1'):
        sm.run_case(c, 'flags %s' % flags, into('92', 'ret mapFlag %s' % flags) + 'dump\n')
    actor = 'ret actorById @Act.0\n'
    sm.run_case(c, '91, no actor', into('91', FLAGS_KEEP, '5') + 'dump\n')
    sm.run_case(c, '91, not of the type', into('91', FLAGS_KEEP + actor, '5') + 'dump\n')
    for way in ('0', 'FFFFFFF', '10000000', 'EFFFFFFF', 'F0000000', 'FFFFFFFF', '9ABCDEF0', '3FFFFFFF'):
        sm.run_case(c, '93, way %s' % way,
                    into('93', FLAGS_KEEP + actor + 'ret actorType0 1\nret call4D80EC %s' % way, '7') + 'dump\n')
    for cb in ('0', '1', '2'):
        sm.run_case(c, '94, +0xCB %s' % cb, into('94', FLAGS_KEEP + 'set M mCB %s' % cb, '7') + 'dump\n')
    sm.run_case(c, 'from kind 0x13', into('95', FLAGS_KEEP, '9', via='7B') + 'dump\n')
    sm.run_case(c, 'from kind 0x15', into('91', FLAGS_KEEP + 'set M mCB 1', '9', via='92') + 'dump\n')
    for anims in ('A0009F', 'A200A1', '9E0096', '9E', 'A2', 'AC00A7', 'AE00AD', '12340042', 'FFFFFFFF', '0'):
        sm.run_case(c, '96, animations %s' % anims, into('96', FLAGS_KEEP, '0 0 %s' % anims) + 'dump\n')
    sm.run_case(c, '96, while 0xAC', into('96', FLAGS_KEEP + 'set Mdl m52 AC', '0 0 A1') + 'dump\n')
    sm.run_case(c, '96 from 96', into('96', FLAGS_KEEP + 'set M mCC 1', '0 0 9F', via='96') + 'dump\n')
    rail = '0 0 0 %s'
    for b in ('85FF', '7F01', '0'):
        sm.run_case(c, '97, rail bytes %s' % b, into('97', FLAGS_KEEP, rail % b) + 'dump\n')
    room = FLAGS_KEEP + 'set Room m18 10\n'
    sm.run_case(c, '97, room 0x10', into('97', room) + 'dump\n')
    sm.run_case(c, '97, room 7', into('97', FLAGS_KEEP + 'set Room m18 7') + 'dump\n')
    sm.run_case(c, '97, room 0x10, +0x20 at 7F', into('97', room + 'set Player m704 7F') + 'dump\n')
    for label, change in (('no rail', 'set Player m6E4 0'), ('+0x20 negative', 'set Player m704 80'),
                          ('no points', 'set Rl m20 0'), ('no point list', 'set Rl m28 0'),
                          ('no first point', 'set RlP p 0')):
        # with no point the original's height is its stack's leftovers (docs/fixes.md): the case writes over it
        sm.run_case(c, '97, room 0x10, %s' % label, into('97', room + change) + 'set Buf k21mA4 0\ndump\n')
    sm.run_case(c, '97 from 96, animation 10',
                into('97', FLAGS_KEEP, via='96 0 0 A') + 'dump\n')
    sm.run_case(c, '97 from 96, second animation 10',
                into('97', FLAGS_KEEP, via='96 0 0 A0000') + 'dump\n')
    sm.run_case(c, '97 from 96, neither 10', into('97', FLAGS_KEEP, via='96 0 0 B000B') + 'dump\n')
    sm.run_case(c, '97 from 58', into('97', sm.STAGE_IN + FLAGS_KEEP, '33', via='58') + 'dump\n')
    sm.run_case(c, '97 from 91', into('97', FLAGS_KEEP, '33', via='91 5') + 'dump\n')
    sm.run_case(c, '97 from 97', into('97', FLAGS_KEEP, '0 0 0 0 40000000', via='97') + 'dump\n')
    sm.run_case(c, '97, +0xCC', into('97', FLAGS_KEEP + 'set M mCC 1') + 'dump\n')
    for speed in ('3F000000', '0', '80000000', 'BF800000', '7FC00000', '7F800000'):
        sm.run_case(c, '97, speed %s' % speed, into('97', FLAGS_KEEP, '0 0 0 0 %s' % speed) + 'dump\n')


@test('link_talk_frame', sources=SRC)
def talk_frame(c):
    """0x002DDEFC for Talk to Touch, with 0x002DDBA0 and 0x002DD8F8: the sword put away (+0x8B; the model's 0x88
    playing, ended or not, its end at 0 and up or not; the machine's +0x84 0, -1 or another), Talk's animation 0x63;
    the look (no target, the +0x610 object itself, 0x00556068 no; the place from the actor's vtable +0x20, the way by
    the angle of the gap in each eighth and on the axes with NaN, the place unchanged or not; the Player's +0x6BF);
    +0x88 ending at once; Talk with no actor or from kind 0x13; frame 10's actor (none, not of the type, its vtable
    +0x50 yes or no)."""
    keep = FLAGS_KEEP + 'set M mCB 1\n'   # +0x8B clear: the sword is not put away
    for st in ('91', '92', '93', '94', '95'):
        for sp in SPEEDS:
            sm.run_case(c, '%s, +0x88, %s' % (st, sp), frame(st, 'set Buf k21m88 1\nset Sword m24 %s' % sp, keep, params='5'))
        sm.run_case(c, '%s, frame 9' % st, frame(st, '', keep, frames=9, params='5'))
        sm.run_case(c, '%s, frame 10, actor answers 1' % st,
                    frame(st, 'ret actorById @Act.0\nret actorType0 1\nret actor50 1\nset Player m620 3', keep,
                          frames=10, params='5'))
        for sp in SPEEDS:
            sm.run_case(c, '%s, frame 10, actor answers 0, %s' % (st, sp),
                        frame(st, 'ret actorById @Act.0\nret actorType0 1\nset Sword m24 %s' % sp, keep, frames=10,
                              params='5'))
            sm.run_case(c, '%s, frame 10, no actor, %s' % (st, sp),
                        frame(st, 'set Sword m24 %s' % sp, keep, frames=10, params='5'))
            sm.run_case(c, '%s, frame 10, not of the type, %s' % (st, sp),
                        frame(st, 'ret actorById @Act.0\nset Sword m24 %s' % sp, keep, frames=10, params='5'))
    sm.run_case(c, '91, no actor number', frame('91', '', keep, frames=10, params='0'))
    sm.run_case(c, '91, from kind 0x13', TWORLD + keep + '\nrequest M 7B\nchange M\nrequest M 91 5\nchange M\n'
                'set M frames A\nframe M 91 0\ndump\n')
    sm.run_case(c, '91, animation 0x63', frame('91', 'set Mdl m52 63', keep, params='5'))
    # the sword (+0x8B set)
    for m84 in ('0', 'FF', '3'):
        sm.run_case(c, '92, sword, +0x84 %s' % m84, frame('92', 'set M m84 %s' % m84, FLAGS_KEEP, params='5'))
    sm.run_case(c, '92, sword, 0x88 ended', frame('92', 'set Mdl m52 88\nret call53EDBC 1', FLAGS_KEEP, params='5'))
    for end in ('0', '80000000', '3F800000', 'BF800000', '7FC00000'):
        sm.run_case(c, '92, sword, 0x88 playing, end %s' % end,
                    frame('92', 'set Mdl m52 88\nret animEnd %s' % end, FLAGS_KEEP, params='5'))
    # the look
    sm.run_case(c, '93, look, the object itself', frame('93', 'set Look m18 @Look', keep, params='5'))
    sm.run_case(c, '93, look, 0x00556068 no', frame('93', 'set Look m18 @Act.1', keep, params='5'))
    sm.run_case(c, '93, nothing, +0x6BF', frame('93', 'set Player m6BF 1', keep, params='5'))
    look = 'set Look m18 @Act.1\nret refindActor 1 1\n'
    # the gap from Link (at 1.5, -0.5, 2.25) to the place: each side of each axis and of each diagonal, the axes, NaN
    for turn in ('0', '1'):
        for dx, dz in ((4, 2), (2, 4), (4, -2), (2, -4), (-4, 2), (-2, 4), (-4, -2), (-2, -4), (3, 3), (-3, -3),
                       (3, -3), (-3, 3), (1.5, 0), (-1.5, 0), (0, 1.5), (0, -1.5), (0, 0), (NAN, 0), (0, NAN),
                       (NAN, NAN), (-2, NAN), (NAN, -2), (2, NAN), (NAN, 2)):
            place = '%s 0 %s' % (_bits(1.5 + dx), _bits(2.25 + dz))
            sm.run_case(c, '94, look %s %s, turn %s' % (dx, dz, turn),
                        frame('94', look + 'set Look m10 %s\nret place %s' % (turn, place), keep, params='5'))
    same = 'set Buf k21m7C f:1\nset Buf k21m80 f:2\nset Buf k21m84 f:3\nset Buf k21m78 5\n'
    sm.run_case(c, '94, look, same place', frame('94', look + same + 'ret place 3F800000 40000000 40400000', keep,
                                                 params='5'))
    for diff in ('3F800001 40000000 40400000', '3F800000 40000001 40400000', '3F800000 40000000 40400001'):
        sm.run_case(c, '94, look, moved %s' % diff, frame('94', look + same + 'ret place %s' % diff, keep, params='5'))
    sm.run_case(c, '94, look, NaN kept', frame('94', look + 'set Buf k21m7C f:nan\nret place 7FC00000 0 0', keep,
                                               params='5'))
    sm.run_case(c, '95, look not run', frame('95', look + 'set Look m10 1\nret place 40800000 0 40000000', keep,
                                             params='5'))
    sm.run_case(c, 'another state', into('91', keep, '5') + 'frame M 90 0\nframe M 98 0\ndump\n')


@test('link_talk_flow', sources=SRC)
def talk_flow(c):
    """0x002DDEFC for AnmFromFlow and FlowRailMove, with 0x002DD4B0 and 0x002DDCE0. AnmFromFlow: +0x88, its first
    animation not ended, ended with a second (and its mode), ended with none and a state at +0x90 or none, the second
    ended with the machine's animation or +0x90. FlowRailMove: Link's height drawn to +0xA4; the animation step
    (negative: standing, walking or running by +0x98, its rate at 1.0 as a word, NaN, or 0x002D5350; 0, 1 with the
    first ended and a second or none, 2, 3) with the Player's +0x620; 0x001E5FC4's answers 0 to 5 and -1, each speed
    change by +0x98 (0, 1, 2, 3) and the end's state."""
    keep = FLAGS_KEEP + 'set M mCB 1\n'
    flow = '0 0 9F00A0'
    for sp in SPEEDS:
        sm.run_case(c, '96, +0x88, %s' % sp, frame('96', 'set Buf k21m88 1\nset Sword m24 %s' % sp, keep, params=flow))
    sm.run_case(c, '96, playing', frame('96', 'set Buf m58 40000000', keep, params=flow))
    sm.run_case(c, '96, first ended', frame('96', 'ret call53EDBC 1', keep, params=flow))
    sm.run_case(c, '96, first ended, no second', frame('96', 'ret call53EDBC 1', keep, params='0 0 FFFF00A0'))
    sm.run_case(c, '96, second playing', frame('96', 'set Buf k21m8A 0', keep, params=flow))
    sm.run_case(c, '96, first again', frame('96', 'set Buf k21m8A 0\nret call53EDBC 1', keep, params=flow))
    sm.run_case(c, '96, second step: no first, +0x90',
                frame('96', 'set Buf k21m8A 0\nset Buf k21m8C FFFF\nret call53EDBC 1', keep, params=flow))
    sm.run_case(c, '96, second step: no first, no +0x90',
                frame('96', 'set Buf k21m8A 0\nset Buf k21m8C FFFF\nset Buf k21m90 FFFF\nret call53EDBC 1', keep,
                      params=flow))
    sm.run_case(c, '96, second ended, +0x90', frame('96', 'set Buf k21m8E FFFF\nret call53EDBC 1', keep, params=flow))
    sm.run_case(c, '96, second ended, no +0x90',
                frame('96', 'set Buf k21m8E FFFF\nset Buf k21m90 FFFF\nret call53EDBC 1\nret machineAnim 7', keep,
                      params=flow))
    # FlowRailMove
    for h in (('1', 'f:4'), ('1', 'f:nan'), ('0', 'f:4')):
        sm.run_case(c, '97, height %s %s' % h,
                    frame('97', 'set Buf k21mA8 %s\nset Buf k21mA4 %s' % h, keep))
    for spd in ('0', '80000000', '3F000000', '3C000000', '3C23D70A', '3C23D709', '7FC00000', 'FFC00000',
                'BF800000'):
        for m98 in ('0', '1', '2'):
            sm.run_case(c, '97, speed %s, +0x98 %s' % (spd, m98),
                        frame('97', 'set Buf k21m94 %s\nset Buf k21m98 %s' % (spd, m98), keep))
    sm.run_case(c, '97, speed, +0x620', frame('97', 'set Buf k21m94 3F000000\nset Player m620 3', keep))
    for step in ('0', '1', '2', '3', '7'):
        for m44 in ('0', '3'):
            for ended in ('0', '1'):
                sm.run_case(c, '97, step %s, +0x620 %s, ended %s' % (step, m44, ended),
                            frame('97', 'set Buf k21m9C %s\nset Buf k21m8C 96\nset Buf k21m8E A1\nset Player m620 %s\n'
                                  'ret call53EDBC %s' % (step, m44, ended), keep))
    sm.run_case(c, '97, step 1, no second', frame('97', 'set Buf k21m9C 1\nret call53EDBC 1', keep))
    for ans in ('0', '1', '2', '3', '4', '5', 'FFFFFFFF'):
        for m98 in ('0', '1', '2', '3'):
            sm.run_case(c, '97, rail %s, +0x98 %s' % (ans, m98),
                        frame('97', 'set Buf k21m98 %s\nset Buf k21mA0 f:0.25\nset Buf k21m94 f:0.125\n'
                              'ret call1E5FC4 %s' % (m98, ans), keep))
    for m90 in ('FFFF', '91', '0'):
        sm.run_case(c, '97, end, +0x90 %s' % m90,
                    frame('97', 'set Buf k21m90 %s\nset Player m6C6 1\nret call1E5FC4 4' % m90, keep))
