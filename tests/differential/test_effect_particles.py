"""Differential tests of what every kind of particle shares (docs/effects.md): its motion, turn, color, texture and fields
(src/game/effect/effect_motion.cpp) and the start, the writers and the end of its draw (effect_particles.cpp). The original's
code in Unicorn and ours run on the same scenes of test_effect_frame.py's harness, and every modeled member, every command, the
draw's state at 0x00716238 and what each function answers are compared.

  effect_steps            the 19 steps of the three tables at 0x00725730 and the color over life, on made-up particles
  effect_fields           the six fields, on made-up ones
  effect_draw_state       0x003F0080, 0x003EF244 and the 16 writers at 0x007161F4, on made-up emitters, shaders and lists
  effect_player_emitters  all of it on every emitter of the player's effect file (World/Effect/JackAll.ptcl, read from the
                          dump), with what the original's own set-up picks from its data
"""
import os
import random
import struct
import sys

from check import test
import test_effect_frame as tf
from test_effect_frame import (Scene, bits, matrix, run_cases, BASE, SYS, OWNS, EMIS, DATS, RATES, PARS, HNDS)
from test_effect_emit import SRC as EMIT_SRC, floats, random_tables, singular

SRC = EMIT_SRC + ['tests/differential/test_effect_particles.py', 'src/game/effect/effect_motion.h', 'src/game/effect/effect_motion.cpp',
                  'src/game/effect/effect_particles.h', 'src/game/effect/effect_particles.cpp', 'src/game/effect/effect_resource.h']
CMDS, RAWS = BASE + 0x18000, BASE + 0x19000   # the commands' room, and words that are only read
SHADERS, PRIMITIVES, RENDERER = BASE + 0x1F200, BASE + 0x1F240, BASE + 0x1F280

STEPS = [0x003EE4AC, 0x003EF028, 0x003EE644, 0x003EE678, 0x003EE6B0, 0x003EE6E4, 0x003EE728, 0x003EE790,
         0x003EE348, 0x003EE36C, 0x003EE34C, 0x003EE35C, 0x003EE5C4, 0x003EE604, 0x003EE5A4,
         0x003EE450, 0x003EE3A0, 0x003EE454, 0x003EE4B0]
COLOR = 0x003F6740
FIELDS = [0x003EBDB4, 0x003EBB60, 0x003EB564, 0x003EC100, 0x003ECC68, 0x003EBD0C]
FIELD_BYTES = [0x10, 0x18, 0xC, 0xC, 0x14, 0x10]
BEGIN, END = 0x003F0080, 0x003EF244
WRITERS = [0x003EF2FC, 0x003F11B8, 0x003F1638, 0x003F1A80, 0x003F165C, 0x003F21C4, 0x003F3158, 0x003F34C8,
           0x003F6A10, 0x003F1204, 0x003F1A5C, 0x003F218C, 0x003F6E04, 0x003F21F8, 0x003F317C, 0x003F3500]
tf.SIZES.update({0x003EE4AC: 4, 0x003EF028: 4, 0x003EF02C: 0xCC, 0x003EE644: 0x34, 0x003EE678: 0x38, 0x003EE6B0: 0x34, 0x003EE6E4: 0x44,
                 0x003EE728: 0x68, 0x003EE790: 0x74, 0x003EE348: 4, 0x003EE36C: 0x34, 0x003EE34C: 0x10, 0x003EE35C: 0x10,
                 0x003EE5C4: 0x40, 0x003EE604: 0x40, 0x003EE5A4: 0x20, 0x003EE450: 4, 0x003EE3A0: 0xB0, 0x003EE454: 0x58,
                 0x003EE4B0: 0xF4, COLOR: 0x2D0, 0x003EBDB4: 0x84, 0x003EBB60: 0x1AC, 0x003EB564: 0x1D8, 0x003EC100: 0x1CC,
                 0x003ECC68: 0x120, 0x003EBD0C: 0xA8, BEGIN: 0x658, END: 0xB8, 0x005647D4: 0xF8, 0x003F6E84: 0x3C,
                 0x003F8518: 0x54, 0x003F6A20: 0x6C, 0x003F6A8C: 0xB4, 0x003F6E1C: 0x68,
                 0x003EF2FC: 0x20, 0x003F11B8: 0x34, 0x003F1638: 0x24, 0x003F1A80: 0x38, 0x003F165C: 0x20, 0x003F21C4: 0x34,
                 0x003F3158: 0x24, 0x003F34C8: 0x38, 0x003F6A10: 0x10, 0x003F1204: 0x30, 0x003F1A5C: 0x24, 0x003F218C: 0x38,
                 0x003F6E04: 0x18, 0x003F21F8: 0x3C, 0x003F317C: 0x30, 0x003F3500: 0x44})   # docs/port-inventory.tsv


