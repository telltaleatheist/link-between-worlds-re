"""Which actor an entry of a stage file is (docs/stages.md, "How an entry becomes an actor"): the lookup 0x003C79C0 and the
table 0x003C5604 fills, the original's code in Unicorn against ours (src/game/common/entry_actor.cpp) over the tables read
from the player's code.bin. Every 16-bit ID, every place, the first call (which fills the table) and later ones, and the
places outside the table. No number of the game's is written here.

The callers: 0x003C79C0 has one (0x0027B020, a halfword); 0x003C5604 has six, 0x0027B02C with that lookup's answer (so -1
too) and five with a place of their own (0x00371EC0, 0x00372014, 0x0059C6B0, 0x005B6378, 0x005DEC8C)."""
import os
import struct
import subprocess
import sys

import arm_original
import native
from check import test

ROOT = native.ROOT
BUILT = ['tests/objects/entry_actor_cli.cpp', 'src/game/common/entry_actor.cpp', 'src/game/common/game_tables.cpp',
         'src/game/common/not_ported.cpp']
SOURCES = BUILT + ['tests/differential/test_entry_actor.py', 'src/game/common/entry_actor.h', 'src/game/common/game_tables.h',
                   'src/game/common/not_ported.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/crt/arm_float.h',
                   'tests/native/quiet_faults.h']

