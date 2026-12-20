"""The primitive renderer (src/game/graphics/primitive_renderer.h, docs/render-task.md) on the original's side of
startup_run.py, after main and the run:

  'primheap n'    a heap of n bytes in the task manager's first heap (made as startup_render.py's 'rtask' makes its own)
  'primfill k'    a block taken from that heap so that k bytes are left for one block (0x0058035C, alignment 4)
  'primsing h'    with the heap current, the renderer made (0x00494F60) in it (h 1) or with no heap given (h 0): the
                  blocks made and its two words (0x00715190)
  'primprep h p'  with the heap current, the renderer's prepare (0x004950E8) on it with the heap (h 1) or none (h 0), for
                  the file `p` ('b' the game's own, World/Shader/primitive_renderer_ctr.bsm, from the player's dump on
                  both sides; 'm' a file the dump does not have): the blocks made, every byte written in them, the
                  renderer's +0x20, and the heaps' trees after the shader object is freed
  'primdel'       the renderer's singleton disposer destroyed (0x00495030): every byte written in the blocks made before
                  and the two words

The meshes' part of the prepare (0x00497378 to 0x004978B8, ALBW-142's) is skipped on this side and stood in for on
ours (PrimitiveRendererCTR::sMakeMeshes): each logs 'M<the renderer's implementation>', and leaves the two registers
the part sets for the tail (sl 0, fp 1) as it would.
"""
import struct

import arm_original
import block_compare
import startup_sound

OPS = ('primheap', 'primfill', 'primsing', 'primprep', 'primdel')
INSTANCE = 0x00715190   # sInstance, then sSingletonDisposer_
MAKE, PREPARE, DISPOSE = 0x00494F60, 0x004950E8, 0x00495030
MESHES, MESHES_END = 0x00497378, 0x004978BC
NEW_IN, ROOM, SET_CURRENT = 0x0010CEE0, 0x0058035C, 0x0010983C
FRAMEWORK = 0x00714FA8
SAFE_STRING = 0x006F5988
AT = arm_original.HEAP + 0x1C0000   # clear of the other modules' areas
PATH = AT                           # a SafeString {vtable, its characters}, the characters from +0x10
PATHS = {'b': 'World/Shader/primitive_renderer_ctr.bsm', 'm': 'World/Shader/no_such_renderer.bsm'}


class PrimOps:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (INSTANCE, 8)])
        self.hooks = []
        self.reset()

    def reset(self):
        self.close()
        self.heap, self.made = 0, []

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        self.hooks = []

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig

        def meshes(uc, pc, size, user):
            A = o.A
            o.calls.append('M%x' % uc.reg_read(A.UC_ARM_REG_R4))
            uc.reg_write(A.UC_ARM_REG_R10, 0)   # sl
            uc.reg_write(A.UC_ARM_REG_R11, 1)   # fp
            uc.reg_write(A.UC_ARM_REG_PC, MESHES_END)

        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, meshes, None, MESHES, MESHES))

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}

    def _whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))

    def _in_heap(self, call):
        """`call` with the test's heap current and the original's writes watched (the RomFS's reads among them): its
        result and the blocks it made."""
        o = self.orig
        mgr = o.u32(self.hm)
        before = self._used()
        self.watch.clear()
        prev = o.call(SET_CURRENT, [mgr, self.heap])
        self.watch.start()
        o.rom.watch = self.watch
        try:
            got = call()
        finally:
            self.watch.stop()
            o.rom.watch = None
            o.call(SET_CURRENT, [mgr, prev])
        return got, sorted(self._used() - before)

    def op(self, kind, rest):
        o = self.orig
        if not self.hooks:
            self._install()
        words = rest.split()
        tm = o.u32(o.u32(FRAMEWORK) + 0x1C)
        if kind == 'primheap':
            heap = o.call(0x0010B954, [int(words[0], 16), self.name, o.u32(tm + 0x74), 1, 0])
            self.heap = heap
            return '%x' % (o.u32(heap + 0x1C) if heap else 0), [o.u32(tm + 0x74)], False
        if kind == 'primfill':
            room = o.call(ROOM, [self.heap, 4])
            k = int(words[0], 16)
            if room > k:
                o.call(NEW_IN, [room - k, self.heap, 4])
            return '%x' % o.call(ROOM, [self.heap, 4]), [o.u32(tm + 0x74)], False
        if kind == 'primsing':
            given = self.heap if int(words[0], 16) else 0
            got, made = self._in_heap(lambda: o.call(MAKE, [given]))
            self.made += made
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                        self._whole([(INSTANCE, 8)])) if x)
            return '%x' % got, [o.u32(tm + 0x74)], False
        if kind == 'primprep':
            r = o.u32(INSTANCE)
            if not r:
                return '-', [], False
            given = self.heap if int(words[0], 16) else 0
            text = PATHS[words[1]].encode()
            o.o.write(PATH, struct.pack('<2I', SAFE_STRING, PATH + 0x10) + bytes(8) + text + b'\0')
            _, made = self._in_heap(lambda: o.call(PREPARE, [r, given, PATH]))
            self.made += made
            o.bl = block_compare.blocks_line(o.o, self.watch, made + [(r + 0x20, 4)])   # and the renderer's +0x20
            return '%x' % o.u32(r + 0x20), [o.u32(tm + 0x74)], False
        if kind == 'primdel':
            disposer = o.u32(INSTANCE + 4)
            if not disposer:
                return '-', [], False
            self.watch.clear()
            self.watch.start()
            try:
                o.call(DISPOSE, [disposer])
            finally:
                self.watch.stop()
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, self.made),
                                        self._whole([(INSTANCE, 8)])) if x)
            return '-', [o.u32(tm + 0x74)], False
        return '-', [], False
