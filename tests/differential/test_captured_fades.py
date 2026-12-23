"""The faders that show the last picture of a screen on a model of their own (docs/render-task.md, "The capture faders"): the slit Link goes
through between Hyrule and Lorule, and the swirls into a battle and out of one, against the original after the whole start, with the game's own
model files (tests/objects/startup_capture.py)."""
import os
import struct
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run
import test_layout_anim as anim
from check import test
from romfs_reader import RomFs
from test_frame_end import START as WHOLE
from test_startup import NORMAL

ME = ['tests/differential/test_captured_fades.py', 'tests/differential/test_frame_end.py', 'tests/differential/test_startup.py',
      'tests/differential/test_layout_anim.py']
SLIT, LOADING, OUT = 0xB, 4, 0xD
ALL = (SLIT, LOADING, OUT)


def bits(v):
    return struct.unpack('<I', struct.pack('<f', v))[0]


# The sound library's answers, and a world to stop; then the frame's commands begun and the top screen drawn over.
START = WHOLE + ['sinfo 0 0 0', 'ssnd 0 0 1', 'sscene 0', 'fdblock 0', 'fdlayer 6', 'fdfresh', 'fdview 0 0 %x %x 1' % (bits(400.0), bits(240.0)),
                 'fdtask 1b8 1']
MADE_FUNCTIONS = [
    (0x003BBBD4, 160), (0x003BB774, 0x003BB8C4 - 0x003BB774), (0x003BBC74, 0x003BC03C - 0x003BBC74), (0x003BC070, 0x2C), (0x003A9E64, 0x114),
    (0x003BC468, 0x114), (0x003BC0AC, 364), (0x003AA170, 0x003AA288 - 0x003AA170), (0x003BC614, 0x003BC65C - 0x003BC614), (0x00323A64, 12), (0x003BB770, 4)]
MADE_WAIVE = [
    # a text's length, looked for up to 0x40000, three times over: the path has room for 64 letters
    (0x003BBD00, 'failed'), (0x003BBD04, 'run'), (0x003BBD0C, 'failed'), (0x003BBD10, 'run'), (0x003BBD88, 'failed'), (0x003BBD8C, 'run'),
    (0x003BBD94, 'failed'), (0x003BBD98, 'run'), (0x003BBDD8, 'failed'), (0x003BBDDC, 'run'), (0x003BBDE4, 'failed'), (0x003BBDE8, 'run'),
    # both of the files' names are whole in it, and the path has a length of 0 or more
    (0x003BBD24, 'held'), (0x003BBDAC, 'held'), (0x003BBDF8, 'held'), (0x003BBE00, 'held'), (0x003BBE34, 'failed'),
    (0x003BB874, 'failed'),   # a table of fewer than three has stopped 0x00169608 before
    # a file with no models has stopped the look for its first animation's before (0x0053340C)
    (0x003BBEE0, 'failed'), (0x003BBEEC, 'failed'), (0x003BBF00, 'held'),
    (0x003BBC4C, 'failed'), (0x003BBC54, 'failed'),   # no heap has stopped 0x002319B8 just before
    (0x003BBFFC, 'held')]     # a loop of one turn
DRAWN_WAIVE = [
    (0x003BB914, 'failed'),   # the covers are asked for with screen 0, 1 or 2, and 2 is black
    (0x003BB9D4, 'failed'), (0x003BB9D8, 'held'), (0x003BB9DC, 'failed'),   # the loop's own test keeps the place below the count
    (0x003BBA10, 'held'),     # the view alone writes commands
    # the states' steps are plain functions: the table at 0x006A4AF4 the constructor 0x003AA5D0 copies has no virtual one
    (0x003AA4DC, 'failed'), (0x003AA4E0, 'run'), (0x003AA4E4, 'run'), (0x003AA4E8, 'run'),
    (0x003AA508, 'failed'), *[(a, 'run') for a in range(0x003AA50C, 0x003AA524, 4)],   # no one is given to be told of its count
    (0x003BC5D0, 'held'), (0x003AA058, 'held')]   # 0x003BC2A8 calls them with the picture there, which is what they ask again
