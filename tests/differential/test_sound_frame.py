"""The sound system's own work at the start of each sound frame (0x004E9A08; docs/sound.md, "The start of the sound's
frame") against the original in Unicorn, after main (tests/objects/startup_sound_frame.py)."""
import random
import struct

import startup_run

from check import test
from test_startup import NORMAL

ME = ['tests/differential/test_sound_frame.py', 'tests/differential/test_startup.py']
TREE = [(0x0057E558, 424), (0x0048F288, 168)]
FUNCTIONS = TREE + [
    (0x004E9A08, 0x20), (0x004E9A30, 56), (0x00407F04, 132), (0x00407F88, 24), (0x0025AF44, 0x24C), (0x00556D48, 48), (0x0049F5A8, 84), (0x001DFE4C, 40),
    (0x001DFB30, 796), (0x001E0040, 60), (0x001DFFA8, 28), (0x001DF984, 96), (0x001DF9E4, 44), (0x00429AA4, 192),
    (0x003221DC, 152), (0x003222C4, 244), (0x00321900, 292), (0x00321D9C, 0x3A4), (0x00321A24, 888), (0x00257128, 8),
    (0x00257130, 56), (0x00588F14, 12), (0x004EA174, 4), (0x002568B4, 8), (0x002568BC, 288), (0x0019A23C, 12),
    (0x00199F6C, 12), (0x00199F78, 12), (0x005697B8, 36), (0x00588354, 68), (0x0054D254, 16), (0x00489A8C, 72),
    (0x0048BCD8, 8), (0x0048BCE0, 20), (0x001DFEB4, 24)]
# 0x00407F04: a ramp's count is read again after the ramp's step (0x00489AD8), which writes nothing outside the ramp and what
# its delegate tells, and these ramps have none. 0x001DFB30: +0x108 is set to 1 at its start and read again, and +0x110 is
# read again where it was just found 0. 0x001DFD74: the handle was just found attached (0x0057D86C), so it holds a sound.
# 0x00321D9C: the list is walked a second time only when the first walk found two sounds or more in it.
DEAD = [(0x00407F54, 'failed'), (0x00407F58, 'held'), (0x00407F5C, 'failed'), (0x001DFC2C, 'failed'),
        (0x001DFC30, 'run'), (0x001DFC34, 'run'), (0x001DFC38, 'run'), (0x001DFC3C, 'run'), (0x001DFC48, 'held'),
        (0x001DFD74, 'failed'), (0x00321EF8, 'held')]


def b(v):
    return '%x' % struct.unpack('<I', struct.pack('<f', v))[0]


NAN, NONE = '7fc00000', 'ffffffff'
# After main, with the library's answers made up and the sound system's actors set up
SOUND = ['popen 3 1 5 0 0 0 0 0', 'aopen 1 1 1 100 80 200 300 40 180 1', 'aprep 100000 1', 'sactors', 'ssnd 0 0 1',
         'sinfo 4000005 0 0']
ROOM = ['slink 2 3f800000', 'slink14 1', 'smap1 2', 'sm1st 1']


def sounds(n, m109='0', start=0):
    """Entries `start` on, each with a sound of the id 10 more, playing for some frames."""
    out = []
    for i in range(start, start + n):
        out += ['spool 1 %x 0 %s' % (0x10 + i, m109), 'sfact %x 1' % i]
        if m109 == '0':
            out += ['sebyte %x 108 1' % i, 'sfent %x fc 5' % i, 'sebyte %x 10e 1' % i]
    return out


def snd(i, volume, pan=0.25, span=-0.5, send=0.125, m14=0.0625, now=1.0):
    return 'sfsnd %x %s' % (i, ' '.join(v if isinstance(v, str) else b(v) for v in (volume, pan, span, send, m14, now)))


