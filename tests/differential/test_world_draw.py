"""The scene's layers drawn (docs/startup-world.md, "The scene's layers") against the original after the whole start: each
layer over each screen (0x001321B8, 0x001326D8, 0x00132784), what is given to the shaders before it (0x0012FC20, 0x00130C1C,
0x0055A478), an eye's picture laid under it (0x003C1C74), and the last lights' rows and marks of the bottom screen's (0x0016C058, 0x0016AA24). The meshes themselves are
not ported: the bottom screen's are written with bit 0 of 0x0070B968 set, and stop without."""
import random

import startup_run

from check import test
from test_frame_end import START as WHOLE
from test_light_calc import FS, ODD, ON, ON_BYTE, KIND, START as LIGHTS, VIEW, color_set, own_light, poke
from test_startup import NORMAL

ME = ['tests/differential/test_world_draw.py', 'tests/differential/test_frame_end.py', 'tests/differential/test_light_calc.py',
      'tests/differential/test_lights.py', 'tests/differential/test_startup.py']
START = WHOLE + ['fdblock 0', 'fdfresh', 'lyput viewport 1']
DRAW_FUNCTIONS = [(0x001321B8, 452), (0x0012FC20, 280), (0x0055A478, 172), (0x00130C1C, 1224), (0x001326D8, 156), (0x00132784, 540),
                  (0x00323158, 8), (0x003C1C74, 156)]
LIGHT_FUNCTIONS = [(0x0016C058, 164), (0x0016AA24, 136), (0x00270A78, 244), (0x00567734, 464)]

EYES = ['lyeye %x %x ' % (s, e) + FS(1, 0, 0, -3 - s - e, 0, .8, .6, 2 + e, 0, -.6, .8, -30 - s) for s in (0, 1, 2) for e in (0, 1)]
CAMERAS = ['lycam %x ' % i + FS(0, 0, 1, 4 + i, .6, .8, 0, -i, -.8, .6, 0, 12) for i in (0, 1, 2)]
ALL = ['lyplay %x %x' % (k, n) for k in (0, 1, 2) for n in (0, 1, 2)]


def frustum(i, e, l, r, b, t, n, f):
    return 'lyproj %x %x ' % (i, e) + FS(2 * n / (r - l), 0, (r + l) / (r - l), 0, 0, 2 * n / (t - b), (t + b) / (t - b), 0,
                                         0, 0, -(f + n) / (f - n), -2 * f * n / (f - n), 0, 0, -1, 0)


def turns(ops, each=20):
    """`ops` as cases of `each` draws or fewer, so that the frame's block has room for them: each case has the ones before the
    draws of its part that are no draws."""
    kept, part, out, n = [], [], [], 0
    for op in ops:
        if op.startswith('lyplay'):
            if n == each:
                out.append(part)
                part, n = list(kept), 0
            n += 1
        else:
            kept.append(op)
        part.append(op)
    return out + [part]


def recorded(*pieces):
    """The three recorded lists made anew: `pieces` pairs of words in each piece."""
    ops = []
    for i in (0, 1, 2):
        ops += ['fdkeep %x 1 0' % i, 'fdkeep %x 2 %x' % (i, pieces[0])]
        for n in pieces[1:]:
            ops += ['fdkeep %x 3 40' % i, 'fdkeep %x 2 %x' % (i, n)]
        ops += ['fdkeep %x 4 0' % i]
    return ops


DRAW_DEAD = [
    # a cursor just begun waits for no length and has no first piece
    (0x00130EC8, 'failed'), *[(a, 'run') for a in range(0x00130ECC, 0x00130EE4, 4)], (0x00130EFC, 'held'),
    (0x001310A8, 'held'), (0x00132340, 'held'), (0x00132958, 'held')]   # the two matrices alone are 0x90 bytes
LIGHT_DEAD = [
    (0x0016C084, 'failed'), (0x0016C08C, 'failed'),   # the row is 0x30 to 0x32
    *[(a, 'failed') for a in (0x0016AA54, 0x0016AA58, 0x0016AA6C, 0x0016AA74)],   # and here 0 to 0x32
    (0x00270ACC, 'failed'), (0x00270AD0, 'held'), (0x00270AD8, 'failed')]   # the light's number is below the count


