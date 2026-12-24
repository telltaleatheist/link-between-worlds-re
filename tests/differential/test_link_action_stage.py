"""Kind 14 of Link's state actions (src/game/player/action_stage, docs/link.md, "Entering and leaving areas"): StageIn
(0x58), StageInFalling (0x59), StageInSwim (0x5A), StageInTornadeJump (0x5B), StageOut (0x5C), StageOutFalling (0x5D)
and StageOutTornade (0x5E). The kind's constructor (0x003A9BC8), destructor (0x003A9CAC), enter (0x003A5EA4), frame
(0x003A7A14) and vtable +0x18 (0x003A7730) handlers, with the helpers only they call (0x0014A204, 0x003057B4,
0x0030598C, 0x003A762C, 0x003A78A8, 0x005400C4), run as the original's own code and as ours through the state
machine's world (test_link_state_machine.py). A state is entered from Wait (or from the state a case names), its frame
handler run with `frame M STATE 0`, and left back to Wait."""
from check import test
import test_link_state_machine as sm

SRC = sm.SRC + ['tests/differential/test_link_action_stage.py', 'src/game/player/action_stage.h',
                'src/game/player/action_stage.cpp', 'src/game/player/state_action.h', 'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc',
                'src/game/common/game_tables.cpp', 'src/game/common/state_mgr.h']

# The machine's world with what kind 14 reads: the stick at [0x0070B728]+0xC8, the 15 entries of [0x00712450] (none
# told), [0x0070BB18] with no entries, the Player's +0x61C machine (in state 0) and +0x5F4, [0x00709D28], the type
# objects' guards set, Link's place and speed, and an actor.
SWORLD = sm.UWORLD + '''block Stick StickC8
set Busy mC8 @Stick
block G712 Obj712450
block E712 Entry712 15
''' + ''.join('set G712 m%X @E712.%d\n' % (0x10 + 4 * i, i) for i in range(15)) + '''global 712450 @G712
block GBB18 Obj70BB18
global 70BB18 @GBB18
block Mgr Mgr61C
set Mgr current 0
set Mgr previous 0
set Player m61C @Mgr
block G5F4 P5F4
set Player m5F4 @G5F4
block O9D28 Raw
global 709D28 @O9D28
global 726658 1
global 726950 1
set Player m3D0 f:1.5
set Player m3D4 f:-0.5
set Player m3D8 f:2.25
set Player m3E8 12345678
set Player m3DC f:0.25
set Player m3E0 f:-0.75
set Player m3E4 f:0.125
block Cl A410
set Act m484 @Cl
'''

# The same with no part at the machine's +0x70 (its allocation failed).
NOPART = SWORLD.replace('@P70 @Mem.5', '0 @Mem.5')
assert NOPART != SWORLD
# The same with no part 2 (+0x68).
NOPART2 = SWORLD.replace('@Mem.1 @Mem.2 @Mem.3', '@Mem.1 0 @Mem.3')
assert NOPART2 != SWORLD

# Rows of StageIn's table (0x006A3490) and the room that matches each: row 0 (held between 0 and 2), row 2 (not
# held), row 12 (held between 0 and 0.5), row 1 (between -2 and 0, the push 0.02).
ROWS = {0: ('0', 'D', '3'), 2: ('1', '3', '4'), 12: ('0', '11', 'A'), 1: ('0', 'B', '3')}


def room(kind, number='0', m08='0'):
    return 'set Room m18 %s\nset Room m1C %s\nset Room m20 %s\n' % (kind, number, m08)


def into(state, setup='', params='', via=None):
    """Kind 14 entered at `state` from Wait, or from `via` (entered from Wait first)."""
    pre = '' if via is None else 'request M %s\nchange M\n' % via
    return SWORLD + setup + '\n' + pre + 'request M %s %s\nchange M\n' % (state, params)


def frame(state, before='', setup='', params='', via=None, frames=None):
    f = '' if frames is None else 'set M frames %s\n' % frames
    return into(state, setup, params, via) + before + '\n' + f + 'frame M %s 0\ndump\n' % state


@test('link_stage_enter', sources=SRC)
def stage_enter(c):
    """0x003A9BC8, 0x003A9CAC, 0x003A5EA4: each state entered and left (0x004CDB2C, the machine's +0xBE, +0x8C and
    the +0x604's +0x166 first). StageIn: [0x0070BB18]'s entries (none, two with each of +0x20 and +0x24 or not), Link's
    place kept, walked in or not (0x005400C4: the room's kind 0x17 to 0x1B, number 0 or not; already set by StageOut),
    turned back 3.0 (0x001DE378) or the machine's animation on both channels, the table's row found or not (each of
    kind, number and +0x08 differing) and Link raised by its +0x0C. StageInFalling, StageInSwim, StageInTornadeJump
    (at [0x0070C8E0]'s place and way, 2.75 back, 3.0 down). StageOut: 4.0 ahead along the machine's +0x88, from kind 8
    (SwimDive or not) or not, the actor (none, not of the type at 0x0072665C, of it) and 0x0052138C's answer (rows 0
    and 1 and each field off). StageOutFalling from Jump or not, StageOutTornade."""
    for st in ('58', '59', '5A', '5B', '5C', '5D', '5E'):
        sm.run_case(c, 'enter %s, leave' % st, into(st) + 'dump\nrequest M 0\nchange M\ndump\n')
    for k in ('17', '18', '19', '1A', '1B'):
        for n in ('0', '1'):
            sm.run_case(c, '58, room %s number %s' % (k, n), into('58', room(k, n)) + 'dump\n')
    ent = ('block E BB18E 2\nblock R Raw 2\nset E.0 m20 @R.0\nset E.1 m24 @R.1\nblock L Ptr 2\n'
           'set L.0 p @E.0\nset L.1 p @E.1\nset GBB18 m98 @L\nset GBB18 m90 2\n')
    sm.run_case(c, '58, two entries', into('58', ent) + 'dump\n')
    sm.run_case(c, '58, entries negative', into('58', ent + 'set GBB18 m90 FFFFFFFF') + 'dump\n')
    sm.run_case(c, '58, walked in, facing', into('58', room('19') + 'ret facing 3F000000 3F800000 BF000000\n') + 'dump\n')
    for row, (k, n, m) in ROWS.items():
        sm.run_case(c, '58 after 5C, row %d' % row, into('58', room(k, n, m), via='5C') + 'dump\n')
    for label, r in (('kind', room('1', 'D', '3')), ('number', room('0', 'C', '3')), ('+8', room('0', 'D', '2')),
                     ('+8 high', room('0', 'D', '10003'))):
        sm.run_case(c, '58 after 5C, no row (%s)' % label, into('58', r, via='5C') + 'dump\n')
    sm.run_case(c, '5B', into('5B', 'set G8E0 m10 f:3\nset G8E0 m14 f:4\nset G8E0 m18 f:-5\nset G8E0 m28 C0000000\n'
                                    'ret facing 3F000000 3F800000 BF000000') + 'dump\n')
    for way in ('0', '12345678', 'C0FFEE00', 'FFFFFFFF'):
        sm.run_case(c, '5C, way %s' % way, into('5C', 'set M m88 %s' % way) + 'dump\n')
    for via in ('3F', '42'):
        sm.run_case(c, '5C from %s' % via, into('5C', via=via) + 'dump\n')
    actor = 'ret actorById @Act\nret actorType0 1\n'
    sm.run_case(c, '5C, not of the type', into('5C', 'ret actorById @Act', params='0 0 9') + 'dump\n')
    for q in ('4 11 0', '4 11 1', '4 10 0', '17 1 0', '17 1 2', '17 2 0', '5 11 0', 'FFFFFF04 11 0', '4 11 10000', '4 1 0'):
        sm.run_case(c, '5C, query %s' % q, into('5C', actor + 'ret query %s' % q.replace(' ', '\nret query '),
                                                params='0 0 9') + 'dump\n')
    # what the enter clears or sets afresh, set before it (kind 14 entered again from StageOut)
    pre = ('set Buf k14m8C 1\nset M mBE 1\nset Gnd m166 1\nset Buf k14mE8 5\nset Buf k14m8B 1\nset Buf k14mEC 1\n'
           'set Buf k14mEE 2\n')
    for st in ('58', '59', '5A', '5B', '5C', '5D', '5E'):
        sm.run_case(c, '%s after 5C, fields set' % st, into('5C') + pre + 'request M %s\nchange M\ndump\n' % st)
    sm.run_case(c, '5C again, row then none', into('5C', actor + 'ret query 4\nret query 11\nret query 0', params='0 0 9') +
                'request M 5C\nchange M\ndump\n')
    sm.run_case(c, '58 after 5C, row then none', into('5C', actor + 'ret query 4\nret query 11\nret query 0', params='0 0 9') +
                room('0', 'D', '3') + 'request M 58\nchange M\n' + room('7') + 'request M 58\nchange M\ndump\n')
    for via in ('2', '0'):
        sm.run_case(c, '5D from %s' % via, into('5D', via=via if via != '0' else None) + 'dump\n')


