"""The framework's slot +0x98 (0x00322CF4, the GPU's memory manager and the objects around it) on the original's side of
startup_run.py: what the slot allocated and wrote outside the manager's own bookkeeping (the bookkeeping is compared as
gpumem_run.py's state), as block_compare.py's line for comparison with tests/objects/gfx_image.h's, and the calls the
renderer's side would get (what ours hands the GpuDriver).

At the slot's entry the used blocks of every heap of the tree are listed and a write watch begins; at its return the
blocks the slot made that are the game's own (the two screen targets, the display state, the two buffers of words) and the
words it sets are listed. The GPU's memory (the manager's nodes, the blocks' command space and records, the driver's objects:
their sizes and places are in the heap tree) is the driver's, compared by the state and not by bytes (docs/fixes.md).

Two calls of the original are stood in for where ours hands the driver the contents: 0x00561B30 in 0x0057E870 (the commands
for a screen's buffers) and 0x00561C34 in 0x0057EAC0 (the default render state's), each logged with what ours logs.
"""
import struct

import arm_original
import block_compare

SLOT = 0x00322CF4
FRAMEWORK = 0x00714FA8
GLOBALS = [(0x00715160, 4), (0x00714FC0, 4), (0x00715148, 4), (0x0079DF64, 0x48)]
APPLY_SCREEN, APPLY_STATE = 0x0057E94C, 0x0057EAE4        # the two calls
STATE_INIT = 0x00491260                                   # the default render state's construction
STATE_AT = 0xE8000000                                     # the address both sides give its block


class GfxStart:
    """Hooks the slot's entry and return in the original (an emulator with o.uc, o.read)."""

    def __init__(self, o, u32, roots, device, device_size, log, heaps):
        from unicorn import UC_HOOK_CODE
        self.o, self.u32, self.roots, self.log, self.heaps = o, u32, roots, log, heaps
        self.watch = block_compare.BlockWatch(o.uc, [(device, device_size)] + GLOBALS)
        self.stack = block_compare.BlockWatch(o.uc, [(arm_original.STACK_TOP - 0x10000, 0x10000)])
        self.before, self.ret_hook, self.line = None, None, None
        uc = o.uc
        self.hooks = [uc.hook_add(UC_HOOK_CODE, self._on_entry, None, SLOT, SLOT),
                      uc.hook_add(UC_HOOK_CODE, self._on_screen, None, APPLY_SCREEN, APPLY_SCREEN),
                      uc.hook_add(UC_HOOK_CODE, self._on_state_init, None, STATE_INIT, STATE_INIT),
                      uc.hook_add(UC_HOOK_CODE, self._on_state, None, APPLY_STATE, APPLY_STATE)]
        self.screens = None   # set by startup_run: the function printing a ScreenSetup at an address

    def _used(self):
        return {b for h in self.heaps(self.u32, self.roots) for b in block_compare.used_blocks(self.u32, h)}

    def _skip(self, uc, to):
        from unicorn import arm_const as A
        uc.reg_write(A.UC_ARM_REG_R0, uc.reg_read(A.UC_ARM_REG_R1))   # the end of what would be written: the start
        uc.reg_write(A.UC_ARM_REG_PC, to)

    def _on_screen(self, uc, pc, size, user):
        from unicorn import arm_const as A
        self.log('A' + self.screens(uc.reg_read(A.UC_ARM_REG_R0)))
        self._skip(uc, pc + 4)

    def _on_state_init(self, uc, pc, size, user):
        self.stack.clear()
        self.stack.start()

    direct = False   # True: the state's commands are written, not stood in for

    def _on_state(self, uc, pc, size, user):
        if self.direct:
            return
        from unicorn import arm_const as A
        at = uc.reg_read(A.UC_ARM_REG_R0) - 0x68
        self.stack.stop()
        data = bytearray(self.o.read(at, 0xE8))
        for off in range(0, 0xE8, 4):   # the block's pointers to itself, at the made-up address
            if struct.unpack_from('<I', data, off)[0] == at + 0x68:
                struct.pack_into('<I', data, off, STATE_AT + 0x68)
        marks = [1 if at + i in self.stack.written else 0 for i in range(0xE8)]
        for i in range(0xE8):   # a byte not written here is the stack's leftover: ours prints it as 00
            if not marks[i]:
                data[i] = 0
        end = max((i + 1 for i in range(0xE8) if marks[i]), default=0)
        self.log('PB%x:%s:%s' % (STATE_AT, bytes(data[:end]).hex(), ''.join(str(m) for m in marks[:end])))
        self._skip(uc, pc + 4)

    def _on_entry(self, uc, pc, size, user):
        from unicorn import UC_HOOK_CODE
        from unicorn import arm_const as A
        self.before = self._used()
        self.watch.clear()
        self.watch.start()
        lr = uc.reg_read(A.UC_ARM_REG_LR)
        self.ret_hook = uc.hook_add(UC_HOOK_CODE, self._on_return, None, lr, lr)

    def _on_return(self, uc, pc, size, user):
        self.finish()

    def finish(self):
        """At the slot's return (called by the hook)."""
        if self.before is None:
            return
        self.watch.stop()
        self.stack.stop()
        if self.ret_hook is not None:
            self.o.uc.hook_del(self.ret_hook)
            self.ret_hook = None
        self.before = None
        u = self.u32
        fw = u(FRAMEWORK)
        pieces = []
        for at, size in ((u(fw + 0x11C), 0x64), (u(fw + 0x120), 0x64), (u(0x00715160), 0x100), (u(fw + 0x174), 0x80),
                         (u(fw + 0x180), 0x80)):
            if at:
                pieces.append((at, size))
        self.line = block_compare.blocks_line(self.o, self.watch, pieces + GLOBALS)

    def take(self):
        """The line of the last run, once: None when the slot has not run since."""
        line, self.line = self.line, None
        return line

    def abandon(self):
        """After a fault inside the slot: its hooks off, nothing to compare."""
        self.watch.stop()
        self.stack.stop()
        if self.ret_hook is not None:
            self.o.uc.hook_del(self.ret_hook)
            self.ret_hook = None
        self.before, self.line = None, None

    def close(self):
        self.abandon()
        for h in self.hooks:
            self.o.uc.hook_del(h)
