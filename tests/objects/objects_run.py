"""The differential tests of native classes (docs/native-objects.md, "Testing across two layouts"): each case is a set of
objects laid out as the 3DS laid them out, at 3DS addresses in the emulator's scratch memory. The original's function runs on
them in Unicorn; ours (tests/objects/objects_cli.cpp) converts them to native objects with each class's converter
(tests/objects/convert_demo.cpp), runs, and converts back. Every byte of every piece of memory is compared after the call, so a
write the original makes and ours does not (or the reverse) shows, whatever member it falls in.

A case is a dict:
  entry     the CLI's entry ('insert', 'discard', 'queue34'); func, the original's address
  r         the argument registers r0..r2
  mem       {3DS address: bytes}, the pieces of memory (in the scratch memory, below STUB_PAGE)
  g         Demo::sInstance (the word at 0x0070A210) for the call, or None to leave it
  thread    {'mgr': ThreadMgr address, 'tls': the thread-local block's address, 'thread': the sead::Thread} or None: the
            thread the call runs on, found as the original finds it (0x0010E294: the slot index at mgr+0x24 in the block)
  heaps     [(address, next, end)]: stand-in heaps (their object's first word must be HEAP_VT)

Stand-ins on the original's side are Unicorn hooks on a `bx lr` written in the scratch code page: the heap's tryAlloc (slot
+0x18 of HEAP_VT) gives blocks one after another as objtest::BumpHeap does, and TEST_VT's slot 0 is the tests' command class
(objtest::TestCommand). Coverage: every instruction of the functions named, both outcomes of every condition, across the
cases (as tests/leaf/leaf_run.py measures it).
"""
import os
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..', 'differential'))
import arm_original  # noqa: E402
import native  # noqa: E402

ROOT = native.ROOT
CLI_SOURCES = ['tests/objects/objects_cli.cpp', 'tests/objects/convert_demo.cpp', 'src/game/demo/demo.cpp',
               'src/game/sead/heap.cpp', 'src/game/sead/ptr_array.cpp']
SOURCES = CLI_SOURCES + ['tests/objects/objects_run.py', 'tests/objects/image.h', 'tests/objects/convert_demo.h',
                         'src/game/demo/demo.h', 'src/game/sead/heap.h', 'src/game/sead/ptr_array.h', 'src/crt/arm_int.h']

STUB_PAGE = arm_original.HEAP + arm_original.HEAP_SIZE - 0x1000
HEAP_VT = STUB_PAGE + 0x400          # a vtable whose slot +0x18 is the stand-in heap's tryAlloc
TEST_VT = STUB_PAGE + 0x480          # the tests' command class: slot 0 is its run
SCRATCH_END = STUB_PAGE
INSTANCE = 0x0070A210                # Demo::sInstance
THREAD_MGR = 0x00715430              # sead::ThreadMgr::sInstance
BX_LR = 0xE12FFF1E
_exe = []


