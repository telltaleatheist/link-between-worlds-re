"""What a new area changes (docs/render-task.md, "The area's environment"; area_change.cpp, and an animator's plays,
model_animator.cpp), against the original in Unicorn, on the asset singleton, lights and filters the render task's prepare
makes: the change of area whole (0x00273210) between areas whose environments are read from the player's own SceneEnv.byaml,
there and back; then each of the five functions it calls, and what they call, on made-up values where the file's do not
reach. The lights' entries are the test's own. Everything the calls write is compared (tests/objects/startup_area.py)."""
import random
import struct

import arm_original
import startup_run
import test_light_calc
import test_lights
from check import test
from test_light_calc import NAN, NEG_NAN, INF, NEG_INF, NEG_ZERO, DENORMAL, F, FS, color_set, own_light
from test_light_calc import poke as light_poke
from test_startup import _w

ME = ['tests/differential/test_area.py', 'tests/differential/test_light_calc.py', 'tests/differential/test_lights.py',
      'tests/differential/test_startup.py']
NORMAL = test_lights.NORMAL
ENV = 'Environment/'
MADE = ['rymake 0 %sGlassFilter.bch' % ENV, 'rymake 1 %sPEFilter.bch' % ENV, 'rymake 2 %sBattleChange.bch' % ENV, 'rymake 3 %sPESlitFilter.bch' % ENV]
START = test_lights.BASE + ['rlight', 'rqfill', 'rynew'] + MADE
FUNCTIONS = [
    (0x0016B5B8, 0x9C), (0x001B6F24, 0x144), (0x00130134, 0x2C), (0x004CF51C, 0x8C), (0x0016B8DC, 0xA8), (0x001DD0C0, 0x108),
    (0x004CE7F4, 0x10), (0x004D012C, 0x8), (0x002D4194, 0x1C), (0x0027355C, 0x34C), (0x00271AB8, 0x2D0), (0x0016A7E8, 0x90),
    (0x00271D94, 0x364), (0x00270784, 0xEC), (0x0027033C, 0x390), (0x001696F8, 0x29C), (0x00169344, 0x2AC), (0x003FAEF8, 0x78),
    (0x00272C20, 0x190), (0x003879FC, 0x2D0), (0x00387CE4, 0x20), (0x003879A8, 4)]
LINK = ['ryp g 25 1 0', 'ryactors 1', 'rylink 0 ' + FS(10, 2, -30), 'ryhis 0 1 0', 'ryslot 0 1 2', 'ryslot 18 1 3', 'ryslot 3 1 ff', 'ryroom 1 2', 'ryeye 2 ' + FS(12, 40, 25)]


def poke(name, off, n, v):
    return 'ryp %s %x %x %s' % (name, off, n, v if isinstance(v, str) else '%x' % v)


def items(i, *places):
    """Object i (an entry's) with these color sets to place: (set, place) each."""
    return [poke('o%x' % i, 4, 4, len(places)), poke('o%x' % i, 0xA0, 2, 2)] + [
        poke('o%x' % i, 0x10 + 4 * k, 4, s | 0x5A0000 | (p & 0xFF) << 24) for k, (s, p) in enumerate(places)]


def lit(r, areas=(0xFFFF, 0, 1, 2), first=0):
    """Entries for these areas: their color sets' lights, colors and numbers, and what puts the lights in their places; the
    first one shown."""
    ops = [o for j in range(16) for o in own_light(r, j)]
    for j in range(16):
        ops += [light_poke('o%x' % j, 0x30 + 4 * k, 4, r.getrandbits(32)) for k in range(4)]
    ops += ['rqlist 0 1 0 1 2 3', 'rqlist 1 1 4 5 6 7', 'rqlist 2 1 8 9 a b', 'rqlist 3 1 c d e f']
    for i, area in enumerate(areas):
        sets = [6 * i + k for k in range(6)]
        for k, s in enumerate(sets):
            ops += color_set(s, 0x10 + (i + (k > 3)) % 4, own=int((i, k) != (1, 1))) + [poke('d%x' % s, 0, 4, 0x20000 + s)]
            ops += [light_poke('s%x' % s, 0x18 + 4 * n, 4, F(r.uniform(0, 1))) for n in range(8)]
        ops += ['rqent %x %s 1 1 %x' % (i, ' '.join('%x' % s for s in sets), i & 1), poke('e%x' % i, 6, 2, area)]
        ops += items(2 * i, (sets[0], 1), (sets[3], 2), (sets[4], 0), (0x33, 3), (sets[5], -1))
    for i in range(len(areas), 8):
        ops += [poke('e%x' % i, 6, 2, 0x7777)]
    return ops + ['rcents 8', 'ryf74 %x' % first]


