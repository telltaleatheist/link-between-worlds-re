"""What the world tells the sound as Link goes from place to place (src/game/sound/world_sound.cpp; docs/sound.md, "The
world's part in the sound") against the original in Unicorn, after main (tests/objects/startup_world_sound.py)."""
import random

import arm_original
import startup_run

from check import test
from test_place_light import player_file
from test_sound_frame import NAN, b
from test_startup import NORMAL

ME = ['tests/differential/test_world_sound.py', 'tests/differential/test_place_light.py',
      'tests/differential/test_sound_frame.py', 'tests/differential/test_startup.py']
FUNCTIONS = [
    # the sound system's own
    (0x004EA08C, 84), (0x004E985C, 364), (0x004E977C, 64), (0x004E9C00, 28), (0x004E9584, 504), (0x004EA15C, 24),
    (0x004EAD1C, 160), (0x004EB254, 252), (0x004EC784, 356), (0x00587BA8, 56), (0x004EA028, 100), (0x004EADBC, 120),
    (0x00588268, 192), (0x004EB350, 28),
    # its parts'
    (0x00320EC4, 92), (0x0029753C, 56), (0x00297780, 72), (0x002DEE24, 212), (0x002570F0, 56), (0x00149D44, 76), (0x004091F8, 8),
    (0x00409200, 0x50), (0x0053918C, 56), (0x00407B38, 12), (0x00407EF8, 12),
    # the music machines'
    (0x002591B4, 96), (0x00259214, 240), (0x00259304, 76), (0x00259938, 108), (0x0025954C, 4), (0x00259550, 564), (0x0025B57C, 152),
    (0x00537F50, 4), (0x00537F54, 396), (0x00259118, 68), (0x00258CCC, 40), (0x00258F24, 56), (0x002581CC, 56), (0x00293F60, 1188),
    (0x0029536C, 304), (0x002972C0, 88), (0x0029669C, 232), (0x00296190, 576), (0x00294B24, 312)]
DEAD = [
    (0x004EAE1C, 'failed'),   # the depth is below 4 (0x004EADC0) and the loop ends at 4 (0x004EADF8)
    (0x00259630, 'held'),   # no kind: left at 0x00259590, and nothing since writes the room
    (0x0053808C, 'failed'), *((a, 'run') for a in range(0x00538090, 0x005380A4, 4)),   # 0x40 and up, below 0 too, left at 0x00538088
    (0x00294044, 'held'),   # the battle's machine was just found in the list (0x00294010)
    (0x002942E0, 'failed'), (0x002942E4, 'failed'), (0x002942E8, 'held'),   # 0x0029536C, called just before, sets the same ramp
    (0x002943BC, 'held')]   # 0x00540370 just found one in the list, and 0x00296D70 stops each it finds there, held or not
CREDITS = 'BGM_STAFF_CREDIT'
KINDS = {0: 'FieldLight', 1: 'FieldDark', 3: 'IndoorDark', 0x15: 'DungeonBoss'}   # object_0070a500.cpp's
START = ['popen c 1 5 0 0 0 0 0', 'pprep 100000', 'aopen 1 1 1 100 80 200 300 40 180 1', 'aprep 100000 1', 'sactors', 'bsing 4000',
         'sinfo 4000001 0', 'slevels 3 5 7 9', 'ssave 1', 'slink 2 3f800000', 'slinkd 1', 'swput link 0', 'seng 0', 'ssysw 58 1', 'slab x', 'smap1 2']
MADE = START + ['swput rows 0 0 0 0 0 0 0 0 0 0 0 0 0', 'swput rows 1 0 0 0 0 0 0 0 0 0 0 0 0', 'sscene 0 0 0', 'snext 1 0']


def call(*words):
    return 'swcall ' + ' '.join(words)


def place(kind, number, m08=0):
    return '%x %x %x' % (kind & 0xFF, number, m08)


def visit(kind, number, m08=0, frames=1):
    """A kind made ready and entered with its stage, and `frames` of it."""
    p = place(kind, number, m08)
    return ['sscene ' + p, call('kindmade', p), call('stagemade', p), call('kindenter'), call('stageenter')] + [call('frame')] * frames