DRAWN_FUNCTIONS = [(0x003BB8EC, 496), (0x003BC77C, 280), (0x003AA330, 528), (0x003BC218, 144), (0x003BBADC, 248), (0x003BC2A8, 72), (0x003BC5B4, 80),
                   (0x003AA040, 64), (0x003AA098, 104), (0x003AA2D4, 92)]


class Slit:
    """The slit's model file from the player's dump with some of its bytes changed, for both sides to read in its place."""
    path = 'World/Environment/SlitChange.bch'
    data = None

    def __init__(self):
        if Slit.data is None:
            rom = RomFs(os.environ['ALBW_DUMP'])
            entry = rom.find(self.path)
            Slit.data = rom.read(entry, 0, entry[2])
        self.d = bytearray(Slit.data)
        self.contents, self.strings = self.u32(8), self.u32(0xC)

    def u32(self, at):
        return struct.unpack_from('<I', self.d, at)[0]

    def record(self, i):
        """Material animation i's record: its name in the strings, then flags, then its last frame."""
        return self.contents + self.u32(self.contents + self.u32(self.contents + 0x6C) + 4 * i)

    def last(self, i, word):
        struct.pack_into('<I', self.d, self.record(i) + 8, word)
        return self

    def renamed(self, i):
        self.d[self.strings + self.u32(self.record(i))] = ord('x')
        return self

    def op(self):
        return 'jfile %s %s' % (self.path, self.d.hex())


def shown(i, part=1, amount=0.3, shot=2, fade=1):
    return ['cfput %x shot %x' % (i, shot), 'cfput %x fade %x' % (i, fade & 0xFFFFFFFF), 'cfput %x part %x' % (i, part), 'cfput %x amount %x' % (i, bits(amount))]


def steps(i, *which):
    return ['cfstep %x %x' % (i, s) for s in which]