LOOKUP, LOOKUP_SIZE, ACTOR, ACTOR_SIZE = 0x003C79C0, 96, 0x003C5604, 9148
WORD_BEFORE = 0x005A14A0   # the static initializer that sets the four words before the table
GUARD, TABLE, IDS = 0x0070C980, 0x0070C998, 0x0069E248
PLACES = 570               # 0x0070C998 to 0x0070D280, where the next object starts
END = TABLE + 4 * PLACES
# the words the two functions read as data: the first's two pools, the second's one
DATA = [(0x003C65A8, 0x003C6AD8), (0x003C760C, 0x003C79C0), (0x003C7A1C, 0x003C7A20)]
FAULTS = 91                # kExitOriginalFaults
MINUS_1 = 0xFFFFFFFF
_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('entry_actor_cli.exe' if sys.platform == 'win32' else 'entry_actor_cli')
        r = subprocess.run([native.compiler(), native.std_flag(), '-O2', '-Wall', '-ffp-contract=off', '-I' + str(ROOT / 'src')] +
                           [str(ROOT / s) for s in BUILT] + ['-o', str(path)], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('entry_actor_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def start(lines):
    env = dict(os.environ, ALBW_CODE_BIN=str(arm_original.code_bin_path()))
    return subprocess.run([str(exe())], input=''.join(l + '\n' for l in lines), capture_output=True, text=True, env=env, timeout=300)


def ours(lines):
    r = start(lines)
    out = r.stdout.splitlines()
    if r.returncode or len(out) != len(lines):
        raise RuntimeError('entry_actor_cli ended with %d after %d of %d: %s' % (r.returncode, len(out), len(lines), r.stderr[-300:]))
    return out


class Coverage:
    """Which instructions of a function ran, and which way each condition went."""

    def __init__(self, o, first, size):
        from unicorn import UC_HOOK_CODE
        self.o, self.first, self.size, self.ran, self.ways = o, first, size, set(), set()
        self.hook = o.uc.hook_add(UC_HOOK_CODE, self._step, None, first, first + size - 1)
        o.uc.ctl_flush_tb()   # code translated before the hook was there wouldn't call it

    def _step(self, uc, pc, _size, _user):
        self.ran.add(pc)
        cc = uc.mem_read(pc + 3, 1)[0] >> 4
        if cc < 14:
            f = uc.reg_read(arm_original.A.UC_ARM_REG_CPSR) >> 28
            n, z, c, v = f >> 3 & 1, f >> 2 & 1, f >> 1 & 1, f & 1
            held = [z, c, n, v, c and not z, n == v, n == v and not z][cc >> 1]
            self.ways.add((pc, bool(held) != bool(cc & 1)))

    def finish(self, c, what):
        self.o.uc.hook_del(self.hook)
        missed = []
        for pc in range(self.first, self.first + self.size, 4):
            if any(a <= pc < b for a, b in DATA):
                c.check(pc not in self.ran, '%s: 0x%08X is data, but it ran' % (what, pc))
            elif pc not in self.ran:
                missed.append('0x%08X never ran' % pc)
            elif self.o.read(pc + 3, 1)[0] >> 4 < 14:
                missed += ['0x%08X never %s' % (pc, w) for w, way in (('held', True), ('failed', False)) if (pc, way) not in self.ways]
        c.check(not missed, '%s: not covered: %s' % (what, '; '.join(missed[:12])))


@test('entry_place', sources=SOURCES)
def entry_place(c):
    """0x003C79C0 over every 16-bit ID, and some wider numbers."""
    o = arm_original.original()
    ids = list(range(0x10000)) + [0x10000, 0x10001, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFE, MINUS_1]
    table = struct.unpack('<%dH' % PLACES, o.read(IDS, 2 * PLACES))
    ids += [0x10000 | i for i in table]
    # the coverage on a few of them: the first place, both of a step, the last looked at, the one never looked at, none
    cov = Coverage(o, LOOKUP, LOOKUP_SIZE)
    for i in [table[k] for k in (0, 1, 2, 3, 4, PLACES - 3, PLACES - 2, PLACES - 1)]:
        o.call(LOOKUP, [i])
    cov.finish(c, '0x003C79C0')
    want = [o.call(LOOKUP, [i])[0] for i in ids]
    got = [int(x, 16) for x in ours(['p %x' % i for i in ids])]
    for i, w, g in zip(ids, want, got):
        c.check(w == g, 'the ID 0x%X: original %x, ours %x' % (i, w, g))
    c.check(sorted(w for w in want if w != MINUS_1) == list(range(PLACES - 1)), 'every place but the last is some ID\'s, once')
    c.check(want[table[PLACES - 1]] == MINUS_1, 'the table\'s last entry is never looked at')


@test('entry_actor', sources=SOURCES)
def entry_actor(c):
    """0x003C5604 over every place, first call and later ones, and the whole table it fills."""
    o = arm_original.original()
    region = (GUARD, END + 0x40 - GUARD)
    before = o.read(*region)
    try:
        _entry_actor(c, o)
    finally:
        o.write(region[0], before)


def _entry_actor(c, o):
    def fresh():   # the guard and the table as the program is loaded: all 0
        o.write(GUARD, bytes(4))
        o.write(TABLE, bytes(4 * PLACES))

    o.write(GUARD, bytes(END - GUARD))
    o.call(WORD_BEFORE)
    c.check(o.read(GUARD + 8, 16) == struct.pack('<4I', MINUS_1, MINUS_1, 0, 0), 'the words before the table after 0x005A14A0')
    places = [MINUS_1] + list(range(PLACES))
    got = [int(x, 16) for x in ours(['a %x' % p for p in places])]
    numbers = [int(x, 16) for x in ours(['t'])[0].split()]
    ids, actors = numbers[:PLACES], numbers[PLACES:]
    c.check(ids == list(struct.unpack('<%dH' % PLACES, o.read(IDS, 2 * PLACES))), 'our table of IDs is the original\'s')

    cov = Coverage(o, ACTOR, ACTOR_SIZE)
    for p, g in zip(places, got):   # each as the first call
        fresh()
        w = o.call(ACTOR, [p])[0]
        c.check(w == g, 'place %d, the first call: original %x, ours %x' % (p, w, g))
        filled = list(struct.unpack('<%dI' % PLACES, o.read(TABLE, 4 * PLACES)))
        c.check(filled == actors, 'place %d: the table the first call fills is ours: %s' % (p, [
            'place %d original %x ours %x' % (k, a, b) for k, (a, b) in enumerate(zip(filled, actors)) if a != b][:4]))
        c.check(o.read_u32(GUARD) == 1, 'place %d: the first call sets the guard' % p)
    for p, g in zip(places, got):   # later ones, the table standing
        w = o.call(ACTOR, [p])[0]
        c.check(w == g, 'place %d, a later call: original %x, ours %x' % (p, w, g))
    # a guard that is not 0 but whose lowest bit is clear (0x003C561C lets it past, 0x00100174 answers 0): no fill either
    o.write(GUARD, struct.pack('<I', 2))
    for p, g in zip(places, got):
        w = o.call(ACTOR, [p])[0]
        c.check(w == g, 'place %d, the guard 2: original %x, ours %x' % (p, w, g))
    c.check(o.read_u32(GUARD) == 2, 'and the guard is left alone')
    cov.finish(c, '0x003C5604')
    o.write(TABLE, bytes(4 * PLACES))
    o.write(GUARD, struct.pack('<I', 1))
    c.check(o.call(ACTOR, [0])[0] == 0 and o.read(TABLE, 4 * PLACES) == bytes(4 * PLACES), 'a later call does not fill')

    c.check(sum(a != 0 for a in actors) == 566 and len(set(actors)) == 567, '567 actors, 0 among them, each at one place')

    # outside the table: the original reads what lies there (words planted), ours stops
    fresh()
    o.call(ACTOR, [0])
    outside = {PLACES: END, PLACES + 1: END + 4, -2 & MINUS_1: TABLE - 8, -3 & MINUS_1: TABLE - 12}
    for i, at in enumerate(outside.values()):
        o.write(at, struct.pack('<I', 0x5A000000 + i))
    for i, p in enumerate(outside):
        c.check(o.call(ACTOR, [p])[0] == 0x5A000000 + i, 'place %x: the original reads the word there' % p)
    for p in (0x40000000, 0x80000000, 0xC0000000):   # the place times four wraps
        c.check(o.call(ACTOR, [p])[0] == actors[0], 'place %x: the original reads the first place\'s word' % p)
    for p in list(outside) + [0x40000000, 0x80000000, 0xC0000000, 0x7FFFFFFF]:
        r = start(['a %x' % p])
        c.check(r.returncode == FAULTS and not r.stdout and '003C7604' in r.stderr.upper(), 'place %x: ours stops (%d, %r)' % (p, r.returncode, r.stderr[-200:]))

    # the two together, as the loader calls them for an entry (0x0027B010 to 0x0027B038)
    entry = [0, 1, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000, MINUS_1, -2 & MINUS_1] + ids
    for i, g in zip(entry, ours(['e %x' % i for i in entry])):
        w = MINUS_1 if i >> 31 else o.call(ACTOR, [o.call(LOOKUP, [i & 0xFFFF])[0]])[0]
        c.check(int(g, 16) == w, 'the entry ID %x: original %x, ours %s' % (i, w, g))
    c.check(ours(['n 7f', 'n ad']) == ['ObjKinSta', 'MojHeartPiece'], 'the two actors the map asks for have those names')


@test('entry_actor_refused', sources=SOURCES)
def entry_actor_refused(c):
    """A code.bin whose rows can't be the game's is refused by loadGameTables (one that isn't the known release never gets
    there: code_bin_*)."""
    o = arm_original.original()
    literal, last = 0x003C65B0, 0x003C79BC   # the first and the last of the rows' literals
    word, other = o.read_u32(literal), o.read_u32(last)
    cases = [('m %x %x' % (literal, word), 1, 'nothing changed'),
             ('m %x %x' % (literal, other), 0, 'two places with one actor'),
             ('m %x 0' % literal, 0, 'a literal below the code'),
             ('m %x 90000000' % last, 0, 'a literal past the end'),
             ('m %x ffffffff' % last, 0, 'a literal at the end of the address space'),
             ('m %x 280' % word, 0, 'a number that is no actor\'s'),
             ('m %x ffffffff' % other, 0, 'a negative number'),
             ('s %x' % 0x2C79C0, 0, 'a code.bin cut short')]
    for (line, want, what), got in zip(cases, ours([x[0] for x in cases])):
        c.check(int(got) == want, '%s: %s' % (what, 'taken' if got == '1' else 'refused'))