def body(rng, mostly=None):
    """A scene of an emitter in a set, its data and one particle, their matrices drawn. `mostly`: the data's own bytes."""
    scene = Scene(rng)
    tf.system(scene)
    s, e, d, p, rate = scene.add('own', OWNS[0]), scene.add('emi', EMIS[0]), scene.add('dat', DATS[0]), scene.add('par', PARS[0]), \
        scene.add('rate', RATES[0])
    if mostly:
        scene.objs[d][1][:] = mostly[:0x6D8]
    scene.put(s, 0, 'I', SYS)
    for at, v in ((0x18, s), (0x1C, rate), (0xD8, d), (0xDC, p)):
        scene.put(e, at, 'I', v)
    scene.put(e, 0xC, 'i', 1)
    matrix(scene, e, 0x24)
    if rng.random() < 0.1:
        singular(scene, e, 0x54)
    else:
        matrix(scene, e, 0x54)
    scene.put(e, 0x84, 'H', rng.choice([rng.getrandbits(16), 0xFFFF, 0x1FF]))
    own = rng.choice([0, 0, 1, 2])
    scene.put(e, 0xC8, 'I', own)
    particle(scene, p, e, d, own)
    return scene, e, d, p


def particle(scene, p, e, d, own):
    rng = scene.rng
    life = rng.choice([1, 2, 7, 30, 60, 100, 400, rng.randint(1, 2000)])
    scene.put(p, 0, '2i', rng.choice([0, 1, life - 1, life, life // 2, rng.randint(0, life), rng.randint(0, 2 * life)]), life)
    floats(scene, p, 8, 3, -60, 60)
    floats(scene, p, 0x20, 3, -3, 3)
    floats(scene, p, 0x2C, 6, -60, 60)
    floats(scene, p, 0x44, 7, -4, 4)
    floats(scene, p, 0x64, 2, 0, 3)
    floats(scene, p, 0x70, 7, -1, 1)
    floats(scene, p, 0xB0, 8, 0, 1.3)
    matrix(scene, p, 0xD0)
    if rng.random() < 0.1:
        singular(scene, p, 0x100)
    else:
        matrix(scene, p, 0x100)
    scene.put(p, 0x130, '3I', *((p + 0xD0, p + 0x100) if own else (e + 0x24, e + 0x54)), d)
    scene.put(p, 0x144, 'I', e)
    scene.put(p, 0x150, 'I', rng.choice([rng.getrandbits(32), rng.getrandbits(16), 0]))


def pattern(scene, d, p):
    """A texture pattern, its table's length one the original stays inside of; now and then no length, or no cells across."""
    rng = scene.rng
    count = rng.choice([1, 2, 4, 8, 16, 36])
    scene.put(d, 0x339, '3B', rng.choice([0, 1]), rng.choice([0, 0, 1]), rng.choice([1, 2, 4, 8, 0]))
    scene.put(d, 0x340, '2h', rng.choice([0, 1, 2, 5, -3]), count)
    scene.put(d, 0x344, '36B', *[rng.randrange(256) for _ in range(36)])
    if rng.random() < 0.05:   # no length: the divide leaves the place itself
        scene.put(d, 0x339, '2B', 0, rng.choice([0, 1]))
        scene.put(d, 0x340, '2h', rng.choice([0, 2]), 0)
        scene.put(p, 0, 'i', rng.randrange(60))
    if rng.random() < 0.05:   # a life of 0: the divide answers 0
        scene.put(p, 4, 'i', 0)


def colors(scene, d):
    rng = scene.rng
    for c in range(2):
        floats(scene, d, 0x430 + 0x30 * c, 12, 0, 1.2)
        marks = sorted(rng.randint(0, 100) for _ in range(3)) if rng.random() < 0.8 else [rng.randint(-20, 130) for _ in range(3)]
        for k in range(3):
            scene.put(d, 0x490 + 8 * k + 4 * c, 'i', marks[k] if rng.random() > 0.02 else rng.choice([0x7FFFFFFF, -0x80000000]))
        scene.put(d, 0x4A8 + 4 * c, 'i', rng.choice([1, 1, 2, 5, 0, 1000, -1]))
        scene.put(d, 0x4B0 + 4 * c, 'i', rng.choice([0, 0, 1]))


def step(scene, p, n):
    scene.entry, scene.arg = (STEPS[n], [p]), n
    return scene, 'step', p, 1


@test('effect_steps', sources=SRC)
def steps(c):
    rng = random.Random(0x725730)
    cases = []
    for i in range(3800):
        scene, e, d, p = body(rng)
        scene.put(d, 0x17B, 'B', rng.choice([0, 1]))
        floats(scene, d, 0x300, 4, -1, 1)
        floats(scene, d, 0x368, 5, 0, 1)
        floats(scene, d, 0x38C, 7, -0.2, 0.2)
        pattern(scene, d, p)
        colors(scene, d)
        cases.append(step(scene, p, i % 19))
    run_cases(c, 'steps', cases, STEPS + [0x003EF02C, COLOR], [])


def field(scene, e, p, n, block, at=RAWS):
    scene.objs[at] = ['raw', bytearray(block)]
    scene.entry, scene.answers, scene.arg = (FIELDS[n], [e, p, at]), True, p
    scene.words = ['n=%x' % n, 'block=%x' % at]
    return scene, 'field', e, 1


def made_field(scene, e, p, n):
    """Field n's numbers, drawn; for the collision, heights near where the particle is."""
    rng, f = scene.rng, scene.f
    three = [f(-20, 20), f(-20, 20), f(-20, 20)]
    if n == 0:
        return struct.pack('<i3I', rng.choice([1, 1, 2, 3, 0, -1]), *three)
    if n == 1:
        return struct.pack('<5I4B', f(-1, 1), *three, rng.getrandbits(3), rng.choice([0, 1]), 0, 0, 0)
    if n == 2:
        if rng.random() < 0.1:   # on the axis: no direction away from it
            scene.put(p, 8, '3I', *[rng.choice([0, 0x80000000, 1]) for _ in range(3)])
        return struct.pack('<IiI', rng.getrandbits(32), rng.choice([0, 1, 2, 0, 1, 2, 3, -1]), rng.choice([0, 0x80000000, f(-2, 2, 0.1)]))
    if n == 3:
        height = rng.choice([f(-80, 80), scene.get(p, 0xC), bits(1000.0)])
        return struct.pack('<2H2I', rng.choice([0, 1, 0, 1, 2]), rng.choice([0, 1]), height, f(0, 1.5))
    if n == 4:
        return struct.pack('<5I', rng.choice([0, 1]), *three, f(-1, 1))
    return struct.pack('<3I4B', *three, rng.choice([0, 1]), 0, 0, 0)


@test('effect_fields', sources=SRC)
def fields(c):
    rng = random.Random(0x3EBD0C)
    tables = random_tables(rng)
    cases = []
    for i in range(3600):
        scene, e, d, p = body(rng)
        cases.append(field(scene, e, p, i % 6, made_field(scene, e, p, i % 6)))
    run_cases(c, 'fields', cases, FIELDS, [], tables=tables)


def drawing(scene, e, d, p):
    """What a draw needs round `body`: the handler, a shader each for the particles and their children, their textures' words, a
    primitive, the renderer's three lists, a child particle."""
    rng = scene.rng
    h = scene.add('hnd', HNDS[0])
    scene.put(h, 8, 'I', rng.choice([0, 3, rng.getrandbits(16)]))
    scene.put(h, 0x18, '6B', *[rng.randrange(256) for _ in range(6)])
    at = RAWS

    def words(n):
        nonlocal at
        scene.objs[at] = ['raw', bytearray(struct.pack('<%dI' % n, *[rng.getrandbits(32) for _ in range(n)]))]
        at += 4 * n + 0x10
        return at - 4 * n - 0x10
    for i in range(2):
        s = scene.add('shd', SHADERS + 0x10 * i)
        n = rng.randint(1, 12)
        scene.put(s, 4, '2I', *rng.choice([(words(n), n), (words(n), n), (words(n), n), (0, n), (words(1), 0)]))
        scene.put(e, 0xEC + 4 * i, 'I', s)
        n = rng.randint(1, 9)
        scene.put(e, 0x254 + 4 * i, 'I', rng.choice([words(n), words(n), 0]))
        scene.put(e, 0x25C + 4 * i, 'I', rng.choice([n, n, 0]))
        scene.put(e, 0x264 + 4 * i, 'I', rng.choice([rng.getrandbits(6), 0x3F, 0, rng.getrandbits(32)]))
        n = rng.randint(1, 9)   # the primitive's commands
        scene.put(e, 0x23C + 4 * i, 'I', rng.choice([words(n), words(n), words(n), 0]))
        scene.put(e, 0x244 + 4 * i, 'I', rng.choice([n, n, n, 0]))
        scene.put(e, 0x27C + 8 * i, '2i', rng.choice([0, 1]), rng.choice([0, 1]))
        scene.put(e, 0x274 + i, 'B', rng.choice([0, 1]))
        for off in (0x28C, 0x28E, 0x290):
            scene.put(e, off + i, 'B', rng.choice([0, 1]))
        if rng.random() < 0.7:
            scene.put(e, 0xF4 + 4 * i, 'I', scene.add('prm', PRIMITIVES + 4 * i))
    scene.put(e, 0x292, 'B', rng.choice([0, 0, 1]))
    r = scene.renderer = scene.add('rnd', RENDERER)
    for i, n in enumerate((rng.randint(1, 8), rng.randint(1, 8), rng.randint(5, 9))):
        scene.put(r, 0x10 + 12 * i, '2I', words(n), n)
        if i == 2:   # the list a number is put in is compared too
            scene.objs[scene.get(r, 0x28)][0] = 'cmd'
    if rng.random() < 0.6:
        child = scene.add('par', PARS[1])
        particle(scene, child, e, d, 0)
        scene.put(e, 0xE0, 'I', child)
    scene.objs[CMDS] = ['cmd', bytearray(b'\xCD' * 0x400)]
    scene.draw = [CMDS + 0x40, rng.choice([0, 1, 5, 6, 7, 7]), rng.getrandbits(16), rng.getrandbits(32), rng.choice([0, 1]), rng.choice([0, 1]),
                  rng.choice([0, 1])] + [0] * 5 + [rng.getrandbits(31), rng.getrandbits(31)]
    return h


def begin(scene, e, h, which, at=CMDS + 0x10):
    scene.entry, scene.answers, scene.arg = (BEGIN, [h + 4, at, e, which]), True, h
    scene.words = ['n=%x' % which, 'cmds=%x' % at]
    return scene, 'begin', e, 1


def write(scene, p, n):
    scene.entry, scene.words = (WRITERS[n], [p]), ['n=%x' % n]
    return scene, 'write', p, 1


def end(scene, h):
    scene.entry, scene.answers = (END, [h + 4]), True
    return scene, 'end', h, 1


DRAWN = [BEGIN, END, 0x005647D4, 0x003F6E84, 0x003F8518, 0x003F6A20, 0x003F6A8C, 0x003F6E1C] + WRITERS
STATE_WAIVE = [('0x003F6E1C runs only at the end of the writers (tail calls or run on into), each of which has just written at the place '
                'and moved it on by 0x80 or 0xB0: it is not null there', [(0x003F6E40, 'held')])]


def draw_state(scene, e, d):
    """What beginParticles reads of the set, the emitter, its data and the system, drawn."""
    rng = scene.rng
    s = OWNS[0]
    floats(scene, s, 0x218, 2)
    floats(scene, s, 0x22C, 4, 0, 1.4)
    scene.put(s, 0x283, 'B', rng.choice([0] * 9 + [1]))
    scene.put(RATES[0], 0xC, 'I', rng.choice([0x3F] * 9 + [0]))
    floats(scene, e, 0x90, 1, 0, 1.2)
    floats(scene, e, 0x194, 3, 0, 1.3)
    floats(scene, e, 0x1A0, 1, 0, 1.2)
    floats(scene, e, 0x1B4, 3, 0, 1.3)
    scene.put(d, 0x180, 'B', rng.choice([1, 1, 1, 0]))
    floats(scene, d, 0x32C, 3)
    floats(scene, d, 0x368, 2)
    floats(scene, d, 0x3E0, 2)
    floats(scene, d, 0x430, 24, 0, 1.2)
    floats(scene, d, 0x63C, 3, 0, 1.2)
    floats(scene, d, 0x6A4, 2)
    floats(scene, d, 0x6D0, 2)
    scene.put(d, 0x548, 'I', rng.getrandbits(32) & ~0x8000 | rng.choice([0, 0x8000]))
    # Which of the system's functions, for every emitter or by the data's number; some are none.
    slots = [rng.choice([0, 1, 2]) for _ in range(8)]
    scene.put(SYS, 0x4C0, '8I', *slots)
    scene.put(SYS, 0x4B8, '2i', *rng.choice([(-1, -1), (-1, -1), (rng.randrange(8), 0), (rng.randrange(8), -1)]))
    scene.put(d, 0x34, 'i', rng.choice([-1, -1, rng.randrange(8)]))


@test('effect_draw_state', sources=SRC)
def state(c):
    rng = random.Random(0x3F0080)
    cases = []
    for i in range(6400):
        scene, e, d, p = body(rng)
        h = drawing(scene, e, d, p)
        draw_state(scene, e, d)
        kind = i % 4
        if kind < 2:
            which = rng.choice([0, 1])
            if rng.random() < 0.02:   # no place for commands and none to write: a shader of no words, no constants, no color
                which = 0
                scene.put(SHADERS, 8, 'I', 0)
                scene.put(e, 0x264, 'I', 0)
                scene.put(e, 0x292, 'B', 1)
                scene.put(SYS, 0x4C0, '8I', *[0] * 8)
                cases.append(begin(scene, e, h, which, 0))
                continue
            cases.append(begin(scene, e, h, which))
        elif kind == 2:
            cases.append(write(scene, p, i // 4 % 16))
        else:
            scene.put(h, 0x18, 'B', rng.choice([0, 0, 0, 1]))
            cases.append(end(scene, h))
    run_cases(c, 'state', cases, DRAWN, STATE_WAIVE)


# --- the player's own effects ---

def effect_file():
    """World/Effect/JackAll.ptcl, from the boot archive of the player's dump: where each set's emitters are, and its bytes."""
    sys.path.insert(0, os.path.join(str(tf.ROOT), 'tools'))
    import szs_reader
    archive = szs_reader.open_dump(os.environ['ALBW_DUMP']).open_szs('US/RegionBoot.szs')
    for entry in archive.entries:
        d = bytes(archive.read(entry))
        if d[:4] == b'SPBD':
            break
    else:
        raise RuntimeError('no effect file in RegionBoot.szs')
    u = lambda at: struct.unpack_from('<I', d, at)[0]
    out = []
    for i in range(u(8)):
        entry = 0x48 + 0x1C * i
        out += [u(u(entry + 0x14) + 8 * k) for k in range(u(entry + 0x10))]
    return out, d


PICKS, RECORD = 0x00113F2C, 0x00112F74   # the original's own: an emitter's steps, and what its record has of its data


def picked(o, data, own, children):
    """An emitter's three numbers of steps and its record's words from +0x18 on, for its particles and their children, as the
    original's set-up makes them from the data's bytes."""
    e, d = tf.TABLES + 0x4000, tf.TABLES + 0x5000
    o.write(e, bytes(0x2B0))
    o.write(d, data)
    o.write(e + 0xC8, struct.pack('<I', own))
    o.write(e + 0xD8, struct.pack('<I', d))
    o.call(PICKS, [e])
    o.call(RECORD, [e + 0x23C, d + 0x150, 0, 0])
    if children:
        o.call(RECORD, [e + 0x23C, d + 0x70C, 0, 1])
    return o.read(e + 0x2A8, 3), o.read(e + 0x23C, 0x60)


@test('effect_player_emitters', sources=SRC)
def player(c):
    import arm_original
    rng = random.Random(0x7A6B)
    emitters, d8 = effect_file()
    o = arm_original.original()
    cases = []
    for at in emitters:
        data = d8[at:at + 0x900].ljust(0x900, b'\0')
        half = lambda off: struct.unpack_from('<H', data, off)[0]
        word = lambda off: struct.unpack_from('<I', data, off)[0]
        own = word(0x190)
        children = word(0) == 1 and word(0x548) & 1
        numbers, record = picked(o, data, own, children)

        def scene_of():
            scene, e, d, p = body(rng, data)
            scene.put(e, 0xC8, 'I', own)
            at_ = (p + 0xD0, p + 0x100) if own else (e + 0x24, e + 0x54)
            scene.put(p, 0x130, '2I', *at_)
            life = max(1, min(word(0x31C), 600))   # one that never ends counts on past the numbers it is drawn by
            scene.put(p, 0, '2i', rng.randint(0, life), life)
            return scene, e, d, p
        for first, n in zip((0, 8, 15), numbers):
            scene, e, d, p = scene_of()
            cases.append(step(scene, p, first + n))
        block = half(0x556)
        for n in range(6):
            if half(0x54C) >> n & 1:
                scene, e, d, p = scene_of()
                cases.append(field(scene, e, p, n, data[block:block + FIELD_BYTES[n]]))
                block += FIELD_BYTES[n]
        for which in range(2 if children else 1):
            scene, e, d, p = scene_of()
            h = drawing(scene, e, d, p)
            scene.objs[e][1][0x23C + 0x18:0x23C + 0x60] = record[0x18:0x60]
            for i in range(2):   # the texture commands themselves are the test's: only how many there are is the file's
                n = struct.unpack_from('<I', record, 0x20 + 4 * i)[0]
                at_ = RAWS + 0x1000 + 0x400 * i
                scene.objs[at_] = ['raw', bytearray(struct.pack('<%dI' % n, *[rng.getrandbits(32) for _ in range(n)]) or bytes(4))]
                scene.put(e, 0x254 + 4 * i, 'I', at_)
            scene.put(e, 0x244, '2I', 0, 0)
            scene.put(OWNS[0], 0x22C, '4f', 1.0, 1.0, 1.0, 1.0)
            scene.put(RATES[0], 0xC, 'I', 0x3F)
            floats(scene, e, 0x90, 1, 0, 1, 0)
            scene.put(e, 0x194, '3I', *struct.unpack_from('<3I', data, 0x290))
            scene.put(e, 0x1A0, 'I', word(0x2B0))
            scene.put(e, 0x1B4, '3I', *struct.unpack_from('<3I', data, 0x2A0))
            scene.put(SYS, 0x4B8, '2i', -1, -1)
            scene.put(SYS, 0x4C0, 'I', 1)
            cases.append(begin(scene, e, h, which))
    c.check(len(emitters) > 2000, 'the file has %d emitters' % len(emitters))
    run_cases(c, 'player', cases, [], [], tables=random_tables(rng))
