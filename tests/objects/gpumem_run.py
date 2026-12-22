"""The differential tests of the GPU memory bookkeeping (src/game/graphics/gpu_memory.cpp, docs/gfx-memory.md): sequences of
operations on the original's functions in Unicorn and on ours (tests/objects/gpumem_cli.cpp). After each operation the answer, the
calls the memory hooks and the GPU driver saw, and the whole state are compared: the manager's words, every block (its node and
its memory, command space and records, byte by byte), every typed buffer and the list of 0x28-byte nodes.

The original's memory hooks (0x00714820, 0x00714824) are stubs in Unicorn that answer from the same bump allocator as ours
(a request of 0x8000 bytes or more is refused, the address 0). The calls the manager makes outside the bookkeeping (0x00601914
flush, 0x0060226C sending the records, 0x0060191C reading a register) are logged and made to return. The locks do not appear here.

An operation is one text line (the same on both sides):
  reset a f nb nk     fresh state: hooks (allocate a, free f: 0 or 1), the next block and buffer ids
  mb n / mk n         0x00600148 / 0x0060027C: n ids
  sb id / sk id       0x005FF418 / 0x005FF5DC
  bb a b              0x005FF850
  rl ids...           0x005FF9AC
  tb type c1 c2 mem   0x005FFAF0
  rf i                0x005FFBDC
  sp, qb code         0x005FFC18, 0x006005BC
  pc w1 .. w11        0x005FF018: a picture's copy (its arguments in order)
  fi w1 .. w8         0x005FF2C8: two pieces of memory filled
  ec n                0x005FFF7C: closed with the first piece's bytes; ca a n: 0x005FF104, a jump; li a n: 0x005FEF5C, a list
  el                  0x005FFDC0; lc w1 .. w7: 0x005FF064, a copy by lines
  ln, os, sa code, ac n, w38 v, sl, cl key, mkb a b, ap, cr k, q code   the other functions
  set name value      a field only the game's other code writes (see the CLI)
  lset i e w v, lnode  the list's nodes' words, a node added last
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
CLI_SOURCES = ['tests/objects/gpumem_cli.cpp', 'src/game/graphics/gpu_memory.cpp', 'src/game/sdk/gx.cpp',
               'src/game/common/not_ported.cpp']
SOURCES = CLI_SOURCES + ['tests/objects/gpumem_run.py', 'tests/native/quiet_faults.h', 'src/game/graphics/gpu_memory.h',
                         'tests/objects/gpumem_state.h', 'src/game/sdk/gx.h', 'src/game/common/not_ported.h']

MGR = 0x0079CAB8
HOOKS = 0x00714820           # allocate, free, the next block id (+8), the next buffer id (+0xC)
CURSOR, END, ONE_SHOT, LIST_PTR, SHADER_PTR = 0x00715480, 0x00715484, 0x00715488, 0x0071548C, 0x007157A4
ALLOC_STUB = arm_original.HEAP + arm_original.HEAP_SIZE - 0x1000 + 0x100
FREE_STUB = ALLOC_STUB + 8
ALLOC_FROM = 0x20010000      # where the stand-in allocator starts (gpumem_cli.cpp's kFirst)
FAIL_AT = 0x8000
SCRATCH = arm_original.HEAP + 0x300000      # the list's head struct, the shader object's first word
HEAD = SCRATCH
SHADER = SCRATCH + 0x100
FLUSH, SEND, READ_REG = 0x00601914, 0x0060226C, 0x0060191C
LOCK_Q, UNLOCK_Q = 0x003E3F00, 0x003E3F10      # the GSP request queue's mutex (the real functions start 4 bytes in)
BX_LR = 0xE12FFF1E
REGISTER = 0xA5A50000
F = dict(make_blocks=0x00600148, make_buffers=0x0060027C, select_block=0x005FF418, select_buffer=0x005FF5DC,
         build=0x005FF850, release=0x005FF9AC, typed=0x005FFAF0, flag=0x005FFBDC, list_node=0x005FEEAC,
         one_shot=0x005FEF14, active=0x005FEF2C, advance=0x00601378, w38=0x00601450, start_list=0x00590520,
         clear=0x00106030, make_block=0x00496204, append=0x00601468, close=0x00602214, query=0x006003D8,
         split=0x005FFC18, query_buffer=0x006005BC, picture=0x005FF018, end_list=0x005FFDC0, lines=0x005FF064,
         end_calling=0x005FFF7C, call=0x005FF104, list=0x005FEF5C, fill=0x005FF2C8)
_exe = []


def build_cli():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('gpumem_cli.exe' if sys.platform == 'win32' else 'gpumem_cli')
        cmd = [native.compiler(), native.std_flag(), '-O2', '-Wall', '-Wextra', '-Wno-unused-parameter', '-fno-fast-math',
               '-ffp-model=strict', '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in CLI_SOURCES] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('gpumem_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


class _Original:
    def __init__(self, o):
        self.o = o
        self.uc = o.uc
        self.log = []
        self.next = ALLOC_FROM
        self.refuse = False

    def u32(self, a):
        return self.o.read_u32(a)

    def put(self, a, v):
        self.o.write(a, struct.pack('<I', v & 0xFFFFFFFF))

    # --- the stand-ins' code hooks ---
    def on_alloc(self, uc, pc, sz, user):
        from unicorn import arm_const as A
        t, k, i, size = (uc.reg_read(A.UC_ARM_REG_R0 + n) for n in range(4))
        a = 0
        if size < FAIL_AT and not self.refuse:
            a = self.next
            self.next += ((size + 0xFF) & ~0xFF) + 0x100
        self.log.append('A(%x,%x,%x,%x)=%x' % (t, k, i, size, a))
        uc.reg_write(A.UC_ARM_REG_R0, a)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def on_free(self, uc, pc, sz, user):
        from unicorn import arm_const as A
        t, k, i, a = (uc.reg_read(A.UC_ARM_REG_R0 + n) for n in range(4))
        self.log.append('F(%x,%x,%x,%x)' % (t, k, i, a))
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def on_flush(self, uc, pc, sz, user):
        from unicorn import arm_const as A
        self.log.append('G(%x,%x)' % (uc.reg_read(A.UC_ARM_REG_R0), uc.reg_read(A.UC_ARM_REG_R1)))
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def on_lock(self, uc, pc, sz, user):
        from unicorn import arm_const as A
        self.log.append('K' if pc == LOCK_Q else 'U')
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def on_send(self, uc, pc, sz, user):
        from unicorn import arm_const as A
        self.log.append('S')
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def on_reg(self, uc, pc, sz, user):
        from unicorn import arm_const as A
        reg = uc.reg_read(A.UC_ARM_REG_R0)
        self.log.append('R(%x)' % reg)
        self.put(uc.reg_read(A.UC_ARM_REG_R1), REGISTER | (reg & 0xFFFF))
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    # --- state ---
    def reset(self, alloc, free, nb, nk):
        o = self.o
        o.write(MGR, bytes(0x200))
        o.write(HOOKS, bytes(0x10))
        o.write(CURSOR, bytes(0x10))
        o.write(LIST_PTR, bytes(4))
        o.write(HEAD, bytes(0x1000))
        self.put(SHADER_PTR, SHADER)
        self.put(HOOKS, ALLOC_STUB if alloc else 0)
        self.put(HOOKS + 4, FREE_STUB if free else 0)
        self.put(HOOKS + 8, nb)
        self.put(HOOKS + 0xC, nk)
        self.next = ALLOC_FROM
        self.refuse = False
        o.write(ALLOC_FROM, bytes(0x1E0000))

    def node(self, bucket_base, id_):
        n = self.u32(bucket_base + 4 * (id_ & 31))
        while n and self.u32(n) != id_:
            n = self.u32(n + (0x40 if bucket_base == MGR + 0x1C else 0x18))
        return n

    def call(self, name, *args):
        return self.o.call(F[name], list(args), max_instructions=200000)[0]

    def op(self, line):
        parts = line.split()
        op, a = parts[0], [int(x, 16) for x in parts[1:] if all(ch in '0123456789abcdefABCDEF' for ch in x)]
        o = self.o
        ans = '-'
        if op == 'reset':
            self.reset(*a)
        elif op == 'hk':
            self.put(HOOKS, ALLOC_STUB if a[0] else 0)
            self.put(HOOKS + 4, FREE_STUB if a[1] else 0)
            self.refuse = bool(a[2])
        elif op == 'rc':
            cur = self.u32(MGR + 0x9C)
            if cur:
                arr = arm_original.HEAP + 0x200000
                self.put(arr, self.u32(cur))
                self.call('release', 1, arr)
        elif op in ('mb', 'mk'):
            out = arm_original.HEAP + 0x200000
            o.write(out, bytes(0x400))
            self.call('make_blocks' if op == 'mb' else 'make_buffers', a[0], out)
            ans = ','.join('%x' % self.u32(out + 4 * i) for i in range(a[0])) or '-'
        elif op == 'sb':
            self.call('select_block', a[0])
        elif op == 'sk':
            self.call('select_buffer', a[0])
        elif op == 'bb':
            self.call('build', a[0], a[1])
        elif op == 'rl':
            arr = arm_original.HEAP + 0x200000
            o.write(arr, struct.pack('<%dI' % max(len(a), 1), *(a or [0])))
            self.call('release', len(a), arr)
        elif op == 'tb':
            self.call('typed', *a)
        elif op == 'rf':
            self.call('flag', a[0])
        elif op == 'ln':
            ans = '%x' % self.call('list_node')
        elif op == 'os':
            ans = '%x' % self.call('one_shot')
        elif op == 'sa':
            self.call('active', a[0])
        elif op == 'ac':
            self.call('advance', a[0])
        elif op == 'w38':
            self.call('w38', a[0])
        elif op == 'sl':
            ans = '%x' % self.call('start_list', HEAD)
        elif op == 'cl':
            self.call('clear', a[0])
        elif op == 'mkb':
            ans = '%x' % self.call('make_block', a[0], a[1])
        elif op == 'ap':
            self.call('append')
        elif op == 'el':
            self.call('end_list')
        elif op in ('ec', 'ca', 'li'):
            self.call({'ec': 'end_calling', 'ca': 'call', 'li': 'list'}[op], *a)
        elif op == 'lc':
            self.call('lines', *a)
        elif op == 'sp':
            self.call('split')
        elif op == 'qb':
            out = arm_original.HEAP + 0x200000
            self.put(out, 0xDEAD0001)
            self.call('query_buffer', a[0], out)
            ans = '%x' % self.u32(out)
        elif op == 'pc':
            self.call('picture', *a)
        elif op == 'fi':
            self.call('fill', *a)
        elif op == 'cr':
            cur = self.u32(MGR + 0x9C)
            self.call('close', cur, self.u32(cur + 0x18) + 28 * a[0])
        elif op == 'q':
            out = arm_original.HEAP + 0x200000
            o.write(out, struct.pack('<2I', 0xDEAD0001, 0xDEAD0002))
            self.call('query', a[0], out)
            ans = '%x,%x' % (self.u32(out), self.u32(out + 4))
        elif op == 'set':
            name, v = parts[1], int(parts[2], 16)
            cur = self.u32(MGR + 0x9C)
            if name == 'm11': o.write(MGR + 0x11, bytes([v & 255]))
            elif name == 'm12': o.write(MGR + 0x12, bytes([v & 255]))
            elif name == 'lb':
                if v == 0xFFFFFFFF:
                    v = self.u32(cur) if cur else 0
                self.put(MGR + 0xA0, self.node(MGR + 0x1C, v) if v else 0)
            elif name == 'one': self.put(ONE_SHOT, v)
            elif name == 'sf': self.put(SHADER, v)
            elif name == 'cursor': self.put(CURSOR, v)
            elif cur and name == 'm30': self.put(cur + 0x30, v)
            elif cur and name == 'm34': self.put(cur + 0x34, v)
            elif cur and name == 'm3c': o.write(cur + 0x3C, bytes([v & 255]))
            elif cur and name == 'm3d': o.write(cur + 0x3D, bytes([v & 255]))
            elif cur and name == 'm10': self.put(cur + 0x10, v)
            elif cur and name == 'ri': self.put(cur + 0x28, v)
            elif cur and name == 'mode': self.put(cur + 0x2C, v)
            elif cur and name == 'rtype':
                o.write(self.u32(cur + 4) + (self.u32(cur + 0x18) - self.u32(cur + 4)) + 28 * v, bytes([int(parts[3], 16) & 255]))
            elif cur and name == 'cmd':
                self.put(self.u32(cur + 4) + v, int(parts[3], 16))
        elif op == 'lset':
            idx, e, w, v = a
            n = self.u32(HEAD)
            for _ in range(idx):
                n = self.u32(n + 0x24) if n else 0
            if n:
                self.put(n + 16 * (e & 1) + 4 * (w & 3), v)
        elif op == 'lnode':
            n = self.call('list_node')
            last = self.u32(HEAD + 8)
            if n and last:
                self.put(last + 0x24, n)
                self.put(HEAD + 8, n)
        return ans

    def state(self, memory=True):
        u = self.u32
        cur = u(MGR + 0x9C)
        lb = u(MGR + 0xA0)
        act = [u(MGR + 0x128 + 4 * i) for i in range(3)]
        o = []
        o.append('cur=%x cursor=%x end=%x one=%x nb=%x nk=%x idx=%x lb=%x m11=%x m12=%x act=%s sf=%x' % (
            u(cur) if cur else 0, u(CURSOR), u(END), u(ONE_SHOT), u(HOOKS + 8), u(HOOKS + 0xC), u(MGR + 0x124),
            u(lb) if lb else 0, self.o.read(MGR + 0x11, 1)[0], self.o.read(MGR + 0x12, 1)[0],
            ','.join('%x' % (u(x) if x else 0) for x in act), u(SHADER)))
        for i in range(32):
            n = u(MGR + 0x1C + 4 * i)
            while n:
                f = [u(n + k) for k in range(0, 0x40, 4)]
                bytes_ = self.o.read(n + 0x3C, 2)
                base, size, cap = f[1], f[2], f[7]
                mem = self.o.read(base, size + 28 * cap).hex() if base and memory else ''
                o.append('B%x@%x:%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%x,%s' % (
                    f[0], n, f[1], f[2], f[3], f[4], f[5], f[6], f[7], f[8], f[9], f[10], f[11], f[12], f[13], int(f[14] != 0),
                    bytes_[0], bytes_[1], mem))
                n = u(n + 0x40)
        for i in range(32):
            n = u(MGR + 0xA4 + 4 * i)
            while n:
                f = [u(n + k) for k in range(0, 0x1C, 4)]
                o.append('K%x@%x:%x,%x,%x,%x,%x' % (f[0], n, f[1], f[2], f[3], f[4], f[5]))
                n = f[6]
        lp = u(LIST_PTR)
        if lp:
            first, m04, last, m0c = u(lp), u(lp + 4), u(lp + 8), u(lp + 12)
            o.append('L%x,%x,%x,%x' % (first, m04, last, m0c))
            n = first
            while n:
                w = [u(n + 4 * k) for k in range(10)]
                o.append('N%x:%s%x,%x' % (n, ''.join('%x,' % x for x in w[:8]), w[8], w[9]))
                n = w[9]
        return ' '.join(o)


def line(seq):
    return ''.join(op + '\n' for op in seq['ops'])


def run(c, name, seqs, functions, waive=(), data=()):
    """functions: [(address, size)] whose coverage the sequences must give."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A
    o = arm_original.original()
    uc = o.uc
    code = arm_original.code_bin_path().read_bytes()
    seen = {}

    def on_code(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc != 14:
            cpsr = uc_.reg_read(A.UC_ARM_REG_CPSR)
            if objects_run._cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1),
                                 bool(cpsr >> 28 & 1)):
                e[1] += 1
            else:
                e[2] += 1

    run_ = _Original(o)
    o.write(ALLOC_STUB, struct.pack('<4I', BX_LR, 0, BX_LR, 0))
    saved = {a: o.read(a, 4) for a in (SEND, READ_REG)}
    hooks = [uc.hook_add(UC_HOOK_CODE, run_.on_alloc, None, ALLOC_STUB, ALLOC_STUB),
             uc.hook_add(UC_HOOK_CODE, run_.on_free, None, FREE_STUB, FREE_STUB),
             uc.hook_add(UC_HOOK_CODE, run_.on_flush, None, FLUSH, FLUSH),
             uc.hook_add(UC_HOOK_CODE, run_.on_send, None, SEND, SEND),
             uc.hook_add(UC_HOOK_CODE, run_.on_reg, None, READ_REG, READ_REG),
             uc.hook_add(UC_HOOK_CODE, run_.on_lock, None, LOCK_Q, LOCK_Q),
             uc.hook_add(UC_HOOK_CODE, run_.on_lock, None, UNLOCK_Q, UNLOCK_Q)]
    hooks += [uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in functions]
    uc.ctl_flush_tb()
    want = []
    try:
        for seq in seqs:
            answers = []
            for op in seq['ops']:
                run_.log = []
                r = run_.op(op)
                answers.append(r + ' | ' + ' '.join(run_.log) + ' | ' + run_.state())
            want.append(answers)
    finally:
        for h in hooks:
            uc.hook_del(h)
        uc.ctl_flush_tb()
    r = subprocess.run([str(build_cli())], input=''.join(line(s) for s in seqs), capture_output=True, text=True,
                       timeout=600)
    if r.returncode:
        raise RuntimeError('gpumem_cli %s failed (%d): %s' % (name, r.returncode, r.stderr[-500:]))
    got = r.stdout.splitlines()
    total = sum(len(s['ops']) for s in seqs)
    c.check(len(got) == total, '%s: ours answered %d of %d' % (name, len(got), total))
    k = 0
    for i, (seq, w) in enumerate(zip(seqs, want)):
        why = ''
        for j, wo in enumerate(w):
            go = got[k + j].replace(' |  | ', ' | | ') if k + j < len(got) else ''
            wo = wo.replace(' |  | ', ' | | ')
            if wo.split() != go.split():
                why = 'op %d %r: original %s; ours %s' % (j, seq['ops'][j], wo[:700], go[:700])
                break
        k += len(w)
        c.check(not why, '%s sequence %d (%s): %s' % (name, i, seq.get('what', ''), why))
    waived = set(waive)
    missing = []
    for a, n in functions:
        lits = objects_run._literal_words(code, a, a + n)
        for pc in range(a, a + n, 4):
            if pc in lits or any(lo <= pc < hi for lo, hi in data):   # a literal pool or a jump table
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
    c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing[:300])))
