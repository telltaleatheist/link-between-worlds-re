"""A cell of the Items page, the picture dragged from it and the picture of an item both hold (ui_item_cell.cpp, ui_item_icon.cpp;
docs/game-menus.md, "Items"), against the original in Unicorn on the player's own layouts ('ritem', tests/objects/startup_item_cell.py)."""
import os
import random
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_layout_anim import hold, text  # noqa: E402
from test_layout_build import COMMON, FIELD, GAME  # noqa: E402
from test_touch_button import START, STARTS  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_item_cell.py', 'test_touch_button.py', 'test_layout_anim.py', 'test_layout_draw.py',
                                          'test_layout_build.py', 'test_game_ui_setup.py')]
B = lambda *ops: ['ritem ' + o for o in ops]
PAGE = lambda: hold(GAME, 'Gm_MainSystemItemB')
bits = lambda v: '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
NAN = '7fc00000'
# What is held: the page's layout (holder 0), Link with a level of everything, no menu; then a cell (node 0, holders 1 and 2).
SETUP = lambda: PAGE() + B('inits', 'link ok', 'menus 1 0')
CELL = lambda i=0: B('new 0 0 ' + text('L_ItemPanel_%02d' % i))
DRAG = lambda: B('new 1 0 ' + text('L_Drag_00'))
# The constructors without their tables of words.
CELL_FUNCTIONS = [(0x421D88, 0x421E00 - 0x421D88), (0x4220F0, 0x422298 - 0x4220F0), (0x422298, 0x4226A0 - 0x422298),
                  (0x422704, 0x42288C - 0x422704), (0x31BE60, 0x31BEC0 - 0x31BE60)]
DRAG_FUNCTIONS = [(0x4228BC, 0x422CC4 - 0x4228BC), (0x422CC4, 0x4230A0 - 0x422CC4), (0x42311C, 0x423158 - 0x42311C), (0x2324FC, 0x20), (0x522958, 0x5229AC - 0x522958), (0x68C794, 0x68C7D8 - 0x68C794),
                  (0x688C34, 0x688CA0 - 0x688C34)]
ICON_FUNCTIONS = [(0x31B220, 0x31B338 - 0x31B220), (0x31B348, 0x31B390 - 0x31B348), (0x31B6A0, 0x31B7C8 - 0x31B6A0),
                  (0x31BC9C, 0x31BCAC - 0x31BC9C), (0x31BD08, 0x31BDAC - 0x31BD08), (0x31BDE4, 0x31BE5C - 0x31BDE4), (0x31BEC0, 0x31BF10 - 0x31BEC0), (0x31BFA0, 0x31C000 - 0x31BFA0),
                  (0x31C00C, 0x31C05C - 0x31C00C), (0x537C00, 0x537C3C - 0x537C00)]
SWAP_FUNCTIONS = [(0x421E00, 0x4220EC - 0x421E00), (0x3FF8D0, 0x3FF904 - 0x3FF8D0)]
# The builders fix the number of states: their loops' other ways, and a heap with no room where the constructor has just tested it.
dead = lambda *at: [(a, 'run') for a in at]


def states(node, count, flags=(0, 8, 0x40, 0x48, 0xFFFF)):
    """Every state's frame with every flag of the input object's, the touch just begun or older, then on for two frames."""
    return B(*[o for s in range(count) for f in flags for n in ((0, 1) if f & 8 else (0,)) for o in (
        'to %x %x' % (node, s), 'in %x %x %x' % (node, f, n), 'steps %x 2' % node)])


def changes(node, *also):
    return B(*[o for x in range(5) for y in range(5) for o in ('to %x %x' % (node, x), *also, 'to %x %x' % (node, y))],
             *['exec %x %x %x' % (node, x, y) for x in range(5) for y in range(5)])


