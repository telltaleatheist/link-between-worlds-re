"""The effect system (src/game/effect/; docs/effects.md) on the original's side of startup_run.py, after main and the run:

  'eheap n [s]'      a heap of n bytes in the task manager's first heap, and the effect heap (vtable 0x006D1A70) over it
                     at AT; with s 0 the effect heap has no sead heap
  'efill k'          a block taken from that heap so that k bytes are left for one block (0x0058035C, alignment 4)
  'ecfg e p c w s b1c b1d b1e m20 [h]'   the set-up's configuration (vtable 0x006EFE5C) at CFG, as 0x002E2F78 builds
                     it on its stack; m20 n the first block in the GPU manager's table slot n (+0x1C + 4n), 0 none;
                     with h 0 it gives no heap
  'esys'             a 0x4F8-byte block from the heap (0x0010CEE0, alignment 4) and the system made in it (0x003F8600):
                     the blocks made (with the renderer's set-up, 0x003F3854: the renderer and the blocks it points
                     at, every byte written since they were made) and the effect globals
  'eredo k'          made up (nothing does it): the renderer's set-up again with its done byte (+0x04) cleared, its six
                     lists as they were (k 0), their counts 1 (k 1), or their blocks forgotten (k 2): the renderer and
                     the blocks it points at
  'eword lo hi v'    0x003F8500 on that system with the 64-bit index hi:lo and the word v: its eight words
  'erec b0 b1 h'     a 0x60-byte record (an emitter slot's, 0x003F35A8's layout) from the heap, its two buffers made
                     (0x40 bytes each through the effect heap's slot +8, 0x001DB4F4) where b0 and b1 say, its words set,
                     the effect heap given where h says; then released (0x003F3600): the heap's free size and the record
  'esine'            the table at 0x006BE07C (257 rows of four floats), as the game has it
  'egpu s b c l'     the GPU manager's bytes +0x10 (started), +0x11 (sending) and +0x12 set, and with l 1 its current
                     block (+0x9C) made the one it sends (+0xA0)
  'evram a k'        0x003F9A00 for the address a and kind k: VRAM given back through the free hook
  'ehold'            the holder (0x002E38E0) made in the heap: the block made and its two words (0x0070A518)
  'emake p c'        its set-up (0x002E2F78), its parent the heap (p 1) or none (p 0), with the heap current (c 1) or
                     the current heap as the run left it (c 0: none, so its free size is read through null): every
                     block made (the new heap's own block left out: the heap's tree is compared), the holder (every
                     byte written since 'ehold') and the effect globals. 0x002E32DC, where the port stops, is logged
                     as 'S<holder>' and skipped
  'efile hex'        the bytes `hex` (an effect file, tests/objects/ptcl_file.py) in a block of the heap (0x0010CEE0,
                     alignment 0x80)
  'eres id [c [t p]]'  0x003F7CC4 on the system 'esys' made: that file taken in as resource `id` in the effect heap at
                     AT (0x003F99B8, 0x003F8674; an old one first released, 0x003F9538), with the heap current (c 1:
                     the tiling's work buffers come from it) or the current heap as the run left it, and with t and p
                     its option's texture and primitive areas (at AT + 0x60, no block) or none: every block made (the
                     resource, its tables, shaders, primitives and their buffers, its sets' records, its tiled
                     textures), the file and the system's table
  'eunset i r b'     made up (the set-up marks every shader): resource r's shader i with its mark (+0x0C)
                     cleared, and with b its binary a block of 0x40 bytes of the heap, which the release gives back
  'eleave n a b [h]' 0x002E4324 on a made-up holder over that system: n effect heaps, the first two with a sead heap where a and b
                     say; h 0 no holder, 2 no system, 3 no table of effect heaps. Each one's sead heap (1 one, 0 none) and the
                     system's words for the first two resources after
  'eremove id h [x]' 0x003F7C78: that resource let go of, the effect heap given (h 1) or its own used (h 0); with x the
                     system's table (1) or the resource's own heap (2) null

Before 'esys' the stack below the call is cleared, and at each call of 0x003F35A8 its object (on the stack, r0): the
original copies 0x60 bytes of a stack object of which 0x003F35A8 sets only some (docs/effects.md), and ours has zeros
there.
"""
import struct

