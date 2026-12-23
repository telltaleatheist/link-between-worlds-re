"""The buttons of the main game's menus (src/game/common/ui_touch_button.cpp; docs/game-menus.md, "The touch button") and what stands
beside them: a node's others, the dungeon map told to take no touches, a pin on the large map (map_parts.cpp) and the marks of the
fissures (fissure_marks.cpp), against the original in Unicorn ('rtb', tests/objects/startup_touch_button.py)."""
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
from test_layout_draw import BASE  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_touch_button.py', 'test_layout_anim.py', 'test_layout_draw.py', 'test_layout_build.py',
                                          'test_game_ui_setup.py')]
B = lambda *ops: ['rtb ' + o for o in ops]
# The sound system started, then the layouts' own start, with room for the menus' layouts.
SOUND = ['run', 'popen 5 1 5 0 0 0 0 0', 'pprep 100000', 'ssnd 0 0 1']
START = SOUND + [{'rtask 200000': 'rtask 600000'}.get(op, op) for op in BASE if op != 'run'] + [
    'rarc %x 1' % s for s in (GAME, FIELD)] + ['sm2s !', 'sid SE_S_DECIDE 7', 'sid SE_S_CANCEL 8']
STARTS = [START]
FLAGS = (0, 8, 4, 0x10, 0xC, 0x14, 0x20, 0x48, 0xFFFF)
FRAME = lambda: hold(COMMON, 'Cm_SelectFrame')             # nothing in it to touch
CHOICES = lambda: hold(FIELD, 'Gm_WarpChoices')
OK = 'new 1 0 ' + text('L_BtnOK_00')
TOUCH = [0x2BEA20, 132], [0x2BED28, 0x2BEDC8 - 0x2BED28], [0x2BEDE8, 24], [0x2BEE00, 0x2BEE74 - 0x2BEE00], [0x2BEE80, 40], [0x2BF2F0, 36], [0x2BF318, 64], [
    0x2BF3B0, 0x2BF4AC - 0x2BF3B0], [0x2BF4BC, 100], [0x2BF520, 0x2BF7E4 - 0x2BF520], [0x2C00C0, 20], [0x1B6BE4, 32], [0x1B6D20, 32]
DECIDE = [0x28BC54, 0x28BE38 - 0x28BC54], [0x28BE38, 0x28BF40 - 0x28BE38], [0x231488, 52]
TOGGLE = [0x2BF830, 0x2BF988 - 0x2BF830], [0x2BF98C, 136], [0x2BFA1C, 100], [0x2BFA98, 36], [0x2BFAC8, 80], [0x2BFB18, 44], [0x2BFB44, 76], [
    0x2BFB90, 96], [0x2BFBF0, 0x2BFEB4 - 0x2BFBF0]
# What the constructor fixes: its two tables, of members called straight and not by a table of the object's, and the numbers of
# states, 4 and even, that its copies of the tables go by.
fixed = lambda shown, exits, names: [(shown, 'failed'), (shown + 4, 'run'), (shown + 8, 'run'), (exits, 'held'), (exits + 0xC, 'failed'), *[
    (exits + 0x10 + 4 * i, 'run') for i in range(4)], (exits + 0x24, 'held'), (names, 'held')]
TOUCH_DEAD = fixed(0x2BEA5C, 0x2BF5E8, 0x2BF644)
# 0x002BF908 is the general "a pane or none" with none: its tests ask for the null it has just written
TOGGLE_DEAD = fixed(0x2BF86C, 0x2BFCB8, 0x2BFD14) + [(0x2BF918, 'held'), (0x2BF924, 'held'), (0x2BF928, 'failed')]
functions = lambda *groups: [(a, n) for g in groups for a, n in g]


def each_state(b, bits=FLAGS):
    """Every state with every flag, just touched and touched before, its animation going on and not."""
    return B(*[o for s in range(4) for f in bits for n in ((0, 1) if f & 8 else (0,)) for busy in (1, 0) for o in (
        'busy %x' % busy, 'in %x 0 0' % b, 'to %x %x' % (b, s), 'in %x %x %x' % (b, f, n), 'steps %x 2' % b)])


def changes(b, *also):
    """From every state to every state, and each state's frame with the machine in another."""
    return B(*[o for x in range(4) for y in range(4) for o in ('to %x %x' % (b, x), *also, 'in %x 1f8 3' % b, 'to %x %x' % (b, y))],
             *['exec %x %x %x' % (b, x, y) for x in range(4) for y in range(4)])


