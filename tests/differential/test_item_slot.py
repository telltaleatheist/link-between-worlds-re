"""The X and Y buttons of the Items page (ui_item_slot.cpp; docs/game-menus.md, "The X and Y buttons"), against the original in Unicorn
on the player's own layouts ('ritsl', tests/objects/startup_item_slot.py). What a slot calls of windows that are not ported is
answered alike on both sides and compared as it is called."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_item_cell import B, NAN, PAGE, bits  # noqa: E402
from test_layout_anim import text  # noqa: E402
from test_touch_button import START, STARTS  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_item_slot.py', 'test_item_cell.py', 'test_touch_button.py', 'test_layout_anim.py',
                                          'test_layout_draw.py', 'test_layout_build.py', 'test_game_ui_setup.py')]
S = lambda *ops: ['ritsl ' + o for o in ops]
# What is held: the page's layout (holder 0), Link with a level of everything, a menu on top, the events' object with the short
# cut's flag, the wheel, answers of yes; then the slot (slot 0, holders 1 and 2), X's or Y's.
SETUP = lambda: PAGE() + B('inits', 'link ok', 'menus 1 0', 'level 1 1') + S('flags 1', 'ui 1', 'answer 1 1 0', 'page 0 0')
SLOT = lambda y: S('new %x %s' % (y, text('L_%sbtn_00' % 'XY'[y])))
MADE = lambda y: START + SETUP() + SLOT(y) + S('put 0 3 3', 'top 0 1')
STATES = 15
# The handlers, each up to the next; those of the way by touch and by pad are their tests' own. The builder without its tables of words.
AT = [0x4233C0, 0x423480, 0x4234F8, 0x423520, 0x423684, 0x4236AC, 0x4236E8, 0x42370C, 0x42373C, 0x42376C, 0x423790, 0x42383C, 0x423868, 0x4238C0,
      0x423934, 0x423958, 0x4239F0, 0x423AA8, 0x423AE4, 0x423BDC, 0x423C00, 0x423C78, 0x423CA0, 0x423CFC, 0x423DAC, 0x423DD4, 0x423E00, 0x423E30, 0x423F68]
TOUCH, PAD = (0x4233C0, 0x423520, 0x423790, 0x423958, 0x4239F0, 0x423AE4), (0x423E30,)
WORDS = {0x423520: 0x423660, 0x423AE4: 0x423BB4}   # where a handler's texts begin
span = lambda a: (a, WORDS.get(a, AT[AT.index(a) + 1]) - a)
TOUCH_FUNCTIONS, PAD_FUNCTIONS = [span(a) for a in TOUCH], [span(a) for a in PAD]
STATE_FUNCTIONS = [span(a) for a in AT[:-1] if a not in TOUCH + PAD] + [
    (0x423F68, 0x424358 - 0x423F68), (0x424470, 0x42482C - 0x424470), (0x4248C4, 0x424C18 - 0x4248C4), (0x54C850, 0x18)]
finger = lambda x, y, f: B('finger %s %s %x' % (bits(x) if isinstance(x, float) else x, bits(y) if isinstance(y, float) else y, f))


def states(touches=((0, 0), (8, 0), (0x48, 1))):
    """Every state's frame with each touch (the input object's flags, and the frames it has been touched), then on a frame."""
    return S(*[o for s in range(STATES) for f, n in touches for o in ('to 0 %x' % s, 'in 0 %x %x' % (f, n), 'steps 0 1')])


def slot_cases(y):
    """One slot: made, with the short cut and without; every state's frame with every touch, with an item and with none, held by
    touch and not; its animations run to their ends; each kind of item's picture, shown, hidden and put back."""
    cases = []
    made = MADE(y)
    cases += [(made + S('call 0 28') + finger(0.0, 0.0, 0) + S('pad 0 4000', 'item 0 ffffffff') + states(), None),
              (made + finger(0.0, 0.0, 1) + S('pad 0 4000', 'item 0 1') + states(((0, 0),) if y else ((0, 0), (0xFFFF, 0), (8, 1))), None)]
    ends = lambda s: S('to 0 %x' % s, 'steps 0 40')
    cases += [(made + S('pad 0 4000') + [o for s in (6, 7, 0xA, 0xB, 0xD, 0xE) for o in ends(s)], None)]
    cases += [(made + S('flags 0', 'to 0 0', 'steps 0 2', 'to 0 d', 'steps 0 40'), None)]
    items = []
    for i in range(0x2D) if not y else (0, 1, 0x12, 0x27):
        items += B('level %x 1' % i) + S('icon 0 %x' % i, 'item 0 %x' % i, 'to 0 a', 'to 0 8')
    cases += [(made + items, None)]
    cases += [(made + S('icon 0 0', 'item 0 0', 'to 0 a', 'item 0 ffffffff', 'to 0 8', 'steps 0 1', 'to 0 b', 'to 0 c', 'steps 0 2',
                        'anim 0 10 0 1 0', 'to 0 b', 'steps 0 2', 'to 0 0'), None)]
    cases += [(START + SETUP() + SLOT(y) + S('steps 0 30', 'put 0 0 1', 'steps 0 30', 'put 0 3 4', 'steps 0 30'), None)]
    cases += [(made + S('log 0', 'call 0 28', 'steps 0 1'), None), (made + S('log 0', 'to 0 1'), 'notported@10beb4')]
    cases += [(made + S('ui 0', 'to 0 3', 'noicon 0', 'to 0 8', 'steps 0 1'), None)]
    # a heap with no room for each thing the builder makes: the holder, the input object, the two tables and the names
    cases += [(START + SETUP() + ['rfill %x' % n] + SLOT(0), 'fault@' + at) for n, at in
              ((0x140, '168110'), (0x12C0, '2c00d8'), (0x1440, '424510'), (0x1500, '424554'), (0x15C0, '10bee4'))]
    return cases