def group(i, kind, n, first=0, item='100', label='5'):
    return ['sfgrp %x 18 %x' % (i, kind), 'sfgrp %x 24 %s' % (i, item), 'sfgrp %x 28 %s' % (i, label)] + \
        ['sfjoin %x %x' % (first + k, i) for k in range(n)]


# The start info, whole, and every value given to the sound once it plays
INFO = ['sfent {0} 34 7', 'sfent {0} 38 81', 'sfent {0} 3c 11 12 13 14 15 16 17 18 19 1a 1b 1c', 'sfent {0} 70 1d', 'sfent {0} 71 1e',
        'sfent {0} 78 1f', 'sfent {0} e0 55']
GIVEN = ['sfent {0} 100 3f400000', 'sfent {0} 118 3fc00000 3e000000 3e100000 3e200000 3e300000 3e400000 3e500000 3f900000',
         'sfent {0} e8 0 4 0']


def of(ops, i):
    return [o.format('%x' % i) for o in ops]


def start_cases():
    new = ['spool 1 10 55 1', 'sfact 0 1']
    C = []
    for info in ([], of(INFO, 0)):
        C.append(new + info + of(GIVEN, 0) + ['sfwait 0', 'sfrun 2'])
    # prepared before: let go, its volume multiplied in; its handle empty, or its start refused
    prepared = new + of(GIVEN, 0) + ['sebyte 0 110 1', snd(0, 0.5, now=0.7)]
    C += [prepared + ['sfwait 0', 'sfrun 2'], prepared + ['sogone 0', 'sfcall start 0'],
          new + of(GIVEN, 0) + ['ssnd 3 0 1', 'sfcall start 0', 'ssnd 0 0 1', 'sfcall start 0'],
          ['spool 1 10 55 0', 'sfact 0 1', 'sfent 0 fc 7', 'sfcall start 0'], ['spool 1 10 55 1', 'sfcall start 0', 'sfcall start 0']]
    C += [new + ['sfent 0 100 ' + v, 'sfcall start 0'] for v in (NAN, '80000000', '7f800000')]
    # what keeps it from starting: +0x10A, +0xF0, +0xE8
    C += [new + ['sebyte 0 10a 1', 'sfcall ready 0', 'sebyte 0 10a 0', 'sfent 0 f0 1', 'sfcall ready 0', 'sfent 0 f0 0', 'sfent 0 e8 2',
                 'sfcall ready 0', 'sfent 0 e8 0', 'sfcall ready 0']]
    C += [new + ['spool 1 11 56 1', 'sfact 1 1', 'spool 1 12 57 1', 'sfact 2 1', 'sebyte 1 10a 1', 'sfwait 0', 'sfwait 1', 'sfwait 2', 'sfrun 1']]
    C += [new + ['sfcall in 0 3', 'sfcall in 0 ffffff', 'sfent 0 e8 1', 'sfcall in 0 0', 'sfent 0 e8 0', 'sfcall in 0 1000000', 'sfcall in 0 3'],
          new + ['sfcall in 0 80000000']]
    for v in ('3f000000', NAN, '80000000'):
        C.append(new + ['sfcall scale 0 ' + v, 'sfcall volume 0 ' + v, 'sebyte 0 108 1', 'sfcall scale 0 ' + v, 'sfcall volume 0 ' + v,
                        'sogone 0', 'sfcall volume 0 ' + v])
    C += [new + ['sfcall span 0 3e800000 5', 'sebyte 0 108 1', 'sfcall span 0 3f000000 5', 'sfcall span 0 3f800000 0',
                 'sfcall span 0 3e800000 ffffffff', 'sogone 0', 'sfcall span 0 3f000000 0', 'sfcall span 0 3f000000 5']]
    F = [(new + ['sfnull handle 0', 'sfcall start 0'], '4090a0'), (new + ['sebyte 0 110 1', 'sfnull handle 0', 'sfcall start 0'], '1dfb80'),
         (new + ['sebyte 0 108 1', 'sfnull handle 0', 'sfcall volume 0 3f800000'], '48bd2c')]
    F += [(new + ['sfput eramps 0 %x' % n, 'sfcall start 0'], '10c7f8') for n in range(5)]
    C += [new + of(GIVEN, 0) + ['sfput empty 1', 'sfcall start 0'],
          new + of(GIVEN, 0) + ['sfput plain 1', 'sfcall start 0']]
    F += [(new + ['sebyte 0 108 1', 'sfput eramps 0 1', 'sfcall span 0 3f800000 0'], '10c7f8')]
    return C, F


