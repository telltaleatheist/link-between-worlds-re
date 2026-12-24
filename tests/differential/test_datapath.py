"""No build machine's path inside our programs (tools/check_binary_paths.py) and the data-file finder (src/platform/fs/data_files, tests/fs/data_files_tests.cpp).

Not a differential test: nothing here runs the original. `datapath_binary_clean` builds the viewer program the way the viewer tests do (plus its main) and
scans it for the source folder, the build folder and the home folder; the finder's tests run in made-up folders."""
import subprocess
import sys

import native
from check import test
import test_viewer

ROOT = native.ROOT
sys.path.insert(0, str(ROOT / 'tools'))
import check_binary_paths  # noqa: E402

FINDER = ['src/platform/fs/data_files.h', 'src/platform/fs/data_files.cpp', 'tests/fs/data_files_tests.cpp', 'tests/native/quiet_faults.h']
# what the scan's build compiles: the viewer's library (the game's start-up sources among them) and its main
SCAN = ['tools/check_binary_paths.py', 'src/apps/viewer/main.cpp'] + test_viewer.MODULE + test_viewer._GAME_READ


def _build(out_name, sources, extra):
    out = native.build_dir()
    out.mkdir(parents=True, exist_ok=True)
    path = out / out_name
    flags = subprocess.run(['pkg-config', '--cflags', '--libs', 'sdl3'], capture_output=True, text=True, check=True).stdout.split()
    cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall'] + extra + sources + flags + ['-o', str(path)]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode:
        raise RuntimeError(out_name + ' did not build:\n' + r.stderr[-1500:])
    return path


@test('datapath_finder', sources=FINDER)
def _finder(c):
    exe = _build('data_files_tests', [str(ROOT / s) for s in FINDER if s.endswith('.cpp')], ['-I' + str(ROOT)])
    r = subprocess.run([str(exe)], capture_output=True, text=True, cwd=str(native.build_dir()), timeout=60)
    done = [l for l in r.stdout.splitlines() if l.startswith('data_files_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s)' % r.returncode)
    for l in r.stdout.splitlines():
        if l.startswith('FAILED'):
            c.check(False, l)
    if done:
        c.total += int(done[0].split()[3]) - 1


@test('datapath_binary_clean', sources=SCAN)
def _clean(c):
    incs = test_viewer.KIT_FLAGS + ['-I' + str(ROOT), '-I' + str(ROOT / 'src')] + ['-I' + str(ROOT / d) for d in test_viewer._DIRS if d.startswith('src/')]
    srcs = [str(ROOT / s) for s in test_viewer._SOURCES if s.startswith('src/') or s.startswith('extern/') or s == 'tests/fs/kit_names.cpp'] + [str(ROOT / 'src/apps/viewer/main.cpp')]
    exe = _build('viewer_program', srcs, incs)
    hits = check_binary_paths.scan(exe, [native.build_dir()])
    for p, at in hits:
        c.check(False, 'the viewer program holds the path %s (offset %d)' % (p, at))
    c.check(not hits, 'no build-machine path in the viewer program')
