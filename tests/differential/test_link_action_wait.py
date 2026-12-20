"""Kind 0 of Link's state actions (src/game/player/action_wait, docs/link.md, "Kind 0: standing, walking and jumping"):
its constructor (0x0034AF60), destructor (0x0034AFB4), enter handler (0x00347FE8), +0x18 (0x0034914C) and 0x005468EC,
run as the original's own code and as ours through the state machine's world (test_link_state_machine.py), with its
commands and this one:

    act18 NAME      the machine's action's vtable +0x18
    interact NAME   kind 0's action button, 0x00348558, on the machine's action

Each of states 0 to 10 is entered from Wait (the same kind: the action carries on) and from ShieldUp (kind 3: kind 0's
action built anew)."""
from check import test
import test_link_state_machine as sm

SRC = sm.SRC + ['tests/differential/test_link_action_wait.py', 'src/game/player/action_wait.h',
                'src/game/player/action_wait.cpp', 'src/game/player/state_action.h']

FROM_KIND_3 = 'request M 31\nchange M\n'


def enter(setup, state, params=''):
    return sm.WORLD + setup + '\nrequest M %s %s\nchange M\ndump\n' % (state, params)


@test('link_wait_enter', sources=SRC)
def wait_enter(c):
    """0x00347FE8 for each of states 0 to 10, from Wait and from kind 3: Wait's animation check (+0x50 0x4F, 0x50 or
    neither), the hammer jumps' way and speed from what their asker writes (+0x00 a byte, +0x04 the way), the landings'
    +0x70 and +0x71 by the speed's y around -0.25 (NaN of either sign included), Landing's +0x01 and its two channels'
    frames, and 28C8EC for 8 to 10."""
    for frm, setup in (('Wait', ''), ('kind 3', FROM_KIND_3)):
        for s in range(11):
            sm.run_case(c, '%s from %s' % (s, frm), enter(setup, '%X' % s, '1 40000000 0 0 0 0 0 0'))
        sm.run_case(c, 'Wait on 4F from %s' % frm, enter(setup + 'set Mdl m50 4F\n', '0'))
        sm.run_case(c, 'Wait on 50 from %s' % frm, enter(setup + 'set Mdl m50 50\n', '0'))
        sm.run_case(c, 'Wait on 51 from %s' % frm, enter(setup + 'set Mdl m50 51\n', '0'))
        sm.run_case(c, 'Wait on -1 from %s' % frm, enter(setup + 'set Mdl m50 FFFF\n', '0'))
        sm.run_case(c, 'HammerJumpBig, +0 clear, from %s' % frm, enter(setup, '5', '0 C0000000'))
        sm.run_case(c, 'HammerJumpBig, +0 80, from %s' % frm, enter(setup, '5', '80 12345678'))
        sm.run_case(c, 'HammerJump, from %s' % frm, enter(setup, '4', '0 FFFFFFFF'))
        sm.run_case(c, 'Landing, +1 set, from %s' % frm,
                    enter(setup + 'ret animFrame 40A00000 40C00000\n', '7', '100'))
        sm.run_case(c, 'Landing, +1 clear, +0 set, from %s' % frm, enter(setup, '7', 'FF'))
    for y in ['f:-0.3', 'BE800000', 'BE800001', 'f:-0.2', 'f:0.5', 'f:-nan', 'f:nan', 'FFFFFFFF', '80000000']:
        sm.run_case(c, 'HammerJumpBigLanding, y %s' % y, enter('set Player m3E0 %s\n' % y, '6'))
        sm.run_case(c, 'Landing, y %s' % y, enter('set Player m3E0 %s\n' % y, '7'))


@test('link_wait_jump', sources=SRC)
def wait_jump(c):
    """0x00347FE8 for Jump and KokkoJump: the way turned to its nearest eighth (each eighth's edges), 0x005468EC's
    three ways by eighth with its answers (0x005465D0's), the speed by eighth, the 1.2 for an answer of 6, an actor of
    kind 0x11 (0x005841A8 not at the end), the height kept at +0x88, the way read again after 0x005465D0 changes it,
    and the Player's +0x604 +0x52B set then cleared when Link leaves for another kind."""
    ways = ['0', 'FFFFFFF', '10000000', '2FFFFFFF', '30000000', '6FFFFFFF', '70000000', '8FFFFFFF', '90000000',
            'AFFFFFFF', 'B0000000', 'EFFFFFFF', 'F0000000', 'FFFFFFFF', '12345678', '9ABCDEF0']
    for way in ways:
        for answers in ['0 0 0', '0 1 0', '1 0 0', '0 1 1', '0 0 1']:
            setup = 'set Buf m80 %s\nset Player m3D4 f:2.5\nret call5465D0 %s\n' % (way, answers)
            sm.run_case(c, 'Jump %s, %s' % (way, answers), enter(setup, '2'))
    for setup in ['set Game m3DBC8 @Snd\nret call5841A8 @Snd\n', 'set Game m3DBC0 @Mdl\nret call5841A8 @Gnd\n',
                  'ret call5841A8 @Gnd\nret call5465D0 0 1\n']:
        sm.run_case(c, 'Jump, an actor (%s)' % setup.splitlines()[-1], enter(setup, '2'))
    for turn in ['20000000', '80000000', 'E0000001']:
        sm.run_case(c, 'Jump, way changed to %s' % turn, enter('ret leapTurn %s\n' % turn, '2'))
    sm.run_case(c, 'KokkoJump from kind 3', enter('set Player m3E8 A0000000\n' + FROM_KIND_3, '3'))
    sm.run_case(c, 'Jump, then kind 3', enter('', '2') + 'request M 31\nchange M\ndump\n')