@test('startup_capture_made', sources=startup_run.SOURCES + ME)
def capture_made(c):
    """The pictures asked for and the model made, as the fade out begins, with one picture a screen or two, whole or half; the slit to either side
    and to sides there are not; each step of the fade in and out of its order, with the first animation at its end and before; made again; the
    slit's length from animations that end between two frames, before their start and nowhere; and what each reads or writes through null: with no
    picture, no capture, no animator, no world, render task or render singleton, no file or an animation it does not have, and with less and less
    room."""
    cases = [(NORMAL, START + ['cfput %x mode %x %x 1' % (i, given, mode)] + steps(i, 2, 3, 0, 1) + ['cfend %x' % i], None)
             for i in ALL for given, mode in ((1, 0), (0, 1), (1, 2))]
    for side in (0, 1, 2, 0xFF, 0x80):
        ops = ['cfside %x' % side] + steps(SLIT, 2) + ['cfcount b 4']
        cases.append((NORMAL, START + ops + steps(SLIT, 3, 0, 3, 1, 4, 0xFFFFFFFF), None))
    for i in ALL:
        cases.append((NORMAL, START + steps(i, 2, 2, 0, 2, 3) + ['cfplay %x 0 8 %x' % (i, bits(1.0))] + steps(i, 3) + ['cfplay %x 0 8 7fc00000' % i] + steps(i, 3), None))
        cases.append((NORMAL, START + steps(i, 2) + shown(i) + ['cfcount %x 2' % i, 'cfdraw 0', 'cfstart %x 2' % i, 'cfplay %x 0 8 %x' % (i, bits(4.0)), 'cfstart %x 2' % i, 'cfcount %x' % i, 'cfdraw 0',
                                                                       'cfplay %x 0 0 3' % i, 'cfstart %x 2' % i, 'cfcount %x' % i], None))   # as if another played
    for a, b in ((bits(14.5), bits(15.25)), (bits(-2.5), bits(-0.5)), (0x7FC00000, 0xFFC00000), (0x7F800000, 0xFF800000), (0x80000000, bits(2.0 ** 24))):
        cases.append((NORMAL, START + [Slit().last(0, a).last(2, b).op()] + steps(SLIT, 2), None))
    stops = [(['cfnone %x capture' % i] + steps(i, 2), '3bbbfc') for i in ALL]
    stops += [(['cfput %x mode 1 0 0' % i] + steps(i, 2), '231d08') for i in ALL]
    # a picture kept from before and no room for a heap: the model is made in whatever heap is current
    stops += [(steps(i, 2) + ['cfput %x keep 0' % i, 'cfput %x mode 1 0 0' % i, anim.ranim('froom', 0x100), 'cfstep %x 2 1' % i], '2319bc') for i in (SLIT, OUT)]
    for i, rooms in ((SLIT, ((0x1000, '3bbed0'), (0x43480, '133628'), (0x43A00, '2c2eec'), (0x43E80, '10e4d8'), (0x43F00, '16962c'), (0x44100, '169654'))),
                     (LOADING, ((0x47B00, '2c2eec'), (0x48BA0, '10e4d8'), (0x48C20, '1696ac'), (0x48CD0, '1696d4'), (0x48CF0, '16962c'), (0x49B00, '169654'))),
                     (OUT, ((0x48C20, '1696ac'), (0x48CF0, '16962c')))):
        stops += [([anim.ranim('froom', room), 'cfput %x mode 1 2 1' % i] + steps(i, 2), at) for room, at in rooms]
    stops += [(['jfile %s none' % Slit.path] + steps(SLIT, 2), '3bbed0'), ([Slit().renamed(0).op()] + steps(SLIT, 2), '3bb83c'), ([Slit().renamed(2).op()] + steps(SLIT, 2), '3bb87c')]
    stops += [(steps(LOADING, 2) + ['cfnone 4 render'] + steps(LOADING, 0), '3aa284'), (steps(OUT, 2) + ['cfnone d world'] + steps(OUT, 0), '3bc658'),
              (steps(OUT, 2) + ['cfnone d task'] + steps(OUT, 0), '14b1d8')]
    stops += [(steps(SLIT, 2) + ['cfnone b ' + what] + steps(SLIT, s), at) for what, s, at in (
        ('animator', 3, '3bc0fc'), ('animator', 0, '1689b0'), ('plays', 3, '3bc104'))]
    cases += [(NORMAL, START + ops, 'fault@' + at) for ops, at in stops]
    startup_run.run(c, 'startup_capture_made', cases, functions=MADE_FUNCTIONS, waive=MADE_WAIVE, start=START)


