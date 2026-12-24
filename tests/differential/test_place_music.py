"""The music as a place is entered (src/game/sound/place_music.cpp; docs/sound.md, "The music as a place is entered") against
the original in Unicorn, after main (tests/objects/startup_world_sound.py), with the names and ids of the music in the
player's own sound archive (ALBW_DUMP, read only; nothing from it is kept)."""
import functools
import itertools
import os
import random
import subprocess

import startup_run
import test_sound_ids

from check import test
from test_sound_frame import b
from test_startup import NORMAL
from test_world_sound import MADE, call, leave, machines, player_places, rows, visit

ME = ['tests/differential/test_place_music.py', 'tests/differential/test_world_sound.py', 'tests/differential/test_place_light.py',
      'tests/differential/test_sound_frame.py', 'tests/differential/test_startup.py'] + test_sound_ids.SRC
FUNCTIONS = [(0x004EA1E4, 1616), (0x00296C48, 180), (0x00538FEC, 20), (0x0053819C, 28), (0x00538274, 56), (0x00540AE8, 16),
             (0x00540784, 196), (0x0025AA50, 416), (0x00538F00, 228), (0x002599A4, 692), (0x004EAE34, 36), (0x0014A0C0, 40),
             (0x004EAA3C, 32), (0x002976F8, 44), (0x00297724, 44)]
DEAD = [
    (0x004EA444, 'failed'), (0x004EA448, 'failed'),   # the engine's mode 3 left at 0x004EA20C
    (0x004EA54C, 'held'),   # 0x005382AC gives no name the archive lacks
    # the names compared: never the same memory, nor longer than a name may be
    (0x004EA5E4, 'held'), (0x004EA614, 'failed'), (0x004EA69C, 'held'), (0x004EA6CC, 'failed'),
    *((a, 'failed') for a in (0x00538F98, 0x00538F9C, 0x00538FA0, 0x00538FDC)), (0x00538FE0, 'run'),
    (0x00296C70, 'held'), (0x00296CAC, 'held'),   # loops to 4 and 3
    (0x00540794, 'held'),   # asked only with the first list empty (0x004EA38C, 0x004EA468)
    # the first machine's handlers, each of the plain form and never null, and its logger, which nothing sets
    (0x00259B5C, 'failed'), (0x00259B60, 'run'), (0x00259B64, 'run'), (0x00259B88, 'failed'), *((a, 'run') for a in range(0x00259B8C, 0x00259BDC, 4)),
    (0x00259C00, 'held'), (0x00259C04, 'held'), (0x00259C18, 'failed'), (0x00259C1C, 'run'), (0x00259C20, 'run'), (0x00259C38, 'failed'),
    (0x00259C3C, 'run'), (0x00259C40, 'run')]
LINK_AT = 'slinkh %s %s %s' % (b(20.0), b(3.0), b(-80.0))   # his place, which some dungeons' music asks for
MODES = ('0', '1')   # Link came in, or walked over from the next field


@functools.cache
def music():
    """{name: id} of the archive's music, as the archive numbers it."""
    env = dict(os.environ)
    exe = str(test_sound_ids.exe())
    body = bytes.fromhex(subprocess.run([exe, 'strg'], capture_output=True, text=True, env=env, check=True).stdout.strip())
    names = [n.decode() for n in test_sound_ids.strings(body) if n.startswith(b'BGM_')]
    ids = subprocess.run([exe, 'ids'], input='\n'.join(names) + '\n', capture_output=True, text=True, env=env, check=True).stdout.split()
    return dict(zip(names, (int(i, 16) for i in ids), strict=True))


def known():
    """The archive's names, any other of the game's having no sound of its own."""
    return ['sid %s %x' % x for x in music().items()]


def base():
    return MADE + known() + ['slab =']


def STARTS():
    return [base()]


def on(name, k=0, where=0, kinds=0, **marks):
    """Third machine k in list `where` with the sound of that name."""
    return machines((k, where, music()[name], kinds, {int(n[1:], 16): v for n, v in marks.items()}))


def go(walked):
    return call('music', walked)


def place_ops(kind, group, number=0, m08=0):
    return [rows(kind if kind < 0x40 else 2, *[group] * 0x20), 'sscene %x %x %x' % (kind & 0xFF, number, m08), 'sm1w 3c %x' % group]