@test('link_stage_frame', sources=SRC)
def stage_frame(c):
    """0x003A7A14 for StageIn: the speed's y cleared unless +0x89; at frame 16 and on +0xE8's 45th, the actor of
    [0x0070C8E0]+0x32 (the room's +0x08 negative or not; none, not of the type at 0x00726954, of it: 0x003057B4,
    0x0030598C with each sound); 0x00520A8C with +0xE4; +0xE8 counted, 0x001DC928, 0x0014A204 (each entry told or
    not, its flag at the count's wrap); after 15, the walk (0x003A762C at 0.08: the gap on each side of it and NaN,
    the way to the nearest eighth) and the row's push and hold (below, inside, above, NaN), or the 45 frames; the end
    at 240; 0x003A78A8 (the part: none, not answering, answering, its stick at rest or not, NaN, equal) and Wait or Move by the stick.
    Another state, and 0x60, does nothing."""
    walk = 'set Buf k14mE4 1\nset Buf k14m70 f:5\nset Buf k14m74 f:0\nset Buf k14m78 f:2.25\nret call4D80EC %s\n'
    sm.run_case(c, '58, first frame', frame('58'))
    sm.run_case(c, '58, kept y', frame('58', 'set Buf k14m89 1'))
    for m08, act in (('FFFF', ''), ('0', ''), ('0', 'ret actorByNumber @Act'),
                     ('5', 'ret actorByNumber @Act\nret actorType0 1')):
        sm.run_case(c, '58, frame 16, +8 %s, %s' % (m08, act or 'none'),
                    frame('58', 'set Room m20 %s\nset G8E0 m32 FFF3\n%s' % (m08, act), frames='10'))
        sm.run_case(c, '58, frame 45, +8 %s, %s' % (m08, act or 'none'),
                    frame('58', 'set Room m20 %s\nset Buf k14mE8 2C\n%s' % (m08, act)))
    sm.run_case(c, '58, frame 45, the small door',
                frame('58', 'set Buf k14mE8 2C\nret actorByNumber @Act\nret actorType0 1\nret call588BE4 %X'
                      % sm.arm_original.original().read_u32(0x00693350)))
    for e4 in ('0', '1'):
        sm.run_case(c, '58, busy, +0xE4 %s' % e4, frame('58', 'ret call520A8C 1\nset Buf k14mE4 %s' % e4))
    sm.run_case(c, '58, entries told, count wraps',
                frame('58', 'set E712.0 m1E9 1\nset E712.14 m1E9 80\nset Buf k14mE8 FFFFFFFF'))
    for e8 in ('E', 'F', '2B', 'EF', 'F0', 'FFFFFFF0'):
        sm.run_case(c, '58, +0xE8 %s' % e8, frame('58', 'set Buf k14mE8 %s' % e8))
        sm.run_case(c, '58, walking, +0xE8 %s' % e8, frame('58', walk % '0' + 'set Buf k14mE8 %s' % e8))
    for e8 in ('2C', 'EF'):
        for ret in ('', 'ret call2FD11C 1\n'):
            for stick in ('0', '3DCCCCCD', '3C23D70A', '3C23D709', 'FFC00000'):
                sm.run_case(c, '58, +0xE8 %s, part %s, stick %s' % (e8, 'yes' if ret else 'no', stick),
                            frame('58', 'set Buf k14mE8 %s\n%sset Stick m118 %s\nset Stick m11C 3C000000' % (e8, ret, stick)))
    # the squared length right at 0.01's bits (found by search), above it by z alone, and z NaN of either sign
    for x, z in (('3DCCC27C', '3B020000'), ('3DCCC27B', '3B020000'), ('0', '3DCCCCCD'), ('0', 'FFC00000'),
                 ('0', '7FC00000')):
        sm.run_case(c, '58, stick %s %s' % (x, z), frame('58', 'set Buf k14mE8 2C\nret call2FD11C 1\nset Stick m118 %s\n'
                                                            'set Stick m11C %s' % (x, z)))
    for x in ('f:5', 'f:1.58', 'f:1.5799', 'f:1.5', 'f:nan'):
        for keep in ('', 'set Buf k14m89 1\n'):
            sm.run_case(c, '58, walking, x %s%s' % (x, ', +0x89' if keep else ''),
                        frame('58', (walk % '9ABCDEF0').replace('k14m70 f:5', 'k14m70 ' + x) + keep +
                              'set Buf k14mE8 20\nret call2FD11C 1'))
    for way in ('0', 'F0000000', 'EFFFFFFF', '10000000', '7FFFFFFF'):
        sm.run_case(c, '58, walking, way %s' % way, frame('58', walk % way + 'set Buf k14mE8 20'))
    sm.run_case(c, '58, walking, +0x8C', frame('58', walk % '0' + 'set Buf k14mE8 20\nset Buf k14m8C 1'))
    for row in ROWS:
        for y in ('f:-1', 'f:0.25', 'f:3', 'f:nan'):
            sm.run_case(c, '58, row %d, y %s' % (row, y),
                        frame('58', walk % '0' + 'set Buf k14mE8 20\nset Buf k14mEC 1\nset Buf k14mEE %X\nset Player m3D4 %s'
                              % (row, y)))
    sm.run_case(c, '58, no part', NOPART + 'request M 58\nchange M\nset Buf k14mE8 2C\nframe M 58 0\ndump\n')
    sm.run_case(c, '58, there', frame('58', walk.replace('f:5', 'f:1.5') % '0' + 'set Buf k14mE8 20\nret call2FD11C 1\n'
                                       'set Stick m118 3F000000'))
    sm.run_case(c, 'other states', into('58') + 'frame M 57 0\nframe M 60 0\nframe M 67 0\nframe M FFFF 0\ndump\n')


@test('link_stage_frame_others', sources=SRC)
def stage_frame_others(c):
    """0x003A7A14 for StageInFalling (0x0028D700 on both channels; Land told once, by the +0x604's +0x324 bits 1 and 8
    and +0x168, the Player's +0x344 or not; the end at 240; 0x00520B48, the part, state 7 with +0xBA), StageInSwim
    (before 240: 0x00520B48 and the part; state 0x3F), StageInTornadeJump (at its place before frame 15, rising to 30,
    pushed along his way to 39; the model's +0xFC by the height; the end; after 39 by the +0x604 as above, 0x00520B48,
    the part, state 7), StageOut (0x0014A204 by the frame, 0x001DC928, the end at 400, the walk at 0.1, the row's push
    and hold), StageOutFalling (the speed slowed, the model's +0xC8 by the +0x604) and StageOutTornade."""
    for b324, b168 in (('0', '0'), ('1', '0'), ('8', '0'), ('0', '1'), ('F6', '0')):
        for m344 in ('0', '5'):
            sm.run_case(c, '59, +0x324 %s +0x168 %s +0x344 %s' % (b324, b168, m344),
                        frame('59', 'set Gnd m324 %s\nset Gnd m168 %s\nset Player m344 %s' % (b324, b168, m344)))
    sm.run_case(c, '59, told before', frame('59', 'set Gnd m324 1\nset Player m344 5\nset Buf k14m8B 1'))
    for f, ret in (('EF', ''), ('F0', ''), ('0', 'ret call520B48 1\n'), ('0', 'ret call2FD11C 1\n'),
                   ('3', 'ret call2FD11C 1\nset Buf k14mBA 9C\n')):
        sm.run_case(c, '59, frame %s, %s' % (f, ret.strip() or 'nothing'), frame('59', ret, frames=f))
        sm.run_case(c, '5A, frame %s, %s' % (f, ret.strip() or 'nothing'), frame('5A', ret, frames=f))
    sm.run_case(c, '5A, after 240, busy', frame('5A', 'ret call520B48 1', frames='F0'))
    tj = 'set Buf k14m7C f:3\nset Buf k14m80 f:-2\nset Buf k14m84 f:6\n'
    for f in ('0', 'E', 'F', '1D', '1E', '26', '27', 'EF', 'F0'):
        sm.run_case(c, '5B, frame %s' % f, frame('5B', tj, frames=f))
    for way in ('0', '9ABCDEF0', 'FFFFFFFF'):
        sm.run_case(c, '5B, way %s' % way, frame('5B', tj + 'set Player m3E8 %s' % way, frames='20'))
    for b324, b168, ret in (('0', '0', ''), ('0', '0', 'ret call2FD11C 1\n'), ('1', '0', ''), ('8', '0', 'ret call520B48 1\n'), ('0', '1', 'ret call2FD11C 1\n'),
                            ('1', '0', 'ret call2FD11C 1\n')):
        sm.run_case(c, '5B, after 39, +0x324 %s +0x168 %s %s' % (b324, b168, ret.strip()),
                    frame('5B', tj + 'set Gnd m324 %s\nset Gnd m168 %s\n%s' % (b324, b168, ret), frames='30'))
    sm.run_case(c, '5B, height NaN', frame('5B', tj + 'set Player m3D4 f:nan', frames='20'))
    for f in ('0', 'F', '10', '18F', '190'):
        sm.run_case(c, '5C, frame %s' % f, frame('5C', 'set E712.2 m1E9 1\nret call4D80EC 9ABCDEF0', frames=f))
    for row in ('0', '1'):
        for y in ('f:-4', 'f:-1', 'f:0.5', 'f:nan'):
            sm.run_case(c, '5C, row %s, y %s' % (row, y),
                        frame('5C', 'set Buf k14mEC 1\nset Buf k14mEE %s\nset Player m3D4 %s' % (row, y)))
    sm.run_case(c, '5C, there', frame('5C', 'set Buf k14m70 f:1.5\nset Buf k14m78 f:2.3'))
    for b324, b168 in (('0', '0'), ('1', '0'), ('8', '0'), ('0', '1')):
        for f in ('0', '190'):
            sm.run_case(c, '5D, +0x324 %s +0x168 %s, frame %s' % (b324, b168, f),
                        frame('5D', 'set Gnd m324 %s\nset Gnd m168 %s' % (b324, b168), frames=f))
    sm.run_case(c, '5D, speed NaN', frame('5D', 'set Player m3DC f:nan\nset Player m3E4 f:-inf'))
    for f in ('18F', '190'):
        sm.run_case(c, '5E, frame %s' % f, frame('5E', 'set Gnd m166 1', frames=f))


