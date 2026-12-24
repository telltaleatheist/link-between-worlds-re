"""Differential tests of the effect system's per-frame work (src/game/effect/effect_frame.cpp; docs/effects.md, "Each
frame"): the original's machine code in Unicorn and ours (tests/assets/effect_frame_cli.cpp) on the same made-up
scene of a system, emitter sets, emitters, their data, curves and particles at fixed addresses, after which every
member we model of every system, set, emitter and particle is compared byte for byte (tests/objects/block_compare.py),
with the calls the stand-ins logged and the errno the curves' fmodf leaves. The original must write nothing in the
scene outside those members.

The emission shapes (the table at 0x007162E8; tested in test_effect_emit.py, where effect_update_shapes runs the frame
over the real ones) stand in on both sides here: each logs its emitter and position and takes the next (calls so far
mod 3) particles of the scene's free pool onto the emitter's first list. The
heap object of an emitter's record logs each block given back.

  effect_frame_lists     releasing particles (0x003EA528, through 0x003EA524 too), unlinking sets (0x003F7BE8) and
                         stopping emitters (0x003F7B0C, with 0x003F3544), on lists of every shape
  effect_frame_ended     a whole set ended at once (0x003F7FA0, 0x003F7FB0), its emitters and others in it
  effect_frame_place     a set's matrix given (0x003E6DD4), of every kind of axis, and its own given back to it
  effect_frame_matrices  the curves and matrices (0x003F4750) and the jitter (0x0011410C)
  effect_frame_update    the emitter's frame (0x003F77B4) up to six frames running, and the emission by distance
                         (0x003F44EC) alone
"""
import os
import random
import struct
import subprocess
import sys
import zlib

import arm_original
import native
import check
from check import test

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))
import block_compare  # noqa: E402
import objects_run  # noqa: E402  (the condition test and the literal finder)

ROOT = native.ROOT
SRC = ['tests/differential/test_effect_frame.py', 'tests/assets/effect_frame_cli.cpp', 'tests/objects/block_image.h',
       'tests/objects/block_compare.py', 'tests/objects/effect_visits.h', 'src/game/effect/effect_data.h', 'src/game/effect/effect_frame.h', 'src/game/effect/effect_frame.cpp',
       'src/game/effect/effect_system.h', 'src/game/effect/effect_system.cpp', 'src/game/effect/effect_tables.h',
       'src/game/sdk/gr_vertex.h',
       'src/game/effect/effect_tables.cpp', 'src/game/effect/effect_heap.h', 'src/game/engine/mtx_math.h',
       'src/game/engine/mtx_math.cpp', 'src/game/crt/float_to_s64.h', 'src/game/crt/float_to_s64.cpp',
       'src/crt/arm_float.h', 'src/crt/arm_arith.h', 'src/crt/arm_int.h', 'src/crt/arm_mathf.h',
       'src/crt/arm_mathf_tables.h', 'src/crt/arm_mul_fz.h', 'src/crt/game_sine.h',
       'src/platform/system/float_mode.h', 'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/game/common/game_tables.cpp',
       'tests/objects/game_tables_env.h']

UPDATE, DISTANCE, ANIMATE, JITTER, KILL, UNLINK_SET, RELEASE, RELEASE_NOP, RECORD, CURVE, MUL = (
    0x003F77B4, 0x003F44EC, 0x003F4750, 0x0011410C, 0x003F7B0C, 0x003F7BE8, 0x003EA528, 0x003EA524, 0x003F3544,
    0x003F42A4, 0x00114E74)
TAKE, LINK, START, START_SIMPLE, EFFECT_RANDOM_FN = 0x003F856C, 0x003E8698, 0x003E728C, 0x003E8730, 0x00112388
START_SET = 0x003F80EC
END_SET, END_SET_OF = 0x003F7FA0, 0x003F7FB0
PLACE = 0x003E6DD4
INVERTING = (0x003EBB60, 0x003EC100, 0x003ECC68)   # the fields that take an emitter's inverse
SHAPE_FNS = {0: 0x003E83AC, 1: 0x003E90EC, 3: 0x003EAA88, 4: 0x003E9470, 7: 0x003EAE54, 8: 0x003EA164,
             9: 0x003EB748, 11: 0x003E9B28, 12: 0x003EEC6C, 14: 0x003EA664, 2: 0x003EC2CC, 5: 0x003EC6A4,
             6: 0x003ECD88, 10: 0x003EE804, 13: 0x003EBE38}   # the shapes
SIZES = {UPDATE: 856, DISTANCE: 404, ANIMATE: 760, JITTER: 1204, KILL: 220, UNLINK_SET: 144, RELEASE: 316,
         RELEASE_NOP: 4, RECORD: 100, CURVE: 312, MUL: 228, TAKE: 148, LINK: 152, START: 4384, START_SIMPLE: 2492,
         EFFECT_RANDOM_FN: 12, START_SET: 356, END_SET: 16, END_SET_OF: 316, PLACE: 388, 0x003E83AC: 748, 0x003E90EC: 900, 0x003E9470: 1712,
         0x003E9B28: 1596, 0x003EEC6C: 696, 0x003EAA88: 972, 0x003EAE54: 1808, 0x003EA164: 960,
         0x003EB748: 1048, 0x003EA664: 932, 0x003EC2CC: 984, 0x003EC6A4: 1264, 0x003ECD88: 1276,
         0x003EE804: 1128, 0x003EBE38: 712}   # docs/port-inventory.tsv
SHAPES = 0x007162E8
LAST_SYSTEM, ERRNO = 0x00716288, 0x007A9140
DRAW, RENDERER = 0x00716238, 0x00716270

