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
import hashlib
import os
import struct
from pathlib import Path

from unicorn import UC_ARCH_ARM, UC_MODE_ARM, Uc, UcError
from unicorn import arm_const as A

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
        self.uc = uc = Uc(UC_ARCH_ARM, UC_MODE_ARM)
        uc.ctl_set_cpu_model(cpu)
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
