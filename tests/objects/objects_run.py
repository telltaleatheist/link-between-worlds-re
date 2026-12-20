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
  heaps     [{'address', 'size', 'take'}]: sead::ExpHeaps made before the call by the original's 0x0010CC7C (no lock) at
            address, then blocks of the sizes in 'take' taken from each by 0x0049CBE4, alignment 4; ours does the same
            (src/game/sead/exp_heap.cpp, tested in tests/differential/test_exp_heap.py). The heap object's first 0x74 bytes
            are no piece (the original's create writes them; ours has its own members); +0x74 on and the heap's memory are,
            and the CLI stores our heap's lists and live headers into them (convert_demo.cpp, store_exp_heap).

A stand-in on the original's side is a Unicorn hook on a `bx lr` written in the scratch code page: TEST_VT's slot 0 is the
tests' command class (objtest::TestCommand). Coverage: every instruction of the functions named, both outcomes of every
condition, across the cases (as tests/leaf/leaf_run.py measures it).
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
               'src/game/sead/heap.cpp', 'src/game/sead/exp_heap.cpp', 'src/game/sead/list.cpp',
               'src/game/sead/ptr_array.cpp', 'src/game/sead/disposer.cpp', 'src/game/sdk/os_memory.cpp',
               'src/game/sead/thread.cpp', 'src/game/sead/safe_string.cpp', 'src/game/common/not_ported.cpp',
               'src/game/sdk/ctr_host.cpp', 'src/game/sdk/kernel.cpp', 'src/game/sdk/os_sync.cpp']
SOURCES = CLI_SOURCES + ['tests/objects/objects_run.py', 'tests/native/quiet_faults.h', 'tests/objects/image.h', 'tests/objects/convert_demo.h',
                         'src/game/demo/demo.h', 'src/game/sead/heap.h', 'src/game/sead/exp_heap.h',
                         'src/game/sead/list.h', 'src/game/sead/critical_section.h', 'src/game/sead/disposer.h',
                         'src/game/sdk/os_memory.h', 'src/game/sead/ptr_array.h',
                         'src/crt/arm_int.h', 'src/game/sead/thread.h', 'src/game/sead/safe_string.h',
                         'src/game/sead/singleton.h', 'src/game/common/not_ported.h', 'src/game/sdk/ctr_host.h']

STUB_PAGE = arm_original.HEAP + arm_original.HEAP_SIZE - 0x1000
TEST_VT = STUB_PAGE + 0x480          # the tests' command class: slot 0 is its run
NAME = STUB_PAGE + 0x500             # a SafeString {vtable, chars} naming the heaps
CREATE_HEAP, HEAP_ALLOC = 0x0010CC7C, 0x0049CBE4
LOCK, UNLOCK = 0x0010C0B8, 0x0010EEE0  # sead::CriticalSection: made to return at once (create takes the heap tree's lock)
SCRATCH_END = STUB_PAGE
INSTANCE = 0x0070A210                # Demo::sInstance
THREAD_MGR = 0x00715430              # sead::ThreadMgr::sInstance
HEAP_MGR = 0x00715210                # sead::HeapMgr::sInstance: none, so a failed allocation calls no callback
BX_LR = 0xE12FFF1E
_exe = []


