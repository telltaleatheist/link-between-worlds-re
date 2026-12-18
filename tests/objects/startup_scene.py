"""The tasks the root task's factories make (src/game/sead/task_scene.h) on the original's side of startup_run.py:

  'ktask a n [p]' 'ktask r n [p]'  a heap of n bytes in the first root heap, current meanwhile, and the factory of the audio task
                           (0x006887E0) or of the render task (0x0068821C) run in it; the blocks it makes are compared
  'kinst'                  the last task made takes the global instance place (0x004A07BC, 0x0014B1B0)
  'klist'                  the last task put in a list of the test's own (head at LIST, kept by the test)
  'kkid'                   the render task's nodes joined: the second and third under the first, the fourth under the second
  'kparts a b'             the pair at 0x007165A0 set to two objects of the test's (at a and b, 0 for none), whose slots
                           log "p0:<object>" and "p8:<object>" in the calls
  'kkid4' 'kkid5'          the fourth node with two nodes below the second ('kkid4: the second has the third and first
                           below it') or two nodes directly below it ('kkid5')
  'kkid2' 'kkid3'          the nodes joined the other way round, so the one the destructor takes first has a node beside
                           it and one below it ('kkid2': the first node has the fourth and third below it, the fourth has
                           the second below it), or a node below a node below it ('kkid3': a chain of all four)
  'knode n'                the n'th node (0 to 3) destroyed alone, the task and the others left
  'kdel'                   the last task destroyed through its first vtable slot (the block is not freed)

After each of the last four the words they change are printed whole, on both sides: the task's tree links, its place in
a list and its state, each node's tree links, the two instance globals, the instance byte, the list head.
"""
import struct

import arm_original
import block_compare
import startup_sound

FACTORY = {'a': 0x006887E0, 'r': 0x0068821C}
INSTANCE_GLOBAL = {'a': 0x00714E58, 'r': 0x00712F70}
MAKE_INSTANCE = {'a': 0x004A07BC, 'r': 0x0014B1B0}
NODES = {'a': [0x6C], 'r': [0x6C, 0xBC, 0x10C, 0x15C]}
INSTANCE_BYTE = {'a': 0xBC, 'r': 0x1AC}
ATTACH = 0x00490A18
PARAMETER = 0x1234
PARTS = 0x007165A0
PART_VT = arm_original.HEAP + 0x840    # the test's part class: {slot 0, 0, slot +8}
STUB0 = arm_original.HEAP + arm_original.HEAP_SIZE - 0x1000 + 0x100
STUB8 = STUB0 + 4
BX_LR = 0xE12FFF1E
CTX = arm_original.HEAP + 0x600       # the factory's argument {the heaps' array, the manager, the parameter}
MAKE = arm_original.HEAP + 0x620      # the heaps' array: the heap, then five words of zero
LIST = arm_original.HEAP + 0x700      # the test's list head