@test('link_stage_leave', sources=SRC)
def stage_leave(c):
    """0x003A7730 (vtable +0x18): +0xB8, +0xB9 and +0x98 with 0x005416A0 (the +0x5F4's six floats turned round),
    +0xE0 with the actor of +0xBC (none, not of the type at 0x0072665C, of it, 0x005416A0 no or yes), +0xE1 with
    0x002FDB08 (no part, or it answering no or yes). 0x003A9CAC: the part at the machine's +0x70 (none, its +0x7C 2
    or not), the machine's +0xC8, the state
    0x61 (the +0x61C machine already in state 0, or changed to it: its exit handler none, direct or through its
    vtable at +0 or +4 of the pointer, its enter handler the same, from state -1 no exit) and 0x002E1B70 with the handle set or not."""
    p5f4 = 'set G5F4 m3B4C f:1\nset G5F4 m3B50 f:-2\nset G5F4 m3B54 f:0\nset G5F4 m3B64 f:nan\nset G5F4 m3B68 f:-0\n' \
           'set G5F4 m3B6C f:3\n'
    for b8, b9, m98, ret in (('0', '0', '@O9D28', '1'), ('1', '1', '@O9D28', '1'), ('1', '2', '@O9D28', '1'), ('1', '0', '0', '1'),
                             ('1', '0', '@O9D28', '0'), ('1', '0', '@O9D28', '1')):
        sm.run_case(c, '+0x18, +0xB8 %s +0xB9 %s +0x98 %s, %s' % (b8, b9, m98, ret),
                    into('58', p5f4) + 'set Buf k14mB8 %s\nset Buf k14mB9 %s\nset Buf k14m98 %s\nret call5416A0 %s\n'
                    'act18 M\ndump\n' % (b8, b9, m98, ret))
    for label, setup in (('none', ''), ('not of the type', 'ret actorById @Act\n'),
                         ('of it, no', 'ret actorById @Act\nret actorType0 1\n'),
                         ('of it, yes', 'ret actorById @Act\nret actorType0 1\nret call5416A0 1\n')):
        sm.run_case(c, '+0x18, +0xE0, %s' % label,
                    into('58') + 'set Buf k14mE0 1\nset Buf k14mBC 2A\n' + setup + 'act18 M\ndump\n')
    for ret in ('0', '1'):
        sm.run_case(c, '+0x18, +0xE1, %s' % ret, into('58') + 'set Buf k14mE1 1\nret call2FDB08 %s\nact18 M\ndump\n' % ret)
    sm.run_case(c, '+0x18, +0xE1, no part', NOPART + 'request M 58\nchange M\nset Buf k14mE1 1\nact18 M\ndump\n')
    leave = 'request M 0\nchange M\ndump\n'
    sm.run_case(c, 'leave, no part', NOPART + 'request M 58\nchange M\n' + leave)
    sm.run_case(c, 'leave, part +0x7C 2', into('58', 'set P70 m7C 2') + leave)
    for v in ('1', '2'):
        sm.run_case(c, 'leave, machine +0xC8 %s' % v, into('58') + 'set M mC8 %s\n' % v + leave)
    sm.run_case(c, 'leave from 0x61', into('58', 'set Gnd m28 @O9D28') + 'set M current 61\n' + leave)
    for cur, ex, en in (('1', 'f', 'f'), ('1', 'v', 'v'), ('1', 'w', 'w'), ('2', 'n', 'n'), ('2', 'z', 'z'),
                        ('FF', 'f', 'f')):
        sm.run_case(c, 'leave from 0x61, the +0x61C machine in %s, %s %s' % (cur, ex, en),
                    into('58', 'set Gnd m28 @O9D28') + 'mgr61c Mgr %s %s %s\nset M current 61\n' % (cur, ex, en) + leave)
    sm.run_case(c, 'leave, handle set', into('58') + 'set Buf k14mF0 5\nset Buf k14mF6 7\n' + leave)


# What the scroll and the stairs read besides: the type objects' guards (0x007260CC, 0x00725B44), the Player's +0x618,
# the place at [0x0070FB60]+0x1C, [0x00708998]+0x18's +0x1BC, rows 0x23 and 0x24 of 0x00708AA0 made to differ (as
# code.bin has them they are the same, their +0x28 and +0x2A too), and three stair actors (St.0 to St.2) with their boxes, on the game's list (L) when a
# case answers 0x005841A8 with its slots.
STAIRS = '''global 7260CC 1
global 725B44 1
block P618 P618
set Player m618 @P618
block Here Vec3
set Here x f:1
set Here y f:0.5
set Here z f:-1
block FB60 O70FB60
set FB60 m1C @Here
global 70FB60 @FB60
block St Stairs 3
block S40C A410 3
block Box AShape 3
block L Ptr 4
set Game m3DBC0 @L.0
set Game m3DBC8 @Snd
set G998b m1BC f:2.5
row 23 41700000 1 2 41C80000 40A00000 3EE66666 3 3F000000 5 6 00AB00CD
row 24 41600000 7 8 41C00000 40800000 3EE00000 9 BF800000 B C 00EF0012
''' + ''.join('''set St.{i} m40C @S40C.{i}
set S40C.{i} m18 @Box.{i}
set L.{i} p @St.{i}
set St.{i} m3D0 f:{x}
set St.{i} m3D4 f:0.25
set St.{i} m3D8 f:{z}
set St.{i} m3E8 {w}
set Box.{i} m34 f:-1
set Box.{i} m38 f:0
set Box.{i} m3C f:-{d}
set Box.{i} m40 f:1.5
set Box.{i} m44 f:2
set Box.{i} m48 f:{d}
'''.format(i=i, x=x, z=z, w=w, d=d) for i, (x, z, w, d) in enumerate((('2', '-1', '40000000', '1'), ('-3', '0.5', '0', '2'),
                                                                         ('1.25', '-1.5', 'C0000000', '0.5'))))


def stairs(which, types='', walks=1):
    """The three stair actors with +0x2E `which` (one per actor), the list's slots answered in turn `walks` times, and
    the type checks' answers `types` (0x00725B48's, then each actor's: 1 for each by default)."""
    return STAIRS + ''.join('set St.%d m2E %s\n' % (i, w) for i, w in enumerate(which)) + \
        'ret call5841A8 %s\n' % ' '.join(['@L.0 @L.1 @L.2 @Snd'] * walks) + \
        'ret actorType0 %s\n' % (types or ' '.join(['1'] * (3 * walks)))


def fault_case(c, label, text, at=0x00121FE8):
    """A case where the original reads through null at `at` and ours stops there (originalFaults, exit 91)."""
    lines = [l.strip() for l in text.strip().splitlines()]
    w = sm.MachineWorld(sm.STUBS)
    try:
        w.run(lines)
        theirs = 'ran on'
    except Exception as e:
        theirs = 'faulted'
    finally:
        w.close()
    pc = w.o.uc.reg_read(sm.A.UC_ARM_REG_PC)
    c.check(theirs == 'faulted' and pc == at, '%s: the original %s (pc %X)' % (label, theirs, pc))
    r = sm.slots.subprocess.run([str(sm.slots.exe()), str(sm.arm_original.code_bin_path())],
                                input='\n'.join(lines) + '\n', capture_output=True, text=True, timeout=60)
    c.check(r.returncode == 91 and '%X' % at in r.stderr.upper(), '%s: ours ended %d: %s' % (label, r.returncode,
                                                                                         r.stderr[-200:]))
    c.total += 2


