import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools'), _HERE):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import BASE  # noqa: E402
from test_layout_build import COMMON, pane_block, pat  # noqa: E402

NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
ME = ['tests/differential/test_message_window.py', 'tests/differential/test_game_ui_setup.py']
UI = BASE + ['brec 1 LanguageBoot.szs', 'rmsg', 'rgui', 'rzput room 0']
FUNCTIONS = [(0x00111EF0, 44), (0x00168100, 228), (0x0017A520, 360), (0x002313DC, 104), 
             (0x0023248C, 112), (0x00254ECC, 12), (0x00254EFC, 368), (0x002C00D4, 160), 
             (0x002C0294, 48), (0x002DF790, 124), (0x003FF904, 32), (0x0040449C, 100), 
             (0x0041F7CC, 16), (0x0041F7DC, 16), (0x004258DC, 120), (0x004259EC, 24), (0x00425D24, 1384), 
             (0x00428AB4, 12), (0x00441330, 1508), (0x0047353C, 488), (0x00487AFC, 260), 
             (0x00488234, 2192), (0x004B948C, 156), (0x004B98C8, 104), (0x004B9930, 40), 
             (0x0066C19C, 324), (0x0066C748, 324)]

def _run(*spans):
    return [(a, 'run') for lo, hi in spans for a in range(lo, hi + 4, 4)]


def _is(kind, *at):
    return [(a, kind) for a in at]


# Read from the original's code, what no input can make it do:
DEAD = (
    # the four inner writers are put in an array with room for four
    _is('held', 0x0017A648) +
    # the pane just found not null, looked at again
    _is('held', 0x002C0104, 0x002C0124) +
    # the holder's block plus 4 is never 0, and with no block the disposer's write has faulted by then
    _is('held', 0x002DF7C0, 0x002DF7E0) +
    # six states, a number in the code: more than none, an even count, more than one
    _is('held', 0x00425F54, 0x00425F78, 0x00425FB0, 0x004415D4, 0x004415F8, 0x00441630, 0x00488788, 0x004887AC, 0x004887E4) +
    _is('failed', 0x00425F60, 0x004415E0, 0x00488794) +
    _run((0x00425F64, 0x00425F70), (0x004415E4, 0x004415F0), (0x00488798, 0x004887A4)) +
    # a text's end is found at 0x40000 or before: the loop above ends past it
    _is('failed', 0x0016819C, 0x00441434) +
    # the system's window leaves its name plate as the constructor cleared it
    _is('failed', 0x004886F4))
# A handler that is a virtual function: the 3DS compiler's encoding of one (bit 0 of its second word), which no table here
# has and ours, tables of C++ member pointers, cannot hold
VIRTUAL_HANDLERS = _is('failed', *[a + d for a in (0x0066C19C, 0x0066C748) for d in (0x3C, 0x5C, 0x100, 0x120)]) + _run(
    *[(a + lo, a + hi) for a in (0x0066C19C, 0x0066C748) for lo, hi in ((0x40, 0x44), (0x60, 0x64), (0x104, 0x108), (0x124, 0x128))])
# A root pane named N_Window_00 would be put under a pane of its own tree, and no walk of the tree would end
ROOT_MOVED = _is('failed', 0x00487B74, 0x00487B78)
# The texts and the table of jumps between the code, which are not code
TEXTS = _run((0x00255058, 0x00255058), (0x00255060, 0x00255068), (0x00426108, 0x0042610C), (0x00426114, 0x0042612C),
             (0x0042613C, 0x00426144), (0x0042614C, 0x00426160), (0x00426168, 0x00426178), (0x0042626C, 0x00426274),
             (0x0042627C, 0x00426284), (0x00441744, 0x0044177C), (0x004418D4, 0x00441910), (0x004735E4, 0x00473648),
             (0x00473700, 0x0047370C), (0x00473714, 0x00473720), (0x004885E4, 0x004885F0), (0x004885F8, 0x00488600),
             (0x00488610, 0x0048866C), (0x00488674, 0x0048867C), (0x00488A44, 0x00488A4C), (0x00488A58, 0x00488AC0))