BASE = arm_original.HEAP + 0x200000
SPAN = 0x20000
SYS = BASE
SETS = [BASE + 0x1000 + 0x5880 * i for i in range(3)]
EMIS = [BASE + 0x12000 + 0x2B0 * i for i in range(5)]
DATS = [BASE + 0x14000 + 0x900 * i for i in range(5)]
RATES = [BASE + 0x17000 + 0x10 * i for i in range(5)]
OWNS = [BASE + 0x17800 + 0x288 * i for i in range(3)]   # the sets emitters are in; SETS are those particles start
CURVES = BASE + 0x18000          # 0x100 bytes each
OFFS = [BASE + 0x1B000 + 0x100 * i for i in range(3)]
PARS = [BASE + 0x1C000 + 0x158 * i for i in range(24)]
ALPHAS = [BASE + 0x1E100 + 0x10 * i for i in range(24)]
SCALES = [BASE + 0x1E300 + 0x18 * i for i in range(24)]
ANIMS = BASE + 0x1E600           # 0x200 bytes
HEAP_OBJ, HEAP_VT = BASE + 0x1F000, BASE + 0x1F010
HND_VT = BASE + 0x1F020          # an emitter's +0xD4 object's virtual table: +0xC answers the object's +4
HNDS = [BASE + 0x1F040 + 0x24 * i for i in range(4)]
ROOM, ROOM_SPAN = BASE + 0x40000, 0x20000   # more commands than the scene has a place for
TABLES = BASE + SPAN             # the two tables of random vectors, 0x1800 bytes each (not watched: only read)
KIND_SIZE = {'sys': 0x4F8, 'set': 0x5880, 'own': 0x288, 'emi': 0x2B0, 'dat': 0x900, 'rate': 0x10, 'par': 0x158, 'pa': 0x10,
             'ps': 0x18, 'heap': 4, 'hnd': 0x24, 'shd': 0x10, 'prm': 4, 'rnd': 0x97C}
PRINTED = ('sys', 'set', 'own', 'emi', 'par', 'pa', 'ps', 'hnd', 'cmd')
VECTORS, DIRECTIONS, WEIGHTS = 0x00716454, 0x00716458, 0x007162C0
EFFECT_RANDOM = 0x007A3548
ZEROS_GUARD, ZEROS = 0x007270E0, 0x007270E4
# what effect_frame_cli compiles: this module's tests are fingerprinted over all of it (check.build)
BUILT = check.build('tests/differential/test_effect_frame.py', ['tests/assets/effect_frame_cli.cpp'] +
                    native.game_sources() + ['src/platform/audio/seq_math.cpp', 'src/platform/assets/bch_lists.cpp', 'src/platform/assets/bch_view.cpp',
                     'src/platform/gfx/combiner/combiner.cpp', 'src/platform/gfx/record/file_lists.cpp'])
