"""Link's sword (src/game/player/action_sword.cpp; docs/link.md, "The sword"), against the original in Unicorn: his whole frame with the sword
out, on the floor of his own house, with everything the game gives him run for real on both sides; every byte of him, of his parts and of the
sword's action after it, and each effect and sound asked for, in order."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import ptcl_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_bch_file import full  # noqa: E402
from test_enemy_made import ME as ENEMIES, medium  # noqa: E402
from test_link_asks import ME as ASKS, at, frames, house, press, stick  # noqa: E402
from test_link_body import NORMAL  # noqa: E402
from test_link_frame import b  # noqa: E402

ME = ['tests/differential/test_link_sword.py', 'tests/objects/ptcl_file.py', 'tests/differential/test_bch_file.py'] + ASKS
SWORD = 2   # its button


# The kind's own functions, and what only its states ask for
FUNCTIONS = [(0x0032079C, 544), (0x003209BC, 252), (0x0031E54C, 680), (0x0031F000, 6044), (0x0031E87C, 92), (0x0031E8D8, 208), (0x0031E9A8, 504),
             (0x005467E4, 72), (0x005464DC, 244), (0x001DB784, 208), (0x004EBA98, 120), (0x00150C80, 72), (0x00352128, 112), (0x002D439C, 44), (0x0053ECD0, 28), (0x0053ED90, 28)]


# The sets of the player's effect file that the sword's calls name (Elink/Jack.bin, the user "PlayerObject")
SETS = ['cju_Link_swrdcut', 'cji_Link_swrdcut_masswrd', 'cji_Link_rollcut', 'cji_Link_rollcut_masswrd', 'cji_Link_rollcut_masswrdEX', 'cji_Link_swdchargeTerritory',
        'cji_Link_swdcharge_Lv1', 'cji_Link_swdcharge_Lv2', 'cji_Link_swdcharge_Lv3', 'cji_Link_swdcharge_Lv4', 'cji_Link_DrinkPurple', 'cji_Link_Skyward']


def with_sets(ops):
    """Those ops with an effect file that has them, each with an emitter, there before the links are read."""
    data = ptcl_file.build([(name, [0]) for name in SETS], [{'tex': [('none', 0)] * 3}], [(1, 4, 1, 2)], [{'count': 3, 'colors': ('copy', 48), 'tex': 24}])
    made = ['ecfg 10 10 10 2 8 0 0 1 0', 'esys', 'efile ' + bytes(data).hex(), 'eres 1 1']
    i, j = ops.index('emake 1 1') + 1, ops.index('lnread')
    return ops[:i] + made + ops[i:j] + ['lnsys 1'] + ops[j:]


EFFECTS = ['lnreal'] + ['lnemit %x %x 1' % (i, 5 + i) for i in range(4)] + ['la spawn 0']   # the made-up sets, each with one alive


def ran(c, name, scenes, functions=(), dead=()):
    """Each scene's ops from his house, the effects made up of four sets that all have emitters alive; and where the original stops."""
    start = with_sets(house()) + EFFECTS
    startup_run.run(c, name, [(NORMAL, start + frames(3) + ops, stop) for ops, stop in scenes], functions=functions, dead=dead, start=start)


def level(good, spin=0, hearts=False):
    """His sword's level (2 to 5; 0: he has none), whether he has what makes the spin the great one (3), and all his hearts or not."""
    return ['la set level %x spin %x' % (good, spin), 'lf put hearts %x most c' % (0xC if hearts else 0xB)]


def hold(bits, n):
    """A button pressed and held for n frames in all."""
    return ['la pad %x %x' % (bits, bits), 'la frames 1', 'la pad %x 0' % bits] + frames(n - 1)


def go(n=30):
    return ['la pad 0 0'] + frames(n)


def ask(state, *after):
    return ['lf put request %x' % state] + frames(1) + list(after)


def put(**fields):
    return 'lf put ' + ' '.join('%s %x' % (n, b(v) if isinstance(v, float) else v & 0xFFFFFFFF) for n, v in fields.items())


def set_(**fields):
    return 'la set ' + ' '.join('%s %x' % (n, b(v) if isinstance(v, float) else v & 0xFFFFFFFF) for n, v in fields.items())


STATES = (0x2A, 0x2B, 0x2C, 0x2D, 0x2E, 0x2F, 0x30)
UP = 3.0   # so high there is nothing under him