def every_place():
    """Every kind and every sound group, with nothing before it, with music that gives way and with its own."""
    out = []
    before = ([], on('BGM_FIELD_LIGHT'), on('BGM_CAVE', kinds=1), on('BGM_DUNGEON_CASTLE'))
    for walked in MODES:
        for first in before:
            for part in range(0, 0x30, 8):
                ops = base() + first
                for kind in range(part, part + 8):
                    ops += place_ops(kind, 0) + [go(walked), go(walked)]
                out.append((ops, None))
            for part in range(0, 37, 8):
                ops = base() + first
                for group in range(part, min(part + 8, 37)):
                    ops += place_ops(3, group) + [go(walked), go(walked)]
                out.append((ops, None))
    # each tune a place may have, by the save's flags, on after another
    rng = random.Random(522)
    for walked in MODES:
        for _ in range(12):
            ops = base() + ['ssave 0']
            for _ in range(6):
                kind, group = rng.choice(((0, 0), (0, 0), (1, 0), (1, 0), (9, 0), (12, 0), (20, 0), (3, rng.randrange(37)), (0, 0x18), (1, 0x19)))
                ops += place_ops(kind, group, rng.randrange(6), rng.randrange(8))
                ops += ['sflag %x %x' % (f, rng.randrange(2)) for f in (1, 0xE1, 0xA6, 0xFB, 0x136, 0x174, 0x156, 0x175, 0x176, 0x29E, 0x20A,
                                                                      0xFA, 0x1A4, 0x2C6, 0x2C8, 0x230, 0x258, 0x20B)]
                ops += [go(walked)]
            out.append((ops, None))
    return out


def tree_cases():
    """The choice's branches: what plays, the marks that say where Link came from, and what holds his own."""
    out = []
    # the engine's modes: 2 and 3 only put the volumes back
    for mode in (0, 1, 2, 3, 4, 0x82, 0xFF):
        for walked in MODES:
            out.append((base() + on('BGM_CAVE') + place_ops(0, 0) + ['ssys 7e 1', 'ssys 7f 1', 'ssys 82 1', 'sm2w 1a5 1', 'sm2w 128 5', 'sm2st 1',
                                 'swput mramp 1 ' + b(0.25), 'swput mnode 0 ' + b(0.25), 'snode ' + b(0.5), 'swput mnode 2 ' + b(0.4), 'seng %x' % mode, go(walked)], None))
    # what plays, and what of it may last: the staff credits, or anything after a cutscene
    plays = ([], on('BGM_CAVE'), on('BGM_STAFF_CREDIT'), on('BGM_BOSS_CLEAR'), on('BGM_CAVE', k=1, where=1, m64=1), on('BGM_CAVE', k=2, where=2, m64=1),
             on('BGM_CAVE', k=1, where=1) + on('BGM_CAVE', k=2, where=2), on('BGM_CAVE', k=1, where=1, m40=5) + on('BGM_BOSS', k=2, where=2, m44=5),
             on('BGM_CAVE', k=1, where=1, m44=5), on('BGM_CAVE', k=2, where=2, m44=5),
             on('BGM_BOSS', kinds=4), on('BGM_ENEMY_ATTACK', kinds=8) + on('BGM_CAVE', k=1, m66=1))
    for playing in plays:
        for (kind, group), walked in itertools.product(((0, 0), (0xB, 0), (3, 0x1B), (0x26, 0), (8, 0), (3, 2)), MODES):
            for m82, m7e in ((0, 0), (1, 0), (0, 1), (1, 1)):
                ops = base() + playing + place_ops(kind, group) + ['ssys 82 %x' % m82, 'ssys 7e %x' % m7e]
                for last in (1, 8, 0x26) if m7e == 0 else (0x26,):
                    out.append((ops + ['swput from %x' % last, go(walked), go(walked)], None))
    # after a cutscene one of the kind 0x80 is kept, but for its own mark
    for last, own in itertools.product((1, 8, 0x26), (0, 1)):
        out.append((base() + on('BGM_CAVE', kinds=0x80, m6b=own) + place_ops(3, 0x1B) + ['swput from %x' % last, go('0')], None))
    # the kinds the tune after a boss plays on through
    for kind in (0, 8, 9, 0xC, 0x15, 0x16, 0x89):
        for m82 in (0, 1):
            for tune in ('BGM_BOSS_CLEAR', 'BGM_BOSS'):
                out.append((base() + on(tune) + place_ops(kind, 0) + ['ssys 82 %x' % m82, go('0')], None))
    # started by its name alone: Link's item 0x61, the battle with another Link, the mark +0x7F, a cutscene's room
    for link, m7f, walked in itertools.product((0, 0x61, 0x62), (0, 1), MODES):
        for kind, group in ((0, 0), (1, 0), (3, 2), (8, 0)):
            out.append((base() + place_ops(kind, group) + ['slink14 %x' % link, 'ssys 7f %x' % m7f, go(walked)], None))
    for part in range(0, 37, 10):
        out.append((base() + [o for g in range(part, min(part + 10, 37)) for o in place_ops(2, g) + [go('0')]], None))
    for races in ('srace 4 10 0 3', 'srace 3 10 0 3'):
        out.append((base() + [races] + [o for g in (3, 4, 0x24) for o in place_ops(3, g) + [go('1')]], None))
    # the dark field's own start: by its intro, and by the places it is known in
    for number, m08, flags in ((0, 0x19, ()), (0, 0x19, (0x230,)), (0, 0, (0x20A,)), (0, 0x19, (0x20A, 0x230)), (3, 7, (0x258,)), (3, 7, (0x20A, 0x258))):
        for playing in ([], on('BGM_CAVE')):
            for walked in MODES:
                out.append((base() + ['ssave 0'] + ['sflag %x 1' % f for f in flags] + playing + place_ops(1, 0, number, m08) + [go(walked)], None))
    # the music that goes on: the bits of the places, the house left, the music lowered in it
    for last in (0, 1, 2, 3, 4):
        for held in (0, 1):
            for walked in MODES:
                out.append((base() + on('BGM_FIELD_LIGHT', kinds=1, m6a=held) + place_ops(0, 0) + ['swput bits ffffffff ffffffff', 'swput mnode 2 ' + b(0.4),
                            'swput from %x' % last, go(walked)], None))
    out.append((base() + place_ops(0, 0) + ['swput bits ffffffff ffffffff', go('0')], None))
    # the place's own tune there already but not to go on: held, or a battle's or a boss's
    for marks in (dict(m6a=1), dict(kinds=4), dict(kinds=0x10), dict(kinds=0x30)):
        for walked in MODES:
            for tune, kind in (('BGM_FIELD_LIGHT_INTRO', 0), ('BGM_FIELD_DARK', 1)):
                out.append((base() + on(tune, **marks) + place_ops(kind, 0) + [go(walked)], None))
    # a name the archive lacks: no music there
    out.append((base() + ['sid BGM_FIELD_LIGHT ffffffff'] + on('BGM_CAVE') + place_ops(0, 0) + [go('0'), go('1')], None))
    # lists that count one and hold none
    for ops in (['sm2w 3c 1'], ['sm2w 2c 1'], ['sm2w 3c 1', 'sm2w 2c 1']):
        out.append((base() + ops + place_ops(0x26, 0) + [go('0')], None))
    return out