ZEROS3_GUARD, ZEROS3 = 0x007270EC, 0x007AF274   # 0x003E83AC's and 0x003F80EC's static zeros (a Vec3)
IDENTITY_GUARD, IDENTITY = 0x007270F4, 0x007AF2A4   # 0x003F4E98's static identity (a 3x4 matrix)
_exe, _layout = [], {}


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('effect_frame_cli.exe' if sys.platform == 'win32' else 'effect_frame_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-ffp-contract=off', '-fno-fast-math', '-ffp-model=strict',
               '-Wall', '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('effect_frame_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def layout():
    """Which bytes of each printed kind ours models: the marks its image writes."""
    if not _layout:
        r = subprocess.run([str(exe())], input='layout\n', capture_output=True, text=True, timeout=60)
        for part in r.stdout.split():
            kind, marks = part.split(':')
            _layout[kind] = [i for i, m in enumerate(marks) if m == '1']
    return _layout


def bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


ODD = [0x7F800000, 0xFF800000, 0x7FC00000, 0xFFC00001, 0x80000000, 0x00000000, 0x00000001, 0x807FFFFF,
       0x7F7FFFFF, 0xFF7FFFFF, 0x00800000]
# For the emission by distance: odd values that keep its count of emissions small (an infinite or huge distance, or a
# step of the smallest normal, gives 2^31 - 1 of them, as many in the original).
SAFE_ODD = [0x7FC00000, 0xFFC00001, 0x80000000, 0x00000000, 0x00000001, 0x807FFFFF, 0xBF800000]


class Scene:
    """Objects at 3DS addresses: {address: [kind, bytearray]}."""

    def __init__(self, rng):
        self.rng, self.objs, self.pool, self.last = rng, {}, [], 0
        self.next_curve = CURVES
        self.arg = None      # the particle (link, start, simple) or the kind (take)
        self.erand = None    # the effect random's four words
        self.guard = 1       # the word of the guard of the static zeros at 0x007270E4
        self.entry = None    # (address, arguments) of a function run() has no name for
        self.then = None     # and of one called after each call of it, unless that stopped the emitter
        self.after = None    # and what the original's side does after that one, given it and the answer (ours does the same)
        self.answers = False # whether its answer is compared
        self.summed = 0      # the room for commands whose CRC-32 is compared after each call
        self.words = []      # and what ours is told of it, on the line
        self.draw = None     # the 14 words at 0x00716238, answered after the call
        self.renderer = 0    # the renderer at 0x00716270
        self.guard3 = 1      # the word of the guard of the static zeros at 0x007AF274
        self.guard4 = 1      # and of the static identity at 0x007AF2A4

    def add(self, kind, at, size=None):
        self.objs[at] = [kind, bytearray(size if size is not None else KIND_SIZE[kind])]
        return at

    def put(self, at, off, fmt, *vals):
        struct.pack_into('<' + fmt, self.objs[at][1], off, *vals)

    def get(self, at, off, fmt='I'):
        return struct.unpack_from('<' + fmt, self.objs[at][1], off)[0]

    def f(self, lo=-10.0, hi=10.0, odd=0.05, odds=ODD):
        """A float's bits: mostly in [lo, hi], now and then an odd one."""
        if self.rng.random() < odd:
            return self.rng.choice(odds)
        return bits(self.rng.uniform(lo, hi))

    def curve(self, target=None):
        rng = self.rng
        n = rng.choice([0, 1, 2, 3, 5])
        t, keys = rng.uniform(-3, 3), []
        for _ in range(n):
            t += 0 if rng.random() < 0.1 else rng.uniform(0, 40)
            keys.append((bits(t), self.f(-5, 5)))
        loop = rng.choice([0, 0, 1])
        if loop and n and rng.random() < 0.1:
            keys[-1] = (0, keys[-1][1])
        body = struct.pack('<5I', n, rng.choice([0, 1, 1, 2]), target if target is not None else rng.randrange(25),
                           loop, 0) + b''.join(struct.pack('<2I', a, b) for a, b in keys)
        at = self.next_curve
        self.next_curve += 0x100
        self.objs[at] = ['crv', bytearray(body)]
        return at

    def line(self, fn, target, times=1):
        parts = [fn, '%x' % target]
        for at, (kind, b) in sorted(self.objs.items()):
            parts.append('%s@%x=%s' % (kind, at, '/'.join('%x:%s' % (o, c.hex()) for o, c in
                                                                 (chunks(b) if kind not in ('cmd', 'raw') else [(0, bytes(b))]))))
        if self.last:
            parts.append('last=%x' % self.last)
        parts.append('pool=' + ','.join('%x' % p for p in self.pool))
        parts.append('times=%d' % times)
        if self.arg is not None:
            parts.append('arg=%x' % (self.arg & 0xFFFFFFFF))
        if self.erand is not None:
            parts.append('erand=' + ','.join('%x' % w for w in self.erand))
        if self.draw is not None:
            parts.append('draw=' + ','.join('%x' % w for w in self.draw))
            parts.append('renderer=%x' % self.renderer)
        if self.summed:
            parts.append('sum=1')
        parts += self.words
        return ' '.join(parts)


def chunks(b):
    """The nonzero runs of b (gaps under 16 bytes joined)."""
    out, i, n = [], 0, len(b)
    while i < n:
        if not b[i]:
            i += 1
            continue
        j, gap = i, 0
        while j < n and gap < 16:
            gap = gap + 1 if not b[j] else 0
            j += 1
        end = j - gap
        out.append((i, bytes(b[i:end])))
        i = end
    return out


class Original:
    """The original's side: the scene written, the function run, the scene read back."""

    def __init__(self, cover_starts, stand_ins=True):
        from unicorn import UC_HOOK_CODE
        from unicorn import arm_const as A
        self.o = o = arm_original.original()
        self.A = A
        self.calls, self.pool, self.pool_next, self.shape_calls = [], [], 0, 0
        self.free_stub = o.stub([0xE12FFF1E], slot=0)   # bx lr
        self.kind_stub = o.stub([0xE5900004, 0xE12FFF1E], slot=1)   # ldr r0, [r0, #4]; bx lr
        self.hooks = []
        # The functions a system's eight words may name in a scene (1 to 8 there): each logs its emitter and writes a word.
        self.slot_stub = [o.stub([0xE12FFF1E], slot=2 + i) for i in range(2)]
        for a in self.slot_stub:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._slot, None, a, a))
        shapes = struct.unpack('<15I', o.read(SHAPES, 60))
        for i, a in enumerate(shapes):
            if stand_ins:
                self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._shape(i), None, a, a))
        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._free, None, self.free_stub, self.free_stub))
        # The stack 0x003E728C finds below it: zeros, as ours has, on every call (a shape starts several particles in a
        # row; docs/fixes.md, the stack under 0x003E728C's inverse). The fields that take the inverse too.
        for a in (START, *INVERTING):
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._clear_stack, None, a, a))
        self.watch = block_compare.BlockWatch(o.uc, [(BASE, SPAN), (ROOM, ROOM_SPAN)])
        self.cover = Coverage(o, cover_starts)
        o.uc.ctl_flush_tb()

    def close(self):
        if getattr(self, 'old_tables', None):
            self.w32(VECTORS, self.old_tables[0])
            self.w32(DIRECTIONS, self.old_tables[1])
            self.w32(WEIGHTS, self.old_tables[2])
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()

    def u32(self, a):
        return self.o.read_u32(a)

    def w32(self, a, v):
        self.o.write(a, struct.pack('<I', v & 0xFFFFFFFF))

    def _ret(self, uc):
        uc.reg_write(self.A.UC_ARM_REG_PC, uc.reg_read(self.A.UC_ARM_REG_LR))

    def _clear_stack(self, uc, pc, size, user):
        sp = uc.reg_read(self.A.UC_ARM_REG_SP)
        uc.mem_write(sp - 0x400, bytes(0x400))

    def _slot(self, uc, pc, size, user):
        e, at = struct.unpack('<2I', self.o.read(uc.reg_read(self.A.UC_ARM_REG_R0), 8))
        n = self.slot_stub.index(pc) + 1
        self.calls.append('K%x,%x' % (n, e))
        self.w32(at, 0x51070000 | n)
        uc.reg_write(self.A.UC_ARM_REG_R0, at + 4)
        self._ret(uc)

    def _free(self, uc, pc, size, user):
        self.calls.append('F%x' % uc.reg_read(self.A.UC_ARM_REG_R1))
        self._ret(uc)

    def _shape(self, index):
        def hook(uc, pc, size, user):
            e = uc.reg_read(self.A.UC_ARM_REG_R0)
            u, w = self.u32, self.w32
            self.calls.append('S%x,%x,%x,%x,%x' % (index, e, u(e + 0x30), u(e + 0x40), u(e + 0x50)))
            n = self.shape_calls % 3
            self.shape_calls += 1
            for _ in range(n):
                if self.pool_next >= len(self.pool):
                    break
                p = self.pool[self.pool_next]
                self.pool_next += 1
                head = u(e + 0xDC)
                w(p + 0x13C, 0)
                w(p + 0x140, head)
                if head:
                    w(head + 0x13C, p)
                else:
                    w(e + 0xE4, p)
                w(e + 0xDC, p)
                w(e + 0xC, u(e + 0xC) + 1)
                w(p + 0x144, e)
                w(p + 0x14C, 0)
                w(p + 0x148, 0)
                w(p + 0x138, u(e + 0xD8))
                for k in range(3):
                    w(p + 8 + 4 * k, u(e + 0x30 + 0x10 * k))
            self._ret(uc)
        return hook

    def tables(self, vectors, directions, weights=None):
        """The two tables of random vectors (bytes) put in place, and the 128 weights, the old pointers kept for close()."""
        self.old_tables = (self.u32(VECTORS), self.u32(DIRECTIONS), self.u32(WEIGHTS))
        if weights:
            self.o.write(TABLES + 0x3000, weights)
            self.w32(WEIGHTS, TABLES + 0x3000)
        self.o.write(TABLES, vectors)
        self.o.write(TABLES + 0x1800, directions)
        self.w32(VECTORS, TABLES)
        self.w32(DIRECTIONS, TABLES + 0x1800)

    def run(self, scene, fn, target, times=1):
        o = self.o
        o.write(BASE, bytes(SPAN))
        # The stack the function finds: zeros, as ours has (docs/fixes.md, the stack under 0x003E728C's inverse).
        o.write(arm_original.STACK_TOP - 0x1000, bytes(0x1000))
        self.w32(ZEROS_GUARD, scene.guard)
        o.write(ZEROS, bytes(8))
        self.w32(ZEROS3_GUARD, scene.guard3)
        o.write(ZEROS3, bytes(12))
        self.w32(IDENTITY_GUARD, scene.guard4)
        o.write(IDENTITY, struct.pack('<12f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0) if scene.guard4 else bytes(48))
        if scene.erand is not None:
            o.write(EFFECT_RANDOM, struct.pack('<4I', *scene.erand))
        for at, (kind, b) in scene.objs.items():
            o.write(at, bytes(b))
        o.write(HEAP_VT, struct.pack('<4I', 0, 0, 0, self.free_stub))
        o.write(HND_VT, struct.pack('<4I', 0, 0, 0, self.kind_stub))
        self.w32(LAST_SYSTEM, scene.last)
        if scene.draw is not None:
            o.write(DRAW, struct.pack('<14I', *scene.draw))
            self.w32(RENDERER, scene.renderer)
            for at, (kind, b) in scene.objs.items():
                for i in range(8 if kind == 'sys' else 0):
                    n = self.u32(at + 0x4C0 + 4 * i)
                    self.w32(at + 0x4C0 + 4 * i, self.slot_stub[n - 1] if n else 0)
        self.w32(ERRNO, 0)
        self.calls, self.pool, self.pool_next, self.shape_calls = [], list(scene.pool), 0, 0
        args = {'release': lambda: [target], 'release0': lambda: [target], 'unlinkset': lambda: [scene.last, target],
                'kill': lambda: [scene.last, target], 'animate': lambda: [0, target], 'jitter': lambda: [target],
                'distance': lambda: [0, self.u32(target + 0xD8), target], 'update': lambda: [scene.last, target],
                'take': lambda: [target, scene.arg], 'link': lambda: [target, scene.arg],
                'start': lambda: [target, scene.arg], 'simple': lambda: [target, scene.arg],
                'shape': lambda: [target]}
        addr = {'release': RELEASE, 'release0': RELEASE_NOP, 'unlinkset': UNLINK_SET, 'kill': KILL,
                'animate': ANIMATE, 'jitter': JITTER, 'distance': DISTANCE, 'update': UPDATE, 'take': TAKE,
                'link': LINK, 'start': START, 'simple': START_SIMPLE,
                'shape': SHAPE_FNS.get(scene.arg)}.get(fn) or scene.entry[0]
        self.watch.clear()
        self.watch.start()
        try:
            for n in range(times):
                if n and self.u32(target + 0x20) == 0xFFFFFFFF:
                    break
                r = o.call(addr, scene.entry[1] if scene.entry else args[fn]())
                if scene.then:
                    if self.u32(target + 0x20) == 0xFFFFFFFF:
                        break
                    r = o.call(*scene.then)
                if fn in ('take', 'shape'):
                    self.calls.append('P%x' % r[0])
                elif scene.answers:
                    self.calls.append('A%x' % r[0])
                if scene.after:
                    scene.after(self, r[0])
                if scene.summed:
                    self.calls.append('C%x' % zlib.crc32(o.read(scene.summed, len(scene.objs[scene.summed][1]))))
        finally:
            self.watch.stop()
        if scene.draw is not None:
            d = struct.unpack('<14I', o.read(DRAW, 56))
            self.calls.append('D' + ','.join('%x' % d[i] for i in (0, 1, 2, 3, 4, 5, 6, 12, 13)))
        if scene.erand is not None:
            self.calls.append('R%x,%x,%x,%x' % struct.unpack('<4I', o.read(EFFECT_RANDOM, 16)))
        lay = layout()
        pieces, modeled = [], set()
        for at, (kind, b) in sorted(scene.objs.items()):
            if kind not in PRINTED:
                continue
            offs = lay[kind] if kind != 'cmd' else range(len(b))
            end = max(offs) + 1
            data = bytearray(end)
            marks = ['0'] * end
            mem = o.read(at, end)
            for i in offs:
                data[i] = mem[i]
                marks[i] = '1'
                modeled.add(at + i)
            pieces.append('B%x:%s:%s' % (at, data.hex(), ''.join(marks)))
        stray = sorted(a for a in self.watch.written if a not in modeled)
        errno = struct.unpack('<i', o.read(ERRNO, 4))[0]
        return ' '.join(self.calls) or '-', errno, ' '.join(pieces), stray


class Coverage:
    """Which instructions of the original's functions ran, and whether each condition held and failed."""

    def __init__(self, o, starts):
        from unicorn import UC_HOOK_CODE
        from unicorn import arm_const as A
        self.o, self.code = o, arm_original.code_bin_path().read_bytes()
        self.ranges = [(a, SIZES[a]) for a in starts]
        self.seen = {}
        code = self.code

        def on_code(uc, pc, sz, user):
            e = self.seen.setdefault(pc, [0, 0, 0])
            e[0] += 1
            cc = struct.unpack_from('<I', code, pc - 0x100000)[0] >> 28
            if cc < 14:
                f = uc.reg_read(A.UC_ARM_REG_CPSR) >> 28
                e[1 if objects_run._cond(cc, bool(f & 8), bool(f & 4), bool(f & 2), bool(f & 1)) else 2] += 1

        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in self.ranges]

    def check(self, c, name, waive):
        for h in self.hooks:
            self.o.uc.hook_del(h)
        self.o.uc.ctl_flush_tb()
        waived = {(pc, k) for reason, items in waive for pc, k in items}
        missing = []
        for a, n in self.ranges:
            lits = objects_run._literal_words(self.code, a, a + n)
            for pc in range(a, a + n, 4):
                if pc in lits:
                    continue
                e = self.seen.get(pc)
                if not e:
                    if (pc, 'run') not in waived:
                        missing.append('%08X never ran' % pc)
                    continue
                if struct.unpack_from('<I', self.code, pc - 0x100000)[0] >> 28 < 14:
                    if not e[1] and (pc, 'held') not in waived:
                        missing.append('%08X condition never held' % pc)
                    if not e[2] and (pc, 'failed') not in waived:
                        missing.append('%08X condition never failed' % pc)
        c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing)))