class SceneOps:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots):
        self.orig, self.name, self.hm, self.roots = orig, name, heap_mgr_ptr, roots
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])
        self.kind, self.task, self.listed, self.parts = None, 0, False, False
        self.hooks = []

    def reset(self):
        self.kind, self.task, self.listed, self.parts = None, 0, False, False
        self.close()

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        self.hooks = []

    def _part_hook(self, tag):
        from unicorn import arm_const as A

        def hook(uc, pc, size, user):
            self.orig.calls.append('%s:%x' % (tag, uc.reg_read(A.UC_ARM_REG_R0)))
        return hook

    def op(self, kind, rest):
        o = self.orig
        if kind == 'ktask':
            which, _, n = rest.partition(' ')
            n, _, param = n.partition(' ')
            n = int(n, 16)
            param = int(param, 16) if param else PARAMETER
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                o.o.write(MAKE, struct.pack('<6I', heap, 0, 0, 0, 0, 0))
                o.o.write(CTX, struct.pack('<3I', MAKE, 0, param))
                before = self._used()
                self.watch.clear()
                self.watch.start()
                try:
                    got = o.call(FACTORY[which], [CTX])
                finally:
                    self.watch.stop()
                made = sorted(self._used() - before)
                o.bl = block_compare.blocks_line(o.o, self.watch, made)
                o.call(0x0010983C, [mgr, prev])
                self.kind, self.task, self.listed = which, got, False
                answer += ',%x' % got
            return answer, [o.root()], False
        if kind == 'kparts':
            from unicorn import UC_HOOK_CODE
            a, b = (int(x, 16) for x in rest.split())
            o.o.write(PART_VT, struct.pack('<3I', STUB0, 0, STUB8))
            o.o.write(STUB0, struct.pack('<I', BX_LR))
            o.o.write(STUB8, struct.pack('<I', BX_LR))
            for obj in (a, b):
                if obj:
                    o.o.write(obj, struct.pack('<I', PART_VT))
            o.o.write(PARTS, struct.pack('<2I', a, b))
            if not self.hooks:
                self.hooks = [o.uc.hook_add(UC_HOOK_CODE, self._part_hook('p0'), None, STUB0, STUB0),
                              o.uc.hook_add(UC_HOOK_CODE, self._part_hook('p8'), None, STUB8, STUB8)]
                o.uc.ctl_flush_tb()
            self.parts = True
            return '-', [], False
        if self.task == 0:
            return '-', [], False
        t, k = self.task, self.kind
        if kind == 'kinst':
            o.call(MAKE_INSTANCE[k], [t])
        elif kind == 'klist':
            node = t + 0x34
            o.o.write(LIST, struct.pack('<3I', node, node, 1))
            o.o.write(node, struct.pack('<2I', LIST, LIST))
            o.o.write(t + 0x40, struct.pack('<I', LIST))
            self.listed = True
        elif kind == 'kkid':
            if k == 'r':
                for parent, child in ((0x6C, 0xBC), (0x6C, 0x10C), (0xBC, 0x15C)):
                    o.call(ATTACH, [t + parent, t + child])
        elif kind in ('kkid2', 'kkid3', 'kkid4', 'kkid5'):
            if k == 'r':
                tree = {'kkid2': ((0x6C, 0x15C), (0x6C, 0x10C), (0x15C, 0xBC)),
                        'kkid3': ((0x6C, 0x15C), (0x15C, 0xBC), (0xBC, 0x10C)),
                        'kkid4': ((0x15C, 0xBC), (0xBC, 0x10C), (0xBC, 0x6C)),
                        'kkid5': ((0x15C, 0xBC), (0x15C, 0x10C))}[kind]
                for parent, child in tree:
                    o.call(ATTACH, [t + parent, t + child])
        elif kind == 'knode':   # one node's destructor body (0x00490C38) alone: the first, second, third or fourth
            o.call(0x00490C38, [t + NODES[k][int(rest)]])
        elif kind == 'kdel':
            o.call(o.u32(o.u32(t)), [t])
        o.bl = self.pieces_line()
        return '-', [], False

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots) for b in block_compare.used_blocks(self.orig.u32, h)}

    def pieces(self):
        t, k = self.task, self.kind
        out = [(t + 0x10, 0x10), (t + 0x34, 0x10), (t + 0x60, 1), (t + INSTANCE_BYTE[k], 1),
               (0x00714E58, 4), (0x00712F70, 4)]
        out += [(t + n + 0x10, 0x10) for n in NODES[k]]
        if self.listed:
            out.append((LIST, 0xC))
        if self.parts:
            out.append((PARTS, 8))
        return sorted(out)

    def pieces_line(self):
        parts = []
        for at, size in self.pieces():
            data = self.orig.o.read(at, size)
            parts.append('B%x:%s:%s' % (at, data.hex(), '1' * size))
        return ' '.join(parts)
