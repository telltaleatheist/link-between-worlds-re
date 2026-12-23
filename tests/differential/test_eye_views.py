"""The pictures drawn beforehand and laid under the world (src/game/graphics/holder_2c3034.cpp; docs/startup-world.md, "The picture
under the world") against the original after the whole start: the two views made (0x0012F914), set up (0x002FF8A4), drawn once
(0x003C1C08, 0x003C1D1C), kept in the holder's list (0x002C2F88, 0x002C32C8) and let go (0x0012F62C). tests/objects/startup_eye_views.py
has the ops."""
import startup_run

from check import test
from test_startup import NORMAL
from test_world_draw import CAMERAS, EYES, ME as WORLD, START, recorded

ME = ['tests/differential/test_eye_views.py'] + WORLD
MAKE_FUNCTIONS = [(0x0012F914, 0x26C), (0x0012F62C, 0x120), (0x0051E520, 0x28), (0x003C1EA0, 0x48), (0x00300548, 0x50)]
SET_UP_FUNCTIONS = [(0x002FF8A4, 0x518), (0x0030022C, 0x118), (0x002C3098, 0x1C)]
LIST_FUNCTIONS = [(0x002FF5BC, 0x10), (0x002C2F88, 0x70), (0x0049F500, 0xA8), (0x002C32C8, 0x3C), (0x00689C48, 0x1C)]
DRAW_FUNCTIONS = [(0x003C1D1C, 0x174), (0x00131244, 0x6C), (0x003C1C08, 0x68)]
# What each function's own code rules out.
MAKE_DEAD = [(0x0012F9F4, 'failed'), (0x0012F9F8, 'held'), (0x0012FA04, 'failed'), (0x0012FA08, 'held'), (0x0012F64C, 'failed')]   # the view's place, 0 or 1, checked against 2
MAKE_DEAD += [(0x0012FAF8, 'held'), (0x0012F6F4, 'held')]   # a static's guard taken (0x00100174) just after it was found not to be
MAKE_DEAD += [(0x0012FB64, 'held')]   # with no heap 0x0012FB50 has faulted
SET_UP_DEAD = [(0x002FF8F0, 'failed'), (0x002FF8F4, 'held'), (0x002FF8F8, 'failed'), (0x002FF8FC, 'failed')]   # the format is 0 or 3
SET_UP_DEAD += [(0x002FFC08, 'failed'), (0x002FFCA4, 'failed')]   # as many words written each time, no more than there is room for
SET_UP_DEAD += [(0x002FFCDC, 'held')]   # the flag set just before

ROOM = {0x80: '12f940', 0xC0: '2ff8e4', 0x200: '2ff8e4', 0x300: '561b7c', 0x400: '563230', 0x2F000: None, 0x2F300: '2ffcf8', 0x2F500: '2ff8e4', 0x2F600: '563230'}
SMALL = {0x240: '561b7c', 0x300: '561b7c', 0x320: '563230', 0x3E0: '563230', 0x400: '2ffcf8', 0x440: '2ffcf8'}
NO_HEAP = ['eyheap 1 10000', 'eyheap 2 90000', 'eyheap 0 c0']   # too little room for the views' heap, enough elsewhere
VR = (0x15F, 0x160, 0x161)   # MapVRSimple, MapVRHera, MapVRSky
SCENE = ['eyactors'] + ['eyactor %x %x 0' % (i, k) for i, k in enumerate(VR)] + ['eyactor 3 168 0', 'eyactor 4 160 1']
SCENE += ['eyinst %x 2 %x %x' % (i, n, f) for i, (n, f) in enumerate(((1, 0x4000003F), (0x400001, 0x4000003E), (0x800001, 0), (0xC00001, 0x3F), (0x1000001, 0x3E),
                                                                       (0, 0x3E), (0x400002, 0x3E)))] + ['eyinst 7 1 0 3e']
THINGS = ['mdthings'] + ['mditem %x %x 0 0 1' % (i, 5 - i) for i in range(4)] + ['lyunder 0 2 0 0 0']
FRAME = ['lydraw 0', 'eylook', 'lyplay 0 0', 'lyplay 0 1']