def ramp_cases():
    new = ['spool 1 10 55 1']
    C = [['sframp 0 0 %s' % v, 'sfcall aim 0 %s %s' % (to, by)] for v, to, by in (
        ('3f800000', '3f800000', '3d4ccccd'), ('3f800000', '3f000000', '3d4ccccd'), ('3f000000', '3f800000', '3d4ccccd'),
        (NAN, '3f800000', '3d4ccccd'), ('0', '80000000', '3d4ccccd'), ('3f800000', NAN, '3d4ccccd'), ('0', '3f800000', '0'),
        ('4f000000', '0', '3d4ccccd'), ('0', '3f800000', 'bd4ccccd'))]
    return C, []


def tree_cases():
    rng = random.Random(363)
    pick = lambda: rng.choice(['3f800000', '3f000000', '0', '80000000', 'bf800000', '40000000', NAN, '7f7fffff', 'ff7fffff', '7f800000',
                               '%x' % rng.getrandbits(32)])
    C = []
    for mode in (0, 1, 2, 3, 4, NONE):
        for _ in range(14):
            n = rng.randrange(1, 7)
            nodes = []
            for i in range(n):
                p = NONE if i == 0 else '%x' % rng.randrange(i)
                nodes.append('%s %x %s' % (pick(), rng.choice([0, 1, 2, 2, 3]), p))
            # a parent marked 1 with a child marked 2 asks each other without end: not a tree the game makes
            kinds = [int(x.split()[1], 16) for x in nodes]
            for i, x in enumerate(nodes):
                p = x.split()[2]
                if p != NONE and kinds[int(p, 16)] == 1 and kinds[i] == 2:
                    kinds[i] = 3
                    v = x.split()
                    nodes[i] = '%s 3 %s' % (v[0], p)
            C.append(['sftree %s %s' % (mode, ' '.join(nodes))])
    # a parent below or above every float, through its own parent's NaN; two children, the greater first
    C += [['sftree 3 7fc00000 1 ffffffff ff800000 1 0 3f800000 0 1'], ['sftree 2 7fc00000 1 ffffffff 7f800000 1 0 3f800000 0 1']]
    C += [['sftree %x 0 0 ffffffff 3f800000 2 0 3f000000 2 0 3f400000 2 0' % m] for m in range(5)]
    return C, []


def music_cases():
    C = [['sfrun 3'], ['sfput root 3f000000', 'sfrun 1'], ['sfput root ' + NAN, 'sfrun 1'], ['snode 3e800000', 'sfrun 2'],
         ['sfput tramp 0 3f000000', 'sfput tramp 1 3f000000', 'sfput tramp 2 3f400000', 'sfput tramp 3 3fc00000', 'sfrun 2'],
         ['sfput tramp 1 bf000000', 'sfrun 1'], ['sfput tramp 3 ' + NAN, 'sfrun 1'], ['sfview 2 3f000000', 'sfrun 2'],
         ['ssys 82 1', 'sfrun 1'], ['spool 1 10 0 0', 'sfput node 0 0 0', 'sfput node 1 0 1', 'sfrun 3'],
         ['spool 1 10 0 0', 'sogone 0', 'sfput node 0 0 0', 'sfput node 1 0 1', 'sfrun 3'],
         ['sfput waiting 1', 'sfrun 1']]
    F = [(['sfput ramps %x' % n, 'sfrun 1'], '407f40') for n in range(4)]
    F += [(['sfnull player0', 'sfrun 1'], '407f98'), (['sfnull machine2', 'sfrun 1'], '48f290'), (['sfnull machine1', 'sfrun 1'], '25af50'),
          (['sfnull list44', 'sfrun 1'], '49f5b0'), (['sfnull pool48', 'sfrun 1'], '429aac'), (['sfnull part34', 'sfrun 1'], '257128'),
          (['sfnull engine', 'sfrun 1'], '489ad8'), (['sfview 1', 'sfrun 1'], '25715c'), (['sfnull list34', 'sfrun 1'], '49f5fc')]
    F += [(['spool 1 10 0 0', 'sfput node 0 0 %x' % r, 'sfnull handle 0', 'sfrun 1'], at) for r, at in enumerate(('48bce0', '1dfeb8'))]
    return C, F