def flag_bit(number):
    """The bit an event flag has (0x00120B44's table, in the player's own code)."""
    at = 0x0069BC52 + 2 * number - 0x100000
    return struct.unpack_from('<H', arm_original.code_bin_path().read_bytes(), at)[0] & 31


def stages():
    """The game's own environments: a dungeon's, and those the story's flags bring on in it and in a field, there and back,
    each entry's fade and light followed for some frames."""
    r = random.Random(11)
    ops = lit(r, (0xFFFF, 0, 1, 2, 3, 4)) + LINK + ['rqenv %x 0 0 0 0 0 0' % i for i in range(5)]
    ops += ['ryread 0 FieldLight34_SW 0', 'ryread 1 FieldLight34_SW 1', 'ryread 2 FieldLight41_SW 0', 'ryread 3 DungeonHagure1 1', 'ryread 4 DungeonHagure1 3',
            'ryread 10 Common 0', 'ryread 11 DungeonEast 0', 'ryread 12 FieldLight34 0', light_poke('a', 0x1C, 4, 3)]
    follow, sword = 1 << flag_bit(1), 1 << flag_bit(390)
    maps = lambda live, a: 'rqmap 1 %x %x 0 1 3 5' % (live, a)
    area = ['rqarea 1', 'ryseen', 'rqent1 0', 'rqent1 1', 'rqent1 2', 'rqent1 3', 'ryseen']
    # the field's two and the ending's, each brought on by a flag of the story: the first on, the last over it, each off
    for live, a in ((follow, 0), (follow, 2), (follow, 0), (follow, 2), (follow, 8), (follow, 0), (follow | sword, 0), (follow | sword, 2), (follow | sword, 0),
                    (follow, 0), (follow, 0xA), (follow, 0)):
        ops += [maps(live, a)] + area
    # the dungeon's, which follow Link: by the area he is in
    ops += [light_poke('a', 0x1C, 4, 5), light_poke('a', 0x7CBC, 4, 10)]
    for on in (3, 4, 3, None, 4, None):
        ops += [light_poke('a', 0x7CC4, 2, on or 0), light_poke('a', 0x7CB8, 4, int(on is not None))] + area + ['rycall 7 6', 'rycall 7 8', 'rycall 7 7']
    return ops


def fades():
    """The lights' entry changed (0x0016B5B8): each kind of set on either side, the frames, no change at all; the numbers
    the instances and Link's models take, by their actors, the shown entry and the room."""
    r = random.Random(12)
    ops = lit(r) + LINK
    for area, frames in ((0, 30.0), (1, 1.0), (0xFFFFFFFF, 0.0), (2, -7.0), (1, 2.9), (0, NAN), (2, 1e10), (2, 45.0)):
        ops += ['rycall 0 %x %s' % (area, F(frames)), 'rqent1 1', 'rqent1 2']
    # sets with none on one side, not its own color, no lights; then no set to fade at all
    ops += ['rqent 0 0 ff 2 3 4 5 1 1 0', 'rqent 1 6 7 ff 9 a b 1 1 0', light_poke('s4', 0x14, 1, 0), light_poke('sb', 0x14, 1, 0), 'rqset 0 0', 'rqset 9 0',
            'ryf74 0', 'rycall 0 0 ' + F(9.0), 'rycall 0 ffffffff ' + F(9.0)]
    ops += ['rqent 0 ff ff ff ff ff ff 0 0 0', 'rycall 0 1 ' + F(5.0), 'rycall 0 ffffffff ' + F(5.0), 'rycall 0 ffffffff ' + F(5.0)]
    ops += ['rqlist 2 1', 'rycall 0 1 ' + F(5.0), 'rqlist 2 1 8 9 a b', 'ryf74 ff', 'rycall 0 1 ' + F(5.0), 'rycall 5']
    ops += ['ryf74 3', 'rqlist 2 1', 'rycall 0 1 ' + F(5.0), 'rqlist 2 1 8 9 a b']   # no lights in it at all
    # who asks for which number: by an actor of no profile, of the first or the second, gone, or by none
    ops += lit(r, first=1) + ['ryactor 1 400007 0 0', 'ryactor 2 800003 1 1', 'ryactor 3 c00001 1 0', 'rypair 0 1 400007', 'rypair 1 1 800003',
                              'rypair 2 1 c00001', 'rypair 3 1 c00002']
    ops += ['rycall 0 0 ' + F(3.0), 'rycall 0 1 ' + F(3.0), 'rypair 3 1 0', 'rycall 0 2 ' + F(3.0), 'ryactors 0', 'rycall 0 1 ' + F(3.0), 'ryactors 1',
            'rypair 0 0 0', 'rypair 1 0 0', 'rycall 0 0 ' + F(3.0)]
    # whether Link's light is his own: by the entry's object and its byte, or by the room
    for count, byte, kind in ((0, 1, 2), (1, 0, 2), (1, 1, 2), (0, 1, 0x11), (0, 0, 3)):
        ops += [poke('o3', 4, 4, count), poke('e1', 0x35, 1, byte), 'ryroom 1 %x' % kind, poke('l', 0xFA5, 1, count + 5), 'ryf74 1', 'rycall 5']
    ops += ['rqent 1 6 7 8 9 a b 1 0 0', 'rycall 5', 'ryhis 0 1 400007', 'rycall 5', 'ryhis 2 3 0', 'ryslot 18 0 0', 'rycall 5']
    return ops + ['ryroom 1 11', 'rylink 0 0 0 0', 'rycall 5', 'rygone 4', 'rycall 0 0 ' + F(5.0)]


