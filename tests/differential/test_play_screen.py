"""The play screen, its hearts and its small keys (src/game/common/play_screen.cpp, heart_row.cpp; docs/game-menus.md, "The play
screen"), against the original in Unicorn ('rpl', tests/objects/startup_play_screen.py), on the layouts of the player's own copy."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import BASE  # noqa: E402

ME = ['tests/differential/test_play_screen.py', 'tests/differential/test_game_ui_setup.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
GAME = 8


def text(s):
    return s.encode().hex()


P = lambda *ops: ['rpl ' + o for o in ops]
# The sound system, the interface with the game's archive, and the objects the screen asks; six hearts of ten full, no keys.
START = ['run', 'popen 5 1 5 0 0 0 0 0', 'pprep 100000', 'ssnd 0 0 1', 'rtask 900000', 'sm2s !'] + BASE[2:] + [
    'rarc %x 1' % GAME, 'brec 1 LanguageBoot.szs', 'rmsg', 'rgui', 'sid SE_S_HEART_RECOVER 11', 'sid SE_S_GAUGE_POWER_UP 12'] + P(
    'answers 1', 'names', 'link 18 28 0 0 0', 'events', 'guide bare', 'room 1 0')
MADE = START + P('make')
SHOWN = MADE + P('do back', 'steps 28')


def run(c, name, cases, functions, **more):
    startup_run.run(c, name, [(NORMAL, ops, stop) for ops, stop in cases], start=[SHOWN, MADE, START], functions=functions, **more)


MAKING = [(0x00440404, 2068), (0x0038AAF4, 716), (0x004A4BD4, 1300), (0x00232818, 116), (0x0026E6DC, 248), (0x004A51FC, 64), (0x004A50E8, 180), (0x0038A928, 32)]
ROW = [(0x00389F74, 864), (0x0038A2D4, 500), (0x0038A4C8, 248), (0x0038A5C0, 92), (0x0038A61C, 88), (0x0038A674, 484), (0x0038A858, 4), (0x0038A85C, 48), (0x0038A88C, 96),
       (0x0038A8EC, 60), (0x0038A948, 288), (0x0038AA68, 140), (0x001B692C, 284), (0x001B6A48, 100), (0x00273ABC, 32), (0x00273ADC, 24), (0x00273AF4, 4), (0x00273AF8, 24),
       (0x0053ADFC, 28), (0x0053AE18, 28), (0x0053AE34, 12), (0x0055B294, 8), (0x005568A4, 12), (0x002326C0, 144), (0x00232750, 108), (0x002327BC, 92)]
FILLING = [(0x004A4860, 168), (0x004A4908, 120), (0x004A4980, 140), (0x004A4A0C, 184), (0x004A4AC4, 28), (0x004A4AE0, 88), (0x004A4B38, 4), (0x004A4B3C, 52), (0x004A4B70, 52),
           (0x004A4BA4, 48), (0x001B6AAC, 80), (0x00231774, 76), (0x00581314, 16), (0x0025B8FC, 8), (0x0025B904, 108), (0x004A519C, 52), (0x004A51D0, 44), (0x004A523C, 84),
           (0x00231488, 56)]
KEYS = [(0x0043FC74, 1072), (0x0043F904, 576), (0x00556984, 12), (0x005569F8, 12), (0x003FFE34, 56), (0x002D12B0, 4)]
SCREEN = [(0x0043F5C4, 420), (0x0043F768, 412), (0x0043FB44, 164), (0x0043FBE8, 112), (0x0043FC58, 28), (0x004400A4, 128), (0x00440124, 56), (0x0044015C, 108), (0x004401C8, 400),
          (0x00440358, 20), (0x0044036C, 28), (0x00440388, 124), (0x004CD6A4, 72)]


def life(now, most=0x28, first=0, other=0, large=0):
    return 'link %x %x %x %x %x' % (now, most, first, other, large)


# The bytes left when the screen is made, each too few for the next thing it makes
NO_ROOM = [
    (0x11830, 'fault@38a938'), (0x11840, 'fault@38ad68'), (0x11850, 'fault@38ad68'), (0x11860, 'fault@38ad68'), (0x11890, 'fault@38ad68'), (0x118F0, 'fault@38ad68'), (0x119BC, 'fault@38ad68'), (0x11B8C, 'fault@168110'), (0x13860, 'fault@38ac14'), (0x13930, 'fault@4a4cc0'), (0x13960, 'fault@4a4cfc'), (0x13978, 'fault@4a4da8'), (0x144D0, 'fault@4b9498'), (0x13A20, 'fault@168110'), (0x14174, 'fault@168110'), (0x147E0, 'fault@4b9498'), (0x14830, 'fault@168110'), (0x148B0, 'fault@1677bc')]


def both(addresses, kinds=('held',)):
    return [(a, k) for a in addresses for k in kinds]


def ran(lo, hi):
    return [(a, 'run') for a in range(lo, hi, 4)]


# What the functions' own code, or one they call, rules out.
NO_MAKE = (
    # the update inlined in the constructor: the base's has just made the node visible (+0x18's bit 0) with no child yet
    both([0x00440684, 0x004406C4]) + ran(0x00440698, 0x004406B4) +
    # loops of a fixed count, so no index past the array: twenty names, three flashes, twenty hearts of which nineteen stay, two gauges
    both([0x004406F0, 0x004406F4, 0x004407A4, 0x004407C4, 0x004408E8, 0x0044094C, 0x0038AD40]) + both([0x0038AC1C, 0x0038AC28, 0x0038AD5C, 0x0038AD64], ('failed',)) +
    # the names after the code
    ran(0x004407FC, 0x00440898) + ran(0x00440BB0, 0x00440C18) + ran(0x004A4F88, 0x004A4FB0) + ran(0x004A518C, 0x004A5198) +
    # a part's layout has its root under the part (0x00168100 stops without one)
    both([0x00440B44, 0x00440B48], ('failed',)) +
    # three states, three names shorter than the room for them
    both([0x004A4CE4, 0x004A4CF0, 0x004A4D08, 0x004A4D30, 0x004A4D40, 0x004A4DF4, 0x004A4E6C, 0x004A4EC0, 0x004A4F3C, 0x004A4FCC]) +
    both([0x004A4DD0, 0x004A4DDC, 0x004A4E68, 0x004A4E70, 0x004A4E9C, 0x004A4EA8, 0x004A4F38, 0x004A4F40, 0x004A4F6C, 0x004A4FB4], ('failed',)) +
    both([0x004A4DD4, 0x004A4DE0, 0x004A4EA0, 0x004A4EAC, 0x004A4F70, 0x004A4FB8], ('run',)) +
    # a count that starts at one and only grows
    both([0x0026E798, 0x0026E7AC]) +
    # a pane asked to be null after it was read
    both([0x0026E708, 0x0026E72C, 0x0026E744, 0x0026E774]) + both([0x0026E748, 0x0026E778], ('failed',)))
# Loops over the five keys, each index checked against five again; the first loop's end is never past it either
NO_KEYS = both([0x0043FCA4, 0x0043FCF0, 0x0043FD0C, 0x0043FD28, 0x0043FD78, 0x0043FDC8, 0x0043FE04, 0x0043FE64, 0x0043FEE4, 0x0043FF00, 0x0043FF90, 0x00440014, 0x00440030, 0x0043FA10,
                0x0043FB08], ('failed',)) + both([0x0043FE54])
NO_ROW = (
    # each index was checked just before, where a heart past the last faults
    both([0x0038A018, 0x0038A01C, 0x0038A040, 0x0038A044, 0x0038A214, 0x0038A218, 0x0038A23C, 0x0038A240, 0x0038A260, 0x0038A264], ('failed',)) +
    both([0x0038A020, 0x0038A048, 0x0038A21C, 0x0038A244]) +
    # a flash's root pane asked to be null after it was moved
    both([0x0038A570]) +
    # a loop over twenty places, and the one heart taken with other than 1 to 4 quarters is the first at no life
    both([0x0038A71C, 0x0038A728, 0x0038A7F4, 0x0038A800], ('failed',)) + both([0x0038A77C]) +
    # a loop up to the list's count, each index checked against it again
    both([0x0023278C, 0x00232794], ('failed',)) + both([0x00232790]) +
    # none of the three states' handlers is a virtual one, and the text after the code
    both([0x004A4938], ('failed',)) + ran(0x004A493C, 0x004A4944) + ran(0x0025B958, 0x0025B96C))
# With no object of Link's, 0x0043F904, called before it, has stopped
NO_SCREEN = both([0x0043F7B4])


@test('play_screen_make', sources=startup_run.SOURCES + ME)
def make(c):
    room = [(START + ['rfill %x' % n] + P('make'), stop) for n, stop in NO_ROOM]
    more = [(MADE + P('flash 0 setup L_Effects_01', 'row move 0 3', 'rooms', 'bare 3', 'batch new 0', 'batch new ffffffff', 'batch new 3'), None), (MADE + ['rfill 0'] + P('rooms'), None)]
    run(c, 'play_screen_make', [(SHOWN, None)] + room + more, functions=MAKING, waive=NO_MAKE)


def hearts_cases():
    """The life up and down, a step at a time and by whole hearts, from each number of hearts there can be."""
    out = []
    enter = lambda *l: MADE + P(life(*l), 'do back', 'steps 28')
    go = lambda *l: P(life(*l), 'steps 50')
    out.append((SHOWN + go(0x17) + go(0x18) + go(0x1C) + go(0x10) + go(0) + go(1) + go(0) + go(2), None))
    out.append((SHOWN + go(0x28) + go(0x18) + P(life(3), 'steps 3', life(0x14), 'steps 3', life(5), 'steps 40'), None))
    out.append((enter(0xC, 0xC) + go(0xC, 0x10) + go(0xB, 0x10) + go(0x10, 0x14) + P('see'), None))       # a heart more, while full and while not
    out.append((enter(0x25, 0x28) + go(0x28, 0x2C) + go(0x2C, 0x2C) + go(0x20, 0x2C) + P('see', 'do leave', 'steps 28', 'do back', 'steps 28'), None))   # the second row
    out.append((enter(0x50, 0x50) + go(0x4F, 0x50) + go(0x4C, 0x50) + go(0x50, 0x50) + P('see'), None))   # twenty hearts
    out.append((enter(0, 0x50) + go(0x50, 0x50) + go(0, 0x50) + P('steps 80'), None))
    out.append((enter(1, 0xC) + go(5, 0xC) + go(0, 0xC) + go(0, 8) + go(4, 4) + go(0, 4) + go(4, 8), None))
    out.append((enter(0x30, 0x2C) + go(0x2C, 0x28) + go(0x10, 0x20), None))        # more life than there can be; hearts taken away
    out.append((enter(0, 0) + go(0, 0) + go(4, 0) + P('link nobody'), None))
    return out


NAN = 0x7FC00000


def row_cases():
    """The row's own functions and the filling heart's, called one by one where play doesn't bring them."""
    row, fill = lambda *o: P(*['row ' + x for x in o]), lambda *o: P(*['fill ' + x for x in o])
    put = lambda **k: P(*['put %s %x' % (n, v & 0xFFFFFFFF) for n, v in k.items()])
    out = [
        (SHOWN + P(life(0x50, 0x50)) + row('setall', 'update', 'step', 'out', 'hide', 'update', 'step', 'life', 'most', 'reads', 'ended', 'place', 'placeown', 'in', 'ended', 'out'), None),
        (SHOWN + P('link none') + row('life', 'most', 'setall'), None),
        (SHOWN + P(life(0xFF, 0xFF)) + row('life', 'most'), None),
        (SHOWN + P('put state 1') + row('ended') + P('put state 3', 'put next 4') + row('ended') + P('lose under') + row('ended'), 'fault@273ac0'),
        # what moves the row, and what does without it
        (SHOWN + row('move 1 1', 'place') + put(most=0x29) + row('place') + put(moves=-1) + row('place', 'move 0 3', 'move 1 3', 'place') + P('lose moves') + row('place'), None),
        (SHOWN + P('anim 1 35 1', 'anim 1 1c %x' % NAN) + row('shown') + P('anim 1 1c 0') + row('shown') + P('anim 1 35 0', 'anim 1 1c 3f800000') + row('shown'), None),
        # to a heart and back
        *[(SHOWN + put(at=a, to=t, life=l, most=m) + row('goto %x' % (t & 0xFFFFFFFF)) + P('steps 20') + put(**more) + row('arrive'), None)
          for a, t, l, m, more in ((0, 0, 4, 0x28, {}), (3, 4, 0x10, 0x28, {}), (9, 10, 0x28, 0x28, {}), (0, -1, 0, 0x28, {}), (0, -1, 4, 0x28, {}), (12, 3, 0, 0x50, {}))],
    ]
    for a, t in ((0x12, 0x13), (0x13, 0x14), (-1, 3), (0x15, 2), (0x14, 0x13), (5, 0x12), (0x13, 2), (4, 4), (-2, -1), (3, 0x14), (3, 0x30)):
        for l, m in ((0x18, 0x28), (0, 0x28), (0x18, 3), (0x18, -5)):
            stop = 'fault@389fcc' if t > a and not 0 <= a < 0x13 else 'fault@38a1c8' if 0 <= t < a and t >= 0x13 else None
            out.append((SHOWN + P(life(l, m & 0xFF)) + put(at=a, to=t, most=m, hflags=2, fflags=1) + row('arrive'), stop))
    # a frame at rest: every reason to do nothing, and every way on
    for more in (dict(at=0x14), dict(at=-1), dict(fstate=1), dict(fnext=4), dict(machine=1), dict(machine=2), dict(most=0x24), dict(most=0x2C), dict(life=0x18, quarters=0), dict(quarters=0),
                 dict(quarters=4), dict(life=0x10), dict(life=0x13), dict(life=0x14), dict(life=0x1C), dict(life=0x1C, quarters=0), dict(life=0, quarters=4, at=9),
                 dict(life=0, quarters=4, at=9, hflags=1), dict(life=0, quarters=4, at=9, moves=-1), dict(life=0, quarters=5, at=8), dict(speed=0x40000000)):
        out.append((SHOWN + put(**more) + row('follow') + P('steps 3'), None))
    out.append((SHOWN + put(life=0, quarters=4, at=9) + P('lose moves') + row('follow'), None))
    # the flashes: three at a time, none, one without its layout
    out.append((SHOWN + row('flash 0', 'flash 13', 'flash 14') + P('steps 5') + row('flash 1') + P('steps 28') + row('flash ffffffff') + P('steps 3', 'flash 0 hide', 'flash 1 hide', 'flash 0 in',
                                                                                                                                               'flash 2 setup L_Effects_00'), None))
    out.append((SHOWN + P('lose flashes') + row('flash 1'), None))
    out.append((SHOWN + P('lose flash 0') + row('flash 1') + P('flash 0 hide', 'flash 0 setup L_Effects_01'), None))
    out.append((SHOWN + P('lose flash 0', 'flash 0 in'), 'fault@4a51ac'))
    # the filling heart
    out.append((SHOWN + fill(*['reset %x %x %x' % (q, a, n) for q in (0, 1, 2, 3, 4, 5, 0xFFFFFFFF) for a, n in ((0, 0), (1, 0), (1, 1))]), None))
    out.append((SHOWN + fill('beat 1 3f800000', 'beat 0 40000000', 'beat 1 40000000', 'beat 1 %x' % NAN) + put(fflags=0) + fill('beat 0 3f800000', 'beat 1 3f800000'), None))
    out.append((SHOWN + put(fflags=7) + fill('begin') + put(fflags=6) + fill('begin', 'in', 'to 1', 'shown', 'to 2', 'shown', 'to 0', 'shown', 'hide', 'sound') + put(fflags=3) +
                fill('in', *['ended'] * 3) + P('steps 14') + fill('ended'), None))
    out.append((SHOWN + put(quarters=0) + fill('to 1') + P('steps 28'), None))
    out.append((SHOWN + put(quarters=4) + fill('to 2') + P('steps 28'), None))
    out += [(SHOWN + P('lose sound') + fill('sound'), 'fault@25b8fc'), (SHOWN + P('lose ring') + fill('sound'), 'fault@25b90c')]
    # the parts drawn together
    b = lambda *o: P(*['batch ' + x for x in o])
    out.append((SHOWN + b('clear', 'clear', 'add 3', 'add 3', 'add 4', 'first 4', 'add 5', 'first 5', 'clear', 'first 1', 'add 1', *['add %x' % i for i in range(0x13)], *['clear', 'add 0'] * 2), None))
    out += [(SHOWN + b('first ff'), 'fault@232804'), (SHOWN + b('add ff'), 'fault@232700')]
    out += [(SHOWN + P('lose batch %x' % i) + row('step'), 'fault@232750') for i in (0, 1)]
    out += [(SHOWN + P('lose holder 4') + row('step'), None), (SHOWN + P('lose root still 4') + row('step'), None), (SHOWN + P('lose root 1', 'flash 1 in'), None),
            (SHOWN + P('lose root 0') + row('flash 1'), 'fault@38a54c')]
    # a heart with no root pane, wherever one is moved
    out += [(SHOWN + P('lose root ' + who) + put(at=a, to=t, hflags=2, fflags=1) + row(what), 'fault@' + stop) for who, a, t, what, stop in (
        ('still 0', 0, 1, 'arrive', '389fe4'), ('fill', 0, 1, 'arrive', '38a080'), ('still 0', 1, 0, 'arrive', '38a1e0'), ('fill', 1, 0, 'arrive', '38a27c'),
        ('still 0', 0, 0, 'setall', '38a744'), ('fill', 0, 0, 'setall', '38a820'))]
    out.append((SHOWN + P(life(0x54, 0x54)) + row('setall'), 'fault@1672f8'))
    out.append((SHOWN + P(life(0xFE, 0x50)) + row('setall'), None))
    # a pane that is none of the game's own parts among those drawn together, and a list with no room left
    out += [(SHOWN + b('first 200'), 'fault@232804'), (SHOWN + b('add 200'), 'fault@232700'), (SHOWN + b('first 100', 'add 100', 'clear'), None)]
    out.append((SHOWN + b('clear', 'add 2') + put(room=1) + b('add 3', 'clear'), None))
    # a row with no hearts that stay; still hearts on their way, or with nothing to show
    out.append((SHOWN + P(life(0, 0), 'lose stills') + row('setall', 'update', 'step', 'in', 'out', 'hide'), None))
    out += [(SHOWN + put(sstate=s, snext=n) + row('out', 'step', 'update'), None) for s, n in ((1, 1), (1, 4), (3, 4), (4, 4), (3, 1), (0, 0), (0, 3))]
    out += [(SHOWN + P(life(m, m), who) + row('in'), None) for m in (3, 0x18) for who in ('lose holder 0', 'lose root still 0')]
    out += [(SHOWN + P(life(3, 3), who) + put(reads=1) + row('in'), None) for who in ('lose holder 0', 'lose root still 0')]
    # nodes that say they don't show (+0x18's bit 0) and are hidden
    out.append((SHOWN + put(hbits=6, hstate=0, hnext=0, fbits=6, fstate=0, fnext=0, sbits=6, sstate=0, snext=0) + row('update', 'step'), None))
    out += [(SHOWN + put(state=s, next=n) + P('do arrive'), None) for s, n in ((3, 3), (1, 1), (0, 0))]
    out.append((SHOWN + P('do hide', 'put state 0', 'put next 1', 'do arrive'), None))
    out.append((SHOWN + P('still 3 1', 'still 3 0', 'still 3 0', 'still 3 1', 'still 3 1', 'lose root still 3', 'still 3 0', 'lose holder 3', 'still 3 1'), None))
    out.append((SHOWN + P('beat 40000000') + put(bindex=0xC) + P('beat 3f000000') + put(bindex=-1) + P('beat 40000000') + put(bindex=0xB) + P('lose beat', 'beat 40000000'), None))
    out.append((SHOWN + P('quiet') + fill('shown', 'shown'), None))
    return out


