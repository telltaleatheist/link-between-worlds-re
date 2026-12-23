"""The light singleton (0x0016B550 and its constructor 0x0016C9B0; src/game/common/object_0070bb18.cpp,
docs/render-task.md "The light singleton"), its buffers' set-up (0x003F9B70, 0x003FA02C, 0x003FA4EC; light_buffers.cpp)
and the table's commands (0x003FA6B0), with the state-command writers they call (state_commands.cpp), and its two
lights (0x0026FCE8, set up by 0x0026F2F4; light_ctrl.cpp, "The two lights"): the singleton made in the render task's
heap after the asset singleton, its two lights cut ('rlcut', so the constructor runs past them to its end) or made; a
light made again from a light set changed in place ('rlname', 'rlbyte', 'rlword', 'rlredo'); the fade alone
('rlblend'); the set-up run alone on other parameters; the table's commands for chosen entries. Every byte written of
the singleton, its blocks and the globals is compared (tests/objects/startup_render.py), against the original in
Unicorn after main and the run.
"""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import struct  # noqa: E402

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
             (0x003FC2D0, 40), (0x003E6760, 12),
             # the lights (ALBW-270)
             (0x0026FCE8, 960), (0x00270DFC, 60), (0x0026F2F4, 484), (0x00270C14, 240), (0x00270B6C, 140),
             (0x002FF488, 56), (0x003FD1EC, 376), (0x0026F78C, 144), (0x002FF068, 1056),
             # the state handlers (ALBW-290)
             (0x0026F4D8, 20), (0x0026F788, 4), (0x0026F8D0, 4)]

# Not reached, each for the reason given (docs/render-task.md, "The light singleton" and "The two lights"):
ONE_THREAD = 'the guard\'s acquire (0x00100174) always succeeds with one thread at it'
OWN_PLACE = 'an array\'s or element\'s place is 0 only with no block, where the original faults first'
TEXT = 'the constructor\'s texts after its code ("LightHeap", "cmn_eflight.bch", "World/Environment/LightSet")'
INDEX = 'the lights\' loop runs for 0 and 1 only, inside the bounds check of its two places (+0xF9C)'
COUNT = 'the views are one more than a 16-bit number, never none'
LENGTH = ('the fixed commands are as long every time (only a byte\'s value changes), never needing the padding; a row\'s '
          'list is an even number of words (4 or 6 an entry), so it is padded by 2 words or not at all')
STATES = 'a light has five states: its tables\' and names\' loops run a fixed count'
TWICE = ('a bound checked twice: the unsigned check after a signed one that already held, or a word read again '
         'after a check that it is not 0')
SAME_TEXT = ('not asked for: a light\'s name word would have to point at the code\'s own text (ours reads only names '
             'within the file\'s parts)')
OWN_TEXT = ('one of the two texts compared is a literal of the code (the effects\' names, the table at 0x0070BA58), so the '
            'compare ends long before 0x40000')
SIXTEEN = 'the effects\' loop runs for 0 to 15, inside the bounds check of their sixteen places (+0x30)'
FIRST = ('the first list is never empty past 0x0026F45C (an empty one faults there), the file always has lights, '
         'and its 14 copies fit the 16 places; the second list holds the one copy the set-up just put in it')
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
         _runs(0x00562468, 0x00562478) + _runs(0x00561E90, 0x00561EA0) +                    # FIXED
         _runs(0x00270058, 0x002700A4) +                                                   # TEXT (the states' names)
         [(0x0026FE08, 'held'), (0x0026FE14, 'held'), (0x0026FE2C, 'held'), (0x0026FE64, 'held')] +   # STATES
         [(0x0026F360, 'failed'), (0x0026F364, 'held'), (0x0026F370, 'failed'), (0x003FD264, 'held'),
          (0x003FD310, 'held')] +                                                          # TWICE
         [(0x0026F3BC, 'held')] +                                                          # SAME_TEXT
         [(0x0026F3EC, 'failed')] +                                                        # OWN_TEXT
         [(0x0026F408, 'failed'), (0x0026F424, 'failed')] +                                # SIXTEEN
         [(0x0026F484, 'failed'), (0x0026F48C, 'held'), (0x0026F490, 'failed'), (0x00270C40, 'failed'),
          (0x00270C44, 'held'), (0x00270CA0, 'held'), (0x00270BA8, 'held'), (0x0026F7B4, 'failed'),
          (0x0026F7B8, 'failed'), (0x0026F7BC, 'held'), (0x0026F7D4, 'failed'), (0x0026F7D8, 'failed'),
          (0x0026F7DC, 'held'), (0x0026F7EC, 'failed'), (0x0026F7F4, 'failed'), (0x0026F7F8, 'held')])   # FIRST


