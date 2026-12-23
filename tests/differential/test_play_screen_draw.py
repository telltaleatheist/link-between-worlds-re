"""The hearts on the play screen drawn (src/game/layout/drawer_batch.cpp; docs/startup-world.md, "Parts drawn together"): the screen of
test_play_screen.py with its rows of hearts, drawn as the interface draws a layout each frame ('rldraw', tests/objects/startup_render.py),
against the original in Unicorn. Compared: every GPU command, each pane's matrix and alpha, which panes of each heart show, how far each is
from the first, the drawer; and at every draw what our renderer was told with the commands."""
import os
import re
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import arm_original  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_play_screen import ME as SCREEN, NORMAL, START as PLAIN, P, life  # noqa: E402

ME = SCREEN + ['tests/differential/test_play_screen_draw.py']
START = [{'rgui': 'rgui 0 1', 'rtask 900000': 'rtask 1800000'}.get(o, o) for o in PLAIN]   # the interface's drawer set up
MADE = START + P('make')
DRAW = P('layout') + ['rldraw']
AGAIN = lambda *words: P('layout') + ['rldraw ' + w for w in words]


def shown(*l, n=28):
    return MADE + P(life(*l), 'do back', 'steps %x' % n)


TEN = shown(0x16, 0x28)   # five full ones and four empty ones that stay, the filling one half full between them
NAN = 0x7FC00000
BUTTON, FILLING, FLASHES, KEYS, GAUGE = 0x31E, 0x30A, 0x307, 0x302, 0x301   # the screen's other parts, by number, the last first
bits = lambda v: struct.unpack('<I', struct.pack('<f', v))[0]


def pane(i, k, **fields):
    """The k-th pane of heart i's part changed: 0 the part, 1 a heart's one picture."""
    return P(*['pane %x %x %s %x' % (i, k, n, v if isinstance(v, int) else bits(v)) for n, v in fields.items()])


def batch(first, *others):
    """The first batch made of these parts, with room in each for which of its panes show."""
    return P('rooms', 'batch clear', 'batch first %x' % first, *['batch add %x' % i for i in others])


def rows():
    """Every number of hearts that matters, the screen coming in and going out, and hearts that fill and empty."""
    more = lambda *l, n=0x14: P(life(*l), 'steps %x' % n) + DRAW
    out = [shown(*l) + DRAW for l in ((0x28, 0x28), (0x2A, 0x2C), (4, 0x2C), (0x4E, 0x50), (0, 0x50), (0x26, 0x50), (2, 4), (4, 4), (8, 8), (6, 0xC), (3, 8), (0, 0))]
    out += [shown(0x2A, 0x50, n=n) + DRAW for n in (1, 4, 9, 14)]
    out += [TEN + DRAW + P('do leave', 'steps %x' % n) + DRAW for n in (1, 6, 12)] + [TEN + P('do leave', 'steps 28') + DRAW]
    out.append(TEN + DRAW + more(0x19) + more(0x27, n=9) + more(0x28) + more(0x2C, 0x2C, n=5))
    out.append(shown(0x28, 0x28) + DRAW + more(0x21) + more(0, n=0x28) + more(3, n=7))
    return [(o, None) for o in out]


