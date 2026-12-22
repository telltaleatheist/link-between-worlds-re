"""Layouts' animations played (src/game/layout/animation.cpp, src/game/common/layout_holder.cpp and object_0070b800.cpp;
docs/startup-world.md, "Layouts' animations"), with the player's dump's own animation files, against the original in
Unicorn ('ranim', tests/objects/startup_layout_anim.py).
"""
import os
import random
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
import test_layout_build  # noqa: E402
from test_layout_build import COMMON, FIELD, GAME, MENU, blocks, panes_for_stops, pat, u16, u32  # noqa: E402
from test_layout_draw import BASE  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_layout_anim.py', 'test_layout_draw.py', 'test_layout_build.py',
                                          'test_game_ui_setup.py')]
ARCHIVES = ['Lyt_' + n for n in ('Boot', 'Collect', 'Common', 'Dark', 'Demo', 'Dungeon', 'Ending', 'Field', 'Game', 'Light',
                                 'Menu', 'Versus', 'Obaba', 'PowerUp', 'Rental', 'Stadium')]


def bits(f):
    return struct.unpack('<I', struct.pack('<f', f))[0]


def anim_files():
    """Every animation file of the dump's layout archives: the archive's slot, the file's name and its bytes."""
    import szs_reader
    rom = szs_reader.open_dump(os.environ['ALBW_DUMP'])
    for slot, archive in enumerate(ARCHIVES):
        for path in [p for p in rom.files if p.endswith('/%s.arc' % archive)][:1]:
            data = rom.read(path)
            sarc = szs_reader.Sarc(szs_reader.yaz0_decompress(data) if data[:4] == b'Yaz0' else data)
            for e in sarc.entries:
                if e.name.endswith('.bflan'):
                    yield slot, e.name.split('/')[-1][:-6], sarc.read(e)


def curves(b):
    """Each curve of an animation file with slopes (type 2): its keys' bytes."""
    for kind, at in blocks(b):
        if kind != 'pai1':
            continue
        for i in range(u16(b, at + 0xE)):
            content = at + u32(b, at + u32(b, at + 0x10) + 4 * i)
            for k in range(b[content + 0x1C]):
                info = content + u32(b, content + 0x20 + 4 * k)
                for j in range(b[info + 4]):
                    target = info + u32(b, info + 8 + 4 * j)
                    if b[target + 2] == 2:
                        keys = target + u32(b, target + 8)
                        yield b[keys:keys + 12 * u16(b, target + 4)]


def curve(keys, frames):
    return 'ranim curve %s %x ' % (keys.hex(), len(keys) // 12) + ' '.join('%x' % (f if isinstance(f, int) else bits(f))
                                                                          for f in frames)


def around(keys):
    """Frames before the first key, on, near and between its keys, and past the last."""
    at = [struct.unpack_from('<f', keys, i)[0] for i in range(0, len(keys), 12)]
    out = [at[0] - 1.0, -1.0, 0.0]
    for a, b in list(zip(at, at[1:] + [at[-1] + 7.0])):
        out += [a, a - 0.0005, a + 0.0005, a - 0.0015, a + 0.0015, a + 1.0, a + (b - a) / 3, a + (b - a) / 2]
    return out + [at[-1] + 1.0, 100000.0]


def key(*rows):
    return b''.join(struct.pack('<3f', *r) for r in rows)


NAN, INF = float('nan'), float('inf')
# Curves no file has: keys on one frame at each end and in the middle, out of order, of no length, and not numbers.
ODD = [(0.0, 1.0, 0.5), (4.0, 2.0, -0.5), (4.0, 5.0, 0.25), (9.0, 3.0, 0.0)]
MADE = [key(*ODD), key(ODD[0], ODD[1], ODD[2]), key(ODD[1], ODD[2], ODD[3]), key(ODD[1], ODD[2]),
 key(ODD[1], ODD[2], ODD[2], ODD[3]),
        key(ODD[3], ODD[0], ODD[1], ODD[2]), key((0.0, NAN, 1.0), (4.0, 1.0, 0.0), (8.0, 1.0, NAN)),
        key((NAN, 1.0, 1.0), (4.0, 2.0, 0.0), (8.0, 3.0, 1.0)), key((0.0, 1.0, 1.0), (NAN, 2.0, 0.0), (8.0, 3.0, 1.0)),
        key((0.0, 1e-40, 0.0), (8.0, 3e-39, 0.0)), key((0.0, 1e38, 1e38), (3.0, -3e38, 1e38)), key((0.0, -INF, 0.0), (3.0,
         INF, 0.0)),
        key(*[(float(i * i), i * 0.7, i * -0.3) for i in range(17)])]
NOT_NUMBERS = [0x7FC00000, 0xFFC00000, 0x7F800000, 0xFF800000, 0x80000000, 1, 0x80000001]


def curve_cases(per=2500):
    """The dump's curves and the made ones, `per` to a case."""
    seen = sorted({c for _, _, b in anim_files() for c in curves(b)}, key=lambda c: (len(c), c))
    ops = [curve(k, around(k) + NOT_NUMBERS) for k in MADE] + [curve(k, around(k)) for k in seen]
    return [BASE + ops[i:i + per] for i in range(0, len(ops), per)]


@test('startup_layout_curves', sources=startup_run.SOURCES + ME)
def layout_curves(c):
    startup_run.run(c, 'startup_layout_curves', [(NORMAL, o, None) for o in curve_cases()], functions=[(0x003FF720, 376)])


_anims = {}


def anim_file(slot, name):
    if not _anims:
        _anims.update({(k, n): b for k, n, b in anim_files()})
    return _anims[slot, name]


def text(s):
    return s.encode().hex()


def ranim(verb, *words):
    return ' '.join(['ranim', verb] + ['%x' % (bits(w) if isinstance(w, float) else w & 0xFFFFFFFF) for w in words])


def hold(slot, layout, *anims):
    """A holder of `layout`, its text boxes plain panes, and `anims` bound to it (None: that place left empty)."""
    test_layout_build.ARCHIVES.setdefault(slot, ARCHIVES[slot])
    return [op for op in panes_for_stops(slot, layout) if not op.startswith('missing')] + [
        'ranim hold %s ' % text(layout) + ' '.join(text(a) if a else '-' for a in anims)]


def base(*slots, heap='600000'):
    return [{'rtask 200000': 'rtask ' + heap}.get(op, op) for op in BASE] + ['rarc %x 1' % s for s in slots if s != COMMON]


