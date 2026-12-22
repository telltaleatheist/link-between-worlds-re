"""The root task's step each frame (0x004EC9F8; docs/startup-world.md, "The root task's step") against the original in
Unicorn: the engine singleton's, with the soft reset, and the sound system's, with its pauses."""
import startup_run

from check import test
from test_startup import FIRST_START_BASE, NORMAL

ME = ['tests/differential/test_root_step.py', 'tests/differential/test_startup.py']
FUNCTIONS = [
    (0x004EC9F8, 0x20), (0x0014AC44, 0x108), (0x0051E4EC, 52), (0x001720C8, 8), (0x00172018, 168), (0x004E9A68, 0x180),
    (0x0048EE5C, 84), (0x0048EAC0, 84), (0x0048CE44, 124), (0x0048C990, 156), (0x002DEA2C, 0x98),
    (0x002974A0, 80), (0x0019A38C, 0x84), (0x001E01A8, 28), (0x00294E2C, 84), (0x00257F98, 44), (0x0048CE10, 52),
    (0x002DE9CC, 96), (0x0014A098, 40), (0x0014A0FC, 40), (0x002569E0, 12), (0x0048BCBC, 28)]
# The loop's first check, 0 against a count the function has just found not to be 0.
DEAD = [(0x0048EE80, 'held'), (0x0048EAE4, 'held')]

# After main, with the sound library's state and answers made up (three sound players, an archive).
SOUND = ['popen 3 1 5 0 0 0 0 0', 'aopen 1 1 1 100 80 200 300 40 180 1', 'ssnd 0 0 1']
STEP = 'rkstep 1'
# Both effects running on bus 0
EFFECTS = ['pput 0 0 1', 'pput 1 0 1']
# Third machines in the second's first list: held by +0x65, +0x66 and +0x67, one not held, one held with no sound
MACHINES = ['sm3h 0 7', 'smove 0 0', 'sm3 0 65 1', 'sm3h 1 8', 'smove 1 0', 'sm3 1 66 1', 'sm3h 2 9', 'smove 2 0', 'sm3 2 67 1',
            'sm3h 3 a', 'smove 3 0', 'smove 4 0', 'sm3 4 65 1']
# Tracked sounds: one playing, one in use with no sound, one not in use
TRACKED = ['spool 1 5 0 0', 'spool 0 0 6 1', 'spool 0 0 6 0', 'spool 1 7 0 1']
# An actor's sound object with two sounds
OBJECT = ['sworld 0', 'sactor 1 ka 0 0 7', 'soget 0', 'sobj 0 4a 1', 'sobj 0 49 1', 'sostart 0 5 0 0 0', 'sostart 0 6 0 0 0']
PAUSED, ASKED, ASKED_TRACKED = 'sp24 1', 'ssys 79 1', 'ssys 7a 1'
INFO = 'sinfo 4000005 0 0'


