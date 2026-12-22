"""The 3DS kernel's scheduling of the game's threads, on the original's side of the differential tests: the same rules
as src/game/sdk/kernel.cpp (docs/native-objects.md, "Threads"), over Unicorn.

The original's own nn::os code runs (its locks, semaphores and queues); this answers the kernel calls they make and
switches the emulator between threads, register set by register set:

  svc 0x0A SleepThread       0 yields to a ready thread of the same priority; more waits that many nanoseconds of
                             virtual time
  svc 0x22 ArbitrateAddress  type 0 signals (up to r3 threads, all when negative), type 1 waits while the word at r1
                             is less than r3
  svc 0x24 WaitSynchronization1, no timeout, on a thread's handle: returns once the thread has ended
  svc 0x23 CloseHandle       on an ended thread's handle: the handle names no thread from then on (a running
                             thread's is not modelled and stops)

One core: the runnable thread of the highest priority (the lowest number) runs; among equals, the one that became
runnable first. A thread made runnable (started, signalled, its timeout reached) takes the core at once from a thread
of a lower priority. With no thread runnable, virtual time moves to the earliest timeout. Each thread has its own
TLS block (CP15's c13 c0 3).

A thread starts with its entry's argument in r0, its stack top in sp and `exit_at` in lr: arriving there ends it, as
nn::os's start ends a thread whose function returns. The caller adds a code hook at `exit_at` that calls
`thread_exit`. Reusable beyond the start-up (ALBW-134 runs the original past the run with it): `Kernel(uc,
main_tls)`, then `create` from the hook of the game's thread start, `svc` from the emulator's interrupt hook,
`thread_exit` from the hook at the exit address.
"""
from unicorn import arm_const as A

MAIN_PRIORITY = 0x30   # the exheader's
LOWEST_PRIORITY = 0x3F
RESULT_PRIORITY_REFUSED = 0xE0E01BFD   # kernel.h's placeholder: the 3DS kernel's own result is not checked
SLEEP, ARBITRATE, CLOSE, WAIT1 = 0x0A, 0x22, 0x23, 0x24

_REGS = ([getattr(A, 'UC_ARM_REG_R%d' % i) for i in range(13)] +
         [A.UC_ARM_REG_SP, A.UC_ARM_REG_LR, A.UC_ARM_REG_PC, A.UC_ARM_REG_CPSR, A.UC_ARM_REG_FPSCR,
          A.UC_ARM_REG_C13_C0_3] + [getattr(A, 'UC_ARM_REG_D%d' % i) for i in range(32)])


class Stuck(Exception):
    """Every thread waits with no timeout: the 3DS would hang here."""


class Thread:
    def __init__(self, handle, priority, order, tls):
        self.handle, self.priority, self.order, self.tls = handle, priority, order, tls
        self.state = 'runnable'   # or 'waiting', 'ended'
        self.context = None       # the registers while another thread holds the core
        self.wait_address = None
        self.wait_handle = None
        self.timed, self.wake_at, self.wait_order = False, 0, 0
        self.on_resume = []       # what the thread does as it takes the core again (the rest of a call it made)
        self.closed = False       # its handle closed (svc 0x23)