def run_cases(c, name, cases, cover_starts, waive, tables=None, stand_ins=True):
    """cases: [(scene, fn, target, times)]. Both sides run each; every difference is a failed check. tables: the two
    tables of random vectors (bytes) and, where they are read, the 128 weights, for both sides. stand_ins: the shapes stand in on both sides; off, both run the
    game's own. The original's answers are returned."""
    orig = Original(cover_starts, stand_ins)
    if tables:
        orig.tables(*tables)
    try:
        theirs = [orig.run(s, fn, t, n) for s, fn, t, n in cases]
    finally:
        orig.close()
    orig.cover.check(c, name, waive)
    lines = [s.line('release' if fn == 'release0' else fn, t, n) for s, fn, t, n in cases]
    if tables:
        lines.insert(0, 'tables ' + ' '.join(t.hex() for t in tables))
    if not stand_ins:
        lines.insert(0, 'shapes')
    r = subprocess.run([str(exe())], input=''.join(l + '\n' for l in lines), capture_output=True, text=True,
                       timeout=1200)
    c.check(r.returncode == 0, '%s: effect_frame_cli stopped with %d: %s' % (name, r.returncode, r.stderr[-500:]))
    ours = r.stdout.splitlines()
    c.check(len(ours) == len(cases), '%s: ours answered %d of %d' % (name, len(ours), len(cases)))
    bad = 0
    for i, ((calls, errno, pieces, stray), line) in enumerate(zip(theirs, ours)):
        g_calls, g_errno, g_pieces = line.split(' ', 2)
        what = '%s case %d (%s %x)' % (name, i, cases[i][1], cases[i][2])
        ok = calls.replace(' ', ';') == g_calls and str(errno) == g_errno and not stray
        if not ok or block_compare._parse(pieces) != block_compare._parse(g_pieces):
            bad += 1
            if bad <= 6:
                c.check(calls.replace(' ', ';') == g_calls, '%s: calls: original %s, ours %s' % (what, calls, g_calls))
                c.check(str(errno) == g_errno, '%s: errno: original %d, ours %s' % (what, errno, g_errno))
                c.check(not stray, '%s: the original wrote outside the modeled members: %s'
                        % (what, ', '.join(where(cases[i][0], a) for a in stray[:6])))
                block_compare.compare(c, what, pieces, g_pieces)
    c.check(not bad, '%s: %d of %d cases differ' % (name, bad, len(cases)))
    return theirs