def leave(kind, number, how='place'):
    """Another place asked for (or a room of the same kind, 'room'), the scene changed, and the stage and its kind gone."""
    return ['snext %x %x' % (kind & 0xFF, number), call('goeson', 'next'), call(how, 'next'), 'schange', call('left'), call('kinddrop')]


def machines(*rows):
    """(machine, list, sound, kinds, {byte: value}) made up; the sound 0 for none."""
    out = []
    for k, where, sound, kinds, *more in rows:
        out += ['smove %x %x' % (k, where), 'sm3 %x 38 %x' % (k, kinds)]
        out += ['sm3h %x %x' % (k, sound)] if sound else []
        out += ['sm3 %x %x %x' % (k, off, v) for off, v in (more[0] if more else {}).items()]
    return out


def player_places():
    """One room for each sound group and each kind in the player's Mapdata, the kinds' last rooms too, by kind and number."""
    rows = player_file('Mapdata.byaml')['scene']
    picked, seen = [], set()
    for r in rows + rows[::-1]:
        keys = {('group', r[5]), ('kind', r[2])}
        if not keys <= seen or r[2] < 8:
            seen |= keys
            if (r[2], r[3]) not in picked:
                picked.append((r[2], r[3]))
    return rows, picked


def player_cases():
    out = []
    rows, picked = player_places()
    random.Random(409).shuffle(picked)
    groups = {}
    for r in rows:
        groups.setdefault(r[2], {})[r[3]] = r[5]
    row_ops = lambda kind: 'swput rows %x %s' % (kind, ' '.join('%x' % groups[kind].get(i, 0) for i in range(max(groups[kind]) + 1)))
    for i in range(0, len(picked) - 1, 6):
        ops = list(START)
        for j, (a, c) in enumerate(zip(picked[i:i + 6], picked[i + 1:i + 7])):
            ops += [row_ops(a[0])] + visit(*a)
            ops += machines((0, 0, 0x20 + j, (1, 2, 4, 0x10, 0x20, 0x80)[j]), (1, 1, 0x30 + j, 8)) if j % 2 else []
            ops += [row_ops(c[0])] + leave(*c, how='room' if a[0] == c[0] and j % 2 else 'place')
        out.append((ops, None))
    return out


def text(at):
    """A name out of the player's code.bin."""
    code = arm_original.code_bin_path().read_bytes()
    at -= arm_original.TEXT
    return code[at:code.index(b'\0', at)].decode()


def group_name(kind):
    return text(0x006A449C) % KINDS[kind]


EVERY = [call('kindmade', 'next'), call('stagemade', 'next'), call('kindenter'), call('stageenter'), call('frame'), call('goeson', 'next'),
         call('room', 'next'), call('place', 'next'), call('left'), call('kinddrop')]
rows = lambda kind, *groups: 'swput rows %x %s' % (kind, ' '.join('%x' % (g & 0xFFFFFFFF) for g in groups))