# Between them these have every kind of target, and every index and type of each, that the dump's files the game takes do.
FILES = [(GAME, 'Gm_SRCListPanel', 'GetMedal'), (MENU, 'Mn_FileSelectBtn', 'SetBtn'), (COMMON, 'Cm_SelectFrame', 'Wait'),
         (GAME, 'Gm_GameOverBtn', 'Loop'), (GAME, 'Gm_HeartActive', 'Life2-3'), (GAME, 'Gm_SRCSignBoardT', 'Loop'),
         (GAME, 'Gm_SelectItemPanel', 'Scroll'), (GAME, 'Gm_GameOverBtn', 'OnOff'), (GAME, 'Gm_ItemSelectBaloonB', 'YBtn'),
         (FIELD, 'Gm_AreaMapArrow', 'InR'), (GAME, 'Gm_SRCSettingT', 'Change'), (GAME, 'Gm_HeartActive', 'Life3-4')]
# 125 of the 907 have the format's version 2.2, which the game refuses: it then reads its contents through null.
OLD = (GAME, 'Gm_Heart', 'Life0-1')


def values(slot, layout, anim):
    """The layout with that animation at frames before, on, between and past its own."""
    b = anim_file(slot, layout + '_' + anim)
    n = float([u16(b, at + 8) for k, at in blocks(b) if k == 'pai1'][0])
    return base(slot) + hold(slot, layout, anim) + [
        ranim('values', 0, 0, *(float(f) for f in (-1, 0, 0.5, 1, 1.0005, n / 3, n / 2, n - 0.4, n - 0.0005, n, n + 1, 0)))]


def info(kind, *targets):
    """An info of an animation: its kind and its targets, each an index, a type and its keys, frame and value (and slope)."""
    out, at = bytearray(kind.encode() + struct.pack('<I', len(targets)) + bytes(4 * len(targets))), []
    for index, kind_, keys in targets:
        at.append(len(out))
        slopes = len(keys[0]) == 3
        out += struct.pack('<BBBBHHI', index, kind_, 2 if slopes else 1, 0, len(keys), 0, 12)
        for k in keys:
            out += struct.pack('<3f', *k) if slopes else struct.pack('<fHH', *k, 0)
    out[8:8 + 4 * len(at)] = struct.pack('<%dI' % len(at), *at)
    return bytes(out)


MADE_IN, SCRATCH, SCRATCH_END = (GAME, 'Gm_SRCListPanel', 'GetMedal'), 0x458, 0x6F8   # its text box's infos: not bound here
WINDOW_PART, PICTURE_PART, MATERIAL_PART, NOTHING, PANEL = 0xF4, 0x2E0, 0x6F8, 0x7BC, 0x21C


def rewritten(content, *infos, where=SCRATCH):
    """The content at that offset given `infos` in place of its own."""
    out, table = b'', b''
    for i in infos:
        table += struct.pack('<I', (where + len(out) - content) & 0xFFFFFFFF)
        out += i
    assert where + len(out) <= SCRATCH_END and len(table) <= 0x2C, 'the made-up animation has no room'
    name = text('_'.join(MADE_IN[1:]))
    return ['rpat %x %s %x %s a' % (GAME, name, at, data.hex())
            for at, data in ((where, out), (content + 0x20, table), (content + 0x1C, bytes([len(infos)]))) if data]


COLOR_KEYS = [(0.0, -5.0, 0.0), (10.0, 300.0, 0.0), (20.0, 100.4, 0.0)]
STEPS = [(0.0, 1), (10.0, 0), (20.0, 1), (30.0, 0)]
MADE_FRAMES = [-1.0, 0.0, 3.0, 9.9995, 10.0, 10.0005, 12.0, 19.0, 20.0, 25.0, 29.9995, 30.0, 31.0]
FLAT = [(0.0, 7.5, 0.0)]


def made(*edits, frames=MADE_FRAMES, before=(), verb='values'):
    """The medal animation bound, then changed as each of `edits` says, its layout set at `frames` after each."""
    h = hold(*MADE_IN)
    ops = base(GAME) + h[:-1] + list(before) + h[-1:]
    for e in edits:
        ops += e + [ranim(verb, 0, 0, *frames)]
    return ops


EMPTY = [info(k) for k in ('FLMC', 'FLTS', 'FLTP', 'FLIM', 'FLAC', 'FLFS')]
OTHER = [info(k, (0, 0, FLAT)) for k in ('FLAA', 'FLZZ', 'FLTO', 'FLTQ')]   # kinds there are none of, either side of those
SHADOW_ROOM = 1 << 12 | 1 << 16   # an indirect transform and a font shadow, alone


def value_cases():
    return [(values(*f), None) for f in FILES] + [(values(*OLD), 'fault@3fe2a0')] + [
        # a pane's: lists of nothing, kinds there are none of, two shown flags; the window's and picture's corners
        (made(rewritten(WINDOW_PART, info('FLPA'), info('FLVI'), info('FLVC'), *OTHER[:2], info('FLVI', (0, 0, STEPS), (0,
         0, STEPS)))
              + rewritten(NOTHING) + rewritten(PANEL),
              rewritten(WINDOW_PART, info('FLVC', *[(0, t, COLOR_KEYS) for t in range(9)])),
              rewritten(WINDOW_PART, info('FLVC', *[(0, t, COLOR_KEYS) for t in range(9, 17)])),
              rewritten(PICTURE_PART, info('FLVC', *[(0, t, COLOR_KEYS) for t in range(9)])),
              rewritten(PICTURE_PART, info('FLVC', *[(0, t, COLOR_KEYS) for t in range(9, 17)]))), None),
        # a material's: the same; its colors past both ends; textures taken in turn
        (made(rewritten(MATERIAL_PART, *EMPTY, *OTHER), rewritten(MATERIAL_PART, info('FLMC', *[(0, t,
         COLOR_KEYS) for t in range(9)])),
              rewritten(MATERIAL_PART, info('FLTP', (0, 0, [(f, 0) for f, _ in STEPS]), (0, 0, [(5.0, 0)]))),
              [ranim('lost', 0, 0, 0)]), None),
        # an indirect transform and a font shadow, and an alpha test of its own
        (made([ranim('room', 0, 0, SHADOW_ROOM)] + rewritten(MATERIAL_PART, info('FLIM', *[(0, t,
         COLOR_KEYS) for t in range(3)])) +
              rewritten(NOTHING),
              rewritten(MATERIAL_PART, info('FLFS', *[(0, t, COLOR_KEYS) for t in range(8)])),
              [ranim('room', 0, 0, 1 << 9)] + rewritten(MATERIAL_PART, info('FLAC', (0, 0, COLOR_KEYS), (0, 0, [(0.0, 0.5,
               0.0)])))),
         None),
        # a value past the pane's size, and a color past a window's and a picture's
        (made(rewritten(WINDOW_PART, info('FLPA', (0, 10, FLAT))), frames=[1.0]), 'ours@3fe468'),
        (made(rewritten(WINDOW_PART, info('FLVC', (0, 17, FLAT))), frames=[1.0], verb='past'), 'ours@405130'),
        (made(rewritten(PICTURE_PART, info('FLVC', (0, 17, FLAT))), frames=[1.0], verb='past'), 'ours@4054dc'),
        # two animations, one of them of nothing, set in turn; and a layout with none
        (base(GAME) + ['rpat %x %s %x 0000 a' % (GAME, text('Gm_SRCListPanel_GetMedal'), 0x74 + 0xE)] +
         hold(GAME, 'Gm_SRCListPanel', 'GetMedal', 'Loop') + [ranim('values', 0, 0, 1.0), ranim('values', 0, 1, 1.0, 5.0)] +
         hold(COMMON, 'Cm_SelectFrame', None) + ['ranim animate 1'], None)]