def where(scene, a):
    for at, (kind, b) in scene.objs.items():
        if at <= a < at + max(len(b), KIND_SIZE.get(kind, 0)):
            return '%s %x +0x%x' % (kind, at, a - at)
    return '%x' % a


# --- scenes ---

def matrix(scene, at, off):
    rng = scene.rng
    for k in range(12):
        scene.put(at, off + 4 * k, 'I', scene.f(-2, 2, 0.02) if k % 4 != 3 else scene.f(-100, 100, 0.02))


def system(scene):
    scene.add('sys', SYS)
    scene.last = SYS
    scene.put(SYS, 0x328, 'i', scene.rng.randint(0, 0x7F))
    scene.put(SYS, 0x474, 'i', scene.rng.randint(0, 8))


def link(scene, items, head_at, prev_off, next_off):
    """items linked in order onto the list whose head is at head_at (an (object, offset) pair)."""
    for i, it in enumerate(items):
        scene.put(it, prev_off, 'I', items[i - 1] if i else 0)
        scene.put(it, next_off, 'I', items[i + 1] if i + 1 < len(items) else 0)
    if items:
        scene.put(head_at[0], head_at[1], 'I', items[0])


def sets(scene, n, groups=4):
    """n sets that particles started, on the system's lists, and as many that emitters are in (OWNS)."""
    rng = scene.rng
    made = []
    by_group = {}
    for i in range(n):
        s = scene.add('set', SETS[i])
        g = rng.randrange(groups)
        scene.put(s, 0x5810, 'i', g)
        own = scene.add('own', OWNS[i])
        scene.put(own, 0, 'I', SYS)
        scene.put(own, 4, 'i', rng.choice([1, 1, 2, 3]))
        if rng.random() < 0.8:   # in use: some emitter data
            if DATS[4] not in scene.objs:
                scene.add('dat', DATS[4])
            scene.put(s, 0x5814, 'I', DATS[4])
        matrix(scene, own, 0x19C)
        matrix(scene, own, 0x1CC)
        scene.put(own, 0x260, 'i', rng.choice([0, 0, 3, -2, 50]))
        scene.put(own, 0x280, 'B', rng.choice([0, 0, 1]))
        nofs = rng.choice([0, 0, 1, 2, 3])
        scene.put(own, 0x270, 'i', nofs if rng.random() > 0.05 else -1)
        if nofs:
            scene.objs[OFFS[i]] = ['off', bytearray(struct.pack('<%dI' % (3 * nofs),
                                                                *[scene.f(-5, 5, 0.03) for _ in range(3 * nofs)]))]
            scene.put(own, 0x274, 'I', OFFS[i])
        by_group.setdefault(g, []).append(s)
        made.append(s)
    for g, items in by_group.items():
        rng.shuffle(items)
        link(scene, items, (SYS, 0x340 + 4 * g), 0x5870, 0x5874)
    return made