@test('link_stage_scroll', sources=SRC)
def stage_scroll(c):
    """0x003A5EA4 and 0x003A7A14 for ZeldaScroll (0x5F) and LayerScroll (0x60). ZeldaScroll's enter: the target along
    the machine's +0x88 by its +0x8C (ways, NaN), the push by the +0x5F4's +0x3B4C (the Player's +0x5B0 1.0 or not;
    ahead, behind, across, NaN), from kind 8 (SwimDive or not), from Jump, the Player's +0x620 (no actor, not of the type
    at 0x007260D0, of it with its +0x6C 0 or not), 0x002DEFCC. Its frame: +0x604's +0x52C; at frame 1 the target again;
    the end at 400, the walk at 0.11 with +0x5B0 1.0, or the push and the end at 60; the way chased; at the end
    0x0052E8A0 with [0x0070B728]'s +0x44 (none, the machine's part 2 or not), the part, the animations' speed and
    0x3F after kind 8, Jump after 2, else Wait or Move by the stick; 0x00341A34 with +0x5B0 1.0; 0x004EA118.
    LayerScroll's enter: its first parameter byte, from 5 or not."""
    nopush = 'set Player m5B0 0\nset G5F4 m3B4C f:%s\nset G5F4 m3B50 f:%s\nset G5F4 m3B54 f:%s\n'
    sm.run_case(c, '5F', into('5F') + 'dump\n')
    for way, dist in (('0', '4'), ('40000000', '2.5'), ('9ABCDEF0', '-1'), ('FFFFFFFF', 'nan')):
        sm.run_case(c, '5F, way %s by %s' % (way, dist), into('5F', 'set M m88 %s\nset M m8C f:%s' % (way, dist)) + 'dump\n')
        for p in (('1', '0', '0'), ('-1', '0', '0'), ('0', '1', '0'), ('0', '0', '-0.5'), ('nan', '0', '0')):
            sm.run_case(c, '5F, way %s by %s, push %s' % (way, dist, ' '.join(p)),
                        into('5F', 'set M m88 %s\nset M m8C f:%s\n' % (way, dist) + nopush % p) + 'dump\n')
    sm.run_case(c, '5F, +0x5B0 just under 1.0', into('5F', 'set Player m5B0 3F7FFFFF\nset M m8C f:1') + 'dump\n')
    back = 'set G5F4 m3B4C f:-1\nset G5F4 m3B54 f:-1\nset M m8C f:3\n'
    for b0 in ('3F800000', '3F800001'):
        sm.run_case(c, '5F, +0x5B0 %s, pushed backward' % b0, into('5F', back + 'set Player m5B0 %s' % b0) + 'dump\n')
        for f in ('0', '1'):
            sm.run_case(c, '5F, +0x5B0 %s, pushed backward, frame %s' % (b0, f),
                        frame('5F', back + 'set Player m5B0 %s' % b0, frames=f))
    sm.run_case(c, '5F, push with +0x3B50 infinite', into('5F', nopush % ('1', 'inf', '-1') + 'set M m8C f:3') + 'dump\n')
    for via in ('3F', '42', '2'):
        sm.run_case(c, '5F from %s' % via, into('5F', via=via) + 'dump\n')
    actor = 'set Player m620 5\nret actorById @Act\n'
    for label, setup in (('none', 'set Player m620 5\n'), ('not of the type', actor),
                         ('of it, +0x6C 0', actor + 'ret actorType0 1\n'),
                         ('of it, +0x6C 1', actor + 'ret actorType0 1\nret actor6C 1\n')):
        sm.run_case(c, '5F, +0x620, %s' % label, into('5F', setup) + 'dump\n')
    for p0 in ('0', '7', 'FF', '12345678'):
        sm.run_case(c, '60, %s' % p0, into('60', params=p0) + 'dump\n')
    sm.run_case(c, '60 from 5', into('60', params='3', via='5') + 'dump\n')
    sm.run_case(c, '60, fields set', into('5C') + 'set M mBE 1\nset Buf k14m8A 1\nrequest M 60 2\nchange M\ndump\n')
    # the frame
    walk = 'set M m88 0\nset M m8C f:%s\nret call4D80EC %s\n'
    for f in ('0', '1', '2', '18F', '190'):
        sm.run_case(c, '5F, frame %s' % f, frame('5F', walk % ('3', '0'), frames=f))
        sm.run_case(c, '5F, pushed, frame %s' % f, frame('5F', 'set Player m5B0 0\nset G5F4 m3B4C f:1\n' + walk % ('3', '0'),
                                                         frames=f))
    for f in ('3B', '3C'):
        for back in ('0', '1'):
            sm.run_case(c, '5F, pushed, +0x8D %s, frame %s' % (back, f),
                        frame('5F', 'set Player m5B0 0\nset Buf k14m8D %s\nret call2FD11C 1' % back, frames=f))
    for d in ('0.12', '0.1', 'nan'):
        sm.run_case(c, '5F, walk ending %s' % d, frame('5F', walk % (d, '0') + 'ret call2FD11C 1', frames='2'))
    for way in ('0', '7FFFFFFF', '80000000', 'C0000000'):
        sm.run_case(c, '5F, way chased from %s' % way, frame('5F', 'set Player m3E8 %s\nset Buf m58 40000000' % way,
                                                             frames='5'))
    end = 'set Buf k14m70 f:1.5\nset Buf k14m74 f:-0.5\nset Buf k14m78 f:2.25\n'
    for label, setup in (('busy, part 2', 'ret call52E8A0 1\nset Busy m44 @Mem.2\n'),
                         ('busy, another', 'ret call52E8A0 1\nset Busy m44 @Mem.3\nret call2FD11C 1\n'),
                         ('busy, none', 'ret call52E8A0 1\nret call2FD11C 1\n'),
                         ('not busy, part 2', 'set Busy m44 @Mem.2\nret call2FD11C 1\n'),
                         ('the part says no', ''),
                         ('after kind 8', 'set Buf k14m89 1\nret call2FD11C 1\n'),
                         ('after Jump', 'set Buf k14m8C 1\nret call2FD11C 1\n'),
                         ('stick pushed', 'ret call2FD11C 1\nset Stick m118 3F000000\n'),
                         ('stick at rest', 'ret call2FD11C 1\n'),
                         ('pushed, stick pushed', 'set Player m5B0 0\nret call2FD11C 1\nset Stick m118 3F000000\n')):
        sm.run_case(c, '5F, at the end, %s' % label, frame('5F', end + setup, frames='190'))
    sm.run_case(c, '5F, frame 1, pushed backward', frame('5F', 'set Player m5B0 0\nset G5F4 m3B4C f:-1\nset G5F4 m3B54 f:-1\n' + walk % ('3', '0'),
                                                          frames='1'))
    sm.run_case(c, '5F, at the end, busy, none, no part 2', NOPART2 + 'request M 5F\nchange M\nset M frames 190\n'
                'ret call52E8A0 1\nret call2FD11C 1\nframe M 5F 0\ndump\n')
    sm.run_case(c, '5F, no part', NOPART + 'request M 5F\nchange M\nset M frames 190\nframe M 5F 0\ndump\n')
    sm.run_case(c, '60, frame', frame('60', frames='5'))


