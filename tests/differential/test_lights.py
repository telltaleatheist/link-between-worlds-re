"""The light singleton (0x0016B550 and its constructor 0x0016C9B0; src/game/common/object_0070bb18.cpp,
docs/render-task.md "The light singleton"), its buffers' set-up (0x003F9B70, 0x003FA02C, 0x003FA4EC; light_buffers.cpp)
and the table's commands (0x003FA6B0), with the state-command writers they call (state_commands.cpp): the singleton
made in the render task's heap after the asset singleton, its two lights cut ('rlcut', so the constructor runs past
them to its end), or not (both sides stop at the first, 0x0026FCE8); the set-up run alone on other parameters; the
table's commands for chosen entries. Every byte written of the singleton, its blocks and the globals is compared
(tests/objects/startup_render.py, 'rlight', 'rlbuf', 'rltab'), against the original in Unicorn after main and the run.
"""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_lights.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
# the start-up's region record, the render manager with its default files, the render singleton and the asset singleton,
# as the render task's prepare makes them before the light singleton
BASE = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rdef',
        'rcfg 40', 'rsing 0', 'rasset']

FUNCTIONS = [(0x0016B550, 104), (0x0016C9B0, 1264), (0x003F9B70, 1212), (0x003FA02C, 132), (0x003FA4EC, 396),
             (0x003FA6B0, 508), (0x003E2134, 128), (0x003CBCDC, 256), (0x003CBC74, 104), (0x003CD350, 56),
             (0x003CBC1C, 88), (0x00563918, 324), (0x00561F74, 124), (0x00561FF0, 112), (0x00562530, 400),
             (0x00562430, 88), (0x00561E28, 140), (0x00234AA4, 132), (0x003FA688, 40), (0x003FA678, 16),
             (0x003FC2D0, 40), (0x003E6760, 12)]

# Not reached, each for the reason given (docs/render-task.md, "The light singleton"):
ONE_THREAD = 'the guard\'s acquire (0x00100174) always succeeds with one thread at it'
OWN_PLACE = 'an array\'s or element\'s place is 0 only with no block, where the original faults first'
TEXT = 'the constructor\'s texts after its code ("LightHeap", "cmn_eflight.bch", "World/Environment/LightSet")'
INDEX = 'the lights\' loop runs for 0 and 1 only, inside the bounds check of its two places (+0xF9C)'
COUNT = 'the views are one more than a 16-bit number, never none'
LENGTH = ('the fixed commands are as long every time (only a byte\'s value changes), never needing the padding; a row\'s '
          'list is an even number of words (4 or 6 an entry), so it is padded by 2 words or not at all')
FIXED = ('0x003F9B70 gives these writers the state block 0x003CBB00 makes, its blend byte its own, and always asks for '
         'the head and never for the write mask\'s part (only 0x003CBF44, ALBW-271, may differ)')


def _runs(first, last):
    return [(a, 'run') for a in range(first, last + 4, 4)]


WAIVE = ([(0x0016C9F8, 'held'), (0x003E2154, 'held')] +                                     # ONE_THREAD
         [(0x0016CAB8, 'held'), (0x003F9C70, 'held'), (0x003F9D08, 'held'), (0x003F9DA4, 'held'),
          (0x003F9DEC, 'held'), (0x003FA5D0, 'held'), (0x003FA648, 'failed'), (0x003FA64C, 'failed')] +   # OWN_PLACE
         [(a, 'run') for a in tuple(range(0x0016CDAC, 0x0016CDC8, 4)) + tuple(range(0x0016CDD0, 0x0016CDEC, 4))] +  # TEXT
         [(0x0016CD70, 'failed'), (0x0016CD74, 'held'), (0x0016CDF4, 'failed'), (0x0016CDF8, 'held')] +   # INDEX
         [(0x003F9C50, 'failed'), (0x003F9C5C, 'held')] +                                   # COUNT
         [(0x003F9FA8, 'failed')] + _runs(0x003F9FAC, 0x003F9FE4) +
         [(a, 'held') for a in (0x003FA800, 0x003FA80C, 0x003FA814, 0x003FA824, 0x003FA844, 0x003FA850, 0x003FA858,
                                0x003FA868)] +                                              # LENGTH
         [(0x003CD354, 'held'), (0x003CBC24, 'held'), (0x00561F80, 'failed'), (0x00561FC8, 'failed'),
          (0x00561FCC, 'failed'), (0x00561FFC, 'failed'), (0x00562030, 'failed'), (0x00562034, 'failed'),
          (0x00562540, 'failed'), (0x00562680, 'failed'), (0x00562684, 'failed'), (0x00562444, 'held'),
          (0x00562448, 'failed'), (0x00562460, 'failed'), (0x00562464, 'failed'), (0x00561E44, 'held'),
          (0x00561E88, 'failed'), (0x00561E8C, 'failed')] +
         _runs(0x00561F84, 0x00561FB8) + _runs(0x00561FD0, 0x00561FE4) + _runs(0x00562000, 0x00562028) +
         _runs(0x00562038, 0x00562048) + _runs(0x00562544, 0x00562678) + _runs(0x00562688, 0x00562698) +
         _runs(0x00562468, 0x00562478) + _runs(0x00561E90, 0x00561EA0))                     # FIXED