def entering_cases():
    out = []
    # the engine's modes: the game, the title and the file select, the room behind it, and others
    out.append((MADE + [o for mode in (0, 1, 2, 3, 4, 0x82, 0xFF) for o in ['seng %x' % mode] + EVERY], None))
    # the bytes that say what came before
    out.append((MADE + [o for v in (0, 1) for w in (0, 1) for o in ['ssys 82 %x' % v, 'ssys 83 0', 'ssys 81 %x' % w, 'ssys 7e %x' % w] + EVERY], None))
    # a cutscene's room and the staff credits', room 8 and others; then their next rooms
    ops = MADE + [rows(8, *range(12)), rows(0, 0)]
    for kind, number in ((8, 8), (8, 7), (8, 0x108), (0x26, 8), (0x26, 9), (7, 8), (0x88, 8)):
        if number < 10 and kind < 0x40:
            ops += [rows(kind, *range(10)), 'sscene ' + place(kind, number), 'snext %x %x' % (kind, number), *EVERY]
        else:
            ops += ['sscene ' + place(kind, number), call('kindenter')]
    out.append((ops, None))
    # Link flat on a wall or not; no part to say so; no number
    out.append((MADE + [o for v in (b(1.0), b(0.5), b(-1.0), NAN, '3f800001') for o in ('slink 2 ' + v, call('stageenter'))], None))
    out.append((MADE + ['slink 1 0', call('stageenter')], 'fault@556e68'))
    # the values an entering puts back
    out.append((MADE + ['swput params ' + b(3.5), 'swput far ' + b(7.0), 'swput player ' + b(2.0), 'swput ring 5 6 7', 'pset 0 %s 5' % b(0.5),
                        'pset b %s 0' % b(0.25), 'sobj 0 49 0', 'sobj 1 4a 0', 'sobj 2 4b 1', 'swput world 5', call('kindenter'), call('stageenter'),
                        call('kinddrop'), call('kindenter')], None))
    out.append((MADE + ['sobjs 0', call('kindenter'), call('stageenter'), call('kinddrop')], None))
    out.append((MADE + ['swput vramps 0', call('kindenter')], 'fault@10c7f8'))
    out.append((MADE + ['swput players 0', call('kindenter')], None))
    # the room's volumes by its sound group and its kind, raised, set and let down
    for part in range(0, 0x25, 0x13):
        out.append((MADE + [rows(0, *range(0x25))] + [o for g in range(part, min(part + 0x13, 0x25)) for o in (
            'sscene 0 %x 0' % g, call('stageenter'), call('kindenter'), call('kinddrop'))], None))
    # a kind dropped: from and to the kinds that take the heap back to its start, the group that keeps it, no world
    ops = MADE + []
    for here, there, group in ((0, 1, 0), (0, 8, 0), (0, 0x26, 0), (8, 0, 0), (0x26, 0, 0), (0, 1, 0x1A), (0, 0xFF, 0x1B)):
        for mark in (0, 1):
            ops += ['slevels 3 5 7 9', 'sscene %x 0 0' % here, 'snext %x 0' % there, 'sm1w 3c %x' % group, 'ssys 81 %x' % mark, call('kinddrop')]
    out.append((ops + ['sscene ffffffff', 'slevels 3 5 7 9', call('kinddrop')], None))
    return out


def group_cases():
    """What a stage's sounds are loaded from."""
    out = []
    levels = 'slevels ffffffff ffffffff ffffffff ffffffff'
    for lacks in (False, True):   # the kind's own group in the archive or not
        ops = MADE + ([] if not lacks else ['sid %s ffffffff' % group_name(k) for k in (0, 1, 3, 0x15)])
        for kind in (0, 1, 3, 0x15):
            for group in (0, -1, 1, 0xA, 0xB, 0xC, 0x1A, 0x24):
                ops += [levels, rows(kind, group), call('stagemade', place(kind, 0))]
        out.append((ops, None))
    # one stage of the dark field with a group of its own; the last castle's by a flag of the save
    ops = MADE + [rows(1, *[2] * 0x20)]
    for number, m08 in ((0x1E, 2), (0x1E, 1), (0x1E, 0x102), (0x1D, 2), (0x1F, 2), (0x1E, 0)):
        ops += [levels, call('stagemade', place(1, number, m08))]
    ops += [rows(0, *[2] * 0x20), levels, call('stagemade', place(0, 0x1E, 2)), rows(0x15, 2)]
    for save in (['ssave ffffffff'], ['ssave 1'], ['sflag 2d2 1'], ['sflag 2d2 0', 'sflag 2d3 1']):
        ops += save + [levels, call('stagemade', place(0x15, 0))]
    out.append((ops, None))
    # a cutscene's, by its number; no kind; a kind past the names; a row that is not there
    out.append((MADE + [rows(8, *range(12))] + [o for n in (0, 8, 11) for o in (levels, call('stagemade', place(8, n)))] +
                [call('stagemade', place(-1, 0)), 'sscene 8 0 0', levels, call('stagemade', place(0, 0)), 'sscene 26 0 0', call('stagemade', place(0, 0))], None))
    # each answer of the library's, and each level of the heap kept already or not
    for load in (0, 1):
        for loaded in (0, 1):
            ops = MADE + [rows(0, 5), 'swput load %x' % load, 'swput loaded %x' % loaded]
            for level in ('0', '1', '7', 'ffffffff'):
                ops += [levels, 'swput level ' + level, call('stagemade', place(0, 0)), 'slevels 3 0 4 ffffffff', call('stagemade', place(0, 0))]
            ops += ['sid SE_X ffffffff', call('load', 'SE_X', '1'), call('load', 'SE_Y', '2'), call('load', 'SE_Y', 'ffffffff'), call('named', 'SE_X', '0'), call('named', 'SE_Y', '0')]
            out.append((ops, None))
    out.append((MADE + [o for d in ('0', '1', '2', '3', '4', 'ffffffff', '80000001') for v in ('0', '1', 'ffffffff') for o in (
        'slevels %s %s %s %s' % (v, v, v, v), 'swput level 6', call('keep', d))], None))
    return out