@test('startup_world_drawn', sources=startup_run.SOURCES + ME)
def world_drawn(c):
    """Each layer over each screen with nothing recorded, a list too short to draw, one jumped to and one in pieces; the fixed
    commands, the state's and the viewport's there and not; both eyes' cameras and projections, and the plain sets' four ways; the
    bottom screen's lists empty, left out and drawn; depth cleared under the second; the light table's lists marked."""
    lists = ['lyput list 1 2', 'lyput list 4 1']
    ops = ALL + lists + ['lyput skip 1'] + ALL
    for pieces in ((0,), (1,), (2,), (3,), (0x40,), (2, 1), (1, 5, 0)):
        ops += recorded(*pieces) + ALL
    ops += EYES + CAMERAS + ALL
    for bits in (2, 0x20, 0xDD, 0xFF, 0):
        ops += ['lyput flag 6 %x' % bits, 'lyplay 0 2', 'lyplay 2 2']
    for bits in (1, 2, 3, 0xFC, 0):
        ops += ['lyput used %x %x' % (i, bits) for i in (0, 1, 2)] + ['lyplay %x 2' % k for k in (0, 1, 2)]
    ops += ['lyput used 0 0', 'lyplay 0 2']
    ops += ['fdblock 1', 'fdfresh'] + ALL
    for f, depth in ((1, 0x3F000000), (0x80, 0x40000000), (0xFF, 0xBF800000), (0x7F, 0x7FC00000), (0, 0)):
        ops += ['lyput flag 4 %x' % f, 'lyput depth %x' % depth, 'lyplay 1 0', 'lyplay 1 1']
    ops += ['fdkeep 1 0 0', 'lyput flag 4 1', 'lyplay 1 0', 'fdkeep 0 0 0', 'lyplay 0 0', 'lyunder 0 1 0 14000000 5dc00', 'lyunder 1 1 0 14100000 5dc00', 'lyplay 0 0', 'lyplay 0 1']
    ops += recorded(2)   # an eye's picture under the world: by both copies, not wanted, for one eye alone
    for f, on in ((0, 1), (0x10000000, 0xFF), (0xEFFFFFFF, 1), (0, 0), (0x10000000, 0)):
        ops += ['lyunder 0 %x %x 14000000 5dc00' % (on, f), 'lyunder 1 %x %x 18000010 40' % (on, f), 'lyplay 0 0', 'lyplay 0 1']
    ops += ['lyunder 0 2 0 0 0', 'lyplay 0 0', 'lyplay 0 1', 'lyunder 1 2 0 0 0']
    for n in (0, 1):
        ops += ['lyturn %x' % n, 'lyplay 2 0', 'lyplay 2 1']
    cases = [(NORMAL, START + x, None) for x in turns(ops)]
    others = ['lyplay %x %x' % (k, n) for n in (3, 0xFFFFFFFF) for k in (0, 1, 2)]   # screens that are none: the last eye's again
    cases.append((NORMAL, START + recorded(3) + ['lyplay 0 0'] + others + ['lyplay 2 1'] + others + lists + ['lyput skip 1', 'lyplay 0 2', 'lyplay 1 1'] + others[1:3], None))
    for without in (['nolist 0'], ['nolist 1'], ['nolist 0', 'nolist 1'], ['viewport 2']):
        cases.append((NORMAL, START + lists + ['lyput skip 1', 'fdblock 1', 'fdfresh'] + ['lyput ' + w for w in without] + recorded(2) + ALL, None))
    for without in (['bare'], ['bare', 'nolist 0'], ['nolist 1', 'bare'], ['nolist 0', 'nolist 1', 'bare']):
        cases.append((NORMAL, START + lists + ['lyput skip 1'] + ['lyput ' + w for w in without] + recorded(2) + ALL, None))
    picks = EYES + CAMERAS + ['lypick %x %x' % (n, k) for k in (0, 1, 2, 3, 0xFFFFFFFF) for n in (0, 1, 2, 3)]
    for i, pieces in ((0, ()), (1, (2,)), (2, (0, 3)), (0, (1, 0, 5))):   # at a cursor a list has been written at already
        picks += ['lypick %x %x' % (i, i), 'fdkeep %x 1 0' % i]
        for n in pieces:
            picks += ['fdkeep %x 2 %x' % (i, n), 'fdkeep %x 3 40' % i]
        picks += ['lyview %x' % i, 'fdkeep %x 2 1' % i, 'lyview %x' % i, 'fdkeep %x 4 0' % i]
    cases.append((NORMAL, START + picks, None))
    # the three screens' draws whole, with everything that is ported and nothing left out of the world's part
    whole = lists + ['lyput skip 1', 'lyput pool1 1', 'lyput list 2 1', 'lyput list 3 1', 'lyunder 1 1 0 14000000 5dc00', 'fdtask 210 0', 'fdtask 211 1']
    whole += ['fdtask 214 2', 'fdtask 218 6', 'fdtask 21c 6', 'fdtask 220 0', 'fdslot', 'fdslot 1', 'fdslot 2']
    whole += ['fdtask 218 7', 'fdtask 21c 7', 'fdslot 1', 'fdtask 220 1', 'fdslot 2', 'fdtask 218 4', 'fdslot 1', 'fdslot 2']
    cases.append((NORMAL, START + whole, None))
    seen = []
    for l, r, b, t, n, f in ((-1, 1, -.6, .6, 1, 1000), (-.5, .7, -.2, .9, .5, 80), (3, 5, -4, -1, 2, 2.5), (1, -1, .6, -.6, 1, 10)):
        seen += [frustum(s, e, l, r, b, t, n, f) for s in (0, 1, 2) for e in (0, 1)] + [frustum(3 + i, 0, l, r, b, t, n, f) for i in (0, 1, 2)]
        for near, far in ((.1, 1000), (1, 2), (0, 5), (-3, 0), (1e-20, 1e20)):
            seen += ['lyput near ' + FS(near), 'lyput far ' + FS(far)] + ALL
    first = lists + ['lyput skip 1'] + ['lyput used %x 2' % i for i in (0, 1, 2)] + recorded(1)
    cases += [(NORMAL, START + x, None) for x in turns(first + seen)]
    r = random.Random(366)
    odd = []
    for _ in range(40):
        words = [r.choice(ODD) if r.random() < .3 else FS(r.uniform(-4, 4)) for _ in range(16)]
        odd += ['lyproj %x %x ' % (r.randrange(3), e) + ' '.join(words) for e in (0, 1)]
        odd += ['lyput near ' + r.choice(ODD + [FS(.5)] * 9), 'lyput far ' + r.choice(ODD + [FS(50)] * 9), 'lyplay 0 0', 'lyplay 0 1']
    cases += [(NORMAL, START + x, None) for x in turns(odd)]
    lit = ['rqfill'] + color_set(0x30, 1) + color_set(0x31, 0) + color_set(0x32, 2, center=(-4.0, 1.0, 9.0))
    for off in (0, 1):
        for bits in (0, 0x20):
            cases.append((NORMAL, START + lit + CAMERAS + lists + ['lyput skip 1', 'rcp lfa7 1 %x' % off, 'lyput flag 6 %x' % bits] + recorded(2) +
                          sum([['lyplay 2 %x' % n, 'rqseen'] for n in (0, 1, 2, 0)], []), None))
    stops = [(['lyput rs 0', 'lyplay %x %x' % (k, n)], at) for k, n, at in (
        (0, 0, '13225c'), (0, 1, '13225c'), (0, 2, '132278'), (0, 3, '13220c'), (1, 0, '1326e8'), (2, 0, '1327b0'), (2, 1, '1327b0'), (2, 2, '132850'))]
    stops += [(['lyput viewport 0', 'lyplay 0 0'], '130fb0'), (['lyput task 0', 'lyplay 0 0'], '130fac'),
              (lists + ['lyput viewport 0', 'lyplay 0 2'], '130d7c'), (lists + ['lyput task 0', 'lyplay 0 2'], '130d78'),
              (lists + ['lyput skip 1', 'lyplay 0 2', 'lyplay 0 3'], '132234'), (['lyplay 0 3'], '57d5cc'),
              (['lyput light 0', 'lyplay 2 0'], '132828'), (['rqgone 2', 'lyplay 2 0'], '132830'), (['lyput light 0', 'lyplay 2 2'], '16aa30'),
              (lists + ['lyput light 0', 'lyplay 2 2'], '16c068')]
    cases += [(NORMAL, START + list(x), 'fault@' + at) for x, at in stops]
    things = ['mdthings'] + ['mditem %x %x 0 %x 1' % (i, 5 - i, 0xF1 if i % 2 else 0x70) for i in range(4)]
    cases.append((NORMAL, START + things + ['mdfill 3 0 1', 'mdfill 6 2 3 1'] + recorded(1) + ['lyplay 0 2', 'lyplay 2 2'], None))   # meshes on the bottom screen
    startup_run.run(c, 'startup_world_drawn', cases, functions=DRAW_FUNCTIONS, dead=DRAW_DEAD, start=START)