@test('link_stage_stairs_out', sources=SRC)
def stage_stairs_out(c):
    """0x003A5EA4 and 0x003A7A14 for StairUpOut (0x63) and StairDownOut (0x64), with 0x003A7928 and 0x00121E74 (running
    on into 0x00121E7C). The enter: the actor of the third parameter (none, not of the type at 0x00725B48, of it), 2.0 or
    5.0 out (the room of kind 0xE and number 0, each differing), the actor's place and way, the view (the stair actor
    nearest [0x0070FB60]+0x1C with +0x2E 2 or 3: none of them first or between, equal distances, NaN; the row 0x23 or
    0x24 of 0x00708AA0 turned by the way, its +0x1C moved when the way is a half turn). The frame: 0x001DC928,
    [0x0070BB18]'s +0xFA9, the +0x618's +0x30 raised (0, 1, 2, high); before frame 10 (15 in that room) the way chased
    and the walk between the start and the place (the gap at 0.02 and NaN, the end frame), then turned by a degree a
    frame around the place 10.0 away; after frame 80 the part (none, no, yes) once."""
    for st in ('63', '64'):
        sm.run_case(c, '%s, no actor' % st, into(st, STAIRS, params='0 0 9') + 'dump\n')
        sm.run_case(c, '%s, not of the type' % st, into(st, STAIRS + 'ret actorById @St.0', params='0 0 9') + 'dump\n')
        for k, n in (('E', '0'), ('E', '1'), ('D', '0'), ('7', '0')):
            sm.run_case(c, '%s, room %s %s' % (st, k, n),
                        into(st, stairs('323', '1 1 1 1') + 'ret actorById @St.0\n' + room(k, n), params='0 0 9') +
                        'dump\n')
        for which in ('232', '333', '222', '200', '003'):
            run = fault_case if '2' not in which and st == '63' or '3' not in which and st == '64' else sm.run_case
            run(c, '%s, stairs %s' % (st, which),
                        into(st, stairs(which, '1 1 1 1') + 'ret actorById @St.1\n', params='0 0 9') + 'dump\n')
        same = '222' if st == '63' else '333'   # the stairs each looks for (0x00121E7C: 2 when only its first flag is set)
        for way in ('0', '80000000', '7FFFFFFF', '12345678'):
            sm.run_case(c, '%s, actor way %s' % (st, way),
                        into(st, stairs('323', '1 1 1 1') + 'set St.1 m3E8 %s\nset St.0 m3E8 %s\nret actorById @St.1\n'
                             % (way, way), params='0 0 9') + 'dump\n')
        sm.run_case(c, '%s, equal distances' % st,
                    into(st, stairs(same, '1 1 1 1') + 'set St.1 m3D0 f:2\nset St.1 m3D8 f:-1\nset St.1 m3E8 1\n'
                         'ret actorById @St.0\n', params='0 0 9') + 'dump\n')
        sm.run_case(c, '%s, a distance NaN' % st,
                    into(st, stairs(same, '1 1 1 1') + 'set St.1 m3D0 f:nan\nret actorById @St.0\n',
                         params='0 0 9') + 'dump\n')
        sm.run_case(c, '%s, an empty slot and one not of the type' % st,
                    into(st, stairs(same, '1 0 1') + 'set L.0 p 0\nret actorById @St.0\n',
                         params='0 0 9') + 'dump\n')
        sm.run_case(c, '%s, the box NaN' % st,
                    into(st, stairs(same, '1 1 1 1') + 'set Box.0 m48 f:nan\nset Box.2 m48 f:nan\nset Box.1 m48 f:nan\n'
                         'ret actorById @St.0\n', params='0 0 9') + 'dump\n')
        fault_case(c, '%s, no stairs on the list' % st,
                   into(st, STAIRS + 'ret call5841A8 @Snd\nret actorType0 1\nret actorById @St.0\n', params='0 0 9') +
                   'dump\n')
        sm.run_case(c, '%s, the nearer stairs high up' % st,
                    into(st, stairs(same, '1 1 1 1') + 'set St.2 m3D4 f:50\nret actorById @St.0\n', params='0 0 9') +
                    'dump\n')
        sm.run_case(c, '%s after 5C, fields set' % st,
                    into('5C') + stairs(same, '1 1 1 1') + 'set Buf k14mF0 5\nset Buf k14mE0 1\nset Buf k14mB9 1\n'
                    'ret actorById @St.0\nret facing 3F000000 3F800000 BF000000\nrequest M %s 0 0 9\nchange M\ndump\n' % st)
    # the frame
    ok = 'ret actorById @St.0\n'
    start = 'set Buf k14mC0 f:7\nset Buf k14mC4 f:1\nset Buf k14mC8 f:3\n'   # the start apart from the stairs' place
    for st in ('63', '64'):
        for f in ('0', '1', '9', 'A', 'B', 'E', 'F', '10', '4F', '50', '51'):
            sm.run_case(c, '%s, frame %s' % (st, f), frame(st, start + 'ret call4D80EC 9ABCDEF0', stairs('323', '1 1 1 1') + ok, params='0 0 9',
                                                           frames=f))
        for f in ('A', 'F'):
            sm.run_case(c, '%s, room E 0, frame %s' % (st, f),
                        frame(st, start, stairs('323', '1 1 1 1') + ok + room('E', '0'), params='0 0 9', frames=f))
        for k, n in (('E', '1'), ('D', '0')):
            for f in ('A', 'F'):
                sm.run_case(c, '%s, room %s %s, frame %s' % (st, k, n, f),
                            frame(st, start, stairs('323', '1 1 1 1') + ok + room(k, n), params='0 0 9', frames=f))
        for f in ('8', '9', 'A', 'B'):
            sm.run_case(c, '%s, +0xD8 set, frame %s' % (st, f),
                        frame(st, 'set Buf k14mD8 1234', stairs('323', '1 1 1 1') + ok, params='0 0 9', frames=f))
            for x in ('3CA3D709', '3CA3D70A', '3CA3D70B'):
                sm.run_case(c, '%s, gap %s, frame %s' % (st, x, f),
                            frame(st, 'set Player m3D0 %s\nset Player m3D8 f:-1\nset Buf k14mC0 f:0\nset Buf k14mC8 f:-1\n'
                                  'set Buf k14m70 f:0\nset Buf k14m78 f:-1' % x, stairs('323', '1 1 1 1') + ok,
                                  params='0 0 9', frames=f))
        sm.run_case(c, '%s, frame 11, a height' % st, frame(st, 'ret facing 3F000000 3F800000 BF000000',
                                                            stairs('323', '1 1 1 1') + ok, params='0 0 9', frames='B'))
        for m30 in ('0', '1', '2', 'FFFFFFFF'):
            sm.run_case(c, '%s, +0x618 %s' % (st, m30), frame(st, 'set P618 m30 %s' % m30, stairs('323', '1 1 1 1') + ok,
                                                             params='0 0 9', frames='3'))
        for x in ('f:2', 'f:2.0199', 'f:2.02', 'f:2.021', 'f:nan'):
            for f in ('9', 'A', '10'):
                sm.run_case(c, '%s, Link at %s, frame %s' % (st, x, f),
                            frame(st, 'set Player m3D0 %s\nset Player m3D8 f:-1\nset Buf k14mC0 f:2\nset Buf k14mC8 f:-1\n'
                                  'set Buf k14m70 f:2\nset Buf k14m78 f:-1' % x, stairs('323', '1 1 1 1') + ok, params='0 0 9',
                                  frames=f))
        for ret, b9 in (('', '0'), ('ret call2FD11C 1\n', '0'), ('ret call2FD11C 1\n', '1')):
            sm.run_case(c, '%s, frame 80, %s+0xB9 %s' % (st, ret.replace('\n', ', '), b9),
                        frame(st, ret + 'set Buf k14mB9 %s' % b9, stairs('323', '1 1 1 1') + ok, params='0 0 9', frames='50'))
        sm.run_case(c, '%s, no part' % st, NOPART + stairs('323', '1 1 1 1') + ok + 'request M %s 0 0 9\nchange M\nset M frames 50\n'
                    'frame M %s 0\ndump\n' % (st, st))


@test('link_stage_stairs_in', sources=SRC)
def stage_stairs_in(c):
    """0x003A5EA4 and 0x003A7A14 for StairUpIn (0x65) and StairDownIn (0x66), with 0x003A5CFC and 0x00121E74. The
    enter: the stair actor nearest Link with +0x2E 3 or 2 (none, each of the three, equal, NaN, an empty slot, one not of
    the type), the start 1.0 behind it, the end 2.0 or 1.0 across, the turn and the climb. The frame: none found or
    past frame 140, Link put at [0x0070C8E0]'s place and way; the speed cleared, 0x001DC928, [0x0070BB18]'s entries
    told the place; at frame 1 the view when the way's sine is under 0.5 in size (ways around 30 degrees, NaN); the
    +0x618's +0x30; at frame 33 the handle let go; until frame 60 round the turn and up the climb; then toward the
    place at 0.06, or put there (within the distance by either test, or the length 0)."""
    for st, w in (('65', '3'), ('66', '2')):
        o = '2' if w == '3' else '3'
        for which in (o * 3, w + o + o, o + w + o, o + o + w, w * 3):
            sm.run_case(c, '%s, stairs %s' % (st, which), into(st, stairs(which)) + 'dump\n')
        sm.run_case(c, '%s, equal' % st, into(st, stairs(w * 3) + 'set St.1 m3D0 f:2\nset St.1 m3D8 f:-1\nset St.1 m3E8 1') +
                    'dump\n')
        sm.run_case(c, '%s, nearest last' % st,
                    into(st, stairs(w * 3) + 'set Player m3D0 f:1.25\nset Player m3D8 f:-1.25') + 'dump\n')
        sm.run_case(c, '%s, no stairs on the list' % st, into(st, STAIRS + 'ret call5841A8 @Snd') + 'dump\n')
        sm.run_case(c, '%s, the nearer stairs high up' % st,
                    into(st, stairs(w * 3) + 'set Player m3D0 f:1.25\nset Player m3D8 f:-1.25\nset St.2 m3D4 f:50') +
                    'dump\n')
        sm.run_case(c, '%s, heights from 0x004D80A4' % st,
                    into(st, stairs(w * 3) + 'ret facing 3F000000 3F800000 BF000000 3E800000 40000000 C0000000') + 'dump\n')
        sm.run_case(c, '%s, NaN first' % st, into(st, stairs(w * 3) + 'set St.0 m3D0 f:nan') + 'dump\n')
        sm.run_case(c, '%s, NaN after' % st, into(st, stairs(w * 3) + 'set St.2 m3D0 f:nan') + 'dump\n')
        sm.run_case(c, '%s, an empty slot and one not of the type' % st,
                    into(st, stairs(w * 3, '0 1') + 'set L.1 p 0') + 'dump\n')
        for way in ('0', '80000000', 'FFFFFFFF', '9ABCDEF0'):
            sm.run_case(c, '%s, way %s' % (st, way), into(st, stairs(w + o + o) + 'set St.0 m3E8 %s' % way) + 'dump\n')
    # the frame
    ent = ('block E BB18E 2\nblock R Raw 2\nset E.0 m20 @R.0\nset E.1 m24 @R.1\nblock LE Ptr 2\n'
           'set LE.0 p @E.0\nset LE.1 p @E.1\nset GBB18 m98 @LE\nset GBB18 m90 2\n')
    spot = 'set G8E0 m10 f:3\nset G8E0 m14 f:0.75\nset G8E0 m18 f:-2\nset G8E0 m28 %s\n'
    for st, w in (('65', '3'), ('66', '2')):
        found = stairs(w + w + w, walks=2) + ent + spot % '20000000'
        sm.run_case(c, '%s, none found' % st, frame(st, '', stairs('000') + spot % '20000000', frames='5'))
        for f in ('0', '1', '2', '20', '21', '22', '3B', '3C', '3D', '8C', '8D'):
            sm.run_case(c, '%s, frame %s' % (st, f), frame(st, '', found, frames=f))
        # the sine exactly 0.5 and just under (0x1555BD32, 0x1555BD1B, 0x6AAA42B2, 0x6AAA42D6: found by search),
        # and negative
        for way in ('0', '15555555', '15555556', '2AAAAAAB', '40000000', '6AAAAAAA', '6AAAAAAB', '80000000', 'EAAAAAAB',
                    'EAAAAAAA', 'FFFFFFFF', '1555BD1B', '1555BD32', '6AAA42B2', '6AAA42D6', 'A0000000', 'C0000000',
                    'E0000000'):
            sm.run_case(c, '%s, frame 1, way %s' % (st, way), frame(st, '', stairs(o + w + o, walks=2) + spot % way, frames='1'))
        for m30 in ('0', '1', '2'):
            sm.run_case(c, '%s, +0x618 %s' % (st, m30), frame(st, 'set P618 m30 %s' % m30, found, frames='2'))
        sm.run_case(c, '%s, frame 33, the handle set' % st, frame(st, 'set Buf k14mF0 5', found, frames='21'))
        sm.run_case(c, '%s, frame 16, a height' % st, frame(st, 'ret facing 3F000000 3F800000 BF000000', found, frames='10'))
        for x, y, z in (('3', '0.75', '-2'), ('3.05', '0.75', '-2'), ('3.07', '0.75', '-2'), ('3', '0.8', '-2'),
                        ('3', '1', '-2'), ('3', '0.75', '-2.06'), ('nan', '0.75', '-2'), ('3', 'nan', '-2'),
                        ('4', '-3', '1'), ('3', '0.75', 'inf'), ('3.01', '1', '-2'), ('3', '1', '-2.01')):
            sm.run_case(c, '%s, after 60, Link at %s %s %s' % (st, x, y, z),
                        frame(st, 'set Player m3D0 f:%s\nset Player m3D4 f:%s\nset Player m3D8 f:%s' % (x, y, z), found,
                              frames='40'))
        for t in ('0', '5DC', 'FFFFFFC4', '80000000'):
            sm.run_case(c, '%s, turn %s' % (st, t), frame(st, 'set Buf k14mD8 %s' % t, found, frames='10'))


