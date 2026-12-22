"""The end of the game's frame (docs/native-objects.md, "The end of a frame"): the framework's slots +0x78 (0x0032259C) and
+0x7C (0x00322880) and what they call, against the original after the whole start (tests/objects/startup_frame_end.py)."""
import startup_run

from check import test
from test_startup import FIRST_START_BASE, NORMAL

ME = ['tests/differential/test_frame_end.py', 'tests/differential/test_startup.py']
SHOW_FUNCTIONS = [
    (0x0032259C, 0xE4), (0x00322700, 0x30), (0x006017F0, 0x98), (0x00601600, 0x54), (0x005FF760, 0x84), (0x00601658, 0x190),
    (0x0014B370, 0x5C), (0x0014A310, 0x44), (0x0026E024, 0x60), (0x002C2FFC, 0x38)]
ASKED_FUNCTIONS = [(0x00322680, 0x10), (0x00322944, 0xCC), (0x0032274C, 0x3C), (0x002DF2B4, 0x128), (0x0012E448, 0x3C)]
WAIT_FUNCTIONS = [(0x00322880, 0xB8), (0x0060188C, 0x84), (0x0048AE64, 8)]
START = FIRST_START_BASE + ['rcset', 'feput covered 1', 'feput running 1', 'feput data 1', 'feput save 0', 'feput s10 0', 'feput first 3']
SHOW, WAIT = 'feshow', 'fewait'


def cases(plain, stops=()):
    return [(NORMAL, START + x, None) for x in plain] + [(NORMAL, START + list(x), at) for at, x in stops]