import arm_original
import block_compare
import startup_sound

OPS = ('eheap', 'efill', 'ecfg', 'esys', 'eredo', 'eword', 'erec', 'esine', 'ehold', 'emake', 'egpu', 'evram', 'efile', 'eres', 'eunset', 'eleave', 'eremove')
AT = arm_original.HEAP + 0x70000
ADAPTER, CFG, OPTION, LEFT = AT, AT + 0x20, AT + 0x60, AT + 0x200
ADAPTER_VT, CFG_VT, SYSTEM_VT = 0x006D1A70, 0x006EFE5C, 0x006EFE74
MAKE, SET_WORD, RELEASE = 0x003F8600, 0x003F8500, 0x003F3600
SET_UP_RENDERER = 0x003F3854
RENDERER, RENDERER_SIZE = 0x00716270, 0x1118
GPU_MGR = 0x0079CAB8
RELEASE_VRAM = 0x003F9A00
ALLOC = 0x001DB4F4
NEW_IN, ROOM = 0x0010CEE0, 0x0058035C
SINE, SINE_SIZE = 0x006BE07C, 257 * 16
GLOBALS = [(0x00716270, 4), (0x00716288, 4), (0x007162C0, 4), (0x00716454, 8)]
HOLDER, MAKE_HOLDER, SET_UP_HOLDER, HOLDER_START = 0x0070A518, 0x002E38E0, 0x002E2F78, 0x002E32DC
MAKE_RECORD = 0x003F35A8
ENTRY_RESOURCE, LEAVE_HOLDER, REMOVE = 0x003F7CC4, 0x002E4324, 0x003F7C78
FRAMEWORK = 0x00714FA8