@test('item_cell_states', sources=startup_run.SOURCES + ME)
def item_cell_states(c):
    """A cell of the page: made; brought in, shown and taken out by its node's own steps, chosen or not and with its way in and out
    at once or not; every state's frame with every touch; from every state to every state; its animations run to their ends;
    and what it stops at."""
    made = START + SETUP() + CELL() + B('put 0 0 0')
    life = lambda chosen, now: B('field 0 e3 %x' % chosen, 'field 0 e2 %x' % now, 'put 0 0 1', 'steps 0 30', 'call 0 28', 'field 0 e2 %x' % now,
                                 'put 0 3 4', 'steps 0 30')
    cases = [(made + life(k, n) + (life(k, 0) if n else []), None) for k in (0, 1) for n in (0, 1)]
    cases += [(made + B('call 0 14', 'call 0 24', 'put 0 3 3', 'field 0 e3 %x' % k) + states(0, 5, (0, 8, 0x48, 0xFFFF) if k else (0, 8, 0x40)), None) for k in (0, 1)]
    cases += [(made + B('call 0 24', 'field 0 e3 %x' % k) + changes(0, 'steps 0 1'), None) for k in (1,)]
    ends = lambda s, k: B('field 0 e3 %x' % k, 'to 0 %x' % s, 'steps 0 30')
    cases += [(made + B('call 0 14', 'call 0 24', 'put 0 3 3') + ends(s, k), None) for s, k in ((2, 0), (4, 0), (4, 1), (1, 0))]
    cases += [(made + B('call 0 24', 'log 0', 'put 0 3 3', 'steps 0 3'), None), (made + B('log 0', 'call 0 24'), 'notported@10beb4')]
    long = START + SETUP() + ['ritem rename 0 %s %s' % (text('L_ItemPanel_00'), text('L_ItemPanel_00_long'))]
    cases += [(long + B('new 0 0 ' + text('L_ItemPanel_00_long'), 'put 0 3 3', 'call 0 24', 'steps 0 2'), None)]
    cases += [(made + B('to 0 0', *[o for s in (0, 1) for f in (8,) for o in ('to 0 %x' % s, 'in 0 %x 0' % f, 'exec 0 %x %x' % (s, s))],
                        'call 0 34', 'call 0 24', 'call 0 28'), None)]
    for ops, at in ((('in 0 ffffffff 0', 'exec 0 0 0'), '422248'), (('in 0 ffffffff 0', 'exec 0 1 1'), '422278'),
                    (('bare 0', 'call 0 24'), None)):
        if at:
            cases.append((made + B(*ops), 'fault@' + at))
    cases += [(START + SETUP() + ['rfill %x' % n] + CELL(), 'fault@' + at) for n, at in ((0x820, '4225a4'), (0x880, '4225ec'))]
    cases += [(START + PAGE() + B('new 0 0 ' + text('L_NoSuch_00')), 'fault@168148')]
    cases += [(START + SETUP() + ['rfill %x' % n] + CELL(), 'fault@168110') for n in (0x100,)]
    startup_run.run(c, 'item_cell_states', [(NORMAL, o, s) for o, s in cases], functions=CELL_FUNCTIONS, start=STARTS, dead=[
        # a member called by the table's own words is never a virtual one
        (0x421DB8, 'failed'), (0x421DBC, 'run'), (0x421DC0, 'run'),
        # a name is found in a pane before it is measured, and no pane's is that long
        (0x4223BC, 'failed'), (0x4223C0, 'run'), (0x4223C8, 'failed'), (0x4223CC, 'run'),
        # the number of states the builder copies its tables and names by: five, odd
        (0x422520, 'failed'), (0x4225D0, 'held'), (0x4225DC, 'held'), (0x4225F4, 'held'), (0x422630, 'held'), (0x42264C, 'held'),
        (0x422670, 'failed'), (0x422674, 'failed')])


