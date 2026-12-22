"""Run functions from the original code.bin in the Unicorn ARM emulator.

Only self-contained code works here: a function that calls the system or another function we have not mapped
data for has nothing to call into. Used by the differential tests only, never by the game.

code.bin is the player's own, decrypted and decompressed (tools/dump_check.py --extract-code). The tests read it from
ALBW_CODE_BIN, else code.bin in the repo root (git-ignored). Its SHA-1 is checked: the addresses are the USA release's.

The CPU is the ARM11 MPCore (UC_CPU_ARM_11MPCORE), the 3DS's own core family; ALBW_CPU=1176 picks the
ARM1176 instead. Both are ARMv6K with VFPv2. Floating point starts as the game's threads run it: FPSCR
0x03000000 (flush-to-zero and default-NaN, round to nearest, no traps), docs/arm-arithmetic.md. ALBW_FPSCR
starts it differently, to see whether a result depends on it.

Calls follow the VFP variant of the ARM calling convention, which the game's code uses: integer arguments in
r0-r3 then the stack, floats in s0-s15, results in r0 (or r0:r1) and s0.
"""
import ctypes
import hashlib
import os
import struct
from pathlib import Path

import native
from unicorn import (UC_ARCH_ARM, UC_HOOK_BLOCK, UC_HOOK_CODE, UC_HOOK_INSN_INVALID, UC_HOOK_INTR, UC_HOOK_MEM_WRITE,
                     UC_MODE_ARM, UcError)
from unicorn import arm_const as A
from unicorn.unicorn_py3.arch.arm import UcAArch32
from unicorn.unicorn_py3.unicorn import uclib

ROOT = Path(__file__).resolve().parents[2]
SHA1 = 'e6ab7d66ee62e879248b0660aaf38d22202e604b'
WHAT = "The Legend of Zelda: A Link Between Worlds (USA) code.bin"

# The segments as the 3DS maps them (the exheader's code set info; tools/dump_check.py prints them).
TEXT, TEXT_SIZE = 0x100000, 5841180
RODATA, RODATA_SIZE = 0x693000, 439800
DATA, DATA_SIZE = 0x6FF000, 166384
BSS_SIZE = 555588
PAGE = 0x1000

STACK_TOP = 0x10000000          # the stack grows down from here
STACK_SIZE = 0x100000
HEAP = 0x20000000               # scratch memory the tests fill and read
HEAP_SIZE = 0x400000                # the last page holds stubs: code written by the tests (stub())
RETURN = 0x08000000             # a mapped address nothing runs: emulation stops on arriving here
FPSCR_START = 0x03000000


def up(n):
    return (n + PAGE - 1) // PAGE * PAGE


def code_bin_path():
    if os.environ.get('ALBW_CODE_BIN'):
        return Path(os.environ['ALBW_CODE_BIN'])
    return ROOT / 'code.bin'