@test('item_slot_states_x', sources=startup_run.SOURCES + ME)
def item_slot_states_x(c):
    """X's slot through all of 'slot_cases', and Y's made."""
    cases = slot_cases(0) + [(START + SETUP() + SLOT(1), None)]
    startup_run.run(c, 'item_slot_states_x', [(NORMAL, o, s) for o, s in cases], functions=STATE_FUNCTIONS, start=STARTS, dead=[
        # a member called by the table's own words is never a virtual one
        (0x4234B0, 'failed'), (0x4234B4, 'run'), (0x4234B8, 'run'),
        # the number of states the builder copies its tables and names by: fifteen, odd
        (0x424538, 'held'), (0x424544, 'held'), (0x42455C, 'held'), (0x424598, 'held')])


@test('item_slot_states_y', sources=startup_run.SOURCES + ME)
def item_slot_states_y(c):
    """Y's slot through 'slot_cases'."""
    startup_run.run(c, 'item_slot_states_y', [(NORMAL, o, s) for o, s in slot_cases(1)], functions=[], start=STARTS)


def change_cases(y):
    """One slot from every state to every state (Y's: from the last five to every one, from the others to Hide and Set and
    OffIdle), with what leaving Hide and Set does, their animations playing and over."""
    cases = []
    for lo in range(0, STATES, 5):
        ops = S('icon 0 0', 'item 0 %x' % (0 if y else 0xFFFFFFFF), 'pad 0 4000')
        for a in range(lo, lo + 5):
            for b in range(STATES) if not y or a >= 0xA else (0, 0xA, 0xB):
                ops += S('to 0 %x' % a, *(['steps 0 40'] if (a + b) % 7 == 0 else []), 'to 0 %x' % b)
        cases.append((MADE(y) + ops, None))
    return cases


@test('item_slot_changes_x', sources=startup_run.SOURCES + ME)
def item_slot_changes_x(c):
    """X's slot through 'change_cases'."""
    startup_run.run(c, 'item_slot_changes_x', [(NORMAL, o, s) for o, s in change_cases(0)], functions=[], start=STARTS)