@test('item_icon_items', sources=startup_run.SOURCES + ME)
def item_icon_items(c):
    """The picture of every item at every level and at none, shown or left as it is, and of each bottle holding each thing; with no
    Link; put as chosen and not; hidden, shown and set up again; taken apart; and what it stops at."""
    made = START + SETUP() + CELL()
    cases = [(made + B(*['number %x' % (i & 0xFFFFFFFF) for i in range(-1, 0x30)]), None)]
    for lo in range(0, 0x20, 8):
        ops = []
        for i in range(lo, lo + 8):
            for level in (1, 2, 3, 4, 5, 0, 2):
                ops += ['level %x %x' % (i, level), 'icon 0 %x %x' % (i, level == 5), 'icon 0 %x 1' % i]
        cases.append((made + B(*ops), None))
    cases.append((made + B(*[o for i in (0x20, 0x21, 0x22, 0x2C, 0xFFFFFFFF, 0x2D) for o in ('icon 0 %x 0' % i, 'icon 0 %x 1' % i)]), None))
    cases.append((made + B(*[o for i in (0, 1) for level in (0x21, 0x100, 0xFFFFFFFF) for o in ('level %x %x' % (i, level), 'icon 0 %x 0' % i)]), None))
    bottles = []
    for bottle in range(5):
        for content in list(range(16)) + [0x100]:
            bottles += ['level %x 1' % (0x12 + bottle), 'bottle %x %x' % (bottle, content), 'icon 0 %x 0' % (0x12 + bottle),
                        'number %x' % (0x12 + bottle)]
        bottles += ['level %x 0' % (0x12 + bottle), 'icon 0 %x 0' % (0x12 + bottle), 'number %x' % (0x12 + bottle)]
    cases.append((made + B(*bottles), None))
    cases.append((made + B('link none', 'icon 0 1 0', 'icon 0 1 1', 'link ok', 'level 1 1', 'icon 0 1 0', 'link nobody', 'icon 0 40 0'), None))
    cases.append((made + B('level 0 1', 'icon 0 0 0', *[o for k in (0, 1, 1, 0) for o in ('on 0 %x' % k, 'show 0 %x' % k, 'steps 0 1')],
                           'setup 0 0 ' + text('L_ItemPanel_01'), 'put 0 3 3', 'steps 0 3', 'drop 0'), None))
    for ops, at in ((('link none', 'icon 0 12 0'), '537c00'), (('link nobody', 'icon 0 12 0'), '537c24'), (('link nobody', 'icon 0 1 0'), '55697c'),
                    (('link nobody', 'number 12'), '537c24')):
        cases.append((made + B(*ops), 'fault@' + at))
    cases.append((made + B('level 0 1', 'nopane 0', 'icon 0 0 0', 'show 0 1', 'noicon 0', 'icon 0 0 0'), None))
    cases += [(made + B('iput 0 1 1', 'level 0 1', 'icon 0 0 0', 'drop 0'), None),
              (made + B('iput 0 1 1', 'level 0 1', 'level 1 1', 'icon 0 0 0', 'icon 0 1 0', 'on 0 1', 'drop 0'), None)]
    cases += [(made + B('iput 0 1 1', 'level 0 1', 'icon 0 0 0', 'latedrop 0 %x %x' % (v, on)), None) for v in (0, 2, 8, 0x10) for on in (0, 1)]
    cases += [(made + B('noicon 0') + ['rfill %x' % n] + B('setup 0 0 ' + text('L_ItemPanel_01')), 'fault@168110') for n in (0x40,)]
    startup_run.run(c, 'item_icon_items', [(NORMAL, o, s) for o, s in cases], functions=ICON_FUNCTIONS, start=STARTS, dead=[
        # the two animations the builder made room for
        (0x31B300, 'failed'),
        # a level's picture is never past the pictures of the mask it was counted in
        (0x31B778, 'held'),
        # a bottle's contents are asked only for the five bottles
        (0x537C1C, 'held')])


@test('item_drag_states', sources=startup_run.SOURCES + ME)
def item_drag_states(c):
    """The picture dragged from a cell: made; in every state and from each to each; picked up under the finger, flown back to its
    cell, dropped and left to its animation, with no finger and with no menu; hidden; the steps it takes toward a place; and what
    it stops at."""
    made = START + SETUP() + DRAG() + B('menus 1 0', 'put 0 0 0', 'level 0 1', 'icon 0 0 0')
    places = lambda x, y, tx, ty: B('finger %s %s 1' % (bits(x), bits(y)), 'field 0 ac %s' % bits(tx), 'field 0 b0 %s' % bits(ty))
    fly = lambda x, y, tx, ty: places(x, y, tx, ty) + B('to 0 1', 'steps 0 2', 'to 0 2', 'steps 0 18', 'to 0 1', 'to 0 3', 'steps 0 18')
    cases = [(made + B('call 0 14', 'call 0 24', 'put 0 3 3') + fly(*at), None) for at in ((10, -20, -100, 90), (0.25, 0.5, 0, 0), (-160, 120, -159, 119.5))]
    cases += [(made + changes(0, 'steps 0 1'), None)]
    cases += [(made + B('put 0 3 3') + places(30, 40, -50, -60) + B('finger %s %s 0' % (bits(30), bits(40)), 'to 0 1', 'steps 0 1', 'to 0 3', 'steps 0 20',
                                                   'menus 0 0', 'to 0 1', 'steps 0 1', 'to 0 3', 'steps 0 2'), None)]
    cases += [(made + B('put 0 3 3', 'menus 1 %x' % w, 'finger %s %s %x' % (bits(5), bits(6), f), 'to 0 1', 'steps 0 1', 'to 0 3', 'steps 0 1'), None)
              for w in (1, 3) for f in (1, 2, 3, 0x100)]
    over = lambda s, l, f: B('put 0 3 3', 'to 0 1', 'anim 0 0 %s %x %s' % (s, l, bits(f)), 'exec 0 1 1')
    cases += [(made + over(bits(s), l, f), None) for s in (1, -1, 0) for l in (0, 1) for f in (0, 1, 1000)]
    cases += [(made + B('put 0 3 3', 'to 0 1', 'anim 0 0 %s 0 0' % NAN, 'exec 0 1 1'), None)]
    nan = B('field 0 ac ' + NAN, 'field 0 b0 ' + NAN, 'finger %s %s 1' % (NAN, NAN), 'to 0 1', 'to 0 2', 'steps 0 3', 'to 0 3', 'steps 0 3')
    cases += [(made + B('put 0 3 3') + nan, None)]
    cases += [(made + B('log 0', 'call 0 24', 'put 0 3 3', 'steps 0 3'), None)]
    cases += [(made + B('to 0 3', 'call 0 28', 'call 0 34', 'call 0 14', 'call 0 28', 'call 0 24', 'steps 0 3', 'field 0 b4 7f'), None)]
    for ops, at in ((('bare 0', 'to 0 0'), '4229a8'), (('rootless 0', 'to 0 1'), '3ffe74'), (('menus none', 'exec 0 1 1'), '522958'),
                    (('menus none', 'exec 0 2 2'), '522958'), (('rootless 0', 'to 0 3', 'exec 0 3 3'), '422ae8')):
        cases.append((made + B(*ops), 'fault@' + at))
    cases += [(START + SETUP() + ['rfill %x' % n] + DRAG(), 'fault@' + at) for n, at in ((0x100, '168110'), (0x540, '422e34'), (0x590, '422e78'))]
    r = random.Random(450)
    odd = [0.0, -0.0, 1.0, -1.0, float('inf'), float('-inf'), 0.5, 2.0, 32.0, 100.0]
    some = [bits(v) for v in odd] + [NAN, 'ffc00000', '1', '80000001']
    pick = lambda: r.choice(some) if r.random() < 0.4 else bits(r.uniform(-40, 40))
    chases = ['chase %s %s %s %s %s' % (pick(), pick(), r.choice([bits(0.4), bits(0.25), pick()]), r.choice([bits(1), pick()]),
                                        r.choice([bits(32), pick()])) for _ in range(500)]
    chases += ['step %s %s %s' % (pick(), pick(), pick()) for _ in range(500)]
    cases.append((START + B(*chases), None))
    startup_run.run(c, 'item_drag_states', [(NORMAL, o, s) for o, s in cases], functions=DRAG_FUNCTIONS, start=STARTS, dead=[
        # a member called by the table's own words is never a virtual one
        (0x4228EC, 'failed'), (0x4228F0, 'run'), (0x4228F4, 'run'),
        # the animation asked about is one of the two the constructor made room for
        (0x422C50, 'failed'), (0x422C54, 'failed'),
        # the number of states the builder copies its tables and names by: five, odd
        (0x422E5C, 'held'), (0x422E68, 'held'), (0x422E80, 'held'), (0x422EBC, 'held'), (0x422ED8, 'held'),
        (0x422F00, 'failed'), (0x422F04, 'failed'),
        # the top of a stack that is not empty is within it
        (0x522970, 'failed'), (0x522974, 'failed'), (0x522978, 'held')])


