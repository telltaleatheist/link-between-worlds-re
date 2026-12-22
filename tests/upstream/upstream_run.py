"""The shared part of the tests of upstream's linked functions (shared/upstream_linked.tsv, docs/upstream-linked.md).

Build: each upstream source is compiled exactly as the native build compiles it (the flags of shared/game_flags.txt, which
CMakeLists.txt reads for albw_game, through tools/native_cc.py, with its include folders from shared/native_includes.tsv),
plus -fPIC. The object's own function is
then renamed `albw_up_<ADDRESS>` and each call it makes to another function `albw_up_<that address>`, and every other
symbol it defines is made local (llvm-objcopy: the sources keep their own names, which collide, `f` in many of them, and
so do their helpers and constants), and the objects are linked into one library with undefined
symbols refused, so every call resolves to one of upstream's linked functions. tests/upstream/upstream_cli.cpp calls them.

Cases: drawn from the function's signature (integers with their edges, floats with the special values, buffers of random
bytes behind pointers), run on the original in Unicorn first. Drawing goes on until the cases have run every instruction of
the original function and taken both ways of every conditional instruction (and 16 more after that), or a cap is reached.
A memory hook records every byte the original reads or writes: a case that touches memory outside its own buffers, the
stack and the original's code and read-only data (a null or wild pointer) is dropped, and each buffer is cut to the bytes the
original touched before ours gets it, so ours can only reach what the original did. Compared after the call: the result
(as the function's type has it: a narrow integer extended as its type says, a 64-bit one in r0 and r1, a float in s0, where a
NaN only has to be a NaN), and every buffer byte for byte.

Globals (#846; docs/upstream-linked.md, "Globals"): a function that uses game globals (the `globals` column, `address=symbol`)
has each symbol renamed to our definition, `albw::g_<address>` in src/game/globals, which is linked into the library. Each case
draws the bytes of every global the function and its callees reach (its span, shared/game_globals.tsv): often the value the
original's static constructors leave (all of them run once, in order, in Unicorn), otherwise drawn bytes. They are written at
the global's 3DS address on the original's side and into our definition on ours, and compared after the call.
"""
import hashlib
import os
import random
import re
import struct
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))   # coff_rename sits beside this file
import arm_original
import coff_rename
import native
from check import SPECIAL_F32, same_float

ROOT = native.ROOT
UP = native.UP                    # upstream's tree, relative to the repository (extern/albw-decomp-ai; tools/upstream_root.py)
UPD = ROOT / UP
TSV = 'shared/upstream_linked.tsv'
CLI = 'tests/upstream/upstream_cli.cpp'
ME = ['tests/upstream/upstream_run.py', 'tests/upstream/coff_rename.py', CLI, 'tests/native/quiet_faults.h', TSV, 'src/crt/arm_float.h', 'src/crt/armcc_compat.h', 'tools/native_cc.py',
      'shared/native_includes.tsv', 'shared/game_flags.txt']
def game_flags():
    """shared/game_flags.txt: the flags albw_game is built with (CMakeLists.txt reads the same file)."""
    return [l.strip() for l in (ROOT / 'shared/game_flags.txt').read_text().splitlines() if l.strip().startswith('-')]


PIC = [] if sys.platform == 'win32' else ['-fPIC']    # clang refuses -fPIC for the Windows target
# On Windows clang names C++ functions the way MSVC does; the tables name them the way every other host does (shared/upstream_linked.tsv),
# so upstream's sources and our definitions of its globals are built for the Itanium naming (same object format, same x64 code).
TARGET = ['--target=x86_64-pc-windows-itanium'] if sys.platform == 'win32' else []
# Our own definitions of the globals include C headers (string.h); that target does not read the Visual Studio command prompt's
# INCLUDE folders by itself and the Windows headers need Microsoft's language mode, so for that one file they are named.
OWN_TARGET = (TARGET + ['-fms-compatibility'] + ['-isystem' + d for d in os.environ.get('INCLUDE', '').split(';') if d]) if TARGET else []
GAME_FLAGS = ['-I' + str(ROOT / 'src/crt'), '-I' + str(UPD / 'shared/include'), '-include', str(ROOT / 'src/crt/armcc_compat.h'),
              '-Wno-everything', '-Werror=pointer-to-int-cast'] + PIC + game_flags()