@test('item_slot_changes_y', sources=startup_run.SOURCES + ME)
def item_slot_changes_y(c):
    """Y's slot through 'change_cases'."""
    startup_run.run(c, 'item_slot_changes_y', [(NORMAL, o, s) for o, s in change_cases(1)], functions=[], start=STARTS)


@test('item_slot_touch', sources=startup_run.SOURCES + ME)
def item_slot_touch(c):
    """The way by touch: what opens it and what does not; the finger held near the button and far from it, up and down, at the
    edges and with no number; the frames before the wheel runs on; let go, and the touches that close it or turn it again."""
    cases = []
    for y in (0, 1):
        made = MADE(y)
        ops = []
        for flags in (0, 1):
            ops += S('flags %x' % flags)
            for d0, m30c in ((0, 0), (1, 0), (0, 1)):
                for wheel in ('1', '0'):
                    for may, allows in ((1, 1), (0, 1), (1, 0)):
                        ops += S('page %x %x' % (d0, m30c), 'ui ' + wheel, 'answer %x %x 0' % (may, allows), 'to 0 0', 'in 0 8 0', 'steps 0 1')
        cases.append((made + ops + S('flags 1', 'ui 1', 'page 0 0', 'answer 1 1 0', 'to 0 0', 'in 0 8 1', 'steps 0 1', 'in 0 0 0', 'steps 0 1'), None))
        # the whole way, the finger's height set from where the frame was shown
        way = S('in 0 8 0') + finger(0.0, 0.0, 3) + S('steps 0 2', 'field 0 f0 ' + bits(10.0))
        dist = [0.0, -0.0, 5.0, 12.0, 300.0] + [float(v) for v in range(13, 45, 1 if not y else 6)]
        near = []
        for d in dist:
            for y_at in (10.0 + d, 10.0 - d):
                near += S('to 0 1', 'field 0 f0 ' + bits(10.0)) + finger(0.0, y_at, 1) + S('steps 0 1')
        at = S('field 0 f0 ' + bits(10.0))
        rest = finger(0.0, NAN, 1) + S('to 0 1', 'steps 0 2', 'pane 0', 'to 0 1') + at + finger(0.0, 14.0, 1) + S('steps 0 1')
        for wheel in ('0', '1'):
            rest += S('ui ' + wheel, 'to 0 1') + at + finger(0.0, 10.0, 1) + S('steps 0 1') + finger(0.0, 10.0, 0) + S('steps 0 3')
        cases.append((made + way + near + rest, None))
        tap = S('field 0 f0 0')
        ds = [bits(v) for v in (0.0, -0.0, 11.999, 12.0, 12.001, 100.0, -11.999, -12.0, -12.001, -100.0, float('inf'), float('-inf'))] + [NAN, 'ffc00000']
        for d in ds:
            tap += finger(0.0, d, 1) + S('to 0 2', 'field 0 f4 1d', 'steps 0 3')
        tap += S('field 0 f4 0') + finger(0.0, 30.0, 1) + S('to 0 2', 'steps 0 33') + finger(0.0, -30.0, 1) + S('steps 0 2') + finger(0.0, 0.0, 1)
        tap += S('steps 0 2') + finger(0.0, 0.0, 0) + S('steps 0 2', 'ui 0', 'to 0 2', 'field 0 f4 1e') + finger(0.0, 30.0, 1) + S('steps 0 2')
        cases.append((made + tap, None))
        decide = []
        xs = [bits(v) for v in (97.999, 98.0, 98.001, 150.0, 0.0, -0.0, -98.0, -150.0, float('inf'), float('-inf'))] + [NAN, 'ffc00000']
        for wheel in ('1', '0'):
            for framed in (0, 1):
                for x in xs if wheel == '1' and not framed and not y else xs[1:2] + xs[3:4]:
                    decide += S('ui ' + wheel, 'answer 1 1 %x' % framed, 'to 0 3') + finger(x, 0.0, 0) + S('steps 0 1') + finger(x, 0.0, 2) + S('steps 0 1')
        cases.append((made + decide + S('to 0 6', 'steps 0 40'), None))
    startup_run.run(c, 'item_slot_touch', [(NORMAL, o, s) for o, s in cases], functions=TOUCH_FUNCTIONS, start=STARTS)