@test('link_wait_act18', sources=SRC)
def wait_act18(c):
    """0x0034914C: nothing with +0x74 clear; with it set, 0x0029218C on the machine with +0x78 and +0x7C, then +0x74,
    +0x78 (-1) and +0x7C cleared."""
    sm.run_case(c, 'clear', sm.WORLD + 'set Buf m78 5\nset Buf m7C 6\nact18 M\ndump\n')
    sm.run_case(c, 'set', sm.WORLD + 'set Buf m74 1\nset Buf m78 5\nset Buf m7C 6\nact18 M\ndump\n')
    sm.run_case(c, 'set, -1', sm.WORLD + 'set Buf m74 80\nact18 M\ndump\n')


# Kind 0's frame (0x00349214), run with `frame M STATE FLAG` on the machine's action: the items as 0x001DDAF0 answers
# them (the block It, one per item number), the Player's +0x5F8, the room (3 unless a case changes it), [0x007142C8],
# [0x0070BB18] and the type object at 0x00725B28 already made.
FWORLD = sm.WORLD + '''block It Item 23
block F8 Raw
set Player m5F8 @F8
block Room Room
set Room m18 3
global 709DF8 @Room
block O42C8 Raw
global 7142C8 @O42C8
block BB18 Obj70BB18
global 70BB18 @BB18
global 725B24 1
block Act Actor
'''
ITEM_ORDER = [0, 2, 8, 7, 9, 3, 4, 6, 10, 11, 12, 13, 14, 16, 17, 5, 0x12, 0x13, 0x14, 0x15, 0x16]
FULL = 'set Player m5B0 3F800000\n'


def items(*have):   # 0x001DDAF0's answers, in the frame's order, for the item numbers the Player has
    return 'ret item %s\n' % ' '.join('@It.%d' % n if n in have else '0' for n in ITEM_ORDER)


def frame(setup, state='0', flag='0'):
    return FWORLD + setup + '\nframe M %s %s\ndump\n' % (state, flag)


@test('link_wait_frame_early', sources=SRC)
def wait_frame_early(c):
    """0x00349214's start: the items and buttons only in states 0, 1, 9 and 10, with the flag clear, 0x0052E8A0
    clear, and the machine not in 4 or 5; with +0x7C and 0x0054C9F0, the two checks of 0x0054D108 and 0x0054D11C
    against the Player's +0x6B1 and +0x6A5 (signed), "no" when neither; 0x00348558's answer; 0x002D55E8's; +0x58 from
    +0x5C with the Player's +0x620 set."""
    for s in ['0', '1', '9', 'A', 'B', 'FFFF', '8000']:
        sm.run_case(c, 'state %s' % s, frame('', s))
    sm.run_case(c, 'the flag', frame('', '0', '1'))
    sm.run_case(c, '0x0052E8A0', frame('ret call52E8A0 1', '1'))
    for cur in ['4', '5', '6']:
        sm.run_case(c, 'machine in %s' % cur, frame(sm.go(cur)))
    for setup in ['set M m7C 1', 'set M m7C 1\nret in54C9F0 1',
                  'set M m7C 1\nret in54C9F0 1\nret in54D108 1\nset Player m6B1 FF',
                  'set M m7C 1\nret in54C9F0 1\nret in54D108 1\nset Player m6B1 0',
                  'set M m7C 1\nret in54C9F0 1\nret in54D11C 1\nset Player m6A5 80',
                  'set M m7C 1\nret in54C9F0 1\nret in54D11C 1\nset Player m6A5 7F',
                  'set M m7C 1\nret in54C9F0 1\nret in54D108 1\nret in54D11C 1\nset Player m6B1 FF\nset Player m6A5 FF']:
        sm.run_case(c, setup.replace('\n', ', '), frame(setup, '9'))
    sm.run_case(c, '0x00348558 answers', frame('set Input m340 1\nret call552FC0 1\n' + FULL))
    sm.run_case(c, '0x002D55E8 answers', frame('ret call2D55E8 1'))
    sm.run_case(c, '+0x620, +0x58', frame('set Player m620 1\nset Buf m58 5\nset Buf m5C 9\nret call2D5A38 1'))