def going_cases():
    """Whether the music goes on into the next place, and what is stopped when it doesn't."""
    out = []
    # every kind of place, with no bit, its own alone, and all but its own
    for part in range(0, 0x40, 0x10):
        ops = MADE + []
        for k in range(part, part + 0x10):
            ops += [rows(k, 0)]
            for low, high in ((0, 0), (1 << k, 0) if k < 0x20 else (0, 1 << k - 0x20), (~(1 << k), -1) if k < 0x20 else (-1, ~(1 << k - 0x20))):
                ops += ['swput bits %x %x' % (low & 0xFFFFFFFF, high & 0xFFFFFFFF), call('goeson', place(k, 0))]
        out.append((ops, None))
    # past the kinds, whose rows are read as kind 2's
    out.append((MADE + [rows(2, 0), 'swput bits ffffffff ffffffff'] + [call('goeson', place(k, 0)) for k in (0x40, 0x5F, 0x7F, 0x80, 0xFF)], None))
    # indoors in either world, and past that: the music's kinds in play, the room with music of its own or not
    for named in (0, 1, 2):
        for kind in (0, 2, 3, 5, 0x16):
            group = {0: 0, 1: 4, 2: 0xB}[named]
            ops = MADE + [rows(kind, group), 'sscene 0 0 0', 'snext %x 0' % kind, 'smove 0 0', 'smove 1 0', 'sm3h 0 77', 'sm3h 1 78']
            for kinds in (0, 1, 2, 4, 0x10, 0x20, 0x30, 0x14):
                ops += ['sm3 0 38 %x' % kinds, call('goeson', 'next')]
            ops += ['sm3h 0 5', 'sm3 0 38 0', call('goeson', 'next'), 'sm3 0 38 4', call('goeson', 'next'), 'sm3 0 38 1', call('goeson', 'next')]
            out.append((ops, None))
    # the music lowered as Link goes indoors with it, and not in the room behind the file select
    ops = MADE + ['swput bits ffffffff ffffffff'] + machines((0, 0, 0x21, 0))
    for mode in (0, 3):
        for kind in (0, 1, 2, 3, 4, 5, 6, 0x15, 0x16, 0x17, 0x18):
            for how in ('room', 'place'):
                ops += ['seng %x' % mode, rows(kind, 0), 'snode ' + b(1.0), 'snext %x 0' % kind, call(how, 'next')]
    out.append((ops, None))
    # the music stopped: machines in every list, held, waiting and marked, by either way and as the stage goes
    marks = [(0, 0, 0x21, 1), (1, 0, 0x22, 0x80), (2, 0, 0x23, 0x80, {0x6B: 1}), (3, 0, 0, 4), (4, 1, 0x24, 8), (5, 1, 0x25, 0, {0x40: 5}),
             (6, 2, 0x26, 0, {0x64: 1}), (7, 2, 0, 0)]
    credits = 'sid %s 21' % CREDITS
    for before in ([], ['ssys 7e 1'], [credits], ['ssys 7e 1', credits]):
        for how in (call('room', 'next'), call('place', 'next'), call('left')):
            out.append((MADE + before + machines(*marks) + [how, how], None))
    for frames in ('0', '1', '3c', 'ffffffff'):
        out.append((MADE + machines(*marks) + [call('stopplace', frames), call('stopplace', frames)], None))
        for lone in marks:
            out.append((MADE + machines(lone) + [call('stopplace', frames)], None))
    # the stage goes: with the same place next, Link's own byte set or clear, no Link, and the next place a cutscene
    for link in ('slinkd 0', 'slinkd 1'):
        for nxt in ('ff 0', '1 0', '8 0', '8 4'):
            for extra in ([], [credits]):
                out.append((MADE + extra + [link, rows(8, *range(6)), 'snext ' + nxt] + machines(*marks) +
                            [call('left'), call('left')], 'fault@25b4a4' if nxt == 'ff 0' else None))
    for link in ('slinkd 0', 'slinkd 1'):   # the same place again, a cutscene's
        out.append((MADE + [link, 'sscene 8 0 0', 'snext ff 0'] + machines(*marks) + [call('left'), call('left')], None))
    out.append((MADE + ['slink 0 0'] + machines(*marks) + [call('left')], None))
    out.append((MADE + ['seng 2'] + machines(*marks) + [call('left')], None))
    # the pool's sounds: the players and the parameter that go on, with a handle and without
    pool = ['spool 1 5 5 1', 'spool 0 0 6 0', 'spool 0 0 7 1', 'spool 1 8 8 0', 'sringl 1 9 9 0 1', 'sringl 0 0 a 0 0']
    out.append((MADE + ['slcount 5 1', call('pool', '1e')], None))
    for ops in (['sm2w 1c 1', call('stopplace', '5')], ['sm2w 2c 1', 'sm2w 3c 1', call('stopplace', '5')], ['sm2w 2c 1', 'sm2w 3c 1', 'seng 0', call('left')]):
        out.append((MADE + ops, None))
    waiting = [(0, 1, 0x24, 8, {0x44: 5}), (1, 1, 0, 0, {0x44: 5, 0x40: 7}), (2, 1, 0x25, 0, {0x44: 5, 0x64: 1}), (3, 2, 0x26, 0, {0x44: 1}), (4, 2, 0x27, 0),
               (5, 2, 0x28, 0, {0x44: 9})]
    for how in (call('stopplace', '5'), call('stopplace', '0'), call('place', 'next'), call('left')):
        out.append((MADE + machines(*waiting) + [how, how], None))
    for player in ('4000001', '4000002', '4000003', '4000004', 'ffffffff'):
        for user in ('0', '10', 'ffffffef'):
            out.append((MADE + pool + ['sinfo %s %s' % (player, user), call('pool', '1e'), call('place', 'next'), call('pool', '0'), call('pool', '0')], None))
    return out