# What UraOmoteIn (0x61) and UraOmoteOut (0x62) read besides: the slit image at the Player's +0x61C made by its own
# constructor (0x002D4C30, as test_link_player_parts.py's SLIT, its first emitter's +0x110 and +0x128 set), the
# +0x5F4's +0x30, +0x54 and axes, the +0x604's +0x28 and the points 0x002C1658 answers (two entries), [0x0070BB80]
# with its +0x1C's +0x0C (+0x04 is 1), [0x0070B960], [0x007142C8], [0x0070BC60], [0x0070BC28], the sound's +0x40 and
# +0x4C, and two fissure actors (Fi.0, Fi.1) on the game's list, answered for 0x005841A8 by `fissures`.
FISSURE = """block EffectTable EffectTable
block Res EffectRes
block ResList Word 2
set ResList.0 w 5110
set Res list @ResList
set Res count 2
block Handle EffectResHandle
set Handle res @Res
set EffectTable m18 @Handle
block Em EmitterData 3
set Em.0 m110 f:0.25
set Em.0 m128 f:-0.5
block Data EmitterSetData
set Data list @Em
set Data emitters 3
block Sets EmitterSet 1
set Sets data @Data
block SMem Raw
block Anim ModelAnim
block Frames AnimFrame 2
set Anim frames 2
set Anim frame @Frames
set Frames.0 m14 f:30
block Heap1 Big
block Heap2 Big
block Heap3 Big
ret createEmitterSet @Sets
ret allocate @SMem
ret makeModelAnim @Anim
ret heapNew @Heap1 @Heap2
ret heapNewIn @Heap3
ret randomU32 0
slit S
set Player m61C @S
set G5F4 m30 f:1
set G5F4 m34 f:0.5
set G5F4 m38 f:-2
set G5F4 m54 f:0
set G5F4 m58 f:1
set G5F4 m5C f:0
set G5F4 m3B4C f:0.6
set G5F4 m3B50 f:0
set G5F4 m3B54 f:0.8
set G5F4 m3B58 f:0
set G5F4 m3B5C f:1
set G5F4 m3B60 f:0
set G5F4 m3B64 f:-0.8
set G5F4 m3B68 f:0
set G5F4 m3B6C f:0.6
block P28 P604_28
block P28b P604_28_8
set P28 m8 @P28b
set Gnd m28 @P28
block Pts Pts
block Pt9 Pt9 2
set Pts list @Pt9
set Pts count 2
set Pt9.0 x0 f:1
set Pt9.0 y1 f:2
set Pt9.0 z2 f:3
set Pt9.1 x0 f:-1.5
set Pt9.1 y0 f:0.25
set Pt9.1 z1 f:4
ret call2C1658 @Pts
block BB80 O70BB80
block BB80c BB80c
block BB80cc BB80cc
set BB80 m1C @BB80c
set BB80c mC @BB80cc
set BB80cc m4 1
global 70BB80 @BB80
block B960 O70B960
global 70B960 @B960
block O42C8 O7142C8
global 7142C8 @O42C8
block BC60 Raw
global 70BC60 @BC60
block BC28 Raw
global 70BC28 @BC28
block SP40 SoundP40
set SP40 m84 1
block SP4C Raw
set Snd m40 @SP40
set Snd m4C @SP4C
block Fi Stairs 2
block FL Ptr 3
set FL.0 p @Fi.0
set FL.1 p @Fi.1
set Game m3DBC0 @FL.0
set Game m3DBC8 @Snd
set Fi.0 m3D0 f:4
set Fi.0 m3D4 f:0
set Fi.0 m3D8 f:6
set Fi.1 m3D0 f:2
set Fi.1 m3D4 f:0.5
set Fi.1 m3D8 f:-1
"""


def fissures(types='1 1', walks=1):
    """The game's list answered for 0x005841A8 `walks` times (the two fissures, then the end), and the type checks."""
    return FISSURE + 'ret call5841A8 %s\n' % ' '.join(['@FL.0 @FL.1 @Snd'] * walks) + 'ret actorType0 %s\n' % types


# The request's actor as SlitChangeFirst wants it (kind 5, +0x32 10).
LOAD = 'set Fi.0 m2E 5\nset Fi.0 m32 A\n'
# UraOmoteOut's animation (0x00504D48's answer) for that actor: one of length 40, looping or not.
SLITANIM = LOAD + """block SAs SlitAnims
block SAL Ptr 1
block SA SlitAnim
block SAD SlitAnimData
set SAs count 1
set SAs list @SAL
set SAL.0 p @SA
set SA data @SAD
set SAD m8 f:40
"""
# 0x00568068's sample: its scale and its matrix.
SAMPLE = 'ret sample 3F800000 40000000 3F000000 3F800000 0 0 3F800000 0 3F800000 0 BF800000 0 0 3F800000 40400000\n'


def fissure_out(setup='', actor='set Fi.0 m2E 4\n', params='0 @Fi.0'):
    """Kind 14 entered at 0x62 with the actor Fi.0 at the request's +0x04 (of kind 4 unless `actor` says)."""
    return into('62', fissures() + actor + setup, params=params)