def after_cases():
    """What the first machine remembers of the place: where its music may go on, and its state."""
    out = []
    tunes = ('BGM_DUNGEON_CASTLE', 'BGM_ESCAPE', 'BGM_FIELD_LIGHT_MASTER_INTRO', 'BGM_CAVE')
    for tune in tunes:
        ops = base() + on(tune)
        for kind in (0, 0xC, 0x10, 3):
            for group in (0, 3, 4, 5, 6, 7, 9):
                # the bits say that it goes on, so it is still there to be asked of
                ops += place_ops(kind, group) + ['swput bits ffffffff ffffffff', go('0')]
        out.append((ops, None))
    # the state by the kind, then by the group, from each state there is
    for state in (0, 1, 2, 7, 0x12, 0xFF):
        for walked in MODES:
            ops = base()
            for kind, group in ((8, 0), (9, 0), (0xA, 0), (0xB, 0), (0xC, 0), (0x26, 0), (3, 0), (3, 0xC), (3, 0x11), (3, 0x13), (3, 0x1A), (0x15, 0x21), (0x88, 1)):
                ops += place_ops(kind, group) + ['sm1st %x' % state, 'sm1w 54 5', 'ssysw 60 3', 'pset 0 %s 0' % b(0.5), go(walked)]
            out.append((ops, None))
    for m60 in (0, 1, 5, 0xFFFFFFFF):   # the 3D sounds' distances, from others
        for group in (0x11, 0x13):
            out.append((base() + place_ops(3, group) + ['swput params ' + b(3.5), 'swput far ' + b(7.0), 'ssysw 60 %x' % m60, go('0'), go('1')], None))
    return out


def walk_cases():
    """Over into the next field, and the actors' sounds till they may start again."""
    out = []
    pool = ['spool 1 5 5 1', 'spool 0 0 6 0', 'spool 0 0 7 1', 'spool 1 8 8 0']
    for player in ('4000001', '4000005', '4000008'):
        for tune in ('BGM_FIELD_LIGHT', 'BGM_CAVE'):
            out.append((base() + pool + on(tune) + place_ops(0, 0) + ['sinfo %s 0' % player, call('walked'), call('allows'), call('walked')], None))
    out.append((base() + place_ops(0, 0) + ['sobjs 0', call('walked')], None))
    return out