@test('play_screen_row', sources=startup_run.SOURCES + ME)
def row(c):
    run(c, 'play_screen_row', hearts_cases() + row_cases(), functions=ROW + FILLING, waive=NO_ROW)


def key_cases():
    """Keys of both kinds come and go, one and many at a time, with gaps closed; what the screen starts with; more than five."""
    k = lambda f, o, n=0x14: P(life(0x18, 0x28, f, o), 'steps %x' % n)
    out = [
        (SHOWN + k(1, 0) + k(2, 0) + k(2, 1) + k(3, 1) + k(3, 0) + k(1, 0) + k(0, 0) + P('see'), None),
        (SHOWN + k(0, 1) + k(0, 3) + k(1, 3) + k(1, 2) + k(0, 2) + k(0, 0) + P('see'), None),
        (SHOWN + k(5, 0) + k(4, 1) + k(3, 2) + k(0, 5) + k(5, 5) + k(0, 0), None),
        (SHOWN + k(9, 0) + k(2, 9) + k(0xFF, 0xFF) + k(1, 1) + P('see'), None),
        (SHOWN + k(0, 1) + k(1, 1) + k(1, 0) + k(1, 1) + k(3, 1) + k(3, 0, 1) + k(2, 0) + P('see'), None),   # one of the first kind behind one of the other, which goes
        (SHOWN + P('put kindex ffff', life(0x18, 0x28, 0, 1), 'do keys', 'steps 3'), None),
        (SHOWN + k(0, 1) + k(1, 1) + P(life(0x18, 0x28, 1, 0), 'steps 1', 'put kindex 3', 'steps 3', 'put kindex ffff', 'steps 3'), None),
        # the event flag of the gauge, and more than ten hearts
        (SHOWN + P('do leave', 'steps 28', 'events 1', 'do back', 'steps 28', 'events 0', 'do setup', life(0x18, 0x29), 'do setup', 'events none', 'do setup', life(0x18, 0x28),
                   'do setup'), None),
        (SHOWN + k(3, 2) + k(2, 2, 2) + k(1, 2, 2) + k(1, 1, 2) + k(3, 1, 3) + k(0, 0, 1) + k(2, 2), None)]
    for f, o in ((0, 0), (1, 0), (0, 1), (2, 2), (5, 0), (0, 5), (3, 2), (6, 0), (6, 3), (0, 6), (4, 4), (5, 1), (1, 9), (0xFF, 0xFF)):
        out.append((MADE + P(life(0x18, 0x28, f, o), 'do back', 'steps 14', 'do setup', 'see') + k(1, 1) + P('do place'), None))
    # counts that are not what stands there: nothing of the kind to take away, and none free
    out += [(SHOWN + k(2, 1) + P('put first %x' % f, 'put other %x' % o, 'do keys'), None) for f, o in ((0, 5), (5, 0), (0, 0), (9, 9), (1, 4))]
    out += [(SHOWN + P('link nobody', 'do keys'), 'fault@556988'), (SHOWN + P('link none', 'do keys'), 'fault@556984'), (SHOWN + P('link none', 'do setup'), 'fault@5568a4')]
    return out


