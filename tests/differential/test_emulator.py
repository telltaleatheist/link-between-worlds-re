"""The emulator the original runs in (arm_original.Emulator; docs/testing.md, "Hooks and limits"), on small programs of
its own: a hook sees all the code it is put on whenever it is added, or adding it is refused; a run that never ends is
stopped at the same place every time; one that ends inside a block leaves the state of its last instruction; and no test or tool makes an emulator any other way."""
import struct

import arm_original
import native
from arm_original import A, Emulator, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_HOOK_MEM_WRITE
from check import past_emulator, test
from unicorn import UC_HOOK_INTR, UC_HOOK_MEM_INVALID, UC_HOOK_MEM_READ, UcError

BASE, END, BUFFER = 0x100000, 0x200000, 0x100800
NOP, LOOP_DOWN, RET = 0xE1A00000, 0xE2533001, 0xE12FFF1E   # mov r0, r0; subs r3, r3, #1; bx lr
ROUNDS = 10


def emulator(words):
    """An emulator with `words` at BASE, r3 the rounds a loop takes, r2 a buffer."""
    uc = Emulator()
    uc.mem_map(BASE, 0x1000)
    uc.mem_map(END, 0x1000)
    uc.mem_write(BASE, struct.pack('<%dI' % len(words), *words))
    uc.reg_write(A.UC_ARM_REG_R3, ROUNDS)
    uc.reg_write(A.UC_ARM_REG_R2, BUFFER)
    uc.reg_write(A.UC_ARM_REG_LR, END)
    return uc


# str r1, [r2]; ldr r1, [r2]; two nops; the loop's end: one block a round.
ONE_BLOCK = [NOP, NOP, 0xE5821000, 0xE5921000, NOP, NOP, LOOP_DOWN, 0x1AFFFFF7, RET]
# A round goes through a branch (to +0x10), then calls +0x40 and comes back to +0x18.
BLOCKS = [0xE1A0C00E, NOP, 0xEA000000, NOP, NOP, 0xEB000009, LOOP_DOWN, 0x1AFFFFF8, 0xE12FFF1C] + [NOP] * 7 + [NOP, RET]


@test('emulator_hooks', sources=[])
def hooks(c):
    seen = []

    def see(*_):
        seen.append(1)
    for what, kind, begin, end, want in (('code', UC_HOOK_CODE, BASE + 0x10, BASE + 0x10, ROUNDS),
                                         ('block', UC_HOOK_BLOCK, 1, 0, ROUNDS + 1),
                                         ('memory-read', UC_HOOK_MEM_READ, BUFFER, BUFFER + 3, ROUNDS),
                                         ('memory-write', UC_HOOK_MEM_WRITE, BUFFER, BUFFER + 3, ROUNDS)):
        uc = emulator(ONE_BLOCK)
        uc.emu_start(BASE, END, count=10_000)
        del seen[:]
        uc.hook_add(kind, see, None, begin, end)
        uc.reg_write(A.UC_ARM_REG_R3, ROUNDS)
        uc.emu_start(BASE, END, count=10_000)
        c.check(len(seen) == want, 'a %s hook added after its code had run saw %d of %d' % (what, len(seen), want))

    def late(words, kind, begin, end, site):
        """What a hook added at the third pass of `site` sees, or why it is refused."""
        uc, passes = emulator(words), []
        del seen[:]

        def add(uc_, pc, size, user):
            passes.append(pc)
            if len(passes) == 3:
                uc.hook_add(kind, see, None, begin, end)
        uc.hook_add(UC_HOOK_CODE, add, None, site, site)
        try:
            uc.emu_start(BASE, END, count=10_000)
        except RuntimeError as e:
            return str(e)
        return len(seen)
    here, two = BASE + 4, ROUNDS - 2   # the third round's own pass is still to come, then the rest
    for what, at, site, want in (('in a block a branch reaches', BASE + 0x10, here, two),
                                 ('in a called function', BASE + 0x40, here, two),
                                 ('at the return address, from the called function', BASE + 0x18, BASE + 0x40, two),
                                 ('in the block that is over', BASE + 8, BASE + 0x10, two - 1)):
        got = late(BLOCKS, UC_HOOK_CODE, at, at, site)
        c.check(got == want, 'a code hook added in the middle of a run, %s, saw %s of %d' % (what, got, want))
    got = late(ONE_BLOCK, UC_HOOK_MEM_WRITE, BUFFER, BUFFER + 3, here)
    c.check(got == two, 'a memory-write hook added in the middle of a run saw %s of %d' % (got, two))
    for what, kind, begin, end in (('ahead in the running block', UC_HOOK_CODE, BASE + 0x10, BASE + 0x10),
                                   ('behind in the running block', UC_HOOK_CODE, BASE, BASE),
                                   ('where it is added', UC_HOOK_CODE, here, here),
                                   ('on a range', UC_HOOK_CODE, BASE + 0x40, BASE + 0x44),
                                   ('on every block', UC_HOOK_BLOCK, 1, 0),
                                   ('on memory reads', UC_HOOK_MEM_READ, BUFFER, BUFFER + 3)):
        got = late(ONE_BLOCK, kind, begin, end, here)
        c.check('before the run' in str(got), 'a hook %s, added in the middle of a run, is not refused: %s' % (what, got))


