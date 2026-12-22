"""What the render task's calc does after the drawing (docs/render-task.md, "The calc"; docs/input.md, "The menus' input") against
the original in Unicorn: the menus' buttons, touch and cursor, the wrappers let go of, the shadows, the views that follow an
instance and the effects' step, on made-up input."""
import random
import struct

import startup_run

from check import test
from test_startup import NORMAL, WHOLE_START, SCENE_FRAME, _w

ME = ['tests/differential/test_calc_input.py', 'tests/differential/test_startup.py']
F = lambda v: '%x' % struct.unpack('<I', struct.pack('<f', v))[0]
FS = lambda *v: ' '.join(F(x) for x in v)
NAN = '7fc00000'
UP, DOWN, LEFT, RIGHT = 0x10000, 0x20000, 0x40000, 0x80000
A, B, TOUCH, FIRST = 1, 2, 1, 2
FUNCTIONS = [(0x001684B8, 1236), (0x00166720, 0x3B4), (0x00166ADC + 8, 0x11C), (0x00166488, 68), (0x0019ADE8, 0x148), (0x004AB57C, 0x68),
             (0x002C00A8, 24), (0x002C0174, 152), (0x002C020C, 136), (0x002BFF00, 296), (0x004077E4, 0x98), (0x00568AA4, 0x84),
             (0x005438EC, 48), (0x00520B48, 60), (0x0053FF30, 0x24), (0x001B9410, 0x23C), (0x00130B74, 168), (0x001310F4, 136),
             (0x002C329C, 44), (0x002FFDE8, 0x1C4), (0x004D8A88, 0x5C), (0x004C8F04, 416), (0x002E3DF4, 0x51C), (0x002E3990, 0x24), (0x003F6FBC, 56)]
BASE = WHOLE_START + ['rkion']


def pad(trig=0, repeat=0, touch=0, x=0.0, y=0.0, hold=0, on=1, w=0):
    return 'rkipad %x %x %x %x %s %s %x %x' % (w, trig, repeat, touch, F(x), F(y), hold, on)


def button(level, buttons=A, shortcut=0, flags=0, state=3, after=3, pane=1, origin=0, w=40.0, h=20.0, at=(0.0, 0.0), scale=1.0):
    flags |= 0x40 if pane == 1 else 0   # it has a pane
    m = (scale, 0.0, 0.0, at[0], 0.0, scale, 0.0, at[1])
    return 'rkiin %x %x %x %x %x %x %x %x %s %s' % (buttons, shortcut, level & 0xFF, flags, state & 0xFF, after & 0xFF, pane, origin, FS(w, h),
                                                    FS(*m))


def cursor(columns, rows, crule=0, rrule=0, start=(0, 0), at=(0, 0), flags=0):
    return 'rkicur %x %x %x %x %x %x %x %x %x' % (columns, crule, rows, rrule, *[v & 0xFFFF for v in start + at], flags)


def cursors():
    """Every rule of both edges, each direction, pressed and repeated, from every place of small grids and from outside them."""
    ops = ['rkinode 80 2 0 1']
    for columns, rows in ((1, 1), (1, 3), (3, 1), (2, 2), (3, 3), (0, 0), (0, 2)):
        for crule in range(4):
            for rrule in range(4):
                for x in range(-2, columns + 2):
                    for y in range(-2, rows + 2):
                        for d in (UP, DOWN, LEFT, RIGHT):
                            ops += [cursor(columns, rows, crule, rrule, at=(x, y)), pad(d), 'rkimove']
    for flags in (0, 1, 2, 3):
        for trig, repeat in ((0, UP), (0, DOWN), (0, LEFT), (0, RIGHT), (LEFT | RIGHT, 0), (UP | DOWN, 0), (LEFT, UP), (UP, LEFT), (0, 0),
                             (DOWN << 4, 0), (UP << 4, 0), (LEFT << 4, 0), (RIGHT << 4, 0), (0, RIGHT << 4), (RIGHT | UP, 0), (0xFFFF, 0xFFFF)):
            ops += [cursor(3, 3, at=(1, 1), flags=flags), pad(trig, repeat), 'rkimove']
    return ops


