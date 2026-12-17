"""The start-up's differential test (docs/native-objects.md, "The start-up"): the original's main run in Unicorn from its start
to the framework's run (0x00101288), and our start-up (tests/objects/startup_cli.cpp), with the 3DS system calls answered the same way on both
sides; then operations on what it made. After each the answer and the state are compared: every heap of the tree (its name,
object, start and size, free and used blocks, children, disposers, the heaps its disposer and lock belong to, its flag), the
heap manager's globals and the device memory, the thread manager and the main thread, the global random generator, the
resource manager and its factories, the file-device manager and its devices, the framework's members (after main), the
graphics allocator and its VRAM regions, the resource root (its slots, VRAM slots and file devices), the two small
singletons and main's copy of the second, the display mode and VRAM flag, what main hands the run (after main), and the
system calls made, in order.

A case is (answers, ops): answers the host's {'prio', 'id', 'rom'} (the main thread's 3DS priority, its id, the RomFS work
size); ops, after 'main':
  'again'      each manager's and singleton's createInstance again, in the first root heap (0x0010DB24, 0x0010D5C8,
               0x0010C894, 0x0010C930, 0x00101E00, 0x00101E6C, 0x00101ED4, 0x00101FBC): the instances already made
  'G'          the global random generator's singleton disposer destroyed (0x0048BFF4)
  'R n' 'F n'  a heap of n bytes in the first root heap (0x0010B954), then the resource manager (0x0010C894) or the
               file-device manager (0x0010C930) made in it anew (its instance pointers cleared first)
  'M n'        both, with no heap manager meanwhile
  'T n'        the main thread made anew in such a heap (0x0010E1C8): it becomes the running thread
  'x n' 'q n'  a heap of n bytes in the first root heap, current meanwhile, and in it the graphics allocator (0x00101E00) or
  'l n' 'e n'  the resource root (0x00101E6C) or the singleton at 0x007125B0 (0x00101ED4) or at 0x00712588 (0x00101FBC)
               made anew (its instance pointers cleared first)
  'v n'        'x n' with the VRAM flag set first
  'Z'          the graphics allocator's instance pointer cleared
  'c a b'      the graphics allocator's bank A and B regions' cursors set to a and b
  'd m' 'D w'  the display mode m set (0x001060C0); 0x00103198 asked with w
An operation where the original faults (reads or writes through null) ends the case: ours must stop at the same place, with
the instruction's address in its message.

The system calls, hooked at the function in the original and answered by the CLI's host table: the system tick (0x0010DA24,
counting up by 0x10000), the thread's id and priority (0x0010EAE8, 0x0010F228), nn::fs's start, the RomFS work size and mount
(0x00108010, 0x0010D0F4, 0x0010D150); on the original's side alone, with ours computing the same figures (os_memory.cpp), the
memory in use (0x001022A0) and the kernel's memory call (0x00101DC4); and the blocking queue (0x001103B0), whose size is kept
by ours. Two calls main makes are skipped on both sides, the framework's slot +0x98 (0x00322CF4, the GPU's memory manager)
and 0x00103230 (the sound system's start): the original's are checked to be called once each, with what main gives them.
The heaps' locks return at once.
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'differential'))
import arm_original  # noqa: E402
import native  # noqa: E402
import objects_run  # noqa: E402

ROOT = native.ROOT
GAME = ['src/game/app/app_framework.cpp', 'src/game/app/main_singletons.cpp', 'src/game/app/resource_root.cpp',
        'src/game/common/not_ported.cpp', 'src/game/graphics/gx_allocator.cpp', 'src/game/sdk/ctr_host.cpp',
        'src/game/sdk/gx.cpp', 'src/game/sdk/os_memory.cpp', 'src/game/sead/disposer.cpp', 'src/game/sead/exp_heap.cpp',
        'src/game/sead/file_device.cpp', 'src/game/sead/framework.cpp', 'src/game/sead/heap.cpp',
        'src/game/sead/list.cpp', 'src/game/sead/ptr_array.cpp', 'src/game/sead/random.cpp',
        'src/game/sead/resource_mgr.cpp', 'src/game/sead/safe_string.cpp', 'src/game/sead/thread.cpp']
CLI_SOURCES = ['tests/objects/startup_cli.cpp'] + GAME
SOURCES = CLI_SOURCES + ['tests/objects/startup_run.py', 'tests/native/quiet_faults.h', 'tests/objects/objects_run.py',
                         'src/game/app/app_framework.h', 'src/game/app/main_singletons.h',
                         'src/game/app/resource_root.h', 'src/game/common/not_ported.h',
                         'src/game/graphics/gx_allocator.h', 'src/game/sdk/ctr_host.h', 'src/game/sdk/gx.h',
                         'src/game/sdk/os_memory.h', 'src/game/sead/critical_section.h', 'src/game/sead/disposer.h',
                         'src/game/sead/exp_heap.h', 'src/game/sead/file_device.h', 'src/game/sead/framework.h',
                         'src/game/sead/heap.h', 'src/game/sead/list.h', 'src/game/sead/ptr_array.h',
                         'src/game/sead/random.h', 'src/game/sead/resource_mgr.h', 'src/game/sead/safe_string.h',
                         'src/game/sead/singleton.h', 'src/game/sead/thread.h']

EXIT_ORIGINAL_FAULTS = 91   # albw::originalFaults' exit code (src/game/common/not_ported.h)
MAIN, STOP = 0x00100F68, 0x00101288   # the framework's run (slot +0x10), not taken
DEVICE, DEVICE_SIZE = 0x14000000, 0x3850000     # the device memory main sizes (os_memory.cpp's figures)
ROOT_MEMORY, ROOT_MEMORY_SIZE = 0x08040000, 0x20000
SHARED_PAGE = 0x1FF80000                         # the kernel's shared page: +0x40, APPMEMALLOC
TLS = arm_original.HEAP + 0x100                  # the thread-local block
NAME = arm_original.HEAP + 0x300                 # a SafeString "TestHeap"
NAME_CHARS = arm_original.HEAP + 0x310
TEXT_NAME = arm_original.HEAP + 0x340           # a SafeString over TEXT_AT, for 'N'
ARENA_AT = arm_original.HEAP + 0x400            # an Arena {start, size}, for 'S'
ARG_AT = arm_original.HEAP + 0x420              # an InitializeArg {heap size, arena}, for 'S'
TEXT_AT = arm_original.HEAP + 0x10000           # up to 0x40002 bytes
ARENA_START = 0x14100000
BX_LR = 0xE12FFF1E
LOCK, UNLOCK = 0x0010C0B8, 0x0010EEE0
HEAP_MGR_PTR, ARENA_PTR, DEVICE_PTR = 0x00715210, 0x00715214, 0x00714A30
ROOTS, INDEPENDENT, ARENA_FLAG = 0x0079E048, 0x0079E080, 0x007166B0
THREAD_MGR, RANDOM, RESOURCE_MGR, FILE_DEVICE_MGR, FRAMEWORK = 0x00715430, 0x00715388, 0x007153D0, 0x00714F90, 0x00714FA8
GX_ALLOCATOR, RESOURCE_ROOT, SINGLETON_B0, SINGLETON_88 = 0x0070BB50, 0x00712538, 0x007125B0, 0x00712588
SINGLETON_WORD = 0x00712468 + 8                   # main's copy of the second singleton
GX_STATE, DISPLAY = 0x00715918, 0x0079CAB8        # the SDK's graphics state (+1 the VRAM flag) and display state
GFX_MEMORY, SOUND = 0x00322CF4, 0x00103230         # the framework's slot +0x98 and the sound system's start: skipped
TASK_ROOT = 0x00103C10
TICK_STEP = 0x10000
USING_BEFORE_DEVICE = 0x6B0000 + 0x40000 + 0x60000   # os_memory.cpp: the code's pages, the main stack, the heap

# What the port covers: (address, size) of each function ported, main to its stop; the strings after a function's code
# (named by `add rX, pc`) left out.
FUNCTIONS = [(0x00100F68, STOP - 0x00100F68),
             (0x00101E00, 100), (0x00103D30, 364), (0x00109904, 72), (0x0010AEF8, 12), (0x0010BB14, 60),
             (0x00101E6C, 92), (0x00103E9C, 0x00104108 - 0x00103E9C), (0x001066DC, 56), (0x0010B3EC, 32),
             (0x0010949C, 0x001095D0 - 0x0010949C), (0x0010B380, 64), (0x00109470, 44), (0x001063C0, 264),
             (0x0010A574, 208), (0x0010A644, 208), (0x0010A714, 128), (0x00101ED4, 152), (0x00101FBC, 172),
             (0x00104164, 52), (0x001031B4, 88), (0x00103198, 28), (0x001060C0, 68),
             (0x00102070, 84), (0x00105C64, 24), (0x001097FC, 64), (0x0010B880, 112),
             (0x0010CA4C, 96), (0x0010DA3C, 64), (0x0010BF5C, 120), (0x00103D1C, 20), (0x0010B480, 0x180),
             (0x0010CDB8, 0xA8), (0x0010DB24, 108), (0x0010E250, 68), (0x0010E1C8, 4), (0x0010E1CC, 132),
             (0x0010EFDC, 204), (0x0010F924, 52), (0x0010F8E8, 60), (0x0010F88C, 44), (0x0010D5C8, 112),
             (0x0010FD28, 116), (0x0048BFF4, 52), (0x0010C894, 100), (0x0010D3F0, 0x1B8), (0x0010C930, 284),
             (0x0010D78C, 0x148), (0x0010CAE0, 264), (0x0010D638, 340), (0x0010CEE0, 72), (0x0010CF28, 72),
             (0x00105C5C, 4), (0x00105C60, 4), (0x0010B47C, 4), (0x00103210, 16)]
_exe = []


def build_cli():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('startup_cli.exe' if sys.platform == 'win32' else 'startup_cli')
        cmd = [native.compiler(), '-std=c++14', '-O2', '-Wall', '-Wextra', '-Wno-unused-parameter', '-fno-fast-math',
               '-ffp-model=strict', '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in CLI_SOURCES] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('startup_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


class Fault(Exception):
    pass


class _Original:
    """The original's side: its memory as at start-up, the hooks, and the state as startup_cli.cpp prints it."""

    def __init__(self, o, code):
        from unicorn import UC_HOOK_CODE, UC_HOOK_INTR
        from unicorn import arm_const as A
        self.o, self.uc, self.A, self.code = o, o.uc, A, code
        self.calls, self.queues, self.skipped = [], {}, []
        self.answers = {}
        self.tick = 0
        handlers = {0x0010DA24: self.on_tick, 0x0010EAE8: self.on_thread_id, 0x0010F228: self.on_priority,
                    0x001103B0: self.on_queue, 0x00108010: self.on_fs_init, 0x0010D0F4: self.on_rom_size,
                    0x0010D150: self.on_mount, GFX_MEMORY: self.on_gfx_memory, SOUND: self.on_sound, 0x001022A0: self.on_using,
                    0x00101DC4: self.on_control_memory, 0x0010A98C: self.on_panic, LOCK: None, UNLOCK: None}
        self.patched = {a: o.read(a, 4) for a in handlers}
        for a in handlers:
            o.write(a, struct.pack('<I', BX_LR))
        self.hooks = [self.uc.hook_add(UC_HOOK_CODE, self._wrap(h), None, a, a) for a, h in handlers.items() if h]
        self.hooks.append(self.uc.hook_add(UC_HOOK_INTR, self.on_interrupt))
        self.mapped = []
        for at, size in ((DEVICE, DEVICE_SIZE), (ROOT_MEMORY, ROOT_MEMORY_SIZE), (SHARED_PAGE, 0x1000)):
            self.map(at, size)
        self.saved = o.read(arm_original.DATA, arm_original.up(arm_original.DATA_SIZE) + arm_original.up(arm_original.BSS_SIZE))
        self.zeros = bytes(DEVICE_SIZE)
        self.uc.ctl_flush_tb()

    def map(self, at, size):   # the pages not mapped yet (an earlier test in this process may have mapped some)
        regions = list(self.uc.mem_regions())
        page = at
        while page < at + size:
            if any(b <= page <= e for b, e, _ in regions):
                page += 0x1000
                continue
            end = page
            while end < at + size and not any(b <= end <= e for b, e, _ in regions):
                end += 0x1000
            self.uc.mem_map(page, end - page)
            self.mapped.append((page, end - page))
            page = end

    def close(self):
        for h in self.hooks:
            self.uc.hook_del(h)
        for a, v in self.patched.items():
            self.o.write(a, v)
        self.o.write(arm_original.DATA, self.saved)
        for at, size in self.mapped:
            self.uc.mem_unmap(at, size)
        self.uc.ctl_flush_tb()

    def _wrap(self, handler):
        def hook(uc, pc, size, user):
            handler()
        return hook

    def reg(self, i):
        return self.uc.reg_read(self.A.UC_ARM_REG_R0 + i)

    def ret(self, v):
        self.uc.reg_write(self.A.UC_ARM_REG_R0, v & 0xFFFFFFFF)

    def stack(self, i):
        return self.u32(self.uc.reg_read(self.A.UC_ARM_REG_SP) + 4 * i)

    # --- the hooked calls ---
    def on_tick(self):
        self.tick += TICK_STEP
        self.calls.append('tick%x' % self.tick)
        self.o.write(self.reg(0), struct.pack('<Q', self.tick))

    def on_thread_id(self):
        self.calls.append('id' if self.reg(1) == 0xFFFF8000 else 'id?%x' % self.reg(1))
        self.put(self.reg(0), self.answers['id'])
        self.ret(0)

    def on_priority(self):
        self.calls.append('prio')
        self.put(self.reg(0), self.answers['prio'])
        self.ret(0)

    def on_queue(self):
        self.queues[self.reg(0)] = self.reg(2)

    def on_fs_init(self):
        self.calls.append('fsinit')

    def on_rom_size(self):
        self.calls.append('romsize%x,%x,%x' % (self.reg(0), self.reg(1), self.reg(2) & 0xFF))
        self.ret(self.answers['rom'])

    def on_mount(self):
        self.calls.append('mount%x,%x,%x,%x,%x' % (self.reg(0), self.reg(1), self.reg(2), self.reg(3),
                                                   self.stack(0) & 0xFF))
        self.ret(0)

    def on_gfx_memory(self):   # (framework, "GraphicSystem", the top screen's size, the bottom's, 0 on the stack)
        f = lambda a: struct.unpack('<f', self.o.read(a, 4))[0]   # noqa: E731
        self.skipped.append('gfx%x,%x,%g,%g,%g,%g,%x' % (self.reg(0), self.reg(1), f(self.reg(2)), f(self.reg(2) + 4),
                                                         f(self.reg(3)), f(self.reg(3) + 4), self.stack(0)))

    def on_sound(self):
        self.skipped.append('sound%x' % self.reg(0))

    def on_using(self):
        self.ret(USING_BEFORE_DEVICE + self.u32(DEVICE_PTR + 4))

    def on_control_memory(self):   # (out, address, address2, size, operation, permissions): the linear block's start
        if self.stack(0) == 0x10003:
            self.put(self.reg(0), DEVICE)
        self.ret(0)

    def on_panic(self):
        raise Fault('panic 0x%x' % self.reg(0))

    def on_interrupt(self, uc, number, user):
        pc = uc.reg_read(self.A.UC_ARM_REG_PC)
        self.calls.append('svc@%x' % pc)
        uc.emu_stop()

    # --- memory ---
    def u32(self, a):
        return self.o.read_u32(a)

    def u8(self, a):
        return self.o.read(a, 1)[0]

    def u64(self, a):
        return struct.unpack('<Q', self.o.read(a, 8))[0]

    def put(self, a, v):
        self.o.write(a, struct.pack('<I', v & 0xFFFFFFFF))

    def cstr(self, a):
        out = b''
        while len(out) < 256:
            c = self.o.read(a + len(out), 1)
            if c == b'\0':
                break
            out += c
        return out.decode('latin-1')

    def fresh(self, answers):
        """The memory as the 3DS loads the game, with the static initializers main relies on run."""
        o = self.o
        o.write(arm_original.DATA, self.saved)
        o.write(DEVICE, self.zeros)   # all of it: the resource root's heap puts the tests' heaps past 26 MB
        o.write(ROOT_MEMORY, bytes(ROOT_MEMORY_SIZE))
        o.write(SHARED_PAGE, bytes(0x1000))
        self.put(SHARED_PAGE + 0x40, 0x04000000)
        o.write(TLS, bytes(0x40))
        o.write(NAME, struct.pack('<II', 0x006F5988, NAME_CHARS))
        o.write(NAME_CHARS, b'TestHeap\0')
        self.uc.reg_write(self.A.UC_ARM_REG_C13_C0_3, TLS)
        # 0x005AEBDC: the heap manager's globals; 0x005CB7A0: sead's string constants and two words beside them.
        o.write(HEAP_MGR_PTR, struct.pack('<8I', 0, 0, 0x006F75FC, 0, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0))
        o.write(ROOTS, struct.pack('<7I', 0, 4, ROOTS + 0xC, 0, 0, 0, 0))
        o.write(INDEPENDENT, struct.pack('<7I', 0, 4, INDEPENDENT + 0xC, 0, 0, 0, 0))
        o.write(0x00715368, struct.pack('<4I', 0xFFFFFFFF, 0xFFFFFFFF, 0, 0))
        o.write(0x00725974, struct.pack('<4I', 0x006F5988, 0x005CB814, 0x006F599C, 0x006A8B52))
        self.answers = answers
        self.calls, self.queues, self.skipped, self.tick = [], {}, [], 0

    # --- running ---
    def run_main(self):
        A, uc = self.A, self.uc
        for i in range(13):
            uc.reg_write(A.UC_ARM_REG_R0 + i, 0)
        uc.reg_write(A.UC_ARM_REG_SP, arm_original.STACK_TOP - 0x100)
        uc.reg_write(A.UC_ARM_REG_LR, arm_original.RETURN)
        uc.reg_write(A.UC_ARM_REG_FPSCR, self.o.fpscr)
        try:
            uc.emu_start(MAIN, STOP, count=5_000_000)
        except Exception as e:   # noqa: BLE001
            raise Fault('fault@%x' % uc.reg_read(A.UC_ARM_REG_PC)) from e
        pc = uc.reg_read(A.UC_ARM_REG_PC)
        if pc != STOP:
            raise Fault('stopped@%x' % pc)

    def call(self, addr, ints):
        try:
            return self.o.call(addr, ints, max_instructions=2_000_000)[0]
        except RuntimeError as e:
            raise Fault('fault@%x' % self.uc.reg_read(self.A.UC_ARM_REG_PC)) from e

    def run_call(self, fw):
        """What main hands the run at its call: the framework, the first root heap, the two arguments on its stack."""
        A, u = self.A, self.u32
        sp = self.uc.reg_read(A.UC_ARM_REG_SP)
        r = [self.reg(i) for i in range(4)]
        arg, arg2 = sp + 0x60, sp + 0x10
        out = '%x,%x,%s,%s' % (fw if r[0] == fw else 1, r[1], 'a' if r[2] == arg else '%x' % r[2],
                               'b' if r[3] == arg2 else '%x' % r[3])
        words = ['%x' % self.u8(arg), '%x' % u(arg + 4)]
        for e in range(4):
            at = arg + 8 + 0x14 * e
            words += ['%x' % u(at + 4 * i) for i in range(4)] + ['%x' % self.u8(at + 0x10 + i) for i in range(3)]
        words += ['%x' % u(arg + 0x58 + 4 * i) for i in range(7)]
        words += ['%x' % u(arg + 0x74), '%x' % self.u8(arg + 0x78), '%x' % u(arg + 0x7C), '%x' % u(arg2),
                  '%x' % u(arg2 + 4)]
        return out + ':' + ','.join(words)

    def root(self):
        return self.u32(self.u32(ROOTS + 8)) if self.u32(ROOTS) else 0

    def op(self, op):
        """One operation: its answer and the heaps whose trees the state lists (and whether the framework goes in)."""
        kind, _, rest = op.partition(' ')
        n = int(rest, 16) if rest and kind in 'RFMTnxvqledD' else 0
        if kind == 'main':
            self.run_main()
            fw = self.u32(FRAMEWORK)
            heaps = [self.u32(self.u32(ROOTS + 8) + 4 * i) for i in range(min(self.u32(ROOTS), 4))]
            return self.run_call(fw), heaps, True
        if kind == 'd':
            self.call(0x001060C0, [n])
            return '-', [], False
        if kind == 'D':
            self.call(0x00103198, [self.u32(FRAMEWORK), n])
            return '-', [], False
        if kind == 'Z':
            self.put(GX_ALLOCATOR, 0)
            return '-', [], False
        if kind == 'c':
            a, _, b = rest.partition(' ')
            g = self.u32(GX_ALLOCATOR)
            self.put(self.u32(g + 0x18) + 8, int(a, 16))
            self.put(self.u32(g + 0x1C) + 8, int(b, 16))
            return '-', [], False
        if kind in 'xvqle':
            heap = self.call(0x0010B954, [n, NAME, self.root(), 1, 0])
            answer = '%x' % (self.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = self.u32(HEAP_MGR_PTR)
                prev = self.call(0x0010983C, [mgr, heap])
                if kind == 'v':
                    self.o.write(GX_STATE + 1, b'\1')
                at, make = {'x': (GX_ALLOCATOR, 0x00101E00), 'v': (GX_ALLOCATOR, 0x00101E00),
                            'q': (RESOURCE_ROOT, 0x00101E6C), 'l': (SINGLETON_B0, 0x00101ED4),
                            'e': (SINGLETON_88, 0x00101FBC)}[kind]
                self.o.write(at, bytes(8))
                answer += ',%x' % self.call(make, [heap])
                self.call(0x0010983C, [mgr, prev])
            return answer, [self.root()], False
        if kind == 'again':
            root = self.root()
            got = [self.call(a, [root]) for a in (0x0010DB24, 0x0010D5C8, 0x0010C894, 0x0010C930, 0x00101E00,
                                                  0x00101E6C, 0x00101ED4, 0x00101FBC)]
            return ','.join('%x' % g for g in got), [], False
        if kind == 'G':
            self.call(0x0048BFF4, [self.u32(RANDOM + 4)])
            return '-', [self.root()], False
        if kind == 'g':
            r = self.u32(RANDOM)
            self.put(RANDOM + 4, 0)
            self.call(0x0048BFF4, [r + 0x10])
            return '-', [self.root()], False
        if kind == 'S':
            size, _, arena = rest.partition(' ')
            self.o.write(DEVICE_PTR, struct.pack('<II', DEVICE, DEVICE_SIZE))
            self.o.write(ARENA_AT, struct.pack('<II', ARENA_START, int(arena, 16) if arena else 0))
            self.o.write(ARG_AT, struct.pack('<II', int(size, 16), ARENA_AT if arena and int(arena, 16) else 0))
            self.call(0x0010B480, [ARG_AT])
            heaps = [self.u32(self.u32(ROOTS + 8) + 4 * i) for i in range(min(self.u32(ROOTS), 4))]
            return '-', heaps, False
        if kind == 'n':
            got = [self.call(a, [n, 0, 4]) for a in (0x0010CF28, 0x0010CEE0)]
            mgr = self.u32(HEAP_MGR_PTR)
            prev = self.call(0x0010983C, [mgr, self.root()])
            got += [self.call(a, [n, 0, 4]) for a in (0x0010CF28, 0x0010CEE0)]
            self.call(0x0010983C, [mgr, prev])
            return ','.join('%x' % g for g in got), [self.root()], False
        if kind == 'N':
            text = b'' if rest == 'empty' else b'a' * 0x40001 if rest == 'huge' else rest.encode()
            self.o.write(TEXT_AT, text + b'\0')
            self.o.write(TEXT_NAME, struct.pack('<II', 0x006F5988, TEXT_AT))
            mgr = self.u32(FILE_DEVICE_MGR)
            self.call(0x0010D638, [mgr, self.u32(mgr + 0x20), TEXT_NAME])
            return '-', [], False
        heap = self.call(0x0010B954, [n, NAME, self.root(), 1, 0])
        answer = '%x' % (self.u32(heap + 0x1C) if heap else 0)
        if heap and kind == 'M':
            self.put(HEAP_MGR_PTR, 0)
        if heap and kind in ('R', 'M'):
            self.o.write(RESOURCE_MGR, bytes(8))
            answer += ',%x' % self.call(0x0010C894, [heap])
        if heap and kind in ('F', 'M'):
            self.o.write(FILE_DEVICE_MGR, bytes(8))
            answer += ',%x' % self.call(0x0010C930, [heap])
        if heap and kind == 'M':
            self.put(HEAP_MGR_PTR, 0x00715218)
        if heap and kind == 'T':
            mgr = self.u32(THREAD_MGR)
            self.call(0x0010E1C8, [mgr, heap])
            answer += ',%x' % self.u32(mgr + 0x20)
        return answer, [self.root()], False

    # --- the state, as startup_cli.cpp prints it ---
    def nodes(self, head, off):
        node, prev, items = self.u32(head + 4), head, []
        while node != head and len(items) < 20000:
            if self.u32(node) != prev:
                items.append('badprev')
            items.append('%x' % ((node - off) & 0xFFFFFFFF))
            prev, node = node, self.u32(node + 4)
        return '/'.join(items)

    def blocks(self, head):
        node, prev, items = self.u32(head + 4), head, []
        while node != head and len(items) < 20000:
            if self.u32(node) != prev:
                items.append('badprev')
            items.append('%x,%x,%x' % (node, self.u32(node + 8), self.u32(node + 0xC)))
            prev, node = node, self.u32(node + 4)
        return '/'.join(items)

    def tree(self, h, out):
        u = self.u32
        out.append('%s@%x:%x:%x:%x:%x:F%s:U%s:K%x,%s:D%x,%s:%x:%x:%x' % (
            self.cstr(u(h + 0x14)), h, u(h + 0x1C), u(h + 0x20), u(h + 0x80), u(h + 0x90), self.blocks(h + 0x78),
            self.blocks(h + 0x88), u(h + 0x30), self.nodes(h + 0x28, 0x38), u(h + 0x48), self.nodes(h + 0x40, 8),
            u(h + 4), u(h + 0x58), u(h + 0x70)))
        node = u(h + 0x2C)
        while node != h + 0x28:
            self.tree(node - 0x38, out)
            node = u(node + 4)

    def array(self, at):
        n = self.u32(at)
        return '%d:%s' % (n, ','.join('%x' % self.u32(self.u32(at + 8) + 4 * i) for i in range(min(n, 8))))

    def threads(self):
        u = self.u32
        m = u(THREAD_MGR)
        if not m:
            return 'T-'
        out = 'T%x,%x,%x,%x,%x,%x' % (m, u(THREAD_MGR + 4), u(m + 8), u(m + 0x1C), u(m + 0x20),
                                      u(TLS + 4 * u(m + 0x24)))
        t = u(m + 0x20)
        if t:
            out += ' M%x,%x,%s,%x,%x,%s' % (t, u(t + 4), self.cstr(u(t + 0x14)), u(t + 0x1C), self.queues.get(t + 0x20, 0),
                                           ','.join('%x' % (self.u8(t + off) if off == 0x6C else u(t + off))
                                                    for off in range(0x54, 0x8C, 4)))
        return out

    def random(self):
        u = self.u32
        r = u(RANDOM)
        out = 'R%x,%x' % (r, u(RANDOM + 4))
        if r:
            out += ',%x,%x,%x,%x,%x' % (u(r + 0x14), u(r), u(r + 4), u(r + 8), u(r + 0xC))
        return out

    def resources(self):
        u = self.u32
        m = u(RESOURCE_MGR)
        out = 'S%x,%x' % (m, u(RESOURCE_MGR + 4))
        if not m:
            return out
        out += ',%x,%x,%s,%x,%x,%x' % (u(m + 4), u(m + 0x18), self.nodes(m + 0x10, 0x10), u(m + 0x24), u(m + 0x30),
                                       u(m + 0x34))
        node = u(m + 0x14)
        while node != m + 0x10:
            f = node - 0x10
            out += " f%x,%x,'%s',%x" % (f, u(f + 4), self.cstr(u(f + 0x24)), u(f + 0x1C))
            node = u(node + 4)
        return out

    def device(self, d, m50, m54):
        u = self.u32
        return " d%x,%x,'%s',%x,%x,%x,%x" % (d, u(d + 4), self.cstr(u(d + 0x24)), self.u8(d + 0x4C), u(d + 0x1C), m50,
                                            m54)

    def devices(self):
        u = self.u32
        m = u(FILE_DEVICE_MGR)
        out = 'D%x,%x' % (m, u(FILE_DEVICE_MGR + 4))
        if not m:
            return out
        out += ',%x,%x,%s,%x,%x,%x' % (u(m + 4), u(m + 0x18), self.nodes(m + 0x10, 0x10), u(m + 0x1C), u(m + 0x20),
                                       u(m + 0x24))
        d = u(m + 0x20)
        if d:
            c = u(d + 0x50)
            out += self.device(d, c, 0)
            if c:
                out += self.device(c, u(c + 0x50), self.u8(c + 0x54))
        return out

    def screens(self, s):
        u = self.u32
        return ','.join([
            '%x' % u(s), '%x' % self.u8(s + 4), '%x' % self.u8(s + 5), '%x' % u(s + 8), '%x' % u(s + 0xC)]
            + ['%x' % u(s + off) for off in (0x10, 0x14, 0x18, 0x1C)]
            + ['%x' % (s if u(s + 0x20) == s else 1), '%x' % u(s + 0x24), '%x' % self.u8(s + 0x28), '%x' % u(s + 0x2C),
               '%x' % u(s + 0x30), '%x' % u(s + 0x34), '%x' % self.u8(s + 0x38),
               '%x' % (s if u(s + 0x3C) == s else 1), '%x' % u(s + 0x40), '%x' % u(s + 0x44)])

    def framework(self, fw):
        if not fw:
            return 'W-'
        u, b = self.u32, self.u8

        def safe(off):
            return '%x' % (0x006A8AFC if u(fw + off) == 0x006F5988 and u(fw + off + 4) == 0x006A8AFC else 1)
        empty = u(fw + 0x10) == fw + 0x10 and u(fw + 0x14) == fw + 0x10
        head = [b(fw + 4), u(fw + 8), u(fw + 0xC), fw + 0x10 if empty else 1, u(fw + 0x18), u(fw + 0x1C),
                u(fw + 0x20), u(fw + 0x24), b(fw + 0x28)]
        out = 'W%x:%s,%s,%s,%s,%x,%x,%x:' % (fw, ','.join('%x' % v for v in head), safe(0x2C), safe(0x34), safe(0x3C),
                                             u(fw + 0x44), 0x0010D3D0 if u(fw + 0x48) == 0x0010D3D0 else 1,
                                             u(fw + 0x4C))
        out += ','.join('%x' % u(fw + 0x50 + 4 * i) for i in range(20))
        out += ':%x,%x,%x,%x,%x,%x:' % (u(fw + 0xA0), u(fw + 0xA8), u(fw + 0xAC), self.u64(fw + 0xB0),
                                        self.u64(fw + 0xB8), u(fw + 0xC0))
        out += self.screens(fw + 0xD4)
        tail = [u(fw + 0x11C), u(fw + 0x120), u(fw + 0x124), u(fw + 0x148), u(fw + 0x14C), self.u64(fw + 0x150),
                b(fw + 0x158), u(FRAMEWORK), u(fw + 0x168)] + [u(fw + 0x16C + 4 * i) for i in range(6)] + \
               [b(fw + 0x188), b(fw + 0x189), b(fw + 0x18A), b(fw + 0x18B), u(fw + 0x18C), b(fw + 0x190)]
        return out + ':' + ','.join('%x' % v for v in tail)

    def region(self, r):
        u = self.u32
        return '-' if not r else '%x:%x,%x,%x,%x,%x' % (r, u(r), u(r + 4), u(r + 8), u(r + 0xC), self.u8(r + 0x10))

    def allocator(self):
        u = self.u32
        a = u(GX_ALLOCATOR)
        out = 'A%x,%x' % (a, u(GX_ALLOCATOR + 4))
        if a:
            out += ',%x,%x,%s,%s,%x,%x,%x' % (self.u8(a + 4), u(a + 0xC), self.region(u(a + 0x18)),
                                              self.region(u(a + 0x1C)), u(a + 0x20), u(a + 0x24), u(a + 0x28))
        return out

    def ptr_array(self, at, own):
        u = self.u32
        return '%x,%x,%x' % (u(at), u(at + 4), u(at + 8))

    def resource_root(self):
        u, b = self.u32, self.u8
        r = u(RESOURCE_ROOT)
        out = 'Q%x,%x' % (r, u(RESOURCE_ROOT + 4))
        if not r:
            return out
        out += ',%x' % u(r + 4)
        for i in range(10):
            s = r + 0x10 + 0x328 * i
            out += ' s%x,%x,%x,%s' % (u(s), u(s + 4), u(s + 8), self.ptr_array(s + 0xC, s + 0x18))
        v, d = u(r + 0x1FB0), u(r + 0x1FD0)
        out += ' r%x,%x,%x,%x,%x,%x,%x' % (u(r + 0x1FA0), u(r + 0x1FA4), u(r + 0x1FA8), u(r + 0x1FAC), v,
                                           u(r + 0x1FB4 + 4), d)
        out += ''.join(',%x' % u(r + 0x1FD4 + 4 * i) for i in range(7))
        if v:
            out += ' v%x' % v
            for i in range(7):
                s = v + 0x10 * i
                out += ';%s,%s,%x,%x,%x' % (self.region(u(s)), self.region(u(s + 4)), u(s + 8), b(s + 0xC), b(s + 0xD))
            out += ';%x' % u(v + 0x70)
        else:
            out += ' v-'
        if not d:
            return out + ' a-'
        out += " a%x,%x,'%s',%x,%x,%s,%x" % (d, u(d + 4), self.cstr(u(d + 0x24)), b(d + 0x4C), 1 if u(d + 0x1C) else 0,
                                             self.ptr_array(d + 0x50, 0), u(d + 0x5C))
        for i in range(u(d + 0x50)):
            c = u(u(d + 0x58) + 4 * i)
            out += " c%x,%x,'%s',%x,%x" % (c, u(c + 4), self.cstr(u(c + 0x24)), b(c + 0x4C), 1 if u(c + 0x1C) else 0) \
                if c else ' c0'
        return out

    def empty_list(self, at):
        u = self.u32
        return 'e' if u(at) == at and u(at + 4) == at and u(at + 8) == 0 else 'x'

    def singletons(self):
        u = self.u32
        s = u(SINGLETON_B0)
        out = 'L%x,%x' % (s, u(SINGLETON_B0 + 4))
        if s:
            out += ',%x,%s,%x,%s,%x,%x' % (u(s + 4), self.empty_list(s + 0x10), u(s + 0x1C), self.empty_list(s + 0x20),
                                           u(s + 0x2C), u(s + 0x34))
        e = u(SINGLETON_88)
        out += ' E%x,%x' % (e, u(SINGLETON_88 + 4))
        if e:
            out += ',%x,%x,%x,%s' % (u(e + 4), u(e + 0x10), u(e + 0x14), self.ptr_array(e + 0x18, e + 0x24))
            out += ''.join(',%x' % u(e + 0x24 + 4 * i) for i in range(4))
            out += ',%x,%x,%x' % (u(e + 0x34), u(e + 0x38), u(e + 0x3C))
        return out + ',%x' % u(SINGLETON_WORD)

    def display(self):
        return 'X%x,%x,%x' % (self.u32(DISPLAY + 8), self.u32(DISPLAY + 0x164), self.u8(GX_STATE + 1))

    def state(self, heaps, with_framework):
        lines = []
        for h in heaps:
            self.tree(h, lines)
        u = self.u32
        arena = u(ARENA_PTR)
        g = 'G%d,%s,%d,%s,%s,%x,%x' % (1 if u(HEAP_MGR_PTR) else 0,
                                       '%x,%x' % (u(arena), u(arena + 4)) if arena else '-', self.u8(ARENA_FLAG),
                                       self.array(ROOTS), self.array(INDEPENDENT), u(DEVICE_PTR), u(DEVICE_PTR + 4))
        parts = lines + [g, self.threads(), self.random(), self.resources(), self.devices(),
                         self.framework(u(FRAMEWORK) if with_framework else 0), self.allocator(),
                         self.resource_root(), self.singletons(), self.display(), 'C' + ';'.join(self.calls)]
        self.calls = []
        return ' | '.join(parts)


def header(answers):
    return 'prio %x id %x rom %x\n' % (answers['prio'], answers['id'], answers['rom'])


def run(c, name, cases, waive=()):
    """cases: [(answers, ops)]. Ops after a fault are dropped. Coverage of FUNCTIONS is checked over all of them."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A
    o = arm_original.original()
    code = arm_original.code_bin_path().read_bytes()
    seen = {}

    def on_code(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc < 14:
            cpsr = uc_.reg_read(A.UC_ARM_REG_CPSR)
            if objects_run._cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1),
                                 bool(cpsr >> 28 & 1)):
                e[1] += 1
            else:
                e[2] += 1

    orig = _Original(o, code)
    cover = [o.uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in FUNCTIONS]
    o.uc.ctl_flush_tb()
    want = []
    try:
        for answers, ops in cases:
            orig.fresh(answers)
            lines, fault, done = [], None, []
            for op in (list(ops) if ops and ops[0].startswith('S') else ['main'] + list(ops)):
                done.append(op)
                try:
                    answer, heaps, fw = orig.op(op)
                except Fault as e:
                    fault = str(e)
                    break
                lines.append(answer + ' | ' + orig.state(heaps, fw))
            if done[0] == 'main' and not (fault and len(done) == 1):
                c.check(len(orig.skipped) == 2 and orig.skipped[0].startswith('gfx') and
                        orig.skipped[0].endswith(',400,240,320,240,0') and orig.skipped[1] == 'sound0',
                        '%s: the two skipped calls: %s' % (name, orig.skipped))
            want.append((answers, done, lines, fault))
    finally:
        for h in cover:
            o.uc.hook_del(h)
        orig.close()
    exe = str(build_cli())
    for i, (answers, done, lines, fault) in enumerate(want):
        r = subprocess.run([exe], input=header(answers) + ''.join(op + '\n' for op in done), capture_output=True,
                           text=True, timeout=600)
        got = r.stdout.splitlines()
        what = '%s case %d (%s; %s)' % (name, i, header(answers).strip(), ' '.join(done[-3:]))
        for j, (w, g) in enumerate(zip(lines, got)):
            if w != g:
                at = next((k for k in range(min(len(w), len(g))) if w[k] != g[k]), min(len(w), len(g)))
                c.check(False, '%s: op %d %r, from character %d: original ...%s; ours ...%s'
                        % (what, j, done[j], at, w[max(0, at - 300):at + 300], g[max(0, at - 300):at + 300]))
                break
        else:
            c.check(len(got) >= len(lines), '%s: ours answered %d of %d' % (what, len(got), len(lines)))
        if fault:
            ok = r.returncode == EXIT_ORIGINAL_FAULTS and fault.startswith('fault@') and \
                ('the original faults at 0x%08X' % int(fault[6:], 16)) in r.stderr
            c.check(ok, '%s: the original stopped (%s); ours: exit %d, %s' % (what, fault, r.returncode,
                                                                              r.stderr.strip()[-300:]))
        else:
            c.check(r.returncode == 0 and len(got) == len(lines),
                    '%s: ours exit %d, %d lines for %d: %s' % (what, r.returncode, len(got), len(lines),
                                                               r.stderr.strip()[-300:]))
    waived = set(waive)
    missing = []
    for a, n in FUNCTIONS:
        lits = objects_run._literal_words(code, a, a + n)
        for pc in range(a, a + n, 4):
            if pc in lits:
                continue
            e = seen.get(pc)
            w = struct.unpack_from('<I', code, pc - 0x100000)[0]
            if not e:
                if (pc, 'run') not in waived:
                    missing.append('%08X never ran' % pc)
                continue
            if (w >> 28) < 14:     # 15: BLX to an address, unconditional
                if not e[1] and (pc, 'held') not in waived:
                    missing.append('%08X condition never held' % pc)
                if not e[2] and (pc, 'failed') not in waived:
                    missing.append('%08X condition never failed' % pc)
    c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing)))