def particles(scene, e, start, kinds_b=False):
    """Two lists of particles for emitter e from PARS[start:]; returns the next free index."""
    rng = scene.rng
    i = start
    for head, tail, count, second in ((0xDC, 0xE4, 0xC, False), (0xE0, 0xE8, 0x10, True)):
        n = rng.choice([0, 0, 1, 2, 3])
        items = PARS[i:i + n]
        i += n
        for p in items:
            scene.add('par', p)
            scene.put(p, 0x144, 'I', e)
            scene.put(p, 0x14C, 'i', 2 if second else rng.choice([0, 1, 3, -2]))
            scene.put(p, 0x138, 'I', scene.get(e, 0xD8))
            for k in range(3):
                scene.put(p, 8 + 4 * k, 'I', scene.f(-50, 50, 0.02))
        link(scene, items, (e, head), 0x13C, 0x140)
        scene.put(e, tail, 'I', items[-1] if items else 0)
        scene.put(e, count, 'i', n if rng.random() > 0.1 else rng.randint(-3, 9))
    return i


def emitter_base(scene, e, s, d):
    rng = scene.rng
    scene.add('emi', e)
    scene.put(e, 0x18, 'I', s)
    scene.put(e, 0xD8, 'I', d)
    scene.put(e, 0x20, 'i', rng.choice([0, 1, 7]))
    handler(scene, e)
    scene.put(e, 0x88, 'I', rng.getrandbits(32))
    scene.put(e, 0x8, 'I', rng.getrandbits(5))
    for off in (0x24, 0x54, 0x1CC, 0x1FC):
        matrix(scene, e, off)
    for k in range(25):
        scene.put(e, 0x168 + 4 * k, 'I', scene.f(-3, 3, 0.03))
    if rng.random() < 0.5:   # the record: buffers and a heap
        scene.put(e, 0x23C, '2I', *[rng.choice([0, 0x30001000 + 0x40 * k]) for k in range(2)])
        scene.put(e, 0x244, '4I', 0x11, 0x12, 0x21, 0x22)
        scene.put(e, 0x26C, 'I', HEAP_OBJ if rng.random() < 0.8 else 0)
        scene.put(e, 0x274, '2B', 1, 1)
        if HEAP_OBJ not in scene.objs:
            scene.add('heap', HEAP_OBJ)
            scene.put(HEAP_OBJ, 0, 'I', HEAP_VT)


def handler(scene, e, i=0):
    """The emitter's +0xD4 object (now and then none), giving a drawn particle kind."""
    rng = scene.rng
    if rng.random() < 0.1:
        return
    h = scene.add('hnd', HNDS[i])
    scene.put(h, 0, '2I', HND_VT, rng.choice([0, 1, 2, 3, -1 & 0xFFFFFFFF, rng.getrandbits(32)]))
    scene.put(e, 0xD4, 'I', h)