def frame_cases():
    out = []
    go = call('frame')
    # not at all while +0x58 is 0
    out.append((MADE + ['ssysw 58 0', 'sm2w 128 1f', go, 'ssysw 58 1', go], None))
    # held music over: what it kept waiting goes on, a battle's alone when there is one
    held = lambda k, kinds, **m: (k, 0, 0x30 + k, kinds, {int(n[1:], 16): v for n, v in m.items()})
    for rows_ in ([held(0, 1, m66=1)], [held(0, 1, m66=1), held(1, 4, m66=1), held(2, 8, m66=1)], [held(0, 1, m66=1), held(1, 4), held(2, 2, m65=1)],
                  [held(0, 1, m66=1, m65=1), held(1, 1, m66=1, m67=1)], [held(0, 1, m66=1), held(1, 0, m6a=1)], [(0, 0, 0, 1, {0x66: 1}), (1, 0, 0, 4)], []):
        for mode in (0, 2, 3):
            out.append((MADE + ['seng %x' % mode] + machines(*rows_) + ['sm2w 128 18', go, go], None))
    # a riddle read: the music back once neither of its sounds plays
    riddles = [text(0x00588328), text(0x00588340)]
    for ids in ((0x51, 0x52), (0xFFFFFFFF, 0x52), (0x51, 0xFFFFFFFF), (0xFFFFFFFF, 0xFFFFFFFF)):
        base = MADE + ['sid %s %x' % x for x in zip(riddles, ids)] + ['sm2w 128 4', 'swput mramp 3 ' + b(0.25)]
        for sound in (0x51, 0x52, 0x53):
            out.append((base + ['spool 1 %x %x 1' % (sound, sound), call('plays'), go, call('pool', '0'), go], None))
    # Link into the wall and out, and what his +0x14's byte does, with machines to tell and the first machine's record
    told = machines((0, 0, 0x31, 1), (1, 0, 0, 1), (2, 0, 0x32, 2, {0x6A: 1}), (3, 3, 0x33, 0), (4, 3, 0, 0), (5, 1, 0x34, 0))
    flat, stood, on, off = 'slink 2 ' + b(0.0), 'slink 2 ' + b(1.0), 'swput link 1', 'swput link 0'
    for base in (told, []):
        out.append((MADE + base + ['swput player ' + b(4.0), off, go, on, go, go, off, go, go], None))
        out.append((MADE + base + [flat, on, go, go, off, go, stood, on, go, flat, off, go, stood, off, go, go], None))
        out.append((MADE + base + [flat, off, go, stood, on, go, go, flat, on, go], None))
        out.append((MADE + base + ['slink 2 ' + NAN, off, go, 'slink 2 ' + b(1.0), 'swput link ff', go, call('clear')], None))
    out.append((MADE + ['sring1 5', 'srtake 0', flat, off, go, stood, off, go], None))
    # after a battle: its music's frames run out, then what waits behind it plays
    for marks in ([(0, 0, 0x31, 4)], [(0, 0, 0x31, 4), (1, 0, 0x32, 8, {0x65: 1})], [(1, 0, 0x32, 8, {0x65: 1}), (2, 0, 0x35, 1, {0x65: 1, 0x66: 1})],
                  [(0, 0, 0x31, 4), (3, 1, 0x36, 8), (4, 2, 0x37, 8)], [(0, 0, 0x31, 4), (3, 1, 0x36, 1), (4, 1, 0x37, 9)],
                  [(0, 0, 0x31, 4), (3, 1, 0, 8)], [(0, 0, 0x31, 4), (3, 2, 0x36, 1), (4, 2, 0x37, 8), (5, 2, 0x38, 8)],
                  [(0, 0, 0, 4), (3, 2, 0x36, 8)], [(0, 0, 0x31, 4), (3, 2, 0, 8)]):
        for left in ('1', '2'):
            for allowed in ('1', '0'):
                out.append((MADE + machines(*marks) + ['sm2w 1a8 ' + left, 'sm2w 1a4 ' + allowed, go, go, go, call('kind8')], None))
    out.append((MADE + machines((0, 0, 0x31, 4), (1, 0, 0x32, 8, {0x65: 1})) + ['sm2w 1a8 80000000', go, 'sm2w 1a8 0', go], None))
    # pauses let go of over some frames, held by another of the three marks or not
    for m66, m67 in ((0, 0), (1, 0), (0, 1), (1, 1)):
        out.append((MADE + machines((0, 0, 0x31, 1, {0x65: 1, 0x66: m66, 0x67: m67}), (1, 0, 0, 1, {0x65: 1}), (2, 0, 0x32, 1)) +
                    [call('resume', '1e'), call('resume', '0')], None))
    # the players' volumes missing, one for each place that sets one
    for before in (['sm2w 128 4'], [flat], [on], [stood, 'sm2w 128 1']):
        out.append((MADE + before + ['swput mramps 0', go], 'fault@10c7f8'))
    # lists that count one and hold none
    for ops in (['sm2w 1c 1', 'sm2w 128 10', go], ['sm2w 1c 1', flat, go], ['sm2w 1c 1', 'sm2w 4c 1', call('clear')], ['sm2w 1c 1', call('resume', '5')],
                ['sm2w 1c 1', 'sm2w 2c 1', 'sm2w 3c 1', call('kind8')], ['sm2w 4c 1', call('clear')]):
        out.append((MADE + ops, None))
    # a battle's music that is over by the time its frames are
    out.append((MADE + machines((0, 0, 0x31, 4, {0x6B: 1})) + ['sm2w 1a8 1', go], None))
    # the second machine's state: each one's own handler runs, a logger told of it, and a handler of the virtual form
    out.append((MADE + ['sm2st 1', 'swput logger 1', go, 'swput virtual 1', go], None))
    for state in (0, 1, 2):
        out.append((MADE + ['sm2st %x' % state, go, go], None))
    return out