def room_cases():
    C, F = [], []
    for n in ('0', '3', '4', '5', '6', '7', 'ffff'):
        C.append(ROOM + ['sfroom 3f %s 2 0' % n, 'sfrun 3', 'sfroom 3f %s 3 1' % n, 'sfrun 2', 'sfroom ffff', 'sfrun 2', 'sfroom ffffffff', 'sfrun 1'])
    C += [ROOM + ['sfroom 3f 4 ffff ffff', 'sfrun 2', 'sfroom 3e 5 0 0', 'sfrun 2', 'sfroom 3f 6 0 0', 'sfrun 2', 'sfroom 3e 4 1 1', 'sfrun 2',
                  'sm1st 0', 'sfrun 2']]
    C += [ROOM + ['sm1st 2', 'sfroom 3f 4 0 0', 'sm1w 44 4', 'sm1w 48 4', 'sfrun 1']]
    C += [ROOM + ['sfput ' + x, 'sfroom 3f 4 0 0', 'sfrun 2'] for x in ('logger 1', 'virtual 1')]
    # number 4 in the kinds 7 and 25 while Link's +0x14 has the +0x44 of 0x0070B728
    for kind in ('7', '25', '6'):
        for save, meet in (('1', 0), ('1', 1), ('1', 2), ('0', 0)):
            C.append(['ssave ' + save, 'sscene ' + kind] + ROOM + ['sfmeet %x' % meet, 'sfroom 3f 4 0 0', 'sfrun 2'])
    C += [['sscene 7'] + ROOM + ['slink 0 0', 'sfroom 3f 4 0 0', 'sfrun 2']]
    F += [(['sscene 7', 'ssave 1'] + ROOM + ['sfnull link14', 'sfroom 3f 4 0 0', 'sfrun 1'], '556d54'),
          (['sscene 7'] + ROOM + ['ssave ffffffff', 'sfroom 3f 4 0 0', 'sfrun 1'], '556d58'),
          (ROOM + ['sfroom 3f 4 0 0', 'sfnull map', 'sfrun 1'], '581c5c')]
    return C, F