def buf(views=2, lights=0x33, envs=4, extra=0, commands=0, blend=0, table=1, flag=0):
    return 'rlbuf %x %x %x %x %x %x %x %x' % (views, lights, envs, extra, commands, blend, table, flag)


CASES = [
    # the singleton to its end with its lights cut, then asked for again (made once)
    (BASE + ['rlcut', 'rlight', 'rlight'], None),
    # the singleton as the prepare makes it: both stop at its first light
    (BASE + ['rlight'], 'notported@26fce8'),
    # the set-up alone: the singleton's parameters; every part and the commands; no table; nothing but one view
    (BASE + [buf()], None),
    (BASE + [buf(1, 3, 2, 0x13, 1, 0, 1, 1), buf(0, 1, 1, 0, 1, 1, 1, 0)], None),
    (BASE + [buf(0, 2, 0, 0, 0, 0, 0, 0), buf(0, 0, 0, 0, 0, 0, 0, 0)], None),
    # the table's commands: none set; entries with and without their second pair of words, in rows 0 and 2, on
    # each pair
    (BASE + [buf(0, 3, 0, 5), 'rltab 0'], None),
    (BASE + [buf(0, 3, 0, 5), 'rlent 0 0 11 22 44443333 55 66 77 88 1 0', 'rlent 0 7 aa bb ccccdddd e f 10 11 1 1',
             'rlent 2 3 1 2 30004 5 6 7 8 1 1', 'rlent 2 4 1 2 3 4 5 6 7 0 1', 'rltab 0', 'rltab 1'], None),
    # a row of one entry without its second pair (padded), then one with it (padded the other way); no rows at all
    (BASE + [buf(0, 2, 0, 0), 'rlent 0 1 1 2 3 4 5 6 7 1 0', 'rlent 1 5 1 2 3 4 5 6 7 1 1', 'rltab 0',
             buf(0, 0, 0, 0), 'rltab 1'], None),
    # the singleton made again over a cleared instance (the identity's guard already taken)
    (BASE + ['rlcut', 'rlight', 'rlight 1'], None),
    # no room: for the singleton; for its buffers' block; for its first light; for its items (lights cut)
    (BASE + ['rfill 0', 'rlight'], None),
    (BASE + ['rfill 1000', 'rlight'], 'fault@3f9bd0'),
    (BASE + ['rfill 17220', 'rlight'], 'fault@26f300'),
    (BASE + ['rfill 17220', 'rlcut', 'rlight'], None),
    # no room for the set-up's block: with a table (from 0x003F9BD0, or in 0x003FA4EC with no lists); without one
    (BASE + ['rfill 80', buf()], 'fault@3f9bd0'),
    (BASE + ['rfill 80', buf(0, 0, 0, 0)], 'fault@3fa518'),
    (BASE + ['rfill 80', buf(1, 0, 0, 0, 0, 0, 0)], 'fault@3f9c74'),
    (BASE + ['rfill 80', buf(0, 1, 0, 0, 0, 0, 0)], 'fault@3f9d0c'),
    (BASE + ['rfill 80', buf(0, 0, 1, 0, 0, 0, 0)], 'fault@3f9da8'),
    (BASE + ['rfill 80', buf(0, 0, 0, 0, 1, 0, 0)], 'fault@3f9df0'),
]


@test('startup_lights', sources=startup_run.SOURCES + ME)
def lights(c):
    startup_run.run(c, 'startup_lights', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