def missing_cases():
    """What the original reads or writes through null: ours stops there (FIX (A))."""
    at = {
        'kindmade 8 0 0': {'system': 0x4EA094},
        'kindenter': {'system': 0x4E9868, 'engine': 0x4E9884, 'part24': 0x320ED4, 'part34': 0x256870, 'pool38': 0x10C7F8, 'ring': 0x4E98B0,
                      'machine2': 0x4E98C8, 'machine1': 0x538140},
        'kinddrop': {'system': 0x4E9784, 'engine': 0x259260, 'part24': 0x4EACD8, 'part34': 0x256870, 'pool38': 0x10C7F8, 'ring': 0x4E9794,
                     'machine1': 0x2592A0},
        'stagemade 0 0 0': {'system': 0x4E9C08, 'engine': 0x259568, 'map': 0x582278, 'part24': 0x58841C},
        'stageenter': {'system': 0x4E9594, 'engine': 0x4E95C0, 'link': 0x556E64, 'map': 0x582278, 'part24': 0x320ED4, 'part34': 0x149D4C,
                       'pool38': 0x29753C, 'ring': 0x4E971C, 'machine2': 0x4E9734, 'machine1': 0x2591C4},
        'frame': {'system': 0x4EA15C, 'link': 0x556E64, 'machine2': 0x293F78},
        'room next': {'system': 0x4EAD24, 'engine': 0x537F6C, 'map': 0x582278, 'part24': 0x587FF0, 'pool38': 0x297648, 'pool3c': 0x2DEE30,
                      'ring': 0x4EAD80, 'machine2': 0x540A84, 'machine1': 0x5380C0},
        'place next': {'system': 0x4EB25C, 'pool38': 0x297648, 'pool3c': 0x2DEE30, 'ring': 0x4EB2BC, 'machine2': 0x540A84, 'machine1': 0x5380C0},
        'left': {'system': 0x4EC7AC, 'engine': 0x4EC7A0, 'pool38': 0x297648, 'pool3c': 0x2DEE30, 'ring': 0x4EC874, 'machine2': 0x294B34,
                 'machine1': 0x25B3BC},
        'plays': {'part24': 0x588298, 'pool3c': 0x547234},
        'load SE_X 1': {'system': 0x588414, 'part24': 0x58841C}}
    out = [(MADE + ['swnull ' + what, call(name)], 'fault@%x' % stop) for name, stops in at.items() for what, stop in stops.items()]
    out += [(MADE + ops, stop) for ops, stop in (
        (['sscene ffffffff', call('stageenter')], 'fault@2591dc'), (['sscene ffffffff', call('left')], 'fault@4ec7c0'),
        (['sscene ffffffff', 'seng 2', call('left')], 'fault@4ec894'), (['sscene 5 0 0', call('stageenter')], 'fault@259200'),
        ([call('stagemade 5 0 0')], 'fault@2595a4'),
        # a sound group past the names: the original goes on into the next table's
        ([rows(0, 0x25), call('stagemade 0 0 0')], 'ours@259754'))]
    return out