def slots(b, *more):
    """The slots a node has, in every state, with its bytes set and every flag of its input object's."""
    return B(*[o for s in range(4) for call in ('call %x 14', 'call %x 28', 'call %x 2c', 'call %x 34', *more) for on in (0, 1) for o in (
        'to %x %x' % (b, s), 'field %x 5c %x' % (b, on), *['field %x %x 1' % (b, a) for a in (0x5D, 0x5E, 0x5F)], 'in %x ffff 5' % b, call % b)])


def fingers(b, wait):
    """A finger put on it and let go of after its press has shown; at once; slid off while it shows and after; one that came from beside it."""
    s = lambda *ops: [o % b if '%' in o else o for o in ops]
    end = ['steps %x %x' % (b, wait)]
    down, on, off, up = s('finger %x 1 1', 'steps %x 1'), s('finger %x 1 0', 'steps %x 1'), s('finger %x 2 0', 'steps %x 1'), s('finger %x 0 0', 'steps %x 1')
    return B('put %x' % b, *down, *on * wait, *up, *end, *down, *up, *end, *down, *off, *end, *down, *on * wait, *off, *end, *on, *on, *up, *end)


@test('touch_button_states', sources=startup_run.SOURCES + ME)
def touch_button_states(c):
    """The button every page's are made from, what it shows noted: made; in every state with every touch and button, its animation going on
    and over; from every state to every state; its slots and what lets it be touched or not; touched, and pressed by its shortcut, for
    real; and what it stops at."""
    made = FRAME() + hold(GAME, 'Gm_CategoryBtn') + B('new 0', 'over 0 0', 'over 0 1', 'put 0')
    cases = [(START + FRAME() + B('new 0', 'steps 0 1', 'over 0 0', 'put 0') + each_state(0), None),
             (START + made + changes(0, 'field 0 5d 1') + changes(0, 'field 0 5d 0') + changes(0, 'field 0 5c 0'), None),
             (START + made + slots(0, *['do %x ' + a for a in ('2bee80', '2bee00', '2bf3b0', '2bede8')]), None),
             (START + made + fingers(0, 3) + B('log 0', 'steps 0 3'), None)]
    # by its shortcut, alone and with a finger, whatever state it is in, and its own mask alone counts
    pads = [o for f in (0, 0x48) for held in (0x1000, 0x1001, 1, 0) for now in (0x1000, 1) for o in (
        'to 0 0', 'in 0 %x 0' % f, 'pad 0 %x %x' % (now, held), 'steps 0 1', 'pad 0 0 %x' % held, 'steps 0 3')]
    cases.append((START + CHOICES() + B(OK, 'field 0 6c 1000', 'call 0 14', 'put 0', *pads, 'to 0 1', 'pad 0 1000 1000', 'steps 0 a', 'to 0 3',
                                      'pad 0 1000 1000', 'steps 0 3', 'call 0 34', 'pad 0 1000 1000', 'field 0 6c 0', 'call 0 14', 'pad 0 1000 1000'), None))
    for ops, at in ((('to 0 0',), '2bee48'), (('exec 0 0 0',), '2bf440'), (('exec 0 1 1',), '2bf4c8'), (('to 0 2',), '2bed3c'), (('to 0 3',), '2bf2f4'),
                    (('call 0 2c',), '1b6d24'), (('call 0 34',), '2c00ac'), (('do 0 2bee80',), '2bee98'), (('do 0 2bee00',), '2c00ac'),
                    (('do 0 2bf3b0',), '2c00ac'), (('over 0 0',), '2c00d8')):
        cases.append((START + FRAME() + B('new 0', 'in 0 ffffffff', *ops), 'fault@' + at))
    cases.append((START + B('new 0', 'field 0 5c 0', 'in 0 ffffffff', 'to 0 0', 'to 0 1'), None))   # not needed where it can't be touched
    cases += [(START + B('new 0', 'log 0', 'to 0 1'), 'notported@10beb4')]
    cases += [(START + ['rfill %x' % n] + B('new 0'), 'fault@' + at) for n, at in ((0x70, '2bf5c4'), (0xA0, '2bf5c4'), (0xF0, '2bf628'), (0x120, '10bee4'))]
    startup_run.run(c, 'touch_button_states', [(NORMAL, o, s) for o, s in cases], functions=functions(TOUCH), start=STARTS, dead=TOUCH_DEAD)