def parts(b):
    """An animation file's contents: each one's offset, whether it is a material's, and its infos (offset, kind, targets),
    each target its offset, index, type, curve type, number of keys and its keys' offset."""
    at = [a for k, a in blocks(b) if k == 'pai1'][0]
    out = []
    for i in range(u16(b, at + 0xE)):
        c = at + u32(b, at + u32(b, at + 0x10) + 4 * i)
        infos = []
        for k in range(b[c + 0x1C]):
            info = c + u32(b, c + 0x20 + 4 * k)
            targets = [info + u32(b, info + 8 + 4 * j) for j in range(b[info + 4])]
            infos.append((info, b[info:info + 4].decode('latin1'),
                          [(t, b[t], b[t + 1], b[t + 2], u16(b, t + 4), t + u32(b, t + 8)) for t in targets]))
        out.append((c, b[c + 0x1D], infos))
    return out


@test('startup_layout_values', sources=startup_run.SOURCES + ME)
def layout_values(c):
    startup_run.run(c, 'startup_layout_values', [(NORMAL, o, s) for o, s in value_cases()], dead=[
        # a material color's byte, by its type's low two bits: one of four
        (0x003FEA24, 'failed'), (0x003FEA28, 'failed')], functions=[
        (0x0050393C, 52), (0x003FEE98, 116), (0x003FE3A8, 700), (0x003FE8C8, 1488), (0x003FFF2C, 28), (0x004054CC, 24),
         (0x00405120, 24)])


BTN = 'Gm_GameOverBtn'   # OnOff plays its 3 frames once, Loop its 80 round and round
NAN_BITS, MINUS_ZERO = 0x7FC00000, 0x80000000


def steps(h, n):
    return [op for _ in range(n) for op in (ranim('step', h), ranim('update', h))]


def play(h, i, start, speed):
    return ranim('play', h, i, start, speed)


def play_cases():
    btn = base(GAME) + hold(GAME, BTN, 'OnOff', 'Loop')
    three = btn + hold(GAME, BTN, 'OnOff') + hold(COMMON, 'Cm_SelectFrame', 'Wait')
    return [(o, s) for o, s in (
        # played to its end, again while it plays and with one thing changed, then after it has ended
        (btn + [ranim('update', 0), ranim('step', 0), play(0, 0, 0.0, 1.0), ranim('update', 0), ranim('update', 0),
                play(0, 0, 0.0, 1.0), play(0, 0, 0.0, 0.5), play(0, 0, 1.0, 0.5)] + steps(0, 6) + [play(0, 0, 0.0, 1.0)] +
                 steps(0, 2) +
         [play(0, 0, 0.0, 1.0), ranim('stop', 0, 0)] + steps(0, 1), None),
        # backward from its end, from a frame, and past its start; a speed of nothing, and not a number
        (btn + [play(0, 0, 0.0, -1.0)] + steps(0, 5) + [play(0, 0, 2.5, -1.0)] + steps(0, 4) + [play(0, 0, 1.0, 0.0)] +
         steps(0, 2) +
         [play(0, 0, 3.0, 0.0)] + steps(0, 1) + [play(0, 0, 0.0, -0.0), ranim('step', 0), play(0, 0, 0.0, 9.0)] + steps(0, 2) +
         ['ranim play 0 0 0 %x' % NAN_BITS] + steps(0, 2) + ['ranim play 0 0 %x 3f800000' % NAN_BITS] + steps(0, 2), None),
        # round and round, forward and backward; both at once; an animation past the count and below 0
        # a looping one past its last frame, exactly on it, and both ways
        (btn + [play(0, 1, 79.0, 0.75)] + steps(0, 3) + [play(0, 1, 78.0, 1.0)] + steps(0, 4) +
         [play(0, 1, 2.0, -1.0)] + steps(0, 4) + [play(0, 1, 1.0, -0.75)] + steps(0, 3) + [play(0, 0, 0.0, 1.0)] +
         steps(0, 2) +
         [play(0, 9, 1.0, 1.0), play(0, -1, 0.0, 1.0), ranim('stop', 0, -1), ranim('stop', 0, 9), ranim('stop', 0, 1),
          play(0, 1, 5.0, 1.0), ranim('stopall', 0)] + steps(0, 1), None),
        # a layout something else moves; one under another, waiting with it or not
        (three + hold(GAME, BTN, 'OnOff') + [ranim('hset', 2, 4, 4), ranim('hset', 0, 0x10, 1), play(0, 0, 0.0, 1.0)] + steps(0, 2) + [ranim('hset', 0, 0x10, 0), ranim('update', 0),
          ranim('hset', 0, 4, 2), ranim('hset', 1, 4, 3)] + steps(0, 1) + [ranim('hset', 0, 0x70, 0xFF), play(0, 0, 0.0, 1.0)] +
         steps(0, 2) + [ranim('hset', 1, 4, 0), ranim('hset', 1, 0x70, 0), ranim('hset', 0, 0x70, 0xA), ranim('update', 0),
                        ranim('hset', 0, 0x70, 2), ranim('update', 0), play(2, 0, 99.0, 2.0)] + steps(2, 2), None),
        # an animation with no frames, and holders with nothing to play
        (btn + [ranim('aset', 0, 0, 0x20, 0.0), play(0, 0, 0.0, 1.0)] + steps(0, 2) +
         [ranim('aset', 0, 1, 0x20, 0.0), play(0, 1, 0.0, 1.0)] +
         steps(0, 3) + hold(GAME, BTN) + [ranim('stopall', 1), ranim('update', 1), ranim('step', 1), ranim('stop', 1, -1)], None),
        (base(GAME) + hold(GAME, BTN) + [play(0, 0, 0.0, 1.0)], 'fault@16730c'),
        (base(GAME) + hold(GAME, BTN) + [ranim('stop', 0, 0)], 'fault@168288'),
        (base(GAME) + hold(GAME, BTN, None) + [play(0, 0, 0.0, 1.0)], 'fault@167388'),
        (base(GAME) + hold(GAME, BTN, None) + [ranim('stop', 0, 0)], 'fault@16828c'),
        (base(GAME) + hold(GAME, BTN, None) + [ranim('stopall', 0)], 'fault@168410'))]


