"""The engine singleton (0x0014A834, src/game/app/engine_singleton.h) and the boot records the resource root makes
(0x001E06D0, src/game/app/resource_root.h) on the original's side of startup_run.py, after main:

  'bsing n'      a heap of n bytes in the first root heap, current meanwhile, and the singleton made in it (0x0014A834
                 given 0, as its one caller does), the instance words cleared first; the blocks it made and the words it
                 wrote in the globals (the instance, the list the listeners join) are compared
  'bdel'         the singleton's destructor (0x0014A898) run on the instance
  'bheap'        the heap 'bsing' made destroyed, so its disposers' destructors run
  'binv v'       the first listener's delegate called with v (0x0068B380): it sets a word and asks the render task
  'bsave n'      a heap of n bytes in the first root heap, current meanwhile, and the save data made in it (0x004C3914
                 given 0, as its one caller does); the blocks it made, its two words (0x00711DE8), the CRC table and its
                 flag, and the global random generator's state compared
  'bsagain'      0x004C3914 again
  'bsdel'        the save data's disposer's destructor (0x004C3DC0); its two words compared
  'brand a b c d'  0x0049BB88 on the global random generator with the four words; its state compared
  'brec i text'  boot record i made (0x001E06D0, on the instance the root keeps at 0x00712538) for the name `text`

The factory's loader (slots +0x10 and +0x14, 0x0049A778 and 0x0049A690) is not ported: both sides stop there, and the
blocks written up to the stop are compared.
"""
import struct

import arm_original
import block_compare
import startup_sound

ENGINE, LISTENERS, ROOT_PTR = 0x00712468, 0x0079DB94, 0x00712538
SAVE, CRC_TABLE, CRC_READY, RANDOM = 0x00711DE8, 0x0079D790, 0x00714E80, 0x00715388
SAVE_MAKE, RANDOM_INIT = 0x004C3914, 0x0049BB88
CREATE, DISPOSE, MAKE_RECORD, INVOKE = 0x0014A834, 0x0014A898, 0x001E06D0, 0x0068B380
HEAP_DESTROY, ALLOC, DISPOSER_INIT = 0x0049CAF8, 0x0010CF28, 0x0010DA7C
RESOURCE_MGR = 0x007153D0
SAFE_STRING = 0x006F5988
MAKE_RECORD_ROOT = 0x001E1228
AT = arm_original.HEAP + 0x68000
NAME_ARG, TABLE, ARG = AT, AT + 0x400, AT + 0x500
TEXT, NEEDLE = AT + 0x10010, AT + 0x70010     # up to 0x50000 bytes each
FORMAT, WORLD = AT + 0x200, AT + 0x240