@test('touch_decide_button', sources=startup_run.SOURCES + ME)
def touch_decide_button(c):
    """The buttons of the player's own menus, a page's Items and Warp and a question's OK: made; pressed, let go of, slid off and by their
    shortcut, their layout compared at every step; each thing they show after each other, cut short and over; and what they stop at."""
    base = [hold(GAME, 'Gm_MainSystemBaseB') + B('new 1 0 ' + text(n)) for n in ('L_Item_00', 'L_Warp_00')]
    cases = [(START + b + fingers(0, 9) + B('field 0 6c 1000', 'call 0 14', 'pad 0 1000 1000', 'steps 0 4', 'call 0 2c', 'call 0 34'), None) for b in base]
    choices = START + CHOICES() + B(OK, 'put 0')
    cases += [(choices + fingers(0, 9) + fingers(0, 1), None), (choices + each_state(0, (0, 8, 4, 0x10, 0x20)), None),
              (choices + changes(0, 'steps 0 1') + changes(0, 'steps 0 14'), None)]
    shows = (0x40, 0x44, 0x48, 0x4C, 0x50)
    cases += [(choices + B(*[o for a in shows for z in shows for o in ('call 0 %x' % a, 'steps 0 %x' % n, 'call 0 54', 'call 0 %x' % z, 'call 0 54', 'steps 0 2')]),
               None) for n in (1, 0x14)]
    # its index and mode as none of those leaves them; its speed changed with an animation and without
    cases.append((choices + B(*[o for i in (0xFFFF, 0, 1, 2, 3, 0x7F) for m in (0, 2, 4, 0x102, 0x100) for o in (
        'call 0 44', 'steps 0 1', 'field 0 62 %x' % i, 'field 0 60 %x' % m, 'call 0 54', 'call 0 4c', 'speed 0 3f000000', 'steps 0 1')]), None))
    cases.append((START + CHOICES() + B(OK, 'speed 0 40000000', 'call 0 44', 'speed 0 40000000', 'steps 0 2', 'speed 0 c0000000', 'steps 0 3', 'field 0 62 ffff', 'speed 0 0',
                                      'field 0 6c 0', 'call 0 14', 'steps 0 1', 'field 0 6c 800', 'call 0 14', 'call 0 34'), None))
    new = START + CHOICES() + B(OK)
    cases += [(new + B('field 0 62 0', 'bare 0', 'call 0 54'), 'fault@28bc84'), (new + FRAME() + B('field 0 62 0', 'over 0 2', 'call 0 54'), 'fault@28bc98'),
              (new + FRAME() + B('field 0 62 0', 'field 0 68 2', 'speed 0 0'), 'fault@2314b8'), (new + B('in 0 ffffffff', 'call 0 34'), 'fault@2bf3e4'),
              (new + B('field 0 5c 0', 'field 0 6c 1', 'in 0 ffffffff', 'call 0 14'), 'fault@28bc6c'),
              (START + CHOICES() + B('new 1 0 ' + text('L_BtnNo_00')), 'fault@168148')]
    cases += [(START + CHOICES() + ['rfill %x' % n] + B(OK), 'fault@' + at) for n, at in ((0x210, '168110'),)]
    startup_run.run(c, 'touch_decide_button', [(NORMAL, o, s) for o, s in cases], functions=functions(DECIDE, ([0x2BF3DC, 16],)), start=STARTS)