def random_cases():
    """Visits in the game's own order with everything a visit reads drawn."""
    rng = random.Random(77)
    out = []
    for _ in range(24):
        ops = MADE + []
        here = (rng.choice((0, 1, 2, 3, 8, 0xB, 0x15, 0x26)), rng.randrange(10))
        for _ in range(4):
            there = (rng.choice((0, 1, 2, 3, 8, 0xB, 0x15, 0x26)), rng.randrange(10))
            groups = lambda: [rng.choice((0, 0, 4, 0xB, 0x1A, 0x11, rng.randrange(0x25))) for _ in range(10)]
            ops += [rows(here[0], *groups())] + visit(*here, m08=rng.choice((0, 2)), frames=0)
            ops += machines(*[(k, rng.randrange(4), rng.choice((0, 5, 0x20 + k)), rng.choice((0, 1, 2, 4, 8, 0x10, 0x20, 0x80)),
                               {rng.choice((0x64, 0x65, 0x66, 0x67, 0x6A, 0x6B)): 1}) for k in rng.sample(range(8), rng.randrange(5))])
            ops += ['sm2w 128 %x' % rng.randrange(0x20), 'sm2w 1a8 %x' % rng.randrange(4), 'slink 2 ' + b(rng.choice((1.0, 1.0, 0.5))),
                    'slinkd %x' % rng.randrange(2), 'swput link %x' % rng.randrange(2), 'swput bits %x %x' % (rng.getrandbits(32), rng.getrandbits(32)),
                    'ssys 7e %x' % rng.randrange(2), 'ssys 81 %x' % rng.randrange(2), 'seng %x' % rng.choice((0, 0, 0, 1, 2, 3))]
            ops += [call('frame')] * 3 + [rows(there[0], *groups())] + leave(*there, how=rng.choice(('room', 'place')))
            here = there
        out.append((ops, None))
    return out