class EffectOps:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])
        self.hooks = []
        self.reset()

    def reset(self):
        self.close()
        self.heap, self.system, self.holder, self.file = 0, 0, 0, (0, 0)
        self.resource_blocks = {}   # each resource number's blocks, as its last 'eres' made them

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        self.hooks = []

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig

        def start(uc, pc, size, user):
            A = o.A
            o.calls.append('S%x' % uc.reg_read(A.UC_ARM_REG_R0))
            uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

        def record(uc, pc, size, user):   # the stack object the emitter slots' records copy: cleared, as ours is 0
            o.o.write(uc.reg_read(o.A.UC_ARM_REG_R0), bytes(0x60))

        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, start, None, HOLDER_START, HOLDER_START))
        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, record, None, MAKE_RECORD, MAKE_RECORD))
        o.uc.ctl_flush_tb()

    def _tm(self):
        return self.orig.u32(self.orig.u32(FRAMEWORK) + 0x1C)

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}

    def _renderer_pieces(self):
        """The renderer (0x00716270) and the blocks it points at: its tables and its lists."""
        o = self.orig
        r = o.u32(RENDERER)
        if not r:
            return []
        pieces = [(r, RENDERER_SIZE)]
        for off, n in ((8, 0x2B0), (0x950, 0x24)):
            if o.u32(r + off):
                pieces.append((o.u32(r + off), n))
        for off in (0x10, 0x1C, 0x28, 0x958, 0x964, 0x970):
            if o.u32(r + off) and o.u32(r + off + 4):
                pieces.append((o.u32(r + off), 4 * o.u32(r + off + 4)))
        return pieces

    def _whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))

    def op(self, kind, rest):
        o = self.orig
        if not self.hooks:
            self._install()
        if kind == 'efile':
            blob = bytes.fromhex(rest.strip())
            at = o.call(NEW_IN, [len(blob), self.heap, 0x80])
            if at:
                o.o.write(at, blob)
            self.file = (at, len(blob))
            return '%x' % at, [self.heap], False
        words = [int(w, 16) for w in rest.split()]
        if kind == 'eres':
            before = self._used()
            option = 0
            if len(words) > 2:
                option = OPTION
                o.o.write(OPTION, struct.pack('<2B2xI', words[2] & 0xFF, words[3] & 0xFF, 0))
            mgr = o.u32(self.hm)
            prev = o.call(0x0010983C, [mgr, self.heap]) if len(words) > 1 and words[1] else 0
            self.watch.clear()
            self.watch.start()
            try:
                o.call(ENTRY_RESOURCE, [self.system, ADAPTER, self.file[0], words[0], option])
            finally:
                self.watch.stop()
                if len(words) > 1 and words[1]:
                    o.call(0x0010983C, [mgr, prev])
            # A resource made again at its number frees the old one's blocks first, and its own may take the same
            # places: the old one's blocks count as made again
            before -= self.resource_blocks.get(words[0], set())
            made = sorted(self._used() - before)
            self.resource_blocks[words[0]] = set(made)
            table = o.u32(self.system + 0xC)
            whole = [self.file, (table, (o.u32(self.system + 0x10) << 2) + 0x40)]
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made), self._whole(whole)) if x)
            return '%x' % o.u32(table + 4 * words[0]), [self.heap], False
        if kind == 'eunset':
            i, r, b = words
            shader = o.u32(o.u32(o.u32(o.u32(self.system + 0xC) + 4 * r) + 0x20) + 4 * i)
            o.o.write(shader + 0xC, b'\0')
            got = 0
            if b:
                before = self._used()
                got = o.call(NEW_IN, [0x40, self.heap, 0x80])
                self.resource_blocks[r] |= self._used() - before
                o.put(shader + 4, got)
            return '%x' % got, [self.heap], False
        if kind == 'eremove':
            if words[2:] == [1]:
                o.put(self.system + 0xC, 0)
            elif words[2:] == [2]:
                o.put(o.u32(o.u32(self.system + 0xC) + 4 * words[0]) + 0x1C, 0)
            o.call(REMOVE, [self.system, ADAPTER if words[1] else 0, words[0]])
            return '%x' % o.u32(o.u32(self.system + 0xC) + 4 * words[0]), [self.heap], False
        if kind == 'eleave':
            n, a, b, how = (words + [1])[:4]
            o.o.write(LEFT, bytes(0x100) + struct.pack('<4I', ADAPTER_VT, self.heap if a else 0, ADAPTER_VT, self.heap if b else 0))
            o.put(LEFT + 0x10, 0 if how == 2 else self.system)
            o.o.write(LEFT + 0x2C, struct.pack('<2I', n, 0 if how == 3 else LEFT + 0x100))
            o.call(LEAVE_HOLDER, [LEFT if how else 0])
            table = o.u32(self.system + 0xC)
            return '%x %x %x %x' % (o.u32(LEFT + 0x104) != 0, o.u32(LEFT + 0x10C) != 0, o.u32(table), o.u32(table + 4)), [self.heap], False
        if kind == 'eheap':
            tm = self._tm()
            heap = o.call(0x0010B954, [words[0], self.name, o.u32(tm + 0x74), 1, 0])
            self.heap = heap
            given = heap if len(words) < 2 or words[1] else 0
            o.o.write(ADAPTER, struct.pack('<2I', ADAPTER_VT, given))
            return '%x' % (o.u32(heap + 0x1C) if heap else 0), [o.u32(tm + 0x74)], False
        if kind == 'efill':
            room = o.call(ROOM, [self.heap, 4])
            if room > words[0]:
                o.call(NEW_IN, [room - words[0], self.heap, 4])
            return '%x' % o.call(ROOM, [self.heap, 4]), [], False
        if kind == 'ecfg':
            e, p, c, w, s, b1, b2, b3, m20 = words[:9]
            m20 = o.u32(GPU_MGR + 0x1C + 4 * (m20 & 31)) if m20 else 0
            heap = ADAPTER if len(words) < 10 or words[9] else 0
            o.o.write(CFG, struct.pack('<7I3BxI', CFG_VT, heap, e, p, c, w, s, b1, b2, b3, m20))
            return '-', [], False
        if kind == 'esys':
            before = self._used()
            # The renderer and its blocks: their marks kept from when they were made, as ours writes all of them
            kept_pieces = self._renderer_pieces()
            kept = {a for a in self.watch.written if any(at <= a < at + n for at, n in kept_pieces)}
            self.watch.clear()
            self.watch.written |= kept
            self.watch.start()
            try:
                block = o.call(NEW_IN, [0x4F8, self.heap, 4])
                if block:
                    o.o.write(arm_original.STACK_TOP - 0x1000, bytes(0xF00))
                    o.call(MAKE, [block, CFG])
            finally:
                self.watch.stop()
            self.system = block
            made = sorted(set(self._used() - before) | set(self._renderer_pieces()))
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made), self._whole(GLOBALS)) if x)
            return '%x' % block, [self.heap], False
        if kind == 'eredo':
            r, k = o.u32(RENDERER), words[0]
            o.o.write(r + 4, b'\0')
            for at in (0x10, 0x1C, 0x28, 0x958, 0x964, 0x970):
                if k == 1:
                    o.put(r + at + 4, 1)
                elif k == 2:
                    o.put(r + at, 0)
            kept = {a for a in self.watch.written if r <= a < r + RENDERER_SIZE}
            self.watch.clear()
            self.watch.written |= kept
            self.watch.start()
            try:
                got = o.call(SET_UP_RENDERER, [r, ADAPTER, o.u32(self.system + 0x4F0), o.u8(self.system + 0x4EC)])
            finally:
                self.watch.stop()
            for at, n in self._renderer_pieces():   # a list left in its block: the rounding's bytes are not written
                if n != RENDERER_SIZE:
                    self.watch.written.update(range(at, at + n))
            o.bl = block_compare.blocks_line(o.o, self.watch, self._renderer_pieces())
            return '%x' % (got & 0xFF), [self.heap], False
        if kind == 'eword':
            o.call(SET_WORD, [self.system, 0, words[0], words[1], words[2]])
            o.bl = self._whole([(self.system + 0x4C0, 0x20)])
            return '-', [], False
        if kind == 'erec':
            rec = o.call(NEW_IN, [0x60, self.heap, 4])
            if not rec:
                return '0', [], False
            bufs = [o.call(ALLOC, [ADAPTER, 0x40, 0x80]) if words[i] else 0 for i in range(2)]
            o.o.write(rec, bytes(0x60))
            o.o.write(rec, struct.pack('<6I', bufs[0], bufs[1], 0x11, 0x12, 0x21, 0x22))
            o.put(rec + 0x30, ADAPTER if words[2] else 0)
            o.o.write(rec + 0x38, b'\x01\x01')
            o.o.write(rec + 0x40, struct.pack('<4I', 0, 1, 0, 1))
            o.call(RELEASE, [rec])
            free = o.call(o.u32(o.u32(self.heap) + 0x38), [self.heap])
            o.bl = self._whole([(rec, 0x60)])
            return '%x' % free, [self.heap], False
        if kind == 'ehold':
            before = self._used()
            if not o.u32(HOLDER):   # the holder's bytes stay marked until 'emake' compares them
                self.watch.clear()
            self.watch.start()
            try:
                o.call(MAKE_HOLDER, [self.heap])
            finally:
                self.watch.stop()
            self.holder = o.u32(HOLDER)
            made = sorted(self._used() - before)
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                        self._whole([(HOLDER, 8)])) if x)
            return '%x' % self.holder, [self.heap], False
        if kind == 'emake':
            before = self._used()
            mgr = o.u32(self.hm)
            prev = o.call(0x0010983C, [mgr, self.heap]) if words[1] else 0
            self.watch.start()
            try:
                o.call(SET_UP_HOLDER, [self.holder, self.heap if words[0] else 0, 0])
            finally:
                self.watch.stop()
                if words[1]:
                    o.call(0x0010983C, [mgr, prev])
            own = o.u32(self.holder + 0x20)
            made = [(at, n) for at, n in sorted(self._used() - before) if not at <= own < at + n]
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made + [(self.holder, 0xF4)]),
                                        self._whole(GLOBALS)) if x)
            return '-', [self.heap] + ([own] if own else []), False
        if kind == 'egpu':
            o.o.write(GPU_MGR + 0x10, bytes(w & 0xFF for w in words[:3]))
            if words[3]:
                o.put(GPU_MGR + 0xA0, o.u32(GPU_MGR + 0x9C))
            return '-', [], False
        if kind == 'evram':
            o.call(RELEASE_VRAM, words[:2])
            return '-', [], False
        if kind == 'esine':
            o.bl = self._whole([(SINE, SINE_SIZE)])
            return '-', [], False
        raise ValueError(kind)