def text(which, i, name=''):
    return 'rytext %s %x %s' % (which, i, name)


def environments():
    """The four functions of the asset singleton alone: the area's environment none, of each kind and past them; what each
    of the three in use says and what it leaves to the next."""
    r = random.Random(13)
    ops = lit(r, first=1) + LINK
    calls = ['rycall 1', 'rycall 2', 'rycall 3', 'rycall 4']
    color = lambda i, *v: [poke('v%x' % i, 0x348 + 4 * k, 4, F(q)) for k, q in enumerate(v)]
    place = lambda i, k, *v: [poke('v%x' % i, 0x368 + 12 * k + 4 * n, 4, F(q)) for n, q in enumerate(v)]
    effect = lambda i, *v: [poke('v%x' % i, 0x568 + 4 * k, 4, F(q)) for k, q in enumerate(v)]
    colors = lambda i: [poke('v%x' % i, 0x3A0 + 4 * k, 4, r.getrandbits(32) | (0xFF000000 if r.random() < 0.4 else 0)) for k in range(38)]
    area = lambda n: [poke('a', 0x7CAC, 4, n & 0xFFFFFFFF)]
    follow = lambda i, v: [poke('v%x' % i, 0x580, 1, v & 0xFF)]
    clear = lambda i: color(i, 0, 0, 0, 1) + effect(i, 0, 0, 0) + follow(i, 0) + [poke('v%x' % i, 0x57A, 2, 0), text('c', i), text('p', i)]
    ops += [light_poke('a', 0x1C, 4, 3)] + calls
    for i in (0x10, 0x11, 0x12, 0, 1):
        ops += place(i, 0, i, 1.5, -2.5) + place(i, 1, -i, 3.5, NAN) + colors(i)
    for kind in (0, 1, 2, 3, 0x7F, 0xFF, 0x80):   # by its own kind, with nothing else said
        ops += [poke('v0', 0x581, 1, kind)] + area(0) + follow(0, 1) + effect(0, 0.5, 0.25, kind + 1) + [
            text('c', 0, 'cs'), text('p', 0, 'PEFilter.bch'), poke('v0', 0x57A, 2, 0x300)] + calls
        ops += area(7) + calls + area(-1) + calls   # past the pool: its first; then none
    # what each says, before or after the others
    for case in range(48):
        for i in (0, 0x10, 0x11, 0x12):
            ops += clear(i)
            if r.random() < 0.5:
                ops += follow(i, r.choice((-1, 1, 2)))
            if r.random() < 0.4:
                ops += effect(i, 1, 2, r.choice((1.0, NAN, NEG_ZERO, DENORMAL)))
            ops += [poke('v%x' % i, 0x57A, 2, r.choice((0, 0, 1, 2, 3)) | r.randrange(4) << 8)]
            if r.random() < 0.5:
                ops += color(i, *[r.uniform(-0.2, 1.2) for _ in range(4)])
            ops += [text('c', i, 'c')] if r.random() < 0.5 else []
            ops += [text('p', i, r.choice(('PEFilter.bch', 'GlassFilter.bch', 'PEForestFog.bch')))] if r.random() < 0.5 else []
        ops += [poke('v0', 0x581, 1, r.randrange(4))] + area(r.choice((0, -1))) + [poke('a', 0x7CB4, 4, r.choice((0, 1, 30, 0xFFFFFFFF)))] + calls
    ops += [poke('g', 0x25, 1, 1), 'rycall 3', poke('g', 0x25, 1, 0)]   # no post effects at all
    # colors' parts as bytes
    ops += [o for i in (0x10, 0x11, 0x12) for o in clear(i)] + area(-1) + [text('p', 0x12, 'PEFilter.bch'), poke('v12', 0x57A, 2, 2)]
    for v in (1.0, 0.5, 1 / 255.0, -0.001, -1.0, -1 / 255.0, 2.0, 1e20, -1e20, 0.0, NAN, NEG_NAN, INF, NEG_INF, NEG_ZERO, DENORMAL):
        ops += color(0x12, v, 0.25, v, 0.5) + ['rycall 3']
        ops += color(0x12, 0.25, v, 0.5, v) + ['rycall 3']
    # an entry with neither object, with one, with the other; lists of colors shorter than the ones they are laid over
    for a, b in ((0, 0), (1, 0), (0, 1)):
        ops += ['rqent 1 6 7 8 9 a b %x %x 0' % (a, b), 'ryf74 1', poke('v10', 0x57B, 1, 1), poke('v11', 0x57B, 1, 2)] + follow(0x10, 2) + ['rycall 1'] + \
            area(0) + [poke('v0', 0x581, 1, 3), poke('v0', 0x57B, 1, 1)] + follow(0, 1) + ['rycall 1'] + follow(0, 0) + follow(0x10, 0) + ['rycall 1'] + area(-1)
    ops += [poke('v%x' % i, 0x57B, 1, 0) for i in (0, 0x10, 0x11)] + ['rycall 1']
    # none asked for by the area's own, over a stage's
    ops += [poke('v0', 0x581, 1, 3), poke('v0', 0x57A, 2, 1), text('p', 0x12, 'PEFilter.bch')] + area(0) + ['rycall 3'] + area(-1) + ['rycall 3']
    ops += [text('c', 0x11, 'cs')] + [poke('v11', 0x380 + 8 * k, 4, k) for k in range(4)] + ['rycall 2'] + \
        [o for v in (0, 0xFFFFFFFF, 2) for o in [poke('k', k, 4, v) for k in range(4)] + ['rycall 2']]
    return ops