@test('emulator_limit', sources=[])
def limit(c):
    """An endless loop of three blocks, one of them another length, that counts its rounds in r0."""
    endless = [NOP, 0xE2800001, 0xEAFFFFFF, NOP, NOP, 0xEAFFFFFF, 0xEAFFFFF8]

    def stopped(count, uc=None):
        uc = uc or emulator(endless)
        uc.reg_write(A.UC_ARM_REG_R0, 0)
        uc.emu_start(BASE, END, count=count)
        return uc.reg_read(A.UC_ARM_REG_PC), uc.reg_read(A.UC_ARM_REG_R0)
    for count, want in ((7000, (BASE, 1000)), (7001, (BASE, 1000)), (7003, (BASE + 0xC, 1001)), (7006, (BASE + 0x18, 1001))):
        uc = emulator(endless)
        got = stopped(count), stopped(count), stopped(count, uc), stopped(count, uc)
        c.check(got == (want,) * 4, 'a loop that never ends, given %d instructions, stops at %s, not at %s every time'
                % (count, ' '.join('%x,%d' % g for g in got), '%x,%d' % want))
    uc = emulator(ONE_BLOCK)   # 8 instructions a round and the return
    uc.emu_start(BASE, END, count=8 * ROUNDS + 1)
    c.check(uc.reg_read(A.UC_ARM_REG_PC) == END, 'a run of exactly its limit ends by itself')
    uc = emulator(ONE_BLOCK)
    uc.emu_start(BASE, END, count=10_000)
    uc.reg_write(A.UC_ARM_REG_R3, ROUNDS)
    uc.emu_start(BASE, BASE + 0x10, count=10_000)
    at = uc.reg_read(A.UC_ARM_REG_PC)
    c.check(at == BASE + 0x10, 'a run to the middle of a block that ran whole before ends at %x' % at)
    for what, k in (('no limit', {}), ('a clock', {'count': 5, 'timeout': 5})):
        try:
            emulator(ONE_BLOCK).emu_start(BASE, END, **k)
            c.check(False, 'a run with %s is not refused' % what)
        except ValueError:
            c.check(True, '')
    o, said = arm_original.Original(), []
    loop = o.stub([0xE2800001, 0xEAFFFFFD])   # add r0, r0, #1; b back to it
    for _ in range(2):
        try:
            o.call(loop)
        except RuntimeError as e:
            said.append('%s, r0 %d' % (e, o.uc.reg_read(A.UC_ARM_REG_R0)))
    c.check(len(said) == 2 and said[0] == said[1] and 'did not return in 2000000' in said[0] and said[0].endswith('r0 1000000'),
            'a call that never returns: %s' % said)


# mov r0, #1; add r0, r0, #2; cmp r0, #3; add r1, r1, #1: registers and flags changed in the block, before what ends it.
BEFORE = [0xE3A00001, 0xE2800002, 0xE3500003, 0xE2811001]
AFTER = [0xE2800005, 0xE3500000, RET]   # what must not have run: r0 and the flags again
BAD, MOVED, SVC = 0x900000, BASE + 0x100, 0xEF000024   # r4: an address with nothing there
STATE = [A.UC_ARM_REG_R0 + i for i in range(13)] + [A.UC_ARM_REG_SP, A.UC_ARM_REG_LR, A.UC_ARM_REG_CPSR, A.UC_ARM_REG_PC]
STORES = [0xE5820000, 0xE2800005, 0xE5921004, 0xE5820008]   # str r0, [r2]; add r0, r0, #5; ldr r1, [r2, #4]; str r0, [r2, #8]