def light(kind, colors, direction=(0.0, 0.0, -1.0), words=(0, 0, 0), extra=0x11):
    """A light's 0x6C bytes for 'rlblend': its kind (+0x28), its twelve color bytes in their four places (+0x30, +0x34,
    +0x38, +0x3C, each with its fourth byte `extra`), its direction (+0x40) and +0x4C, +0x54 and +0x58 as bits."""
    b = bytearray(0x6C)
    b[0x28] = kind
    for k in range(4):
        b[0x30 + 4 * k:0x34 + 4 * k] = bytes(colors[3 * k:3 * k + 3]) + bytes([extra])
    b[0x40:0x4C] = struct.pack('<3f', *direction)
    struct.pack_into('<I', b, 0x4C, words[0])
    struct.pack_into('<I', b, 0x54, words[1])
    struct.pack_into('<I', b, 0x58, words[2])
    return b.hex()


def blend(take, t, dst, src):
    return 'rlblend %x %x %s %s' % (take, t if isinstance(t, int) else struct.unpack('<I', struct.pack('<f', t))[0],
                                    dst, src)


COLORS = [0, 1, 0x7F, 0x80, 0xFE, 0xFF, 0x10, 0x20, 0x30, 0xC0, 0xD0, 0xE0]
NAN, NEG_ZERO, TINY = 0x7FC00000, 0x80000000, 0x00000001   # t as bits: a NaN, -0, a denormal (flushed)


def buf(views=2, lights=0x33, envs=4, extra=0, commands=0, blend=0, table=1, flag=0):
    return 'rlbuf %x %x %x %x %x %x %x %x' % (views, lights, envs, extra, commands, blend, table, flag)