def filters():
    """The post effects' filters (0x0027033C, 0x00270784): one, the same again, a second, a third in each one's place; the
    frames, the color; the holder's own filter covering the screen; one that waits; an animation started."""
    r = random.Random(14)
    show = lambda name, frames=0, color=None: 'ryshow %s%s %x %x %x' % (ENV, name, frames & 0xFFFFFFFF, color is not None, color or 0)
    hide = lambda n: 'rycall 6 %x' % (n & 0xFFFFFFFF)
    state = lambda k, done, of, on, color: [poke('f%x' % k, 0x18, 4, done), poke('f%x' % k, 0x1C, 4, of), poke('f%x' % k, 0x35, 1, on), poke('f%x' % k, 0x10, 4, color)]
    ops = [hide(3), show('PEFilter.bch'), show('PEFilter.bch', 0, 0x80112233), hide(-1), show('PEForestFog.bch', 12, 0xFF000000), show('PEFilter.bch', -4),
           show('PEForestFog.bch')]
    for on5, on6 in ((0, 0), (1, 0), (0, 1), (1, 1)):   # a third while the two are shown or not
        ops += state(5, 0, 9, on5, 0x40123456) + state(6, 9, 9, on6, 0x00123456)
        ops += [show('PEMorningFog.bch', 20), show('PEFilter.bch', 20, 7)]
    ops += [show('PEForestFog.bch', 20)]
    for done, of, on, color in ((0, 9, 1, 0x12345678), (0, 9, 1, 0x00345678), (9, 9, 1, 0x00345678), (0xFFFFFFFF, 9, 0, 0x12345678), (3, 9, 0x80, 0xFF000000)):
        for frames in (0, 1, 7, -1, 0x7FFFFFFF):
            ops += state(5, done, of, on, color) + state(6, of, done, on, color) + [hide(frames)]
    for own in ((0, 9, 0, 0xFF000000), (0, 9, 1, 0x00FFFFFF), (0, 9, 1, 0x01FFFFFF), (9, 9, 1, 0), (0x80000000, 9, 1, 0)):   # the holder's own over it
        ops += state(4, *own) + [show('PEForestFog.bch', 5), show('PEForestFog.bch', 5, r.getrandbits(32))]
    ops += state(4, 0, 9, 0, 0) + ['ryfil 20 5', show('PEForestFog.bch', 5), show('PEForestFog.bch', 5, 0x11), 'ryfil 20 ff', 'ryfil 1c ff', show('PEForestFog.bch', 0)]
    ops += ['ryfil 58 ff', 'ryfil 14 ff', show('PEHildaFilter.bch', 15), show('PEHildaFilter.bch', 15, 0x99), 'ryfil 18 ff', show('PEMorningFog.bch')]   # no heap of their own: the current one
    ops += ['ryshow @ 5 0 0', 'ryfil 14 ff', 'ryfil 18 ff', hide(5)]
    return ops


