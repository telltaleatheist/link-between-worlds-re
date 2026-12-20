"""Kind 0 of Link's state actions (src/game/player/action_wait, docs/link.md, "Kind 0: standing, walking and jumping"):
its constructor (0x0034AF60), destructor (0x0034AFB4), enter handler (0x00347FE8), +0x18 (0x0034914C) and 0x005468EC,
run as the original's own code and as ours through the state machine's world (test_link_state_machine.py), with its
commands and this one:

    act18 NAME      the machine's action's vtable +0x18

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