@test('startup_eye_views_made', sources=startup_run.SOURCES + ME)
def eye_views_made(c):
    """Both views made and let go, twice over, with far scenery, other actors, one gone, no world pair and no such number; the screen
    capture shown or about to be; no actors; a heap with too little room for each thing in turn; every null pointer."""
    eyes = EYES + CAMERAS + recorded(2)
    plain = [SCENE + ['eymake', 'eydrop', 'eymake', 'eydrop'], ['eymake', 'eylook'] + SCENE + ['eydrop'], ['eymake', 'eydrop'], ['eyput list', 'eyactors', 'eymake', 'eydrop'],
             ['eyheap 1 10000'] + ['eynew %x %x' % (i, i & 1) for i in (2, 3, 4, 5)] + ['eyadd 2', 'eyadd 3', 'eyheap 1 0', 'eymake', 'eydrop'], NO_HEAP + ['eymake'],
             SCENE + eyes + THINGS + ['mdfill 1 0 1 2', 'eymake'] + FRAME + ['mdfill 1 3'] + FRAME + ['eydrop', 'lyplay 0 0', 'lyplay 0 1', 'eymake', 'lydraw 0'],
             ['eyheap 0 c0000'] + SCENE + ['eymake', 'eydrop']]
    plain += [['eyput node %x %x' % (at, v)] + SCENE + ['eymake'] for at in (0xD, 0xE) for v in (1, 3, 0xFF)]
    cases = [(NORMAL, START + x, None) for x in plain]
    stops = [(['eyput ui', 'eymake'], '51e528'), (['eyput nonode', 'eymake'], '51e52c'), (['lyput task 0', 'eymake'], '12f93c'),
             (['eyput nocap', 'eymake'], '12f940'), (['eydrop'], '12f66c'), (['lyput holder 0', 'eymake'], '2c30a4'),
             (['eyactors', 'eyinst 0 0 0 0', 'eymake'], '12fa90'), (NO_HEAP + SCENE + ['eymake'], '12fb50'), (NO_HEAP + ['eymake', 'eydrop'], '12f66c')]
    cases += [(NORMAL, START + x, 'fault@' + at) for x, at in stops]
    cases += [(NORMAL, START + ['eymake', 'eyactors', 'eyinst 0 0 0 0'] + ['eydrop'], None)]
    # the heap for captures too small for what the views need, one thing after another
    for size, at in ROOM.items():
        cases.append((NORMAL, START + ['eyheap 0 %x' % size, 'eymake'], at and 'fault@' + at))
    startup_run.run(c, 'startup_eye_views_made', cases, functions=MAKE_FUNCTIONS, dead=MAKE_DEAD, start=START)


@test('startup_eye_views_set_up', sources=startup_run.SOURCES + ME)
def eye_views_set_up(c):
    """A view made and set up by itself: each size and format, from a heap, from each bank of VRAM and from the resource root's heap,
    with the holder's depth buffer and with one of its own in VRAM and out of it; and every null pointer."""
    big = ['eyheap 0 100000', 'eyheap 1 10000']
    ops = big + ['eynew 2 0', 'eyset 2 f0 190 1 0 1 0', 'eystep 2', 'eynew 3 1', 'eyset 3 80 40 4 1 1 0', 'eystep 3', 'eynew 4 0', 'eyset 4 1 9 0 0 1 18000000']
    ops += ['eyset 4 40 40 2 1 1 %x' % at for at in (0x1F000000, 0x1F5FFFFF, 0x1F600000, 0x1EFFFFFF, 0x14000000)]
    ops += ['eyset 4 %x %x 1 0 1 0' % (w, h) for w, h in ((0, 8), (8, 0), (0, 0), (0xFFFFFFF0, 8), (8, 0xFFFFFFF0), (7, 0x101))]
    vram = big + ['eynew 2 0', 'eyset 2 40 40 1 0 0 0', 'eyput vram 1 0', 'eyset 2 40 40 1 0 0 0', 'eypoke 2 188 0', 'eyset 2 40 40 1 1 0 0', 'eyput vram 3 100',
                  'eyset 2 40 40 1 0 0 0', 'eyset 2 8 8 1 0 0 0', 'eyset 2 f0 190 1 0 0 0', 'eyheap 2 20000', 'eyset 2 40 40 1 0 0 0', 'eyset 2 f0 190 1 0 0 0']
    cases = [(NORMAL, START + x, None) for x in (ops, vram)]
    new = big + ['eynew 2 0']
    for x, at in ((['eyset ff f0 190 1 0 1 0'], '2ff8e4'), (['eyput root', 'eyset 2 40 40 1 0 0 0'], '2ff944'), (['eyput gx', 'eyset 2 40 40 1 0 0 0'], '529810'),
                  (['eyput vram 3 0', 'eyheap 2 0', 'eyset 2 40 40 1 0 0 0'], '2ffa2c'), (['lyput holder 0', 'eyset 2 40 40 1 0 1 0'], '2c30a4')):
        cases.append((NORMAL, START + new + x, 'fault@' + at))
    # a current heap too small for what is made in it, one thing after another
    for size, at in SMALL.items():
        cases.append((NORMAL, START + ['eyheap 0 100000', 'eyheap 1 %x' % size, 'eynew 2 0', 'eyset 2 40 40 1 0 1 0'], 'fault@' + at))
    startup_run.run(c, 'startup_eye_views_set_up', cases, functions=SET_UP_FUNCTIONS, dead=SET_UP_DEAD, start=START)