CASES = [
    # the singleton to its end with its lights cut, then asked for again (made once)
    (BASE + ['rlcut', 'rlight', 'rlight'], None),
    # the singleton as the prepare makes it, its two lights made and set up from the light set
    (BASE + ['rlight'], None),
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
    # FIX (A): a table whose current pair is past its block: ours stops at the pair's first read, the original reads on
    (BASE + [buf(0, 0, 0, 0), 'rltab 40'], 'ours@3fa6d0'),
    # the first light with too little room for: its lists and tables; the exit table; the names; its first copy; the
    # copy in its second list
    (BASE + ['rfill 172a0', 'rlight'], 'fault@26fde4'),
    (BASE + ['rfill 173d0', 'rlight'], 'fault@26fe20'),
    (BASE + ['rfill 17420', 'rlight'], 'fault@10bee4'),
    (BASE + ['rfill 174f0', 'rlight'], 'fault@270cc0'),
    (BASE + ['rfill 17be0', 'rlight'], 'fault@270bcc'),
    # a light set up again from a changed light set: three lights' names not matched (the first byte, the last, one
    # of the two "rodfire"s), so their effects take the first light
    (BASE + ['rlight', 'rlname 1 0 78', 'rlname 2 9 0', 'rlname 6 3 0', 'rlredo'], None),
    # the LUT entries looked up again: both from the same names; a table not found; a sampler not found; no sampler;
    # no table; a kind 0xB light; a light without bit 3 (not copied); the second entry already set; its sampler unset;
    # its table not found; its sampler not found
    (BASE + ['rlight', 'rlword 0 4c 50', 'rlword 0 64 5c', 'rlword 0 68 60', 'rlword 1 4c 50', 'rlword 1 5c 60',
             'rlword 2 4c 50', 'rlword 2 60 5c', 'rlword 3 4c 50', 'rlword 3 60 50', 'rlword 4 4c 50',
             'rlword 4 5c 50', 'rlbyte 5 28 b', 'rlbyte 7 28 2', 'rlword 6 50 4c', 'rlword 8 64 5c',
             'rlword 9 64 60', 'rlword 9 68 60', 'rlword a 64 5c', 'rlword a 68 5c', 'rlredo'], None),
    # no light with bit 3: an empty first list, read through null for the effects' words
    (BASE + ['rlight'] + ['rlbyte %x 28 2' % i for i in range(14)] + ['rlredo'], 'fault@26f45c'),
    # the first light of kind 9, then 0xB: its copy in the second list and the Sleep state's fade by kind
    (BASE + ['rlight', 'rlbyte 0 28 9', 'rlbyte 1 28 9', 'rlredo'], None),
    (BASE + ['rlight', 'rlbyte 0 28 b', 'rlbyte 1 28 b', 'rlredo'], None),
    # the state handlers ported in ALBW-290: executeSleep sets +0x71 at frame counts up to 1, signed (0, 1, 2, -1, the
    # largest positive and negative), and keeps it when set; enterLoop and enterFadeOut do nothing
    (BASE + ['rlight', 'rlstate 0 0 0 0', 'rlstate 0 0 1 0', 'rlstate 0 0 2 0', 'rlstate 0 0 ffffffff 0',
             'rlstate 0 0 7fffffff 0', 'rlstate 0 0 80000000 0', 'rlstate 1 0 2 1', 'rlstate 0 1 5 0',
             'rlstate 1 2 0 0'], None),
    # the fade alone (0x002FF068): every kind it tells apart, taken or moved, t past both ends, NaN, -0 and a denormal;
    # a direction of no length
    (BASE + [blend(1, 1.0, light(0xA, COLORS), light(0xA, COLORS[::-1], (1.0, 2.0, 3.0), (5, 0x40800000, 0x3F800000))),
             blend(0, 0.5, light(0xA, COLORS, words=(1, 0x3F800000, 0x40000000)),
                   light(0xA, COLORS, words=(2, 0x40400000, 0xBF800000))),
             blend(0, 0.25, light(0xB, COLORS, (0.0, 1.0, 0.0), (1, 0x3F800000, 0x40000000)),
                   light(0xB, COLORS, (1.0, 0.0, 0.0), (2, 0x40400000, 0xBF800000))),
             blend(1, 0.75, light(9, COLORS, (0.0, 0.0, 2.0)), light(9, COLORS, (3.0, 4.0, 0.0))),
             blend(1, 2.0, light(9, COLORS), light(9, COLORS, (0.0, 0.0, -1.0))),
             blend(0, -1.0, light(0, COLORS), light(0, COLORS)),
             blend(0, NAN, light(0xC, COLORS), light(0xC, COLORS)),
             blend(0, NEG_ZERO, light(8, COLORS), light(8, COLORS)),
             blend(0, TINY, light(0xB, COLORS, words=(1, 0x3F800000, 0x40000000)),
                   light(0xB, COLORS, words=(2, 0x40400000, 0xBF800000))),
             blend(1, 0.5, light(9, COLORS, (1.0, 0.0, 0.0)), light(9, COLORS, (-1.0, 0.0, 0.0))),
             blend(0, -1.0, light(0, [0xFF] * 12), light(0, COLORS)),
             blend(0, 2.0, light(0, [0x81] * 12), light(0, COLORS))], None),
]


@test('startup_lights', sources=startup_run.SOURCES + ME)
def lights(c):
    startup_run.run(c, 'startup_lights', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