def player_cases():
    """The player's own rooms one after another in the game's order: asked for, left, entered, and the sound's frame."""
    table, picked = player_places()
    random.Random(522).shuffle(picked)
    groups = {}
    for r in table:
        groups.setdefault(r[2], {})[r[3]] = r[5]
    row_ops = lambda kind: 'swput rows %x %s' % (kind, ' '.join('%x' % groups[kind].get(i, 0) for i in range(max(groups[kind]) + 1)))
    out = []
    for i in range(0, len(picked) - 1, 5):
        ops = base() + [LINK_AT] + (['ssave 0', 'sflag 1 1'] if i % 2 else [])
        for a, c in zip(picked[i:i + 5], picked[i + 1:i + 6]):
            ops += [row_ops(a[0])] + visit(*a) + ['sfrun 2', row_ops(c[0])] + leave(*c)
        out.append((ops + visit(*c) + ['sfrun 2'], None))
    # out of the house and in again, the field's own kept; then a dungeon, its music kept to the next floor
    ops = base() + [LINK_AT] + [row_ops(k) for k in (0, 2, 9)]
    for a, c in (((0, 0x10), (2, 0)), ((2, 0), (0, 0x10)), ((0, 0x10), (9, 1)), ((9, 1), (9, 2)), ((9, 2), (0, 0x10))):
        ops += visit(*a) + ['sfrun 2'] + leave(*c, how='room' if a[0] == c[0] else 'place')
    out.append((ops + visit(0, 0x10) + ['sfrun 2'], None))
    return out


def missing_cases():
    """What the original reads through null: ours stops there (FIX (A))."""
    at = {go('0'): {'engine': 0x4EA200, 'machine1': 0x5380C0, 'machine2': 0x540A84, 'part24': 0x587FF0, 'link': 0x556E7C},
          call('walked'): {'system': 0x297700, 'pool3c': 0x2DEFE4, 'pool38': 0x297724}}
    out = [(base() + place_ops(0, 0) + ['swnull ' + what, name], 'fault@%x' % stop) for name, stops in at.items() for what, stop in stops.items()]
    out += [(base() + ops, stop) for ops, stop in (
        (['seng 2', 'swnull machine2', go('0')], 'fault@296c74'),
        (place_ops(3, 0x11) + ['swnull part34', go('0')], 'fault@14a0a0'), (place_ops(3, 0x13) + ['swnull part34', go('0')], 'fault@14a0c8'),
        (['sscene ffffffff', go('0')], 'fault@5382c8'), (place_ops(0, 0) + ['swput mramps 3', go('0')], 'fault@10c7f8'),
        (place_ops(0, 0) + ['swput mnodes 2', go('0')], 'fault@10c7f8'), (place_ops(0x26, 0) + ['swnull part24', go('0')], 'fault@320e88'),
        (place_ops(0x26, 0) + ['swnull map', go('1')], 'fault@582278'),
        # a sound group past the 37 with a state: the original reads what lies past them
        (place_ops(3, 0) + ['sm1w 3c 25', go('0')], 'ours@259b1c'))]
    return out


def random_cases():
    rng = random.Random(4522)
    tunes = sorted(music())
    out = []
    for _ in range(60):
        ops = base() + ['ssave %x' % rng.randrange(2)]
        for _ in range(3):
            kind = rng.choice((0, 0, 1, 2, 3, 4, 8, 9, 0xB, 0xC, 0x10, 0x15, 0x26))
            ops += [o for k in rng.sample(range(8), rng.randrange(4)) for o in on(rng.choice(tunes), k, rng.randrange(4), rng.choice((0, 1, 2, 4, 8, 0x10, 0x20)),
                                                                                  **{rng.choice(('m64', 'm65', 'm66', 'm6a', 'm6b')): rng.randrange(2)})]
            ops += place_ops(kind, rng.choice((0, 0, rng.randrange(37))), rng.randrange(8), rng.randrange(8))
            ops += ['swput from %x' % rng.choice((0, 2, 3, 8, 0x26)), 'swput bits %x %x' % (rng.getrandbits(32), rng.getrandbits(32)),
                    'slink14 %x' % rng.choice((0, 0, 0x61))] + ['ssys %x %x' % (at, rng.random() < 0.3) for at in (0x7E, 0x7F, 0x82)]
            ops += [rng.choice((go('0'), go('1'), call('walked')))]
        out.append((ops, None))
    return out


def cases():
    return every_place() + tree_cases() + after_cases() + walk_cases() + player_cases() + missing_cases() + random_cases()


@test('startup_place_music', sources=startup_run.SOURCES + ME)
def place_music(c):
    if not os.environ.get('ALBW_DUMP'):
        c.check(False, 'ALBW_DUMP is not set: the player\'s dump is needed')
        return
    startup_run.run(c, 'startup_place_music', [(NORMAL, *case) for case in cases()], functions=FUNCTIONS, dead=DEAD, start=STARTS())
