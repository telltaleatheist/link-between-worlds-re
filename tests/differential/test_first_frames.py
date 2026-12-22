"""The original's own first frames in Unicorn, past the port's stops (tests/objects/startup_frames.py). It shows what the
harness gives the game's frame: the 3D slider's page (0x1FF81000), read by the three camera functions 0x003E27CC,
0x003E23F4 and 0x00564688, and the wait for the screens' refresh (0x0060188C), in which the other threads run. Ours is not
run here: its frame stops at the render task's calc (startup_main_loop)."""
import struct

import startup_frames
import startup_run
import test_main_loop
from check import test

ME = ['tests/differential/test_first_frames.py', 'tests/differential/test_main_loop.py',
      'tests/objects/startup_frames.py']
# The slider and the byte that turns it off, one pair a frame, and the slider the cameras must use then.
SLIDERS = [(0.0, 0, 0.0), (0.7, 0, 0.7), (1.0, 0, 1.0), (0.7, 1, 0.0), (0.7, 0xFF, 0.0), (1.0, 0x80, 0.0), (0.25, 0, 0.25)]


def bits(f):
    return struct.unpack('<I', struct.pack('<f', f))[0]


@test('startup_first_frames', sources=startup_run.SOURCES + ME)
def first_frames(c):
    ops = next(o for o in test_main_loop.OPS if o[-1] == 'door' and 'rfac' not in o)
    orig = startup_frames.original()
    try:
        orig.fresh(test_main_loop.NORMAL)
        run = startup_frames.Frames(orig, len(SLIDERS), lambda n: orig.slider(bits(SLIDERS[n - 1][0]), SLIDERS[n - 1][1]))
        run.initialize()
        for op in ['main'] + ops[:-1]:
            orig.op(op)
        try:
            run.run()
        except startup_run.Fault as e:
            c.check(False, 'the frames stopped in calc %d: %s' % (len(run.starts), e))
        c.check(run.done, '%d calcs ran, not %d' % (len(run.starts), len(SLIDERS)))
        for n, (slider, off, used) in enumerate(SLIDERS[:len(run.reads)], 1):
            got = run.reads[n - 1]
            c.check({at for at, _ in got} == set(startup_frames.READS),
                    'calc %d: the slider was read at %s only' % (n, sorted('%x' % at for at, _ in got)))
            for at, value in got:
                c.check(value == bits(used), 'calc %d, slider %g and byte %x: %x holds %x, not %x'
                        % (n, slider, off, at, value, bits(used)))
        first = run.starts[0][0] if run.starts else (0, 0)
        for n, (counts, now) in enumerate(run.starts):
            c.check(counts == (first[0] + n, first[1] + n), 'calc %d: the refreshes counted are %s' % (n + 1, counts))
            if n:
                c.check(now - run.starts[n - 1][1] >= startup_run.VBLANK_NS,
                        'calc %d came %d ns after the one before' % (n + 1, now - run.starts[n - 1][1]))
        c.check(any(run.waits), 'no other thread ran in any of the %d waits for the refresh' % len(run.waits))
    finally:
        orig.close()
