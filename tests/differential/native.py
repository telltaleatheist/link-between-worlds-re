"""The native side: the repo's own sources for the example functions, built for the host and loaded with ctypes.

Each source is compiled on its own (clang, -O2, -fwrapv, floating-point contraction off so a multiply and an add
round as two steps, as the 3DS's VFP does), then linked with tests/native/harness.cpp into one shared library in
the build folder (ALBW_TEST_BUILD, default <repo>/build/difftests). It is rebuilt when a source, a header the
compiler listed, or the harness changed.
"""
import ctypes
import hashlib
import os
import shutil
import subprocess
import tempfile
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools'))
import upstream_root  # noqa: E402
import cxx_standard  # noqa: E402

UP = Path(upstream_root.rel_to_repo()).as_posix()   # upstream's tree relative to the repository (extern/albw-decomp-ai)

# (source, extra compiler flags): the functions the tests call (tests/native/harness.cpp names them).
SOURCES = [
    (UP + '/src/work8/lead/matched_1020/003E2298.cpp', []),
    (UP + '/src/work8/lead/matched_1020/00103CBC.c',
     ['-x', 'c', '-Df=albw_f_00103CBC', '-include', str(ROOT / 'tests/native/arm_intrinsics.h'),
      '-Wno-pointer-to-int-cast']),
]
HARNESS = 'tests/native/harness.cpp'
BLOCKS = [('tests/native/block_count.c', ['-x', 'c'])]   # a library of its own: what runs the original needs nothing else built
COMMON = ['-O2', '-fwrapv', '-ffp-contract=off', '-fno-fast-math', '-w', '-I' + str(ROOT / 'src' / 'crt')]
if sys.platform != 'win32':
    COMMON.append('-fPIC')    # clang refuses -fPIC for the Windows target, where every object is position independent already


def build_dir():
    return Path(os.environ.get('ALBW_TEST_BUILD') or ROOT / 'build' / 'difftests')


def compiler():
    return os.environ.get('CXX', 'clang++')


def std_flag():
    """The C++ standard every test build uses: CMakeLists.txt's (tools/cxx_standard.py)."""
    return '-std=c++%d' % cxx_standard.of_repo(ROOT)


def game_sources():
    """Every .cpp under src/game, repo-relative and sorted: what the builds of the whole game code compile."""
    return [p.relative_to(ROOT).as_posix() for p in sorted((ROOT / 'src' / 'game').rglob('*.cpp'))]


def compiler_version():
    r = subprocess.run([compiler(), '--version'], capture_output=True, text=True)
    return r.stdout.splitlines()[0] if r.stdout else ''


def lib_name(base='albwnative'):
    return base + '.dll' if sys.platform == 'win32' else 'lib%s.dylib' % base if sys.platform == 'darwin' else 'lib%s.so' % base


def stamp_of(inputs, sources):
    h = hashlib.sha256(compiler_version().encode())
    for p in inputs:
        h.update(Path(p).read_bytes())
    for flags in [s[1] for s in sources]:
        h.update(' '.join(flags).encode())
    return h.hexdigest()


def build(base='albwnative', sources=None, headers=('tests/native/arm_intrinsics.h', 'src/crt/arm_float.h')):
    """Build the shared library `base` from `sources` (a source and its flags each; the harness and the functions the tests
    call when not given) if they or `headers` changed; returns its path."""
    sources = sources or SOURCES + [(HARNESS, [])]
    out = build_dir()
    out.mkdir(parents=True, exist_ok=True)
    lib = out / lib_name(base)
    stamp = out / (base + '.stamp')
    want = stamp_of([ROOT / s for s, _ in sources] + [ROOT / h for h in headers], sources)
    if lib.is_file() and stamp.is_file() and stamp.read_text() == want:
        return lib
    # Tests run side by side and each may find the stamp out of date: build in a private folder and move the results into place whole, so no
    # test loads a library another is still writing.
    work = Path(tempfile.mkdtemp(prefix='build-', dir=out))
    try:
        objs = []
        for (src, flags) in sources:
            obj = work / (Path(src).stem + '.o')
            cmd = [compiler(), '-c', *COMMON, *flags, str(ROOT / src), '-o', str(obj)]
            r = subprocess.run(cmd, capture_output=True, text=True)
            if r.returncode:
                raise SystemExit('native.py: %s failed:\n%s' % (' '.join(cmd), r.stderr))
            objs.append(str(obj))
        built = work / lib.name
        r = subprocess.run([compiler(), '-shared', '-o', str(built), *objs], capture_output=True, text=True)
        if r.returncode:
            raise SystemExit('native.py: link failed:\n' + r.stderr)
        (work / 'stamp').write_text(want)
        os.replace(built, lib)
        os.replace(work / 'stamp', stamp)
    finally:
        shutil.rmtree(work, ignore_errors=True)
    return lib


def block_counter():
    """The library that limits a run of the original (arm_original.Emulator)."""
    return build('albwblocks', BLOCKS, ())


_lib = None


def load():
    global _lib
    if _lib is None:
        _lib = ctypes.CDLL(str(build()))
        f32p = ctypes.POINTER(ctypes.c_float)
        _lib.albw_t_cross.argtypes = [f32p, f32p, f32p]
        _lib.albw_t_cross_canon.argtypes = [f32p, f32p, f32p]
        _lib.albw_t_conv.argtypes = [ctypes.c_int, ctypes.c_uint64]
        _lib.albw_t_conv.restype = ctypes.c_uint64
        _lib.albw_t_fmul.argtypes = [ctypes.c_uint32, ctypes.c_uint32]
        _lib.albw_t_fmul.restype = ctypes.c_uint32
        _lib.albw_t_dmul.argtypes = [ctypes.c_uint64, ctypes.c_uint64]
        _lib.albw_t_dmul.restype = ctypes.c_uint64
        _lib.albw_t_plain.argtypes = [ctypes.c_int, ctypes.c_uint64]
        _lib.albw_t_plain.restype = ctypes.c_uint64
        _lib.albw_t_round60.argtypes = [ctypes.c_float]
        _lib.albw_t_round60.restype = ctypes.c_int
        _lib.albw_t_strlen.argtypes = [ctypes.c_void_p]
        _lib.albw_t_strlen.restype = ctypes.c_int
    return _lib