def group_cases():
    C, F = [], []
    # bit 4: quieter together, over the frames; one sound, and a sum just past 1.0
    for vols in ((1.0, 1.0, 1.0), (0.5, 0.25), (1.0, 0.001), (3.0,), (NAN, 1.0), (-1.0, -2.0), ('7f800000', 1.0)):
        n = len(vols)
        C.append(sounds(n) + group(0, 4, n) + [snd(i, v) for i, v in enumerate(vols)] + ['sfrun 5', snd(0, 0.5), 'sfrun 4'])
    C += [sounds(3) + group(0, 4, 3) + [snd(i, 1.0) for i in range(3)] + ['sfent 1 fc 0', 'sogone 2', 'sebyte 0 10a 1', 'sfrun 2'],
          sounds(2) + group(0, 5, 2) + ['sfcall share 0', 'sfgrp 0 18 0', 'sfcall share 0', 'sfcall one 1', 'sfcall share 1'],
          sounds(2) + group(0, 4, 2) + [snd(0, 1.0), snd(1, 1.0), 'sebyte 1 108 0', 'sogone 1', 'sfcall share 0'],
          ['sfput groups 1', 'sfrun 1'], ['sfput sounds 1 1', 'sfgrp 1 18 1', 'sfcall step 1'],
          ['sfgrp 1 18 c', 'sfcall share 1', 'sfcall step 1', 'sfcall waiting 1']]
    # bits 1 and 2: each new one quieter, and later; the entries' states mixed
    for kind in (1, 2, 3, 7, 0):
        for old, new in ((0, 1), (0, 5), (2, 3), (4, 2)):
            C.append(sounds(old) + sounds(new, '1', old) + group(0, kind, old + new) +
                     ['sfent %x 100 3f800000' % i for i in range(old, old + new)] + ['sfrun 4'])
    mixed = sounds(6) + sounds(2, '1', 6)
    for kind in (1, 2, 3):
        C += [mixed + group(0, kind, 8) + ['sfent 0 fc 0', 'sfent 1 fc 1', 'sfent 2 fc 2', 'sfgrp 0 2c 3', 'sfrun 2'],
              mixed + group(0, kind, 8) + ['sfent 1 fc 1', 'sfgrp 0 2c 2', 'sebyte 6 10a 1', 'sfrun 2'],
              mixed + group(0, kind, 8) + ['sfgrp 0 2c ffff', 'sfent 6 f0 5', 'sebyte 6 10e 1', 'sfrun 3'],
              sounds(3, '1') + group(0, kind, 3) + ['sebyte 0 10e 1', 'sfent 0 f0 7', 'sebyte 1 10e 1', 'sfent 1 f0 2', 'sfrun 3'],
              sounds(3, '1') + group(0, kind, 3) + ['sebyte 0 10e 1', 'sfent 0 f0 fffffffe', 'sfrun 1'],
              sounds(3, '1') + group(0, kind, 3) + ['sebyte 0 10e 1', 'sfent 0 f0 7ffffff0', 'sebyte 1 10e 1', 'sfent 1 f0 3', 'sfrun 1']]
    C += [sounds(3) + group(0, 1, 3) + ['sfent %x fc %x' % (i, v) for i, v in enumerate(fc)] + ['sfcall waiting 0']
          for fc in ((0, 1, 5), (1, 0, 1), (1, 1, 2), (2, 1, 3))]
    C += [sounds(2) + group(0, 1, 2) + ['sogone 0', 'sfcall waiting 0']]
    C += [sounds(3) + group(0, 1, 3) + ['sogone 0', 'sogone 2', 'sfrun 2', 'sogone 1', 'sfrun 2'],   # emptied: given back
          sounds(1) + group(1, 0, 1) + ['sfgrp 1 2c 5', 'sfgrp 1 2e 6', 'sfgrp 1 a8 1', 'sframp 1 3 3f000000', 'sogone 0', 'sfrun 1', 'sfrun 1', 'sfrun 1'],
          ['sfcall reset 2'], sounds(4) + group(0, 1, 2) + group(1, 4, 2, 2) + [snd(2, 1.0), snd(3, 1.0), 'sogone 0', 'sogone 1', 'sfrun 3']]
    C += [['sinfo 4000002 0 0', 'sfview 0 0', 'sehold 0 5', 'sehold 0 6', 'sfrun 2']]   # +0x48's third list emptied
    F += [(sounds(1) + group(0, 4, 1) + ['sfnull handle 0', 'sfcall share 0'], '1e0080')]
    return C, F