@test('startup_capture_drawn', sources=startup_run.SOURCES + ME)
def capture_drawn(c):
    """Each fader's cover and what it does as it goes, with its picture there and not, on each screen, in each part of the fade and at either half
    of it; a model of no meshes; the slit held at its start while the screen comes back; the loading fader's first state, on to the next once the
    picture has stopped, forward, backward and round, and its last, which counts its own steps again; and what each reads or writes through null."""
    cases = []
    begun = lambda i: START + steps(i, 2) + ['cfcount %x 2' % i]
    draws = ['cfdraw 0', 'cfdraw 1', 'cfdraw 2']
    for i in ALL:
        for part in (1, 2, 3):
            cases.append((NORMAL, begun(i) + [x for amount in (0.3, 0.7) for x in shown(i, part, amount) + ['cfcount %x 2' % i] + draws], None))
        cases.append((NORMAL, begun(i) + ['fdblock 1', 'fdfresh'] + [x for shot, fade in ((0, 1), (1, 1), (2, 0), (2, -1))
                                                                    for x in shown(i, 1, 0.5, shot, fade) + ['cfcount %x' % i] + draws], None))
        cases.append((NORMAL, begun(i) + ['cfnone %x meshes' % i] + shown(i) + draws[:2] + ['lyput nolist 0', 'lyput nolist 1'] + draws[:2], None))
    # the slit comes back: it stands at its start until half is to be seen
    cases.append((NORMAL, START + steps(SLIT, 2, 3, 0) + [x for amount in (1.0, 0.9, 0.5, 0.49, 0.2) for x in shown(SLIT, 3, amount) + ['cfcount b 2']] +
                  ['cfplay b 0 8 0'] + shown(SLIT, 3, 0.7) + ['cfcount b', 'cfplay b 0 8 80000000', 'cfcount b', 'cfplay b 0 8 7fc00000', 'cfcount b'], None))
    # the loading fader's first state: on to the next once the picture stands still
    still = lambda round_, rate, at, last: ['cfput 4 machine 0', 'cfplay 4 0 1c %x' % round_] + ['cfplay 4 0 %x %x' % x for x in ((0x10, rate), (8, at), (0x14, last))] + ['cfdraw 2']
    ops = steps(LOADING, 2) + shown(LOADING, 2, 0.5)
    for round_ in (0, 1):
        for rate in (bits(1.0), bits(-1.0), 0, 0x80000000, 0x7FC00000):
            for at, last in ((0, bits(80.0)), (bits(80.0), bits(80.0)), (bits(3.0), bits(80.0)), (bits(-3.0), bits(80.0)), (0x7FC00000, 0x7FC00000)):
                ops += still(round_, rate, at, last)
    cases.append((NORMAL, START + ops, None))
    for more in ([], ['fdfade 4 d'], ['cfnone 4 world']):
        cases.append((NORMAL, START + more + steps(LOADING, 2) + ['cfto 5', 'cfput 4 machine 0'] + shown(LOADING, 2, 0.5) + ['cfplay 4 0 1c 1', 'cfdraw 2', 'cfto 5', 'cfdraw 2', 'fdleft 4'], None))
    nothing = lambda i, *what: begun(i) + shown(i) + ['cfnone %x %s' % (i, w) for w in what]
    stops = [(nothing(SLIT, 'capture') + ['cfcount b'], '231e5c'), (nothing(SLIT, 'capture') + draws[:1], '3bc23c'), (nothing(LOADING, 'capture') + draws[:1], '3aa368'),
             (nothing(OUT, 'capture') + draws[:1], '3bc7b4'), (nothing(SLIT, 'ui') + ['cfcount b'], '12d8f0'), (nothing(SLIT, 'animator') + ['cfcount b'], '169a94'),
             (nothing(SLIT, 'animator') + shown(SLIT, 3) + ['cfcount b'], '3bbb18'), (nothing(SLIT, 'plays') + shown(SLIT, 3) + ['cfcount b'], '3bbb20'),
             (nothing(LOADING, 'animator') + draws[:1], '169a94'), (nothing(OUT, 'second') + draws[:1], '169a94'),
             (nothing(SLIT, 'model') + draws[:1], '3bba58'), (nothing(SLIT, 'model') + draws[1:2], '3bba98'), (nothing(SLIT, 'ui') + draws[:1], '115108'),
             (nothing(SLIT, 'render') + draws[:1], '3bb930'), (nothing(LOADING, 'render') + ['cfcount 4'], '3aa06c'),
             (nothing(OUT, 'world') + ['cfcount d'], '3bc5f4'), (nothing(OUT, 'task') + ['cfcount d'], '14b1d8'),
             (nothing(LOADING, 'animator') + shown(LOADING, 2, 0.5) + ['cfput 4 machine 0'] + draws[2:], '3aa09c'),
             (nothing(LOADING, 'plays') + shown(LOADING, 2, 0.5) + ['cfput 4 machine 0'] + draws[2:], '3aa0a0')]
    cases += [(NORMAL, ops, 'fault@' + at) for ops, at in stops]
    startup_run.run(c, 'startup_capture_drawn', cases, functions=DRAWN_FUNCTIONS, waive=DRAWN_WAIVE, start=START)