def menus():
    """A grid of buttons walked with the directions, used by its buttons, by shortcuts and by touch, and the odd menus."""
    grid = lambda n, **k: [button(i, at=(50.0 * (i % 3) - 50.0, 30.0 * (i // 3)), **k) for i in range(n)]
    touch = lambda x, y, f: pad(touch=f, x=160.0 + x, y=120.0 - y)
    ops = ['rkinode 80 6 0 1'] + grid(6) + [cursor(3, 2, 2, 0, start=(1, 1)), 'rkistate 1 1 1', pad(), 'rkistep']
    for d in (RIGHT, RIGHT, UP, LEFT, LEFT, DOWN, A, RIGHT | A, B):
        ops += [pad(d), 'rkistep', pad(hold=d), 'rkistep']
    # touch: pressed on a button, held there, slid off, back on without a new press, let go; pressed beside them all
    for x, y, f in ((50, 30, 3), (50, 30, 1), (52, 31, 1), (0, 0, 1), (50, 30, 1), (50, 30, 0), (-50, 0, 3), (-50, 0, 1), (-50, 0, 0), (500, 0, 3),
                    (70, 40, 3), (70.5, 40, 3), (70, 40.5, 3), (30, 20, 3), (29.5, 20, 3), (30, 19.5, 3)):
        ops += [touch(x, y, f), 'rkistep']
    ops += ['rkipad 0 0 0 3 %s %s 0 1' % (NAN, NAN), 'rkistep', pad(), 'rkistep']
    # a pane's origin, its matrix turned over and with no inverse
    for origin in range(16):
        ops += ['rkinode 80 6 0 0', button(0, origin=origin), touch(10, 5, 3), 'rkistep', touch(-10, -5, 3), 'rkistep', touch(30, 5, 3), 'rkistep']
    ops += ['rkinode 80 6 0 0', button(0, scale=-0.5), button(1, scale=0.0), touch(4, 4, 3), 'rkistep', touch(15, 4, 3), 'rkistep']
    # shortcuts, only while a controller is followed; disabled, repeating and hidden buttons, one with no level, no pane or none to use
    for on in (0, 1):
        ops += ['rkinode 80 6 0 1', button(0, 0, B), button(1, A, B, flags=0x100), button(-1, 0, 4), button(2, A, flags=1), button(3, A, state=1),
                button(4, A, after=4), button(5, A, pane=0, flags=8), button(6, A, flags=0x48, pane=0), cursor(4, 2)]
        for trig, repeat in ((B, 0), (0, B), (4, 0), (A, 0), (RIGHT, 0), (0, 0), (RIGHT, 0), (0, A), (UP, 0), (A, 0)):
            ops += [pad(trig, repeat, on=on, hold=trig | repeat), 'rkistep']
    ops += ['rkinode 80 2 0 1'] + [button(i, flags=f, state=s, after=n) for i, (f, s, n) in enumerate(((0, 3, 3), (1, 3, 3), (0, 1, 3), (0, 3, 4)))]
    ops.append(cursor(4, 1))
    for d in (0, RIGHT, RIGHT, RIGHT, RIGHT, LEFT):   # over the disabled and the hidden, which are not selected
        ops += [pad(d), 'rkistep']
    ops += ['rkinode 80 6 0 0', button(0, pane=0, flags=0x48), 'rkistate 1 1 1', pad(), 'rkistep', button(1, pane=0, flags=0x48), 'rkistep', 'rkinode 80 6 0 1',
            cursor(2, 2, start=(1, 0)), 'rkistate 1 1 1', 'rkistep']   # a pane it has not; starting over with no cursor, with no input
    ops += ['rkinode 80 6 0 1', cursor(2, 2), pad(RIGHT), 'rkistep', 'rkinode 80 2 0 1', button(0), cursor(1, 1), touch(0, 0, 3), 'rkistep', pad(A),
            'rkistep']   # nothing to select; no touch without its flag
    # another wrapper's menu; a menu with no node on an input that is touched; none open, and input turned off
    ops += ['rkinode 80 6 2 1', button(0), button(1), cursor(2, 1), pad(RIGHT), pad(0, w=2), 'rkistep', pad(RIGHT, w=2), 'rkistep',
            'rkinode 80 6 0 0', button(0, pane=2), touch(0, 0, 3), 'rkistep', 'rkistate 0 1 1', pad(A), 'rkistep', 'rkistate 1 1 0', 'rkistep']
    return ops


def wrappers():
    """What lets go of each wrapper: a fader, the fader list, a scene's own object, the engine's byte; the frames left."""
    ops = ['rkinode 180 6 0 0', button(0)] + [pad(hold=0xF, w=w) for w in range(4)]
    ways = [[], ['rkiset fader 3 1'], ['rkiset fader e 2'], ['rkiset flist 1 0'], ['rkiset game 1 0'], ['rkiset game 2 0'], ['rkiset m22 1 0'],
            ['rkiset game 2 0', 'rkiset link 1 3'], ['rkiset m22 1 0', 'rkiset link 1 5b'], ['rkiset fader 0 3', 'rkiset link 1 b1']]
    calm = ['rkiset fader 3 0', 'rkiset fader e 0', 'rkiset fader 0 0', 'rkiset flist 0 0', 'rkiset game 0 0', 'rkiset m22 0 0', 'rkiset link 0 0']
    for way in ways:
        for w in range(4):
            ops += calm + ['rkistate 1 0 1', 'rkiwrap %x f %s' % (w, FS(0.5, -0.5))] + way + ['rkifollow %x' % w] + calm + ['rkifollow %x' % w]
    for state in range(0xB2):   # each state of Link's: the stick alone, or all of it
        ops += ['rkiwrap 0 f ' + FS(0.5, -0.5), 'rkiset game 2 0', 'rkiset link 1 %x' % state, 'rkifollow 0']
    ops += calm
    for n in ('0', '1', '2', '3', 'ffffffff', '7fffffff'):
        ops += ['rkiset rel 1 ' + n, 'rkifollow 1', 'rkifollow 1', 'rkiset rel 1 0', 'rkiset game 2 0', 'rkiset rel 0 ' + n, 'rkifollow 0', 'rkiset game 0 0',
                'rkiset rel 0 0']
    ops += ['rkiset menu 0 0', 'rkiset game 2 0', 'rkifollow 0', 'rkiset menu 1 0', 'rkiset game 0 0', 'rkifollow 0']   # no menu on top
    for m, wrapper in (('80', 0), ('180', 2), ('180', 0)):   # which menus start over
        ops += ['rkinode %s 6 %x 0' % (m, wrapper), button(0), 'rkistate 1 0 1', 'rkiset game 2 0', 'rkifollow 0', 'rkistate 1 0 0', 'rkifollow 0', 'rkiset game 0 0']
    ops += ['rkinode 180 6 0 1', button(0), button(1), cursor(2, 1), 'rkistate 1 0 1', 'rkicalc', 'rkiset m22 1 0', 'rkicalc', 'rkiset m22 0 0', 'rkicalc']
    return ops


def shadows():
    ops = []
    for a, b, off in ((0, 0, 0), (1, 0, 0), (1, 0, 0), (1, 2, 0), (0, 1, 0), (1, 1, 1), (1, 1, 0), (0, 0, 0)):
        ops.append('rksh %x %x %x 1' % (a, b, off))
    return ops + ['rkscol 1 11223344 55667788', 'rksh 1 1 0 1', 'rkscol 2 11223344 55667788', 'rksh 1 1 0 1', 'rkscol 0 9 8', 'rksh 0 0 0 1', 'rksh 1 1 0 0'] + [
        'rkdraw %x %x %x' % v for v in ((1, 1, 0), (1, 1, 0), (0, 1, 2), (0, 1, 0), (0, 1, 0), (1, 0, 1), (0, 0, 2), (0, 0, 0), (1, 1, 1), (0, 1, 0))]


def views():
    r = random.Random(344)
    ops = []
    for i in range(24):
        m = [r.uniform(-1, 1) if k % 4 < 3 else r.uniform(-400, 400) for k in range(12)]
        rect = '-' if i == 5 else FS(*[r.uniform(-200, 0), r.uniform(-120, 0), r.uniform(1, 200), r.uniform(1, 120)])
        flags = (0, 8, 0x40000008, 9)[i % 4] if i != 5 else 0
        ops += ['rkvm ' + FS(*m), 'rkv %x %x %s %x %s %s' % (flags, r.getrandbits(32), FS(*[r.uniform(-50, 50) for _ in range(3)]), i % 5 != 0,
                                                          F(r.uniform(0.01, 30)), rect)]
    return ops + ['rkvn 2', 'rkvn 0', 'rkvn 4', 'rkvn 1']


def effects():
    r = random.Random(345)
    step = lambda a=0, b=0, c=0, d=0, hold=0, each=3: 'rkestep %x %x %x %x %x %x' % (a, b, c, d, hold, each)
    ops = [step(), step(1), step(0, 1), step(0, 0, 1), step(1, 1), step(hold=1), step(hold=2)]
    for n in (1, 2, 3, 4, 5, 8, 13, 24):
        for each in (1, 2, 3, 4):
            ops.append('rkeclear')
            for i in range(n):   # some of them as far as each other
                ops.append('rkeset %x %x 0 0 %s' % (i, r.choice((0, 1, 4, 5, 6, 7, 8, 11)), FS(*[r.choice((0.0, 1.0, r.uniform(-900, 900))) for _ in range(3)])))
            ops += [step(each=each), step(1, each=each)]
    # a pool with room for two; groups not shown, shown by their file's bit; blocks filled
    ops += ['rkecap 1 2'] + ['rkeset %x 5 0 0 %s' % (i + 0x18, FS(i, 0, 0)) for i in range(4)] + [step(), 'rkecap 1 20']
    ops += ['rkeclear', 'rkeset 0 0 0 0 %s c' % FS(1, 2, 3), 'rkeset 1 0 0 0 %s 5' % FS(1, 2, 4), 'rkeuse 5 0', step(), 'rkeuse 5 1']   # a group past the twelve
    ops += ['rkerec 0 40000', 'rkerec 1 0', 'rkeuse 0 0', 'rkeuse 4 0', 'rkeclear', 'rkeset 0 0 0 0 ' + FS(0, 0, 0), 'rkeset 1 0 0 1 ' + FS(0, 0, 9), 'rkeset 2 4 0 1 ' + FS(0, 5, 0),
            'rkeset 3 1 0 1 ' + FS(0, 5, 5), step(), step(d=1), 'rkeuse 0 1', 'rkeuse 4 1']
    ops += ['rkeset 4 5 0 0 ' + FS(1, 1, 1), 'rkeset 5 6 0 0 ' + FS(1, 1, 1), step(each=0x10000), step(each=0x4000), step(each=0x8000), step(each=0x7FFF), 'rkeclear', step()]
    return ops


def first_scene(leaving=False):
    """The game's own first scene, made, entered and its fader run to the end as startup_first_scene_whole does, with a good save;
    then its frames with the render task's calc, the Culling thread at work while the main thread sleeps. First 48 with nothing
    covering the screen; then `leaving`, the scene's end: the next scene's fader a step a frame beside the calc, until the first scene goes
    and its StreetPass object is taken down (0x0029FB90, which has no port)."""
    none = ['bsput 9b8' + ' 0' * 13, 'bsleep 100000']
    good = none + ['bsv 2', 'bsleep 100000', 'bsput 4dd8' + ' 0' * 12, 'bsput 9b8' + ' 0' * 13]
    ops = WHOLE_START + ['rzinit', 'rzframe', 'rzframe', 'rzq bsleep 1', 'rzq bsfill'] + ['rzq ' + o for o in good]
    ops += ['rzframe', 'ftake 0', 'ftrees'] + SCENE_FRAME * 3 + ['frun 0 98']
    frame = SCENE_FRAME[:-1] + ['rkcalc 0', 'rkwork'] + SCENE_FRAME[-1:] + ['rkwork']
    if leaving:
        return ops + frame * 12 + ['ftake e'] + (frame + ['frun 1 1']) * 31
    # before the last, a frame with a shadow of each kind and a view to step: the scene has none of its own
    given = ['rkion', 'rkv 0 0 0 0 0 1 3f800000 ' + FS(-200, -120, 200, 120), 'rkgive 1 1 8', 'rkcalc 2', 'rkseen', 'rksh 0 0 0 1', 'rkcalc 2']   # hidden again: a plane shown is an instance for 0x004CEF4C
    return ops + frame * 47 + given + frame


def links():
    ops = ['rkl 0 3 0 1 0', 'rkl 1 0 0', 'rkl 1 3 0', 'rkl 1 1 0 1', 'rkl 1 0 0 0', 'rkl 1 2 0 ffffffff 2 0 0 7fffffff', 'rkl 1 0 16 1 0 0 1 0 1', 'rkl 1 0 17 0 0 0', 'rkl 1 0 5 0 1 1 1',
           'rkl 1 0 5 1 1 0']
    return ops + ['rkl 1 0 a ' + ' '.join('%x' % (k % 3) for k in range(0x18))]


WAIVE = _w('the matrix 0x0074F7B8 made by another thread between the two looks at its guard', (0x001B9444, 'held'))
FAILED = lambda *a: [(pc, 'failed') for pc in a]
HELD = lambda *a: [(pc, 'held') for pc in a]
# What each function's own code rules out.
DEAD = (
    _w('the top menu\'s place, count - 1, checked against the count, which is not 0', *FAILED(
        0x00166748, 0x0016674C, 0x00166768, 0x00166774, 0x001667A4, 0x001667B0, 0x00166878, 0x00166880, 0x001668AC, 0x001668B4, 0x001668E4,
        0x001668E8, 0x0016696C, 0x00166970, 0x001669A8, 0x001669B0, 0x00166A00, 0x00166A04, 0x00166A20, 0x00166A28, 0x00166A5C, 0x00166A60,
        0x00166B44, 0x00166B48), *HELD(
        0x00166750, 0x0016676C, 0x001667B4, 0x00166884, 0x001668B0, 0x001668EC, 0x00166974, 0x001669B4, 0x00166A08, 0x00166A24, 0x00166A64,
        0x00166B4C)) +
    _w('the pointer\'s flag read again just after it was found set', (0x001667D8, 'failed'), (0x001667DC, 'held')) +
    _w('the left bits not repeated with the flag that counts repeats clear, found again just after; the others the same',
       *FAILED(0x001684F4, 0x00168608, 0x00168738), (0x0016884C, 'held')) +
    _w('the loop\'s own bound: two kinds of shadow, the second leaving it', (0x001B949C, 'failed'), (0x001B95F4, 'held')) +
    _w('a place in the ring checked against the count it was counted up to', *HELD(
        0x004C8F58, 0x004C8F5C, 0x004C8F9C, 0x004C8FA4, 0x004C8FAC, 0x004C9028, 0x004C902C, 0x004C9058, 0x004C905C)) +
    _w('the loops\' own bounds: four pools, twelve groups, and three pools drawn', *FAILED(
        0x002E3E5C, 0x002E3E64, 0x002E3E70, 0x002E3E78, 0x002E3EB8, 0x002E3EC0, 0x002E3F34, 0x002E3F9C, 0x002E3FA4, 0x002E3FA8, 0x002E3FB0,
        0x002E42DC)) +
    _w('a pool with sets in it, so with entries: they were written through its pointer', *HELD(0x002E3FE4, 0x002E4010, 0x002E418C, 0x002E4198), *FAILED(
        0x002E3FEC, 0x002E3FF0, 0x002E4008, 0x002E400C, 0x002E4184, 0x002E4188, 0x002E4194)) +
    _w('the sort\'s, of two or more: half of them is at least one, twice that no more than all', *HELD(0x002E402C, 0x002E4048, 0x002E40C8)) +
    _w('the address of a pool\'s own fields', *HELD(0x002E4224, 0x002E4228, 0x002E42F8)) +
    _w('one to three words to fill, so one pair at most', *HELD(0x002E4258, 0x002E4288)))


@test('startup_calc_input', sources=startup_run.SOURCES + ME)
def calc_input(c):
    """The menus' input (0x004AB57C, 0x0019ADE8, 0x00166720 and the cursor 0x001684B8), the shadows (0x001B9410), the views
    (0x002C329C), the effects' links (0x004C8F04) and step (0x002E3DF4), after the whole start; 0x004CEAF0, 0x003F8250, 0x003524B0 and
    0x00352034, which have no port, answered on both sides and noted with their arguments."""
    cases = [(NORMAL, BASE + menus() + wrappers() + shadows() + views() + links() + effects(), None), (NORMAL, BASE + cursors(), None)]
    cases += [(NORMAL, first_scene(), None), (NORMAL, first_scene(True), 'notported@29fb90')]
    cases += [(NORMAL, WHOLE_START + ops, stop) for ops, stop in (
        (['rkiset ctl 0 0', 'rkifollow 0'], 'fault@4981e0'), (['rkinode 0 6 0 0', 'rkistep'], 'notported@4b9704'), (['rksh 1 0 0 1'], 'notported@4ceaf0'), (['rkl 1 1 0'], 'notported@3524b0'),
        (['rkl 1 0 0 1'], 'notported@352034'), (['rkeset 0 0 0 0 ' + FS(1, 1, 1), 'rkestep 0 0 0 0 0 1'], 'notported@3f8250'))]
    startup_run.run(c, 'startup_calc_input', cases, waive=WAIVE, functions=FUNCTIONS, dead=DEAD, start=WHOLE_START)