class Kernel:
    def __init__(self, uc, main_tls):
        self.uc = uc
        self.order = 1
        self.now = 0
        self.main = Thread(0, MAIN_PRIORITY, self._next(), main_tls)
        self.threads = [self.main]
        self.current = self.main
        self.switches = 0

    def _next(self):
        self.order += 1
        return self.order

    def _save(self):
        return [self.uc.reg_read(r) for r in _REGS]

    def _load(self, context):
        for r, v in zip(_REGS, context):
            self.uc.reg_write(r, v)

    def _runnable(self, t):
        t.state, t.wait_address, t.wait_handle, t.timed = 'runnable', None, None, False
        t.order = self._next()

    def _best(self):
        best = None
        for t in self.threads:
            if t.state == 'runnable' and (best is None or (t.priority, t.order) < (best.priority, best.order)):
                best = t
        return best

    def reschedule(self):
        """Hands the core to the thread that should hold it now. Called with the running thread's registers as they
        should be when it runs again (its pc past the call)."""
        best = self._best()
        if best is None:
            timed = [t for t in self.threads if t.state == 'waiting' and t.timed]
            if not timed:
                raise Stuck('every game thread is waiting with no timeout')
            self.now = min(t.wake_at for t in timed)
            for t in sorted((t for t in timed if t.wake_at <= self.now), key=lambda t: t.wake_at):
                self._runnable(t)
            best = self._best()
        if best is not self.current:
            if self.current.state != 'ended':
                self.current.context = self._save()
            self.current = best
            self._load(best.context)
            best.context = None
            self.switches += 1
            pending, best.on_resume = best.on_resume, []
            for f in pending:
                f()

    # --- the calls ---
    def create(self, entry, argument, stack_top, priority, handle, tls, exit_at, cpsr, fpscr, then=None):
        """svc 0x08 CreateThread with the kernel's priority: call with the caller's registers set as they are after
        the call. `then` is the rest of the caller's call, run when the caller holds the core again. None, and no
        thread, for a priority outside 0 to 0x3F, which the kernel refuses (kernel.cpp)."""
        if not 0 <= priority <= LOWEST_PRIORITY:
            return None
        t = Thread(handle, priority, self._next(), tls)
        context = [0] * len(_REGS)
        context[0] = argument
        context[13] = stack_top & ~7
        context[14] = exit_at
        context[15] = entry
        context[16] = cpsr
        context[17] = fpscr
        context[18] = tls
        t.context = context
        self.threads.append(t)
        me = self.current
        self.reschedule()
        if then:
            if self.current is me:
                then()
            else:
                me.on_resume.append(then)
        return t

    def svc(self, number):
        """One of the calls above, from the interrupt hook (pc already past the svc); False for any other."""
        reg = self.uc.reg_read
        me = self.current
        if number == SLEEP:
            ns = reg(A.UC_ARM_REG_R0) | reg(A.UC_ARM_REG_R1) << 32
            if ns >> 63:
                raise Stuck('a sleep of a negative time, which the kernel\'s handling of was not read')
            if ns == 0:
                me.order = self._next()
            else:
                self._sleep(ns)
        elif number == ARBITRATE:
            address, kind = reg(A.UC_ARM_REG_R1), reg(A.UC_ARM_REG_R2)
            value = reg(A.UC_ARM_REG_R3)
            value = value - (1 << 32) if value >> 31 else value
            self.uc.reg_write(A.UC_ARM_REG_R0, 0)
            if kind == 1:
                word = int.from_bytes(self.uc.mem_read(address, 4), 'little')
                word = word - (1 << 32) if word >> 31 else word
                if word < value:
                    me.state, me.wait_address, me.wait_order = 'waiting', address, self._next()
            elif kind == 0:
                woken = 0
                while value < 0 or woken < value:
                    waiting = [t for t in self.threads if t.state == 'waiting' and t.wait_address == address]
                    if not waiting:
                        break
                    self._runnable(min(waiting, key=lambda t: (t.priority, t.wait_order)))
                    woken += 1
            else:
                raise Stuck('an address arbitration of type %d, which the game\'s code here does not use' % kind)
        elif number == WAIT1:
            handle = reg(A.UC_ARM_REG_R0)
            target = self._of_handle(handle)
            if target is None:
                raise Stuck('a wait on the handle 0x%x, which is no thread the game started' % handle)
            self.uc.reg_write(A.UC_ARM_REG_R0, 0)
            if target.state != 'ended':
                me.state, me.wait_handle = 'waiting', handle
        elif number == CLOSE:
            handle = reg(A.UC_ARM_REG_R0)
            target = self._of_handle(handle)
            if target is None:
                raise Stuck('a close of the handle 0x%x, which is no thread the game started' % handle)
            if target.state != 'ended':
                raise Stuck('a running thread\'s handle closed, which is not modelled')
            target.closed = True
            self.uc.reg_write(A.UC_ARM_REG_R0, 0)
        else:
            return False
        self.reschedule()
        return True

    def _sleep(self, ns):
        me = self.current
        me.state, me.timed, me.wake_at = 'waiting', True, self.now + ns

    def wait(self, ns):
        """The running thread waits `ns` nanoseconds in a call the tests answer (its pc already past it): the others run
        meanwhile, as in the 3DS's own wait for an interrupt."""
        self._sleep(ns)
        self.reschedule()

    def _of_handle(self, handle):
        return next((t for t in self.threads if t.handle == handle and t is not self.main and not t.closed), None)

    def thread_exit(self):
        """The running thread's function returned."""
        me = self.current
        me.state = 'ended'
        for t in self.threads:
            if t.state == 'waiting' and t.wait_handle == me.handle:
                self._runnable(t)
        self.reschedule()
