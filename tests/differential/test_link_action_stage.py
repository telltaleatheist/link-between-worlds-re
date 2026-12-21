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
                'src/game/player/action_stage.cpp', 'src/game/player/state_action.h', 'src/game/common/game_tables.h',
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
set Act m484 77
'''

# The same with no part at the machine's +0x70 (its allocation failed).
NOPART = SWORLD.replace('@P70 @Mem.5', '0 @Mem.5')
assert NOPART != SWORLD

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
