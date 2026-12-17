"""The sound system's start (0x00103230) on the original's side of startup_run.py: what each run of it allocated and
wrote, as block_compare.py's line, for comparison with tests/objects/sound_image.h's.

At the start's entry the used blocks of every heap of the tree are listed and a write watch begins; at its return the
watch stops, and the blocks used now and not before are the start's. The line lists them and the two words the start
sets (0x00711F50, the instance and its disposer; 0x00714CB8).
"""
import block_compare

SOUND = 0x00103230
GLOBALS = [(0x00711F50, 8), (0x00714CB8, 4)]


def heaps(u32, roots):
    """Every heap of the tree under the root heaps' array at `roots` ({count, max, items})."""
    out, todo = [], [u32(u32(roots + 8) + 4 * i) for i in range(u32(roots))]
    while todo:
        h = todo.pop()
        out.append(h)
        node = u32(h + 0x2C)
        while node != h + 0x28 and len(out) < 1000:
            todo.append(node - 0x38)
            node = u32(node + 4)
    return out


class SoundStart:
    """Hooks the start's entry and return in the original (an emulator with o.uc, o.read)."""

    def __init__(self, o, u32, roots, device, device_size):
        from unicorn import UC_HOOK_CODE
        self.o, self.u32, self.roots = o, u32, roots
        self.watch = block_compare.BlockWatch(o.uc, [(device, device_size)] + GLOBALS)
        self.before, self.ret_hook, self.line = None, None, None
        self.entry = o.uc.hook_add(UC_HOOK_CODE, self._on_entry, None, SOUND, SOUND)

    def _used(self):
        return {b for h in heaps(self.u32, self.roots) for b in block_compare.used_blocks(self.u32, h)}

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
        """At the start's return (called by the hook, or by the caller of an emulated call that ends at its return)."""
        if self.before is None:
            return
        self.watch.stop()
        if self.ret_hook is not None:
            self.o.uc.hook_del(self.ret_hook)
            self.ret_hook = None
        made = sorted(self._used() - self.before)
        self.before = None
        self.line = block_compare.blocks_line(self.o, self.watch, made + GLOBALS)

    def take(self):
        """The line of the last run, once: None when the start has not run since."""
        line, self.line = self.line, None
        return line

    def abandon(self):
        """After a fault inside the start: its hooks off, nothing to compare."""
        self.watch.stop()
        if self.ret_hook is not None:
            self.o.uc.hook_del(self.ret_hook)
            self.ret_hook = None
        self.before, self.line = None, None

    def close(self):
        self.abandon()
        self.o.uc.hook_del(self.entry)