@test('item_cell_swap', sources=startup_run.SOURCES + ME)
def item_cell_swap(c):
    """Two cells changing places, as the page's are (each followed by its cursor), again and back, with their roots somewhere else
    first; with one drawn last, with no pane of its name among its parent's, with one in no pane; and what it stops at."""
    four = START + PAGE() + B('inits', 'link ok') + CELL(0) + CELL(1) + CELL(2) + CELL(19)
    moved = B(*[o for i in range(4) for o in ('move %x %s %s' % (i, bits(10 * i), bits(-7 * i)),)])
    steps = B('call 0 14', 'call 0 24', 'steps 0 1')
    renamed = lambda to: ['ritem rename 0 %s %s' % (text('L_ItemPanel_00'), text(to))]
    cases = [(four + moved + B('swap 0 1', 'swap 0 1', 'swap 2 3', 'swap 3 0', 'swap 1 2', 'swap 0 2') + steps, None),
             (four + moved + B('loose 1', 'swap 0 1', 'swap 1 0'), None),
             (four + B('last 0', 'swap 0 1', 'swap 1 0', 'last 1', 'swap 1 2', 'swap 2 1'), None),
             (four + B('last 1', 'swap 0 1', 'swap 1 0'), None)]
    cases += [(four + renamed(to) + B('swap 0 1', 'swap 1 0'), None) for to in ('zz', 'L_ItemPanel_0', 'L_ItemPanel_00_')]
    cases += [(four + B('rootless 1', 'swap 0 1', 'swap 1 0'), None), (four + B('bare 1', 'swap 0 1'), 'fault@421e24'),
              (four + B('bare 0', 'swap 0 1'), 'fault@421e18'), (four + B('next 0 1', 'swap 0 1'), 'fault@112370'),
              (four + B('next 1 0', 'swap 0 1'), 'fault@112370'), (four + B('swap 0 0'), 'fault@111efc')]
    startup_run.run(c, 'item_cell_swap', [(NORMAL, o, s) for o, s in cases], functions=SWAP_FUNCTIONS, start=STARTS, dead=[
        # a parent has the child that named it
        (0x421EE0, 'held'), (0x421FB4, 'held'),
        # a cell's name is its own buffer, never a pane's, and is compared no further than its 15 characters
        (0x421F34, 'held'), (0x421F64, 'failed'), (0x422008, 'held'), (0x422038, 'failed')])