def plays():
    """An animator's plays (0x001696F8, 0x00169344): nothing asked, the same again, others while the first fade; from each
    frame, backward, to each end, round or not; no slot free; what does not start."""
    one = lambda n, first=0.0, rate=1.0, last=-1.0, share=1.0, loop=0xFF: '%x %s %x' % (n & 0xFFFFFFFF, FS(first, rate, last, share), loop)
    play = lambda k, frames, keep, *a: 'ryplay %x %x %x %s' % (k, frames & 0xFFFFFFFF, keep, ' '.join(a))
    ops = [play(2, 5, 0), play(2, 5, 0, one(0)), play(2, 5, 0, one(0)), play(2, 5, 0), play(2, 0, 1, one(1)), play(2, -3, 0, one(0)), play(2, 1, 0, one(1))]
    ops += ['ryanim 3 3', play(3, 10, 0, one(0), one(1)), play(3, 10, 0, one(0), one(1)), play(3, 10, 0, one(0)), play(3, 10, 0, one(1), one(0), one(2)),
            poke('n3', 0xA4, 4, 1), play(3, 4, 0, one(0, 3.5)), play(3, 4, 0, one(2), one(1)), poke('n3', 0xA4, 4, 0)]
    for share in (0.5, 0.49999997, 0.0, NEG_ZERO, -0.75, NAN, NEG_NAN, INF, DENORMAL, 1.0):
        ops += [poke('n3', 0x88, 4, F(share)), play(3, 7, 0, one(2), one(0)), poke('n3', 0x88, 4, F(share)), play(3, 7, 1, one(0))]
    for first in (0.0, NEG_ZERO, 4.0, NAN):
        for rate in (1.0, -1.0, 0.0, NEG_ZERO, NAN):
            for last in (-1.0, 0.0, NEG_ZERO, 12.0, NAN):
                ops += [play(3, 3, 0, one(0, first, rate, last)), play(3, 3, 0, one(1, first, rate, last, 0.5, 0x80))]
    ops += [play(3, 3, 0x200 | keep, one(1, 2.0, 0.5, 8.0, 0.75), one(k)) for keep in (0, 1) for k in (0, 2)]
    ops += [play(3, 3, 0, one(k & 1, 1.0, 1.0, -1.0, 1.0, loop)) for k, loop in enumerate((0, 1, 0x7F, 0xFF, 0x80, 0))]
    for byte in (0, 1, 3, 0xFE):   # whether the animation itself goes round; its kind
        ops += [poke('u3', 4, 1, byte), poke('u3', 5, 1, byte), play(3, 3, 0, one(0)), play(3, 3, 0, one(1))]
    ops += [play(3, 3, 0, one(-1), one(0)), play(3, 3, 0, one(0x7FFFFFFF), one(1)), poke('t3', 1, 4, 0), play(3, 3, 0, one(1), one(0)), play(3, 3, 0, one(1))]
    # slots: a play with none, one past them, none free
    ops += [play(3, 3, 0, one(0), one(0)), poke('p3', 0, 1, 0xFF), poke('p3', 1, 1, 0x7F), poke('n3', 0x88, 4, F(0.7)), play(3, 3, 0, one(0)),
            poke('n3', 0x88, 4, 0), play(3, 3, 0, one(0), one(0), one(0)), poke('p3', 8, 1, 0x80), poke('n3', 0x88, 4, 0), play(3, 3, 0, one(0))]
    ops += [poke('q3', k, 1, 1) for k in range(6)] + [play(3, 3, 0, one(0), one(0)), poke('n3', 0x90, 4, 0), play(3, 3, 0, one(0)), poke('n3', 0x90, 4, 6)]
    # tracks another part of the game moves itself: left out
    ops += [poke('q3', k, 1, 0) for k in range(6)] + [poke('s3', 0, 2, 0), poke('s3', 1, 2, 0xFFFF), poke('n3', 0x98, 4, 1), play(3, 3, 0, one(0), one(2)),
            poke('n3', 0x98, 4, 2), play(3, 3, 0, one(2)), poke('s3', 0, 2, 5), poke('s3', 1, 2, 0), play(3, 3, 0, one(0)), poke('n3', 0x98, 4, 1),
            play(3, 3, 0, one(2)), play(3, 3, 0, one(0)), poke('n3', 0x98, 4, 0), play(3, 3, 0, one(0))]
    # room for one: the second array's, one play fewer
    ops += [poke('p3', 8, 1, 0x7F), poke('n3', 0x88, 4, 0), play(3, 3, 0, one(2)), poke('n3', 0x18, 4, 0), poke('n3', 0x88, 4, F(0.75)), play(3, 3, 0, one(0)),
            play(3, 3, 0x100), poke('n3', 0xC, 4, 0), play(3, 3, 0x100), poke('w3', 0, 4, 0), poke('q3', 0, 1, 0), play(3, 3, 0, one(0)), poke('w3', 0, 4, 1),
            poke('q3', 0, 1, 0), poke('j3', 0, 4, 0), play(3, 3, 0, one(2)), poke('j3', 0, 4, 1), poke('n3', 0xC, 4, 0xFFFFFFFF), play(3, 3, 0x100),
            poke('n3', 0x88, 4, F(0.75)), play(3, 3, 0, one(0))]
    return ops + [poke('n3', 0x18, 4, 0), poke('n3', 0x88, 4, 0), play(3, 3, 0, one(2)), 'ryanim 2 2', play(2, 3, 0, one(0)), play(2, 3, 0, one(1), one(0))]