def changed():
    """A part or a pane of it hidden, faded, turned or colored, by which each side says what of the first the others follow."""
    hide = lambda i, k=0: pane(i, k, flags=0)
    out = [
        # one of the others, the first, a full one and an empty one; drawn before, so that what showed then is still there
        TEN + DRAW + hide(3) + DRAW, TEN + DRAW + hide(3) + hide(6) + DRAW, TEN + DRAW + hide(0) + DRAW + hide(7) + DRAW,
        TEN + hide(2, 1) + DRAW + hide(0, 1) + DRAW + P('steps 1') + DRAW,
        TEN + pane(0, 0, alpha=0x80) + pane(2, 0, alpha=0) + pane(3, 0, flags=1, alpha=0) + pane(4, 1, alpha=0) + pane(1, 1, alpha=0, flags=1) + DRAW + AGAIN('1 4', '1 2', '1 7'),
        TEN + pane(0, 1, alpha=0) + DRAW + pane(0, 1, flags=3) + DRAW + pane(0, 1, flags=1) + DRAW,
        TEN + pane(0, 0, alpha=0) + pane(7, 0, alpha=0, flags=1) + DRAW,
        # turned, sized and moved: the others' place alone counts
        TEN + pane(0, 0, rz=30.0, sx=1.5, sy=0.5) + pane(2, 0, rx=45.0, ry=10.0) + pane(3, 0, tx=-20.5, ty=33.25, tz=4.0) + pane(4, 0, tx=NAN) + AGAIN('1', '1 1'),
        TEN + pane(0, 1, colors=0x80402010) + pane(7, 1, colors=0xFFFFFFFC) + DRAW,
        shown(0x4E, 0x50) + pane(0, 1, colors=0x80402010) + DRAW, shown(0, 0x50) + pane(0, 1, colors=0x10203040) + pane(0, 0, alpha=0x90) + DRAW,
        TEN + pane(2, 0, flags=0x23) + pane(3, 0, flags=0x43) + pane(4, 0, flags=0x13) + AGAIN('0 0 0 1', '1 0 0 1'),
        # other trees: text, a pane with panes under it that is hidden, one part in another, parts that hold different layouts
        TEN + batch(BUTTON, 1, 2) + DRAW, TEN + batch(BUTTON, KEYS, FLASHES, GAUGE) + AGAIN('1') + pane(BUTTON, 4, flags=0) + AGAIN('1'),
        TEN + batch(FILLING, 1, KEYS) + AGAIN('1') + pane(FILLING, 2, flags=0) + AGAIN('1') + pane(FILLING, 2, flags=1) + pane(FILLING, 3, flags=0) + AGAIN('1'),
        TEN + batch(FILLING, GAUGE, 0) + pane(FILLING, 4, alpha=0) + pane(FILLING, 4, flags=3) + AGAIN('1'),
        TEN + P('adopt %x 3' % FILLING) + batch(FILLING, 1, 2) + AGAIN('1') + pane(3, 0, alpha=0) + AGAIN('1') + pane(3, 0, flags=1) + AGAIN('1') + pane(3, 0, flags=0) + AGAIN('1'),
        # a picture that comes after a hidden pane with seven under it, asked for by too low a number: another's hidden pane has that one
        TEN + pane(FILLING, 3, flags=0) + pane(GAUGE, 6, flags=0) + pane(GAUGE, 5, flags=1) + batch(GAUGE, FILLING, 1) + DRAW,
        TEN + batch(2, 1) + DRAW, TEN + batch(2) + DRAW,
        # both sorts of part at once; a picture that is on and says it goes with its alpha; no pane under a part, the first's or its own
        TEN + pane(2, 0, **{'for': 1}) + DRAW, TEN + pane(0, 1, flags=3) + pane(BUTTON, 0, flags=1) + DRAW + pane(BUTTON, 0, flags=3, alpha=0) + DRAW, TEN + P('orphan 2 1', 'orphan 0 1') + DRAW,
        # one that draws for others while the first of them is another: hidden, or faded away
        *[TEN + DRAW + pane(3, 0, **how) + P('lead 3') + AGAIN('0') for how in ({'flags': 0}, {'flags': 3, 'alpha': 0}, {})],
        # no room for which panes show, or for any part
        TEN + P('lose bytes 0') + DRAW, TEN + P('batch clear', 'batch first 2', 'put measured 0') + DRAW,
    ]
    return [(o, None) for o in out] + [
        (TEN + P('put measured 2') + DRAW, 'fault@232688'), (TEN + P('put measured 0') + DRAW, 'fault@232688'), (TEN + P('lose bytes 2') + DRAW, 'fault@232598'),
        (TEN + P('lose first') + DRAW, 'fault@5036e4'), (TEN + DRAW + P('lose away', 'other 0 0 4'), 'fault@2325c0'), (TEN + DRAW + P('other 9 0 4'), 'fault@232584')]


