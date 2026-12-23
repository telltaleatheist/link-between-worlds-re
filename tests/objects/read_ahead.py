"""The field beyond an edge read ahead (src/game/common/object_00709df8.cpp, src/game/app/game_threads.cpp) on the original's side of
startup_run.py, after main and startup_boot.py's 'bprep' (the game's threads); tests/objects/read_ahead_ops.cpp runs ours. The world is
world_read.py's 'womake world', the map its 'womake map'. The kernel is modelled on both sides (ctr_kernel.py): the threads run, and time is
virtual.

  'ahsteps n'            the world's +0x80
  'ahask k n e m'        0x004EF64C for the place of the kind k, the number n, +0x08 e and +0x0A m
  'ahwake'               the parked threads woken, as the game's frame does (0x001E2720)
  'ahresume'             the thread resumed through its slot +0x44 (0x0025D624)
  'ahwait'               0x003AE7C4 on the thread
  'ahsleep us w'         0x001E256C
  'ahslow k ns'          the k-th read from the ROM from now on takes that long
  'ahnone x'             x 'engine', 'thread', 'root', 'map', 'busy', 'parked' or 'world': null; 'loader': the request's
  'ahproc n'             the thread's processor (+0x88)
  'ahmap'                the map in use given the stage and the stages' states of the test's own ('tstage')
  'ahshow'               nothing

What each but 'ahsteps' and 'ahnone' leaves: its answer; what was read ahead (startup_neighbor.py's record), the place it is of, its file's name, the byte +0x1FF0 of the
resource root and the time; and the heaps, but while the thread reads: what is on its stack joins the heap that holds the stack on the 3DS,
and ours is the system's. The threads, the busy array and the parked list are compared byte by byte.
"""
import struct

import arm_original
import block_compare

OPS = ('ahsteps', 'ahask', 'ahwake', 'ahresume', 'ahwait', 'ahsleep', 'ahslow', 'ahnone', 'ahproc', 'ahmap', 'ahshow')
PLACE = arm_original.HEAP + 0x3FF000   # a room
ASK, WAKE_ALL, WAIT_IDLE, SLEEP_FOR = 0x004EF64C, 0x001E2720, 0x003AE7C4, 0x001E256C
ROM_READ, CPU_LIMIT = 0x003C9C94, 0x00102E08
ENGINE, ROOT, MAP, BUSY, PARKED, WORLD = 0x00712468, 0x00712538, 0x0070C8E0, 0x00712588, 0x007125B0, 0x00709DF8
NONE = {'engine': ENGINE, 'root': ROOT, 'map': MAP, 'busy': BUSY, 'parked': PARKED, 'world': WORLD}
THREAD, STOP = 0x1128, 0x1FF0
BUDGET = 600_000_000


class ReadAheadOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.slow, self.limits, self.hooked = orig, [0, 0], [], False
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._limit, None, CPU_LIMIT, CPU_LIMIT))

    def reading(self):
        """Whether the thread is reading. The slot it reads into has given its heaps back by then and the new +4 is made last, so the slots'
        +4 is told as 0 meanwhile, on both sides."""
        engine = self.orig.u32(ENGINE)
        thread = self.orig.u32(engine + THREAD) if engine else 0
        return bool(thread) and self.orig.u32(thread + 0x10C) == 2

    def _limit(self, uc, pc, size, user):
        """The program's share of the second processor, which a PC does not have: 30% while a request runs, 20% after."""
        o = self.orig
        self.limits.append(o.reg(0))
        assert self.limits[-1] == (0x1E if len(self.limits) % 2 else 0x14)
        o.ret(0)
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _read(self, uc, pc, size, user):
        """After the RomFS's own hook has answered, whose call only returns."""
        if self.slow[0]:
            self.slow[0] -= 1
            if not self.slow[0]:
                uc.reg_write(self.orig.A.UC_ARM_REG_PC, uc.reg_read(self.orig.A.UC_ARM_REG_LR))
                self.orig.kernel.wait(self.slow[1])

    def _call(self, at, *args):
        boot = self.orig.boot
        boot.watch.start()   # not cleared: every byte written since 'bprep' is compared
        try:
            return self.orig.call(at, list(args), budget=BUDGET)
        finally:
            boot.watch.stop()

    def op(self, kind, rest):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        u, w = o.u32, rest.split()
        x = lambda i: int(w[i], 16)
        world, engine = u(WORLD), u(ENGINE)
        thread = u(engine + THREAD) if engine else 0
        answer = '-'
        if kind == 'ahsteps':
            o.put(world + 0x80, x(0))
            return '-', [], False
        elif kind == 'ahask':
            o.o.write(PLACE, struct.pack('<b3xIhBx', (x(0) + 0x80 & 0xFF) - 0x80, x(1), (x(2) + 0x8000 & 0xFFFF) - 0x8000, x(3)))
            answer = '%x' % self._call(ASK, world, PLACE)
        elif kind == 'ahwake':
            self._call(WAKE_ALL, u(PARKED))
        elif kind == 'ahresume':
            self._call(u(u(thread) + 0x44), thread)
        elif kind == 'ahwait':
            self._call(WAIT_IDLE, thread)
        elif kind == 'ahsleep':
            self._call(SLEEP_FOR, x(0), x(1))
        elif kind == 'ahslow':
            if not self.hooked:   # after every other hook there, which answer first
                self.hooked = True
                o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._read, None, ROM_READ, ROM_READ))
            self.slow[:] = [x(0), x(1)]
        elif kind == 'ahnone':
            o.put({'thread': engine + THREAD, 'loader': thread + 0x108}.get(w[0]) or NONE[w[0]], 0)
            return '-', [], False
        elif kind == 'ahproc':
            o.put(thread + 0x88, x(0))
        elif kind == 'ahmap':
            import stage_read
            for at in (0x38, 0x5B50, 0x769C, 0x76A0):
                o.put(u(MAP) + at, u(stage_read.OBJECT + at))
        if len(self.limits) % 2 == 0:
            self.limits.clear()
        root, world = u(ROOT), u(WORLD)
        place = '-'
        if world:
            place = '%s;%s;%s' % (o.neighbor._words(u(world + 0xD4)), o.o.read(world + 0xD8, 12).hex(), o.cstr(world + 0xF0))
        o.bl = block_compare.blocks_line(o.o, o.boot.watch, o.boot.thread_pieces())
        return '%s;%s;%s;%x' % (answer, place, o.u8(root + STOP) if root else '-', o.kernel.now), [] if self.reading() else [o.root()], False