@test('link_stage_fissure_in', sources=SRC)
def stage_fissure_in(c):
    """0x003A5EA4 and 0x003A7A14 for UraOmoteIn (0x61), with 0x001E97D8 (0x0048B5D4, 0x00432E58), 0x0016CEA0, 0x002D48B4
    and 0x002D4AA8. The enter: the fissure nearest Link (each of the two, an empty slot, one not of the type, equal,
    NaN, none past 9999.9), the points turned half round (none, two), Link put 5.0 to either side by the +0x40 byte, the
    slit image started (from each state) and placed along its axes, turned round by +0x5AC; the filter and the blend
    (the +0x1C's +0x0C none, its +0x04 at or above the number). The frame: the slit image stepped (its first emitter's
    +0x110 and +0x128 held to -1..1 and wrapped at 5, NaN; Sleep or not), [0x007142C8]'s +0x33E, the +0x604's +0x52A,
    frames 0x1E, 0x46, 0x4B (0x00540304, 0x0058843C, the machine's +0xC0), 0x58, 0x5B and 0x5F, the end past 0x7D (the
    slit image asleep or not, the part none, no, yes; the stick), and the sound."""
    sm.run_case(c, '61', into('61', fissures()) + 'dump\n')
    for label, setup in (('the second nearer', 'set Fi.0 m3D0 f:40\n'), ('equal', 'set Fi.1 m3D0 f:4\nset Fi.1 m3D4 f:0\nset Fi.1 m3D8 f:6\n'),
                         ('NaN first', 'set Fi.0 m3D0 f:nan\n'), ('NaN second', 'set Fi.1 m3D4 f:nan\n'),
                         ('one far', 'set Fi.0 m3D0 f:9999\nset Fi.1 m3D0 f:20000\n'),
                         ('+0x40 set', 'set Player m5AC 1\n'), ('+0x5AC 2', 'set Player m5AC 2\n'),
                         ('no points', 'set Pts count 0\n'), ('points negative', 'set Pts count FFFFFFFF\n'), ('no +0x0C', 'set BB80c mC 0\n'),
                         ('+0x0C at 0', 'set BB80cc m4 0\n'), ('+0x0C high', 'set BB80cc m4 7FFFFFFF\n'),
                         ('+0x0C negative', 'set BB80cc m4 FFFFFFFF\n'),
                         ('+0x40 set, +0x0C at 1', 'set Player m5AC 1\nset BB80cc m4 1\n'),
                         ('+0x40 set, +0x0C at 2', 'set Player m5AC 1\nset BB80cc m4 2\n'),
                         ('the slit image fading in', 'slitcall S change 1\n'),
                         ('the slit image active', 'slitcall S change 2\n'),
                         ('the axis NaN', 'set G5F4 m58 f:nan\n'), ('the axis tilted', 'set G5F4 m54 f:0.6\nset G5F4 m58 f:0.8\n')):
        sm.run_case(c, '61, %s' % label, into('61', fissures() + setup) + 'dump\n')
    for label, types in (('the first not of the type', '0 1'), ('an empty slot', '1')):
        setup = 'set FL.0 p 0\n' if label == 'an empty slot' else ''
        sm.run_case(c, '61, %s' % label, into('61', fissures(types) + setup) + 'dump\n')
    fault_case(c, '61, no fissure', into('61', FISSURE + 'ret call5841A8 @Snd\n') + 'dump\n', 0x003A6A10)
    fault_case(c, '61, none of the type', into('61', fissures('0 0')) + 'dump\n', 0x003A6A10)
    # one exactly 9999.9 away (Link at x 1.5: 1.5 + 9999.9 is a float, so the distance is 9999.9's own bits): not nearer
    fault_case(c, '61, a fissure exactly 9999.9 away', into('61', fissures('1 0') + 'set Fi.0 m3D0 461C459A\n'
                                                           'set Fi.0 m3D4 f:-0.5\nset Fi.0 m3D8 f:2.25\n') + 'dump\n',
               0x003A6A10)
    sm.run_case(c, '61, a fissure just inside 9999.9', into('61', fissures('1 0') + 'set Fi.0 m3D0 461C4599\n'
                                                           'set Fi.0 m3D4 f:-0.5\nset Fi.0 m3D8 f:2.25\n') + 'dump\n')
    sm.run_case(c, '61 from 0x58, fields set', into('58', fissures()) + 'set Buf k14mBB 1\nrequest M 61\nchange M\ndump\n')
    # the frame
    for f in ('0', '1', '1D', '1E', '45', '46', '4A', '4B', '57', '58', '5A', '5B', '5E', '5F', '60', '7D', '7E', '3E8'):
        sm.run_case(c, '61, frame %s' % f, frame('61', '', fissures(), frames=f))
        sm.run_case(c, '61, +0x40 set, frame %s' % f, frame('61', '', fissures() + 'set Player m5AC 1\n', frames=f))
    for label, setup in (('busy', 'ret call540304 1\n'), ('0x0058843C', 'ret call58843C 1\n'),
                         ('+0xC0', 'set M mC0 1\n'), ('+0xC0 negative', 'set M mC0 80\n'),
                         ('+0xC0, 0x0058843C', 'set M mC0 1\nret call58843C 1\n')):
        sm.run_case(c, '61, frame 4B, %s' % label, frame('61', setup, fissures(), frames='4B'))
    for st in ('0', '1', '2', '3'):
        for label, setup in (('the part says no', ''), ('the part says yes', 'ret call2FD11C 1\n'),
                             ('yes, stick pushed', 'ret call2FD11C 1\nset Stick m118 3F000000\n')):
            sm.run_case(c, '61, past 0x7D, the slit image in %s, %s' % (st, label),
                        frame('61', 'slitcall S change %s\n' % st + setup, fissures(), frames='7E'))
    sm.run_case(c, '61, no part', NOPART + fissures() + 'request M 61\nchange M\nset M frames 7E\nslitcall S change 0\n'
                'ret call2FD11C 1\nframe M 61 0\ndump\n')
    # the first emitter's +0x110 and +0x128: held to -1..1 (by their bits), moved and wrapped at 5
    for a, b in (('0', '0'), ('1', '-1'), ('1.0000001', '-1.0000001'), ('-2', '3'), ('nan', '-nan'), ('inf', '-inf'),
                 ('5', '-5'), ('0.0001', '-0.0001')):
        for st in ('0', '2'):
            sm.run_case(c, '61, emitter %s %s, slit image %s' % (a, b, st),
                        frame('61', 'set Em.0 m110 f:%s\nset Em.0 m128 f:%s\nslitcall S change %s\n' % (a, b, st),
                              fissures(), frames='3'))
    # the slit image's frames written in a log: in both its parts, in one, and in neither
    for a, b in (('1', '1'), ('1', '0'), ('0', '1'), ('0', '0')):
        sm.run_case(c, '61, the slit image logged %s %s' % (a, b), frame(
            '61', 'block LL StateLogLine 4\nblock LA StateLogA\nblock LB StateLogB\nblock LG StateLog\n'
            'set LA lines @LL\nset LB lines @LL.2\nset LG a @LA\nset LG b @LB\nset LG onA %s\nset LG onB %s\n'
            'set S timeline @LG\n' % (a, b), fissures(), frames='3'))
    sm.run_case(c, '61, several frames', into('61', fissures()) + ''.join(
        'set M frames %X\nframe M 61 0\ndump\n' % f for f in (0x1E, 0x1F, 0x46, 0x4B, 0x58, 0x5B, 0x5F, 0x60, 0x7E)))
    sm.run_case(c, '61, frame 5F, the record remade', frame('61', 'ret remade 04030201\n', fissures() + 'set Player m5AC 7\n',
                                                             frames='5F'))
    sm.run_case(c, '61, frame 46, +0x2C1E all set', frame('61', 'set B960 m2C1E FF\n', fissures(), frames='46'))
    sm.run_case(c, '61, frame 7D, asleep, the part says yes',
                frame('61', 'slitcall S change 0\nret call2FD11C 1\n', fissures(), frames='7D'))
    sm.run_case(c, '61, frame 5F with the axes NaN', frame('61', 'set G5F4 m3B4C f:nan\nset G5F4 m3B68 f:-0\n', fissures(),
                                                          frames='5F'))