@test('link_wait_frame_items', sources=SRC)
def wait_frame_items(c):
    """0x00349214's items: each one's +0x07 set or its "no" kept by the Player's +0x5B0 (1.0 as a word, read for each),
    0x00552FC0 and the check of the Player's +0x5F8 for 2, 8, 7, 9 and 3 (3 also by 0x001DD3A0), the checks alone for
    4, 11, 6 and 10, item 5 the other way round, 16 by 0x0052E2B8; the five bottles by what they hold (0x00537C14) and
    the room; nothing with the Player's +0x620 set. The "no"s show on the buttons (test_link_wait_frame_buttons)."""
    every = items(*range(0x17))
    sm.run_case(c, 'none', frame(FULL))
    sm.run_case(c, 'all, +0x5B0 1.0', frame(every + FULL))
    sm.run_case(c, 'all, +0x5B0 0', frame(every))
    sm.run_case(c, 'all, +0x5B0 0, 0x00552FC0', frame(every + 'ret call552FC0 1 1 1 1 1'))
    sm.run_case(c, 'all, +0x5B0 1.0, every check', frame(every + FULL + 'ret call552FC0 1 1 1 1 1\n' + ''.join(
        'ret chk%X 1\n' % a for a in (0x5462AC, 0x54634C, 0x5463AC, 0x54638C, 0x5463EC, 0x54630C, 0x5463CC,
                                      0x5462CC, 0x54632C)) + 'ret call52E2B8 1'))
    sm.run_case(c, 'item 3, 0x001DD3A0', frame(items(3) + FULL + 'ret call552FC0 1\nret chk5463EC 1\nret call1DD3A0 1'))
    sm.run_case(c, 'item 5, not 1.0, check', frame(items(5) + 'ret chk54640C 1'))
    sm.run_case(c, 'all, +0x620', frame(every + FULL + 'set Player m620 1'))
    for room in ['3', '7', '25']:
        for k in ['0', '1', 'B', 'C', 'D', 'E', 'F']:
            for gate in ['0', '1']:
                sm.run_case(c, 'bottles, room %s, holding %s, 0x00552FC0 %s' % (room, k, gate), frame(
                    items(0x12, 0x14, 0x16) + FULL + 'set Room m18 %s\nret call537C14 %s %s %s\nret call552FC0 %s %s %s'
                    % (room, k, k, k, gate, gate, gate)))


# Each item button (the +0x5FC part's check), the item it uses, the state it asks for, and whether its "no" also
# tells [0x007142C8] (0x00519D38); the item's "no" comes from its check failing.
BUTTONS = [(0x54CD04, 2, 0x5462AC, False), (0x54CD30, 8, 0x54634C, True), (0x54CC78, 7, 0x5463AC, True),
           (0x54CC00, 9, 0x54638C, True), (0x54CE94, 3, 0x5463EC, True), (0x54CA88, 4, 0x54630C, False),
           (0x54CB88, 6, 0x5462CC, True), (0x54CCA4, 10, 0x54632C, True), (0x54CE38, 11, 0x5463CC, True)]