# Each handler and slot not ported, as (op, the address it stops at): a wrong address would name another.
NOT_PORTED = [
    ('b 0 0', 0x00425B24), ('b 1 0', 0x0042599C), ('b 0 2', 0x00425BCC), ('b 1 2', 0x00425B48), ('b 0 3', 0x00425BAC),
    ('b 1 3', 0x00425A04), ('b 2 3', 0x00425B94), ('b 0 4', 0x00425A34), ('b 1 4', 0x00425954),
    ('B 0 1', 0x00440F34), ('B 1 1', 0x00440D04), ('B 2 1', 0x00440F14), ('B 0 2', 0x004411D0), ('B 1 2', 0x00440E6C),
    ('B 0 3', 0x004411F4), ('B 1 3', 0x00440FD0), ('B 0 4', 0x00440F20), ('B 0 5', 0x00440EE8), ('B 1 5', 0x00440C18),
    ('w 0 1', 0x00487EE0), ('w 0 2', 0x00487C78), ('w 1 2', 0x004877DC), ('w 1 3', 0x00487C00), ('w 0 4', 0x00487E74),
    ('w 0 5', 0x00487EB0), ('w 1 5', 0x0048798C)]
SLOTS = [('w 14', 0x00473468), ('w 24', 0x004878F8), ('w 28', 0x00473148), ('w 2c', 0x00487A88), ('w 30', 0x00487A0C),
         ('w 34', 0x00441298), ('i 14', 0x002313C4), ('i 24', 0x00254E90), ('i 28', 0x00254E18), ('i 34', 0x00254ED8),
         ('b 34', 0x00425CC8)]


SYSTEM, PLAIN, BUTTON = 'Cm_MessageWindowSystemT', 'Cm_MessageWindowNomalT', 'Cm_MessageWindowBtn'


def named(layout, pane, name):
    """A change to a layout of the player's: its pane `pane` named `name` instead."""
    return pat(COMMON, layout, pane_block(COMMON, layout, pane) + 0xC, name.encode().ljust(0x18, b'\0'))


def kind_of(layout, pane, kind):
    return pat(COMMON, layout, pane_block(COMMON, layout, pane), kind)


def hidden(layout, pane):
    return pat(COMMON, layout, pane_block(COMMON, layout, pane) + 8, b'\0')


# The heap's room before each of the window's own blocks, as the first of its class is made, and where the original then
# writes through null
ROOMS = [(0x0, 'fault@10da88'), (0x28, 'fault@4b9974'), (0x19C, 'fault@1673e4'), (0x224, 'fault@1673e4'),
         (0x634, 'fault@1673e4'), (0x6BC, 'fault@1673e4'), (0xA7F8, 'fault@254ecc'), (0xA84C, 'fault@168110'),
         (0xAA6C, 'fault@2c00d8'), (0xAA9C, 'fault@4415b0'), (0xAB0C, 'fault@441614'), (0xAB4C, 'fault@10bee4'),
         (0xB140, 'fault@2c00d8'), (0xB170, 'fault@4b9498'), (0xB1FC, 'fault@168110'), (0xB46C, 'fault@2c00d8'),
         (0xB49C, 'fault@425f30'), (0xB50C, 'fault@425f94'), (0xB54C, 'fault@10bee4'), (0xC4A0, 'fault@488764'),
         (0xC510, 'fault@4887c8'), (0xC550, 'fault@10bee4')]


