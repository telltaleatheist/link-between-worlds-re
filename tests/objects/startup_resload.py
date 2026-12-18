"""The resource root's load (src/game/app/resource_root.h: 0x001E1EDC, its slot search 0x001E1064 and its device lookup
0x001E2444, over the manager's load 0x0048BA30) on the original's side of startup_run.py, after main and the run. The
test's own factory, resources and devices stand in for what is not ported (the factory loader 0x0049A778, the
archive's file device): each is a `bx lr` in the test's memory with a hook that answers and logs, and resload_ops.cpp
has the same objects on our side.

  'lres i k name'   test resource i (0 to 7): k 1 is a named resource (the load's type check passes), k 0 another kind
  'lslot s i...'    slot s's resources set to test resources i... ('n' a null entry)
  'lcnt s n'        slot s's count set to n, its entries left
  'lmax s n'        slot s's room set to n
  'lsh s h'         slot s's heap: 'r' the heap of slot 0 (Res:Root), '0' none
  'lcur c'          the root's current slot (+0x1FA4) set to c
  'lrec r m'        boot record r (0 to 6): 'n' none; otherwise a record whose archive device answers m: 'x' the file
                    is there, 'a' it is not, 'f' the check fails, 'p' the device allows no access
  'lzdev m'         the same for a device in no record ('z')
  'lany p'          the 'any' device's access byte set to p
  'lload q fac dev h h2 b34 b35 b37 b38 path arch'   0x001E1EDC: the test's factory ('s'; '0' none: the load's own,
                    which reaches 0x0049A778) gives test resource q ('n' nothing); the argument's device ('0', 'any',
                    'z', 'd<r>'), heaps ('r' or '0'), bytes and texts as given, its other words fixed
  'lfind name s'    0x001E1064 for `name` in slot s
  'ldev name i'     0x001E2444 for `name` and record i

Each answers with what was returned and what the stand-ins were asked (the factory: the argument's texts, words and
heaps as labels, the current heap and the root's lock count; a device: its label and the path), then every slot's
count, room and entries."""
import struct

import arm_original

OPS = ('lres', 'lslot', 'lcnt', 'lmax', 'lsh', 'lcur', 'lrec', 'lzdev', 'lany', 'lload', 'lfind', 'ldev')
ROOT_PTR = 0x00712538
LOAD, FIND, FIND_DEVICE = 0x001E1EDC, 0x001E1064, 0x001E2444
THREAD_MGR = 0x00715430
SAFE_STRING, FIXED_STRING = 0x006F5988, 0x006F5B80
SLOTS, SLOT_SIZE, CURRENT, CURRENT_HEAP, ANY, RECORDS = 0x10, 0x328, 0x1FA4, 0x1FA8, 0x1FD0, 0x1FD4
LOCK_COUNT = 0x1FB4 + 0x10 + 8   # the root's lock: nn::os's critical section's count
L = arm_original.HEAP + 0x180000   # clear of the other operations' areas
STUB_CREATE, STUB_TYPE, STUB_EXIST = L, L + 0x10, L + 0x20
FACTORY, FACTORY_VT, RES_VT, DEV_VT = L + 0x100, L + 0x180, L + 0x200, L + 0x280
RES, RES_SIZE, NRES = L + 0x1000, 0x100, 8
REC, REC_SIZE = L + 0x2000, 0x200
DEVICE_AT = 0xE4
ZDEV = L + 0x3000
ARG, PATH, ARCH, NAME = L + 0x4000, L + 0x4100, L + 0x4200, L + 0x4300
AREA = 0x5000
MODES = 'xafp'


