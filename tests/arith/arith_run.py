"""The shared part of tests/differential/test_arith_helpers.py: builds tests/arith/arith_lib.cpp (the helpers of
src/crt/arm_arith.h) with the flags upstream's sources get, loads it, and runs instruction stubs on the original side."""
import ctypes
import hashlib
import subprocess
import sys

import native

ROOT = native.ROOT
SRC = ['tests/arith/arith_run.py', 'tests/arith/arith_lib.cpp', 'src/crt/arm_arith.h', 'src/crt/arm_float.h',
       'shared/game_flags.txt']
FLAGS = [l.strip() for l in (ROOT / 'shared/game_flags.txt').read_text().splitlines() if l.strip().startswith('-')] + \
    ([] if sys.platform == 'win32' else ['-fPIC']) + [native.std_flag(), '-Wall', '-Werror']   # the flags upstream's sources get, so the helpers compute as they will there
_lib = []


def lib():
    if _lib:
        return _lib[0]
    h = hashlib.sha256((native.compiler_version() + ' '.join(FLAGS)).encode())
    for p in SRC:
        h.update((ROOT / p).read_bytes())
    out = native.build_dir() / 'arith' / h.hexdigest()[:16]
    so = out / ('libarith.dylib' if sys.platform == 'darwin' else 'libarith.so')
    if not so.exists():
        out.mkdir(parents=True, exist_ok=True)
        r = subprocess.run([native.compiler(), '-shared', *FLAGS, str(ROOT / 'tests/arith/arith_lib.cpp'), '-o', str(so)],
                           capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('arith_lib did not build:\n' + r.stderr[-2000:])
    L = ctypes.CDLL(str(so))
    u32, i = ctypes.c_uint32, ctypes.c_int
    for name, args, res in (('arith_shift', [i, u32, u32], u32), ('arith_narrow', [i, u32], u32),
                            ('arith_fcmp', [i, u32, u32], i), ('arith_bits_cmp', [i, u32, u32], i),
                            ('arith_recip', [u32], u32), ('arith_mul_recip', [u32, u32], u32),
                            ('arith_fcmp_flags', [i, u32, u32], i), ('arith_vfp_mac', [i, u32, u32, u32], u32)):
        getattr(L, name).argtypes = args
        getattr(L, name).restype = res
    _lib.append(L)
    return L
