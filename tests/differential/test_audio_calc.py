"""The sound's part of the calc tree, once a frame, against the original in Unicorn after main (startup_run.py's operations,
with startup_soundprep.py's and startup_audioprep.py's): the AudioTask's calc (0x004A07E0) and the audio manager's
(0x0049E89C), the game's archive player's (0x00320F20) with its volume ramps' steps (0x00489AD8) and the library player's
update (0x0048ECF4), and the aux buses' (0x0048CBFC, 0x0048F1EC) with the effects waiting on one started (0x0048CA2C). The
library's calls are hooked and answered the same on both sides. The sound system's own work at the start of the frame
(0x004E9A08) and at its end (0x0025BF64) runs for real on both sides (test_sound_frame.py and test_sound_end.py have their
cases)."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'objects'))
import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_audio_calc.py']
PLAYER = 'sfput player 1'   # the music's sound player, which the sound's frame gives its volume
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x004A07E0, 0x18), (0x0049E89C, 0x90), (0x00320F20, 0x6C), (0x00489AD8, 0x60), (0x0048ECF4, 0x50),
             (0x004E9A30, 56), (0x0025BF64, 0x2C), (0x0048CBFC, 0x108), (0x0048F1EC, 0x1C), (0x0048CA2C, 0xEC)]
OPEN = 'popen 3 1 6000001 7 1 1 0 0'
REFUSE = 'popen 3 1 6000001 7 0 0 0 0'
FX = ['pprep 100000']   # both effects made, each running on the bus of its number
AOPEN = 'aopen 1 1 1 100 80 200 300 40 180 1'
BIG = 'aprep 100000 1'

OPS = [
    # the volume ramps: to a value in 3 frames, in 1, there at once, to a NaN, over most of the frame count's range
    [OPEN, 'pprep 100000', PLAYER, 'pcalc 1', 'pset 0 3f000000 3', 'pset 1 40490fdb 1', 'pcalc 1', 'pfree 0 0 1', 'pcalc 1', 'pcalc 1',
     'pcalc 1', 'pcalc 1', 'pset 2 7fc00001 2', 'pset 1 0 ffffffff', 'pcalc 1', 'pcalc 1', 'pfree 0 0 80', 'pcalc 1', 'pnod 2', 'pset 2 3e800000 2', 'pcalc 1'],
    ['popen 0 1 6000001 7 1 0 0 0', 'pprep 100000', PLAYER, 'pfree 0 0 1', 'pcalc 1'],   # no players: no ramps
    [OPEN, 'aset p 168 1', 'pprep 100000', PLAYER, 'pfree 0 0 1', 'pcalc 1'],   # the update under the player's lock
    # what the sound system's own work leaves: a sound started, the music's volume, the 3D engine's word from the view
    [OPEN, 'pprep 100000', PLAYER, 'sfput root 3f000000', 'sfview 2 3f000000', 'spool 1 10 55 1', 'sfact 0 1', 'sfwait 0',
     'pfree 0 0 1', 'pcalc 1', 'sfrun 0', 'pcalc 1', 'sfrun 0'],
    # and at its end, the music there too: a machine playing and one waiting its turn, an entry's stop, the ring's own start
    [OPEN, 'pprep 100000', PLAYER, 'smove 0 0', 'sm3h 0 10', 'smove 1 1', 'sm3h 1 11', 'smove 2 3', 'sm3h 2 12', 'spool 1 10 0 0', 'sebyte 0 108 1',
     'szput stop 0 2 7', 'spool 0 0 0 0', 'szput ring 68 2', 'szput aim 3f000000 2', 'pfree 0 0 1', 'pcalc 1', 'szrun 0', 'pcalc 1', 'szrun 0', 'pcalc 1',
     'szrun 0'],
    # the aux buses with nothing to do, free and not
    [OPEN, 'pprep 100000', 'pcalc 0', 'pfree 1 1 0', 'pcalc 0'],
    # effects being taken off: kept while the bus is not free, then their buffers given back, both on one bus
    [OPEN] + FX + ['pput 0 0 2', 'pput 1 1 2', 'pcalc 0', 'pfree 0 1 0', 'pcalc 0', 'pfree 1 0 0', 'pcalc 0'],
    [OPEN] + FX + ['pput 0 1 2', 'pput 1 1 2', 'pfree 0 1 0', 'pcalc 0'],
    # effects waiting: started once the bus is free and takes effects, one and both; one behind one being taken off
    [OPEN] + FX + ['pput 0 0 0', 'pput 1 0 0', 'pcalc 0', 'pbusy 0 2', 'pfree 1 1 0', 'pcalc 0', 'pbusy 0 0', 'pcalc 0'],
    [OPEN] + FX + ['pput 0 1 2', 'pput 1 1 0', 'pcalc 0', 'pfree 1 1 0', 'pcalc 0'],
    [REFUSE] + FX + ['pput 0 0 0', 'pput 1 0 0', 'pfree 1 1 0', 'pcalc 0'],   # nw::snd refuses both
    # no room for the new buffer: in no list after
    [OPEN, 'pprep 1200', 'pfx 1 6 6 100000', 'pbusy 1 2', 'pappend 1 1 1000', 'pbusy 1 0', 'pfree 1 1 0', 'pcalc 0'],
    # the task: no manager; the game's parts; the sound system running; the buses free
    ['atick 0 0 0', AOPEN, BIG, PLAYER, 'atick 0 0 0', 'atick 1 0 0', 'atick 0 1 1', 'atick 1 1 0', 'aset m 38 0', 'atick 1 1 1'],
    [AOPEN, 'aset l c 0', BIG, 'atick 1 1 1', 'atick 0 1 1'],   # the plain archive player
    [AOPEN, 'aset b 10 0', BIG, 'atick 0 1 1'],   # no buses
    [AOPEN, BIG, 'aset b 18 0', 'atick 0 1 1'],
    [AOPEN, 'aset b 10 3', BIG, 'atick 0 1 0'],   # a third bus: asked as bus A
    [AOPEN, 'aset b 10 1000', 'aprep 20000 1', 'atick 0 1 1'],   # no room for every bus
    [AOPEN, 'aprep 100000 0', 'atick 1 1 1'],   # no list object: its own parts, no members
    [AOPEN, 'aprep 1a0 0', 'atick 0 0 0'], [AOPEN, 'aprep 100 0', 'atick 1 0 0'],   # no room for its parts
]

# Where a case must stop, by its place in OPS (no room for every bus); the others run to their end.
STOPS = {17: 'fault@48cc28'}


@test('startup_audio_calc', sources=startup_run.SOURCES + ME)
def audio_calc(c):
    startup_run.run(c, 'startup_audio_calc', [(NORMAL, o, STOPS.get(i)) for i, o in enumerate(OPS)], functions=FUNCTIONS)