def one_cases():
    """Bit 8, several started together as one item; bit 0x10, one item for them all."""
    C, F = [], []
    names = ['slab SE_X', 'sinfo3 5', 'sfinfo 3f000000 2 3']
    at3 = lambda n: sounds(n, '1') + group(0, 8, n)
    ITEM, BIND = 'sid SE_X_3 200', 'sid SE_X_BIND 201'
    for have in ([ITEM], [BIND], [ITEM, BIND], ['sid SE_X_3 ffffffff', 'sid SE_X_BIND ffffffff'], ['sid SE_X_3 ffffffff', BIND]):
        for item in ('100', NONE):
            C.append(names + have + at3(3) + ['sfgrp 0 24 ' + item, 'sfrun 3'])
    C += [names + [ITEM] + at3(3) + ['sfgrp 0 18 9', 'sebyte 1 10e 1', 'sfrun 2'], names + [ITEM] + at3(1) + ['sfrun 1'],
          names + ['sid SE_X_2 200'] + sounds(1) + sounds(2, '1', 1) + group(0, 0xB, 3) + ['sfrun 3'],
          names + [ITEM] + at3(3) + ['sring 1', 'sfrun 2'],
          ['slab ' + 'L' * 63, 'sinfo3 5', 'popen 3 1 6 0 0 0 0 0'][:2] + at3(2) + ['sfrun 1']]
    # with owners: the ambient sums, near and far, with a view and without
    own = ['sfput heard 1', 'sworld 0', 'sactor 1 ka 0 0 7', 'sactor 1 kb 0 0 8', 'soget 0', 'soget 1']
    for info3 in ('ffffffff', '0', '1', '5', 'd', 'ffffffff'[:7] + 'e'):
        for view in ('0 0', '2 40000000'):
            C.append(own + names + ['sinfo3 ' + info3, ITEM, 'sfview ' + view] + at3(3) + ['sfown 0 0', 'sfown 2 1', 'sfcall ambient 5 0',
                     'sfinfo 3e800000 1 0', 'sfcall ambient 6 1', 'sinfo 4000005 40000000 0', 'sfrun 2'])
    C += [own + names + [ITEM] + at3(3) + ['sfown 0 0', 'sfown 1 0', 'sfown 2 1', 'sfview 2 0', 'sfrun 1']]
    near = [own + names + ['sid SE_X_2 200', 'sinfo3 5'] + sounds(2, '1') + group(0, 8, 2) + ['sfown 0 0', 'sfown 1 1'] +
            ['sfview 2 0', 'sfinfo 3f000000 2 0'] + ['sfpos %d %s %s 0' % (i, b(d * (1 - 2 * i)), b(d / 2)) for i in (0, 1)] +
            ['sfcall ambient 5 0', 'sfcall ambient 5 1', 'sfrun 1'] for d in (0, 1, 2, 3, 4, 5, 6, 8, 10, 14)]
    C += near
    C += [own + names + ['sfinfo 3f000000 3 1', 'sfcall ambient 5 0'],
          names + [ITEM] + at3(3) + ['sinfo 4000001 0 0', 'sring 0 1', 'sfrun 2']]
    C += [['slab x', 'sid AB 5', 'sid CD ffffffff', 'sfcall has AB', 'sfcall has CD']]
    F += [(['slab -'] + at3(3) + ['sfrun 1'], '1001a6'), (names + [ITEM] + at3(3) + ['sfnull ring', 'sfrun 1'], '25b97c'),
          (['sfnull player', 'sfcall has AB'], '588378'),
          (own + ['sfnull part34', 'sfcall ambient 5 0'], '2568b4'), (own + ['sfnull part 0', 'sfcall ambient 5 0'], '2568e4'),
          (own + ['sfnull player', 'sfcall ambient 5 0'], '5697c8'),
          (own + ['sfnull engine', 'sfcall ambient 5 0'], '2569b4')]
    # the group's own item in their place: item 100, which entry 0 plays through the ring
    ring = ['sringl 1 100 0 0 0', 'sebyte 0 108 1', 'sfent 0 fc 5']
    three = ring + sounds(3, '0', 1) + group(0, 0x10, 3, 1)
    for vols in ((0.5, 0.25, 0.125), (1.0, 1.0, 1.0), (1.0, 0.001, 0.0), (0.0, 0.0, 0.0), (0.2, 1.0, 0.11), (-1.0, 0.0, 0.0), (NAN, 1.0, 1.0),
                 ('7f800000', 1.0, 1.0)):
        C.append(three + [snd(1 + i, v, pan=0.5 * i, span=0.25 * i) for i, v in enumerate(vols)] + ['sfrun 4', snd(1, 0.75), 'sfrun 3'])
    play = [snd(i, 0.5) for i in (1, 2, 3)]
    C += [three + play + ['sebyte 1 10c 1', 'sostate 2 1', 'sfrun 2', 'sostate 3 2', 'sfrun 2', 'sostate 3 0', 'sfrun 2'],
          three + play + ['sfent 1 fc 0', 'sebyte 2 108 0', 'sfrun 2'],
          three + play + ['ssys 79 1', 'sfrun 2', 'ssys 79 0', 'sfrun 1', 'ssys 7a 1', 'sfrun 2', 'ssys 7a 0', 'sfrun 1'],
          three + play + ['sinfo 4000001 0 0', 'sring 0 1', 'sfrun 2'], three + play + ['sfgrp 0 24 ffffffff', 'sfrun 2'], three + play + ['sfgrp 0 24 101', 'sring 1', 'sfrun 1'],
          sounds(3, '0', 0) + group(0, 0x10, 3, 0) + [snd(i, 0.5) for i in range(3)] + ['sfrun 3']]
    F += [(three + play + ['sogone 1', 'sfcall one 0'], '321b00'), (three + play + ['sfnull handle 1', 'sfcall one 0'], '321ac8'),
          (three + play + ['sfnull ring', 'sfcall one 0'], '25baf0')]
    return C, F