def alone():
    """The three functions called by themselves, with what no layout and no walk brings them."""
    matrix = [P('matrix 2 %x %x' % (how, bits(a))) for how in (0, 8, 0x18, 0x28, 0x2F, 0x30, 0x38) for a in (0.5, 1.0)] + [P('matrix 2 28 %x' % NAN)]
    every = [op for m in matrix for op in m]
    turns = lambda **k: pane(2, 0, **k) + P('matrix 2 28 3f000000')
    origins = [op for o in range(0, 0x100, 0x10) for op in pane(2, 0, origin=o) + P('matrix 2 20 3f800000')]
    out = [
        TEN + DRAW + every, TEN + DRAW + pane(2, 1, flags=0) + every, TEN + DRAW + pane(2, 0, flags=0) + every, TEN + DRAW + pane(2, 0, flags=0) + P('matrix 2 0 0', 'matrix 2 20 0', 'matrix 2 2 0'),
        TEN + DRAW + pane(2, 0, alpha=0) + every, TEN + DRAW + pane(2, 0, alpha=0, flags=1) + every, TEN + DRAW + pane(2, 0, flags=0x43) + every, TEN + DRAW + pane(2, 0, flags=0x17) + every,
        TEN + DRAW + pane(2, 0, flags=7) + every, TEN + DRAW + pane(2, 1, alpha=0x37) + every,
        TEN + DRAW + turns(rx=20.0) + turns(rz=-130.0) + turns(rx=0.0) + turns(ry=9.0) + turns(ry=0.0, rz=-0.0) + turns(rx=-0.0, ry=77.0) + turns(sx=NAN, tz=3.5),
        TEN + DRAW + origins,
        # a ring that starts further on, is full, is taken for empty or less, and room for fewer answers than there are panes
        TEN + DRAW + P(*['shown %x %x %x %x %x' % v for i in (2, BUTTON, FILLING, GAUGE) for v in (
            (i, 0x40, 0, 0, 0x40), (i, 0x40, 0x3E, 0, 0x40), (i, 0x40, 0x3E, 2, 0x40), (i, 3, 2, 0, 0x40), (i, 2, 1, 1, 5), (i, 2, 0, 2, 2), (i, 1, 0, 0, 0x40), (i, 0, 0, 0, 0x40),
            (i, 4, 3, 4, 0), (i, 0x40, 1, 0xFFFFFFFF, 1), (i, 0x40, 5, 0xFFFFFFFB, 0x40), (i, 0x40, 0, 0, 0xFFFFFFFF), (i, 0x40, 0, 0, 1))]),
        TEN + DRAW + pane(2, 0, flags=0) + P('shown 2 40 0 0 40', 'shown 2 40 0 3 40') + pane(2, 0, flags=3) + pane(2, 1, flags=0) + P('shown 2 40 0 0 40'),
        TEN + DRAW + P('batch add 7', 'shown 7 40 0 0 40') + [op for i in range(4) for k in (0, 1, 2, 0xFFFFFFFF) for n in (0, 1, 4) for op in P('other %x %x %x' % (i, k, n))],
        TEN + pane(2, 1, flags=0) + DRAW + P(*['other %x %x 4' % (i, k) for i in range(4) for k in range(4)]),   # past the last answer is the first
        TEN + DRAW + P('orphan 2 1', 'shown 2 40 0 0 40', 'shown 2 0 0 0 40'),   # one pane, and a ring with no room
    ]
    # what waits and the rows in use at the most there is room for, where the first is added and where another is
    out += [TEN + DRAW + P(*['each %x %x %x %x %x' % v for v in ((0, 0, 0, 0, 0), (0x16, 3, 3, 1, 1), (0x17, 3, 3, 1, 1), (0, 0x19, 0x19, 1, 1), (0, 1, 1, 0x1A, 0x1A), (1, 0x18, 3, 2, 2), (1, 0x19, 3, 2, 2),
                                 (1, 3, 3, 0x19, 2), (1, 3, 3, 0x1A, 2))]),
            TEN + DRAW + P('measure ffffffff', 'measure 0', 'measure 1')]
    given = TEN + pane(2, 0, flags=0x23)
    return [(o, None) for o in out] + [(given + P('matrix 2 20 3f800000'), 'fault@114e84')] + [
        (TEN + pane(2, 0, origin=o) + P('matrix 2 30 3f800000'), 'fault@' + stop) for o, stop in ((0x10, '26e398'), (0x20, '26e3a8'), (0x40, '26e3b8'), (0x80, '26e3c8'))]


