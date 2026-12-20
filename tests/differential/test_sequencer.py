"""The note-by-note sound player (src/platform/audio: ctr_bank, ctr_seq, sequencer): the instrument bank reader, the sequence reader and the
sequencer with its tick clock, commands, voices and envelopes. Not a differential test: nothing here runs the original. Every bank and
sequence in tests/audio/sequencer_tests.cpp is made up by its builders from the layouts in docs/sequencer.md, and every expected number
was worked out by hand from the rules there (the game's tick clock, envelope, random generator and command set, each with its address in
the game's code), never from the code under test. No game bytes. Built into one program under the address and undefined-behavior
sanitizers and run headless; no audio device is opened."""
import os
import subprocess
import sys

import native
from check import test

ROOT = native.ROOT
MODULE = ['src/platform/audio/ctr_bank.h', 'src/platform/audio/ctr_bank.cpp', 'src/platform/audio/ctr_seq.h', 'src/platform/audio/ctr_seq.cpp',
          'src/platform/audio/sequencer.h', 'src/platform/audio/sequencer.cpp', 'src/platform/audio/seq_math.h', 'src/platform/audio/seq_math.cpp', 'src/crt/arm_float.h', 'src/crt/arm_arith.h',
          'src/crt/game_sine.h', 'tests/audio/sequencer_tests.cpp', 'tests/native/quiet_faults.h']
_exe = []


# A sanitizer finding ends the program with the quiet-fault code and its report on stderr, never abort(): on macOS abort_on_error is on by default,
# and an abort writes a crash report and can show a dialog (docs/native-objects.md, "Stops and their exit codes").
SANITIZER_OPTIONS = 'abort_on_error=0:exitcode=93'


def _sanitizers():
    """ASan and UBSan, or UBSan alone on a host where ASan cannot start (the Raspberry Pi 5's kernel has a 39-bit address
    space and clang's ASan runtime asks for memory above it): found by building and running an empty program with ASan."""
    if sys.platform == 'win32':
        return []
    d = native.build_dir()
    d.mkdir(parents=True, exist_ok=True)
    src, exe = d / 'asan_probe.cpp', d / 'asan_probe'
    src.write_text('int main() { return 0; }\n')
    built = subprocess.run([native.compiler(), '-fsanitize=address', str(src), '-o', str(exe)], capture_output=True)
    works = built.returncode == 0 and subprocess.run([str(exe)], capture_output=True).returncode == 0
    return ['-fsanitize=' + ('address,undefined' if works else 'undefined'), '-fno-sanitize-recover=undefined']


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('sequencer_tests.exe' if sys.platform == 'win32' else 'sequencer_tests')
        sanitize = _sanitizers()
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-ffp-contract=off', '-I' + str(ROOT), '-I' + str(ROOT / 'src/platform/audio')] + sanitize + \
              [str(ROOT / s) for s in MODULE if s.endswith('.cpp')] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('sequencer_tests did not build:\n' + r.stderr[-1500:])
        _exe.append(path)
    return _exe[0]


def run(c, name):
    env = dict(os.environ, SDL_VIDEO_DRIVER='dummy', SDL_AUDIO_DRIVER='dummy',
               ASAN_OPTIONS=SANITIZER_OPTIONS, UBSAN_OPTIONS=SANITIZER_OPTIONS)
    r = subprocess.run([str(exe()), name], capture_output=True, text=True, env=env, cwd=str(native.build_dir()), timeout=300)
    failed = [l for l in r.stdout.splitlines() if l.startswith('FAILED')]
    done = [l for l in r.stdout.splitlines() if l.startswith('sequencer_tests:')]
    c.check(bool(done), 'the program did not finish (exit %s): %s' % (r.returncode, (r.stderr or r.stdout)[-300:]))
    for l in failed:
        c.check(False, l)
    if done:
        c.total += int(done[0].split()[1]) - 1
    return r


def _t(name):
    @test('sequencer_' + name, sources=MODULE)
    def _run(c, name=name):
        run(c, name)
    return _run


for _n in ['bank_regions', 'bank_refusals', 'seq_file', 'random', 'tick_timing', 'envelope', 'notes_and_waits', 'program_bank_regions', 'flow',
           'variables', 'varlen', 'sweeps_and_params', 'envelope_in_notes', 'tie_and_mono', 'modulation', 'hostile_sequences', 'wave_tables', 'sends_and_filters']:
    _t(_n)
