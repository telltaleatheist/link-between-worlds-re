"""The sound system's own work at the end of each sound frame (0x0025BF64; docs/sound.md, "The end of the sound's frame")
against the original in Unicorn, after main (tests/objects/startup_sound_end.py)."""
import random

import startup_run

from check import test
from test_sound_frame import NAN, SOUND, b
from test_startup import NORMAL, _room

ME = ['tests/differential/test_sound_end.py', 'tests/differential/test_sound_frame.py', 'tests/differential/test_startup.py']
FUNCTIONS = [
    (0x0025BF64, 0x2C), (0x0025BF90, 208), (0x00294644, 0x4DC), (0x00257EA0, 0xA8), (0x0025828C, 0x10C), (0x00258244, 24),
    (0x004EC178, 0x30), (0x004EC214, 0x20), (0x00540504, 8), (0x0054050C, 92), (0x0056A10C, 20), (0x002DF220, 144), (0x001DFA10, 288),
    (0x002977C8, 196), (0x0019A2EC, 0x78), (0x002974F0, 68), (0x002975CC, 68), (0x00199F84, 0x8C), (0x0019A248, 0x90)]
# 0x0025828C: +0x64 was just found 0 (0x00258298) and +0x44 above 0 (0x002582DC), and nothing between writes either. The
# handle was just found attached (0x0057D86C), so it holds a sound, and the library's start of a prepared sound (0x0040D80C)
# writes a byte of the sound alone.
DEAD = [(0x002582D0, 'held'), (0x00258340, 'held'), (0x00258374, 'failed'), (0x00258380, 'failed'), (0x00258384, 'held')]
MUSIC = SOUND + ['slab SE_X', 'bsing 4000', 'seng 0'] + _room(8, 0)


def machine(k, where, sound=None, m40=None, wait=None, over=None, **marks):
    """Machine k in the list `where` with a sound, the next one asked for, its frames to wait and to fade in over, and
    its bytes (m64=1)."""
    out = ['smove %x %x' % (k, where)]
    if sound is not None:
        out.append('sm3h %x %x' % (k, sound))
    for off, v in ((0x40, m40), (0x44, wait), (0x48, over)):
        if v is not None:
            out.append('sm3 %x %x %x' % (k, off, v))
    return out + ['sm3 %x %s %x' % (k, name[1:], v) for name, v in marks.items()]


def music_cases():
    m = machine
    C, F = [], []
    # fading out: the sound still there, or gone
    C.append(m(0, 3, 0x10) + m(1, 3) + m(2, 3, 0x12) + m(3, 3) + ['szrun 2'])
    # waiting: the first and the one behind it
    for v14 in (0, 1):
        for held in (None, 0x10):
            for first in (dict(), dict(m40=0x20), dict(wait=1), dict(m40=0x20, wait=2), dict(wait=2)):
                for behind in (dict(m40=0x30), dict(m40=0x30, wait=1), dict()):
                    C.append(['ssnd 0 %x 1' % v14] + m(0, 1, held, **first) + m(1, 1, None, **behind) + m(2, 1, 0x40, 0x41) + ['szrun 3'])
    # the first asks for its next only with nothing playing or nothing fading out
    for others in ([(3, 0)], [(3, 3)], [(3, 0), (4, 3)]):
        C.append(sum((m(k, l, 0x50 + k) for k, l in others), []) + m(0, 1, None, 0x20) + ['szrun 1'])
    # a start refused; a fade in; the machine turned off or the sounds paused
    C += [['ssnd 3 0 1'] + m(0, 1, None, 0x20) + ['szrun 2'], m(0, 1, None, 0x20, over=8) + ['szrun 2'],
          ['sm2w 1a4 0'] + m(0, 1, 0x10, wait=1) + m(1, 2, 0x11, wait=1) + ['szrun 1', 'sm2w 1a4 1', 'ssys 79 1', 'szrun 1', 'ssys 79 0', 'szrun 2']]
    # ready: kept, gone, or on
    C += [m(0, 2, 0x10) + m(1, 2) + m(2, 2, 0x12, wait=2) + ['szrun 3']]
    # playing: its frames, with the pause it was given and without; the handler's other forms; a logger
    C += [m(0, 0, 0x10) + m(1, 0) + m(2, 0, 0x12, m65=1) + ['szput fade 2 5 1', 'szrun 2', 'szput fade 2 5 5', 'szrun 1', 'szput fade 2 5 6', 'szrun 1',
                                                             'szput fade 2 80000000 7fffffff', 'szrun 1'],
          m(0, 0, 0x10, m65=1) + ['szput logger 0', 'szput virtual 0', 'szcall calc 0', 'szrun 2'], m(0, 0, None, m65=1) + ['szcall calc 0']]
    C += [['sm2w %s 0' % at] + m(0, l, 0x10) + ['sm2w %s 0' % at, 'szrun 1'] for l, at in enumerate(('1c', '2c', '3c', '4c'))]   # a count of 0: not walked
    C += [['sm2w %s 1' % at, 'szrun 1'] for at in ('1c', '2c', '3c', '4c')]   # and one with nothing in the list
    # a handler that stops the next machine: the walk goes on in the list that one is in now
    stop = ['slink 1 0', 'sm1w 3c 1e', 'slinkh 3f000000'] + m(0, 0, 0x10, m6a=1) + ['sm3st 0 7']
    C += [stop + m(1, 0, 5) + ['szcall calc 0'], stop + m(1, 0, 0x11) + ['szrun 1']]
    F += [(stop + m(1, 0, 5) + ['szrun 1'], '10cfa0'), (stop + m(1, 0, 5) + m(2, 3, 0x12) + ['szrun 1'], '10cfa0')]
    F += [(['sfnull machine2', 'szrun 1'], '29466c')]
    return C, F