@test('play_screen_keys', sources=startup_run.SOURCES + ME)
def keys(c):
    run(c, 'play_screen_keys', key_cases(), functions=KEYS, waive=NO_KEYS)


GAUGE_ANIMS = ['In', 'Progress', 'ColorConsume_Loop', 'ColorConsume', 'Caution', 'ColorFarlire', 'Consume_Loop', 'Consume', 'Failure', 'OnOffCaution']


def screen_cases():
    """The screen itself: coming and going, its two gauges, the prompt moved aside, the rows moved, and the item guide over it."""
    guide = lambda s, n: P('guide %x %x' % (s, n))
    out = [
        (SHOWN + P('do leave', 'steps 28', 'do back', 'steps 5', 'do leave', 'steps 28', 'do back', 'do arrive', 'steps 3', 'do leave', 'do finish', 'do hearts',
                   life(4), 'do back', 'steps 14'), None),
        (SHOWN + guide(1, 1) + P('steps 3') + guide(3, 3) + P('steps 14') + guide(3, 4) + P('steps 3') + guide(1, 1) + P('steps 14') + guide(4, 4) + P('steps 14') +
         guide(1, 3) + P('steps 2') + guide(0, 1) + P('steps 2') + guide(3, 1) + P('steps 2', 'guide bare', 'steps 2', 'guide none', 'do shown'), 'fault@43f668'),
        (SHOWN + guide(3, 3) + P('lose prompt', 'do shown'), 'fault@43f6f8'),
        (SHOWN + P('put flags 81', 'steps 2', 'put flags 80', 'steps 2', 'put flags 88', 'steps 2', 'put flags 84', 'steps 2', 'put flags 8c', 'steps 2', 'put flags 9c', 'steps 2'), None),
        (SHOWN + P('put flags 80', 'do bring', 'put flags 8c', 'steps 28', 'do point', 'steps 28', 'do start', 'do start', 'steps 5', 'do away', 'steps 28', 'do fails'), None),
        (SHOWN + P('do place', 'steps 5'), None),
    ]
    out += [(MADE + P('room %x %x' % r, 'do back', 'steps 2', 'do room', 'see'), None) for r in ((0, 0x2A), (0, 0x2B), (5, 9), (5, 0x2A), (0, 9), (5, 8), (0xFF, 9))]
    out += [(MADE + P('lose position', 'do back', 'steps 2'), None), (MADE + P('room none', 'do in'), 'fault@43f870'), (SHOWN + P('room none', 'do room'), 'fault@43fb58')]
    out += [(MADE + P('link none', 'do in'), 'fault@5568a4'), (MADE + P('lose prompt', 'do in'), 'fault@43f794'), (SHOWN + P('lose hearts', 'do hearts'), None), (SHOWN + P('lose hearts', 'do place'), 'fault@43fc6c'),
            (SHOWN + P('lose gauge', 'do fails', 'do start'), 'fault@44012c'), (SHOWN + P('do hide', 'do hide'), 'fault@4b9534')]
    # the gauge's place hidden by one room and shown by the next, both as the screen comes in and while it is there
    out.append((MADE + P('room 0 2a', 'do back', 'steps 28', 'do place', 'do room', 'room 1 0', 'do room', 'do room', 'room 5 9', 'do room', 'steps 2', 'do leave', 'steps 28', 'room 1 0', 'do back',
                         'steps 28', 'lose position', 'do room'), None))
    # a screen with no gauges
    out += [(MADE + P('lose gauges', life(0x18, large=n), 'put flags %x' % v, 'do in'), 'fault@' + stop) for n, v, stop in ((0, 0, '4b9498'), (1, 0, '43f7ec'), (1, 0x80, '4b9498'))]
    # the larger gauge comes for the first time: the small one's level of the item first, so that the screen has seen it without
    small, large = MADE + P(life(0x18), 'do back', 'steps 28', 'do hide', 'put state 0', 'put next 0'), P(life(0x18, large=1), 'do back', 'steps 14')
    held = ['ranim hold %s ' % text('Gm_HangonGaugeL') + ' '.join(text(a) for a in GAUGE_ANIMS)] + P('gauge 1 1')
    out.append((small + held + large + P('stand 1 5', 'event run', 'event note', 'steps 80', 'steps 80', 'do fails', 'steps 14', 'do hide', 'put state 0', 'put next 0', 'do back', 'steps 14'), None))
    out.append((small + large + P('stand 1 5', 'event ask', 'steps 40', 'see'), None))
    out.append((small + large + P('stand 1 5', 'steps 40', 'see', 'put power 5', 'do power', 'put power 80', 'do power', 'event endnone'), 'fault@4cd6d0'))
    out.append((small + large + P('stand 1 5', 'steps 2', 'put power 3', 'events none', 'steps 40'), 'fault@4cd6c0'))
    out += [(small + large + P('lose gauge', 'put power %x' % n, 'do power'), 'fault@' + stop) for n, stop in enumerate(('440244', '2317d0', '532ba0', '4cdb40'))]
    out.append((MADE + P(life(0x18, large=1), 'do back', 'steps 5'), None))   # had before: nothing special
    return out


@test('play_screen_steps', sources=startup_run.SOURCES + ME)
def steps(c):
    run(c, 'play_screen_steps', screen_cases(), functions=SCREEN, waive=NO_SCREEN)