@test('toggle_button', sources=startup_run.SOURCES + ME)
def toggle_button(c):
    """The one turned on and off that the field map's glass and the Maiamai map's switch are made from, what it shows noted: made; on and off
    in every state with every touch, its animation going on and over; from every state to every state; its slots; turned on and off by
    a finger and by the game; and what it stops at."""
    made = START + FRAME() + hold(GAME, 'Gm_CategoryBtn') + B('new 2', 'over 0 0', 'over 0 1', 'put 0')
    cases = [(made + B('field 0 5d %x' % on) + each_state(0), None) for on in (0, 1)]
    cases += [(made + changes(0, 'field 0 5d %x' % on, 'field 0 5e %x' % up), None) for on in (0, 1) for up in (0, 1)]
    cases.append((made + changes(0, 'field 0 5c 0', 'field 0 5d 80', 'field 0 5e 80'), None))
    cases.append((made + slots(0, *['do %x ' + a for a in ('2bf8d4 0', '2bf8d4 1', '2bf950 0', '2bf950 1', '2bf908', '2bf830')]), None))
    cases.append((made + fingers(0, 3) + fingers(0, 3) + B('do 0 2bf8d4 1') + fingers(0, 2) + B('do 0 2bf908', 'finger 0 1 1', 'log 0', 'steps 0 3'), None))
    for ops, at in ((('to 0 0',), '2bfa2c'), (('exec 0 0 0',), '2bfb68'), (('exec 0 1 1',), '2bfb9c'), (('to 0 2',), '2bf998'), (('to 0 3',), '2bfa9c'),
                    (('call 0 2c',), '2bf938'), (('call 0 34',), '2c00ac'), (('do 0 2bf8d4 1',), '2c00ac'), (('do 0 2bf950 1',), '2c00ac'),
                    (('do 0 2bf908',), '2bf914')):
        cases.append((START + B('new 2', 'in 0 ffffffff', *ops), 'fault@' + at))
    cases.append((START + B('new 2', 'field 0 5c 0', 'in 0 ffffffff', 'to 0 0', 'to 0 1'), None))
    cases += [(START + ['rfill %x' % n] + B('new 2'), 'fault@' + at) for n, at in ((0x70, '2bfc94'), (0xF0, '2bfcf8'), (0x120, '10bee4'))]
    startup_run.run(c, 'toggle_button', [(NORMAL, o, s) for o, s in cases], functions=functions(TOGGLE), start=STARTS, dead=TOGGLE_DEAD)