def wait_cases():
    m = machine
    C, F = [], []
    for marks in ({}, dict(m64=1), dict(m65=1), dict(m66=1)):
        for sound, m40 in ((0x10, None), (None, 0x20), (None, None)):
            for wait in (0, 1, 2, 0xFFFFFFFF, 0x80000000):
                C.append(m(0, 1, sound, m40, wait, **marks) + ['szcall wait 0'])
    # +0x68: not while a held machine plays; +0x69: not with the save's +0x44, nor while the dark field's music waits
    C += [m(0, 1, 0x10, wait=3, m68=1) + ['szcall held', 'szcall wait 0'] + m(1, 0, 0x11) + m(2, 0, 0x12) + ['szcall held', 'szcall wait 0', 'sm3 2 6a 1',
          'szcall held', 'szcall wait 0', 'sm2w 1c 0', 'szcall held'], ['sm2w 1c 1', 'szcall held']]
    C += [m(0, 1, 0x10, wait=3, m69=1) + ['ssave ffffffff', 'szcall wait 0', 'ssave 0', 'szcall wait 0', 'ssave 1', 'szcall wait 0'],
          ['ssave 0', 'sscene 1 0 19', 'ssys 7d 1'] + m(0, 1, 0x10, wait=3, m69=1) + ['szcall wait 0', 'sflag 230 1', 'szcall wait 0', 'ssys 7d 1', 'szcall wait 0']]
    C += [m(0, 1, None, 0x20) + ['szcall next 0', 'sm3 0 40 ffffffff', 'szcall next 0']]
    # the dark field's mark, by the room's kind: with music playing, the look for the dark field's own shows in the calls
    for k in list(range(-2, 0x1D)) + [0x7F, 0x80]:
        C.append(m(0, 0, 0x10) + ['ssave 0', 'sscene %x 0 19' % (k & 0xFF), 'szcall dark', 'ssys 7d 1', 'szcall dark', 'szcall dark'])
    F += [(['ssys 7d 1', 'sscene ffffffff', 'szcall dark'], '4ec198'), (['sfnull machine2', 'szcall held'], '54050c')]
    return C, F


