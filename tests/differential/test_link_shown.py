"""What is shown of Link at each step (src/game/player/link_shown.cpp; docs/link.md, "What is shown of him"), against the original in
Unicorn, on a Link made whole from the player's files: which of his models, his painting and his things is drawn for every value of what
he uses and every flag, what is asked in what order, and all there is of him after a step; then each of the functions by itself, and what
is not there."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_link_made import DRAWN, FILES, ME as MADE_ME, NORMAL, WORLD, start  # noqa: E402
from test_link_models import ITEMS  # noqa: E402

ME = ['tests/differential/test_link_shown.py'] + MADE_ME
# The models of what he uses are read too, each in its first version
READY = start() + DRAWN + FILES + ['lm on', 'lm make', 'mbb18 3 5', 'lm scene'] + ['lm level %x 1' % i for i in ITEMS] + ['lm items'] + WORLD + ['lk make', 'lh on']
NAN, INF = float('nan'), float('inf')
ONE = 0x3F800000
LAST_STATE = 0xB1   # the state table's last row (player_states.h)


def f(*values):
    return ' '.join('%x' % struct.unpack('<I', struct.pack('<f', v)) for v in values)


def give(**what):
    return 'lh give ' + ' '.join('%s %x' % (k, v if isinstance(v, int) else int(f(v), 16)) for k, v in what.items())


def each(*ranges):
    return 'lh each ' + ' '.join('%s %x %x' % r for r in ranges)


STANDS = give(there=1, wall=1.0, state=0, item=0xFF)   # he is there, and not in a wall
FLAT = give(there=1, wall=0.0)


def cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, READY + ops, stop))
    # As he is made, one step after another, with all there is of him compared
    case(['lh ready', STANDS, 'lh ready', 'lh ready', give(item=0), 'lh ready', FLAT, 'lh ready', 'lh ready', give(wall=1.0), 'lh ready'])
    # Every version of each part of him, and the flag of the bracelet
    levels = [STANDS]
    for item, some in (('i1f', (0, 1, 2, 3, 4, 5, 0xFFFFFFFF)), ('i0', (0, 1, 2, 3, 4, 5, 0xFFFFFFFF)), ('i1e', (0, 1, 2, 3, 4, 0xFFFFFFFF)), ('i20', (0, 1, 2, 0xFFFFFFFF)), ('i17', (0, 1, 2))):
        levels += [x for v in some for x in (give(**{item: v}), 'lh ready')]
    case(levels)
    case([STANDS] + [x for v in (1, 0) for x in ('lh flag %x' % v, give(i17=1, i0=3), 'lh ready', give(i17=0, i0=0), 'lh ready')])
    # Where, and in which way of starting, his sheath and bracelet are left out
    case([STANDS, give(i17=1, i0=1)] + [x for k, n in ((0, 0), (0, 0x27), (0, 0x28), (0, 0x29), (0, 0x2A), (0, 0x2B), (0, 0x2C), (1, 0x28), (0xFF, 0x2A))
                                        for e in (0, 3) for x in ('lh world %x %x' % (k, n), 'lh engine %x' % e, 'lh step')] + ['lh engine 2', 'lh step', 'lh ready'])
    # The ground he stands on, the way he looks, and where he and his shadow are
    ground = [STANDS]
    for n in ((0, 1, 0), (0, 0, 0), (0.6, 0.8, 0), (0, 0.8, -0.6), (-0.5, 0.7, 0.5), (1, 0, 0), (0, -1, 0), (0.5, -0.5, 0.1), (NAN, 1, 0), (0, 1, NAN),
              (0.5, NAN, 0), (-0.0, 1, -0.0), (1e30, 1, 1e30), (1e-30, 1, 0)):
        ground += [give(nx=float(n[0]), ny=float(n[1]), nz=float(n[2])), 'lh ready']
    case(ground + ['lh slope ' + f(*n) for n in ((0, 0, 0), (0, 5, 0), (0, 5, 1), (1, 5, 0), (3, 3, 4), (-3, -3, 4), (NAN, 1, 0), (0, 1, NAN), (1, NAN, 1),
                                                 (INF, 1, 0), (1, INF, 0), (0, NAN, 0), (INF, INF, INF), (1e-40, 1, 0), (5, 5, 0), (5, -5, 0), (1, -9, 0), (1e-30, 0, 0), (NAN, -1, 0), (NAN, -0.0, 0), (NAN, NAN, 0), (1, 0, NAN))])
    case([STANDS] + [x for looks, angle in ((0, 0), (0x0E38E38E, 0), (0x0E38E38F, 0), (0, 0x0E38E38E), (0, 0x0E38E38F), (0x80000000, 0), (0xF0000000, 0x10000000), (0xF1C71C72, 0), (0xF1C71C71, 0))
                     for x in (give(looks=looks, angle=angle), 'lh step', 'lh ready')])
    shadow = [STANDS]
    for v in (dict(x=1.5, y=2.0, z=-3.25), dict(high=0.5), dict(lift=-0.75), dict(share=0.0), dict(share=0.5), dict(share=1.0), dict(share=-0.0), dict(share=NAN), dict(share=0.25, y=NAN),
              dict(y=1.0, ox=0.5, oy=-1.0, oz=2.0), dict(size=2.5), dict(size=NAN), dict(size=0.0, sx=3.0)):
        shadow += [give(**v), 'lh under', 'lh step', 'lh ready']
    case(shadow + ['lh list 1', 'lh ready', 'lh list 0', 'lh ready', 'lh list 2', 'lh shadow 0', 'lh shadow 1', 'lh ready'])
    # His shadow: not in a wall, in water, on his way into a wall, nor when he is not there; and its functions by themselves
    case([STANDS] + [x for s in (0x3E, 0x3F, 0x40, 0x41, 0x42, 0x43, 0x66, 0x67, 0x68) for x in (give(state=s), 'lh step')] +
         [x for t, w in ((0, 1.0), (1, 0.0), (0, 0.0), (1, 0.999), (0xFF, 1.0), (1, NAN)) for x in (give(there=t, wall=w, state=0), 'lh step')])
    case(['lh shadow %x' % v for v in (0, 0, 1, 1)] + ['lh list 1'] + ['lh shadow %x' % v for v in (1, 0, 0, 1, 0)])
    # What is shown for each thing he uses, with each flag, each alone and all together
    case([STANDS, each(('c5', 0, 2), ('item', 0, 0xFF))])
    case([STANDS, 'lh filter 0 1 5 7 0 11223344', each(('c3', 0, 1), ('c5', 0, 1), ('c6', 0, 1), ('glasses', 0, 1), ('i1c', 0, 1), ('item', 0, 0x18))])
    case([STANDS, each(('item', 0x10, 0x11), ('eaten0', 0, 3), ('eaten1', 0, 3)), give(item=0x10)] + [x for v in (0x7F, 0x80, 0xFF) for x in (give(eaten0=v, eaten1=v), 'lh seen', give(item=0x11), 'lh seen', give(item=0x10))])
    case([STANDS] + [x for i in range(-1, 0x19) for x in (give(item=i & 0xFF), 'lh seen')] + [give(item=0, c5=1, c6=0, glasses=1, i1c=1, c3=1), 'lh seen', give(c6=1, b1=0xC), 'lh seen'])
    # In every state: what he holds by its kind, the bow drawn, the boomerang thrown, the bell, the lamp swung, the flippers
    case([STANDS, give(b0=0xC, i1c=1), each(('state', 0, LAST_STATE), ('item', 3, 4)), each(('state', 0xFFFF, 0xFFFF), ('item', 0, 0x17))])
    case([STANDS, give(i1c=0), each(('state', 0, LAST_STATE)), each(('state', 0x4A, 0x4C), ('frames', 0, 8), ('item', 3, 3)), give(state=0x4B, frames=0x80000000), 'lh seen', give(frames=0xFFFFFFFF), 'lh seen'])
    case([STANDS, give(i1c=1), each(('motion', 0, 0x110)), give(motion=0xFFFF, i1c=0), 'lh seen', give(motion=0x63), 'lh seen', give(motion=0x8A, i1c=0xFFFFFFFF), 'lh seen'])
    case([give(state=0xA9), 'lh is bell'] + [x for v in (11, 10, 12, 0) for x in ('lh action 17 %x' % v, STANDS, give(state=0xA9), 'lh is bell', 'lh seen')] +
         ['lh gone action', 'lh is bell', give(state=0xA3), 'lh is bell'] + [x for s in range(0x4A, 0x4D) for x in (give(state=s), 'lh is boomerang')])
    case([x for s in range(-1, LAST_STATE + 1) for x in (give(state=s & 0xFFFF), 'lh is kind', 'lh is flippers', 'lh is boomerang')])
    # The lamp and the glasses on each of the three buttons, or not
    case([STANDS, 'lh filter 0 0 0 0 0 0', give(lamp=1)] + [x for b in range(3) for v in (0xC, 0xB, 0xFF) for s in (0, 0x9C) for x in (give(**{'b%x' % b: v}), give(state=s, lamp=1), 'lh seen', 'lh step')])
    case([STANDS] + [x for b in range(3) for v in (0xE, 0xD) for x in (give(b0=0xFF, b1=0xFF, b2=0xFF), give(**{'b%x' % b: v}), give(glasses=1), 'lh ready')] + [give(glasses=0x80), 'lh ready'])
    # He blinks once he is hit: ten of every eighteen steps, not while an event runs
    case([STANDS, each(('m80', 0, 1), ('m7f', 0, 0xFF))] + ['lh event 1', each(('m7f', 0, 0x24)), 'lh is blinks', 'lh event 0', give(m80=0x80), 'lh seen', give(m80=0, m7f=0x12), 'lh is blinks'])
    # In a wall: his painting, the bodies it has, and the view of him; then out again
    case([FLAT, 'lh seen', 'lh seen', give(wall=1.0), 'lh seen', 'lh seen', FLAT, 'lh seen', give(there=0), 'lh seen', give(wall=1.0), 'lh seen'] +
         [x for m in (0xE, 0x9, 0) for x in ('lh bodies %x' % m, FLAT, 'lh step', give(wall=1.0), 'lh step')])
    # His second model: where it is drawn
    case([STANDS] + [x for k in list(range(0x30)) + [0x7F, 0x80, 0xFF] for n in (0, 0xB) for x in ('lh world %x %x' % (k, n), 'lh second 1', 'lh second 0', 'lh second 2')])
    case([STANDS, 'lh world 7 0', 'lh second 1', 'lh seen', 'lh ready', 'lh second 0', 'lh ready', give(c9=0x80), 'lh ready', give(there=0), 'lh ready'])
    # The glasses' filter: the screen fades in and out, and at once, whatever the filter was doing
    fades = [STANDS]
    for m35 in (0, 1):
        for m18, m1c in ((0, 0), (5, 9), (0xFFFFFFFF, 1), (3, 3)):
            for m10 in (0, 1, 2, 3, 0xFFFFFFFF):
                fades += [x for v in ('lh fade 0', 'lh fade 1', 'lh fade 2', give(glasses=1), give(glasses=0)) for x in ('lh filter 0 %x %x %x %x a0b0c0d0' % (m35, m18, m1c, m10), v) + (('lh seen',) if v[3] == 'g' else ())]
    case(fades)
    case([STANDS] + [x for h in ('0 1 1 0', '1 1 1 1', '1 0 0 0', '1 1 0 0', '0 0 1 1', '2 1 1 1') for m in (0, 1)
                     for v in ('lh fade 0', 'lh fade 1', 'lh seen') for x in ['lh filter %x %x 4 8 %x 10203040' % (i, m, m) for i in range(3)] + ['lh holder ' + h, give(glasses=1), v]])
    # What his action does before he is placed: one kind alone does something
    for k in range(25):
        case([STANDS, 'lh action %x 0' % k, 'lh step'])
    case([STANDS, 'lh gone action', 'lh step'])
    # One mesh shown or hidden; the joints' places
    case([x for i, m in ((0, 0), (0, 1), (0, 5), (1, 0)) for v in (0, 0, 1, 1, 0, 1) for x in ('lh mesh %x %x %x' % (i, v, m),)] + ['lh joints', give(x=4.0, angle=0x20000000), STANDS, 'lh ready', 'lh joints'])
    case([x for v in (0, 1, 2, 3, 0x101) for m in range(8) for x in ('lh flags %x' % v, 'lh mesh 0 1 %x' % m, 'lh mesh 0 0 %x' % m, 'lh flags %x' % v, 'lh mesh 0 1 %x' % m)])
    case(['lh mesh 0 1 ffff'], 'fault@4cea38')
    # With no slot he goes on, but for the one he needs
    for k in range(0x19):
        case([STANDS, 'lh gone slot %x' % k, 'lh step'])
    HELD = {0x630: 0, 0x634: 8, 0x638: 7, 0x63C: 9, 0x640: 4, 0x648: 6, 0x64C: 0xA, 0x650: 0xB, 0x654: 3, 0x660: 0xD, 0x664: 0x12, 0x668: 0xF, 0x690: 0x17}   # what he uses, by the place of its thing
    for at, item in HELD.items():
        case([STANDS, give(item=item, state=0), 'lh gone slot %x' % ((at - 0x630) // 4), 'lh seen'], 'fault@2d4188')
    for what, at, gone in ((dict(item=0x10), 0x1DD974, 0x670), (dict(item=0x11), 0x1DD9E8, 0x674), (dict(b2=0xC), 0x1DD730, 0x65C), (dict(item=0xC), 0x2D4188, 0x65C), (dict(item=4, state=0x35), 0x2D4188, 0x644),
                           (dict(c5=1, c6=0), 0x2D4188, 0x688), (dict(c5=1, c6=1), 0x2D4188, 0x684), (dict(glasses=1), 0x2D4188, 0x66C), (dict(motion=0x8A), 0x2D4188, 0x68C), (dict(state=0xA3), 0x2D4188, 0x68C),
                           (dict(motion=0x63, i1c=1), 0x2D4188, 0x678), (dict(motion=0x63, i1c=1), 0x2D4188, 0x67C)):
        case([STANDS, give(**what), 'lh gone slot %x' % ((gone - 0x630) // 4), 'lh seen'], 'fault@%x' % at)
    # A thing of another class in the place of the one it needs
    for at, what in ((0x1DD730, dict(b2=0xC)), (0x1DD974, dict(item=0x10)), (0x1DD9E8, dict(item=0x11))):
        case([STANDS, give(**what), 'lh place b 0', 'lh place 10 0', 'lh place 11 0', 'lh seen'], 'fault@%x' % at)
    # Nor with something of his, or of the world's, missing
    for what, ops, at in (('place', ['lh step'], 0x1DC9E4), ('engine', ['lh step'], 0x1DCA34), ('events', ['lh step'], 0x584BB0), ('stands', ['lh step'], 0x1DCAE0),
                          ('machine', ['lh step'], 0x1DCB54), ('model', ['lh step'], 0x28C4CC), ('flat', ['lh step'], 0x2D16E0), ('painting', ['lh step'], 0x4CF484),
                          ('second', ['lh seen'], 0x4CF484), ('shadow', ['lh step'], 0x151148), ('shapes', ['lh shadow 0'], 0x2C3500),
                          ('shape', ['lh shadow 1'], 0x2C34AC), ('machine', ['lh second 1'], None), ('place', ['lh second 1'], None), ('model', ['lh second 1'], 0x28C318),
                          ('second', ['lh second 0'], 0x4CF484), ('owner', ['lh is flippers'], 0x52EE94), ('owner', ['lh under'], 0x28F980)):
        case([STANDS, 'lh gone ' + what] + ops, at and 'fault@%x' % at)
    case(['lh shadow 0', 'lh gone shapes', 'lh shadow 1'], 'fault@2c34dc')
    case([STANDS, give(glasses=1), 'lh gone holder', 'lh seen'], 'fault@2708e8')
    case([STANDS, give(glasses=0), 'lh gone holder', 'lh seen'], 'fault@270954')
    case([STANDS, give(state=0), 'lh gone set 0', give(item=0), 'lh seen'], 'fault@4cf484')
    case([give(m7f=1), 'lh gone events', 'lh is blinks'], 'fault@53f42c')
    case([give(state=LAST_STATE + 1), 'lh is kind'], 'ours@53f5e8')
    return out


FUNCTIONS = [(0x00151148, 8), (0x00151150, 28), (0x001512B4, 52), (0x00169A40, 64), (0x001DC928, 160), (0x001DC9C8, 920), (0x001DD530, 1304),
             (0x00270878, 168), (0x0028C010, 28), (0x0028C02C, 60), (0x0028C318, 16), (0x0028C40C, 80), (0x0028C45C, 112), (0x0028C4CC, 44),
             (0x0028F968, 220), (0x0028FE4C, 28), (0x002C34A4, 128), (0x002D16D0, 8), (0x002D16D8, 76), (0x002D4188, 12), (0x00300218, 20),
             (0x004CE9C4, 84), (0x004CEA18, 168), (0x00521380, 12), (0x0052EE94, 16), (0x00537C3C, 20), (0x0053ED14, 28), (0x0053ED3C, 28),
             (0x0053ED58, 28), (0x0053ED74, 28), (0x0053F418, 104), (0x0053F5E0, 20), (0x0053F768, 64), (0x0053F9C8, 80), (0x00540230, 64),
             (0x0055B350, 328), (0x0055B76C, 40)]
PLACE = 'an address worked out from one that is not null, by adding less than 0x4000: never 0'
GUARD = "a type's record is made on the first ask: 0x00100174 answers not 0 then"
TABLE = "the words of 0x001DD7BC's table"
FRAMES = 'its two counts are 1 and 30: never 0'
MESH = 'with no such mesh 0x004CEA38 has read through null before'
LENGTH = 'a length is below 0 only when it is not a number, and then blt and bhi are taken'
DEAD = [(0x001DCD20, 'failed'), (0x001DCD24, 'run'), (0x001DD6A4, 'held'), (0x001DD6F0, 'held'), (0x001DD934, 'held'), (0x001DD9A8, 'held'),
        (0x002708B0, 'held'), (0x002708BC, 'held'), (0x002708C0, 'held'), (0x004CEA64, 'failed'), (0x004CEA6C, 'failed'), (0x004CEA70, 'held'),
        (0x0055B434, 'failed'), (0x0055B468, 'failed')]
# PLACE * 3, GUARD * 3, FRAMES * 3, MESH * 3, LENGTH * 2; then TABLE, and LENGTH twice more
DEAD += [(a, 'run') for start, end in ((0x001DD7C4, 0x001DD828), (0x0055B438, 0x0055B44C), (0x0055B46C, 0x0055B480)) for a in range(start, end, 4)]


@test('link_shown', sources=startup_run.SOURCES + ME)
def link_shown(c):
    startup_run.run(c, 'link_shown', cases(), functions=FUNCTIONS, dead=DEAD, start=READY)
