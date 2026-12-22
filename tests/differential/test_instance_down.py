"""A model instance taken down (0x004D0A60, src/game/graphics/model_instance.cpp; docs/bch.md, "Taking an instance
down") and the four walks that put its meshes in or take them out of the render singleton's draw lists (0x004CE4C8,
0x004CF864, 0x004CF294, 0x004CF118, with the list functions 0x0012F7EC to 0x00130930), called alone on both sides on
an instance made by 0x002C2D00 ('mlist k on [index]', 'mdel'): the instance's words, its pool slot, the render holder's
shadow slots, and every word of the lists they change (tests/objects/instance_image.h) compared byte for byte, against
the original in Unicorn after main and the run."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOWA, FILTER, HOOK, NORMAL, full  # noqa: E402
from test_model_instance import BASE, HOLDER, ME as INSTANCE  # noqa: E402

ME = ['tests/differential/test_instance_down.py'] + INSTANCE
FUNCTIONS = [(0x004D0A60, 512), (0x004CE4C8, 452), (0x004CF864, 452), (0x004CF294, 280), (0x004CF118, 280),
             (0x0012F7EC, 148), (0x0012FBAC, 116), (0x00130040, 148), (0x001302A8, 116), (0x00130778, 148),
             (0x00130930, 116), (0x001306E4, 148), (0x001308BC, 116), (0x00232C04, 164), (0x00233370, 132)]
ONE = ['minst 1 1 1 0 0 0']   # an instance of the file's first model


def walks(on):
    return ['mlist %x %x' % (k, on) for k in (1, 2, 3, 4)]


CASES = [
    # every mesh into each list, again (the first walk reads bit 1 and writes bit 3, so it passes again), then out of
    # each (the second walk then sees bit 3 already set), and taken down with its meshes in the lists
    (BASE + full(FILTER) + ONE + walks(1) + walks(1) + walks(0) + walks(1) + ['mdel'], None),
    # three meshes and two instances in the lists: the second's taken out from among the first's, then down
    (BASE + full(HOOK) + ONE + walks(1) + ONE + walks(1) + ['mlist 1 0', 'mlist 3 0', 'mdel'], None),
    # one mesh by its number, in and out of the first two lists; on given as 2 (taken as out by the bits, in by the
    # walk); down with no walk passing
    (BASE + full(HOOK) + ONE + ['mlist 1 1 1', 'mlist 2 1 2', 'mlist 1 0 1', 'mlist 2 0 2', 'mlist 1 1 0',
                                'mlist 3 2', 'mlist 4 2', 'mdel', 'mdel'], None),
    # taken out of lists it is not in (the walks' bits cleared, so each passes), put in one twice (the bits set again)
    (BASE + full(FILTER) + ONE + ['mflags 0', 'mlist 1 0', 'mlist 2 0', 'mlist 3 0', 'mlist 4 0', 'mlist 1 0 0',
                                 'mlist 2 0 0', 'mlist 1 1 0', 'mlist 1 1 0', 'mlist 2 1 0', 'mlist 2 1 0',
                                 'mlist 3 1', 'mlist 4 1', 'mflags 3e', 'mlist 3 1', 'mlist 4 1'], None),
    # a second list of meshes (+0x68), the first's array again: each mesh put in and taken out twice
    (BASE + full(HOOK) + ONE + ['mtwin 1', 'mtwin 0'] + walks(1) +
     ['mlist 1 1 1', 'mlist 2 1 2', 'mlist 1 0 1', 'mlist 2 0 2'] + walks(0) + walks(1) +
     ['mflags 0', 'mlist 2 0', 'mflags 8', 'mlist 2 1', 'mdel'], None),
    # another instance's meshes, in the lists, as the second list: taken out by the destructor
    (BASE + full(HOOK) + ONE + walks(1) + ['mtwin 1'] + ONE + ['mtwin 0', 'mdel'], None),
    # another instance's meshes, in no list, as the second list: the walks put them in and take them out
    (BASE + full(HOOK) + ONE + ['mtwin 1'] + ONE + ['mtwin 0'] + walks(1) + walks(0), None),
    # a second list shorter than the first: the mesh number its count, no mesh, read through
    (BASE + full(HOOK) + ONE + ['mtwin 1', 'mtwin 0 1', 'mlist 1 1 1'], 'fault@12f7f8'),
    (BASE + full(HOOK) + ONE + ['mtwin 1', 'mtwin 0 1', 'mlist 1 0 1'], 'fault@12fbb8'),
    (BASE + full(HOOK) + ONE + ['mtwin 1', 'mtwin 0 1', 'mlist 2 1 1'], 'fault@13004c'),
    (BASE + full(HOOK) + ONE + ['mtwin 1', 'mtwin 0 1', 'mlist 2 0 1'], 'fault@1302b4'),
    # an instance with no meshes (its count made 0)
    (BASE + full(FILTER) + ONE + ['mnomesh', 'mflags 0'] + walks(0) + walks(1) + ['mdel'], None),
    # a mesh number past the count: no mesh, read through
    (BASE + full(FILTER) + ONE + ['mlist 1 1 5'], 'fault@12f7f8'),
    (BASE + full(FILTER) + ONE + ['mlist 1 0 5'], 'fault@12fbb8'),
    (BASE + full(FILTER) + ONE + ['mlist 2 1 5'], 'fault@13004c'),
    (BASE + full(FILTER) + ONE + ['mlist 2 0 5'], 'fault@1302b4'),
    # no pool slot (the pool's array full); the flags with the walks' bits as asked
    (BASE + full(FILTER) + ['minst 1 1 1 0 0 0', 'mslot 1ff'] + ONE + ['mflags 1b', 'mdel'], None),
    # a shadow slot: given back in the second array (bit 26), in the first (bit 25, its entry taken or not), or kept
    # (neither bit)
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'mdel'], None),
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'mtake 0 0', 'mtake 1 3', 'mflags 600003f', 'mdel'], None),
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'mflags 200003f', 'mdel'], None),
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'mflags 3f', 'mdel'], None),
    # the slot past the arrays' counts: their first entries given back
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'minst 1 0 1 0 0 0', 'mtake 0 0', 'mcount 0 1 1',
                                   'mflags 200003f', 'mdel'], None),
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'minst 1 0 1 0 0 0', 'mcount 0 2 1', 'mcount 1 2 1',
                                   'mdel'], None),
    (BASE + HOLDER + full(BOWA) + ['minst 1 0 1 0 0 0', 'mfree 0 0', 'mfree 1 0', 'mdel'], None),
]

# Not reached, each for the reason given (docs/bch.md, "Taking an instance down"):
def _bounds(*loads):   # a loop's element read: its index below the count it loops to (ldrhi, movls, ldrhi)
    return [w for a in loads for w in ((a, 'failed'), (a + 8, 'failed'), (a + 0xC, 'held'))]


WAIVE = (
    # the loops over the meshes run to their count, so each mesh number is below it; the slot loop runs 0 to 6
    [(0x004D0B84, 'failed'), (0x004D0B88, 'held'), (0x004D0B8C, 'failed'), (0x004D0BF8, 'failed'),
     (0x004D0BFC, 'held'), (0x004D0C00, 'failed'), (0x004D0B98, 'failed'), (0x004D0C0C, 'failed')] +
    _bounds(0x004CE5C8, 0x004CE5EC, 0x004CE638, 0x004CE660, 0x004CF964, 0x004CF988, 0x004CF9D4, 0x004CF9FC,
            0x004CF2F0, 0x004CF314, 0x004CF35C, 0x004CF380, 0x004CF174, 0x004CF198, 0x004CF1E0, 0x004CF204) +
    # the list functions: a node in a list always has neighbors (the list's head at least) and its list set, and one
    # with no neighbors is in no list, its list cleared as it left
    [(0x0012F834, 'held'), (0x0012F838, 'failed')] + [(a, 'run') for a in range(0x0012F83C, 0x0012F854, 4)] +
    [(0x00130088, 'held'), (0x0013008C, 'failed')] + [(a, 'run') for a in range(0x00130090, 0x001300A8, 4)] +
    [(0x001307C0, 'held'), (0x001307C4, 'failed')] + [(a, 'run') for a in range(0x001307C8, 0x001307E0, 4)] +
    [(0x0013072C, 'held'), (0x00130730, 'failed')] + [(a, 'run') for a in range(0x00130734, 0x0013074C, 4)] +
    [(0x0012FBF4, 'held'), (0x001302F0, 'held'), (0x00130978, 'held'), (0x00130904, 'held')])


@test('startup_instance_down', sources=startup_run.SOURCES + ME)
def instance_down(c):
    startup_run.run(c, 'startup_instance_down', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS,
                    start=BASE)