@test('menu_button_users', sources=startup_run.SOURCES + ME)
def menu_button_users(c):
    """A node's others taken out again, first, last, twice there and not there, under the node or not; the dungeon map told to take no
    touches; and a pin stood on the large map."""
    nodes = START + ['ranim node 0'] + ['ranim node 3'] * 7
    cases = []
    for parent in (0, 0xFF):
        for n in range(8):
            for under in (0, 1):
                ops = B('others %x' % parent, 'oin %x' % under, *['oadd %x' % (1 + k) for k in range(min(n, 7))])
                outs = {1, min(n, 7) or 1, 7, max(1, n // 2)}
                cases += [(nodes + ops + B(*['orem %x' % k for k in ([k] + ([] if under else [k]))]), None) for k in sorted(outs) if k <= n or not (under and parent == 0)]
    cases.append((nodes + B('others 0', 'oin 0', 'oadd 1', 'oadd 2', 'oadd 1', 'oadd 3', 'oadd 1', 'orem 1', 'orem 1', 'orem 3', 'orem 1', 'orem 1'), None))
    two = START + FRAME() + B('new 0', 'new 0')
    cases.append((two + B(*[o for f in (0, 0xFFFF, 0x48) for o in ('field 0 5c 1', 'in 0 %x 7' % f, 'in 1 %x 1' % f, 'dmap 0 1 0', 'dmap 1 1 0')]), None))
    cases += [(two + B('dmap 0 1 %x' % how), 'fault@' + at) for how, at in ((1, '2bf384'), (2, '2bf38c'), (3, '2bf3bc'), (4, '2bf3bc'))]
    pin = START + hold(FIELD, 'Gm_Pin', *['TouchOn', 'Take', 'Red', 'Blue', 'TouchOnStoL', 'Stick'])
    cases.append((pin + B(*['pin 0 %x %x 0' % (f, p) for f in (0, 0xFFFF, 0x40, 0x3F) for p in (0, 1)]) + ['ranim step 0', 'ranim update 0'], None))
    cases.append((pin + B('pin 0 0 1 1'), 'fault@2c0080'))
    startup_run.run(c, 'menu_button_users', [(NORMAL, o, s) for o, s in cases], functions=[
        (0x14D02C, 200), (0x2BF358, 88), (0x2C0044, 100)], start=STARTS, dead=[
        # the search's first look takes the odd one alone, so it never goes round; what it found is not below 0; the four floors by number
        (0x14D078, 'held'), (0x14D0B0, 'held'), (0x2BF374, 'failed')])


def bits(v):
    return '%x' % struct.unpack('<I', struct.pack('<f', v))[0]


@test('fissure_marks', sources=startup_run.SOURCES + ME)
def fissure_marks(c):
    """The fissures' marks: put down in both sizes, more than there is room for, written in the set of meshes not drawn, more of one size than a
    mesh holds, let go of and put down again; their color all the way round and at phases of every kind; an attribute's constant
    of every number of values, over a constant and over an array; and what they stop at."""
    r = random.Random(440)
    place = lambda: '%s %s' % (bits(r.uniform(-200, 200)), bits(r.uniform(-200, 200)))
    some = ['madd %s %x' % (place(), k & 1) for k in range(9)]
    run = ['run']
    cases = [(run + B('mnew 2 2', 'mstep', 'mbuild', *some, 'mstep', 'mbuild', 'mstep', 'mbuild', 'mset blend 3e800000', 'mstep', 'mclear', 'mstep', 'mbuild', *some[::-1],
                      'mbuild', 'mstep', 'mclear', 'mclear'), None),
             (run + B('mnew 2 2', *['madd %s %x' % (place(), k % 3 == 0) for k in range(118)], 'mbuild', 'mbuild', 'mstep', 'mclear', *some, 'mbuild'), None),
             (run + B('mnew 0 1', 'mbuild', *some[::2], 'mbuild'), 'fault@2c0c1c'), (run + B('mnew 0 0', 'mbuild', *some, 'mstep'), None),
             (run + B('mnew 1 0', 'mbuild', 'mbuild', *some[::2], 'mstep', 'mset symbol 5', 'mstep', 'mset symbol 0', 'mbuild'), 'fault@2c0c1c'),
             (run + B('mnew 1 1', *some[::2], 'mbuild', 'mstep', 'mset symbol 5', 'mstep', 'mbuild', 'mset symbol b', 'mbuild', 'mstep'), None),
             (run + B('mnew 2 2', 'madd 0 0 2', 'mbuild'), 'fault@2c0c1c'), (run + B('mnew 2 2', 'madd 0 0 ffffffff', 'mbuild'), 'fault@2c0c1c'),
             (run + B('mnew 2 2', 'mset gone 2', 'mbuild'), 'fault@2c0b84'), (run + B('mnew 2 2', *some, 'mset gone 1', 'mstep'), 'fault@1138f4'),
             (run + B('mnew 2 2', 'mset nofree 0', 'madd 0 0 0'), 'fault@10f1e4')]
    odd = ['0', '80000000', '7f800000', 'ff800000', '1', '80000001', '7f7fffff', '7fc00000']
    cases.append((run + B('mnew 2 2', *['madd %s %s %x' % (a, b, k) for a in odd for b in odd[:4] for k in (0, 1, 7)], 'mset count 74', 'madd 0 0 1', 'mset count 80000000',
                          'madd 0 0 1', 'mset count 0', 'mstep'), None))
    phases = [bits(k / 64.0) for k in range(-2, 130)] + [bits(r.uniform(-1e3, 1e3)) for _ in range(40)] + ['4f000000', 'cf000000', '5f000000', '7e000000'] + odd
    cases.append((run + B('mnew 2 2', 'madd 0 0 0', *[o for p in phases for o in ('mset phase ' + p, 'mstep')],
                          *[o for v in odd + ['3f000000', '40000000'] for o in ('mset blend ' + v, 'mstep')]), None))
    consts = [o for g in range(12) for n in (0, 1, 2, 3, 4, 5, 0xFF) for o in ('mconst 0 %x %x %s' % (g, n, ' '.join(bits(r.uniform(-9, 9)) for _ in range(4))),)]
    cases.append((run + B('mnew 1 1', *consts, *[o for g in range(12) for o in ('marray 1 %x' % g, 'mconst 1 %x 4 1 2 3 7fc00000' % g)]), None))
    cases.append((run + B('mnew 1 1', 'mconst 0 c 4 1 2 3 4'), 'ours@112ed4'))
    startup_run.run(c, 'fissure_marks', [(NORMAL, o, s) for o, s in cases], functions=[
        (0x2C0938, 0x2C0A90 - 0x2C0938), (0x2C0AEC, 72), (0x2C0B34, 0x2C0CE8 - 0x2C0B34), (0x2C0CF4, 0x2C0E28 - 0x2C0CF4), (0x112EA0, 0x94)], start=[run], dead=[
        # every mesh of the set has just been emptied, and holds 29 at most: the smaller of the two bounds is the one met
        (0x2C0C24, 'held'),
        # no free mark: putting it in the list has gone through null by then
        (0x2C0D54, 'held')])