def build_cli():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('objects_cli.exe' if sys.platform == 'win32' else 'objects_cli')
        cmd = [native.compiler(), '-std=c++14', '-O2', '-Wall', '-Wextra', '-fno-fast-math', '-ffp-model=strict',
               '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in CLI_SOURCES] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('objects_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def _cond(cc, n, z, c, v):
    return [z, not z, c, not c, n, not n, v, not v, c and not z, (not c) or z, n == v, n != v, (not z) and n == v,
            z or n != v, True, False][cc]


def _literal_words(code, lo, hi):
    sys.path.insert(0, str(ROOT / 'tools'))
    import leaf_candidates
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    return {x for x in leaf_candidates.literal_words(md, code, lo, hi) if lo <= x < hi}


def _line(cs):
    words = [cs['entry']] + ['r%d=%x' % (i, v & 0xFFFFFFFF) for i, v in enumerate(cs.get('r', []))]
    if cs.get('g') is not None:
        words.append('g=%x' % cs['g'])
    if cs.get('thread'):
        words.append('thread=%x' % cs['thread']['thread'])
    words.append('testvt=%x' % TEST_VT)
    words += ['heap=%x:%x:%x' % h for h in cs.get('heaps', [])]
    words += ['mem=%x:%s' % (a, b.hex()) for a, b in sorted(cs['mem'].items())]
    return ' '.join(words) + '\n'


def _answer(text):
    mem, heaps, charges = {}, {}, {}
    for w in text.split():
        k, v = w.split('=', 1)
        p = v.split(':')
        if k == 'mem':
            mem[int(p[0], 16)] = bytes.fromhex(p[1])
        elif k == 'heap':
            heaps[int(p[0], 16)] = int(p[1], 16)
        elif k == 'charge':
            charges.setdefault(int(p[0], 16), []).append((int(p[1], 16), int(p[2], 16)))
    return mem, heaps, charges


def run(c, name, cases, functions, waive=()):
    """functions: [(address, size)] whose coverage the cases must give."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A
    o = arm_original.original()
    uc = o.uc
    code = arm_original.code_bin_path().read_bytes()
    heap_stub = o.stub([BX_LR], slot=0)
    cmd_stub = o.stub([BX_LR], slot=1)
    o.write(HEAP_VT, struct.pack('<8I', *([0] * 6 + [heap_stub, 0])))
    o.write(TEST_VT, struct.pack('<I', cmd_stub))
    state = {}

    def on_heap(uc_, pc, sz, user):
        this, size, align = (uc_.reg_read(A.UC_ARM_REG_R0 + i) for i in range(3))
        h = state['heaps'][this]
        at = (h['next'] + align - 1) // align * align
        if at + size > h['end']:
            uc_.reg_write(A.UC_ARM_REG_R0, 0)
            return
        h['next'] = at + size
        h['charges'].append((size, align))
        uc_.reg_write(A.UC_ARM_REG_R0, at)

    def on_cmd(uc_, pc, sz, user):
        cmd, demo = uc_.reg_read(A.UC_ARM_REG_R0), uc_.reg_read(A.UC_ARM_REG_R1)
        state['runs'] += 1
        o.write(cmd + 0xC, struct.pack('<II', state['runs'], demo))

    seen = {}

    def on_code(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc != 14:
            cpsr = uc_.reg_read(A.UC_ARM_REG_CPSR)
            if _cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1), bool(cpsr >> 28 & 1)):
                e[1] += 1
            else:
                e[2] += 1

    hooks = [uc.hook_add(UC_HOOK_CODE, on_heap, None, heap_stub, heap_stub),
             uc.hook_add(UC_HOOK_CODE, on_cmd, None, cmd_stub, cmd_stub)]
    hooks += [uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in functions]
    uc.ctl_flush_tb()     # code translated before the hooks were added would not call them
    saved = {a: o.read(a, 4) for a in (INSTANCE, THREAD_MGR)}
    want = []
    try:
        for cs in cases:
            for a, b in cs['mem'].items():
                if not (arm_original.HEAP <= a and a + len(b) <= SCRATCH_END):
                    raise RuntimeError('%s: a piece of memory outside the scratch area at 0x%X' % (name, a))
                o.write(a, b)
            state['heaps'] = {a: {'next': nx, 'end': end, 'charges': []} for a, nx, end in cs.get('heaps', [])}
            state['runs'] = 0
            if cs.get('g') is not None:
                o.write(INSTANCE, struct.pack('<I', cs['g']))
            if cs.get('thread'):
                o.write(THREAD_MGR, struct.pack('<I', cs['thread']['mgr']))
                uc.reg_write(A.UC_ARM_REG_C13_C0_3, cs['thread']['tls'])
            o.call(cs['func'], cs.get('r', []))
            mem = {a: o.read(a, len(b)) for a, b in cs['mem'].items()}
            want.append((mem, {a: h['next'] for a, h in state['heaps'].items()},
                         {a: h['charges'] for a, h in state['heaps'].items() if h['charges']}))
            for a, v in saved.items():
                o.write(a, v)
    finally:
        for h in hooks:
            uc.hook_del(h)
    r = subprocess.run([str(build_cli())], input=''.join(_line(cs) for cs in cases), capture_output=True, text=True,
                       timeout=600)
    if r.returncode:
        raise RuntimeError('objects_cli %s failed (%d): %s' % (name, r.returncode, r.stderr[-500:]))
    got = r.stdout.splitlines()
    c.check(len(got) == len(cases), '%s: ours answered %d of %d' % (name, len(got), len(cases)))
    for i, (cs, (wmem, wheaps, wcharges), g) in enumerate(zip(cases, want, got)):
        gmem, gheaps, gcharges = _answer(g)
        why = []
        for a in sorted(wmem):
            wb, gb = wmem[a], gmem.get(a, b'')
            if wb != gb:
                diff = [j for j in range(min(len(wb), len(gb))) if wb[j] != gb[j]][:6]
                why.append('memory at 0x%X differs at +%s (original %s, ours %s)' % (
                    a, ','.join('0x%X' % j for j in diff), ' '.join('%02x' % wb[j] for j in diff),
                    ' '.join('%02x' % gb[j] for j in diff)))
        if wheaps != gheaps:
            why.append('heaps after: original %s, ours %s' % (wheaps, gheaps))
        if wcharges != gcharges:
            why.append('blocks given: original %s, ours %s' % (wcharges, gcharges))
        c.check(not why, '%s case %d (%s): %s' % (name, i, cs.get('what', ''), '; '.join(why)))
    waived = set(waive)
    missing = []
    for a, n in functions:
        lits = _literal_words(code, a, a + n)
        for pc in range(a, a + n, 4):
            if pc in lits:
                continue
            e = seen.get(pc)
            w = struct.unpack_from('<I', code, pc - 0x100000)[0]
            if not e:
                if (pc, 'run') not in waived:
                    missing.append('%08X never ran' % pc)
                continue
            if (w >> 28) != 14:
                if not e[1] and (pc, 'held') not in waived:
                    missing.append('%08X condition never held' % pc)
                if not e[2] and (pc, 'failed') not in waived:
                    missing.append('%08X condition never failed' % pc)
    c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing[:12])))


class Layout:
    """Places pieces of memory one after another in the scratch area, as a case is built."""

    def __init__(self):
        self.next = arm_original.HEAP
        self.mem = {}

    def alloc(self, data, align=8):
        self.next = (self.next + align - 1) // align * align
        a = self.next
        self.next += len(data)
        if self.next > SCRATCH_END:
            raise RuntimeError('the case does not fit the scratch area')
        self.mem[a] = bytearray(data)
        return a

    def put(self, addr, fmt, *vals):
        for a, b in self.mem.items():
            if a <= addr and addr + struct.calcsize(fmt) <= a + len(b):
                struct.pack_into(fmt, b, addr - a, *vals)
                return
        raise RuntimeError('0x%X is in no piece of the case' % addr)

    def pieces(self):
        return {a: bytes(b) for a, b in self.mem.items()}