def swing_scenes():
    """Swings: standing, walking, one after another, held, and with the beam a good sword sends when he has all his hearts."""
    return [
        (level(2) + press(SWORD), None),
        (level(3, hearts=True) + ['la set since 1f', 'la spawn 1'] + press(SWORD, after=6) + press(SWORD, after=20), None),
        (level(4, hearts=True) + ['la set since 1f'] + press(SWORD, after=3) + ['la set since 1e'] + press(SWORD, after=12), None),
        (level(5) + [stick(0, -1)] + frames(6) + press(SWORD, after=24), None),
        (level(2) + [op for n in (1, 2, 3, 5, 8, 11, 14) for op in press(SWORD, after=n)] + frames(20), None),
        (level(3) + hold(SWORD, 9) + [stick(1, 0)] + frames(14), None)]


def held_scenes():
    """The sword held: drawn back, carried about, let go of too soon and just in time, both spins."""
    return [
        (level(2) + hold(SWORD, 40) + go(), None),
        (level(3) + hold(SWORD, 30) + [stick(1, 0)] + frames(20) + [stick(0.7, 0.7)] + frames(12) + go(8) + [stick(0, 0)] + frames(40), None),
        (level(5, spin=3) + hold(SWORD, 100) + go(60), None)]


def spins_scenes():
    return [
        (level(2) + ask(0x2E, *frames(60)), None),
        (level(4) + ask(0x2F, *frames(60)), None),
        (level(4) + ask(0x2E, *frames(20), stick(0, 1), *frames(30)), None),
        (level(4) + ask(0x2F, *frames(10), stick(0, 1), *frames(40)), None),
        (level(4) + ask(0x2D, *frames(40)), None),
        (level(4) + ask(0x30, *frames(150)), None),
        (level(4) + [stick(1, 0)] + ask(0x30, *frames(150)), None)]


def edges_scenes():
    """What each state asks of the ground, of the wall before him and of its own numbers, each put just so before a frame."""
    each = lambda *ways: [op for state in STATES for way in ways for op in [at(0, 0, -5), 'la frames 1'] + ask(state, *frames(2), *way, *frames(2)) + go(1)]
    air = lambda y, began, **more: [put(aty=y, ground=0), set_(falls=1, began=began), put(**{'speedx': 0.0, 'speedz': 0.0, **more})]
    return [
        # At a wall the sword is drawn shorter, and it grows back
        (level(2) + [op for state in STATES for op in [at(0, 0, -9.3, 0x80000000)] + ask(state, *frames(4)) + go(1)] + [at(0, 0, -5)] + press(SWORD, after=30), None),
        # He stops while it is short, and swings again away from the wall
        (level(2) + [at(0, 0, -9.3, 0x80000000)] + ask(0x2A, *frames(4)) + ask(0, *frames(2)) + [at(0, 0, -5)] + press(SWORD, after=30), None),
        # Nothing under him: he hangs, or falls when he stands still as high as he began
        (level(3) + each(air(UP, UP)), None),
        (level(3) + each(air(UP, UP, speedx=0.06), air(UP, UP, speedz=-0.06), air(UP, UP, speedx=-0.06)), None),
        (level(3) + each(air(UP, UP + 0.2), air(UP, UP - 0.2)), None),
        (level(3) + each([set_(falls=1, began=float('nan'))], [set_(falls=1), put(ground=0, stood=1, aty=UP)]), None),
        # He stands still for a while, pushed once; turning or not
        (level(4) + each([set_(still=2, pushx=0.1, pushy=0.2, pushz=-0.1)], [set_(still=5, turns=1)], [set_(still=1, turns=1, falls=1)]), None),
        # No sword in his hand; what an event that runs leaves of it
        (level(2) + each([set_(level=0)]), None),
        (level(2) + each([put(quiet=1)]), None)]