def data(scene, d, shape=None):
    rng = scene.rng
    scene.add('dat', d)
    scene.put(d, 0x17D, 'B', rng.choice([0, 0, 1]))
    scene.put(d, 0x181, 'B', rng.choice([0, 0, 1]))
    scene.put(d, 0x183, 'B', rng.choice([0, 1]))
    for k in range(3):
        scene.put(d, 0x208 + 4 * k, 'I', scene.f(0.1, 3, 0.05) if rng.random() > 0.05 else 0x80000000)
        scene.put(d, 0x214 + 4 * k, 'I', scene.f(-7, 7, 0.03))
        scene.put(d, 0x220 + 4 * k, 'I', scene.f(-20, 20, 0.03))
    for k in range(6):
        scene.put(d, 0x22C + 4 * k, 'I', scene.f(0, 2, 0.03))
    scene.put(d, 0x250, 'i', shape if shape is not None else rng.randrange(15))
    step = rng.choice([bits(rng.uniform(0.2, 3)), bits(rng.uniform(0.2, 3)), 0, bits(rng.uniform(-1, 4)),
                       scene.f(odd=1, odds=SAFE_ODD)])
    if 0 < step < 0x3E4CCCCD:   # a positive step under 0.2
        step = 0x3E4CCCCD
    scene.put(d, 0x2B4, 'I', step)
    lo = rng.uniform(0, 2)
    scene.put(d, 0x2BC, 'I', bits(lo) if rng.random() > 0.05 else scene.f(odd=1, odds=SAFE_ODD))
    scene.put(d, 0x2B8, 'I', bits(lo + rng.uniform(0, 10)) if rng.random() > 0.05 else scene.f(odd=1, odds=SAFE_ODD))
    scene.put(d, 0x2C0, 'I', bits(rng.uniform(0, 1.5)) if rng.random() > 0.05 else scene.f(odd=1))
    start = rng.choice([0, 0, 1, 3, -1])
    scene.put(d, 0x2C8, 'i', start)
    scene.put(d, 0x2CC, 'i', start + rng.choice([1, 4, 30, 1000, 0, -1]))
    scene.put(d, 0x2D0, 'i', rng.choice([0, 0, 1, 2, 5, -1, 0x7FFFFFFF]))
    scene.put(d, 0x2D4, 'i', rng.choice([0, 0, 1, 3, 10, -4, -0x80000000, 0x7FFFFFFF]))
    scene.put(d, 0x31C, 'i', rng.choice([0, 5, 0x7FFFFFFF, 0x7FFFFFFF]))
    scene.put(d, 0x53C, 'I', rng.choice([bits(rng.uniform(0, 0.5)), bits(rng.uniform(-0.5, 0)), 0, 0x80000000,
                                         scene.f(odd=1), bits(rng.uniform(0, 0.5))]))


def lists_scene(rng):
    scene = Scene(rng)
    system(scene)
    made_sets = sets(scene, rng.randint(1, 3))
    groups = {}
    nxt = 0
    emis = EMIS[:rng.randint(1, 4)]
    for e in emis:
        emitter_base(scene, e, rng.choice(OWNS[:len(made_sets)]), 0)
        g = rng.randrange(4)
        scene.put(e, 0x14, 'i', g)
        groups.setdefault(g, []).append(e)
        nxt = particles(scene, e, nxt)
    for g, items in groups.items():
        rng.shuffle(items)
        link(scene, items, (SYS, 0x20 + 4 * g), 0xCC, 0xD0)
    # Child sets: each set started by at most one particle.
    pars = [a for a, (k, b) in scene.objs.items() if k == 'par']
    for s in made_sets:
        if pars and rng.random() < 0.5:
            scene.put(pars.pop(rng.randrange(len(pars))), 0x148, 'I', s)
    return scene, made_sets, emis


def lists_cases(rng):
    cases = []
    for _ in range(1500):
        scene, made_sets, emis = lists_scene(rng)
        pars = [a for a, (k, b) in scene.objs.items() if k == 'par']
        r = rng.random()
        if r < 0.4 and pars:
            p = rng.choice(pars)
            if rng.random() < 0.1:   # links that are not the list's: neither head nor tail, one or both missing
                scene.put(p, 0x13C, 'I', rng.choice([0, PARS[23]]))
                scene.put(p, 0x140, 'I', 0)
                if PARS[23] not in scene.objs:
                    scene.add('par', PARS[23])
            cases.append((scene, rng.choice(['release', 'release', 'release0']), p, 1))
        elif r < 0.6:
            cases.append((scene, 'unlinkset', rng.choice(made_sets), 1))
        else:
            cases.append((scene, 'kill', rng.choice(emis), 1))
    return cases


LIST_WAIVE = []


@test('effect_frame_lists', sources=SRC)
def lists(c):
    rng = random.Random(0x3F7B0C)
    run_cases(c, 'lists', lists_cases(rng), [KILL, UNLINK_SET, RELEASE, RELEASE_NOP, RECORD], LIST_WAIVE)


def ended_cases(rng):
    """A set of none to five of the emitters there are: its own, others' and ended ones, some of them twice."""
    cases = []
    for _ in range(1500):
        scene, made_sets, emis = lists_scene(rng)
        own = rng.choice([s for s in OWNS if s in scene.objs])
        inside = [rng.choice(emis) for _ in range(rng.randint(0, 5))] if rng.random() < 0.3 else rng.sample(emis, rng.randint(0, len(emis)))
        generation = rng.choice([0, 1, 1, 7])
        for e in inside:
            if rng.random() < 0.7:
                scene.put(e, 0x20, 'i', generation)
        scene.put(own, 0, 'I', SYS)
        scene.put(own, 4, '3i', rng.choice([1, 1, 2, len(inside), len(inside), 0, -1]), len(inside) if rng.random() < 0.95 else -1, generation)
        scene.put(own, 0x10, '%dI' % len(inside), *inside)
        group = rng.randrange(12)
        scene.put(own, 0x198, 'I', group)
        lined = [own] + [s for s in OWNS if s in scene.objs and s != own]
        rng.shuffle(lined)
        link(scene, lined, (SYS, 0x120 + 4 * group), 0x27C, 0x278)
        scene.put(SYS, 0x220 + 4 * group, 'I', lined[-1])
        scene.entry = (END_SET, [own])
        cases.append((scene, 'ended', own, 1))
    return cases


@test('effect_frame_ended', sources=SRC)
def ended(c):
    run_cases(c, 'ended', ended_cases(random.Random(0x3F7FA0)), [END_SET, END_SET_OF], [])