@test('startup_eye_views_kept', sources=startup_run.SOURCES + ME)
def eye_views_kept(c):
    """The holder's list: views put in, again and in another order, taken out, in it twice or more by other nodes; with none, and
    with no holder."""
    new = ['eyheap 1 10000'] + ['eynew %x %x' % (i, i & 1) for i in (2, 3, 4)]
    put = new + ['eyadd 2', 'eyadd 3', 'eyadd 4']
    plain = [put + ['eyadd 2', 'eyadd 4', 'eyremove 3', 'eyremove 3', 'eyadd 3', 'eyremove 2', 'eyremove 4', 'eyremove 3', 'eyadd 3'],
             put + ['eyagain 0 2', 'eyagain 1 3', 'eyagain 2 2', 'eyadd 3', 'eyagain 0 3', 'eyadd 4'],
             new + ['eyagain 0 2', 'eyagain 1 2', 'eyagain 2 2', 'eyadd 2', 'eyadd 3']]
    cases = [(NORMAL, START + x, None) for x in plain]
    cases += [(NORMAL, START + new + x, 'fault@' + at) for x, at in (
        (['eyadd ff'], '2c2f9c'), (['eyremove ff'], '2c32dc'), (['lyput holder 0', 'eyadd 2'], '10f1dc'), (['eyadd 2', 'lyput holder 0', 'eyremove 2'], '2c32f4'))]
    cases += [(NORMAL, START + ['eyrepeats 2 0', 'eyrepeats 1 0', 'eyrepeats 0 0'], None)]
    cases += [(NORMAL, START + new + ['eyagain 1 2', 'eyagain 0 2', 'eyrepeats 2 %x' % k], 'fault@689c4c') for k in (1, 2)]
    startup_run.run(c, 'startup_eye_views_kept', cases, functions=LIST_FUNCTIONS, start=START)


@test('startup_eye_views_drawn', sources=startup_run.SOURCES + ME)
def eye_views_drawn(c):
    """Each eye's picture cleared and drawn by its own slots, at the cursor of a list nothing, something or a call was written in,
    with and without its viewport's commands, once and again; one in VRAM; and every null pointer."""
    heap = ['eyheap 0 100000', 'eyheap 1 10000']
    begin = EYES + CAMERAS + THINGS + ['mdfill 1 0 1 2 3']
    lists = {0: ['fdkeep 0 1 0'], 1: ['fdkeep 0 1 0', 'fdkeep 0 2 3'], 2: ['fdkeep 0 1 0', 'fdkeep 0 2 2', 'fdkeep 0 3 40'], 3: ['fdkeep 0 1 0', 'fdkeep 0 3 40', 'fdkeep 0 2 1']}
    plain = []
    for k, ops in lists.items():
        for left in (0, 1, 2):
            for bare in (0, 1):
                plain.append(heap + begin + ['eynew 2 1', 'eyset 2 f0 190 1 0 1 0', 'eyadd 2', 'eypoke 2 18e 1', 'eypoke 2 18c %x' % left] +
                             ['eypoke 2 18 0'] * bare + ops + ['eydraw 2 0', 'eydraw 2 0', 'fdkeep 0 4 0'])
    new = heap + begin + ['eynew 2 1', 'eyset 2 f0 190 1 0 1 0']
    clears = ['eyclear 2 0', 'eyclear 2 1', 'eypoke 2 18e 1', 'eyclear 2 0', 'eyclear 2 1', 'eyclear 2 ff', 'eypoke 2 18e 0', 'eyclear 2 1', 'eyclear 2 0']
    plain += [new + clears, heap + ['eynew 2 1', 'eyset 2 40 40 1 0 0 0'] + clears, heap + ['eynew 2 1', 'eyset 2 40 40 1 1 0 0'] + clears]
    cases = [(NORMAL, START + x, None) for x in plain]
    ready = new + ['eypoke 2 18e 1'] + lists[1]
    cases += [(NORMAL, START + ready + x, 'fault@' + at) for x, at in (
        (['lyput rs 0', 'eydraw 2 0'], '1329bc'), (['eypoke 2 98 0', 'eydraw 2 0'], '3c1dac'), (['eyadd 2', 'lyput holder 0', 'eydraw 2 0'], '2c32f4'),
        (['eypoke 2 3c 0', 'eyclear 2 1'], '1104a8'))]
    startup_run.run(c, 'startup_eye_views_drawn', cases, functions=DRAW_FUNCTIONS, start=START)