@test('startup_world_lights', sources=startup_run.SOURCES + ME)
def world_lights(c):
    """The last three rows filled for one view with the file's lists, made-up ones and none, the lights off and on; each kind of
    light, on and off, with odd numbers for its place, its way and the view; more than a row holds; and every mark taken off."""
    r = random.Random(367)
    ops = LIGHTS + ON + ['rqone', 'rqends']
    ops += color_set(0x2F, 1, mark=1) + color_set(0x30, 1, 0, 1) + color_set(0x31, 2, 1) + color_set(0x32, 0, mark=1) + ['rqone', 'rqone']
    ops += [VIEW.replace(FS(-3), FS(8)), 'rqone', 'rcp lfa7 1 1', 'rqone', 'rcp lfa7 1 0', 'rqc 1', 'rqends', 'rqone', 'rqc 2', 'rqends', 'rqends']
    for j in range(16):
        ops += own_light(r, j, on=j % 5 != 3)
    ops += ['rqlist 0 1 ' + ' '.join('%x' % j for j in range(16)), 'rqlist 1 0 1 2 3', 'rqlist 2 1']
    for row, number in ((0, 0), (0x30, 7), (0x32, 0), (0x10030, 0x10001)):
        for j in (0, 1, 2):
            ops += ['rqlo %x %x %x %x ' % (j, row, number, own) + FS(1.5, -2, 3) for own in (0, 1, 0x80)]
    ops += ['rqset 30 10', 'rqset 31 11', 'rqset 32 12', 'rqone', 'rqends']
    ops += [poke('k%x' % j, 0x50 + b, 1, v) for j, v in ((0, 0xFF), (1, 1), (2, 2)) for b in (0, 1)] + ['rqends']   # their marks
    ops += ['rqinst 0 0 0', 'rqlut 0', poke('o0', ON_BYTE, 1, 1), 'rqlist 3 1 0']
    for kind in (8, 9, 0xA, 0xB, 0xC):
        ops += [poke('o0', KIND, 1, kind)]
        for _ in range(12):
            way = [r.choice(ODD) if r.random() < .3 else FS(r.uniform(-300, 300)) for _ in range(6)]
            view = [r.choice(ODD) if r.random() < .1 else FS(r.uniform(-2, 2)) for _ in range(24)]
            ops += [poke('o0', 0x40 + 4 * k, 4, way[k]) for k in range(3)] + ['rqview ' + ' '.join(view), 'rqlo 3 31 2 1 ' + ' '.join(way[3:])]
    cases = [(NORMAL, ops, None)]
    cases += [(NORMAL, LIGHTS + ON + x, at) for x, at in ((['rqlist 0 1 ff', 'rqlo 0 0 0 1 0 0 0'], 'fault@270ae8'),)]
    startup_run.run(c, 'startup_world_lights', cases, functions=LIGHT_FUNCTIONS, dead=LIGHT_DEAD, start=LIGHTS)