def entry_cases():
    C, F = [], []
    plays = ['spool 1 10 0 0', 'sebyte 0 108 1', 'sfent 0 fc 5']
    ramps = ['szput ramp 0 %x %s' % (i, r) for i, r in enumerate((
        '3f800000 3f000000 3e800000 2', '0 bf800000 3f000000 2', NAN + ' 3f000000 3e800000 2', '0 80000000 3e800000 1', '3f800000 ' + NAN + ' 3e800000 1'))]
    C += [plays + ramps + ['szrun 3'], plays + ['szput stop 0 2 7', 'szrun 3'], plays + ['sebyte 0 109 1', 'szput stop 0 1 7', 'szrun 1', 'szrun 1'],
          plays + ['szput stop 0 0 5', 'szrun 1'], plays + ['szput stop 0 80000000 5', 'szrun 1'], plays + ['szput stop 0 1 0', 'sogone 0', 'szcall step 0']]
    C += [plays + ['sebyte 0 10c 1', 'szrun 1', 'sebyte 0 10c 0', 'sostate 0 1', 'szrun 1', 'sostate 0 2', 'szrun 1', 'sostate 0 3', 'szrun 1'],
          plays + ['ssys 79 1', 'szrun 1', 'ssys 79 80', 'szrun 1', 'ssys 79 0', 'szrun 1']]
    new = ['spool 0 0 55 1', 'sfact 0 1']
    for f0, e8 in ((0, 0), (0, 1), (0, 3), (2, 0), (1, 1), (0x80000000, 2), (0, 0x80000000), (0xFFFFFFFF, 0xFFFFFFFF), (1, 0xFFFFFFFF)):
        C.append(new + ['sfent 0 f0 %x' % f0, 'sfent 0 e8 %x' % e8, 'szrun 3'])
    C += [new + ['sebyte 0 10a 1', 'szrun 1', 'sebyte 0 10a 0', 'szrun 1'], ['spool 1 10 0 0', 'szrun 1', 'szcall step 0'],
          ['ssnd 3 0 1'] + new + ['szrun 2']]
    # given back: each no longer in use, but for one still in a list of the ring's kind
    C += [['spool 1 10 0 0', 'spool 0 0 0 0', 'spool 1 12 0 0', 'spool 0 0 0 0', 'szrun 2'], ['sringl 0 0 0 0 0', 'szcall entries', 'szrun 2'],
          ['slcount 5 1', 'szrun 1'], ['spool 0 0 0 0', 'slcount 5 0', 'szcall entries']]
    F += [(plays + ['sznull handle 0', 'szcall step 0'], '1dfa2c'), (['sznull pool3c', 'szrun 1'], '2df228')]
    F += [(plays + ['szput eramps 0 %x' % n, 'szcall step 0'], '1dfaac') for n in range(5)]
    return C, F


def object_cases():
    C, F = [], []
    own = ['sworld 0', 'sactor 1 ka 0 0 7', 'sactor 1 kb 0 0 0', 'soget 0', 'soget 1', 'soget ffffffff']
    C += [own + ['szrun 2'], own + ['sobj 1 4d 1', 'szrun 1', 'sobj 1 4d 0', 'szrun 1']]
    three = own + ['spool 1 10 0 0', 'spool 0 0 0 0', 'spool 1 12 0 0', 'szput own 0 0', 'szput own 1 0', 'szput own 2 1']
    C += [three + ['szcall object 0', 'sogone 0', 'szcall object 0', 'szcall objects', 'sogone 2', 'szrun 2'], own + ['socount 1 1', 'szcall object 1', 'szcall objects'],
          ['szput ocount 1', 'szcall objects'], own + ['szput ocount 0', 'szcall objects'],
          three + ['szcall send128 3f400000', 'szcall send130 3e800000']]
    # the second ramp's end: +0x130 of each sound but those marked, its value kept
    aim = ['szput aim 3f000000 1', 'szrun 2', 'szput aim %s 3' % NAN, 'szrun 4', 'szput aim 80000000 0', 'szrun 1']
    for param in ('0', '40000000', 'bfffffff'):
        C.append(three + ['sinfo 4000005 %s 0' % param] + aim + ['szcall send128 3f400000', 'szcall send130 3e800000'])
    C += [aim, own + ['szcall send128 3f400000', 'socount 0 1', 'szcall send128 3f000000', 'szcall send130 3f000000', 'sobjs 0', 'szcall send128 3f800000', 'szcall send130 3f800000']]
    F += [(['sznull pool38', 'szrun 1'], '489ad8')]
    return C, F