@test('startup_layout_play', sources=startup_run.SOURCES + ME)
def layout_play(c):
    startup_run.run(c, 'startup_layout_play', [(NORMAL, o, s) for o, s in play_cases()], waive=[
        # what moves the layout, looked at again after its panes are set: none, as it was just before
        (0x001671E4, 'held')], functions=[
        (0x001672F8, 164), (0x00168260, 72), (0x001683EC, 72), (0x001670E0, 356), (0x001681E4, 32), (0x001682A8, 324)])


NODE, HELD, LOGO, PLAIN, IN_OUT, BASE_NODE, FADER_ICON, WIPE = range(8)
HIDDEN, IN, BACK, SHOWN, OUT = range(5)
PLAY_IN, PLAY_OUT, PLAY_OTHER = 0x20, 0x2C, 0x74


def node(kind, n, holder=None, ins=0, outs=0, other=None, modes=(0, 0)):
    """The node numbered `n` made, given a holder (its number from 1), its animations and how they are played."""
    ops = [ranim('node', kind)]
    if holder is not None:
        ops += [ranim('nset', n, 0x1C, holder)]
        if kind in (NODE, HELD, LOGO, IN_OUT):
            ops += [ranim('nset', n, at + a, v) for at, i, m in ((PLAY_IN, ins, modes[0]), (PLAY_OUT, outs, modes[1]))
                    for a, v in ((0, m), (2, i & 0xFFFF), (4, 1.5), (8, holder))]
    if other is not None:
        ops += [ranim('nset', n, PLAY_OTHER + a, v) for a, v in ((2, other), (8, holder))]
    return ops


def go(n, state):
    return ranim('nset', n, 0xE, state)


def turns(n, count):
    """The node stepped and updated, as the interface object does each frame."""
    return [op for _ in range(count) for op in (ranim('call', n, 0xC), ranim('call', n, 8))]


def node_cases():
    slots = [0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34]
    btn = base(GAME) + hold(GAME, BTN, 'OnOff', 'Loop')
    plays = [ranim('lplay', 0, PLAY_IN, w, s) for w, s in ((0, 1.0), (3, 0.0), (4, 0.0), (1, 0.0), (3, 0.0), (2, 0.0), (4, 0.0))]
    return [(o, s) for o, s in (
        # every way an animation is played, forward and backward; none, and no layout
        (btn + node(NODE, 0, 1) + [op for m in range(6) for op in [ranim('nset', 0, PLAY_IN, m)] + plays +
                                   [ranim('lplay', 0, PLAY_IN, 0, -1.0), ranim('lplay', 0, PLAY_IN, 3, 0.0)]], None),
        (btn + node(NODE, 0, 1) + [ranim('nset', 0, PLAY_IN + 2, 0xFFFF)] + plays + [ranim('nset', 0, PLAY_IN + 2, 1)] + plays +
         [ranim('nset', 0, PLAY_IN + 8, 0)] + plays, None),
        # each class's own slots, called one after the other
        (btn + [op for k in range(6) for op in node(k, k, 1 if k != BASE_NODE else None, 0, 1, 0 if k in (HELD, LOGO) else None) +
                [ranim('call', k, s) for s in slots if not (k == LOGO and s == 0x28)]], None),
        # in, shown, out and hidden again; sent back while it comes in, and once it is in
        (btn + node(NODE, 0, 1) + turns(0, 1) + [go(0, IN)] + turns(0, 6) + [go(0, OUT)] + turns(0, 2) +
         [ranim('stop', 0, 0)] + turns(0, 2),
         None),
        (btn + node(NODE, 0, 1) + [go(0, IN)] + turns(0, 2) + [go(0, BACK)] + turns(0, 5) + [go(0, IN)] + turns(0, 6) +
         [go(0, BACK)] +
         turns(0, 6) + [go(0, SHOWN)] + turns(0, 2) + [go(0, HIDDEN)] + turns(0, 2) + [go(0, 5)] + turns(0, 2) +
          [go(0, OUT)] + turns(0, 1),
         None),
        # nodes under it, one of them seen only as it comes in; its layout not stepped; no layout
        (btn + node(NODE, 0, 1) + node(HELD, 1, 1, other=1) + node(PLAIN, 2, 1) + node(BASE_NODE, 3) +
         [ranim('under', 0, n) for n in (1, 2, 3)] + [ranim('nset', 1, 0x18, 0), ranim('nset', 3, 0x18, 0), go(0, IN)] +
          turns(0, 2) +
         [go(1, IN), go(2, SHOWN), go(3, OUT)] + turns(0, 3) + [ranim('nset', 0, 0x18, 0xB)] + turns(0, 1) +
         [ranim('nset', 0, 0x18, 0)] + turns(0, 2) + [ranim('nset', 0, 0x18, 1), ranim('nset', 0, 0x1C, 0),
          ranim('nset', 0, PLAY_IN + 2, 0xFFFF)] + turns(0, 1), None),
        # an animation past the count (the first), one that has gone back to its start, one sent back as it ends
        (btn + node(NODE, 0, 1, 9, 9) + [op for m in range(5) for op in [ranim('nset', 0, PLAY_IN, m)] + plays] +
         [ranim('call', 0, s) for s in slots] + [ranim('nset', 0, PLAY_IN + 2, 0), ranim('nset', 0, PLAY_IN, 2)] + plays[:1] +
         [op for _ in range(5) for op in (ranim('step', 0), ranim('lplay', 0, PLAY_IN, 3, 0.0))] +
         [ranim('nset', 0, 0xD, IN), go(0, BACK), ranim('stop', 0, 0)] + turns(0, 2), None),
        # seen as it comes in or goes out, or is about to, and at no other time
        (btn + node(NODE, 0, 1) + [ranim('nset', 0, 0x18, 0), play(0, 1, 0.0, 1.0)] +
         [op for s, t in ((HIDDEN, HIDDEN), (HIDDEN, IN), (IN, BACK), (HIDDEN, OUT), (OUT, HIDDEN), (SHOWN, SHOWN), (BACK, SHOWN))
          for op in (ranim('nset', 0, 0xD, s), go(0, t), ranim('call', 0, 8))], None),
        # every slot with no animation, one past the count stopped and playing, no animations' layout, and no layout
        (btn + node(NODE, 0, 1, -1, -1) + [ranim('call', 0, s) for s in slots] + [ranim('nset', 0, a +
         2, 9) for a in (PLAY_IN, PLAY_OUT)] +
         [ranim('call', 0, 0x1C), ranim('call', 0, 0x1C), ranim('nset', 0, PLAY_IN, 4), ranim('lplay', 0, PLAY_IN, 0, -1.0),
          ranim('nset', 0, PLAY_IN + 8, 0), ranim('call', 0, 0x1C), ranim('nset', 0, 0x1C, 0), ranim('call', 0, 0x34)], None),
        # a plain node seen or not; a layout listed for just before the drawing, and with the list full
        (btn + node(PLAIN, 0, 1) + node(NODE, 1, 1) + [play(0, 1, 0.0, 1.0), ranim('nset', 0, 0x18, 0), ranim('call', 0, 8),
         ranim('nset', 0, 0x18, 1), ranim('call', 0, 8), ranim('nset', 1, 0x68, 8), ranim('call', 1, 8), ranim('step', 0),
         ranim('nset', 1, 0x68, 0x10), ranim('call', 1, 8), 'ranim full 1 1', ranim('step', 0), ranim('call', 1, 8)], None),
        # the title logo's stages before its flash
        (btn + node(LOGO, 0, 1, other=1) + [go(0, IN)] + turns(0, 6) + [ranim('nset', 0, 0x80, v) for v in (1,)] + turns(0, 1) +
         [ranim('nset', 0, 0x80, 3)] + turns(0, 1) + [ranim('nset', 0, 0x84, 1), go(0, OUT)] + turns(0, 1) +
         [ranim('stop', 0, 1)] + turns(0, 2), None),
        # the faders' loading icon: its own slots, then in, shown, out and hidden, its pictures the other way round
        (base(GAME) + hold(GAME, BTN, 'OnOff') + node(FADER_ICON, 0) + [ranim('call', 0, s) for s in slots] + [go(0, IN)] +
         turns(0, 4) + [go(0, SHOWN)] + turns(0, 2) + [go(0, OUT)] + turns(0, 2) + [ranim('stop', 1, 2), 'ranim turn 1'] +
         turns(0, 2), None),
    )]