@test('link_wait_frame_buttons', sources=SRC)
def wait_frame_buttons(c):
    """0x00349214's buttons: 0x0054C984 (state 0x44, or "no" with the Player's +0x620), item 0 by 0x005466E8 (its
    state and way, +0xC9 cleared), 0x0054CA0C and 0x0054C9CC (state 0x31 by the machine's checks), each item's button
    with its item usable, not usable, or "no"; 0x55 (SandRodDestroy) never asked for; the glasses (+0xC0); the five
    bottles by what they hold; and a request that answers nothing."""
    sm.run_case(c, '0x0054C984', frame('ret in54C984 1\nset Player m4B4 1' + '\n' + FULL))
    sm.run_case(c, '0x0054C984, +0x620', frame('ret in54C984 1\nset Player m4B4 1\nset Player m620 1\n' + FULL))
    sm.run_case(c, '0x0054C984, +0x7C', frame('ret in54C984 1\nset Player m4B4 1\nset M m7C 1\n' + FULL))
    sm.run_case(c, '0x0054C984, not 1.0', frame('ret in54C984 1\nset Player m4B4 1'))
    sm.run_case(c, '0x0054C984, +0x4B4 clear', frame('ret in54C984 1\n' + FULL))
    sm.run_case(c, '0x0054C984, 0x44 not asked', frame('ret in54C984 1\nset Player m4B4 1\nset Buf request 3\n' + FULL)
                .replace('frame M', 'request M FFFFFFFE\nframe M'))
    for to in ['0', '2D', 'FFFFFFFE']:
        sm.run_case(c, 'item 0, 0x005466E8 %s' % to, frame(items(0) + FULL + 'set M mC9 1\nret call5466E8 %s\nret turn 4000' % to))
    sm.run_case(c, '0x0054CA0C', frame('ret in54CA0C 1\nset Player m438 1'))
    sm.run_case(c, '0x0054CA0C, +0x438 clear', frame('ret in54CA0C 1\nret in54C9CC 1'))
    for r in ['0', '1']:
        sm.run_case(c, '0x0054CA0C, +0x620, no %s' % r,
                    frame('ret in54CA0C 1\nset Player m438 1\nset Player m620 1\nret call587F74 %s' % r))
    for checks in ['0', '3', '2\nret call54000C 1', '2\nret call53F958 1', '2\nret call54000C 1\nret call552FC0 1']:
        sm.run_case(c, '0x0054C9CC, %s' % checks.replace('\n', ', '), frame('ret in54C9CC 1\nret call53F5E0 ' + checks))
    for button, item, check, tell in BUTTONS:
        press = 'ret in%X 1\n' % button
        sm.run_case(c, '%X, usable' % button, frame(press + items(item) + 'set It.%d m7 1\nset Player m620 1' % item))
        sm.run_case(c, '%X, not usable' % button, frame(press + items(item) + 'set Player m620 1'))
        sm.run_case(c, '%X, no item' % button, frame(press + 'set Player m620 1'))
        sm.run_case(c, '%X, no' % button, frame(press + items(item) + FULL + 'ret call552FC0 1 1 1 1 1'))
    sm.run_case(c, '54CC78, an actor', frame('ret in54CC78 1\n' + items(7) + 'set It.7 m7 1\nset Player m620 1\n'
                                              'set Player m624 3\nret actorById @Act\nret actorType0 1'))
    sm.run_case(c, '54CC78, another actor', frame('ret in54CC78 1\n' + items(7) + 'set It.7 m7 1\nset Player m620 1\n'
                                                   'set Player m624 3\nret actorById @Act\nret actorType0 0'))
    sm.run_case(c, '54CD04, 0xA4 not asked', frame('ret in54CD04 1\n' + items(2) + 'set It.2 m7 1\nset Player m620 1')
                .replace('frame M', 'request M FFFFFFFE\nframe M'))
    for button, item in [(0x54CF70, 5), (0x54CFC8, 12), (0x54CF9C, 13), (0x54D020, 14), (0x54CB5C, 16), (0x54CD5C, 17)]:
        press = 'ret in%X 1\n' % button
        sm.run_case(c, '%X, usable' % button, frame(press + items(item) + 'set It.%d m7 1\nset Player m620 1' % item))
        sm.run_case(c, '%X, not usable' % button, frame(press + items(item) + 'set Player m620 1'))
        sm.run_case(c, '%X, no item' % button, frame(press + 'set Player m620 1'))
    sm.run_case(c, '54CF70, no', frame('ret in54CF70 1\n' + items(5) + FULL))
    sm.run_case(c, '54CB5C, no', frame('ret in54CB5C 1\n' + items(16) + FULL))
    for glasses in ['1', '80']:
        sm.run_case(c, 'glasses %s, 1.0' % glasses, frame('ret in54D020 1\nset M mC0 %s\n' % glasses + items(14) + FULL))
        sm.run_case(c, 'glasses %s, not 1.0' % glasses, frame('ret in54D020 1\nset M mC0 %s\n' % glasses + items(14)))
    for k in range(16):
        for room in ['3', '7']:
            sm.run_case(c, 'bottle holding %X, room %s' % (k, room), frame(
                'ret in54CCD0 0 1\n' + items(0x13) + 'set It.19 m7 1\nset Player m620 1\nset Room m18 %s\n'
                'ret call537C14 %X' % (room, k)))
    sm.run_case(c, 'bottle holding 0, 0x9E not asked', frame(
        'ret in54CCD0 1 1\n' + items(0x12, 0x13) + 'set It.18 m7 1\nset It.19 m7 1\nset Player m620 1\n'
        'ret call537C14 0 5').replace('frame M', 'request M FFFFFFFE\nframe M'))
    sm.run_case(c, 'bottle holding 5, 0x9F not asked', frame(
        'ret in54CCD0 1 1\n' + items(0x12, 0x13) + 'set It.18 m7 1\nset It.19 m7 1\nset Player m620 1\n'
        'ret call537C14 5 5').replace('frame M', 'request M FFFFFFFE\nframe M'))
    sm.run_case(c, 'bottle, no', frame('ret in54CCD0 1\n' + items(0x12) + FULL + 'ret call537C14 0'))
    sm.run_case(c, 'bottle, not usable', frame('ret in54CCD0 1\n' + items(0x12) + 'set Player m620 1'))
    sm.run_case(c, 'bottle, none', frame('ret in54CCD0 1\nset Player m620 1'))


def state(s, setup='', flag='0'):   # the machine put in state s first, then its frame
    return frame('request M %s\nchange M\n' % s + setup, s, flag)