@test('startup_frame_show', sources=startup_run.SOURCES + ME)
def frame_show(c):
    """Slot +0x78: before the second frame, and with the last frame's records done or on their way; each of the three
    buffers; the bottom screen left out; each display mode and picture format, pictures placed in their buffers, each
    register in turn; the time limit; the render task's end of a frame; every null pointer it can read through."""
    RECORDS = ['feblk 0 20 3', 'feblk 0 24 2', 'feblk 1 20 5', 'feblk 1 24 5', 'feblk 0 34 40', 'feblk 1 30 8']
    plain = [['feput first 0', SHOW], ['feput first ffffffff', SHOW], ['feput first 1', SHOW], [SHOW, SHOW]]
    for f in (0, 1, 2):
        for skip in (0, 1):
            plain.append(['feput frame %x' % f, 'feput blk %x' % (f & 1), 'feput was %x' % skip] + RECORDS + [SHOW, SHOW])
    # the list block the other one, being processed for 0 or 3 waits, or this one, or none
    for of in (0, 1, 2):
        for waits in (0, 3):
            plain.append(RECORDS + ['feput blk 0', 'felst %x' % of, 'feput busy 1', 'feput sent 1', 'fewaits %x' % waits, SHOW])
    plain.append(RECORDS + ['felst 1', 'feput sent 1', SHOW])
    for mode in (0x700, 0x701, 0x702, 0x703, 0x6FF):
        plain.append(['feput mode %x' % mode, 'feput top %x' % (0x320 if mode == 0x701 else 0x190), SHOW, SHOW])
    place = ['feput p%s %x %x' % (a, i, v) for a, i, v in (('x', 0, 3), ('x', 1, 5), ('x', 2, 9), ('y', 0, 2), ('y', 1, 7), ('y', 2, 0xB))]
    for i, form in enumerate((0x8057, 0x8058, 0x8D62, 0x8051, 0x8056, 0x8052, 0x8059, 0x8D61, 0, 0xFFFFFFFF, 0x7FFFFFFF)):
        plain.append(place + ['feput mode 702', 'feput frame 1', 'febuf 0 0 8 %x' % form, 'febuf 2 0 8 %x' % form,
                              'febuf 0 0 14 %x' % (0x10000 if i & 1 else 0x20000), 'febuf 2 0 14 10000', 'febuf 0 0 c %x' % (0xF0 + i),
                              'febuf 1 0 10 1a0', 'febuf 1 0 c 100', 'feput reg 0 1', 'feput reg 1 7', SHOW])
    plain += [['fepic %x' % n for n in (0x400, 0x401, 0x402, 0x403, 0x3FF, 0x410)] + ['feput mode 702', 'fepic 400', 'fepic 401']]
    # called alone: no current block, one with no memory, a list block taken away; the time limit passed, and not
    LIST = ['felst 1', 'feput busy 1', 'fewaits 5']
    plain += [['fesel 0', 'fereset'], ['fdblock 1', 'feblk 2 4 0', 'feblk 2 18 0', 'fereset', 'feblk 2 18 14005000', 'feblk 2 c 4', 'fereset'], ['fdblock 1', 'fereset'],
              ['felst 2', 'festop', 'felist'], ['felst 1', 'feput busy 1', 'feblk 1 24 0', 'festop', 'festop'],
              LIST + ['feput limit 25000 0', 'felist'], LIST + ['feput limit 25000 0', 'fecb', 'felist'], LIST + ['feput limit 0 1', 'fecb', 'felist'],
              LIST + ['feput limit 20000 0', 'fecb', 'felist'], LIST + ['feput limit 0 80000000', 'fecb', 'felist'],
              LIST[:2] + ['feput limit ffffffff ffffffff', 'fecb', 'felist'], ['feput limit 100 0', 'fecb', 'felist']]
    # the render task's end of a frame
    plain += [['feent 0', SHOW], ['feent 1', SHOW], ['feent 3', SHOW], ['fenull holder', SHOW], ['fenull render', SHOW], ['fenull set', SHOW],
              ['fenull screens', SHOW], ['feput cap 2 0 ff', SHOW, SHOW], ['feput cap 2 ff 4', SHOW], ['feput cap 1 0 4', SHOW],
              ['feput cap ff 0 4', SHOW], ['fenull lights', 'feput covered 0', SHOW]]
    plain += [['feput fader %x %x' % (i, s), SHOW] for i, s in ((0, 1), (1, 2), (2, 3), (3, 0xFF), (5, 1), (6, 1), (0xC, 1), (0xE, 1))]
    stops = [('fault@601690', ['fenull buf 0 2', SHOW]), ('fault@601690', ['fenull buf 2 2', SHOW]),
             ('fault@601790', ['fenull buf 1 2', 'feput mode 702', SHOW]), ('fault@14a324', ['fenull fader 7', SHOW]),
             ('fault@26e03c', ['fenull capnode', SHOW]), ('fault@26e040', ['fenull capture', SHOW]),
             ('notported@16b6a4', ['feput covered 0', SHOW]), ('notported@2ff4c0', ['feview', SHOW]),
             ('ours@322610', ['feput frame fffffffd', SHOW]), ('ours@5ff79c', ['feblk 1 20 ffff', 'fdblock 1', 'fereset'])]
    stops += [('notported@%s' % at, ['feput fader %x 1' % i, SHOW]) for at, which in (('323a64', (4, 0xB, 0xD)), ('2fe724', (7, 8, 9, 0xA)))
              for i in which]
    startup_run.run(c, 'startup_frame_show', cases(plain, stops), functions=SHOW_FUNCTIONS, start=START)