@test('emulator_faults', sources=[])
def faults(c):
    """The state a run leaves when it ends inside a block, and what a hook reads there: the same as with a code hook on
    every instruction, which keeps the pc by itself. Each from the start of a run, and after a hook has set the pc: an
    svc's (as a thread switch does), one on an instruction, and each of them after a run of its own, in which a hook moves
    the pc past an instruction."""
    passed = []
    def ended(body, setup, moved, every):
        uc, log = emulator([NOP] * 0x60), []
        words = BEFORE + body + AFTER
        at = MOVED if moved else BASE
        if moved:
            uc.mem_write(BASE, struct.pack('<3I', NOP, SVC if 'svc' in moved else NOP, 0xEAFFFFFC))
            uc.mem_write(BASE + 0x40, struct.pack('<3I', NOP, 0xE2866001, RET))   # add r6, r6, #1: the one moved past
            uc.hook_add(UC_HOOK_CODE, lambda *_: uc.reg_write(A.UC_ARM_REG_PC, BASE + 0x48), None, BASE + 0x40, BASE + 0x40)
        uc.mem_write(at, struct.pack('<%dI' % len(words), *words))
        uc.reg_write(A.UC_ARM_REG_R4, BAD)

        def move(*_):
            if 'run' in moved:
                uc.reg_write(A.UC_ARM_REG_LR, END)
                uc.emu_start(BASE + 0x40, END, count=100)
                passed.append(uc.reg_read(A.UC_ARM_REG_R6))
            uc.reg_write(A.UC_ARM_REG_PC, MOVED)

        def interrupt(uc_, number, user):
            pc = uc.reg_read(A.UC_ARM_REG_PC)
            log.append((number, pc))
            if pc == BASE + 8 and moved:
                move()
            else:
                uc.emu_stop()
        if moved and 'svc' in moved or setup == 'interrupt':
            uc.hook_add(UC_HOOK_INTR, interrupt)
        if moved and 'svc' not in moved:
            uc.hook_add(UC_HOOK_CODE, move, None, BASE + 4, BASE + 4)
        if setup in (UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE, UC_HOOK_MEM_INVALID):
            def memory(uc_, access, address, size, value, user):
                log.append((access, address, value, [uc.reg_read(r) for r in STATE]))
                return False
            uc.hook_add(setup, memory)
        if setup == 'stop':
            uc.hook_add(UC_HOOK_MEM_WRITE, lambda *_: uc.emu_stop(), None, BUFFER + 8, BUFFER + 11)
        if every:
            uc.hook_add(UC_HOOK_CODE, lambda *_: None)
        try:
            uc.emu_start(BASE, END, count=1000)
            how = 'ended'
        except UcError as e:
            how = str(e)
        return how, [uc.reg_read(r) for r in STATE], log
    here = 4 * len(BEFORE)
    for what, body, setup, off in (
            ('a read', [0xE5945000], None, here), ('a write', [0xE5845000], None, here),
            ('a byte written', [0xE5C45000], None, here), ('a write with the base changed', [0xE5A45004], None, here),
            ('a block of words read past the end', [0xE8B800E0], None, here),
            ('a block of words written past the end', [0xE8A800E0], None, here),
            ('a jump to nothing', [0xE12FFF14], None, BAD), ('an undefined instruction', [0xE7F000F0], None, here),
            ('an svc', [SVC], None, here + 4), ('an svc whose handler stops', [SVC], 'interrupt', here + 4),
            ('an endless loop', [NOP, 0xEAFFFFFD], None, here),
            ('a stop from a memory hook', STORES, 'stop', here + 12),
            ('memory writes watched', STORES, UC_HOOK_MEM_WRITE, END), ('memory reads watched', STORES, UC_HOOK_MEM_READ, END),
            ('a write to nothing watched', [0xE5845000], UC_HOOK_MEM_INVALID, here)):
        for moved in (None, 'svc', 'hook', 'svc, a run', 'hook, a run'):
            if what == 'an svc' and moved and 'svc' in moved:   # its handler is there: the case after it
                continue
            got, want = ended(body, setup, moved, False), ended(body, setup, moved, True)
            pc = off if off >= BASE else off + (MOVED if moved else BASE)
            c.check(got == want and got[1][-1] == pc, '%s%s: %s, pc %x (%x), the state as with every instruction hooked: %s'
                    % (what, ', the pc set before by ' + moved if moved else '', got[0], got[1][-1], pc, got == want))
    c.check(passed and not any(passed), 'the runs made from a hook ran what theirs moved the pc past: %s' % passed)


@test('emulator_only', sources=[])
def only(c):
    """Every Python file of the tests and tools (the runner asks the same of each test's own files, so a file added later
    is asked too); a made-up one of each way shows it would be found."""
    files = [p for d in ('tests', 'tools') for p in sorted((native.ROOT / d).rglob('*.py'))]
    c.check(len(files) > 100, 'the files looked at: %d' % len(files))
    for p in files:
        rel = p.relative_to(native.ROOT).as_posix()
        for how in past_emulator(rel, p.read_text()):
            c.check(False, '%s: %r: the original runs in arm_original.Emulator only' % (rel, how))
    for text in ('from unicorn import UC_ARCH_ARM, Uc', 'import unicorn\nuc = unicorn.Uc(1, 2)', 'from unicorn import *',
                 'from unicorn import (UC_ARCH_ARM,\n    Uc)\nuc = Uc(UC_ARCH_ARM, 0)',
                 'from unicorn.unicorn_py3.unicorn import uclib', 'from unicorn import Uc as U'):
        c.check(past_emulator('tests/x.py', text), 'not found: %r' % text)
    c.check(not past_emulator('tests/x.py', 'from unicorn import UC_HOOK_CODE\nfrom unicorn import arm_const as A'), 'the constants are refused')