BUF = 0x10000        # the bytes behind a pointer while the original's footprint is found; a gap as large follows each
MIN_CASES, EXTRA, CAP = 24, 16, 400


def rows():
    out = {}
    lines = (ROOT / TSV).read_text().splitlines()
    cols = None
    for line in lines:
        if line.startswith('#'):
            continue
        f = line.split('\t')
        if cols is None:
            cols = f
            continue
        r = dict(zip(cols, f))
        r['params'] = [] if r['params'] == '-' else r['params'].split(',')
        r['callees'] = [] if r['callees'] == '-' else [c.split('=', 1) for c in r['callees'].split(',')]
        r['globals'] = [] if r.get('globals', '-') == '-' else [g.split('=', 1) for g in r['globals'].split(',')]
        out[r['address']] = r
    return out


GROUP = 60
REPLACED = 'shared/replaced_by_ours.tsv'


def replaced():
    """The addresses our own code took over (tools/replaced_by_ours.py writes the list): upstream's copy is not run."""
    return {l.split('\t')[0] for l in (ROOT / REPLACED).read_text().splitlines() if re.match(r'[0-9A-F]{8}\t', l)}


def groups(all_rows):
    """Ledger test name -> its addresses: up to GROUP functions of one subsystem, in address order, less
    the ones our own code took over. The groups are cut before those are dropped, so that dropping one moves no other
    function to another test: only its own group changes. (REPLACED is therefore not among the tests' sources.)"""
    ours = replaced()
    by_sub = {}
    for a in sorted(all_rows):
        by_sub.setdefault(re.sub(r'\W', '_', all_rows[a]['subsystem']), []).append(a)
    out = {}
    for sub, addrs in sorted(by_sub.items()):
        for k in range(0, len(addrs), GROUP):
            out['upstream_%s_%d' % (sub, k // GROUP + 1)] = [a for a in addrs[k:k + GROUP] if a not in ours]
    return {name: addrs for name, addrs in out.items() if addrs}


def canonical(all_rows):
    """address -> the symbol its source's object exports: one per source, named for the source's first address."""
    first = {}
    for a in sorted(all_rows):
        first.setdefault(all_rows[a]['source'], a)
    return {a: 'albw_up_' + first[r['source']] for a, r in all_rows.items()}


def closure(addrs, all_rows):
    """The addresses and the ones they call, transitively."""
    out, todo = set(), list(addrs)
    while todo:
        a = todo.pop()
        if a in out:
            continue
        out.add(a)
        todo += [ca for ca, _ in all_rows[a]['callees']]
    return out


GLOBALS_SOURCES = ['src/game/globals/globals.h', 'src/game/globals/globals.cpp']
GLOBALS_TSV = 'shared/game_globals.tsv'


def globals_of(addrs, all_rows):
    """The 3DS addresses of the globals these functions and their callees use."""
    return sorted({ga for a in closure(addrs, all_rows) for ga, _ in all_rows[a]['globals']})


def sources_of(addrs, all_rows):
    srcs = {UP + '/' + all_rows[a]['source'] for a in closure(addrs, all_rows)}   # repository-relative: the ledger fingerprints them
    if globals_of(addrs, all_rows):
        srcs |= set(GLOBALS_SOURCES + [GLOBALS_TSV, 'tools/game_globals.py'])
    return sorted(srcs)


def global_spans():
    """3DS address -> the bytes the batch reaches from it (shared/game_globals.tsv)."""
    out = {}
    for line in (ROOT / GLOBALS_TSV).read_text().splitlines():
        f = line.split('\t')
        if re.match(r'[0-9A-F]{8}$', f[0]) and f[-1] == 'ok':
            out[f[0]] = int(f[1])
    return out


def globals_with_spans(addrs, all_rows):
    """(address, span) of each global these functions and their callees use: what a test draws and compares."""
    gl = globals_of(addrs, all_rows)
    spans = global_spans() if gl else {}
    return [(ga, spans[ga]) for ga in gl]


def our_global(ga):
    """The symbol of our definition of the global at 3DS address ga: albw::g_<address> (src/game/globals)."""
    return '_ZN4albw10g_%sE' % ga


def objcopy():
    for c in (os.environ.get('LLVM_OBJCOPY'), 'llvm-objcopy', '/opt/homebrew/opt/llvm/bin/llvm-objcopy', 'objcopy'):
        if c and subprocess.run(['sh', '-c', 'command -v "$0"', c], capture_output=True).returncode == 0:
            return c
    raise RuntimeError('no llvm-objcopy or objcopy (LLVM_OBJCOPY names one): the build renames symbols with it')


def includes():
    out = {}
    for line in (ROOT / 'shared/native_includes.tsv').read_text().splitlines():
        if line and not line.startswith('#'):
            f = line.split('\t')
            out[f[0]] = f[1:]
    return out


def mangle(name):
    return ('_' + name) if sys.platform == 'darwin' else name


def build(addrs, failed=None):
    """Compile and link the sources of these functions and their callees; returns (library, cli, symbol of each address).
    With a `failed` dict, sources that do not compile are put in it (source -> error) instead of stopping, and nothing is
    linked: (None, None, canon)."""
    all_rows = rows()
    canon = canonical(all_rows)
    srcs = sources_of(addrs, all_rows)
    upstream_srcs = [x[len(UP) + 1:] for x in srcs if x.startswith(UP + '/')]   # relative to upstream's tree, as the table names them
    inc = includes()
    h = hashlib.sha256(native.compiler_version().encode() + ' '.join(GAME_FLAGS).encode())
    for p in ME + srcs:
        h.update(p.encode() + (ROOT / p).read_bytes())
    out = native.build_dir() / 'upstream' / h.hexdigest()[:16]
    lib = out / ('libupstream.dylib' if sys.platform == 'darwin' else 'upstream.dll' if sys.platform == 'win32' else 'libupstream.so')
    cli = out / ('upstream_cli.exe' if sys.platform == 'win32' else 'upstream_cli')
    if lib.exists() and cli.exists():
        return lib, cli, canon
    out.mkdir(parents=True, exist_ok=True)
    by_source = {}
    for a, r in all_rows.items():
        by_source.setdefault(r['source'], r)
    def compile_one(s):
        r = by_source[s]
        cxx = s.endswith('.cpp') or 'extern "C"' in (UPD / s).read_text(errors='replace')
        lang = ['-x', 'c++', '-std=gnu++14'] if cxx else ['-x', 'c', '-std=gnu99']
        iq = sum((['-iquote', str(UPD / d)] for d in inc.get(s, [])), [])
        obj = out / (re.sub(r'[^\w.]', '_', s) + '.o')
        cc = native.compiler() if cxx else os.environ.get('CC', 'clang')
        cmd = [sys.executable, str(ROOT / 'tools/native_cc.py'), cc] + lang + TARGET + GAME_FLAGS + iq + ['-o', str(obj), '-c', str(UPD / s)]
        p = subprocess.run(cmd, capture_output=True, text=True)
        if p.returncode and failed is not None:
            failed[s] = ' '.join(l for l in (p.stderr or p.stdout).splitlines() if 'error:' in l).replace(str(UPD) + '/', '').replace(str(ROOT) + '/', '')[:300]
            return None
        if p.returncode:
            raise RuntimeError('%s did not compile:\n%s' % (s, (p.stderr or p.stdout)[-1500:]))
        # its own function global under its new name, every other definition local (helpers, constants: they collide)
        ren = ['--keep-global-symbol', mangle(r['symbol']), '--redefine-sym', '%s=%s' % (mangle(r['symbol']), mangle(canon[r['address']]))]
        for ca, cname in r['callees']:
            ren += ['--redefine-sym', '%s=%s' % (mangle(cname), mangle(canon[ca]))]
        for ga, gname in r['globals']:
            ren += ['--redefine-sym', '%s=%s' % (mangle(gname), mangle(our_global(ga)))]
        if sys.platform == 'win32':     # llvm-objcopy cannot do this to a COFF object
            redefine = {mangle(r['symbol']): mangle(canon[r['address']])}
            redefine.update({mangle(cname): mangle(canon[ca]) for ca, cname in r['callees']})
            redefine.update({mangle(gname): mangle(our_global(ga)) for ga, gname in r['globals']})
            coff_rename.rewrite(obj, {mangle(r['symbol'])}, redefine)
            return str(obj)
        p = subprocess.run([objcopy()] + ren + [str(obj)], capture_output=True, text=True)
        if p.returncode:
            raise RuntimeError('renaming in %s failed: %s' % (s, p.stderr[-500:]))
        return str(obj)

    import concurrent.futures
    with concurrent.futures.ThreadPoolExecutor(min(8, os.cpu_count() or 2)) as ex:
        objs = list(ex.map(compile_one, upstream_srcs))
    if failed is not None:
        return None, None, canon
    if len(upstream_srcs) < len(srcs):      # our definitions of the globals
        obj = out / 'globals.o'
        p = subprocess.run([native.compiler(), *OWN_TARGET, native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', *PIC, '-c',
                            str(ROOT / 'src/game/globals/globals.cpp'), '-o', str(obj)], capture_output=True, text=True)
        if p.returncode:
            raise RuntimeError('src/game/globals did not compile:\n' + p.stderr[-1500:])
        objs.append(str(obj))
    if sys.platform == 'win32':     # a DLL exports only what it is told to: the calls' symbols and the globals' (the program looks them up)
        names = sorted({canon[a] for a in closure(addrs, all_rows)} | {our_global(ga) for ga in globals_of(addrs, all_rows)})
        (out / 'upstream.def').write_text('EXPORTS\n' + ''.join('    %s\n' % n for n in names))
        nodefs = ['-Wl,/DEF:' + str(out / 'upstream.def')]      # an undefined symbol is an error by default
    else:
        nodefs = ['-Wl,-undefined,error'] if sys.platform == 'darwin' else ['-Wl,--no-undefined']
    p = subprocess.run([native.compiler(), '-shared', '-o', str(lib)] + objs + nodefs, capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError('the library did not link:\n' + p.stderr[-2000:])
    p = subprocess.run([native.compiler(), native.std_flag(), '-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-Wall',
                        str(ROOT / CLI), '-o', str(cli)] + ([] if sys.platform in ('darwin', 'win32') else ['-ldl']),
                       capture_output=True, text=True)
    if p.returncode:
        raise RuntimeError('upstream_cli did not build:\n' + p.stderr[-2000:])
    return lib, cli, canon


# --- cases ---

def extend(v, t):
    """A 32-bit register value of an integer argument or result of type t ('i8 signext', 'i16 zeroext', 'i32', 'i1 zeroext')."""
    w = {'i1': 1, 'i8': 8, 'i16': 16}.get(t.split()[0])
    v &= 0xFFFFFFFF
    if w is None:
        return v
    v &= (1 << w) - 1
    if 'signext' in t and v >> (w - 1):
        v |= 0xFFFFFFFF ^ ((1 << w) - 1)
    return v


def draw_int(rng, t):
    w = {'i1': 1, 'i8': 8, 'i16': 16}.get(t.split()[0], 32)
    edges = [0, 1, 2, 3, 0xFFFFFFFF, 0xFFFFFFFE, (1 << (w - 1)) - 1 if w > 1 else 1, 1 << (w - 1), (1 << w) - 1]
    k = rng.random()
    if k < 0.35:
        v = rng.choice(edges)
    elif k < 0.65:
        v = rng.randrange(-20, 64)
    elif k < 0.8:
        v = 1 << rng.randrange(w)
    else:
        v = rng.getrandbits(32)
    return extend(v, t)


def f32(x):
    return struct.unpack('<I', struct.pack('<f', x))[0]


def draw_float(rng):
    k = rng.random()
    if k < 0.3:
        return rng.choice(SPECIAL_F32)
    if k < 0.55:
        return f32(float(rng.randrange(-8, 9)))
    if k < 0.85:
        return f32(rng.uniform(-1000, 1000) * 10 ** rng.randrange(-6, 3))
    return rng.getrandbits(32)


def draw_buf(rng, consts):
    """BUF bytes: a 1 KiB pattern repeated (offsets past it see the same kinds of values)."""
    k = rng.random()
    if k < 0.1:
        return bytes(BUF)
    if k < 0.3:     # floats
        one = b''.join(struct.pack('<I', draw_float(rng)) for _ in range(256))
    elif k < 0.45:  # small words
        one = b''.join(struct.pack('<I', rng.randrange(-4, 16) & 0xFFFFFFFF) for _ in range(256))
    elif k < 0.6:   # the function's constants as words
        one = b''.join(struct.pack('<I', rng.choice(consts)) for _ in range(256))
    elif k < 0.8:   # the function's constants' low bytes and halves (byte and halfword fields compared with them)
        one = bytes(rng.choice(consts) >> (8 * rng.randrange(2) * (rng.random() < 0.2)) & 0xFF for _ in range(1024))
    else:
        one = rng.randbytes(1024)
    return one * (BUF // 1024)


def draw_case(rng, r, consts):
    ints, kinds, floats, bufs, ptr_regs = [], [], [], [], []
    for t in r['params']:
        k = t.split()[0]
        if k == 'float':
            floats.append(draw_float(rng))
        elif k == 'ptr':
            if rng.random() < 0.03:
                ints.append(0)          # null: kept only if the original does not touch it
            else:
                ptr_regs.append(len(ints))
                bufs.append(draw_buf(rng, consts))
                ints.append(None)
            kinds.append('P')
        else:
            ints.append(extend(rng.choice(consts), t) if rng.random() < 0.25 else draw_int(rng, t))
            kinds.append('I')
    return {'ints': ints, 'kinds': ''.join(kinds), 'floats': floats, 'bufs': bufs, 'ptr_regs': ptr_regs}


# --- the original ---

def _cond(cc, n, z, c, v):
    return [z, not z, c, not c, n, not n, v, not v, c and not z, (not c) or z, n == v, n != v, (not z) and n == v, z or n != v, True, False][cc]


_lits = {}
_code = []


def code_bin():
    """code.bin's bytes, read once per process (kept per function they grew a run by 6 MB a function)."""
    if not _code:
        _code.append(arm_original.code_bin_path().read_bytes())
    return _code[0]


def skip_words(addr, size):
    """Words inside the function that are not code it runs: literal pools (pc-relative loads), and padding after the last
    return (zero words and NOPs to the next function)."""
    if addr not in _lits:
        sys.path.insert(0, str(ROOT / 'tools'))
        import leaf_candidates
        from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
        md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
        md.detail = True
        code = code_bin()
        lits = {x for x in leaf_candidates.literal_words(md, code, addr, addr + size) if addr <= x < addr + size}
        end = addr + size
        while end > addr and (end - 4 in lits or struct.unpack_from('<I', code, end - 4 - 0x100000)[0] in (0, 0xE320F000, 0xE1A00000)):
            if end - 4 not in lits:
                lits.add(end - 4)
            end -= 4
        _lits[addr] = (lits, code)
    return _lits[addr]


def constants(addr, size, lits):
    """The numbers the original function works with (immediates and literal-pool words), with their neighbours: compares
    against them are what drawn inputs rarely hit."""
    from capstone import Cs, CS_ARCH_ARM, CS_MODE_ARM
    from capstone.arm import ARM_OP_IMM
    code = code_bin()
    md = Cs(CS_ARCH_ARM, CS_MODE_ARM)
    md.detail = True
    vals = {0, 1}
    for pc in range(addr, addr + size, 4):
        w = code[pc - 0x100000:pc - 0x100000 + 4]
        if pc in lits:
            vals.add(struct.unpack('<I', w)[0])
            continue
        for i in md.disasm(w, pc):
            for op in i.operands:
                if op.type == ARM_OP_IMM:
                    vals.add(op.imm & 0xFFFFFFFF)
    out = set()
    for v in vals:
        out |= {v, (v + 1) & 0xFFFFFFFF, (v - 1) & 0xFFFFFFFF, -v & 0xFFFFFFFF}
    return sorted(out)


class Coverage:
    def __init__(self, addr, size):
        self.addr, self.size = addr, size
        self.lits, self.code = skip_words(addr, size)
        self.seen = {}

    def hook(self, uc, pc, sz, user):
        from unicorn.arm_const import UC_ARM_REG_CPSR
        w = struct.unpack_from('<I', self.code, pc - 0x100000)[0]
        e = self.seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc < 14:
            cpsr = uc.reg_read(UC_ARM_REG_CPSR)
            e[1 if _cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1), bool(cpsr >> 28 & 1)) else 2] += 1

    def missing(self):
        out = []
        for pc in range(self.addr, self.addr + self.size, 4):
            if pc in self.lits:
                continue
            e = self.seen.get(pc)
            w = struct.unpack_from('<I', self.code, pc - 0x100000)[0]
            if not e:
                out.append('%08X never ran' % pc)
            elif (w >> 28) < 14:
                if not e[1]:
                    out.append('%08X condition never held' % pc)
                if not e[2]:
                    out.append('%08X condition never failed' % pc)
        return out


def draw_globals(rng, gl, consts):
    """Bytes for each global (address, span): half the time what the original's static constructors leave, else drawn."""
    start = started()
    out = {}
    for ga, n in gl:
        a = int(ga, 16)
        if rng.random() < 0.5:
            out[ga] = start[a - arm_original.DATA:a - arm_original.DATA + n]
        else:
            b = draw_buf(rng, consts)
            k = rng.randrange(0, 1024 - n) // 4 * 4 if n < 1024 else 0
            out[ga] = b[k:k + n]
    return out


def run_original(o, addr, cs, touched, ret='void'):
    """Runs one case; returns (result registers, buffers after, the footprint of each buffer, globals after) or None to drop
    the case."""
    o.reset_heap()
    gspans = []
    for ga, b in cs.get('globals', {}).items():
        o.write(int(ga, 16), b)
        gspans.append((int(ga, 16), len(b)))
    ints = list(cs['ints'])
    spans = []
    for k, reg in enumerate(cs['ptr_regs']):
        p = o.alloc(2 * BUF)        # the second half is a gap: a touch there is outside every buffer
        o.write(p, cs['bufs'][k])
        ints[reg] = p
        spans.append(p)
    ints = [x & 0xFFFFFFFF for x in ints] + [0] * (4 - len(ints))
    touched.clear()
    try:
        r0, r1, s0, _ = o.call(addr, ints[:4], cs['floats'], 200_000)
    except RuntimeError:
        return None
    foot = [0] * len(spans)
    for write, a, n in touched:
        hit = False
        for k, p in enumerate(spans):
            if p <= a and a + n <= p + BUF:
                foot[k] = max(foot[k], a + n - p)
                hit = True
        if hit or arm_original.STACK_TOP - arm_original.STACK_SIZE <= a < arm_original.STACK_TOP:
            continue
        if any(g <= a and a + n <= g + gn for g, gn in gspans):
            continue        # the globals it uses, by name
        if not write and arm_original.TEXT <= a < arm_original.DATA:
            continue        # the original's own code and read-only data (literal pools, constant tables), read only
        return None
    if ret.startswith('i1') and r0 > 1:
        return None         # a bool result other than 0 or 1: a byte drawn into a bool field, which the game never holds
    foot = [(f + 3) // 4 * 4 for f in foot]
    after = [o.read(p, foot[k]) for k, p in enumerate(spans)]
    gafter = {ga: o.read(int(ga, 16), len(b)) for ga, b in cs.get('globals', {}).items()}
    return {'r0': r0, 'r1': r1, 's0': s0}, after, foot, gafter


def show(cs, foot=None):
    """A case's arguments for a report: integers in hex, buffers by number."""
    args, k = [], 0
    for x, kind in zip(cs['ints'], cs['kinds']):
        if kind == 'P' and x is None:
            args.append('buffer%d' % k)
            k += 1
        else:
            args.append('%x' % (x or 0))
    return 'args %s floats %s' % (args, ['%08x' % x for x in cs['floats']])


_shared = []


def shared_original():
    """One Unicorn instance for every function a process tests (a new one each time is never freed: 4 GB in 12 groups), and
    its data and BSS as loaded, put back after each function, since a dropped case may have written there."""
    if not _shared:
        o = arm_original.original()
        o.uc.mem_write(arm_original.DATA, o.data_as_loaded)      # other tests of the process may have used the instance and left their writes
        o.uc.ctl_flush_tb()
        _shared.extend([o, o.data_as_loaded])
    return _shared[0]


_started = []


def started():
    """The data and BSS as the original's static constructors leave them (all 1,230, in order, in the shared Unicorn), then
    the memory put back as loaded."""
    if not _started:
        sys.path.insert(0, str(ROOT / 'tools'))
        import game_globals
        o = shared_original()
        _, _, stopped, after = game_globals.run_constructors(code_bin(), o)
        o.uc.mem_write(arm_original.DATA, _shared[1])
        o.uc.ctl_flush_tb()     # the code they ran stays translated, and a code hook added later would not see it run
        o.reset_heap()
        _started.append(after)
    return _started[0]


def is_nan(w):
    return (w & 0x7F800000) == 0x7F800000 and (w & 0x7FFFFF) != 0


def nan_input(cs, foot):
    """Whether a case gives the function a NaN: a float argument, a word of a buffer within what the original touched, or a
    word of a global."""
    if any(is_nan(x) for x in cs['floats']):
        return True
    for g in cs.get('globals', {}).values():
        if any(is_nan(struct.unpack_from('<I', g, j)[0]) for j in range(0, len(g) - 3, 4)):
            return True
    for k, b in enumerate(cs['bufs']):
        n = foot[k] if k < len(foot) else 0
        if any(is_nan(struct.unpack_from('<I', b, j)[0]) for j in range(0, n - 3, 4)):
            return True
    return False


class Outcome:
    """What one function's run found: cases, coverage missed, and differing cases with and without a NaN among the inputs."""
    def __init__(self):
        self.cases, self.miss, self.diff_nan, self.diff_other = 0, [], 0, 0

    def nan_only(self):
        return self.diff_nan and not self.diff_other


def test_function(c, addr_hex, r, cli, lib, symbol, log=None, nan_ok=False, outcome=None, globals_=()):
    """Draw, run and compare one function. Returns (cases, missing coverage); `outcome` (an Outcome) is filled in too.
    With nan_ok, a case that differs while a NaN is among its inputs is counted in the outcome, not failed: the outcome
    "differs on NaN only" (docs/upstream-linked.md), for functions whose float compares armcc's fast mode answered
    differently on a NaN, once that is accepted (#693). `globals_` are the (address, span) of the globals it and its callees
    use (globals_of, global_spans)."""
    out = outcome if outcome is not None else Outcome()
    if globals_:
        started()
    from unicorn import UC_HOOK_CODE, UC_HOOK_MEM_READ, UC_HOOK_MEM_WRITE
    o = shared_original()
    addr, size = int(addr_hex, 16), int(r['size'])
    cov = Coverage(addr, size)
    touched = []
    hc = o.uc.hook_add(UC_HOOK_CODE, cov.hook, None, addr, addr + size - 1)
    from unicorn import UC_MEM_WRITE
    hm = o.uc.hook_add(UC_HOOK_MEM_READ | UC_HOOK_MEM_WRITE, lambda uc, acc, a, n, v, u: touched.append((acc == UC_MEM_WRITE, a, n)))
    rng = random.Random(int(addr_hex, 16))
    consts = constants(addr, size, cov.lits)
    kept, dropped, extra = [], 0, None
    from unicorn import UC_PROT_ALL, UC_PROT_EXEC, UC_PROT_READ
    ro_end = arm_original.RODATA + arm_original.up(arm_original.RODATA_SIZE)
    o.uc.mem_protect(arm_original.TEXT, ro_end - arm_original.TEXT, UC_PROT_READ | UC_PROT_EXEC)   # a wild write stops the case
    try:
        for i in range(CAP * 3):
            cs = draw_case(rng, r, consts)
            if globals_:
                cs['globals'] = draw_globals(rng, globals_, consts)
            res = run_original(o, addr, cs, touched, r['ret'])
            if res is None:
                dropped += 1
                if dropped > CAP * 2:
                    break
                continue
            kept.append((cs, res))
            if len(kept) >= MIN_CASES and not cov.missing():
                extra = (extra or 0) + 1
                if extra > EXTRA:
                    break
            if len(kept) >= CAP:
                break
    finally:
        o.uc.hook_del(hc)
        o.uc.hook_del(hm)
        o.uc.mem_protect(arm_original.TEXT, ro_end - arm_original.TEXT, UC_PROT_ALL)   # as arm_original maps it
        o.uc.mem_write(arm_original.DATA, _shared[1])
    c.check(bool(kept), '%s: no case ran on the original (%d dropped)' % (addr_hex, dropped))
    if not kept:
        return 0, ['no case']
    lines = []
    for cs, (_, after, foot, _) in kept:
        ints = [0 if x is None else x for x in cs['ints']] + [0] * 4
        for k, reg in enumerate(cs['ptr_regs']):
            ints[reg] = 0x100 + k
        fl = list(cs['floats']) + [0] * 8
        bufs = [cs['bufs'][k][:foot[k]] for k in range(len(cs['bufs']))] + [b''] * 4
        gtok = ','.join('%s:%s' % (our_global(ga), b.hex()) for ga, b in sorted(cs.get('globals', {}).items())) or '-'
        order = ''.join('f' if q == 'float' else 'i' for q in r['params']) or '-'   # the declared order, for hosts that pass arguments by position
        lines.append('%s %s %s %s %s %s %s %s\n' % (symbol,
                                              'f' if r['ret'].startswith('float') else 'v' if r['ret'] == 'void' else 'i',
                                              cs['kinds'] or '-', ' '.join('%x' % (x & 0xFFFFFFFF) for x in ints[:4]),
                                              ' '.join('%x' % x for x in fl[:8]), ' '.join(b.hex() or '-' for b in bufs[:4]), gtok, order))
    p = subprocess.run([str(cli), str(lib)], input=''.join(lines), capture_output=True, text=True, timeout=600)
    c.check(p.returncode == 0, '%s: upstream_cli failed (%d) on the call after %d answered: %s %s' % (
        addr_hex, p.returncode, len(p.stdout.splitlines()), lines[min(len(p.stdout.splitlines()), len(lines) - 1)][:160],
        p.stderr[-300:]))
    got = [l.split() for l in p.stdout.splitlines()]
    c.check(len(got) == len(kept), '%s: ours answered %d of %d' % (addr_hex, len(got), len(kept)))
    ret = r['ret']
    for (cs, (want, after, foot, gafter)), g in zip(kept, got):
        why = ''
        if g == ['fault']:
            c.check(False, '%s %s: ours stopped on a memory fault; the original ran' % (addr_hex, show(cs)))
            continue
        if ret.startswith('float'):
            if not same_float(int(g[2], 16), want['s0']):
                why += ' s0 original %08x ours %s;' % (want['s0'], g[2])
        elif ret == 'i64':
            if (int(g[0], 16), int(g[1], 16)) != (want['r0'], want['r1']):
                why += ' r0:r1 original %08x:%08x ours %s:%s;' % (want['r0'], want['r1'], g[0], g[1])
        elif ret != 'void':
            if extend(int(g[0], 16), ret) != want['r0']:
                why += ' r0 original %08x ours %08x;' % (want['r0'], extend(int(g[0], 16), ret))
        for k, wb in enumerate(after):
            gb = bytes.fromhex(g[3 + k]) if g[3 + k] != '-' else b''
            if gb != wb:
                why += ' buffer %d original %s ours %s;' % (k, wb.hex(), gb.hex())
        gg = g[7].split(',') if len(g) > 7 and g[7] != '-' else []
        for (ga, wb), gh in zip(sorted(gafter.items()), gg + [''] * len(gafter)):
            if bytes.fromhex(gh) != wb:
                why += ' global %s original %s ours %s;' % (ga, wb.hex(), gh)
        if why and nan_input(cs, foot):
            out.diff_nan += 1
            if nan_ok:
                continue
        elif why:
            out.diff_other += 1
        c.check(not why, '%s %s:%s' % (addr_hex, show(cs), why))
    miss = cov.missing()
    if log is not None:
        log.append((addr_hex, len(kept), dropped, miss))
    out.cases, out.miss = len(kept), miss
    return len(kept), miss