def asked_scenes():
    """The button and the stick at each count that tells one thing from another."""
    count = lambda state, n, *ways: [op for v in n for way in ways for op in ask(state, set_(held=v), *way, *frames(2)) + go(1)]
    down, up = ['la pad 2 0'], ['la pad 0 0']
    again = lambda **how: ask(0x2A, *frames(4), set_(**how), 'la pad 2 2', 'la frames 1', 'la pad 2 0') + frames(2) + go(2)
    return [
        (level(2) + count(0x2C, (0, 0x2C, 0x2D, 0x2E, 0x80000000), down, up), None),
        (level(4, spin=3) + count(0x2C, (0, 0x2C, 0x2D, 0x2E), down, up, up + [stick(1, 0)], [stick(0, 0)]), None),
        # What he met last was soft: he doesn't draw it back
        (level(2) + [op for state in (0x2A, 0x2D) for soft in (0, 1) for held in (down, up) for op in ask(state, set_(soft=soft), *held, *frames(30), *go(2))], None),
        # It meets something while it is held, and the button is pressed again
        (level(2) + ask(0x2D, *frames(3), 'la pad 2 2', *frames(1), 'la pad 2 0', *frames(4)), None),
        # Another swing before this one is over: on the ground, taken along, or not
        (level(2) + again(stands=0) + again(stands=3) + again(still=3) + again(taken=1), None),
        (level(2) + ask(0x2A, *frames(4), put(aty=UP, ground=0, speedy=-0.1), 'la pad 2 2', *frames(1), 'la pad 2 0', *frames(2)), None),
        # It stands still in what it cut
        (level(2) + [op for n in (1, 2, 5, 0xFFFFFFFF) for op in ask(0x2A, *frames(3), set_(stands=n), *frames(7)) + go(2)], None),
        # How much of the swing is over, which carries him
        (level(2) + [op for v in (0.0, 0.25, 0.5, 0.75, 1.0, -1.0, 2.0, float('nan')) for op in ask(0x2A, *frames(1), set_(over=v), *frames(1))], None),
        (level(2) + [op for n in (0, 1, 2, 0xFFFFFFFF) for state in (0x2A, 0x2E, 0x2F) for op in ask(state, *frames(12), set_(cuts=n), *frames(2))], None),
        # A spin cuts for thirty steps of its state, and turns him as its last word says
        (level(2) + [op for n in (0x1D, 0x1E, 0x1F) for op in ask(0x2E, *frames(6), set_(age=n), *frames(2))], None)]


def places_scenes():
    """How strong it cuts by its level and the kind of place; and the ground that takes him out of each state."""
    return [
        ([op for kind in ('7 0', '25 0', '2 0') for good in (0, 1, 2, 3, 4, 5, 6) for state in (0x2A, 0x2E, 0x2F) for op in ['lf room ' + kind] + level(good or 2) + ask(state)], None),
        (level(3) + [op for state in STATES for op in ask(state, *frames(2), put(aty=UP, ground=0, speedy=-0.2, groundis=0), *frames(2))], None)] + [
        (level(3) + ask(state, 'la pad 2 0', *frames(state not in (0x2C, 0x2D)), put(groundis=0x80, groundkind=kind), *frames(2)), stop) for state in STATES[:-1]
         for kind, stop in ((0xC, None), (0xB, 'notported@365c84'), (6, 'notported@365c84'))]