@test('startup_layout_nodes', sources=startup_run.SOURCES + ME)
def layout_nodes(c):
    startup_run.run(c, 'startup_layout_nodes', [(NORMAL, o, s) for o, s in node_cases()], waive=[
        # the branch table's words
        *[(a, 'run') for a in range(0x00231800, 0x00231810, 4)]], dead=[
        # the list's number: 0 or 1 by the function itself, never 2
        (0x00232404, 'held')], functions=[
        (0x002317C0, 396), (0x00231524, 116), (0x00231448, 36), (0x00532BA0, 140), (0x00532C78, 72), (0x0051E300, 60),
        (0x0012C85C, 356), (0x00232384, 184), (0x00232478, 20), (0x0023251C, 36), (0x00232468, 16), (0x001B6C04, 32),
        (0x001B6AFC, 60), (0x00167244, 180), (0x001B6D50, 60), (0x001B6D40, 16), (0x001B6CE4, 60), (0x001B6DE0, 36),
        (0x004B9288, 92), (0x004B99AC, 100), (0x00487030, 8), (0x00489230, 24), (0x00489248, 28), (0x0043BC1C, 28), (0x0043BDAC, 72), (0x0012C6A8, 8), (0x0012C6B8, 8),
        (0x0012C7E8, 8)])


HOME, ICON, CAPTURE = range(3)   # the interface object's own nodes, and its holders 0 and 1


def frame_cases():
    ui = base(GAME) + ['ranim ui']
    both = [op for _ in range(3) for op in ('ranim frame', 'ranim late')]
    mine = ui + hold(GAME, BTN, 'OnOff', 'Loop') + hold(GAME, BTN, 'Loop')
    return [(o, s) for o, s in (
        # the HOME button's and the loading icon's nodes brought in, shown, sent out and hidden
        (ui + both + [go(HOME, IN), go(ICON, IN)] + both * 2 + [ranim('stopall', 0), ranim('stopall', 1)] + both +
         [go(HOME, SHOWN), go(ICON, OUT)] + both + [ranim('stopall', 1)] + both, None),
        # the game paused: only the nodes with flag 0x40; those just before the drawing; one hidden; the list full
        (mine + node(NODE, 3, 3) + node(NODE, 4, 4, 0, 0) + [ranim('nset', 4, 0x68, 8), ranim('list', 3),
         ranim('list', 4), go(3, IN),
         go(4, IN)] + both + ['ranim pause 1'] + both + [ranim('nset', 3, 0x18, 0x43), ranim('nset', 4, 0x68, 0x10)] + both +
         ['ranim pause 0', ranim('nset', 3, 0x18, 0), ranim('nset', 3, 0xD, SHOWN), go(3, SHOWN), ranim('nset', 4, 0x18, 0),
          ranim('nset', 4, 0xD, SHOWN), go(4, SHOWN)] + both + ['ranim full 0 1', ranim('nset', 3, 0x18, 1), ranim('call', 3, 8),
          'ranim full 0 0'] + both + [ranim('under7f8', 3)] +
         node(HELD, 5, 3, other=1) + node(PLAIN, 6, 3) + [ranim('nset', 5, 0x18, 0), ranim('under', 3, 5),
          ranim('under', 3, 6), go(6, IN),
                                                          ranim('under7f8', 3), 'ranim empty'] + both, None),
        # layouts listed as moved in either list: one that waits, one that does not, one something else moves; the same under
        # one that waits and under one that does not
        (mine + [op for l in (0, 1) for p, theirs in ((0, 0), (4, 4), (4, 0)) for own in (0, 2, 4, 6)
                 for op in (ranim('hset', 2, 4, p), ranim('hset', 3, 0x70, theirs), ranim('hset', 2, 0x70, own),
                  ranim('moved', l, 2),
                            'ranim late' if l else 'ranim frame')] +
         [op for l in (0, 1) for op in (ranim('hset', 2, 0x10, 1), ranim('moved', l, 2), ranim('moved', l, 3),
                                        'ranim late' if l else 'ranim frame')], None),
        # a layout something else moves, and one under another that waits too
        (mine + node(NODE, 3, 3) + node(NODE, 4, 4, 0, 0) + [ranim('list', 3), ranim('list', 4), go(3, IN), go(4, IN),
         ranim('hset', 2, 4, 4), ranim('call', 3, 8), ranim('hset', 2, 0x10, 1), 'ranim frame',
          ranim('hset', 2, 0x10, 0)] + both +
         [ranim('hset', 3, 0x70, 2)] + both + [ranim('hset', 2, 4, 0), ranim('hset', 2, 0x70, 2)] + both, None),
        # the capture unseen; its states, and what they are logged to, with counts past what the log holds
        (ui + [ranim('nset', CAPTURE, 0x18, 0), 'ranim frame', ranim('nset', CAPTURE, 0x18, 3), ranim('capture', CAPTURE, 2),
               'ranim frame', ranim('capture', CAPTURE, 1), 'ranim frame'] + [op for l in ((0, 0, 1, 1), (1, 1, 0, 0)) for op in (ranim('capture', CAPTURE, 0, *l),
                'ranim frame')] +
         [op for l in ((1, 1, 1, 0), (1, 1, 0, 1), (1, 1, 1, 1)) for op in [ranim('capture', CAPTURE, 0, *l)] +
          ['ranim frame'] * 2 + [ranim('cset', CAPTURE, 0x4C, n) for n in (0x7FFFFF00, 0xFFFFFFFE)][-1:] + ['ranim frame']],
         None),
        (ui + [ranim('nset', CAPTURE, 0xD, IN), ranim('nset', CAPTURE, 0xE, IN), ranim('nset', CAPTURE, 0x18, 7), 'ranim frame',
               ranim('nset', CAPTURE, 0x18, 3), 'ranim frame', 'ranim frame'], None),
    )]