@test('item_slot_pad', sources=startup_run.SOURCES + ME)
def item_slot_pad(c):
    """The way by buttons, the state Slot: each slot's two buttons just pressed and held, with each other and the other slot's; the
    button that keeps the wheel up let go; another menu on top; no wheel."""
    cases = []
    buttons = (0, 1, 2, 3, 8, 0x10, 0x18, 0x1B)
    for y in (0, 1):
        ops = [o for t in buttons for h in buttons for o in S('pad %x %x' % (t, h | 0x4000), 'to 0 4', 'steps 0 1')]
        ops += S('pad 1b 1b', 'to 0 4', 'steps 0 2', 'pad 0 4000', 'top 0 0', 'to 0 4', 'steps 0 2', 'top 0 1', 'ui 0', 'to 0 4', 'steps 0 2',
                 'pad 8 0', 'to 0 4', 'steps 0 2')
        cases.append((MADE(y) + ops, None))
        cases.append((MADE(y) + B('menus 1 2') + S('top 0 1', 'pad 8 4000', 'to 0 4', 'steps 0 1'), None))
        cases.append((MADE(y) + B('menus 0 0') + S('pad 8 4000', 'to 0 4', 'steps 0 1'), None))
    startup_run.run(c, 'item_slot_pad', [(NORMAL, o, s) for o, s in cases], functions=PAD_FUNCTIONS, start=STARTS)


@test('item_slot_stops', sources=startup_run.SOURCES + ME)
def item_slot_stops(c):
    """What a slot stops at: what it reads through null."""
    cases = []
    made = MADE(0)
    for ops, at in ((('in 0 ffffffff 0', 'exec 0 0 0'), '42379c'), (('item 0 1', 'in 0 ffffffff 0', 'exec 0 8 8'), '4236bc'),
                    (('in 0 ffffffff 0', 'exec 0 9 9'), '4236ec'), (('in 0 ffffffff 0', 'to 0 0'), '423d14'),
                    (('in 0 ffffffff 0', 'to 0 8'), '423c0c'), (('in 0 ffffffff 0', 'to 0 a'), '2c00ac'),
                    (('in 0 ffffffff 0', 'to 0 1'), '2c00ac'), (('in 0 ffffffff 0', 'to 0 4'), '2c00ac'),
                    (('in 0 ffffffff 0', 'to 0 c'), '2c00ac'), (('rootless 0', 'to 0 1'), '423a48'),
                    (('ui none', 'in 0 8 0', 'exec 0 0 0'), '4237bc'), (('ui none', 'to 0 2'), '423b78'),
                    (('ui none', 'to 0 3'), '423db4')):
        cases.append((made + S(*ops), 'fault@' + at))
    for ops, at in ((B('finger 0 0 1') + S('in 0 ffffffff 0', 'exec 0 1 1'), '4233ec'), (B('finger 0 0 1') + S('ui none', 'exec 0 1 1'), '423440'),
                    (B('finger 0 0 1') + S('ui none', 'field 0 f4 1e', 'exec 0 2 2'), '42355c'),
                    (finger(100.0, 0.0, 2) + S('ui none', 'exec 0 3 3'), '4239bc'), (B('menus none') + S('exec 0 1 1'), '522958'),
                    (B('menus none') + S('exec 0 2 2'), '522958'), (B('menus none') + S('exec 0 3 3'), '522828'),
                    (B('menus none') + S('to 0 2'), '423b00'), (B('menus none') + S('exec 0 4 4'), '5228a4'),
                    (S('ui none', 'exec 0 4 4'), '423e48')):
        cases.append((made + ops, 'fault@' + at))
    startup_run.run(c, 'item_slot_stops', [(NORMAL, o, s) for o, s in cases], functions=[], start=STARTS)