def build_cli():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('objects_cli.exe' if sys.platform == 'win32' else 'objects_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-Wall', '-Wextra', '-fno-fast-math', '-ffp-model=strict',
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
    words += ['heap=%x:%x:%s' % (h['address'], h['size'], ','.join('%x' % t for t in h['take']))
              for h in cs.get('heaps', [])]
    words += ['mem=%x:%s' % (a, b.hex()) for a, b in sorted(cs['mem'].items())]
    return ' '.join(words) + '\n'


def _answer(text):
    mem = {}
    for w in text.split():
        k, v = w.split('=', 1)
        p = v.split(':')
        if k == 'mem':
            mem[int(p[0], 16)] = bytes.fromhex(p[1])
    return mem


def run(c, name, cases, functions, waive=()):
    """functions: [(address, size)] whose coverage the cases must give."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A
    o = arm_original.original()
    uc = o.uc
    code = arm_original.code_bin_path().read_bytes()
    cmd_stub = o.stub([BX_LR], slot=1)
    patched = {a: o.read(a, 4) for a in (LOCK, UNLOCK)}
    for a in patched:
        o.write(a, struct.pack('<I', BX_LR))
    o.write(TEST_VT, struct.pack('<I', cmd_stub))
    o.write(NAME, struct.pack('<II', 0x006F5988, NAME + 8) + b'TestHeap\0')
    state = {}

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

    hooks = [uc.hook_add(UC_HOOK_CODE, on_cmd, None, cmd_stub, cmd_stub)]
    hooks += [uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in functions]
    uc.ctl_flush_tb()     # code translated before the hooks were added would not call them
    saved = {a: o.read(a, 4) for a in (INSTANCE, THREAD_MGR, HEAP_MGR)}
    want = []
    try:
        for cs in cases:
            for a, b in cs['mem'].items():
                if not (arm_original.HEAP <= a and a + len(b) <= SCRATCH_END):
                    raise RuntimeError('%s: a piece of memory outside the scratch area at 0x%X' % (name, a))
                o.write(a, b)
            state['runs'] = 0
            o.write(HEAP_MGR, struct.pack('<I', 0))
            for h in cs.get('heaps', []):
                if o.call(CREATE_HEAP, [h['address'], h['size'], NAME, 0])[0] != h['address']:
                    raise RuntimeError('%s: the original made no heap at 0x%X' % (name, h['address']))
                for t in h['take']:
                    o.call(HEAP_ALLOC, [h['address'], t, 4])
            if cs.get('g') is not None:
                o.write(INSTANCE, struct.pack('<I', cs['g']))
            if cs.get('thread'):
                o.write(THREAD_MGR, struct.pack('<I', cs['thread']['mgr']))
                uc.reg_write(A.UC_ARM_REG_C13_C0_3, cs['thread']['tls'])
            o.call(cs['func'], cs.get('r', []))
            want.append({a: o.read(a, len(b)) for a, b in cs['mem'].items()})
            for a, v in saved.items():
                o.write(a, v)
    finally:
        for h in hooks:
            uc.hook_del(h)
        for a, v in patched.items():
            o.write(a, v)
        uc.ctl_flush_tb()
    r = subprocess.run([str(build_cli())], input=''.join(_line(cs) for cs in cases), capture_output=True, text=True,
                       timeout=600)
    if r.returncode:
        raise RuntimeError('objects_cli %s failed (%d): %s' % (name, r.returncode, r.stderr[-500:]))
    got = r.stdout.splitlines()
    c.check(len(got) == len(cases), '%s: ours answered %d of %d' % (name, len(got), len(cases)))
    for i, (cs, wmem, g) in enumerate(zip(cases, want, got)):
        gmem = _answer(g)
        why = []
        for a in sorted(wmem):
            wb, gb = wmem[a], gmem.get(a, b'')
            if wb != gb:
                diff = [j for j in range(min(len(wb), len(gb))) if wb[j] != gb[j]][:6]
                why.append('memory at 0x%X differs at +%s (original %s, ours %s)' % (
                    a, ','.join('0x%X' % j for j in diff), ' '.join('%02x' % wb[j] for j in diff),
                    ' '.join('%02x' % gb[j] for j in diff)))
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

    def gap(self, n, align=8):
        """Room for memory the original writes that is no piece (not compared)."""
        self.next = (self.next + align - 1) // align * align
        a = self.next
        self.next += n
        if self.next > SCRATCH_END:
            raise RuntimeError('the case does not fit the scratch area')
        return a

    def alloc(self, data, align=8):
        a = self.gap(len(data), align)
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