@test('startup_layout_frame', sources=startup_run.SOURCES + ME)
def layout_frame(c):
    startup_run.run(c, 'startup_layout_frame', [(NORMAL, o, s) for o, s in frame_cases()], waive=[
        # a list's entry past its count: the loop runs to that count, and placing a layout adds none
        *[(a, w) for at in (0x0012E990, 0x0012EE4C) for a, w in ((at, 'failed'), (at + 4, 'held'), (at + 8, 'failed'))]],
        functions=[
        (0x0012E878, 448), (0x0012ED94, 340), (0x0026E08C, 124), (0x004388C4, 40), (0x00445754, 32), (0x00445774, 24),
        (0x0012C7F8, 100), (0x0026DE98, 24), (0x00352210, 108), (0x004A1CC8, 20), (0x004A66FC, 20)])


ROOM = 0x140294   # the render task's heap for captures, as its prepare makes it (0x003239BC)
TAKEN, EMPTIED = 0x81, 0x82


def capture_cases():
    ui = base(GAME) + ['ranim ui']
    room = ui + [ranim('froom', ROOM)]
    frame = ['ranim frame']
    taken = [ranim('cset', CAPTURE, TAKEN, 1)]
    make = lambda given, mode, images: ranim('make', CAPTURE, given, mode, images)
    slot = lambda s: ranim('call', CAPTURE, s)
    kept = [ranim('cset', CAPTURE, EMPTIED, 0)]
    return [(o, s) for o, s in (
        # in, its screens taken some frames later, shown, out in 15 frames and hidden; then in again over what it had, and
        # with the queue full
        (room + [go(CAPTURE, IN)] + frame * 3 + taken + frame * 3 + [go(CAPTURE, SHOWN)] + frame * 2 + [go(CAPTURE, OUT)] +
         frame * 18 + [ranim('ring', 0, 1), go(CAPTURE, IN)] + frame + taken + frame * 2 + [ranim('ring', 0, 0), ranim('nset', CAPTURE, 0x8E, 0),
          slot(0x14), slot(0x14), slot(0x34)], None),
        # going out: its frames done, one left, none, and more than it has; what the render task leaves out, set and cleared
        (room + [op for at, n in ((0, 0), (0, 1), (1, 2), (0xFFFFFFFE, 0xFFFFFFFF), (0xFFFFFFFF, 0), (3, 9), (15, 15), (16, 15))
                 for op in (ranim('nset', CAPTURE, 0x7C, at), ranim('nset', CAPTURE, 0x80, n), ranim('nset', CAPTURE, 0x84, 0.25),
                            slot(0x30))] +
         [ranim('leave', a, b, v) for a in (0, 1) for b in (0, 1) for v in (0, 0xFFFFFFFF, 0x12345678)], None),
        # every mode, with a place in the queue at its start, at its end and past it, and with room for one, or none
        (room + [op for k, mode in enumerate((0, 1, 2, 3)) for op in (ranim('ring', k % 3, 0), make(0xA5 + k, mode, 1))] +
         [op for at in range(3) for n in range(4) for op in (ranim('ring', at, n), make(at, n % 3, 1))], None),
        # its pictures kept, the heap not emptied: no room for another, so the test's heap gives them
        (room + [make(1, 1, 1)] + kept + [make(2, 0, 0)] + kept + [make(3, 1, 1), ranim('ring', 0, 0)] + kept + [make(4, 2, 0)], None),
        # a heap with room for some of the pictures, and for none of their pixels
        *[(ui + [ranim('froom', n)] + [op for m in (0, 1, 2) for op in (ranim('ring', 0, 0), make(1, m, 1))], None)
          for n in (0x130000, 0x100000, 0x50000, 0x2000)],
        # and for none of them, one, or three: each only its size
        *[(ui + [ranim('froom', n), make(1, m, 1)], 'fault@' + at) for n, m, at in (
            (0x154, 0, '231d08'), (0x158, 1, '231d08'), (0x160, 1, '231e30'), (0x160, 0, '231dc0'), (0x1A0, 1, '231e40'))],
        # a heap emptied and no new pictures asked for: ours has none (FIX (A)), and the original the old ones
        (room + [make(0, 0, 1), make(0, 0, 0)], 'ours@231d08'),
        # the capture taken before and after its first frame
        (room + [ranim('capture', CAPTURE, 1)] + [op for n in (0, 1, 2, 0x7FFFFFFF, 0x80000000) for t in (0, 1)
                 for op in (ranim('capture', CAPTURE, 1), ranim('cset', CAPTURE, 0x4C, n), ranim('cset', CAPTURE, TAKEN, t),
                            'ranim frame')], None),
        # no heap to capture in, no room for one, and no picture to put a screen in
        (ui + [slot(0x14)], 'fault@231a34'),
        (room + [make(0, 0, 1)] + kept + [ranim('nset', CAPTURE, 0x8E, 0), slot(0x14)], 'fault@26df50'),
        (room + [make(0, 0, 0)], 'fault@231d08'),
        (room + [make(0, 0, 1)] + kept + [make(0, 1, 0)], 'fault@231e30'))]