class Boot:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (ENGINE, 8), (LISTENERS, 12), (SAVE, 8),
                                                        (CRC_TABLE, 0x400), (CRC_READY, 1)])
        self.reset()

    def reset(self):
        self.close()
        self.heap = 0

    def close(self):
        pass

    def op(self, kind, rest):
        o = self.orig
        words = rest.split()
        pieces = []
        if kind == 'bsing':
            n = int(words[0], 16)
            if not o.u32(LISTENERS):   # the list's head as its static initializer leaves it (0x005E4AB0)
                o.o.write(LISTENERS, struct.pack('<3I', LISTENERS, LISTENERS, 0))
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                self.heap = heap
                o.o.write(ENGINE, bytes(8))
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                before = self._used()
                last = o.u32(LISTENERS)   # the head's previous word: the last node, or the head
                self.watch.clear()
                self.watch.start()
                try:
                    got = o.call(CREATE, [0])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                answer += ',%x' % got
                pieces = sorted(self._used() - before) + [(ENGINE, 8), (LISTENERS, 12)]
                if last != LISTENERS:
                    pieces.append((last + 4, 4))
                o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return answer, [o.root()], False
        if kind in ('bdel', 'bheap'):
            self.watch.clear()
            self.watch.start()
            try:
                if kind == 'bdel':
                    if o.u32(ENGINE):
                        o.call(DISPOSE, [o.u32(ENGINE)])
                elif self.heap:
                    o.call(HEAP_DESTROY, [self.heap])
                    self.heap = 0
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(ENGINE, 8), (LISTENERS, 12)])
            return '-', [o.root()], False
        if kind == 'bsave':
            n = int(words[0], 16)
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                before = self._used()
                had = o.u32(SAVE)
                self.watch.clear()
                self.watch.start()
                try:
                    got = o.call(SAVE_MAKE, [0])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                answer += ',%x' % got
                pieces = sorted(self._used() - before) + [(SAVE, 8)]
                if got and not had:
                    pieces += [(CRC_TABLE, 0x400), (CRC_READY, 1), (o.u32(RANDOM), 0x10)]
                o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return answer, [o.root()], False
        if kind == 'bsagain':
            return '%x' % o.call(SAVE_MAKE, [0]), [o.root()], False
        if kind == 'bsdel':
            disposer = o.u32(SAVE + 4)
            self.watch.clear()
            self.watch.start()
            try:
                if disposer:
                    o.call(o.u32(o.u32(disposer)), [disposer])
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(SAVE, 8)])
            return '-', [o.root()], False
        if kind == 'brand':
            x = [int(w, 16) & 0xFFFFFFFF for w in words[:4]]
            r = o.u32(RANDOM)
            if r:
                self.watch.clear()
                self.watch.start()
                try:
                    o.call(RANDOM_INIT, [r] + x)
                finally:
                    self.watch.stop()
                o.bl = block_compare.blocks_line(o.o, self.watch, [(r, 0x10)])
            return '-', [o.root()], False
        if kind == 'bagain':
            return '%x' % o.call(CREATE, [0]), [o.root()], False
        if kind == 'bcur':
            n = int(words[0], 16)
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0]) if n else 0
            o.put(o.u32(ROOT_PTR) + 0x1FA8, heap)
            return '%x' % (o.u32(heap + 0x1C) if heap else 0), [o.root()], False
        if kind == 'bnomgr':
            o.put(RESOURCE_MGR, 0)
            return '-', [o.root()], False
        if kind == 'bslot':
            o.o.write(o.u32(ROOT_PTR) + 0x1FA4, struct.pack('<I', int(words[0], 16) & 0xFFFFFFFF))
            return '-', [o.root()], False
        if kind == 'bperm0':
            o.o.write(o.u32(o.u32(ROOT_PTR) + 0x1FD0) + 0x4C, b'\0')
            return '-', [o.root()], False
        if kind == 'brfind':
            hay, _, needle = rest.strip().partition('|')
            o.o.write(TEXT, hay.encode() + b'\0')
            o.o.write(NEEDLE, needle.encode() + b'\0')
            same = hay == 'same'
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            o.o.write(AT + 0x300, struct.pack('<II', SAFE_STRING, TEXT if same else NEEDLE))
            return '%x' % (o.call(0x00691568, [NAME_ARG, AT + 0x300]) & 0xFFFFFFFF), [o.root()], False
        if kind in ('bsplit', 'bfind'):
            text = rest.strip()
            o.o.write(TEXT, text.encode() + b'\0')
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            if kind == 'bfind':
                return '%x' % o.call(0x0048B814, [o.u32(RESOURCE_MGR), NAME_ARG]), [o.root()], False
            out = AT + 0x1000   # a FixedSafeString<32> as 0x0048BB48 makes it on its stack
            o.o.write(out, struct.pack('<4I', 0x006F5BF8, out + 0xC, 0x20, 0) + bytes(0x1C) + b'\0')
            got = o.call(0x0049B570, [out, NAME_ARG]) & 0xFF
            return '%x,%s' % (got, o.cstr(out + 0xC)), [o.root()], False
        if kind == 'bunreg':
            z = int(words[0], 16)
            mgr = o.u32(RESOURCE_MGR)
            if z == 2:
                o.call(0x0048BAB8, [mgr, 0])
            else:
                first = 0 if z else o.u32(mgr + 0x14) - 0x10
                o.call(0x0048B994, [mgr, first])
            return '-', [o.root()], False
        if kind == 'blis':
            k = int(words[0], 16)
            engine = o.u32(ENGINE)
            self.watch.clear()
            self.watch.start()
            try:
                o.call(0x00688938 if k else 0x00688A00, [engine + (0x10EC if k else 0x10B0)])
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(LISTENERS, 12)])
            return '-', [o.root()], False
        if kind == 'brecf':
            index, base = int(words[0], 16), rest[len(words[0]) + 1:] if len(words) > 1 else ''
            o.o.write(TEXT, base.encode() + b'\0')
            o.o.write(FORMAT, b'%s.szs\0')
            fmt = AT + 0x800   # the formatted name, as 0x004EEAC8 makes it
            o.call(0x00689650, [fmt, FORMAT, TEXT])
            self.watch.clear()
            self.watch.start()
            try:
                o.call(MAKE_RECORD, [o.u32(ROOT_PTR), index, fmt])
            finally:
                self.watch.stop()
            return '-', [o.root()], False
        if kind == 'bany0':
            o.put(o.u32(ROOT_PTR) + 0x1FD0, 0)
            return '-', [o.root()], False
        if kind == 'bmake':
            root = o.u32(ROOT_PTR)
            heap = o.u32(root + 0x1FA8)
            text = rest.strip()
            o.o.write(TEXT, text.encode() + b'\0')
            o.o.write(WORLD, b'World\0')
            o.o.write(ARG, struct.pack('<13I', SAFE_STRING, TEXT, heap, heap, 0x20, 0, 0, 0, 0, 0, 0, SAFE_STRING,
                                       WORLD) + bytes([7, 4, 0, 0, 0]))
            return '%x' % o.call(MAKE_RECORD_ROOT, [root, ARG, heap]), [o.root()], False
        if kind == 'binv':
            engine = o.u32(ENGINE)
            if engine:
                o.call(INVOKE, [engine + 0x10B0 + 0x24, int(words[0], 16)])
            return '-', [o.root()], False
        if kind == 'brec':
            index = int(words[0], 16)
            text = rest[len(words[0]) + 1:] if len(words) > 1 else ''
            o.o.write(TEXT, text.encode() + b'\0')
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            self.watch.clear()
            self.watch.start()
            try:
                o.call(MAKE_RECORD, [o.u32(ROOT_PTR), index, NAME_ARG])
            finally:
                self.watch.stop()
            return '-', [o.root()], False
        return '-', [], False

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}