FUNCTIONS = [(0x0026E1B0, 1308), (0x0067F578, 536), (0x005036A0, 344), (0x002325F8, 200), (0x0023256C, 140), (0x00503388, 684), (0x00403EA0, 120), (0x00403F40, 60),
             (0x004373AC, 100), (0x0043738C, 32), (0x004371D8, 108)]
# Ruled out by the functions themselves:
RING = 'a list of panes is a ring through its own head, so no link in it is null, and the count before says there is a child'
PANE = 'the pane whose next is asked for was itself just read through'
INDEX = 'the loop runs only while the number is under the count that is compared again here'
ADDED = 'the first was just added, or another before this one, so one waits at least'
DEAD = [(0x0067F630, 'failed'), (0x0067F70C, 'held'), (0x00503730, 'held'), (0x00503788, 'held'),                                    # RING
        (0x0067F730, 'failed'), (0x0067F738, 'held'), (0x0067F774, 'held'), (0x0067F778, 'failed'), (0x005037A0, 'held'),            # PANE
        (0x005037A4, 'failed'), (0x005037D0, 'held'), (0x005037D4, 'failed'),                                                        # PANE
        (0x00232678, 'failed'), (0x0023267C, 'held'), (0x00232680, 'failed'), (0x005035A8, 'held')]                                  # INDEX, ADDED


def run(c, name, cases, functions):
    startup_run.run(c, name, [(NORMAL, o, s) for o, s in cases], start=[TEN, MADE], functions=functions, dead=DEAD)


@test('play_screen_draw', sources=startup_run.SOURCES + ME)
def draw(c):
    run(c, 'play_screen_draw', rows() + changed() + alone(), FUNCTIONS)


@test('play_screen_told', sources=startup_run.SOURCES + ME)
def told(c):
    """What a heart's picture came from (docs/draw-record.md), which is in no command: its own part, whichever heart draws it. Ours alone."""
    startup_run.LITS[0] = startup_run.literals_line(arm_original.code_bin_path().read_bytes())
    look = P('steps 1') + DRAW + ['rltold 1']
    ops = ['main'] + TEN + look + pane(0, 0, flags=0) + look
    r = startup_run.ours(str(startup_run.build_cli()), startup_run.header(NORMAL), ops, 'the hearts told')
    lines = r.stdout.splitlines()
    c.check(len(lines) == len(ops), 'exit %d after %d ops: %s' % (r.returncode, len(lines), r.stderr[-300:]))
    if len(lines) != len(ops):
        return
    # each draw's pieces: {what each came from: where its first corner is across the screen}
    draws = lambda line: [dict(re.findall(r';(pane\d+\.\d+) at \d+\+6 \(([-\d.]+),', d)) for d in line.split(' | ')[0].split('|')]
    # only the resting hearts draw a pane number 1; a draw ends where the rows for places run out, in the middle of a pile
    seen = [{n: x for d in draws(l) for n, x in d.items() if n.endswith('.1')} for o, l in zip(ops, lines) if o == 'rltold 1']
    c.check([len(d) for d in seen] == [9, 8] and len(set(seen[0].values())) == 9, 'the resting hearts drawn: %r' % (seen,))
    c.check(set(seen[0].items()) - set(seen[1].items()) == {min(seen[0].items(), key=lambda i: float(i[1]))} and seen[1].items() <= seen[0].items(),
            'with the first full one hidden, %r of %r' % (seen[1], seen[0]))