@test('startup_layout_capture', sources=startup_run.SOURCES + ME)
def layout_capture(c):
    startup_run.run(c, 'startup_layout_capture', [(NORMAL, o, s) for o, s in capture_cases()], functions=[
        (0x00231A04, 484), (0x00231CE4, 360), (0x002319D0, 52), (0x0026DF10, 124), (0x0026DFF4, 40), (0x0026DF90, 92),
        (0x0026E108, 44), (0x0014B1D4, 132)], dead=[
        # a picture's width and height, each above 0 by the function itself
        (0x00231AE8, 'failed'), (0x00231AF8, 'held'), (0x00231B68, 'failed'), (0x00231B70, 'held'),
        # no frames, or the count past the last number: it was below the frames just before
        (0x0026DFAC, 'failed'), (0x0026DFB4, 'held'), (0x0026DFBC, 'held')], start=base(GAME) + ['ranim ui'])


ON_LINK, FOLLOW, BY_PLACE, IN_FRAMES, SHOWN_FRAMES, OUT_FRAMES, AT_FRAME = 0x80, 0x81, 0x82, 0x84, 0x88, 0x8C, 0x90
VIEW, DIRECT_VIEW, USED = 0x14, 0x194, 0x2C8   # words of the cameras' set (startup_calc.py's 'rcw')


def wipe_cases():
    r = random.Random(0x319)
    start = base(GAME) + ['rgx 1', 'rcfg 40', 'rsing 0'] + node(WIPE, 0)
    slot = lambda s: ranim('call', 0, s)
    put = lambda at, v: ranim('nset', 0, at, v)
    link = lambda x, y, z, joint=1, has=0x7F: ranim('link', has, joint, x, y, z)
    moved = ranim('tset', 0, 0.25, -0.5)
    words = lambda at, *v: 'rcw 0 %x ' % at + ' '.join('%x' % (bits(w) if isinstance(w, float) else w) for w in v)
    look = [words(VIEW, 0.8, 0.0, 0.6, 1.0, 0.1, 0.9, -0.2, -0.5, -0.6, 0.1, 0.8, -12.0),
            words(DIRECT_VIEW, 1.0, 0.1, 0.0, -2.0, 0.0, 1.0, 0.3, 0.25, 0.0, -0.3, 1.0, -9.0)]
    slots = [0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34]
    ends = (0.0, 1.0, 3.0, 2.99, -1.0, -0.0, 1e10)
    anim = lambda at: [ranim('play', 0, i, at, 1.0) for i in (0, 1)]
    return [(o, s) for o, s in (
        # its slots with no Link, then with one; the whole of it, with the animations' own times and with times given,
        # following Link or not
        (start + look + [slot(s) for s in slots] + [link(0.5, 1.0, -2.0)] + [op for s in slots for op in (moved, slot(s))], None),
        *[(start + look + [link(0.5, 1.0, -2.0), put(FOLLOW, follow)] + [put(at, t) for at in (IN_FRAMES, SHOWN_FRAMES, OUT_FRAMES)] +
           [go(0, IN)] + [op for i in range(9) for op in [link(0.1 * i, 1.0, 0.2 * i - 2.0)] + turns(0, 1)] + [go(0, SHOWN)] +
           turns(0, 5) + [go(0, OUT)] + [op for i in range(9) for op in [link(0.3 * i, 0.0, 1.0)] + turns(0, 1)], None)
          for follow, t in ((0, -1.0), (1, -1.0), (0, 4.0), (1, 4.0))],
        # where Link is: each side of the screen and past it, behind the camera and in its plane, and not a number; by his place
        # and by a joint; with each of the four cameras and projections, made again or not
        (start + look + [op for used in range(4) for op in [words(USED, used)] +
         [o for by in (1, 0) for x, y, z in ((0.0, 0.0, 0.0), (30.0, 0.0, 0.0), (-30.0, 1.0, 0.0), (0.0, 30.0, -1.0), (1.0, -30.0, 0.0),
                                             (0.0, 1.0, 40.0), (1e30, -1e30, 1e30))
          for o in (put(BY_PLACE, by), link(x, y, z, used % 3), slot(0x14))]] +
         ['rcb 0 6c 1', 'rcb 0 1f8 1', slot(0x14), words(USED, 0), slot(0x14), 'rcb 0 6d 1', slot(0x14), words(USED, 2),
          'rcb 0 1f9 1', slot(0x14)] +
         [op for at in ((NAN_BITS, 0, 0), (0, NAN_BITS, 0), (0x7F800000, 0, 0), (0, 0, 0x7F800000))
          for op in ('ranim link 7f 0 %x %x %x' % at, slot(0x14))], None),
        # a place exactly at the edge: the projection the identity, the camera at 0
        (start + [words(USED, 3), words(DIRECT_VIEW, *[float(i % 5 == 0) for i in range(12)]),
                  words(0x288, *[float(i % 5 == 0) for i in range(16)]), 'rcb 0 1f8 1'] +
         [op for x, y in ((1.0, -1.0), (-1.0, 1.0), (1.0000001, -1.0000001), (-1.0000001, 1.0000001), (0.99999994, -0.0))
          for op in (link(x, y, 0.25), slot(0x14))], None),
        # a projection with every number in it, so that each sum's order of rounding shows
        (start + look + [words(USED, 3), words(0x288, *[r.uniform(-0.3, 0.3) for _ in range(12)],
                                               *[r.uniform(0.5, 1.5) for _ in range(4)]), 'rcb 0 1f8 1'] +
         [op for _ in range(24) for op in (link(*[r.uniform(-2.0, 2.0) for _ in range(3)]), slot(0x14))], None),
        # coming in: each way of following, with its frame before, at and after the last 5 and the last 1, and its time below, at
        # and past what it is given
        (start + look + [link(0.5, 1.0, -2.0)] +
         [op for f, c in ((0, 0), (0, 1), (1, 0), (1, 1)) for back in (6.0, 5.0, 4.5, 1.0, 0.5, 0.0)
          for op in (link(0.1 * back + f, 1.0, -2.0), moved, ranim('aset', 0, 0, 0x20, 20.0), play(0, 0, 20.0 - back, 1.0), put(FOLLOW, f), put(ON_LINK, c),
                     put(IN_FRAMES, -1.0), slot(0x18))] +
         [op for t in ends for n in (0, 1, 3, 0xFFFFFFFF)
          for op in (play(0, 0, 0.0, 1.0), put(IN_FRAMES, t), put(AT_FRAME, n), slot(0x18), slot(0x14))] +
         [put(IN_FRAMES, NAN_BITS), slot(0x14), slot(0x18), ranim('aset', 0, 0, 0x20, NAN_BITS), put(FOLLOW, 1), slot(0x18)], None),
        # shown, and going out, the same; sent back when it is not to stay shown
        (start + look + [link(0.5, 1.0, -2.0)] +
         [op for t in ends for n in (0, 1, 3, 0xFFFFFFFF) for s, to in ((SHOWN, SHOWN), (SHOWN, IN), (IN, SHOWN))
          for op in (put(0xD, s), put(0xE, to), put(SHOWN_FRAMES, t), put(AT_FRAME, n), slot(0x28))] +
         [put(SHOWN_FRAMES, NAN_BITS), slot(0x28)] +
         [op for f, c in ((0, 0), (0, 1), (1, 0), (1, 1)) for at in (0.0, 0.99999994, 1.0, 2.0, -3.0)
          for op in (link(0.3 * at + f, 1.0, c - 2.0), play(0, 1, at, 1.0), put(FOLLOW, f), put(ON_LINK, c), put(OUT_FRAMES, -1.0), slot(0x30))] +
         [op for t in ends for n in (0, 1, 3, 0xFFFFFFFF)
          for op in (play(0, 1, 0.0, 1.0), put(OUT_FRAMES, t), put(AT_FRAME, n), slot(0x30), slot(0x2C))] +
         [put(OUT_FRAMES, NAN_BITS), slot(0x2C), slot(0x30)], None),
        # animations past the count (the first), and below 0; no picture
        (start + look + [link(0.5, 1.0, -2.0)] + [put(at, 3.0) for at in (IN_FRAMES, SHOWN_FRAMES, OUT_FRAMES)] + [put(FOLLOW, 1)] +
         [op for i in (9, 0xFFFF) for op in [put(PLAY_IN + 2, i), put(PLAY_OUT + 2, i)] + [slot(s) for s in slots]] +
         [put(0x94, 0)] + [slot(s) for s in slots], None),
        # no cameras, and a Link with parts of him missing
        (base(GAME) + node(WIPE, 0) + [link(0.0, 0.0, 0.0), slot(0x14)], 'fault@51e5c0'),
        *[(start + [put(BY_PLACE, by), link(0.0, 0.0, 0.0, 1, has), slot(0x14)], 'fault@' + at) for by, has, at in (
            (1, 0x7D, '462950'), (0, 0x7B, '556948'), (0, 0x77, '53ecf8'), (0, 0x6F, '53ed00'), (0, 0x5F, '53ed08'),
            (0, 0x3F, '556950'))])]