def sound_cases():
    cases = [
        [STEP],
        # +0x79: everything paused once, and let go once it is clear
        EFFECTS + MACHINES + [ASKED, STEP, STEP, 'ssys 79 0', STEP, STEP],
        [ASKED, 'pput 0 1 1', STEP], [ASKED, 'pput 0 0 0', 'pput 1 0 1', STEP],
        # the third player's sounds let go again; the count is the archive's
        ['popen 4 1 5 0 0 0 0 0', ASKED, STEP],
        [PAUSED, ASKED, STEP], ['sp24 ff', STEP], ['sp24 80', ASKED, STEP],
        [PAUSED, 'rkput players 0', STEP],
        # +0x7A while paused: the tracked sounds paused only when they were
        TRACKED + [INFO, PAUSED, ASKED_TRACKED, 'rkput pool 1', STEP],
        TRACKED + [INFO, PAUSED, ASKED_TRACKED, STEP], TRACKED + [INFO, PAUSED, 'rkput pool 1', STEP],
        # +0x7A not paused: paused once, let go once it is clear; the sound players 2 and 3 play on
        TRACKED + [INFO, ASKED_TRACKED, STEP, STEP, 'ssys 7a 0', STEP, STEP],
        [ASKED_TRACKED, STEP, 'ssys 7a 0', STEP]]
    cases += [TRACKED + ['sinfo %s 0 0' % p, ASKED_TRACKED, STEP] for p in ('4000001', '4000002', '4000003', '4000004', 'ffffffff')]
    # an actor's sounds: +0x48, and the user parameter's 0x04000000
    cases += [OBJECT + ['sobj 0 48 %d' % on, 'sinfo 4000005 %s 0' % user, 'rkput pool 1', STEP]
              for on in (0, 1) for user in ('0', '4000000', 'fbffffff')]
    cases += [OBJECT[:3] + ['sobj 0 48 1', PAUSED, STEP], OBJECT + ['soget 0', 'sobj 0 48 1', 'sobj 1 48 1', INFO, PAUSED, STEP]]
    # the 3D sounds' settings by Link's +0x28: 1.0 the first, anything else the second; +0x60's bit 2, and +0x58 0
    link = lambda v: 'slink 2 %s' % v
    ONE, OTHER = link('3f800000'), link('40000000')
    cases += [['ssysw 58 1', 'ssysw 60 %x' % f, l, STEP, STEP, m, STEP] for f in (0, 1, 2, 3, 4, 5, 0xFFFFFFF8)
              for l, m in ((ONE, OTHER), (OTHER, ONE))]
    cases += [['ssysw 58 0', 'ssysw 60 1', OTHER, STEP], ['ssysw 58 80000000', 'ssysw 60 0', link('7fc00000'), STEP, link('bf800000'), STEP],
              ['ssysw 58 1', 'ssysw 60 4', 'slink 0 0', STEP]]
    # the holders moved with their buffers given back, which the pause never asks for
    cases += [['popen 3 1 5 0 1 1 0 0', 'pprep 40000', 'rkmove 1'], EFFECTS + ['rkmove 0', 'rkmove 0']]
    # a count with nothing in the list, and no aux buses
    cases += [['rkput count 0 1', ASKED_TRACKED, STEP, 'ssys 7a 0', STEP], ['rkput count 1 1', PAUSED, STEP], ['rkput count 3 1', PAUSED, STEP],
              OBJECT[:3] + ['sobj 0 48 1', 'rkput count 2 1', PAUSED, STEP], ['rkput buses 0', ASKED, STEP, 'ssys 79 0', STEP],
              ['rkput buses ffffffff', ASKED, STEP, 'ssys 79 0', STEP]]
    out = [(NORMAL, SOUND + x, None) for x in cases]
    # what the original reads through null
    F = lambda at, *x: out.append((NORMAL, SOUND + list(x) + [STEP], 'fault@' + at))
    F('4e9a80', 'ssysn 24')
    F('407b00', 'rkput players 0', 'rknull players', ASKED)
    F('48ce50', ASKED, 'ssysn 30')
    F('48ce6c', ASKED, 'rknull buses')
    F('48ce70', ASKED, 'rknull bus0')
    F('48ce84', *EFFECTS, ASKED, 'rknull owner0')
    F('48ce88', *EFFECTS, ASKED, 'rknull frame0')
    F('4e9aec', PAUSED, ASKED_TRACKED, 'ssysn 3c')
    F('2974a0', PAUSED, 'ssysn 38')
    F('294e2c', PAUSED, 'ssysn 4c')
    F('48ce10', PAUSED, 'ssysn 30')
    F('48ce28', PAUSED, 'rknull buses')
    F('48ce30', PAUSED, 'rknull bus1')
    F('4e9b34', 'ssysn 3c')
    F('2974a0', 'rkput pool 1', 'ssysn 38')
    F('57d86c', *TRACKED, INFO, ASKED_TRACKED, 'sebyte 0 109 1', 'rknull handle')
    F('556e64', 'ssysw 58 1', 'slink 0 0')
    F('556e68', 'ssysw 58 1', 'slink 1 0')
    F('14a0a0', 'ssysw 58 1', 'ssysw 60 1', OTHER, 'ssysn 34')
    F('14a104', 'ssysw 58 1', ONE, 'ssysn 34')
    F('2569e4', 'ssysw 58 1', 'ssysw 60 1', OTHER, 'rknull engine3d')
    F('109d70', 'ssysw 58 1', ONE, 'rknull engine3d')
    F('10c59c', 'ssysw 58 1', 'ssysw 60 1', OTHER, 'rknull second')
    F('10c59c', 'ssysw 58 1', ONE, 'rknull first')
    F('10c5a0', 'ssysw 58 1', 'ssysw 60 1', OTHER, 'rknull listener')
    F('10c5a0', 'ssysw 58 1', ONE, 'rknull listener')
    # an archive of fewer than three sound players: FIX (A), docs/fixes.md
    out.append((NORMAL, ['popen 2 1 5 0 0 0 0 0'] + SOUND[1:] + [ASKED, STEP], 'ours@409f74'))
    return out