def ends_scenes():
    """How each state ends, a frame earlier or later; and what is asked while he is flat, with no sword of his, or with no place for an effect."""
    held, up, FLAT = ['la pad 2 0'], ['la pad 0 0'], 0.0
    late = lambda state, ns, *ways: [op for n in ns for way in ways for op in [at(0, 0, -5), 'la frames 1'] + ask(state, *frames(n), *way, *frames(2)) + go(1)]
    off = lambda y=UP: [put(aty=y, ground=0, speedx=0.0, speedz=0.0), set_(falls=1, began=UP)]
    return [
        # The last frames of a swing: over nothing, at another height, held, on something soft, with the stick pushed
        (level(2) + late(0x2A, range(8, 12), off(), off(UP - 1), off() + [put(ground=1)], off() + [put(ground=8)], off() + [set_(taken=1)]), None),
        (level(2) + late(0x2A, range(8, 12), held, held + [set_(soft=1)], held + [set_(soft=1), stick(1, 0)], held + [stick(1, 0)]), None),
        (level(2) + [op for soft in (0, 1) for op in ask(0x2A, *frames(6), set_(stands=2, soft=soft), *frames(3), stick(1, 0), *frames(20), stick(0, 0)) + go(2)], None),
        (level(2) + late(0x2A, range(8, 12), [set_(cuts=0)], [set_(still=1)]), None),
        # What he meets as he holds it out, soft or hard, with the stick pushed or not
        (level(2) + [op for soft in (0, 1) for way in (0.0, 1.0) for op in ask(0x2D, set_(soft=soft), *held, stick(way, 0), *frames(30), stick(0, 0)) + go(2)], None),
        # The spins to their end: let go, held, and the stick pushed as they end
        (level(2) + [op for state in (0x2E, 0x2F) for way in (up, held) for op in ask(state, *way, *frames(110)) + go(2)], None),
        (level(2) + [op for state in (0x2E, 0x2F) for n in (1, 20) for op in ask(state, set_(still=n), stick(0, 1), *frames(3), set_(still=0x50), *frames(0x52), stick(0, 0)) + go(2)], None),
        (level(2) + [op for n in (0, 1, 3, 4, 5, 6) for op in ask(0x2E, *frames(3), set_(still=n, turns=n & 1), *frames(7)) + go(1)], None),
        # Held as he walks, pushed, standing still, over nothing
        (level(3) + [op for way in ([set_(still=3)], off(), [put(ground=1)], [set_(held=0x2C)]) for op in ask(0x2C, *held, *frames(3), *way, *held, *frames(5)) + go(2)], None),
        # On the ground by the first of its flags
        (level(2) + [op for state in STATES for op in ask(state, *frames(3), put(ground=1), 'la pad 2 2', *frames(1)) + go(1)], None),
        # None of his three things is the sword
        (level(2) + [op for state in STATES for way in (0.0, 1.0) for op in ask(state, *frames(2), put(b0has=1, b1has=1, b2has=1), stick(way, 0), *frames(1), put(b0has=0), stick(0, 0)) + go(1)], None),
        (level(3) + ask(0x2C, set_(held=0x2C), *held, *frames(3), set_(chargedid=0x7777), 'lf put request 0', *frames(2)) + go(1), None),
        # An effect of his that is over, its place another's since: let go of, started again, or left with the state
        (level(3) + [op for name in ('swingid', 'spinid', 'chargeid', 'chargedid') for state in (0x2A, 0x2C, 0x2D, 0x2E)
                     for last in (up, ['la pad 2 2'], ['lf put request 0'], ['lf put request 2a'])
                     for op in ask(state, *held, *frames(4), set_(**{name: 0x7777}), *last, *frames(2)) + go(1)], None),
        # A sword that sends no beam
        (level(2, hearts=True) + ['la set since 1f'] + press(SWORD, after=6), None),
        # The sound of a sword that has none, and of nobody's
        (level(2) + ['la ask swung', 'la ask swung 0', 'slab -', 'la ask numbered 5'], None),
        # Nothing to ask for effects, and few places for them, so that another's is where his was
        (level(2) + ['lf gone effects'] + press(SWORD, after=4), None),
        (level(3) + ['lnpool 1 0'] + [op for state in STATES for op in ask(state, *held, *frames(4), 'lnover 0', *frames(1), 'lnover', *frames(4)) + go(4)], None),
        (level(3) + ['lnpool 2 0'] + ask(0x2C, *held, *frames(0x32)) + ask(0x2A, *frames(3), 'lnover 0 1', *frames(1), 'lnover', *frames(3)) + ask(0x2E, *frames(10)) + go(4), None)] + [
        # Flat on a wall: the action's own frames, as how he is moved there is not ported
        (level(2) + ask(state, *held, *frames(1), put(free=FLAT, ground=0), 'la ask act 0', 'la pad 2 2', 'la ask act 0', 'la ask act 1', 'la ask enters 2a'), None) for state in STATES]


# What no input can make the original do, by why
DEAD = {
    'the kind has seven states': [(0x0031E5F8, 'failed'), (0x0031E5FC, 'run'), (0x0031F190, 'failed'), (0x0031F194, 'run')],
    'the words of its tables of jumps and of the names in its code':
        [(at, 'run') for first, last in ((0x003209B4, 0x003209B4), (0x0031E600, 0x0031E618), (0x0031F198, 0x0031F1B0), (0x0031FF8C, 0x00320004), (0x00320728, 0x00320798)) for at in range(first, last + 4, 4)],
    'a swing has just been given its row of the table': [(0x0031E648, 'held'), (0x0031F6B0, 'failed'), (0x0031F6B4, 'failed')],
    'the row says 0 for the frame another swing may follow from, and for how much of it is over as it begins to cut; neither is ever less':
        [(0x0031F244, 'held'), (0x0031F66C, 'failed'), (0x0031F670, 'failed'), (0x0031F674, 'failed')],
    'it was less than a half just before': [(0x0031F5A8, 'held'), (0x0031F5AC, 'held')],
    'it is not less than the row\'s end, nor is any frame of the motion just there': [(0x0031F69C, 'failed')],
    'it was 0 just before': [(0x0032031C, 'held')],
    'the effect was his just before': [(0x0031E968, 'held'), (0x0031E978, 'failed'), (0x0031EB58, 'held'), (0x0031EB68, 'failed')],
    'Link was there just before': [(0x004EBB04, 'failed')],
}