class ResLoad:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.hooks = []
        self.reset()

    def reset(self):
        self.close()
        self.kinds, self.modes, self.result, self.log = {}, {}, 0, []

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        self.hooks = []

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        A = o.A
        o.o.write(L, bytes(AREA))
        for at in (STUB_CREATE, STUB_TYPE, STUB_EXIST):
            o.o.write(at, struct.pack('<I', 0xE12FFF1E))   # bx lr
        o.o.write(FACTORY, struct.pack('<I', FACTORY_VT))
        o.o.write(FACTORY_VT + 0x10, struct.pack('<I', STUB_CREATE))
        o.o.write(RES_VT, struct.pack('<I', STUB_TYPE))
        o.o.write(DEV_VT + 0x4C, struct.pack('<I', STUB_EXIST))
        o.o.write(ZDEV, struct.pack('<I', DEV_VT))

        def create(uc, pc, size, user):
            arg = uc.reg_read(A.UC_ARM_REG_R1)
            w = struct.unpack('<15I', o.o.read(arg, 0x3C))
            root = self._root()
            tls = uc.reg_read(A.UC_ARM_REG_C13_C0_3)
            thread = o.u32(tls + 4 * o.u32(o.u32(THREAD_MGR) + 0x24))
            b = o.o.read(arg + 0x34, 5)
            self.log.append('F:%s|%s|%s|%x|%x|%x|%x|%s|%s|%x|%s|%s|%s|%x' % (
                self._text(w[1]), self._heap(w[2]), self._heap(w[3]), w[4], w[5], w[6], w[7], self._factory(w[8]),
                self._device(w[9]), w[10], self._text(w[12]), b.hex(), self._heap(o.u32(thread + 0x68)),
                o.u32(root + LOCK_COUNT)))
            uc.reg_write(A.UC_ARM_REG_R0, self.result)

        def type_check(uc, pc, size, user):
            uc.reg_write(A.UC_ARM_REG_R0, self.kinds.get(uc.reg_read(A.UC_ARM_REG_R0), 0))

        def exist(uc, pc, size, user):
            dev, answer = uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1)
            path = self._text(o.u32(uc.reg_read(A.UC_ARM_REG_R2) + 4))
            mode = self.modes.get(dev, 'a')
            self.log.append('D%s:%s' % (self._device(dev), path))
            o.o.write(answer, bytes([1 if mode == 'x' else 0]))
            uc.reg_write(A.UC_ARM_REG_R0, 0 if mode == 'f' else 1)

        for at, fn in ((STUB_CREATE, create), (STUB_TYPE, type_check), (STUB_EXIST, exist)):
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, fn, None, at, at))
        o.uc.ctl_flush_tb()

    def _root(self):
        return self.orig.u32(ROOT_PTR)

    def _text(self, at):
        out = b''
        while at and len(out) < 300:
            c = self.orig.o.read(at, 1)
            if c == b'\0':
                break
            out += c
            at += 1
        return out.decode('latin-1')

    def _res(self, p):
        if not p:
            return '0'
        if RES <= p < RES + NRES * RES_SIZE and (p - RES) % RES_SIZE == 0:
            return 'q%d' % ((p - RES) // RES_SIZE)
        return '?'

    def _heap(self, h):
        if not h:
            return '0'
        root = self._root()
        for s in range(7):
            if self.orig.u32(root + SLOTS + s * SLOT_SIZE) == h:
                return 'h%d' % s
        return 'c' if h == self.orig.u32(root + CURRENT_HEAP) else 'x'

    def _factory(self, f):
        if f == FACTORY:
            return 's'
        return 'l' if arm_original.STACK_TOP - arm_original.STACK_SIZE <= f < arm_original.STACK_TOP else '?'

    def _device(self, d):
        if not d:
            return '0'
        if d == self.orig.u32(self._root() + ANY):
            return 'any'
        if d == ZDEV:
            return 'z'
        if REC <= d < REC + 7 * REC_SIZE and (d - REC - DEVICE_AT) % REC_SIZE == 0:
            return 'd%d' % ((d - REC) // REC_SIZE)
        return '?'

    def _slots(self):
        o, root = self.orig, self._root()
        out = []
        for s in range(7):
            at = root + SLOTS + s * SLOT_SIZE + 0xC
            n, room, ptrs = struct.unpack('<iiI', o.o.read(at, 12))
            entries = [self._res(o.u32(ptrs + 4 * i)) for i in range(max(0, min(n, room, 0xC4)))]
            out.append('%x/%x:%s' % (n & 0xFFFFFFFF, room & 0xFFFFFFFF, ','.join(entries)))
        return ' '.join(out)

    def _string(self, at, text, where):
        """A SafeString at `at` over `text`, its characters at `where`."""
        self.orig.o.write(where, text.encode('latin-1') + b'\0')
        self.orig.o.write(at, struct.pack('<2I', SAFE_STRING, where))

    def _answer(self, label, got=0):
        o = self.orig
        named = ''
        if got and self.kinds.get(got):
            named = ' N:%s|%02x|%02x' % (self._text(got + 0x30), o.o.read(got + 0xB0, 1)[0], o.o.read(got + 0xB1, 1)[0])
        line = ' '.join([label] + self.log) + named + ' ' + self._slots()
        self.log = []
        return line

    def op(self, kind, rest):
        o = self.orig
        if not self.hooks:
            self._install()
        words = rest.split()
        root = self._root()
        if kind == 'lres':
            i, k = int(words[0]), int(words[1])
            name = words[2] if len(words) > 2 else ''
            at = RES + i * RES_SIZE
            o.o.write(at, bytes(RES_SIZE))
            o.o.write(at, struct.pack('<I', RES_VT))
            o.o.write(at + 0x0C, struct.pack('<I', at))
            o.o.write(at + 0x24, struct.pack('<3I', FIXED_STRING, at + 0x30, 0x80))
            o.o.write(at + 0x30, name.encode('latin-1') + b'\0')
            o.o.write(at + 0xB0, bytes([7, 0xFF]))
            self.kinds[at] = k
            return '-', [], False
        if kind in ('lslot', 'lcnt', 'lmax', 'lsh'):
            s = int(words[0])
            slot = root + SLOTS + s * SLOT_SIZE
            if kind == 'lslot':
                ptrs = o.u32(slot + 0x14)
                for j, w in enumerate(words[1:]):
                    o.put(ptrs + 4 * j, 0 if w == 'n' else RES + int(w) * RES_SIZE)
                o.put(slot + 0xC, len(words) - 1)
            elif kind == 'lcnt':
                o.put(slot + 0xC, int(words[1], 16))
            elif kind == 'lmax':
                o.put(slot + 0x10, int(words[1], 16))
            else:
                o.put(slot, o.u32(root + SLOTS) if words[1] == 'r' else 0)
            return self._slots(), [], False
        if kind == 'lcur':
            o.put(root + CURRENT, int(words[0], 16))
            return '-', [], False
        if kind == 'lrec':
            r, m = int(words[0]), words[1]
            at = REC + r * REC_SIZE
            o.o.write(at, bytes(REC_SIZE))
            if m == 'n':
                o.put(root + RECORDS + 4 * r, 0)
            else:
                dev = at + DEVICE_AT
                o.put(dev, DEV_VT)
                o.o.write(dev + 0x4C, bytes([0 if m == 'p' else 1]))
                self.modes[dev] = m
                o.put(root + RECORDS + 4 * r, at)
            return '-', [], False
        if kind == 'lzdev':
            o.o.write(ZDEV + 0x4C, bytes([0 if words[0] == 'p' else 1]))
            self.modes[ZDEV] = words[0]
            return '-', [], False
        if kind == 'lany':
            o.o.write(o.u32(root + ANY) + 0x4C, bytes([int(words[0], 16)]))
            return '-', [], False
        if kind == 'lload':
            q, fac, dev, h, h2 = words[:5]
            b34, b35, b37, b38 = (int(w, 16) & 0xFF for w in words[5:9])
            path = words[9] if len(words) > 9 else ''
            arch = words[10] if len(words) > 10 else 'World'
            self.result = 0 if q == 'n' else RES + int(q) * RES_SIZE
            devices = {'0': 0, 'any': o.u32(root + ANY), 'z': ZDEV}
            device = devices[dev] if dev in devices else REC + int(dev[1:]) * REC_SIZE + DEVICE_AT
            heap = {'r': o.u32(root + SLOTS), '0': 0}
            self._string(ARG, path, PATH)
            self._string(ARG + 0x2C, arch, ARCH)
            o.o.write(ARG + 8, struct.pack('<9I', heap[h], heap[h2], 0x20, 0x80, 0x55, 0x66,
                                           FACTORY if fac == 's' else 0, device, 0x77))
            o.o.write(ARG + 0x34, bytes([b34, b35, 0xF, b37, b38]))
            self.log = []
            got = o.call(LOAD, [root, ARG])
            return self._answer(self._res(got), got), [], False
        if kind == 'lfind':
            self._string(ARG, words[0], NAME)
            got = o.call(FIND, [root, ARG, int(words[1], 16)])
            return self._answer(self._res(got), got), [], False
        if kind == 'ldev':
            self._string(ARG, words[0], NAME)
            self.log = []
            got = o.call(FIND_DEVICE, [root, ARG, int(words[1], 16)])
            return self._answer(self._device(got)), [], False
        return '-', [], False