def f32_bits(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def bits_f32(b):
    return struct.unpack('<f', struct.pack('<I', b & 0xFFFFFFFF))[0]


class _Run(ctypes.Structure):
    """tests/native/block_count.c's albw_run."""
    _fields_ = [('left', ctypes.c_int64), ('address', ctypes.c_uint64), ('size', ctypes.c_uint32),
                ('over', ctypes.c_uint32), ('stop', ctypes.c_void_p)]


_counter = []


def _count_block():
    if not _counter:
        _counter.append(ctypes.cast(ctypes.CDLL(str(native.block_counter())).albw_count_block, ctypes.c_void_p))
    return _counter[0]


class Emulator(UcAArch32):
    """Unicorn's ARM emulator as every test runs the original in it (docs/testing.md, "Hooks and limits"). No code here
    makes a plain Uc: this one has no way to add a hook that then misses code, and no run without a limit."""

    def __new__(cls, cpu=None):   # Uc's own picks the class by the processor
        return object.__new__(cls)

    def __init__(self, cpu=None):
        super().__init__(UC_ARCH_ARM, UC_MODE_ARM, cpu)
        self._depth, self._until = 0, None
        self._run = _Run(stop=ctypes.cast(uclib.uc_emu_stop, ctypes.c_void_p).value)
        handle = ctypes.c_size_t()
        status = uclib.uc_hook_add(self._uch, ctypes.byref(handle), UC_HOOK_BLOCK, _count_block(), ctypes.byref(self._run),
                                   ctypes.c_uint64(1), ctypes.c_uint64(0))
        if status:
            raise UcError(status)

    def emu_start(self, begin, until, timeout=0, count=0):
        """Run from begin to until, or until `count` instructions have run (counted by whole blocks: it stops at the start
        of the block that would pass it, the same one every time). As with Unicorn's own count, the caller sees that by
        the pc. No timeout: a clock would make a result depend on the machine's load."""
        if count <= 0 or timeout:
            raise ValueError('a run of the original needs a limit in instructions (count=), and takes no other')
        if until != self._until:   # translated code ends only at the address that was the end when it was translated
            if self._depth:
                raise RuntimeError('a run to %X started in the middle of one to %X would not stop there' % (until, self._until))
            self.ctl_flush_tb()
            self._until = until
        run = self._run
        before = run.left, run.address, run.size, run.over   # a run made from a hook of another
        run.left, run.size, run.over = count, 0, 0
        self._depth += 1
        try:
            super().emu_start(begin, until)
        finally:
            self._depth -= 1
            run.left, run.address, run.size, run.over = before

    def hook_add(self, htype, callback, user_data=None, begin=1, end=0, *aux):
        """As Uc's. Unicorn builds the calls of hooks into the code it translates, so code translated before a hook was
        added would run past it: that code is dropped here. In the middle of a run (from another hook) only the code at
        the hook's address can be, so only two kinds are taken then: a code hook at one address outside the block that is
        running (that block goes on as it is), and a memory-write hook, which translated code asks for itself."""
        if htype in (UC_HOOK_INTR, UC_HOOK_INSN_INVALID):
            callback = self._between_blocks(callback)
        if not self._depth:
            handle = super().hook_add(htype, callback, user_data, begin, end, *aux)
            self.ctl_flush_tb()
            return handle
        if htype != UC_HOOK_MEM_WRITE:
            if htype != UC_HOOK_CODE or begin != end:
                raise RuntimeError('a hook of type %d on %X to %X added in the middle of a run would miss code: add it '
                                   'before the run' % (htype, begin, end))
            if self._run.address <= begin < self._run.address + self._run.size:
                raise RuntimeError('a hook at %X added while its block is running would miss it: add it before the run'
                                   % begin)
        handle = super().hook_add(htype, callback, user_data, begin, end, *aux)
        if htype == UC_HOOK_CODE:
            self.ctl_remove_cache(begin, begin + 4)
        return handle


    def _between_blocks(self, callback):
        """`callback` of a hook Unicorn calls between two blocks (an svc's), where it may set the pc. Uc.reg_write then also
        tells Unicorn not to work the pc out at its next stop, which is for a hook inside a block: from here that would
        hold for a later one, so a write fault, a stop or a memory hook would give a pc left from before. A batch write
        sets the pc without it."""
        def hook(uc, *args):
            depth, pc = self._depth, A.UC_ARM_REG_PC

            def write(reg, value):   # value: ctypes.byref of it
                if reg != pc or self._depth != depth:   # (deeper: a run made from the callback, with hooks of its own)
                    return uclib.uc_reg_write(self._uch, reg, value)
                return uclib.uc_reg_write_batch(self._uch, (ctypes.c_int * 1)(reg),
                                                (ctypes.c_void_p * 1)(ctypes.addressof(value._obj)), 1)
            before = self.__dict__.get('_do_reg_write')
            self._do_reg_write = write
            try:
                return callback(uc, *args)
            finally:
                if before:
                    self._do_reg_write = before
                else:
                    del self._do_reg_write
        return hook


class Original:
    def __init__(self, path=None):
        self.path = Path(path) if path else code_bin_path()
        if not self.path.is_file():
            raise SystemExit('arm_original.py: no code.bin at %s (tools/dump_check.py --extract-code writes one from '
                             'your own dump; ALBW_CODE_BIN names it)' % self.path)
        data = self.path.read_bytes()
        if hashlib.sha1(data).hexdigest() != SHA1:
            raise SystemExit('%s is not %s' % (self.path, WHAT))
        cpu = {'1176': A.UC_CPU_ARM_1176}.get(os.environ.get('ALBW_CPU'), A.UC_CPU_ARM_11MPCORE)
        self.uc = uc = Emulator(cpu)
        # code.bin is the three segments one after another, each a whole number of pages.
        t, r = up(TEXT_SIZE), up(RODATA_SIZE)
        uc.mem_map(TEXT, t)
        uc.mem_write(TEXT, data[:TEXT_SIZE])
        uc.mem_map(RODATA, r)
        uc.mem_write(RODATA, data[t:t + RODATA_SIZE])
        uc.mem_map(DATA, up(DATA_SIZE) + up(BSS_SIZE))      # the data, then the zeroed BSS after it
        uc.mem_write(DATA, data[t + r:t + r + DATA_SIZE])
        # the data and BSS as loaded: what a test that wants them back writes again (other tests may have used this instance first)
        self.data_as_loaded = data[t + r:t + r + DATA_SIZE].ljust(up(DATA_SIZE) + up(BSS_SIZE), b'\0')
        uc.mem_map(STACK_TOP - STACK_SIZE, STACK_SIZE)
        uc.mem_map(HEAP, HEAP_SIZE)
        uc.mem_map(RETURN, PAGE)
        uc.mem_write(RETURN, struct.pack('<I', 0xE12FFF1E))   # bx lr
        # Coprocessor access for the VFP (CPACR cp10 and cp11 full access), then the VFP on (FPEXC.EN).
        uc.reg_write(A.UC_ARM_REG_C1_C0_2, 0x00F00000)
        uc.reg_write(A.UC_ARM_REG_FPEXC, 0x40000000)
        self.fpscr = int(os.environ['ALBW_FPSCR'], 0) if os.environ.get('ALBW_FPSCR') else FPSCR_START
        self.heap_next = HEAP

    # --- memory ---
    def alloc(self, size, align=16):
        self.heap_next = (self.heap_next + align - 1) // align * align
        p = self.heap_next
        self.heap_next += size
        if self.heap_next > HEAP + HEAP_SIZE - 0x1000:
            raise SystemExit('arm_original.py: the test heap is full')
        return p

    def reset_heap(self):
        self.heap_next = HEAP

    def write(self, addr, data):
        self.uc.mem_write(addr, bytes(data))

    def read(self, addr, n):
        return bytes(self.uc.mem_read(addr, n))

    def read_u32(self, addr):
        return struct.unpack('<I', self.read(addr, 4))[0]

    def stub(self, words, slot=0):
        """Write ARM instruction words (a few of them: a conversion then a return) into scratch code space; returns
        the address to call. Each slot is 64 bytes."""
        addr = HEAP + HEAP_SIZE - 0x1000 + 64 * slot
        self.write(addr, struct.pack('<%dI' % len(words), *words))
        self.uc.ctl_flush_tb()   # tests share these slots: code translated for an earlier stub there must not run again
        return addr

    # --- calling ---
    def call(self, addr, ints=(), floats=(), max_instructions=2_000_000):
        """Call the function at addr: ints (r0-r3, then the stack), floats as bit patterns (s0-s15).
        Returns (r0, r1, s0 bits, FPSCR after)."""
        uc = self.uc
        for i in range(4):
            uc.reg_write(A.UC_ARM_REG_R0 + i, 0)
        for i in range(12):
            uc.reg_write(A.UC_ARM_REG_R4 + i, 0)
        sp = STACK_TOP - 0x100
        stack = list(ints[4:])
        sp -= (len(stack) * 4 + 7) // 8 * 8
        for i, v in enumerate(stack):
            uc.mem_write(sp + 4 * i, struct.pack('<I', v & 0xFFFFFFFF))
        for i, v in enumerate(ints[:4]):
            uc.reg_write(A.UC_ARM_REG_R0 + i, v & 0xFFFFFFFF)
        for i in range(16):
            uc.reg_write(getattr(A, 'UC_ARM_REG_S%d' % i), 0)
        for i, b in enumerate(floats):
            uc.reg_write(getattr(A, 'UC_ARM_REG_S%d' % i), b & 0xFFFFFFFF)
        uc.reg_write(A.UC_ARM_REG_SP, sp)
        uc.reg_write(A.UC_ARM_REG_LR, RETURN)
        uc.reg_write(A.UC_ARM_REG_FPSCR, self.fpscr)
        try:
            uc.emu_start(addr, RETURN, count=max_instructions)
        except UcError as e:
            raise RuntimeError('the original function at 0x%X stopped at pc 0x%X: %s (it may call out of what is '
                               'mapped)' % (addr, uc.reg_read(A.UC_ARM_REG_PC), e))
        if uc.reg_read(A.UC_ARM_REG_PC) != RETURN:
            raise RuntimeError('the original function at 0x%X did not return in %d instructions'
                               % (addr, max_instructions))
        return (uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1),
                uc.reg_read(A.UC_ARM_REG_S0), uc.reg_read(A.UC_ARM_REG_FPSCR))


_original = None


def original():
    global _original
    if _original is None:
        _original = Original()
    return _original