ASKED = [(0x002DEFCC, 12), (0x002DEFD8, 212), (0x004EA118, 8), (0x00296098, 28), (0x002964B8, 444), (0x0048BD24, 8), (0x002590C4, 80)]

# The jump table's own words, data and not code; the pitch is 0.5 at the least (0x00296574)
ASKED_DEAD = [(a, 'run') for a in range(0x002DF050, 0x002DF074, 4)] + [(0x002590E0, 'held')]


def asked_cases():
    """What Link's states ask of it: the sounds stopped as the world scrolls, those of the world's things let start again, and the
    music as he goes through a crack."""
    out = []
    pool = ['spool 1 5 5 1', 'spool 0 0 6 0', 'spool 0 0 7 1', 'spool 1 8 8 0']
    for player in range(0x3FFFFFF, 0x400000D):
        out.append((MADE + pool + ['sinfo %x 0' % player, call('scrolls'), call('scrolled', '0'), call('scrolls')], None))
    out.append((MADE + pool + ['sinfo ffffffff 0', call('scrolls')], None))
    out.append((MADE + [call('scrolls'), 'slcount 5 1', call('scrolls'), call('allows'), call('allows')], None))
    out.append((MADE + [call('kinddrop'), call('allows')], None))   # no sound may start as a place is dropped, and then each may again
    # the crack: every tenth frame and those about each limit, with music that is a stream and that is not, in the lists it changes and others
    held = machines((0, 0, 0x21, 1), (1, 0, 0, 2), (2, 1, 0x22, 8), (3, 3, 0x23, 0), (4, 3, 0, 0), (5, 0, 0x24, 0x80), (6, 2, 0x25, 1))
    frames = [*range(0, 340, 10), *range(116, 124), *range(318, 323), *range(628, 636), 1000, 65536, 0xFFFF, -1, -30, 0x7FFFFFFF, -0x80000000]
    frames += random.Random(514).sample(range(700), 60)
    for stream in (1, 0):
        out.append((MADE + held + ['ssnd 0 0 %d' % stream] + [call('warp', '%x' % (f & 0xFFFFFFFF)) for f in frames], None))
    out.append((MADE + ['sm2w 1c 1', 'sm2w 4c 1', call('warp', '50')], None))   # lists that count what they do not have
    out.append((MADE + ['ssnd 0 0 1', call('warp', '50')] + machines((0, 3, 0x21, 1)) + [call('warp', '50')], None))
    out.append((MADE + held + [call('halt'), call('halt')], None))
    out.append((MADE + [call('halt')], None))
    for null, what, at in (('system', 'scrolls', 0x2DEFCC), ('pool3c', 'scrolls', 0x2DEFE4), ('system', 'allows', 0x4EA118), ('pool38', 'allows', 0x29753C)):
        out.append((MADE + ['swnull ' + null, call(what)], 'fault@%x' % at))
    return out


@test('startup_world_sound_asked', sources=startup_run.SOURCES + ME)
def world_sound_asked(c):
    startup_run.run(c, 'startup_world_sound_asked', [(NORMAL, *case) for case in asked_cases()], functions=ASKED, dead=ASKED_DEAD, start=[MADE])


def made_cases():
    return (entering_cases() + group_cases() + going_cases() + frame_cases() + random_cases() + missing_cases())


@test('startup_world_sound', sources=startup_run.SOURCES + ME)
def world_sound(c):
    startup_run.run(c, 'startup_world_sound', [(NORMAL, *case) for case in player_cases() + made_cases()],
                    functions=FUNCTIONS, dead=DEAD, start=[MADE, START])