def ring_cases():
    C, F = [], []
    C += [['sringl 1 10 0 0 0', 'sringl 0 0 0 0 0', 'sringl 0 0 0 0 1', 'sringl 0 0 0 0 0', 'szcall ring', 'szrun 1'], ['szput rcount 1', 'szcall ring'],
          ['sringl 0 0 0 0 0', 'szput rcount 0', 'szcall ring']]
    for v in ('0', '1', '2', '80000000', 'ffffffff'):
        C.append(['szput ring %x %s' % (o, x) for o, x in ((0x68, v), (0x6C, v), (0x70, '7'), (0x74, '9'), (0x80, '3'))] + ['szrun 3'])
    C += [['szput ring 78 10', 'szrun 2'], ['szput ring 78 10', 'sring 0', 'szrun 1'], ['szput ring 78 fffffffe', 'szrun 1']]
    F += [(['sfnull ring', 'szrun 1'], '25bf98')]
    return C, F


def random_cases():
    """The four parts together over many frames: machines, entries and objects of every kind, sounds ending on the way."""
    rng = random.Random(364)
    pick = rng.choice
    C = []
    for _ in range(40):
        ops = ['ssnd %s %x 1' % (pick('0003'), rng.randrange(2)), 'sworld 0', 'sactor 1 ka 0 0 7', 'soget 0', 'soget ffffffff', 'ssave %s' % pick(('0', '0', '1'))]
        for k in range(8):
            marks = {'m%x' % (0x64 + i): 1 for i in range(7) if rng.random() < 0.12}
            ops += machine(k, rng.randrange(5), pick((None, 0x10 + k, 0x10 + k)), pick((None, None, 0x20 + k)), pick((None, 0, 1, 2, 3)), pick((None, 5)), **marks)
        for n in range(5):
            ops += ['spool %x %x %x %x' % (rng.randrange(2), 0x30 + n, 0x40 + n, rng.randrange(2)), 'sfact %x 1' % n, 'sebyte %x 108 %x' % (n, rng.randrange(2)),
                    'sfent %x f0 %x' % (n, rng.randrange(4)), 'sfent %x e8 %x' % (n, rng.randrange(3)),
                    'szput ramp %x %x %s %s %s %x' % (n, rng.randrange(5), b(rng.random()), b(rng.random()), b(rng.random() / 8), rng.randrange(6))]
            if rng.random() < 0.4:
                ops.append('szput stop %x %x %x' % (n, rng.randrange(1, 5), rng.randrange(9)))
            if rng.random() < 0.4:
                ops.append('szput own %x %x' % (n, rng.randrange(2)))
        ops += ['szput aim %s %x' % (b(rng.random()), rng.randrange(1, 6)), 'szput ring 68 %x' % rng.randrange(4), 'szput ring 78 %s' % pick(('ffffffff', '61')), 'szrun 4']
        for n in range(3):
            ops += ['sogone %x' % rng.randrange(5), 'ssys 79 %x' % (rng.random() < 0.2), 'szrun 3']
        C.append(ops)
    return C, []


def all_cases():
    out = []
    for part in (music_cases, wait_cases, entry_cases, object_cases, ring_cases, random_cases):
        c, f = part()
        out += [(NORMAL, MUSIC + x, None) for x in c] + [(NORMAL, MUSIC + x, 'fault@' + at) for x, at in f]
    return out


@test('startup_sound_end', sources=startup_run.SOURCES + ME)
def sound_end(c):
    """0x0025BF64 over many frames with music in each of the second machine's lists, sounds waiting, playing, stopping and
    ending, actors' sounds and the ring's: nw::snd's calls compared in order, the sound system's objects whole after each
    frame; each part alone where a frame can't reach a case; every null pointer it can read through."""
    startup_run.run(c, 'startup_sound_end', all_cases(), functions=FUNCTIONS, dead=DEAD, start=MUSIC)
