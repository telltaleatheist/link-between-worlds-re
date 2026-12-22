"""Where a way out of a room leads, and which rooms the menu's map leaves out (src/game/common/room_exit.cpp): the original's
code in Unicorn against ours. 0x0052138C runs whole; of 0x00455170 (the step of the map's mark of Link) and 0x00372798 (the
Rupee Rush man's step) only the pieces ported are compared, with what they call answered at once."""
import struct
import subprocess
import sys

import arm_original
import native
from check import test

ROOT = native.ROOT
BUILT = ['tests/objects/room_exit_cli.cpp', 'src/game/common/room_exit.cpp']
SOURCES = BUILT + ['tests/differential/test_room_exit.py', 'src/game/common/room_exit.h', 'src/game/common/object_00709df8.h',
                   'src/game/common/stage_file.h', 'tests/native/quiet_faults.h']
SCENE, MAP, LINK = 0x00709DF8, 0x0070C8E0, 0x0070FB60   # pointers to the game's objects
BX_LR = struct.pack('<I', 0xE12FFF1E)
_exe = []


def ours(lines):
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('room_exit_cli.exe' if sys.platform == 'win32' else 'room_exit_cli')
        r = subprocess.run([native.compiler(), native.std_flag(), '-O2', '-Wall', '-ffp-contract=off', '-I' + str(ROOT / 'src')] +
                           [str(ROOT / s) for s in BUILT] + ['-o', str(path)], capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('room_exit_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    r = subprocess.run([str(_exe[0])], input=''.join(l + '\n' for l in lines), capture_output=True, text=True, timeout=300)
    out = r.stdout.splitlines()
    if r.returncode or len(out) != len(lines):
        raise RuntimeError('room_exit_cli ended with %d after %d of %d: %s' % (r.returncode, len(out), len(lines), r.stderr[-300:]))
    return out


class Machine:
    """The shared original with memory put back after the test, functions answered at once, and each instruction of
    [first, end) noted: whether it ran and which way its condition went."""

    def __init__(self, first, end):
        from unicorn import UC_HOOK_CODE
        self.o, self.first, self.end, self.ran, self.ways, self.saved = arm_original.original(), first, end, set(), set(), []
        self.hook = self.o.uc.hook_add(UC_HOOK_CODE, self._step, None, first, end - 1)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.o.uc.hook_del(self.hook)
        for at, data in reversed(self.saved):
            self.o.write(at, data)
        self.o.uc.ctl_flush_tb()

    def put(self, at, data):
        self.saved.append((at, self.o.read(at, len(data))))
        self.o.write(at, data)
        self.o.uc.ctl_flush_tb()

    def block(self, size):
        at = self.o.alloc(size)
        self.put(at, bytes(size))
        return at

    def _step(self, uc, pc, _size, _user):
        self.ran.add(pc)
        cc = uc.mem_read(pc + 3, 1)[0] >> 4
        if cc < 14:
            f = uc.reg_read(arm_original.A.UC_ARM_REG_CPSR) >> 28
            n, z, c, v = f >> 3 & 1, f >> 2 & 1, f >> 1 & 1, f & 1
            held = [z, c, n, v, c and not z, n == v, n == v and not z][cc >> 1]
            self.ways.add((pc, bool(held) != bool(cc & 1)))

    def covered(self, c, waived=()):
        missed = []
        for pc in range(self.first, self.end, 4):
            if pc not in self.ran:
                missed.append((pc, 'never ran'))
            elif self.o.read(pc + 3, 1)[0] >> 4 < 14:
                missed += [(pc, 'never ' + w) for w, way in (('held', True), ('failed', False)) if (pc, way) not in self.ways]
        c.check(sorted(missed) == sorted(waived), 'not covered, or waived and covered: %s' % sorted(set(missed) ^ set(waived)))


def room(b):
    """a room's four members as room_exit_cli prints them"""
    return '%x %x %x %x' % struct.unpack('<B3xIHB', b[:11])


@test('exit_room', sources=SOURCES)
def exit_room(c):
    """0x0052138C: the exit's numbers at both ends of their widths, and every kind."""
    edge = [0, 1, 0x7F, 0x80, 0xFF, 0x100, 0x7FFF, 0x8000, 0xFFFE, 0xFFFF]
    cases = [(a, k, n) for a in edge for k in edge for n in edge] + [(3, k, 5) for k in range(0x200)]
    got = ours(['x %x %x %x' % x for x in cases])
    with Machine(0x0052138C, 0x005213D4) as m:
        actor, out = m.block(0x60), m.block(12)
        for (a, k, n), g in zip(cases, got):
            m.o.write(actor + 0x2C, struct.pack('<H', a))       # an actor keeps its record from +4 on
            m.o.write(actor + 0x42, struct.pack('<HH', k, n))
            m.o.write(out, b'\x55' * 12)
            r = m.o.call(0x0052138C, [actor, out])[0]
            w = '%x %s' % (r, room(m.o.read(out, 12)))
            c.check(w == g, 'entrance %x, kind %x, number %x: original %s, ours %s' % (a, k, n, w, g))
        m.covered(c)


@test('map_leaves_out', sources=SOURCES)
def map_leaves_out(c):
    """0x00455170 in every kind of room: whether the mark takes Link's place."""
    cases = [(k, n) for k in range(0x100) for n in list(range(0x40)) + [0x7FFFFFFF, 0x80000000, 0xFFFFFFFF]]
    got = ours(['m %x %x' % x for x in cases])
    with Machine(0x0045518C, 0x00455210) as m:
        mark, scene, link, place, part, other = m.block(0xE0), m.block(0x20), m.block(0x20), m.block(12), m.block(0x80), m.block(0x80)
        m.put(0x0012C85C, BX_LR)                                # the step's end, not looked at
        m.put(SCENE, struct.pack('<I', scene))
        m.put(LINK, struct.pack('<I', link))
        m.put(m.o.read_u32(0x00556E60), struct.pack('<I', other))
        m.o.write(link + 0x14, struct.pack('<I', part))
        m.o.write(link + 0x1C, struct.pack('<I', place))
        m.o.write(place, struct.pack('<3f', 1, 2, 3))
        m.o.write(mark + 0x4C, struct.pack('<I', mark + 0x48))   # an empty list
        m.o.write(mark + 0xB8, b'\1')
        for (k, n), g in zip(cases, got):
            m.o.write(scene + 0x18, struct.pack('<B3xI', k, n))
            m.o.write(mark + 0xBC, bytes(12))
            m.o.call(0x00455170, [mark])
            at = m.o.read(mark + 0xBC, 12)
            c.check(at in (bytes(12), struct.pack('<3f', 1, 2, 3)), 'the mark takes the place whole or not at all')
            w = '1' if at == bytes(12) else '0'
            c.check(w == g, 'kind %x, number %x: original %s, ours %s' % (k, n, w, g))
        # only the kinds 0 and 1 pass the two tests before 0x004551C0: 2 to 5 and 0x16 to 0x1A leave at 0x004551BC, the rest at 0x0045519C
        m.covered(c, waived=[(0x004551CC, 'never failed'), (0x004551D0, 'never ran')])
    c.check(got.count('0') == 2 * 67 - 9, 'the two worlds\' fields but nine rooms, and nothing else')


@test('rupee_rush_room', sources=SOURCES)
def rupee_rush_room(c):
    """0x00372798 with its byte +0x989 at 1: the room it hands to 0x004EF418."""
    from unicorn import UC_HOOK_CODE
    cases = [(k, s) for k in range(0x100) for s in (0, 1, 9, 10, 11, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF)]
    got = ours(['r %x %x' % x for x in cases])
    handed = []
    with Machine(0x0037282C, 0x003728A0) as m:
        man, scene = m.block(0xA00), m.block(0x20)
        m.put(0x004AB708, BX_LR)
        m.put(0x004EF418, BX_LR)
        m.put(SCENE, struct.pack('<I', scene))
        m.put(MAP, struct.pack('<I', scene))
        hook = m.o.uc.hook_add(UC_HOOK_CODE, lambda uc, *_: handed.append(bytes(uc.mem_read(uc.reg_read(arm_original.A.UC_ARM_REG_R1), 12))),
                               None, 0x004EF418, 0x004EF418)
        try:
            for (k, s), g in zip(cases, got):
                del handed[:]
                m.o.write(man + 0x989, b'\1')
                m.o.write(man + 0x998, struct.pack('<I', s))
                m.o.write(scene + 0x18, struct.pack('<B', k))
                m.o.call(0x00372798, [man])
                w = [room(h) for h in handed]
                c.check(w == [g], 'kind %x, +0x998 %x: original %s, ours %s' % (k, s, w, g))
        finally:
            m.o.uc.hook_del(hook)
        m.covered(c)