@test('link_wait_frame_states', sources=SRC)
def wait_frame_states(c):
    """0x00349214's step for each of states 0 to 10: the turn (0x0051D2CC) to the nearest eighth, toward +0x80 or
    +0x58, or to the stick's way; the jump (0x00349190, by the actor at the Player's +0x620 and 0x00588BE4); walking
    (0x002D5ADC, by the Player's +0x5B0, the Player's +0x604, 0x002900EC's speed and +0x60, the +0x5FC part's +0x28
    sign); Move's walk flag; the ice's slide (0.07); the jumps' +0xFC by height, KokkoJump's push and fall; the
    landings by 0x0053EE30 and +0x70; Flutter's frames, height and sounds; and the end's 0x003408A4."""
    f12 = 'set Player m3D4 f:2\nset Buf m88 f:1\n'
    STILL = 'set Sword m24 0\n'   # the stick at rest (the world's is 0.5)
    runs = [
        ('Wait', '0', ''),
        ('Wait, a jump', '0', 'ret call1DCD60 1'),
        ('Wait, a jump, KokkoJump 71', '0', 'ret call1DCD60 1\nset Player m620 2\nret actorById @Act\nret call588BE4 71'),
        ('Wait, a jump, KokkoJump 72', '0', 'ret call1DCD60 1\nset Player m620 2\nret actorById @Act\nret call588BE4 72'),
        ('Wait, a jump, kind 70', '0', 'ret call1DCD60 1\nset Player m620 2\nret actorById @Act\nret call588BE4 70'),
        ('Wait, a jump, no actor', '0', 'ret call1DCD60 1\nset Player m620 2'),
        ('Wait, 0x002D5A38', '0', 'ret call2D5A38 1\nset Sword m24 f:1'),
        ('Wait, moving', '0', 'set Sword m24 f:1'),
        ('Wait, moving, +0xCF', '0', 'set Sword m24 f:1\nset M mCF 1'),
        ('Wait, NaN', '0', 'set Sword m24 f:nan'),
        ('Wait, turned', '0', 'set Buf m5C 7FFFFFFF\nset Player m3E8 12345678'),
        ('Move, stopped', '1', 'set Sword m24 0'),
        ('Move, stopped, a jump', '1', 'set Sword m24 0\nret call1DCD60 1'),
        ('Move, stopped, 0x002D5A38', '1', 'set Sword m24 0\nret call2D5A38 1'),
        ('Move, stopped, ice', '1', 'set Sword m24 0\nset Gnd m328 2\nset Gnd m33C 9\nset Player m3DC f:0.07'),
        ('Move, stopped, ice, slow', '1', 'set Sword m24 0\nset Gnd m328 2\nset Gnd m33C 9\nset Player m3E4 f:0.0699'),
        ('Move, stopped, ice, NaN', '1', 'set Sword m24 0\nset Gnd m328 2\nset Gnd m33C 9\nset Player m3E0 f:nan'),
        ('Move, stopped, not ice', '1', 'set Sword m24 0\nset Gnd m328 2\nset Gnd m33C 8\nset Player m3DC f:1'),
        ('Move, a jump', '1', 'ret call1DCD60 1'),
        ('Move, 0x002D5A38', '1', 'ret call2D5A38 1'),
        ('Move, walking', '1', 'ret speed 3F000000'),
        ('Move, +0xC5', '1', 'set M mC5 1'),
        ('Move, +0x3C 0x13, 0x0053EDBC 0', '1', 'set Mdl m52 13'),
        ('Move, +0x3C 0x13, 0x0053EDBC 1', '1', 'set Mdl m52 13\nret call53EDBC 1'),
        ('Move, +0x50 0x13', '1', 'set Mdl m50 13'),
        ('Move, +0x5B0 1.0', '1', FULL + 'ret speed 3F000000\nret call54C998 40000000'),
        ('Move, +0x5B0 1.0, ice', '1', FULL + 'set Gnd m328 2\nset Gnd m33C 9\nret speed 3F000000\nret call54C998 40000000'),
        ('Move, +0x5B0 1.0, water', '1', FULL + 'set Gnd m328 2\nset Gnd m33C 8\nret speed 3F000000\nret call54C998 40000000'),
        ('Move, side +', '1', 'ret speed 3F000000\nset Sword m28 f:1'),
        ('Move, side -', '1', 'ret speed 3F000000\nset Sword m28 f:-1'),
        ('Move, side NaN', '1', 'ret speed 3F000000\nset Sword m28 f:nan'),
        ('Move, side 0', '1', 'ret speed 3F000000\nset Sword m28 0'),
        ('Move, speed 0', '1', 'set Sword m28 f:1'),
        ('Move, speed -', '1', 'ret speed BF000000\nset Sword m28 f:1'),
        ('Move, speed 0.0931', '1', 'ret speed 3DBEAB36\nset Buf m60 f:0.01'),
        ('Move, speed above 0.0931', '1', 'ret speed 3DBEAB37\nset Buf m60 f:0.01'),
        ('Move, +0x60 at the top', '1', 'ret speed 3F000000\nset Buf m60 f:0.0183'),
        ('Move, +0x60 NaN', '1', 'ret speed 3F000000\nset Buf m60 f:nan'),
        ('Jump', '2', ''),
        ('Jump, high', '2', f12),
        ('Jump, low', '2', 'set Player m3D4 f:-2'),
        ('Jump, +0x620', '2', f12 + 'set Player m620 1'),
        ('Jump, landed early', '2', 'ret call552FC0 1'),
        ('Jump, landed', '2', 'ret call552FC0 1\nset M frames 10'),
        ('KokkoJump', '3', f12 + 'set Sword m24 f:0.7\nret call54C998 20000000'),
        ('KokkoJump, falling', '3', 'set Player m3E0 f:-0.5'),
        ('KokkoJump, falling, late', '3', 'set Player m3E0 f:-0.5\nset M frames 3D'),
        ('KokkoJump, rising', '3', 'set Player m3E0 f:0.5'),
        ('KokkoJump, NaN', '3', 'set Player m3E0 f:nan'),
        ('KokkoJump, -0', '3', 'set Player m3E0 f:-0'),
        ('KokkoJump, landed', '3', 'ret call552FC0 1'),
        ('KokkoJump, let go', '3', 'set Input m340 1'),
        ('HammerJump', '4', 'set Buf m58 40000000'),
        ('HammerJump, landed early', '4', 'ret call552FC0 1\nset M frames 5'),
        ('HammerJump, landed', '4', 'ret call552FC0 1\nset M frames 6'),
        ('HammerJumpBig, landed', '5', 'ret call552FC0 1\nset M frames 6'),
        ('HammerJumpBigLanding', '6', 'set Player m3E0 f:-0.2'),
        ('HammerJumpBigLanding, on ground', '6', 'ret call552FC0 1'),
        ('HammerJumpBigLanding, ended', '6', 'ret call552FC0 1 1\nret animEnd 40400000'),
        ('HammerJumpBigLanding, ended, moving', '6', 'ret call552FC0 1 1\nret animEnd 40400000\nset Sword m24 f:1'),
        ('HammerJumpBigLanding, ended, done', '6', 'ret call552FC0 1 0\nret animEnd 40400000\nret call53EDBC 1\n' + STILL),
        ('HammerJumpBigLanding, ended, not done', '6', 'ret call552FC0 1 0\nret animEnd 40400000\n' + STILL),
        ('HammerJumpBigLanding, sound played', '6', 'ret call552FC0 1 1\nset Buf m70 1'),
        ('Landing', '7', 'set Player m3E0 f:-0.3'),
        ('Landing, on ground', '7', 'ret call552FC0 1'),
        ('Landing, on ground, named', '7', 'ret call552FC0 1\nset Player m344 5'),
        ('Landing, sound played', '7', 'ret call552FC0 1\nset Buf m70 1'),
        ('Landing, ended', '7', 'ret call552FC0 1\nret animEnd 40400000'),
        ('Landing, ended, NaN', '7', 'ret call552FC0 1\nret animEnd 7FC00000'),
        ('Landing, ended, -NaN', '7', 'ret call552FC0 1\nret animEnd FFC00000'),
        ('Landing, ended, moving', '7', 'ret call552FC0 1\nret animEnd 40400000\nset Sword m24 f:1'),
        ('Landing, ended, done', '7', 'ret call552FC0 1\nret animEnd 40400000\nret call53EDBC 1\n' + STILL),
        ('Landing, ended, not done', '7', 'ret call552FC0 1\nret animEnd 40400000\n' + STILL),
        ('Flutter, on ground', '8', 'ret call552FC0 1'),
        ('Flutter, frame 0', '8', f12),
        ('Flutter, frame 1', '8', f12 + 'set M frames 1'),
        ('Flutter, frame 5', '8', f12 + 'set M frames 5'),
        ('Flutter, frame 6', '8', f12 + 'set M frames 6\nset Player m3DC f:1\nset Player m3E4 f:-2'),
        ('Flutter, fallen', '8', 'set M frames 6\nset Buf m88 f:1\nset Player m3D4 f:0.7'),
        ('Flutter, fallen, NaN', '8', 'set M frames 6\nset Buf m88 f:nan'),
        ('DashStagger', '9', 'ret speed 3F000000'),
        ('DashStagger, ended', '9', 'ret call53EDBC 1\n' + STILL),
        ('DashStagger, ended, moving', '9', 'ret call53EDBC 1\nset Sword m24 f:1'),
        ('IceStagger, moving', 'A', 'set Sword m24 f:1'),
        ('IceStagger, off ice', 'A', STILL),
        ('IceStagger, not ice', 'A', STILL + 'set Gnd m328 2\nset Gnd m33C 8'),
        ('IceStagger, not ice, flags', 'A', STILL + 'set Gnd m328 FFFFFFFD\nset Gnd m33C 9'),
        ('IceStagger, sliding', 'A', STILL + 'set Gnd m328 2\nset Gnd m33C 9'),
        ('IceStagger, slid', 'A', STILL + 'set Gnd m328 2\nset Gnd m33C 9\nret call53EDBC 1'),
        ('IceStagger, slid, NaN', 'A', 'set Sword m24 f:nan\nset Gnd m328 2\nset Gnd m33C 9\nret call53EDBC 1'),
        ('the end, on ground', '0', 'ret call552FC0 0 1\nret call54C998 1234\nset Sword m24 f:0.25'),
        ('the end, the flag', '0', 'ret call552FC0 1'),
    ]
    for label, s, setup in runs:
        flag = '1' if label == 'the end, the flag' else '0'
        sm.run_case(c, label, state(s, setup, flag))