@test('startup_sound_pause', sources=startup_run.SOURCES + ME)
def sound_pause(c):
    """The sound system's step (0x004E9A68) after main (tests/objects/startup_root_step.py): each pause asked for, held and
    let go, with effects on the aux buses, music machines, tracked sounds and an actor's sounds, nw::snd's calls answered
    and compared in order; the 3D sounds' settings by Link's +0x28; every null pointer it can read through."""
    startup_run.run(c, 'startup_sound_pause', sound_cases(), functions=SOUND_FUNCTIONS, dead=DEAD)


ENGINE_FUNCTIONS = FUNCTIONS[:5]
SOUND_FUNCTIONS = FUNCTIONS[5:]
# The buttons held and Start just pressed, with nothing in the way.
RESET = ['rzput hold 6800', 'rkput trig 800', 'rkput s10 0', 'rkput home 0 0', 'rkput busy 0', 'rkput e25 0']
ENGINE, ROOT = 'rkstep 0', 'rkstep 2'


@test('startup_root_step', sources=startup_run.SOURCES + ME)
def root_step(c):
    """The engine singleton's step (0x0014AC44) and the root task's whole (0x004EC9F8) after the whole start (tests/objects/
    startup_root_step.py): the save data's step; the soft reset with each button held and pressed or not, and each thing
    that keeps it off; the race it ends, by each of its nine ends; every null pointer it can read through."""
    N = FIRST_START_BASE
    MUSIC, HELD = None, ['rzput o60 1']   # the scene asked for, or refused by the scene object
    C = [['rzput e23 1', ENGINE, ROOT, ROOT]]
    C += [HELD + RESET + ['rzput hold %x' % h, 'rkput trig %x' % t, ENGINE] for h, t in
          ((0x6000, 0x6000), (0x4800, 0x800), (0x2800, 0x800), (0x6800, 0), (0x6800, 0xFFFF97FF), (0x6800, 0x4000),
           (0x6800, 0x2000), (0xFFFFFFFF, 0x800))]
    C += [HELD + RESET + x + [ENGINE] for x in (
        ['rkput s10 1'], ['rkput home 0 0'], ['rkput home 3 0'], ['rkput home 0 1'], ['rknull home'], ['rknull screens'],
        ['rkput busy 0'], ['rkput busy 5'], ['rkput busy 5', 'rkput home 1 1'], ['rknull thread', 'rzput 9c0 0'], ['rkput e25 1'], ['rkput e25 2'], ['rzput e28 0'])]
    C += [HELD + RESET + ['rkrace %s 1' % r, ENGINE] for r in
          ['%x 100 0 40' % k for k in range(10)] +
          ['2 ffffffff ffffffff 40', '2 ffffffff 0 40', '2 40 ffffffff 40', '2 40 0 100', '2 40 0 40', '2 80000000 0 1', '2 0 0 80000000',
           'a 100 0 40', 'ff 100 0 40']]
    C += [['rkrace %x 100 0 40 1' % k, 'rkrend 1'] for k in (9, 2)]   # ended with none on, which the soft reset never asks
    C = [(NORMAL, N + x, None) for x in C]
    C += [(NORMAL, N + RESET + [s], MUSIC) for s in (ENGINE, ROOT)]
    C += [(NORMAL, N + HELD + RESET + ['rkrace %x 100 0 40 0' % k, ENGINE], 'notported@' + at) for k, at in enumerate(
        ('171c1c', '1720d0', '1720d0', '171f08', '1718c8', '1721f4', '171d64', '171d64', '171d64'))]
    C += [(NORMAL, N + x, 'fault@' + at) for at, x in (
        ('14ac4c', ['rknull engine', ROOT]), ('4c4118', ['rknull save', ENGINE]), ('25d438', ['rzput 9c0 4', ENGINE]), ('14ac7c', ['rknull small', ENGINE]),
        ('14ac88', ['rknull input', ENGINE]), ('14ad00', RESET + ['rknull sound', ENGINE]), ('4e9a6c', ['rknull sound', ROOT]))]
    startup_run.run(c, 'startup_root_step', C, functions=ENGINE_FUNCTIONS, start=N)