@test('startup_frame_asked', sources=startup_run.SOURCES + ME)
def frame_asked(c):
    """What the player and the console ask for at a frame's end: HOME, refused with its sign while the game saves, sleeps or
    shows it; POWER; the keyboard; the console closed, busy and not, said yes to and opened again, or no; each null pointer."""
    HOME = 'feask 1 0 0 0'
    plain = [[HOME] + x + [SHOW] for x in (
        ['feput save 1'], ['feput data 0'], ['feput data 4'], ['feput s10 4'], ['feput save 1', 'feput home 3 3'], ['feput home 0 1'],
        ['feput home 1 0'], ['feput save 1', 'fenull home'], ['feput save 1', 'fenull screens'], ['feput s10 4', 'fenull data'])]
    asleep = lambda *x: ['feask 0 0 1 1', 'feput s10 1', 'feput s14 0 0', 'feput s14 1 0', 'feput s14 2 0', 'feput s14 3 1', 'feput s34 0'] + list(x)
    plain += [asleep(*x) + [SHOW] * n for x, n in (
        (('feput event 1',), 3), (('feput s34 2', 'feput event 1'), 4), (('feput s34 80000000', 'feput event 1'), 1),
        (('feput s14 0 1',), 2), (('feput s14 2 1',), 1), (('feput save 2',), 1), (('fenull thread', 'feput event 1'), 1),
        (('feput s14 1 1',), 2), (('feput s14 3 0',), 1), (('feput s14 3 0', 'feask 0 0 1 0'), 1), (('feask 0 0 0 0',), 3))]
    plain += [['feput s10 %x' % n, SHOW, SHOW] for n in (2, 3, 4)]
    plain += [['feput keys 1', 'feput s10 4', SHOW]]
    plain += [['feput home %x %x' % x, 'fesign'] for x in ((0, 0), (3, 3), (0, 1), (1, 0), (0, 4))]   # its caller asks only when it is away
    MENU = 'notported@10173c'
    stops = [(MENU, [HOME, SHOW]), (MENU, [HOME, 'fenull data', SHOW]), (MENU, [HOME, 'fenull screens', SHOW]), (MENU, ['feask 0 1 0 0', SHOW]), (MENU, ['feput keys 1', SHOW]),
             ('notported@4c76d4', ['feput s10 3', 'feput play 1', SHOW]),
             ('fault@322988', [HOME, 'fenull small', SHOW]), ('fault@3229a0', [HOME, 'fenull engine', SHOW]),
             ('fault@3229a4', [HOME, 'fenull thread', SHOW]), ('fault@322760', ['fenull input', SHOW]),
             ('fault@322774', ['feput keys 1', 'fenull small', SHOW]), ('fault@2df2bc', ['fenull small', SHOW]),
             ('fault@2df348', asleep('fenull engine', SHOW))]
    startup_run.run(c, 'startup_frame_asked', cases(plain, stops), functions=ASKED_FUNCTIONS, start=START)


@test('startup_frame_wait', sources=startup_run.SOURCES + ME)
def frame_wait(c):
    """Slot +0x7C: a frame on time, early, late by one refresh and by many, over the count's end; one, two and no refreshes
    a frame; a late one with and without the bottom screen's leave (+0x18B); the screens counted apart; and whole frames one
    after another (0x00322460) with only the drawing answered."""
    def at(last, now, *x):
        return ['feput last %x' % last, 'vset %x %x' % (now, now)] + list(x) + [WAIT]
    plain = [at(5, now, *x) for now in (5, 6, 7, 4) for x in ((), ('feput may 1',), ('feput may 1', 'feput nobottom 1'), ('feput nobottom 1',))]
    plain += [at(5, 5, 'feput per %x' % n) for n in (0, 2, 3)] + [at(5, 6, 'feput per 2', 'feput may 1')]
    plain += [at(0x7FFFFFFD, n, 'feput per 3') for n in (0x7FFFFFFD, 0x7FFFFFFE, 0)] + [at(0x7FFFFFFE, 0), at(0x7FFFFFFE, 1), at(0xFFFFFFFF, 0)]
    plain += [['feput may 1', 'vset 9 9'] + [WAIT, 'vbl 0', 'vbl 1'] * 4]                # late every time
    plain += [['fewaits 0 %s' % m, WAIT, WAIT] for m in ('1 2', '2 1', '1 1 0 2', '0 0 3')]   # the screens' refreshes apart
    plain += [['vset 7 8', 'feput last 7', 'fewaits 0 2 1', WAIT]]
    plain += [['fewaits 0 0 2 1 1', 'fevb %x' % n] for n in (0x400, 0x401, 0x402)]
    LOOP = ['tpool 0', 'cflag 0 3', 'feput first 0', 'feput frame 0']   # no task asked for, the calc tree paused
    plain += [LOOP + ['feloop 1'] * 7, LOOP + ['feput may 1', 'feloop 2', 'vbl 0', 'vbl 1', 'feloop 1', 'vbl 0', 'vbl 1', 'feloop 1', 'feloop 2']]
    stops = [('fault@3228dc', ['fenull display', 'feput last 0', 'vset 0 0', WAIT])]
    never = [(NORMAL, START + ['fewaits 0 3 3 f', 'fevb %x' % n]) for n in (0x3FF, 0x403)]
    startup_run.run(c, 'startup_frame_wait', cases(plain, stops) + never, functions=WAIT_FUNCTIONS, start=START)