def places():
    """An entry's lights following Link (0x003879FC): before the first step and after it, the camera anywhere, the two other
    places fixed or not, after a landing, on the stairs."""
    r = random.Random(15)
    ops = lit(r) + LINK + ['rycall 7 0', 'rycall 7 0', 'rycall 7 2']
    eye = lambda *v: 'ryeye 2 ' + FS(*v)
    where = lambda *v: 'rylink 0 ' + FS(*v)
    flags = lambda v: poke('o0', 0xA0, 2, v)
    for on in range(0x40):
        ops += [flags(on | 0x200 * (on & 1)), eye(on, 30, 9), where(-on, 1, 4), 'rycall 7 0']
    for landed, stairs in ((1, 0), (2, 0), (0x80, 0), (0xFF, 0), (0, 1), (3, 0x80), (0, 0)):
        for on in (2, 3, 6, 7, 0xB, 0xF):
            ops += [flags(on), poke('l', 0xFAA, 1, landed), poke('l', 0xFA9, 1, stairs), 'rycall 7 0', poke('l', 0xFAA, 1, 0), 'rycall 7 0',
                    poke('l', 0xFA9, 1, 0), 'rycall 7 0', 'rycall 7 0']
    ops += [flags(3), poke('l', 0xFAA, 1, 1), 'rycall 7 0', poke('l', 0xFAA, 1, 0)] + ['rycall 7 0'] * 22
    for count, of in ((0xFFFFFFFE, 0xFFFFFFFF), (0, 1), (5, 5), (6, 5), (3, 0x80000000)):
        ops += [flags(3), poke('o0', 0x88, 4, count), poke('o0', 0x8C, 4, of), poke('o0', 0x90, 4, F(0.3)), 'rycall 7 0']
    ops += [poke('o0', 0x8C, 4, 0)]
    for v in (NAN, NEG_NAN, INF, NEG_INF, NEG_ZERO, DENORMAL, '0', '7f7fffff', 1e-20, 1e19):
        for k in range(3):
            p = [5.0, -6.0, 7.0]
            p[k] = v
            ops += [flags(2), eye(*p), where(5, -6, 7), 'rycall 7 0', flags(2), eye(5, -6, 7), where(*p), 'rycall 7 0', flags(0xA), eye(*p), 'rycall 7 0']
    ops += [flags(2), eye(1, 2, 3), where(1, 2, 3), 'rycall 7 0', eye(4, 5, 6)]   # the camera where he is: the way as it was
    for how in (0, 1, 2, 0xFF):
        ops += [poke('o0', 0xA2, 1, how), flags(3), 'rycall 7 0']
    for _ in range(12):
        ops += [flags(3), eye(*[r.uniform(-90, 90) for _ in range(3)]), where(*[r.uniform(-90, 90) for _ in range(3)]), 'rycall 7 0']
    return ops + [poke('o0', 4, 4, 0xFFFFFFFF), 'rycall 7 0', poke('o0', 4, 4, 0), 'rycall 7 0', 'rycall 7 1']


CASES = (stages, fades, environments, filters, plays, places)