@test('link_sword', sources=startup_run.SOURCES + ME)
def link_sword(c):
    ran(c, 'link_sword', swing_scenes() + held_scenes() + spins_scenes() + edges_scenes() + asked_scenes() + places_scenes() + ends_scenes(), functions=FUNCTIONS,
        dead=[w for why in DEAD.values() for w in why])


def seen(ops):
    """After each frame what the pool's first effects are too, with their sets of emitters and where those are: it goes with the answer to a ball, far
    from the sword, of nobody's."""
    return ['sw make'] + [x for op in ops for x in ([op, 'sw ask 5 0 0 %x %x 0 0' % (b(0.1), b(1000.0))] if op == 'la frames 1' else [op])]


def shown_scenes():
    """What the sword's effects are on each frame; and what only one angle, one number or one place tells apart."""
    held = ['la pad 2 0']
    gone = ['lnemit %x %x 0' % (i, 5 + i) for i in range(4)]   # sets with nothing alive
    return [
        # One swing after another; the sword held until it is charged, and charged again; a spin to its end and one left with the stick
        (level(2) + seen(press(SWORD, after=6) + press(SWORD, after=16)), None),
        (level(5, spin=3) + seen(held + ask(0x2C, *frames(6), set_(held=0x2B), *frames(5), set_(held=0x2C), *frames(3)) + go(4)), None),
        (level(2) + press(SWORD, after=20) + seen(ask(0x2E, *frames(45))), None),
        (level(3) + press(SWORD, after=20) + seen(ask(0x2E, *frames(12), stick(0, 1), *frames(33))), None),
        # The same with effects that have nothing alive
        (level(3) + gone + seen(press(SWORD, after=10) + held + ask(0x2C, *frames(6)) + go(2)), None),
        # An effect that goes where his body goes until it is put somewhere, as a swing's then is
        (level(2) + seen(press(SWORD, n=2, after=0) + ['lf entry 0 1 1 0 5'] + frames(6)), None),
        # He turns to the nearest eighth as he walks with it held, from ways between two of them
        (level(2) + held + [op for way in (0x34000000, 0x0C000000, 0x10000000, 0xF7000000) for op in ask(0x2C, put(way=way), *frames(3)) + ask(0)], None),
        # Charged with each of the numbers that could make its spin the great one
        ([op for spin in (0, 1, 2, 3, 4) for op in level(3, spin=spin) + ask(0x2C, set_(held=0x2C), *held, *frames(3)) + go(2)], None),
        # Flat, or on nothing, with a speed
        (level(2) + [op for state in STATES for free in (0.0, 1.0) for op in [at(0, 0, -5), put(free=1.0)] + ask(state, *held, *frames(1), put(free=free, ground=0, speedx=0.1, speedz=0.2), 'la ask act 0')], None),
        # Nearer and nearer to the wall, where his head is nearer than he is
        (level(2) + [op for state in (0x2A, 0x2C, 0x2D) for n in range(24) for op in [at(0, 0, -8.6 - 0.04 * n, 0x80000000)] + ask(state, *held, *frames(3)) + go(1)], None)]


def tilted():
    """The picture tilted, as it is where the camera looks down steeply, while he spins: his house after another model, which 'jlean' asks for."""
    start = with_sets(house())
    i = start.index('brec 2 ActorCommon.szs')
    start[i:i] = ['brec 2 DungeonWater2.szs'] + full('World/Actor/WaterFlowB1Ea.bch', dev='a2') + ['minst 1 0 1 0 0 0']
    lean = 'jlean eaaaaaa0 ' + ' '.join('%x' % b(v) for v in (1.0, 0.0, 0.0, 0.3, 0.8, 0.5, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0))
    return start, [lean] + level(4) + ask(0x2E, *frames(16)) + ask(0x2F, *frames(16))


@test('link_sword_shown', sources=startup_run.SOURCES + ME)
def link_sword_shown(c):
    ran(c, 'link_sword_shown', shown_scenes())


@test('link_sword_tilted', sources=startup_run.SOURCES + ME)
def link_sword_tilted(c):
    start, ops = tilted()
    startup_run.run(c, 'link_sword_tilted', [(NORMAL, start + EFFECTS + frames(3) + ops, None)], functions=(), start=start)


HURTS = 'notported@52e7d8'   # how much a blast takes from Link
TOLD = 'notported@4faf00'    # what an enemy does as it is told of one