def cases():
    W = UI + ['rzwin']
    c = [(W + ['rzplace 0', 'rzplace 1', 'rzplace 2', 'rzplace 3', 'rzwin'], None)]
    c += [(UI + ['rarc 8 1', 'rzwin %x' % k, 'rzplace 1'], None) for k in range(11)]
    c += [(W + ['rzwex ' + w], 'notported@%x' % at) for w, at in NOT_PORTED]
    c += [(W + ['rzwslot ' + w], 'notported@%x' % at) for w, at in SLOTS]
    c += [(UI + ['rarc 8 1', 'rzwin 0', 'rzwslot ' + w], 'notported@%x' % at) for w, at in (('w 14', 0x00487930), ('w 28', 0x00487828))]
    # the handlers that do nothing, and the first button's Idle; the machines' changes
    c.append((W + ['rzwex ' + w for w in ('b 0 1', 'b 1 1', 'b 0 5', 'b 1 5', 'B 0 0', 'B 1 0', 'B 1 4', 'w 0 0', 'w 1 0',
                                          'w 1 1', 'w 0 3', 'w 1 4')] + ['rzwslot b 2c', 'rzwto b 1 1', 'rzwto b 5 1', 'rzwto B 2 0'], None))
    # the first button's step while it shows: each state's handler, one that is a virtual member, and none; the frames counted past
    # what the logs' numbers and a float hold, told to each log or not
    c.append((W + ['rzwslot b 28', 'rzwstep 1 0 5', 'rzwstep 5 7 5', 'rzwstep 1 ffffffff 5', 'rzwstep 1 3 2'] +
              ['rzwstep 1 %x 5 %x %x %x %x' % (n, a, b, x, y) for n in (4, 0x7FFFFFFF, 0xFFFFFFFE, 0xFFFFFFFF, 0x1000000, 0x1000002)
               for a, b, x, y in ((1, 1, 1, 1), (1, 0, 1, 1), (0, 1, 1, 1), (1, 1, 0, 1), (1, 1, 1, 0), (0, 0, 1, 1))], None))
    c += [(W + ['rzwstep %x 2 5' % s], 'notported@%x' % at) for s, at in ((0, 0x0042599C), (2, 0x00425B48), (3, 0x00425A04), (4, 0x00425954))]
    c += [(W + ['rzwstep 1 2 3'], 'notported@425cc8'), (W + ['rzwstep 1 2 0'], 'fault@42591c')]
    c += [(W + ['rzwto b 3 1'], 'notported@425b94'), (W + ['rzwto B 1 0'], 'notported@440f14')]
    c.append((W + ['rzwhold ' + i for i in ('0', '8', '9', 'ffff', '-')] + ['rzwchild %s L_ArrowIcon_00 w' % l for l in ('ff', '-', '0', '7', '80')], None))
    c.append((UI + ['rzwtext ' + w for w in ('80 0', '80 1', '0 0', '0 1')], None))
    c.append((W + ['rzwdraw ' + w for w in ('3 13 0', '3 3 0', '3 1 0', '7 3 0', '13 3 0', '3 3 1', '3 1 0 1', '3 1 0 2')], None))
    c += [(UI + ['rfill %x' % k, 'rzwin'], stop) for k, stop in ROOMS]
    # a part's holder attached with its flags set, and a pane taken from its parent, by direct calls
    c.append((W + ['rzwpart'], None))
    # names of the most characters counted, and one more (empty then): a part's layout's, and the window's own
    c += [(W + ['rzwpart 40000', 'rzwpart 40001'], None), (UI + ['rzwbase # 40000'], 'fault@3e6604'), (UI + ['rzwbase # 40001'], 'fault@3e6604')]
    # a machine sent to a state with no enter handler; and with a logger set, to a state with a name and one past them
    c.append((W + ['rzwto b 1 3 n', 'rzwto B 0 1 n'], None))
    c += [(W + ['rzwto %s l' % w], 'notported@10beb4') for w in ('b 0 1', 'B 0 4', 'b 0 6', 'B 0 6')]
    # the base's own slots
    c += [(UI + ['rzwbase', 'rzwslot B ' + w], 'notported@%x' % at) for w, at in (
        ('14', 0x00440CE4), ('24', 0x00440CC0), ('28', 0x00440C48), ('2c', 0x00440E38), ('34', 0x004412DC))]
    # a part of a layout with none, one whose name fills its 24 characters, the window without its buttons or icon, and an
    # input object for no layout, one with no root, and one with a box already
    long = 'L' * 24
    c += [(W + ['rzwchild 0 L_ArrowIcon_00 b'], 'fault@168148'),
          (UI + [named(SYSTEM, 'L_ArrowIcon_00', long), 'rzwbase', 'rzwchild ff %s B' % long], None), (W + ['rzwinput 0', 'rzwinput 3'], None), (W + ['rzwinput 1'], 'fault@3fd6f4'),
          # names longer than what they are copied into: a part's layout's, and the window's own: no file by the name kept
          *((W + ['rzwchild 0 L_ArrowIcon_00 w %x' % n], 'fault@3e6604') for n in (0x3F, 0x40, 0x50)),
          (UI + ['rzwbase ' + 'L' * 0x50], 'fault@3e6604'),
          (UI + [kind_of(BUTTON, 'N_Btn_00', b'bnd1'), 'rzwin', 'rzwinput 2'], None)]
    # layouts with a pane missing, or of another kind
    u = lambda *ops: UI + list(ops) + ['rzwin']
    c += [(u(named(SYSTEM, 'T_3lines_00', 'x')), 'fault@4414f8'),
          (u(named(SYSTEM, 'T_3lines_00', 'x'), named(SYSTEM, 'P_Base_00', 'T_3lines_00')), 'fault@4414f8'),
          (u(named(SYSTEM, 'L_ArrowIcon_00', 'x')), 'fault@168148'), (u(named(SYSTEM, 'L_Btn_03', 'x')), 'fault@168148'),
          (u(named(BUTTON, 'T_Btn_00', 'x')), None),
          (u(named(BUTTON, 'T_Btn_00', 'x'), named(BUTTON, 'N_Btn_00', 'T_Btn_00')), None),
          (u(named(BUTTON, 'T_Btn_00', 'x'), named(BUTTON, 'P_Cursor_00', 'T_Btn_00')), None),
          (u(named(SYSTEM, 'N_Window_00', 'x')) + ['rzplace 1'], None),
          (u(named(SYSTEM, 'N_PosB_00', 'x')) + ['rzplace 0', 'rzplace 1', 'rzplace 0'], None),
          (u(kind_of(SYSTEM, 'N_PosT_00', b'bnd1'), kind_of(SYSTEM, 'N_PosC_00', b'bnd1'), kind_of(BUTTON, 'RootPane', b'bnd1')), None),
          (u(named(SYSTEM, 'P_SaveIconO_00', 'x')), None), (u(named(SYSTEM, 'P_SaveIconU_00', 'x')), None),
          (UI + [named(PLAIN, 'W_Name_00', 'x'), 'rzwin 0'], None)]
    # the room's kind: every one of the table's, one past it and one below 0, the icons shown and hidden first
    off = [hidden(SYSTEM, 'P_SaveIconO_00'), hidden(SYSTEM, 'P_SaveIconU_00')]
    c += [(UI + pre + [o for k in ks for o in ('rzput room %x' % k, 'rzwin')], None)
          for pre in ([], off) for ks in (range(0, 10), range(10, 20), (*range(20, 28), 0xFF))]
    c += [(UI[:-1] + ['rzwin'], None)]                              # no world object: both icons as the layout has them
    c += [(UI + ['rzput room 1'] + [named(SYSTEM, 'P_SaveIcon%s_00' % w, 'x'), 'rzwin'], None) for w in 'OU']
    return c


@test('startup_message_window', sources=startup_run.SOURCES + ME)
def message_window(c):
    startup_run.run(c, 'startup_message_window', [(NORMAL, o, s) for o, s in cases()], functions=FUNCTIONS, dead=DEAD,
                    waive=VIRTUAL_HANDLERS + ROOT_MOVED + TEXTS, start=UI)