def stops():
    """Where the original stops, or ours stops and it goes on past its data."""
    ops = lit(random.Random(16)) + LINK
    show = lambda name: 'ryshow %s%s 5 0 0' % (ENV, name)
    play = lambda *n: 'ryplay 3 3 0 ' + ' '.join('%x %s ff' % (k, FS(0, 1, -1, 1)) for k in n)
    ended = lambda n, last, loop: 'ryplay 3 3 0 %x %s %x' % (n, FS(0, 1, last, 1), loop)
    use, on = 'rycall 0 1 ' + F(5.0), poke('o0', 0xA0, 2, 2)
    fog, a = show('PEForestFog.bch'), show('PEFilter.bch')
    out = [(['rygone 0', use], '16b5b8'), (['rycall 0 55 ' + F(5.0)], '1b6f40'), ([poke('l', 0x90, 4, 0), use], '1b6f40'), (['rygone 1', use], '13013c'), (['rqlist 0 1 0 1', use], '2fec10')]
    out += [(['ryroom 0 0', 'rycall 5'], '16b928')]
    out += [(['rylink %d 0 0 0' % k, 'rycall 5'], pc) for k, pc in ((1, '1dd0c0'), (2, '1dd0d4'), (3, '4ce7f8'), (4, '1dd0f4'), (5, '1dd0f8'))]
    out += [(['ryhis ff 1 0', 'rycall 5'], '4ce804'), (['ryhis 0 ff 0', 'rycall 5'], '4ce804')]
    out += [(['ryactor 1 400007 2 0', 'ryhis 0 1 400007', 'rycall 5'], 'notported@1dd1c0')]
    out += [([on, 'rygone 0', 'rycall 7 0'], '387a64'), ([on, 'ryeye 0 0 0 0', 'rycall 7 0'], '588f14'), ([on, 'rylink 1 0 0 0', 'rycall 7 0'], '387af0'),
            ([on, 'ryeye 1 0 0 0', 'rycall 7 0'], '115c70'), ([poke('o0', 0xA0, 2, 0xA), 'ryeye 1 0 0 0', 'rycall 7 0'], '387ae0'),
            ([on, 'rylink 6 0 0 0', 'rycall 7 0'], '115c74')]
    out += [(['rygone 0', 'rycall 1'], '27360c'), (['ryf74 ff', 'rycall 1'], '273610'), (['ryuse 2 ff', 'rycall 1'], '273688'),
            ([poke('v12', 0x580, 1, 1), 'ryuse 1 ff', 'rycall 1'], '273724'), (['ryuse 1 ff', 'rycall 2'], '271cdc'), (['rygone 3', 'rycall 3'], '271da8'),
            (['ryuse 1 ff', 'rycall 3'], '271ec8'), (['rygone 2', 'rycall 3'], '2707c8'), ([text('p', 0x12, 'PEFilter.bch'), 'rygone 2', 'rycall 3'], '270364'),
            (['ryuse 1 ff', 'rycall 4'], '272d14'), (['rygone 0', 'rycall 4'], '272d54')]
    out += [([fog, poke('f5', 4, 4, 0), a], '270404'), ([fog, a, poke('f6', 0x35, 1, 0), poke('f6', 0x24, 4, 0), show('PEMorningFog.bch')], '2704a8'),
            (['ryfull', fog], '16cf54'), (['ryfil 10 ff', fog], '27059c')]
    three = ['ryanim 3 3', play(0, 1)]
    out += [(three + [poke('n3', 0x88, 4, 0), play(2), poke('n3', 0x94, 4, 0), poke('n3', 0x88, 4, 0), play(1)], '169818'),
            (three + [poke('n3', 0x88, 4, F(0.75)), poke('n3', 0x94, 4, 0), play(2)], '1698b4'),
            (three + [poke('n3', 0x1C, 4, 1), poke('n3', 0x88, 4, 0), play(2)], 'ours@169840'), ([poke('n3', 8, 4, 0), play(0)], '1693a0'),
            (['ryanim 3 3', poke('n3', 0x10, 4, 1), play(0, 1)], '1693d8'), ([poke('t3', 0, 4, 1), ended(0, -1.0, 1)], '1693f0'),
            ([poke('t3', 0, 4, 1), ended(0, 9.0, 0xFF)], '16940c'), ([poke('t3', 0, 4, 1), ended(0, 9.0, 1)], '169518'),
            ([poke('r3', 0, 4, 1), play(0)], 'ours@1695b8')]
    return [(ops + do, pc if '@' in pc else 'fault@' + pc) for do, pc in out]