@test('link_wait_jump_sound', sources=SRC)
def wait_jump_sound(c):
    """0x004EAA98 from Jump's enter: nothing with the sound object's +0x58 clear; with it set, SE_PL_JUMP_COMMON on
    it, then SE_PL_JUMP made (0x00688F58) and played (0x004EBC10, 0x00150A84)."""
    sm.run_case(c, 'clear', enter('', '2'))
    sm.run_case(c, 'set', enter('block S58 Raw\nset Snd m58 @S58', '2'))


# Kind 0's action button (0x00348558), run with `interact M` (or within the frame): the actors 0x004A8F40 finds (the
# case's `ret hitCount`, `hitNode` and `hitId`) on the receiver at the Player's +0x608 with room for four, the world
# [0x00709D28], the Player's +0x5F4, and the type objects at 0x00726A64 and 0x00726954 already made.
IWORLD = FWORLD + '''block W Raw
global 709D28 @W
global 726A60 1
global 726950 1
block N HitNode 4
block Ptrs Ptr 4
set P608 m39C @Ptrs
set P608 m278 2468
block G5F4 P5F4
set Player m5F4 @G5F4
block Acts Actor 3
set Act m2CC 77
set N.0 m8 9
set N.1 m8 A
set M m28 33
set M m30 30
set M m34 34
set M m38 38
'''
CAN = FULL + 'ret call552FC0 1 1 1 1\n'   # what a kind of flags 0 needs: +0x5B0 1.0, 0x00552FC0 1, +0x620 clear
PRESS = 'set Input m340 1\n'


def act(setup):
    return IWORLD + setup + '\ninteract M\ndump\n'