@test('startup_layout_wipe', sources=startup_run.SOURCES + ME)
def layout_wipe(c):
    startup_run.run(c, 'startup_layout_wipe', [(NORMAL, o, s) for o, s in wipe_cases()], functions=[
        (0x004626DC, 128), (0x00462590, 280), (0x004626B4, 40), (0x00462548, 68), (0x004628B0, 112), (0x00462800, 172),
        (0x00462760, 156), (0x00462924, 252), (0x0012C718, 32), (0x0055693C, 48), (0x0053ECF8, 28), (0x0051E5B8, 32),
        (0x0051E5D8, 32), (0x005801EC, 16), (0x0057D2C4, 280)])


FLASH = 'SE_S_TITLE_LOGO_FLASH'


def find(h, below, name):
    return 'ranim find %x %x %s' % (h, below, text(name) or '00')


def last_cases():
    long, other = 'A' * 28, 'A' * 27 + 'B'
    cursor = [op for name, at in ((long, 0x9C), (other, 0xC4)) for op in [pat(COMMON, 'Cm_SelectFrame', at, name.encode())]]
    names = [find(0, r, n) for r in (0, 1) for n in ('W_Base_00C', 'T_Panel_00', 'P_MedalLight_00', 'W_Base_01C',
     'P_MedalLight_01', 'None', '')]
    sound = ['run', 'popen 5 1 %s 0 0 0 0 0', 'pprep 100000', 'ssnd %x 0 1', 'rtask 200000', 'sm2s !']
    logo = [ranim('node', LOGO), ranim('nset', 0, 0x80, 2), ranim('call', 0, 0x28), ranim('call', 0, 0x28)] + [
        op for v in (0, 1) for op in (ranim('nset', 0, 0x80, v), ranim('call', 0, 0x28))]
    after = ['sm3 0 6a 1']   # prints the sound system's words and entries; 'sm2s' has the sound library's calls answered
    started = [[sound[0], sound[1] % i, *sound[2:3], sound[3] % r, *sound[4:]] for i, r in (('5', 0), ('ffffffff', 0), ('5', 1))]
    return [(o, s) for o, s in (
        # a window asked for its materials by name: names of all 28 characters, a child's, none's; no content; no frame
        (base() + hold(COMMON, 'Cm_SelectFrame') + [find(0, 0, n) for n in ('W_SelectCursor_00LT', 'W_SelectCursor_00C ',
         'W', '')] +
         cursor + hold(COMMON, 'Cm_SelectFrame') + [find(1, 0, n) for n in (long, other, 'A' * 28 + 'C', 'A' * 27)], None),
        (base(GAME) + hold(GAME, 'Gm_SRCListPanel') + names + ['ranim strip 0 0'] + names + ['ranim strip 0 2'] + names, None),
        (base(GAME) + hold(GAME, 'Gm_PauseT') + [find(0, 0, 'None')] + hold(GAME, BTN, 'OnOff') + node(LOGO, 0, 2, other=0) +
         [play(1, 0, 0.0, 1.0), ranim('call', 0, 0x28)], None),
        (base(GAME) + hold(GAME, 'Gm_SRCListPanel') + ['ranim strip 0 1', find(0, 0, 'None')], 'fault@405098'),
        # the title logo's flash and its sound; a sound with a record to keep it; no such sound; one that is refused
        *[(o, None) for start in started for o in (start + logo + after,
          start + ['ranim sound 0 ' + text(FLASH), 'ranim sound 1 ' + text(FLASH), 'ranim sound 1 ' + text(FLASH)] + after)])]


@test('startup_layout_flash', sources=startup_run.SOURCES + ME)
def layout_flash(c):
    startup_run.run(c, 'startup_layout_flash', [(NORMAL, o, s) for o, s in last_cases()], functions=[
        (0x00405024, 252), (0x00489174, 152), (0x00587F74, 44)])