@test('link_stage_fissure_out', sources=SRC)
def stage_fissure_out(c):
    """0x003A5EA4 and 0x003A7A14 for UraOmoteOut (0x62), with 0x0016CEA0, 0x0013346C, 0x002D48B4, 0x002D4A7C,
    0x002D4AA8, 0x00296090 and 0x004EAA8C. The enter: the request's actor (+0x04), the Player's +0x5C0 kept, the flag
    0x161 (0x00584B94) and SlitChangeFirst loaded for an actor of kind 5 with +0x32 10 (each differing; no animations),
    the slit image started at the +0x5F4's +0x3B40 along its axes, the +0x40 byte to 0x007128A8 and 0x004102BC. The
    frame: the slit image stepped and placed until frame 10 or 45 (the actor's kind and room kind 5 to 8), the flag
    0x3C4 at 0x14, the filter at 0x14, Active's [0x0070B960]; the animation from 0x78 (looping or not, forward and
    backward, its ends; 0x0013346C's frame held or wrapped, NaN), the matrix taken into the fissure's frame, and at its
    end the part asked, the flag 0x161 and the sound by the room's kind; without one, Active past 0xB4; +0xB8, +0xB9."""
    sm.run_case(c, '62', fissure_out() + 'dump\n')
    for label, actor in (('kind 5, +0x32 9', 'set Fi.0 m2E 5\nset Fi.0 m32 9\n'), ('kind 4', 'set Fi.0 m2E 4\nset Fi.0 m32 A\n'),
                         ('kind 105 (its low byte 5)', SLITANIM + 'ret call504D48 @SAs\nset Fi.0 m2E 105\n'), ('kind 5, +0x32 10A', 'set Fi.0 m2E 5\nset Fi.0 m32 10A\n')):
        sm.run_case(c, '62, %s' % label, fissure_out(actor=actor) + 'dump\n')
    sm.run_case(c, '62, flag set', fissure_out('ret call584B94 1\n', LOAD) + 'dump\n')
    fault_case(c, '62, no SlitChangeFirst', fissure_out(actor=LOAD) + 'dump\n', 0x003A7048)
    fault_case(c, '62, no animations', fissure_out(SLITANIM + 'set SAs count 0\nret call504D48 @SAs\n') + 'dump\n', 0x003A706C)
    for label, setup in (('one animation', SLITANIM + 'ret call504D48 @SAs\n'),
                         ('two animations', SLITANIM + 'set SAs count 2\nret call504D48 @SAs\n'),
                         ('+0x40 set', SLITANIM + 'ret call504D48 @SAs\nset Player m5AC 1\n'),
                         ('+0x40 FF', SLITANIM + 'ret call504D48 @SAs\nset Player m5AC FF\n'),
                         ('+0x5C0', SLITANIM + 'ret call504D48 @SAs\nset Player m5C0 12345678\n'),
                         ('slit image active', SLITANIM + 'ret call504D48 @SAs\nslitcall S change 2\n'),
                         ('slit image fading in', SLITANIM + 'ret call504D48 @SAs\nslitcall S change 1\n')):
        sm.run_case(c, '62, %s' % label, fissure_out(setup) + 'dump\nbyte7128A8\n')
    sm.run_case(c, '62 after 61, fields set', into('61', fissures()) + SLITANIM +
                'ret call504D48 @SAs\nset Buf k14mB8 1\nset Buf k14mB9 1\nset Buf k14mB4 1\nset Buf k14mB0 3\n'
                'set Buf k14mA8 f:2\nrequest M 62 0 @Fi.0\nchange M\n'
                # the action's copy of the request: the 3DS holds the actor in its word at +0x04, ours in a field (FIX (A))
                'set Buf p1 0\ndump\n')
    # the frame, with no animation
    for f in ('0', '4', '5', '6', 'A', 'B', '13', '14', '15', '16', '2D', '2E', '77', '78', 'B4', 'B5', '3E8'):
        sm.run_case(c, '62, frame %s' % f, frame('62', '', fissures() + 'set Fi.0 m2E 4\n', params='0 @Fi.0', frames=f))
    for kind in ('4', '5', '6', '7', '8', '9'):
        for f in ('A', 'B', '2D'):
            sm.run_case(c, '62, room %s, frame %s' % (kind, f),
                        frame('62', '', fissures() + 'set Fi.0 m2E %s\nset Fi.0 m30 %s\n' % ('5', kind), params='0 @Fi.0',
                              frames=f))
    sm.run_case(c, '62, room 5 of kind 105, frame B', frame('62', '', fissures() + 'set Fi.0 m2E 105\nset Fi.0 m30 105\n',
                                                          params='0 @Fi.0', frames='B'))
    sm.run_case(c, '62, frame 14, +0x40 set, +0x0C at 2', frame('62', '', fissures() + 'set Fi.0 m2E 4\nset Player m5AC 1\n'
                                                               'set BB80cc m4 2\n', params='0 @Fi.0', frames='14'))
    sm.run_case(c, '62, frame 14, no +0x0C', frame('62', '', fissures() + 'set Fi.0 m2E 4\nset BB80c mC 0\n',
                                                  params='0 @Fi.0', frames='14'))
    for f in ('5', 'B4'):
        sm.run_case(c, '62, slit image active, frame %s' % f,
                    frame('62', 'slitcall S change 2\nret call2FD11C 1\n', fissures() + 'set Fi.0 m2E 4\n', params='0 @Fi.0',
                          frames=f))
    for st in ('0', '1', '2', '3'):
        sm.run_case(c, '62, slit image %s, frame B5' % st,
                    frame('62', 'slitcall S change %s\nret call2FD11C 1\n' % st, fissures() + 'set Fi.0 m2E 4\n',
                          params='0 @Fi.0', frames='B5'))
    for label, setup in (('+0xB8', 'set Buf k14mB8 1\n'), ('+0xB9', 'set Buf k14mB9 1\n'), ('the part says no', ''),
                         ('no part', None)):
        for kind in ('0', '1', '2', '16', '17', 'FF'):
            if setup is None:
                if kind != '0':
                    continue
                text = NOPART + fissures() + 'set Fi.0 m2E 4\nrequest M 62 0 @Fi.0\nchange M\nslitcall S change 2\n' \
                    'set M frames B5\nret call2FD11C 1\nframe M 62 0\ndump\n'
            else:
                text = frame('62', 'slitcall S change 2\n' + setup + room(kind), fissures() + 'set Fi.0 m2E 4\n',
                             params='0 @Fi.0', frames='B5')
            sm.run_case(c, '62, slit image active past B4, %s, room %s' % (label, kind), text)
    for kind in ('0', '1', '2', '4', '9', 'A', 'B', 'C', 'D', '12', '16', '17', '80', 'FF'):
        sm.run_case(c, '62, the end, room %s' % kind,
                    frame('62', 'slitcall S change 2\nret call2FD11C 1\n' + room(kind), fissures() + 'set Fi.0 m2E 4\n',
                          params='0 @Fi.0', frames='B5'))
    # the animation
    anim = SLITANIM + 'ret call504D48 @SAs\n'
    for f in ('77', '78', '79'):
        sm.run_case(c, '62, animation, frame %s' % f, fissure_out(anim) + SAMPLE + 'set M frames %s\nframe M 62 0\ndump\n' % f)
    for label, setup in (('at 38', 'set Buf k14mA0 f:38\n'), ('at 39', 'set Buf k14mA0 f:39\n'), ('at 39.5', 'set Buf k14mA0 f:39.5\n'),
                         ('at 40', 'set Buf k14mA0 f:40\n'), ('past', 'set Buf k14mA0 f:41\n'),
                         ('backward at 1', 'set Buf k14mA0 f:1\nset Buf k14mA8 f:-1\n'),
                         ('backward at 0.5', 'set Buf k14mA0 f:0.5\nset Buf k14mA8 f:-1\n'),
                         ('backward at 0', 'set Buf k14mA0 f:0\nset Buf k14mA8 f:-1\n'),
                         ('backward at 2', 'set Buf k14mA0 f:2\nset Buf k14mA8 f:-1\n'),
                         ('speed 0', 'set Buf k14mA8 f:0\n'), ('speed 0 at 40', 'set Buf k14mA0 f:40\nset Buf k14mA8 f:0\n'),
                         ('speed NaN', 'set Buf k14mA8 f:nan\n'), ('frame NaN', 'set Buf k14mA0 f:nan\n'),
                         ('loops at 39.5', 'set Buf k14mB4 1\nset Buf k14mA0 f:39.5\n'),
                         ('loops at 39', 'set Buf k14mB4 1\nset Buf k14mA0 f:39\n'),
                         ('loops backward at 0.5', 'set Buf k14mB4 1\nset Buf k14mA0 f:0.5\nset Buf k14mA8 f:-1\n'),
                         ('loops backward at 1', 'set Buf k14mB4 1\nset Buf k14mA0 f:1\nset Buf k14mA8 f:-1\n'),
                         ('loops, NaN', 'set Buf k14mB4 1\nset Buf k14mA0 f:nan\n'),
                         ('loops, a looping sample', 'set Buf k14mB4 1\nset SAD m4 1\nset Buf k14mA0 f:-50\nset Buf k14mA8 f:-1\n'),
                         ('a looping sample past', 'set SAD m4 1\nset Buf k14mA0 f:85\n'),
                         ('loops past twice', 'set Buf k14mB4 1\nset Buf k14mA0 f:85\n'),
                         ('loops past twice, a sample with bits 0 and 1', 'set SAD m4 3\nset Buf k14mB4 1\nset Buf k14mA0 f:85\n'),
                         ('at -0, speed -0', 'set Buf k14mA0 f:-0\nset Buf k14mA8 f:-0\n'),
                         ('loops below by more than a length', 'set Buf k14mB4 1\nset Buf k14mA0 f:-50\nset Buf k14mA8 f:-1\n'),
                         ('a looping sample below', 'set SAD m4 3\nset Buf k14mB4 1\nset Buf k14mA0 f:-0.5\nset Buf k14mA8 f:-1\n'),
                         ('a looping sample at -40', 'set SAD m4 1\nset Buf k14mB4 1\nset Buf k14mA0 f:-39\nset Buf k14mA8 f:-1\n'),
                         ('a looping sample, NaN', 'set SAD m4 1\nset Buf k14mB4 1\nset Buf k14mA0 f:nan\n'),
                         ('+0xB8', 'set Buf k14mB8 1\n'), ('+0xB9', 'set Buf k14mB9 1\n'),
                         ('the end, the part says yes', 'set Buf k14mA0 f:39.5\nret call2FD11C 1\n'),
                         ('the end, no part answer, then yes', 'set Buf k14mA0 f:39.5\n')):
        sm.run_case(c, '62, animation %s' % label,
                    fissure_out(anim) + setup + SAMPLE + 'set M frames 80\nframe M 62 0\ndump\n')
    sm.run_case(c, '62, animation, a turned sample', fissure_out(anim) + 'ret sample 3F800000 40000000 3F000000 '
                '3F000000 3F400000 BE800000 3F800000 BF400000 3F000000 3E800000 BF800000 3E800000 3F000000 3F400000 40400000\n'
                'set M frames 80\nframe M 62 0\ndump\n')
    sm.run_case(c, '62, animation, the axes', fissure_out(anim) + 'set G5F4 m3B40 f:1\nset G5F4 m3B44 f:2\n'
                'set G5F4 m3B48 f:3\n' + SAMPLE + 'set M frames 80\nframe M 62 0\ndump\n')
    sm.run_case(c, '62, animation, the axes not invertible', fissure_out(anim) + 'set G5F4 m3B58 f:0\nset G5F4 m3B5C f:0\n' +
                SAMPLE + 'set M frames 80\nframe M 62 0\ndump\n')
    sm.run_case(c, '62, animation, a sample NaN', fissure_out(anim) + 'ret sample 7FC00000 0 3F800000 3F800000\n'
                'set M frames 80\nframe M 62 0\ndump\n')
    sm.run_case(c, '62, animation played out', fissure_out(anim) + ''.join(
        SAMPLE + 'set M frames %X\nframe M 62 0\ndump\n' % (0x78 + i) for i in range(0, 44, 3)))
    sm.run_case(c, '62, animation, the end with the part', fissure_out(anim) + 'set Buf k14mA0 f:39.5\nret call2FD11C 1\n' +
                SAMPLE + 'set M frames 80\nframe M 62 0\ndump\n' + SAMPLE + 'set M frames 81\nframe M 62 0\ndump\n')