def long_cases():
    """A second of a room with its own sound and every kind of group at once, sounds ending and coming in on the way."""
    C = [['sfput heard 1', 'sfview 2 3f000000', 'sinfo3 5', 'sfinfo 3f000000 2 0', 'slab SE_X', 'sid SE_X_2 200'] + ROOM +
         ['sfroom 3f 4 2 0', 'sringl 1 100 0 0 0', 'sebyte 0 108 1', 'sfent 0 fc 5'] + sounds(6, '0', 1) + sounds(6, '1', 7) +
         group(0, 0x10, 3, 1) + group(1, 4, 3, 4) + group(2, 3, 4, 7, item=NONE) + group(3, 8, 2, 0xB) +
         [snd(i, 0.3 * i, pan=0.1 * i, span=-0.1 * i) for i in range(1, 7)] + ['sfrun 14', 'sogone 2', 'sfroom 3e 5 2 1', 'sfrun 14', 'sogone 4',
          snd(5, 0.4), 'sfroom 3f 6 0 0', 'sfrun 14', 'sogone 5', 'sogone 6', 'sogone 7', 'sfroom ffff', 'sfrun 18']]
    return C, []


def all_cases():
    out = []
    for part in (start_cases, ramp_cases, tree_cases, music_cases, room_cases, group_cases, one_cases, long_cases):
        c, f = part()
        out += [(NORMAL, SOUND + x, None) for x in c] + [(NORMAL, SOUND + x, 'fault@' + at) for x, at in f]
    # the byte +0x83: the place's music asked for (test_place_music.py has it with an engine and a world)
    out.append((NORMAL, SOUND + ['sfput 83 1', 'sfrun 1'], 'fault@4ea200'))
    return out


@test('startup_sound_frame', sources=startup_run.SOURCES + ME)
def sound_frame(c):
    """0x004E9A08 over many frames with sounds waiting, starting and playing in groups of every kind, rooms with their own
    sound, the volume tree and the 3D engine's ramp: nw::snd's calls compared in order, the sound system's objects whole
    after each frame; each part alone where a frame can't reach a case; every null pointer it can read through."""
    startup_run.run(c, 'startup_sound_frame', all_cases(), functions=FUNCTIONS, dead=DEAD, start=SOUND)