def found(kind, actor='@Act', node='N.0', hid='5'):   # one actor found in front, offering `kind`
    return ('ret hitCount 1\nret hitNode @%s\nret hitId %s\nret actorById %s\nret actorType0 1\n'
            'ret actorAction %X\n' % (node, hid, actor, kind))


@test('link_wait_act_find', sources=SRC)
def wait_act_find(c):
    """0x00348558's search: 0x00361A20 (the old list let go to +0x3A0, 0x004A8F40 with the receiver's +0x374, +0x278
    and +0xD4 and 0x2000, 0x0048C258 when more than one); each actor by 0x0052FBA0 and its type (0x00726A64), its
    kind (vtable +0x4C, given the machine's +0x28) and 0x00553720; the line check (0x004A8030, mask 0x38, from half a
    unit above Link to half a unit ahead) for kinds 1, 4, 5, 0xC, 0x14 and 0xB in room 0x10; the machine's +0x3C,
    +0x20 and +0x24."""
    sm.run_case(c, 'none', act(''))
    sm.run_case(c, 'old list let go', act('set P608 m394 2\nset Ptrs.0 p @N.0\nset Ptrs.1 p @N.1\nset P608 m3A0 @N.3'))
    sm.run_case(c, 'no actor', act('ret hitCount 1\nret hitNode @N.0\nret hitId 5'))
    sm.run_case(c, 'not the type', act('ret hitCount 1\nret hitNode @N.0\nret hitId 5\nret actorById @Act\n'
                                       'ret actorType0 0'))
    for k in [0, 2, 3, 0x17, 0x1B]:
        sm.run_case(c, 'kind %X' % k, act(found(k) + CAN))
        sm.run_case(c, 'kind %X, cannot' % k, act(found(k) + FULL))
    for k in [1, 4, 5, 0xC, 0x14]:
        for hit in ['0', '1']:
            sm.run_case(c, 'kind %X, line %s' % (k, hit), act(
                found(k) + CAN + 'set Player m3D0 f:1\nset Player m3D4 f:2\nset Player m3D8 f:-3\nset Player m3E8 '
                '40000000\nret facing 3F000000 3E800000 BF000000\nret call4A8030 %s' % hit))
    for room in ['10', '3', '90']:
        sm.run_case(c, 'kind B, room %s' % room, act(found(0xB) + CAN + 'set Room m18 %s' % room))
    sm.run_case(c, 'kind B, room 10, a wall', act(found(0xB) + CAN + 'set Room m18 10\nret call4A8030 1'))
    two = ('ret hitCount 2\nret hitNode @N.0 @N.1\nret hitId 5 6\nret actorById @Act @Acts.1\nret actorType0 1 1\n'
           'set Acts.1 m2CC 88\n')
    sm.run_case(c, 'two, the first taken', act(two + 'ret actorAction 2 3\n' + CAN))
    sm.run_case(c, 'two, the first cannot', act(two + 'ret actorAction 0 3\n' + CAN))
    sm.run_case(c, 'two, the first behind a wall', act(two + 'ret actorAction 4 3\nret call4A8030 1\n' + CAN))
    sm.run_case(c, 'two, the first no actor', act(two.replace('@Act @Acts.1', '0 @Acts.1') + 'ret actorAction 3\n'
                                                  + CAN))
    sm.run_case(c, 'two, neither', act(two + 'ret actorAction 0 0\n' + CAN))


@test('link_wait_act_can', sources=SRC)
def wait_act_can(c):
    """0x00553720 for each kind the switch knows, through an actor offering it: 0 never; 8 and 9 by 0x0052E620 and
    0x0052E83C; the rest by the Player's +0x5B0 (1.0 as a word), 0x00552FC0 (1 or not) and the Player's +0x620, as
    the words at 0x00710E10 say (7: 0x18, the rest 0)."""
    for k in range(0x1C):
        for full in ['', FULL]:
            for fc in ['0', '1', '2']:
                for carry in ['', 'set Player m620 1\n']:
                    sm.run_case(c, 'kind %X, %s %s %s' % (k, bool(full), fc, bool(carry)), act(
                        found(k) + full + carry + 'ret call552FC0 %s\nret call52E620 %s\nret call52E83C %s'
                        % (fc, fc, fc)))


@test('link_wait_act_fallback', sources=SRC)
def wait_act_fallback(c):
    """0x00348558 with no actor taken: Throw's kind 7 when it can be; else 8 when 0x0052E620 says so, by 0x00362104's
    answer (the receiver's +0x384, +0x278, +0x130, its +0x5D2) and the Player's +0x5F4 +0x3B64 against the way Link
    faces (below -0.8, compared as a word); else 9 by 0x0052E83C. With kind 0x17 taken, 8 or 9 the same way."""
    sm.run_case(c, '7', act(FULL + 'set Player m620 1'))
    sm.run_case(c, '9', act('ret call52E83C 1'))
    for ahead in ['0', '1', 'FF', '2']:
        for v, label in [('f:0 f:0 f:0', 'zero'), ('f:-1 f:5 f:0', 'behind'), ('f:-0.8 f:0 f:0', '-0.8'),
                         ('f:0.5 f:nan f:0', 'NaN'), ('f:-1 f:inf f:0', 'inf')]:
            x, y, z = v.split()
            sm.run_case(c, '8, %s, %s' % (ahead, label), act(
                'ret call52E620 1\nret m5D2 0 %s\nret facing 3F800000 0 0\nset G5F4 m3B64 %s\nset G5F4 m3B68 %s\n'
                'set G5F4 m3B6C %s' % (ahead, x, y, z)))
    sm.run_case(c, '8, 9', act('ret call52E620 1\nret m5D2 0 2\nret call52E83C 1'))
    sm.run_case(c, '8, found', act('ret call52E620 1\nret m5D2 0 0\nret hitCount 0 1\nret hitNode @N.1\nret hitId 7'))
    sm.run_case(c, '17, 8', act(found(0x17) + CAN + 'ret call52E620 1'))
    sm.run_case(c, '17, 9', act(found(0x17) + CAN + 'ret call52E83C 1'))
    sm.run_case(c, '17', act(found(0x17) + CAN))


