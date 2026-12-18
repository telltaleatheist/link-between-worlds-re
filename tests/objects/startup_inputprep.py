"""The input task (src/game/sead/controller_mgr.h) on the original's side of startup_run.py, after main, made as the root
task's request makes it (0x0048E718: the factory 0x006887A8 with a null word, then the callback 0x0048D1EC) and
prepared (0x0048D288):

  'iprep n'                a heap of n bytes in the first root heap, current meanwhile: the factory run in it, the
                           callback, and the prepare; every block made is printed (bytes it wrote marked) with the
                           instance word (0x00714EE8)
  'idel'                   the last task destroyed through its first vtable slot (0x0048D484; its block not freed): the
                           instance word

nn::hid's calls are hooked (their code replaced by a return) and logged in the calls, in order: its start (0x00101434,
'hi'), the pad reader's constructor (0x003D5684, 'pr'), the touch panel's device (0x003D37F4, 'td', which answers the
3DS's 0x0079D0A0) and the accelerometer reader's constructor (0x003D52C4, 'ac'). The two constructors answer the reader
they were given, as on the 3DS. The first 'iprep' runs the static initializer 0x005EDD90 first, as the 3DS's start-up
does before main (the emulator's start does not run it): it sets the pointer that is not on the panel (0x00714EC8,
0x00714ED0) that the controller's constructor copies.
"""
import struct

import block_compare
import startup_sound

FACTORY, CALLBACK, PREPARE = 0x006887A8, 0x0048D1EC, 0x0048D288
INITIALIZER = 0x005EDD90
INSTANCE = 0x00714EE8
TOUCH_DEVICE = 0x0079D0A0
BX_LR = 0xE12FFF1E


class InputPrep:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, ctx, make):
        self.orig, self.name, self.hm, self.roots = orig, name, heap_mgr_ptr, roots
        self.ctx, self.make = ctx, make
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (INSTANCE, 4)])
        self.hooks, self.patched = [], {}
        self.task = 0

    def reset(self):
        self.close()
        self.task = 0

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        if self.hooks:
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.patched = [], {}

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig

        def logged(tag, answer):
            def hook(uc, pc, size, user):
                o.calls.append(tag + ':')
                if answer is not None:
                    o.ret(answer())
            return hook

        handlers = {
            0x00101434: logged('hi', None),
            0x003D5684: logged('pr', lambda: o.reg(0)),
            0x003D37F4: logged('td', lambda: TOUCH_DEVICE),
            0x003D52C4: logged('ac', lambda: o.reg(0)),
        }
        for a in handlers:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, h, None, a, a) for a, h in handlers.items()]
        o.uc.ctl_flush_tb()

    def op(self, kind, rest):
        o = self.orig
        if kind == 'iprep':
            if not self.hooks:
                self._install()
                o.call(INITIALIZER, [])
            n = int(rest, 16)
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                o.o.write(self.make, struct.pack('<6I', heap, 0, 0, 0, 0, 0))
                o.o.write(self.ctx, struct.pack('<3I', self.make, 0, 0))
                heaps_before = set(startup_sound.heaps(o.u32, self.roots))
                before = self._used()
                self.watch.clear()
                self.watch.start()
                try:
                    task = o.call(FACTORY, [self.ctx])
                    answer += ',%x' % task
                    if task:
                        o.call(CALLBACK, [task])
                        o.call(PREPARE, [task])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                self.task = task
                if task:
                    made = sorted(self._used() - before)
                    for h in set(startup_sound.heaps(o.u32, self.roots)) - heaps_before:
                        made = [b for b in made if not b[0] <= h < b[0] + b[1]]
                    o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                                self.whole([(INSTANCE, 4)])) if x)
            return answer, [o.root()], False
        if kind == 'idel':
            if self.task:
                o.call(o.u32(o.u32(self.task)), [self.task])
            self.task = 0
            o.bl = self.whole([(INSTANCE, 4)])
            return '-', [], False
        return '-', [], False

    def whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, size).hex(), '1' * size) for at, size in sorted(pieces))

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}