def place_cases(rng):
    """Matrices of any size, with axes of no length, of a huge one, with infinities and NaNs, zeros of both signs."""
    cases = []
    for i in range(3000):
        scene = Scene(rng)
        system(scene)
        own = scene.add('own', OWNS[0])
        for at in range(0x19C, 0x220, 4):
            scene.put(own, at, 'I', scene.f(-3, 3, 0.1))
        size = rng.choice([1.0, 1.0, 1e-3, 1e3, 1e-19, 1e-22, 1e19, 1e25])
        m = [scene.f(-2 * size, 2 * size, 0.03) if k % 4 != 3 else scene.f(-100, 100, 0.1) for k in range(12)]
        if rng.random() < 0.3:
            k = rng.randrange(3)
            for row in range(3):
                m[4 * row + k] = rng.choice([0, 0x80000000, 0, 0x80000001])
        scene.objs[ROOM] = ['raw', bytearray(struct.pack('<12I', *m))]
        aliased = i % 8 == 7   # its own +0x1CC, which it writes while it reads it
        scene.words = ['cmds=%x' % ROOM, 'n=%x' % aliased]
        scene.entry = (PLACE, [own, own + 0x1CC if aliased else ROOM])
        cases.append((scene, 'place', own, 1))
    return cases


@test('effect_frame_place', sources=SRC)
def place(c):
    run_cases(c, 'place', place_cases(random.Random(0x3E6DD4)), [PLACE], [])


def anim_scene(rng):
    scene = Scene(rng)
    system(scene)
    sets(scene, 1)
    s = OWNS[0]
    e, d = EMIS[0], DATS[0]
    emitter_base(scene, e, s, d)
    data(scene, d)
    scene.put(e, 0, 'i', rng.choice([0, 1, 5, 30, 100, 400, -3, rng.randint(-100, 2000), 0x7FFFFFFF]))
    n = rng.choice([0, 1, 2, 4, 6])
    scene.put(e, 0x100, 'I', n)
    if rng.random() < 0.5:   # curves run: an animation block of none of its own (only its presence is read)
        scene.objs[ANIMS] = ['anim', bytearray(8)]
        scene.put(e, 0xFC, 'I', ANIMS)
    for i in range(n):
        scene.put(e, 0x104 + 4 * i, 'I', scene.curve(rng.choice([2, 3, 4, 5, 6, 7, 8, 9, 10, None])))
    if rng.random() < 0.3:   # angles of every size
        for k in range(3):
            scene.put(e, 0x17C + 4 * k, 'I', rng.choice([bits(rng.uniform(-1e4, 1e4)), bits(rng.uniform(-1e9, 1e9)),
                                                        scene.f(odd=1), bits(rng.uniform(-7, 7))]))
            scene.put(d, 0x214 + 4 * k, 'I', rng.choice([bits(rng.uniform(-1e4, 1e4)), scene.f(odd=1),
                                                        bits(rng.uniform(-7, 7))]))
    return scene, e


MATRIX_WAIVE = []


@test('effect_frame_matrices', sources=SRC)
def matrices(c):
    rng = random.Random(0x3F4750)
    cases = []
    for _ in range(2000):
        scene, e = anim_scene(rng)
        cases.append((scene, rng.choice(['animate', 'animate', 'jitter']), e, 1))
    run_cases(c, 'matrices', cases, [ANIMATE, JITTER, CURVE], MATRIX_WAIVE)


def update_scene(rng):
    scene, e = anim_scene(rng)
    s = scene.get(e, 0x18)
    d = scene.get(e, 0xD8)
    g = rng.randrange(4)
    scene.put(e, 0x14, 'i', g)
    link(scene, [e], (SYS, 0x20 + 4 * g), 0xCC, 0xD0)
    scene.add('rate', RATES[0])
    scene.put(RATES[0], 4, 'I', rng.choice([bits(rng.uniform(0, 2)), bits(1.0), 0, bits(rng.uniform(-1, 3)),
                                            scene.f(odd=1)]))
    scene.put(e, 0x1C, 'I', RATES[0])
    scene.put(e, 0x4, 'i', rng.choice([0, 0, 1, 3, 10, -1]))
    scene.put(e, 0x8C, 'i', rng.choice([0, 1, 2, 5, 20, -3, rng.getrandbits(31)]))
    scene.put(e, 0x90, 'I', rng.choice([bits(rng.uniform(0, 1)), bits(1.0), 0, bits(rng.uniform(0.9, 1.2)),
                                        scene.f(odd=1), bits(rng.uniform(-0.5, 1.5))]))
    for k in range(3):
        here = struct.unpack('<f', struct.pack('<I', scene.get(e, 0x30 + 0x10 * k)))[0]
        near = bits(here + rng.uniform(-0.8, 0.8)) if abs(here) < 1e6 else scene.get(e, 0x30 + 0x10 * k)
        scene.put(e, 0x94 + 4 * k, 'I', rng.choice([scene.get(e, 0x30 + 0x10 * k), near, near,
                                                    scene.f(-100, 100, 0.03)]))
    scene.put(e, 0xA0, 'I', rng.choice([0, bits(rng.uniform(0, 3)), bits(rng.uniform(-3, 0)),
                                        scene.f(odd=1, odds=SAFE_ODD)]))
    nxt = particles(scene, e, 0) if rng.random() < 0.6 else 0
    scene.pool = PARS[nxt:nxt + rng.randint(0, 8)]
    for p in scene.pool:
        scene.add('par', p)
    return scene, e


UPDATE_WAIVE = []


@test('effect_frame_update', sources=SRC)
def update(c):
    rng = random.Random(0x3F77B4)
    cases = []
    for _ in range(2500):
        scene, e = update_scene(rng)
        if rng.random() < 0.25:
            cases.append((scene, 'distance', e, 1))
        else:
            cases.append((scene, 'update', e, rng.choice([1, 1, 2, 3, 6])))
    run_cases(c, 'update', cases, [UPDATE, DISTANCE], UPDATE_WAIVE)