@test('link_wait_act_button', sources=SRC)
def wait_act_button(c):
    """0x00348558's button (bit 0 of the input word): nothing without it; with it, the state each kind asks for and
    what goes with it (the actor's number, the machine's +0x28 to +0x3C), the doors by 0x00726954 and 0x0054A588,
    the gauge (the +0x5F8 part's +0x10 above 0, 0x005462EC), 0x001DCE44, the sounds (0x004EBA20 setting the sound
    object's +0x7C), the telephone kinds 0x118 and 0x119, kind 0x11's actor (vtable +0x50) and the stick; and "no"
    when nothing was asked, nothing was taken and +0x5B0 is not 1.0."""
    sm.run_case(c, 'not pressed', act(found(4) + CAN))
    sm.run_case(c, '0, grab', act(PRESS + CAN))
    sm.run_case(c, '0, no', act(PRESS))
    sm.run_case(c, '0, 1.0', act(PRESS + FULL))
    for k in [1, 3, 4, 5, 6, 0xA, 0xB, 0xC, 0xD, 0xE, 0xF, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B]:
        sm.run_case(c, 'kind %X' % k, act(PRESS + found(k) + CAN))
        sm.run_case(c, 'kind %X, not 1.0' % k, act(PRESS + found(k) + 'ret call552FC0 1').replace(
            'ret actorAction', 'set Player m5B0 3F800001\nret actorAction'))
    sm.run_case(c, 'kind 7', act(PRESS + found(7) + FULL + 'set Player m620 1'))
    for r in ['0', '1']:
        sm.run_case(c, 'kind 9, %s' % r, act(PRESS + found(9) + 'ret call52E83C 1\nret call1DCE44 %s' % r))
        for g in ['f:600', 'f:0', 'f:-1', 'f:nan', '1', '80000001']:   # 1 and 80000001: denormals, as 0 here
            sm.run_case(c, 'kind 8, %s, %s' % (g, r), act(
                PRESS + found(8) + 'part Gauge 5F8 @Player\nset Player m5F8 @Gauge\nset Gauge m10 %s\nret call52E620 1\n'
                'ret call1DCE44 %s' % (g, r)))
        sm.run_case(c, 'kind 8, empty, grab %s' % r, act(
            PRESS + found(8) + 'part Gauge 5F8 @Player\nset Player m5F8 @Gauge\nset Gauge m10 f:0\nret call52E620 1\n'
            + FULL + 'ret call552FC0 %s' % r))
    for setup in ['', 'ret actorById 0', 'ret actorType0 0',
                  'set Acts.1 m4A9 0\nret call588BF0 1', 'set Acts.1 m4A9 0\nret call588BF0 0',
                  'set Acts.1 m4A9 1\nret call588BF0 0', 'set Acts.1 m4A9 1\nret call588BF0 1',
                  'set Acts.1 m4A9 2']:
        sm.run_case(c, 'kind 2, door %s' % setup.replace('\n', ', '), act(
            PRESS + found(2) + CAN + setup.replace('ret actorType0 0', 'ret actorById @Acts.1\nret actorType0 0')
            if setup.startswith('ret actor') else PRESS + found(2) + CAN + 'ret actorById @Acts.1\nret actorType0 1\n' + setup))
    for kinds in ['118', '119', '117 118', '117 119', '120 121']:
        sm.run_case(c, 'kind 10, actor kinds %s' % kinds, act(
            PRESS + found(0x10) + CAN + 'ret actorById @Acts.1\nret call588BE4 %s' % kinds))
    sm.run_case(c, 'kind 10, no actor', act(PRESS + found(0x10) + CAN))
    for setup in ['', 'ret actorById @Acts.1\nret actorType0 0',
                  'ret actorById @Acts.1\nret actorType0 1\nret actor50 1',
                  'ret actorById @Acts.1\nret actorType0 1',
                  'ret actorById @Acts.1\nret actorType0 1\nset Sword m24 0',
                  'ret actorById @Acts.1\nret actorType0 1\nset Sword m24 f:nan',
                  'ret actorById @Acts.1\nret actorType0 1\nset Sword m24 f:-1']:
        sm.run_case(c, 'kind 11, %s' % setup.replace('\n', ', '), act(PRESS + found(0x11) + CAN + setup))
    sm.run_case(c, 'through the frame', IWORLD + PRESS + found(0xB) + CAN + '\nframe M 0 0\ndump\n')