def blast(strength, whose=None, room=2, first=None, second=None):
    """How strong (0 or less: by his sword), whose of the two, the kind of the room (None: no world); each of the two its class, kind, whether it is
    gone, and where it is."""
    n = lambda v: 'n' if v is None else '%x' % (v & 0xFFFFFFFF)
    one = lambda a: 'n n n n n' if a is None else '%x %x %x %x %x' % (*a[:3], b(a[3]), b(a[4]))
    return 'la ask blast %s %s %s %s %s' % (n(strength), n(whose), n(room), one(first), one(second))


@test('link_sword_blast', sources=startup_run.SOURCES + ME)
def link_sword_blast(c):
    """The blast of the potion: who is told how strong it was, by its strength, the room and how far each is; and Link in one that is another's."""
    told, plain = lambda x=0.0, z=-5.0, gone=0: (1, 0x11, gone, x, z), lambda x, z=-5.0: (0, 1, 0, x, z)
    other = (0, 0x11, 0, 0.0, -5.0)   # of that kind and not of the class
    far = plain(100.0)
    ops = [blast(s, first=told()) for s in (1, 5, 0x3F, 0x40, 0x7FFFFFFF, 0, -1, -0x80000000)]
    ops += [op for good in range(8) for op in level(good) + [blast(-1, None, room, told()) for room in (2, 7, 0x25, 6, None)]]
    # How far: to the edge and past it, on the ground alone; and numbers that are none
    ops += [blast(3, None, 2, told(x, z)) for x, z in ((39.0, -5.0), (40.0, -5.0), (40.00001, -5.0), (0.0, 35.0), (0.0, 35.1), (-28.0, 23.0), (-29.0, 23.6), (1e30, 0.0), (float('nan'), 0.0))]
    ops += [blast(3, 1, 2, told(x), far) for x in (59.0, 60.0, 60.1, 140.0, 141.0)]
    # Gone, none, not of the class, and the second when the first is not of the kind
    ops += [blast(3, None, 2, told(gone=1)), blast(3, None, 2, None, told()), blast(3, None, 2, other, told()), blast(3, None, 2, plain(0.0), told()),
            blast(3, None, 2, told(gone=1), told()), blast(3, 1, 2, told(), far)]
    near = [blast(3, 0, 2, plain(0.0), told())]
    ran(c, 'link_sword_blast', [
        (ops, None),
        (near, HURTS), ([blast(3, 0, 2, plain(x), told()) for x in (40.1, float('nan'), 40.0)], HURTS),
        (['lf put hearts 0'] + near, None), ([put(free=0.0)] + near, None),
        (ask(0x2E, *frames(3), *near), HURTS), (ask(0x2F, *frames(3), *near), HURTS), (ask(0x30, *frames(3), *near), None),
        # What it takes from him, and the state asked for
        *[(['la hurts %x' % (n & 0xFFFFFFFF)] + state + [blast(s, 0, 2, plain(0.0), told())], None) for state in ([], ask(0x2C, *frames(3)), ask(0x2F, *frames(3)))
          for n, s in ((-4, 1), (-1, 5))]],
        functions=[(0x004CD1D8, 512), (0x002920E0, 160)],
        # Every actor the search can find was asked for its class as it was told, which made the class's static
        dead=[(0x004CD2C0, 'failed')] + [(at, 'run') for at in range(0x004CD2C4, 0x004CD2E8, 4)])


@test('link_sword_told', sources=startup_run.SOURCES + ME + ENEMIES)
def link_sword_told(c):
    """An enemy told of the blast, but for one that is gone and of one of its own; what telling it does (0x004FAF00) is not ported."""
    made = medium() + ['lvtable 4', 'en make', 'en there 1', 'en set 3d0 4 %x' % b(500.0)]   # far from Link
    startup_run.run(c, 'link_sword_told', [(NORMAL, made + ['en blast 3 m', 'en set 2d7 1 1', 'en blast 3 n', 'en blast 3 o', 'en set 2d7 1 0'] + last, stop)
                                           for last, stop in ((['en blast 3 m'], None), (['en blast 3 n'], TOLD), (['en blast 3 o'], TOLD))],
                    functions=[(0x00120C28, 200)], start=made,
                    # 0x00100174 answers 0 only when another thread made the class's static since its byte was read; 0x0052FD7C passes over a
                    # place with no actor
                    dead=[(0x00120C58, 'held'), (0x00120C78, 'held')])