DEAD = (
    _w('an index is tested against its count before the entry is read: the loop just did, or it is one of a fixed few',
       *[(pc, 'failed') for pc in (0x00169370, 0x00169374, 0x00169378, 0x001694A0, 0x001694A4, 0x001694EC, 0x001694F0, 0x00169504,
                                   0x00169508, 0x0016950C, 0x00169584, 0x001695D4, 0x001695D8, 0x0016975C, 0x00169760, 0x0016976C,
                                   0x00169774, 0x001697D4, 0x001697D8, 0x001697DC, 0x001697F8, 0x00169800, 0x00169870, 0x00169874,
                                   0x00169878, 0x00169894, 0x0016989C, 0x001698EC, 0x001698F0, 0x001698F8, 0x0016A830, 0x0016A838,
                                   0x0016B5EC, 0x0016B5F4, 0x0016B60C, 0x0016B610, 0x001B6F4C, 0x001B6F78, 0x001B6FCC, 0x001B6FD0,
                                   0x00270360, 0x00270378, 0x0027043C, 0x0027047C, 0x0027049C, 0x002704BC, 0x002704D4, 0x00270530,
                                   0x0027053C, 0x002707C4, 0x002707DC, 0x002707F8, 0x00270824, 0x00271B90, 0x00271B98, 0x00271BEC,
                                   0x00271BF4, 0x00271C48, 0x00271C50, 0x00271CA8, 0x00271CB0, 0x00271CD0, 0x00271CF0, 0x00271EB0,
                                   0x00272D04, 0x00272D28, 0x00273678, 0x0027371C, 0x00273814, 0x0027381C, 0x00273838, 0x00273840,
                                   0x00387C1C)],
       *[(pc, 'held') for pc in (0x0016937C, 0x001694A8, 0x00169514, 0x00169534, 0x00169538, 0x00169588, 0x00169764, 0x00169778,
                                 0x001697E0, 0x0016987C, 0x001698FC, 0x0016A834, 0x0016B5F0, 0x0016B614, 0x001B6FD4, 0x00271B94,
                                 0x00271BF0, 0x00271C4C, 0x00271CAC, 0x00271CD4, 0x00271CF4, 0x00271EB4, 0x00272D08, 0x00272D2C,
                                 0x0027367C)]) +
    _w('dead: the pool\'s environment is an address in the singleton: never null',
       (0x002735B8, 'held'), (0x00271B0C, 'held'), (0x00271E00, 'held'), (0x00272C70, 'held')) +
    _w('dead: the entry shown is the one just looked at',
       (0x0016B900, 'failed'), (0x0016B904, 'failed')) +
    _w('dead: a fade is of at least one frame',
       (0x001B7034, 'held'), (0x001B7040, 'held'), (0x001B7044, 'held'), (0x00270618, 'failed'),
       (0x0027061C, 'run'), (0x00270620, 'run'), (0x002706C4, 'failed'), (0x002706C8, 'run')) +
    _w('dead: the guard of a run-time static answers 0 only when another thread set it up meanwhile; one thread runs here',
       (0x001DD16C, 'held')) +
    _w('the call that is not ported: both stop there',
       (0x001DD1C0, 'run')) +
    _w('dead: of the two fixed places the first\'s number is below 2, so the way for one past them is never taken',
       (0x00273700, 'failed'), (0x0027373C, 'held')) +
    _w('dead: the filter\'s name is at most 127 characters, made sure of its end before the compare (0x002703A8)',
       (0x00270424, 'failed')) +
    _w('dead: the filter found is not null',
       (0x00270448, 'held')) +
    _w('dead: a move under way has a frame to go, so neither count is 0 and they differ where they are compared',
       (0x00387B90, 'failed'), (0x00387B94, 'held'), (0x00387B98, 'failed')) +
    _w('dead: a light placed and moved already has left before its rate is asked for',
       (0x00387C8C, 'failed')))


@test('startup_area', sources=startup_run.SOURCES + ME)
def area(c):
    cases = [(NORMAL, START + part(), None) for part in CASES] + [(NORMAL, START + ops, stop) for ops, stop in stops()]
    startup_run.run(c, 'startup_area', cases, dead=DEAD, start=START, functions=FUNCTIONS)


def waits():
    """The filter that waits (0x002706E0): none, and one, with the holder's own filter over the screen, on its way and off; the frames."""
    show = lambda name, frames=0: 'ryshow %s%s %x 0 0' % (ENV, name, frames)
    own = lambda done, of, on, color: [poke('f4', 0x18, 4, done), poke('f4', 0x1C, 4, of), poke('f4', 0x35, 1, on), poke('f4', 0x10, 4, color)]
    ops = ['rycall 8 5', show('PEFilter.bch'), show('PEForestFog.bch', 5)]
    for state in ((0, 9, 0, 0xFF000000), (0, 9, 1, 0x00FFFFFF), (0, 9, 1, 0x01FFFFFF), (9, 9, 1, 0x00FFFFFF), (8, 9, 1, 0), (0x80000000, 9, 1, 0)):
        for frames in (0, 1, 7, 0xFFFFFFFF, 0x7FFFFFFF):
            ops += own(*state) + ['ryfil 1c ff', 'ryfil 20 5', 'rycall 8 %x' % frames, 'rycall 8 %x' % frames]
    return ops + own(0, 9, 1, 0) + [show('PEForestFog.bch', 5), 'ryfil 20 6', 'rycall 8 3']


@test('startup_area_waits', sources=startup_run.SOURCES + ME)
def area_waits(c):
    startup_run.run(c, 'startup_area_waits', [(NORMAL, START + waits(), None)], start=START, functions=[(0x002706E0, 156)])
