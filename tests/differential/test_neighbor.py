"""A field's neighbor read ahead and walked into (docs/world-frame.md, "The next stage"): the archive read into the slot of
the stage that was left (0x001E1A88), whole or in pieces (0x001E14F8), the two stages' slots changed (0x001E1D44), and what
the stage left behind has in VRAM put back in main memory (0x0023387C and what it calls), each called alone on both sides
(tests/objects/startup_neighbor.py), with two neighbors from the player's dump and made-up cases for what
they don't reach."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
_OBJECTS = os.path.join(_HERE, '..', 'objects')   # the helpers' folder
for _p in (_HERE, _OBJECTS):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import BOOMERANG, DEMO, HEART, ITEM, MINI, NORMAL, RENTAL, SAND, full  # noqa: E402
from test_model_instance import BASE, HOLDER, ME as INSTANCE, WATER  # noqa: E402

ME = ['tests/differential/test_neighbor.py'] + INSTANCE
# two of Hyrule's stages that lead to each other (FieldLight_course.byaml: at 48, 16 and north of it at 48, -16)
SOUTH, NORTH = 'Archive/FieldLight22.szs', 'Archive/FieldLight19.szs'
# the slots' heaps, the VRAM's third slot open, and the stage being played in slot 4: a neighbor goes in slot 5
SLOTS = ['nheaps 500000 500000 400000', 'rzroot p 3', 'nside 0']
RUN = ['run'] + SLOTS

READ_FUNCTIONS = [(0x001E1A88, 676), (0x001E14F8, 588), (0x001E06AC, 36), (0x0048FAF8, 80), (0x00492D20, 48),
                  (0x00492D50, 28), (0x00492D74, 28), (0x0048C5EC, 68), (0x0048C630, 32), (0x0048A07C, 16),
                  (0x0057DE24, 84), (0x0057DDE0, 68), (0x00489CA0, 16)]
FILES = lambda n: ['arinfo 4'] + ['arfile 4 %x 1' % i for i in range(n)]
LONG = 'Archive/' + '/' * 120 + 'FieldLight22.szs'   # longer than the record's name; the empty parts are skipped
READ_FAILS = 'd8a00000'   # an answer of nn::fs's below 0
YAZ0 = '59617a30' + '00000100' + '00' * 8   # a packed file's header, 0x100 bytes unpacked


def zipped(items):
    """0x004929F0 on a header and these bytes, with no room for what they unpack to."""
    return RUN + ['nzip ' + YAZ0 + items]


READ_CASES = [
    # a neighbor each side, each into the slot of the stage that isn't being played; one read already, read again
    (RUN + ['nread ' + NORTH, 'nput 4'] + FILES(16) + ['nside 1', 'nread ' + SOUTH, 'nput 4'] + FILES(9) +
     ['nread ' + SOUTH, 'nput 4', 'nput 4 0', 'nput 4'], None),
    # no such file; a name longer than the record keeps; no current heap: the work buffer in the archive's own; a slot
    # past the seven: slot 0
    (RUN + ['nread Archive/FieldLight99.szs', 'nread ' + LONG, 'lch 0', 'nread ' + SOUTH], None),
    (['run', 'nheaps 500000 500000 200000 500000', 'nside 7', 'nread ' + SOUTH], None),
    # no heap in the slot; one with no room for the archive, or for the archive's heap
    (['run', 'nheaps 500000 0', 'nread ' + SOUTH], 'fault@1e1ac8'),
    (['run', 'nheaps 500000 60000', 'nread ' + SOUTH], None),
    (['run', 'nheaps 500000 100', 'nread ' + SOUTH, 'lch 0', 'nread %s c' % SOUTH], 'fault@1e1cb8'),
    # in pieces, by the flag and directly: whole; stopped before, as the first read starts, as the second does and as the
    # fifth, when more than 0.3 is there; no such file; a file that is not packed; the first read failing, and the second
    (RUN + ['nstop 1', 'nread %s s' % NORTH, 'nput 4'] + FILES(16) + ['nstream %s 4 4' % SOUTH], None),
    (RUN + ['nstop 1', 'nstream %s 4 4' % NORTH, 'nstream %s 4 4 1' % NORTH,
            'nstream %s 4 4 2' % NORTH, 'nstream %s 4 4 5' % NORTH,
            'nstream Archive/FieldLight99.szs 4 4', 'nstream World/GetItem/Bee.bch 4 4',
            'rq R ' + READ_FAILS, 'nstream %s 4 4' % NORTH, 'rq R 0 ' + READ_FAILS, 'nstream %s 4 4' % NORTH], None),
    # ... no room for the work buffer, the unpacked file or the record; no 'any' device
    (['run', 'nheaps 20000 500000', 'nstream %s 4 5' % SOUTH], 'fault@492d58'),
    (['run', 'nheaps 40000 1000', 'nstream %s 4 5' % SOUTH], 'fault@492cc0'),
    (['run', 'nheaps 25a00 500000', 'nstream %s 4 5' % SOUTH], 'fault@48fafc'),
    (RUN + ['bany0', 'nstream %s 4 4' % SOUTH], 'fault@489f34'),
    # the unpacking's copies with nowhere to go: of 3 and 4 bytes, of 0x13 and 0x12
    (zipped('001000'), 'fault@492c6c'),
    (zipped('002000'), 'fault@492c7c'),
    (zipped('00000001'), 'fault@492bb8'),
    (zipped('00000000'), 'fault@492bc8'),
    # the 'any' device: a file opened, read, its size, closed; with no place for the count; its device not to be asked
    (RUN + ['navail', 'nopen %s 0' % SOUTH, 'nmatch', 'nsize', 'nget 1000 1', 'nget 20 0', 'nclose',
            'nmatch', 'nopen None.szs 0', 'nmatch', 'cperm ctr 0', 'navail', 'nopen %s 0' % SOUTH], None),
    (RUN + ['nopen None.szs 0', 'nget 20 1'], 'fault@489f88'),
    (RUN + ['nopen None.szs 0', 'nsize'], 'fault@489cb0'),
    (RUN + ['nopen None.szs 0', 'nclose'], 'fault@48a094'),
    # a resource given its bytes, then again; one that doesn't own them
    (RUN + ['lbuf 40', 'lnew n r 4', 'nset 40 60 1 r', 'nset 20 20 0 0', 'lnew n r 4', 'nset 20 20 0 0'], None),
    # the table's record past its seven
    (RUN + ['nput 7'], 'ours@1e06bc'),
]
READ_WAIVE = (
    # 0x001E1A88: a path of more than 0x40000 characters; the file it opens is named by its first 255 (0x00499B9C)
    [(0x001E1C44, 'failed'), (0x001E1C50, 'failed'), (0x001E1C48, 'run'), (0x001E1C54, 'run')] +
    # 0x001E14F8: a handle has a device to close it exactly when it was opened (0x00489F28 sets both or neither)
    [(0x001E15B4, 'held'), (0x001E15B8, 'held'), (0x001E1724, 'failed'), (0x001E1728, 'failed')] +
    # ... the stop byte and what was read are the same as at 0x001E1608, but for another thread's write between the two
    [(0x001E1684, 'held')])


@test('startup_neighbor_read', sources=startup_run.SOURCES + ME)
def neighbor_read(c):
    startup_run.run(c, 'startup_neighbor_read', [(NORMAL, o, s) for o, s in READ_CASES], waive=READ_WAIVE,
                    functions=READ_FUNCTIONS, start=RUN)


# the render manager, its default files, the render singleton and the render holder, then the slots
MODELS = BASE + HOLDER + SLOTS
VRAM = '1 0'   # what the last load was given: parts may go to VRAM


def there(path, *pokes, dev='any', flag=VRAM, slot=None):
    """A .bch file loaded with its parts in VRAM, as its loader leaves it, kept in a slot when one is named."""
    return full(path, *pokes, dev=dev, flag=flag) + ['nbytes'] + ([] if slot is None else ['nadd %d' % slot])


ONE, CULLED = 'minst 1 1 1 0 0 0', 'minst 0 0 1 0 0 0'   # an instance of the file's first model, with a culling slot
ACTOR = lambda name: 'World/Actor/%s.bch' % name
LEAVE_FUNCTIONS = [(0x001E1D44, 316), (0x0023387C, 1692), (0x0016E354, 268), (0x004D0804, 176), (0x00566C34, 212),
                   (0x0014AFE4, 4)]
# an instance with a culling slot
CULLING = MODELS + ['brec 2 DungeonWater2.szs'] + there(WATER, dev='a2') + [CULLED]
NO_EXTENSION = [(0x30 + i, 0) for i in range(4)]
LEAVE_CASES = [
    # from VRAM and back to main memory; then with nothing there any more
    (MODELS + there(BOOMERANG) + [ONE, 'nstale', 'nleave 6', 'nleave 6'], None),
    # the walk: a neighbor played, its files in VRAM and drawn, the next stage read, over into it and back
    (MODELS + ['nside 1', 'nread ' + SOUTH, 'nput 4', 'nside 0'] + there(ACTOR('KinSta'), dev='a4', slot=4) + [ONE] +
     there(ACTOR('Octorok'), dev='a4', slot=4) + [ONE, CULLED, 'nstale', 'nread ' + NORTH, 'nput 4', 'nchange'] +
     there(ACTOR('BuzzBlob'), dev='a4', slot=5) + [ONE] + there(ACTOR('SignboardRental'), dev='a4', slot=5) +
     ['nstale', 'nput 4', 'nchange'], None),
    # textures of its own, three a material, the third of format 0xC, then of another (0xD); the first of 0xC; found in
    # the file it was given before (kept at +0xE0), in the map's, in none; no models
    (MODELS + there(DEMO) + [ONE, 'nstale', 'nleave 6'], None),
    (MODELS + there(DEMO, (0x48F4, 0xD)) + ['nstale', 'nleave 6'], None),
    (MODELS + there(HEART) + [ONE, 'nstale', 'nleave 6'], None),
    (MODELS + full(SAND) + ['bfall 1'] + there(MINI) + ['bfall 0', ONE, 'nleave 6'], None),
    (MODELS + full(ITEM) + ['bmap 2'] + there(RENTAL) + ['nleave 6'], None),
    (MODELS + there(RENTAL) + [ONE, 'bmap 1', 'nleave 6'], None),
    (MODELS + there(RENTAL) + ['nleave 6'] + there(SAND) + ['nleave 6'], None),
    # a part of no bytes (the data's extension's size made 0)
    (MODELS + there(BOOMERANG, *NO_EXTENSION) + [ONE, 'nleave 6'], None),
    # a model with no materials; a material with no parameters
    (MODELS + there(DEMO, (0x38D8, 0)) + ['nleave 6'], None),
    (MODELS + there(BOOMERANG) + ['nzero p', 'nmodel 0 0'], 'fault@16e418'),
    # a file that can't be set up again (its first bytes changed): one with models, one without; no heap;
    # no render holder, render manager, default shader or LUT file
    (MODELS + there(SAND) + ['bpoke 0 0', 'nleave 6'], None),
    (MODELS + there(BOOMERANG) + ['bpoke 0 0', 'nleave 6'], 'fault@233d1c'),
    (MODELS + there(BOOMERANG) + ['nleave 0'], 'fault@233978'),
    (MODELS + there(BOOMERANG) + ['nnone h', 'nleave 6'], 'fault@10c0cc'),
    (MODELS + there(BOOMERANG) + ['nnone m', 'nleave 6'], 'fault@233d40'),
    (MODELS + there(BOOMERANG) + ['bmgr s 0', 'nleave 6'], 'fault@233d44'),
    (MODELS + there(BOOMERANG) + ['bmgr l 0', 'nleave 6'], 'fault@233d6c'),
    # an instance that is culled, alone and with its model; a model with no states, no command lists, or a count of
    # instances and none there; an instance with no states of its own; no model, no states, no render holder
    (CULLING + ['nstale', 'ntake r', 'nstale', 'nleave 6', 'mclaim 1', 'nleave 6'], None),
    (MODELS + there(BOOMERANG) + ['nmodel 0 0', 'nzero e', 'nmodel 0 0', 'nzero l', 'nmodel 0 0',
                                    'nzero u', 'nmodel 0 0'], None),
    (MODELS + there(BOOMERANG) + [ONE, 'ntake 0', 'nzero c', 'ntake 0'], None),
    (MODELS + there(BOOMERANG) + [ONE, 'nnone i', 'ntake 0'], 'fault@4d0818'),
    (MODELS + there(BOOMERANG) + [ONE, 'nnone s', 'ntake 0'], 'fault@4d0820'),
    (CULLING + ['nnone h', 'ntake r'], 'fault@232c30'),
    # stages with nothing in their slots, there and back; a resource that has nothing to take from VRAM; slots past the
    # seven, each slot 0; a null entry; no heap in slot 6; no VRAM slots
    (MODELS + ['nchange', 'nchange', 'lnew n r 4', 'nadd 4', 'nchange', 'nside 6', 'nchange'], None),
    (MODELS + ['lslot 4 n', 'nchange'], 'fault@1e1e3c'),
    (BASE + ['nheaps 500000 500000 0', 'nside 0', 'nchange'], 'fault@1e1e0c'),
    (MODELS + ['nnone v', 'nchange'], 'fault@133c7c'),
]
LEAVE_WAIVE = (
    # 0x001E1D44 and 0x0023387C, 0x0016E354: an entry's number is below the count its loop just compared it with
    [(0x001E1E30, 'failed'), (0x001E1E34, 'held'), (0x001E1E38, 'failed'), (0x00233EA4, 'failed'), (0x00233EA8, 'held'),
     (0x00233EAC, 'failed'), (0x0016E3F8, 'failed'), (0x0016E400, 'held'), (0x0016E408, 'failed')] +
    # 0x0023387C: the flag that lets parts go to VRAM is 0 (0x002338F0), so none is placed there or sent (+0x11C stays 0)
    [(0x002339BC, 'failed'), (0x00233A30, 'failed'), (0x00233DD0, 'failed')] +
    [(a, 'run') for r in ((0x002339C0, 0x00233A14), (0x00233A34, 0x00233CEC), (0x00233DD4, 0x00233E78))
     for a in range(*r, 4)] +
    # ... with no heap the first part's block is asked for through null before the current heap is put back
    [(0x00233ED4, 'held')])


@test('startup_neighbor_leave', sources=startup_run.SOURCES + ME)
def neighbor_leave(c):
    startup_run.run(c, 'startup_neighbor_leave', [(NORMAL, o, s) for o, s in LEAVE_CASES], waive=LEAVE_WAIVE,
                    functions=LEAVE_FUNCTIONS, start=MODELS)
