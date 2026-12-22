"""The original alone, run on past the port's stops through the game's own frames (docs/render-task.md, "The 3D slider"):
the main loop's door (0x00496678) with every static initializer run and the 3DS's services answered. The answers are
stand-ins, not a 3DS's: every service or kernel call the tests do not model succeeds with zeros (startup_run.py), the
functions in ANSWERS give the words beside them. A run ends as the render task's calc (0x0014B610) would run once more
than the frames asked for."""
import struct

import startup_run

CALC = 0x0014B610        # the render task's slot +0x58, once a frame
# The static initializers: each entry an address less the entry's own. Two make a system call
# the harness doesn't answer (0x27 at 0x00115F14, 0x13 at 0x00115EFC), which ends them there.
INIT_TABLE, INIT_TABLE_END, INITS_LEFT_OUT = 0x006FD2C0, 0x006FE5F8, (0x005A39C8, 0x005F30B8)
ANSWERS = {0x00108CDC: 0,            # an applet made ready
           0x00152220: 0,            # StreetPass's start, on the Save thread: it waits for its service for good
           0x003C7DEC: 0xC8A04554}   # the save data asked for: none
VBLANK_CALL = 0x006018FC              # the loop's call of the wait for the refresh
SWAP = 0x003E34D8                    # the GPU service's buffer swap, once a screen
# Where each camera function has just read the slider, and the register it is in then.
READS = {0x003E2894: 'S18', 0x005646B4: 'S0', 0x003E25A4: 'S27'}


class Frames:
    """One run: `before(n)` is called as calc n starts (from 1), and what each calc saw is kept."""

    def __init__(self, orig, count, before):
        self.orig, self.count, self.before = orig, count, before
        self.starts = []    # for each calc: (the two vblank counts, the kernel's time)
        self.reads = []     # for each calc: [(where, the slider's bits)]
        self.waits = []     # for each wait for the refresh: whether another thread ran before it was over
        self.done = False

    def initialize(self):
        o = self.orig
        for at in range(INIT_TABLE, INIT_TABLE_END, 4):
            f = (at + o.u32(at)) & 0xFFFFFFFF
            if f not in INITS_LEFT_OUT:
                o.call(f, [])

    def run(self):
        """The door, to calc count + 1."""
        from unicorn import UC_HOOK_CODE
        o, uc, A = self.orig, self.orig.uc, self.orig.A
        o.past_stops = True

        def calc(uc_, pc, size, user):
            if len(self.starts) == self.count:
                self.done = True
                uc.reg_write(A.UC_ARM_REG_PC, startup_run.arm_original.RETURN)
                return
            g = startup_run.GPU_STATE
            self.starts.append((struct.unpack('<2I', o.o.read(g + 0x154, 8)), o.kernel.now))
            self.reads.append([])
            self.before(len(self.starts))

        def read(uc_, pc, size, user):
            self.reads[-1].append((pc, uc.reg_read(getattr(A, 'UC_ARM_REG_' + READS[pc]))))

        def answer(uc_, pc, size, user):
            o.ret(ANSWERS.get(pc, 0))
            uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

        def wait(uc_, pc, size, user):
            self.waits.append(o.kernel.switches)

        def waited(uc_, pc, size, user):
            self.waits[-1] = o.kernel.switches - self.waits[-1]

        hooks = [uc.hook_add(UC_HOOK_CODE, calc, None, CALC, CALC),
                 uc.hook_add(UC_HOOK_CODE, waited, None, startup_run.VBLANK_WAIT, startup_run.VBLANK_WAIT)]
        hooks.append(uc.hook_add(UC_HOOK_CODE, wait, None, VBLANK_CALL, VBLANK_CALL))
        hooks += [uc.hook_add(UC_HOOK_CODE, read, None, a, a) for a in READS]
        hooks += [uc.hook_add(UC_HOOK_CODE, answer, None, a, a) for a in list(ANSWERS) + [SWAP]]
        uc.ctl_flush_tb()
        try:
            o.op('door')
        finally:
            for h in hooks:
                uc.hook_del(h)
            o.past_stops = False


def original():
    """A new original's side of its own, booted by main."""
    o = startup_run.arm_original.Original()
    code = startup_run.arm_original.code_bin_path().read_bytes()
    startup_run.LITS[0] = startup_run.literals_line(code)
    startup_run._hooks(o.uc)
    return startup_run._Original(o, code)
