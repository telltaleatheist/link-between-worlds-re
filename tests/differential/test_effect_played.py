"""An effect looked for, started, stepped and ended by a link's names (src/game/effect/effect_played.cpp, docs/effects.md, "An effect by
its name") against the original in Unicorn after main, on made-up files: a slot of a link's user played from a frame, its lists
stepped to others, and what goes on ended. An effect's emitters, its own step and the sounds are answered on both sides and noted
('lnreal'); every byte of the links, of every entry ever started and of the counters is compared. tests/objects/links_read.py has the operations."""
import os
import random
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import link_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_effect_links import MADE_UP, files  # noqa: E402
from test_stage_file import NORMAL, bits  # noqa: E402

ME = ['tests/differential/test_effect_played.py', 'tests/differential/test_effect_links.py', 'tests/differential/test_stage_file.py',
      'tests/objects/link_file.py', 'tests/objects/ptcl_file.py', 'tests/objects/byaml_file.py']
FUNCTIONS = [(0x0010F958, 24), (0x0010F970, 60), (0x0010FD9C, 740), (0x001102AC, 108), (0x001107D8, 112), (0x00110848, 104),
             (0x00110DF0, 248), (0x00111008, 108), (0x00111188, 288), (0x001112A8, 100), (0x0011130C, 148), (0x001113A0, 288),
             (0x00111C58, 592), (0x0035229C, 12), (0x003522A8, 520), (0x004A1860, 396), (0x004A1F20, 172), (0x003524B0, 252), (0x004A1CC8, 20),
             (0x004A66FC, 20)]

LONG = 'A_name_that_is_longer_than_the_room_a_sound_is_looked_for_with_which_is_sixty_three'
G, O, L = {'material': 'Ground'}, {'option': 'Option_3'}, {'light': 'FieldLight'}
S = {'set': 'ends', 'b37': 2}
CHOICE = [S, {**S, **G}, {**S, **O}, {**S, **L}, {**S, **G, **O}, {**S, **O, **L}, {**S, **G, **L}, {**S, **G, **O, **L}, {**S, 'material': 'Soil'}]
CALLS = CHOICE + CHOICE[::-1] + [
    {'set': 'ends', 'b37': 0}, {'set': 'goes on', 'b37': 1}, {'set': 'and on', 'b37': 2}, {'b37': 1}, {**S, 'material': 'Soil', 'b3a': 1}, S, {'b37': 0}]
GROUPS = sorted([('Zero', 24, 24), ('Best', 9, 17), ('Choice', 0, 8), ('Gone', 3, 2), ('Kind0', 18, 18), ('Kind1', 19, 19), ('Kind2', 20, 20), ('Lost', 22, 22),
          (LONG, 23, 23), ('Pair', 3, 4), ('Unset', 21, 21)])
GROUPS.append(('', 24, 24))   # a call goes by the last group it is in
# (group, name, +4, from, to, once)
VALUES = [('Kind0', '', 0, 0, 10, 0), ('Kind1', '', 7, 2, 6, 0), ('Kind2', '', 0, 5, 5, 0), ('Choice', '', 9, 3, 0x7FFFFFFF, 1),   # Act
          ('Kind1', '', 7, 0, 20, 0), ('Best', '', 0, 1, 3, 1), ('Unset', '', 9, 0, 8, 0),                                       # Bend
          ('Lost', '', 0, 0, 4, 0), ('Gone', '', 0, 0, 4, 0), ('Nobody', '', 5, 0, 4, 0), (LONG, '', 5, 0, 4, 1),                # Crash
          ('Pair', '', 5, -3, 2, 1), ('Kind2', '', 0xFFFFFFFF, 4, 9, 0)]                                                     # Dive
SLOTS = [('Act', 0, 3), ('Act2', 0, 3), ('Bend', 4, 6), ('Crash', 7, 10), ('Dive', 11, 12), ('Empty', 5, 4), ('Mixed', 2, 8), ('Zed', 12, 12)]
NAMES = [s[0] for s in SLOTS]
MIXED = link_file.user(CALLS, GROUPS, VALUES, SLOTS)
PLACES = [{'set': 'no such', 'place': 'Nowhere'}, {'set': 'no such either', 'place': 'x' * 70}, {'set': 'ends', 'place': 'y' * 254}, {'place': 'Hand'}]
WRONG = link_file.user(PLACES, [('First', 0, 3)], [('First', 'Nobody', 0, 0, 5, 0)], [('S', 0, 0)])
USERS = [('Acts', MIXED), ('CommonUser', link_file.user()), ('Calls', link_file.user(CALLS[:1], [('First', 0, 0)])),
         ('Slots', link_file.user(CALLS[:1], [], VALUES[:4], SLOTS[:1])), ('Wrong', WRONG), ('Wrong_' + 'w' * 70, WRONG),
         ('Zone', link_file.user([{'set': 'ends', 'b32': 1}], [('First', 0, 0)]))]
READY = files(link_file.effects(USERS)) + ['jheap 40000', 'lnsys 1', 'lnread', 'lnplaces Hand 1', 'lnaudio yes', 'lnreal', 'lnemit 0 5 1',
                                           'lnemit 1 6 2', 'lnemit 2 ffffffff 0', 'lnemit 3 0 ffffffff']
ONE = READY + ['lnmake 0', 'lnstart 0 Acts 0']
frame = lambda v: '%x' % (v & 0xFFFFFFFF)
play = lambda name, at=0.0, how=0, k=0: 'lnplay %x %s %s %x' % (k, name, bits(at), how)



TEXT = 'no text is longer than 0x40000 characters: a name of the file, one of three letters, one of at most 255 just written, or what is in 0x40 of room'
USER = 'with no user the function has read its +0x30 through null at its start (0x00111C6C)'
EL = 'three letters go into an empty room of 0x40, and the name after them goes to the end of what is there'
FIRST = 'a slot of a value its user does not have, one below 0 too, is refused: ours stops as it reads the file (0x004A2574)'
WORDS = 'the text "el_" and an empty one: not code'


DEAD = ([(0x111C9C, 'held'), *((a, 'run') for a in range(0x111D04, 0x111D34, 4)), (0x111D70, 'failed'), (0x111D7C, 'held')] +   # USER
        [(0x111DBC, 'failed'), (0x111DC0, 'run'), (0x111DC8, 'failed'), (0x111DCC, 'run'), (0x111E34, 'failed'), (0x111E38, 'run'), (0x111E40, 'failed'),
            (0x111E44, 'run'), (0x352334, 'failed'), (0x352338, 'run'), (0x352340, 'failed'), (0x352344, 'run'), (0x3523CC, 'failed'), (0x3523D0, 'run'),
            (0x3523D8, 'failed'), (0x3523DC, 'run'), (0x35241C, 'failed'), (0x352420, 'run'), (0x352428, 'failed'), (0x35242C, 'run')] +   # TEXT
        [(0x352358, 'held'), (0x3523F4, 'held'), (0x352474, 'failed')] + [(0x111EA0, 'run'), (0x3524A0, 'run')])   # EL, WORDS
WAIVE = [(0x10FE84, 'held')]   # FIRST


def drawn(seed):
    """What a thing may be asked for in a row: slots played and stepped, from any frame, with and without sounds."""
    r = random.Random(seed)
    sounds = seed & 1
    ops = list(ONE) + (['lnmake 1', 'lnstart 1 Acts 0'] if seed % 3 == 0 else []) + (['lngive 0 s'] if sounds else [])
    things = 2 if seed % 3 == 0 else 1
    if seed % 4 == 1:
        ops.append('lnpool %x %x' % (r.choice((2, 5, 9)), r.randrange(2)))
    if seed % 5 == 2:
        ops.append('lnnumber fffffff%x' % r.randrange(8, 16))
    for _ in range(60):
        k = r.randrange(things)
        n = r.random()
        if n < 0.35:
            ops.append(play(r.choice(NAMES + ['Nothing', 'Aa', 'Zz']), r.randrange(-4, 12) + r.choice((0.0, 0.75)), r.randrange(3), k))
        elif n < 0.75:
            ops += ['lnat %x %x %s' % (k, r.randrange(3), frame(r.randrange(-4, 12))), 'lnover ' + ' '.join('%x' % r.randrange(12) for _ in range(r.randrange(4))),
                    'lnstep %x' % k]
        elif n < 0.8:
            ops.append('lnunseen %x %x' % (k, r.randrange(2)))
        elif n < 0.86:
            ops.append('lnwhere %x %s' % (k, ' '.join(frame(r.choice((-1, 0, 1, 2, 3, 4, 5, 6))) for _ in range(3))))
        elif n < 0.9:
            ops.append('lnemit %x %x %s' % (r.randrange(4), r.randrange(3), frame(r.randrange(-1, 3))))
        elif n < 0.94:
            ops.append('lndone %x' % r.randrange(12))
        elif n < 0.97:
            ops.append('lnbegin %x %s' % (k, r.choice(GROUPS[:-1])[0]))
        else:
            ops += ['lnclose %x %x' % (k, r.randrange(3)) if n < 0.985 else 'lnreset %x' % k]
    return ops


@test('effect_played', sources=startup_run.SOURCES + ME)
def effect_played(c):
    cases = []

    def case(ops, stop=None):
        cases.append((NORMAL, MADE_UP + ops, stop))

    for seed in range(40):
        case(drawn(seed))
    # Every name there is and ones between, before and after them
    around = [a for n in NAMES for a in (n, n + 'a', n[:-1])] + ['0', 'zzz']
    case(ONE + [play(n) for n in around])
    groups = [a for g, _, _ in GROUPS for a in (g, g[:20] + '0', g[:3])] + ['0', 'zzz']
    case(ONE + ['lnbegin 0 ' + g for g in groups if 0 < len(g) < 0x20])
    # A ground, an option and a light that fit each call and none
    where = [(m, o, l) for m in (-1, 0, 1, 2, 3, 4) for o in (-1, 1, 2, 3, 4) for l in (-1, 0, 1, 2, 3)]
    for some in range(3):
        case(ONE + [o for w in where[some::3] for o in ['lnwhere 0 ' + ' '.join(frame(v) for v in w)] + ['lnbegin 0 ' + g for g in ('Choice', 'Best', 'Pair')]])
    # A slot stepped through, then back, frame by frame; one played over it that goes on with one of its values, itself, and none
    steps = [o for f in list(range(0, 12)) + [4, 3, 3, 0, 0x7FFFFFFF, -0x80000000, 0x7FFFFFFE] for o in ('lnat 0 0 ' + frame(f), 'lnstep 0')]
    for name in NAMES:
        case(ONE + [play(name)] + steps)
    case(ONE + [play('Act', 3.0), play('Bend', 2.0), play('Act', 4.0), play('Act', 4.0), play('Act2', 5.0), 'lnover 0 1 2 3 4 5 6 7', 'lnstep 0', play('Nothing'), 'lnstep 0'])
    # A link that is not seen; no emitters alive; the sound of a name, and of one that is too long
    case(ONE + ['lnunseen 0 1', 'lnwhere 0 0 ffffffff ffffffff'] + ['lnbegin 0 ' + g for g in ('Kind0', 'Kind1', 'Kind2', 'Unset', 'Lost')] + ['lngive 0 s', play('Crash'), play('Act'), 'lnbegin 0 Zero', 'lnpool t', 'lnbegin 0 Zero', play('Dive', 4.0)])
    # The entries: none free, no room for any, the last and the first
    case(ONE + ['lnpool 3 2'] + ['lnbegin 0 Kind0'] * 4 + ['lnover 1', 'lnstep 0'] + ['lnbegin 0 Kind0'] * 2 + ['lnpool 0 0', 'lnbegin 0 Kind0', 'lnpool ffffffff 0', 'lnbegin 0 Kind0'])
    case(ONE + ['lnnumber ffffffff', 'lnbegin 0 Kind0', 'lnbegin 0 Kind0'])
    # an entry that has gone to another since
    case(ONE + ['lnpool 1 0', play('Zed', 5.0), 'lnover 0', 'lnstep 0', play('Act', 0.0, 1), play('Nothing'), 'lnat 0 1 14', 'lnstep 0'])
    # Its thing's step: its clip's frame told to its first list, whether it is seen, and the sounds' step
    one = ['lngive 0 c 1 Act ' + bits(2.5), play('Act'), 'lngo 0']
    case(ONE + ['lngo 0', 'lngive 0 c 0 Act ' + bits(2.5), 'lngo 0', 'lngive 0 c ffffffff Act ' + bits(2.5), 'lngo 0'] + one +
         [o for a, b in ((0, 1), (1, 1), (1, 0), (2, 0xFE), (0xFF, 0xFF)) for o in ('lnseen 0 %x %x' % (a, b), 'lngo 0')] + ['lnseen 0 n', 'lngo 0'])
    case(ONE + ['lngive 0 s'] + one + [o for a, b in ((0, 0), (1, 0), (0, 1), (1, 1), (0, 0)) for o in ('lnpause %x %x' % (a, b), 'lngo 0')] +
         [o for off, v in ((0x3B, 0), (0x3C, 0), (0x3B, 1)) for o in ('lnset 0 %x %x' % (off, v), 'lngive 0 c 1 Act ' + bits(4.0 + v), 'lngo 0')])
    case(ONE + ['lngive 0 c 1 Act 7fc00000', 'lngo 0', 'lngive 0 c 1 Act 4f800000', 'lngo 0', 'lngive 0 c 1 Act ' + bits(-1.5), 'lngo 0'])
    case(READY + ['lnmake 0', 'lngo 0', 'lngive 0 s', 'lngo 0'])
    case(ONE + ['lngive 0 s', 'lnpause none', 'lngo 0'], 'fault@35257c')

    # What went wrong, noted among the counters: each kind, once a user and text, while there is room; none of a kind the user has a bit for
    wrong = ['lnmake 0', 'lnstart 0 Wrong 0', 'lnmake 1', 'lnstart 1 Wrong 0']
    case(READY + ['lncount 0'] + wrong + ['lnkinds 0 8', 'lnmake 2', 'lnstart 2 #5 0', 'lnmake 3', 'lnstart 3 Wrong 0'])
    case(READY + ['lncount 1'] + wrong)
    case(READY + ['lncount 1 0 - 1 Wrong 3 Wrong 3 Wrongs 3 Wron 2 Wrong'] + wrong)
    case(READY + ['lncount 0'] + wrong[:2] + ['lnkinds 0 ' + '%x' % (1 << 3), 'lncount 0', 'lnmake 2', 'lnstart 2 Wrong 0', 'lnkinds 0 20', 'lnmake 3', 'lnstart 3 Wrong 0'])
    case(READY + ['lnlist g', 'lncount 1', 'lnmake 0', 'lnstart 0 #5 0'])
    # one that has it already, with another kind, another user, and its own
    case(READY + ['lncount 1 1 Zone 5 Zon 5 Zoned', 'lnmake 0', 'lnstart 0 Zone 0', 'lnmake 1', 'lnstart 1 Zone 0'])
    case(ONE + ['lncount 0', 'lnpool 0 0', 'lnbegin 0 Kind0'], 'fault@111c6c')   # with no user
    for bad in (link_file.effects(USERS, magic=b'eflc'), link_file.effects(USERS, version=8)):
        case(['jheap 40000', 'lnsys 1', 'lncount 0', 'lnput e ' + bad.hex(), 'lnfind e Acts'], 'fault@111c6c')
    case(files(link_file.effects([('CommonUser', link_file.user(CALLS[:1], [('First', 0, 0)], [('First', '')], [('S', 0, 0)], version=8))])) + ['jheap 40000', 'lnsys 1', 'lncount 0', 'lnread'], 'fault@111c6c')

    # What it reads is not there
    case(ONE + [play('Act', 0.0, 0x100)], 'ours@10fe10')
    for user, at in (('Calls', 0x0010FFB4), ('Slots', 0x0010FE10)):
        case(READY + ['lnmake 0', 'lngive 0 s', 'lnstart 0 %s 0' % user, 'lnbegin 0 First', 'lnstep 0', 'lnset 0 3b 1', play('Act')], 'fault@%x' % at)
    for slot, at in (('Act', 0x0010FE00), ('Bend', 0x0010FDE8)):
        case(ONE + ['lnmake 1', 'lngive 1 e Acts', play(slot, k=1)], 'fault@%x' % at)
    case(ONE + ['lnpool x', 'lnbegin 0 Kind0'], 'fault@1112dc')
    case(ONE + ['lngive 0 s', 'lnby 0', 'lnbegin 0 Kind0'], 'fault@3522b8')
    startup_run.run(c, 'effect_played', cases, functions=FUNCTIONS, waive=WAIVE, dead=DEAD, start=MADE_UP)


@test('effect_fades', sources=startup_run.SOURCES + ME)
def effect_fades(c):
    """0x004A3788, an effect told to end with its emitters fading out, and 0x003521F0, the option a thing's effects and sounds are for."""
    cases = []
    begin = ['lnbegin 0 ' + g for g in ('Kind0', 'Kind1', 'Kind2', 'Zero', 'Unset')]   # sets 'ends', 'goes on', 'and on', none, none
    alive = ['lnemit %x 5 %x' % (i, n) for i, n in ((0, 1), (1, 7), (2, 1), (3, 1))]
    # each entry with its own number, twice; one of another number, below and above, and none
    cases.append((NORMAL, MADE_UP + ONE + alive + begin + [o for i in range(5) for d in (i + 2, i, 0, i + 1, i + 1) for o in ('lnfade %x %x' % (i, d),)] + ['lnfade n 1', 'lnfade 9 0', 'lnfade 9 1'], None))
    # sets that have gone to another effect since, or have no emitter alive
    for g, n in ((4, 1), (6, 1), (5, 0), (5, -1), (5, -0x80000000), (5, 0x7FFFFFFF)):
        cases.append((NORMAL, MADE_UP + ONE + alive + begin + ['lnemit %x %x %s' % (i, g, frame(n)) for i in range(4)] + ['lnfade %x %x' % (i, i + 1) for i in range(5)], None))
    # one that was begun unseen (bit 2 set), ended the other way first, and numbers past the last
    cases.append((NORMAL, MADE_UP + ONE + alive + ['lnunseen 0 1', 'lnnumber ffffffff'] + begin + ['lnfade 0 ffffffff', 'lnfade 1 1', 'lnfade 2 2', 'lndone 3', 'lnfade 3 3', 'lndone 0'], None))
    asked = ['lnoption 0 %x' % v for v in (0, 3, 0xFFFFFFFF, 0x80000000)]
    choice = ['lnbegin 0 Choice', 'lnoption 0 3', 'lnbegin 0 Choice']   # what fits is chosen by it
    cases.append((NORMAL, MADE_UP + READY + ['lnmake 0'] + asked + ['lngive 0 s'] + asked, None))
    cases.append((NORMAL, MADE_UP + ONE + asked + choice + ['lngive 0 s'] + asked, None))
    startup_run.run(c, 'effect_fades', cases, functions=[(0x004A3788, 100), (0x003521F0, 32)], start=MADE_UP)


# (scale, turn, move) of a call
SIZED = [(bits(1.0), (0.0, 0.0, 0.0), (0.0, 0.0, 0.0)), (bits(2.5), (0.5, -1.25, 3.0), (1.0, -20.0, 0.125)), (bits(-0.75), (0.0, 1.5707964, 0.0), (-3.0, 0.0, 7.0)),
         (bits(0.0), (0.1, 0.2, 0.3), (1.0, 2.0, 3.0)), ('7fc00000', (0.1, 0.2, 0.3), (1.0, 2.0, 3.0)), ('7f800000', (0.1, 0.2, 0.3), (1.0, 2.0, 3.0)),
         (bits(1e25), (0.1, 0.2, 0.3), (1e30, 2.0, 3.0)), (bits(1.0), (100.0, -100.0, 6.5), (float('nan'), 2.0, float('inf')))]
PUT_CALLS = [{'set': ('ends', 'goes on', 'and on')[i % 3], 'scale': int(s, 16), 'turn': [int(bits(v), 16) for v in t], 'move': [int(bits(v), 16) for v in m]} for i, (s, t, m) in enumerate(SIZED)]
PUT_CALLS.append({'b37': 1})   # with no set
PUT = link_file.user(PUT_CALLS + CHOICE, [('A', 0, 0), ('B', 1, 1), ('C', 2, 2), ('Choice', 9, 17), ('D', 3, 3), ('E', 4, 4), ('F', 5, 5), ('G', 6, 6), ('H', 7, 7), ('I', 8, 8), ('None', 3, 2)])
PUT_READY = (files(link_file.effects([('Acts', PUT), ('CommonUser', PUT)])) + ['jheap 40000', 'lnsys 1', 'lnread', 'lnaudio yes', 'lnreal'] +
             ['lnemit %x 5 1 %s %s' % (i, bits(1.5), bits(-2.0)) for i in range(4)])
AT_ODD = [bits(v) for v in (1.0, -2.5, 1e10, -1e30, 1e-40)] + ['80000000', '7f800000', 'ff800000', '7fc00000']


@test('effect_put_at', sources=startup_run.SOURCES + ME)
def effect_put_at(c):
    """0x004A2F38, an effect put at a place, and 0x004C8AFC, the CommonEffects' effect of a name started at one: every byte of the entries, of the
    links and of what its emitters are given."""
    cases = []
    here = 'lnmove %x ' + ' '.join(bits(v) for v in (10.0, -20.0, 30.5))
    alive = PUT_READY + ['lnmake 0', 'lnstart 0 Acts 0'] + ['lnbegin 0 ' + g for g in 'ABCDEFGHI']
    # Each call's own size, turn and move; odd places
    cases.append((NORMAL, MADE_UP + alive + [here % i for i in range(9)] + [here % i + m for i in (0, 8) for m in (' 1', ' 85', ' ffffffff')], None))
    cases.append((NORMAL, MADE_UP + alive + ['lnmove %x %s' % (i, ' '.join(v if k == j else bits(4.0) for j in range(3))) for i in (0, 1) for v in AT_ODD for k in range(3)], None))
    # a set that has gone to another since or has no emitter alive, an effect that is over, an entry never started
    for g, n in ((4, 1), (6, 1), (5, 0), (5, -1), (5, -0x80000000), (5, 0x7FFFFFFF)):
        cases.append((NORMAL, MADE_UP + alive + ['lnemit %x %x %s' % (i, g, frame(n)) for i in range(4)] + [here % i for i in range(3)], None))
    cases.append((NORMAL, MADE_UP + alive + ['lndone 1', here % 1, 'lnfade 2 3', here % 2, here % 20], None))
    # The CommonEffects': with a place and a size, each or none; a ground and an option that a call fits; a name there is not, none, and one with no calls
    where, large = ' p ' + ' '.join(bits(v) for v in (1.0, 2.0, -3.0)), ' s ' + ' '.join(bits(v) for v in (0.5, 4.0, 2.0))
    ops = ['lncommon %s 0 0%s' % (g, m) for g in 'ABC' for m in (where, '', large, where + large, where)]
    cases.append((NORMAL, MADE_UP + PUT_READY + ops, None))
    cases.append((NORMAL, MADE_UP + PUT_READY + ['lncommon Choice %x %x%s' % (g, v, where) for g in (0, 1, 2, 5, 0xFFFFFFFF) for v in (0, 1, 3, 0xFFFFFFFF)], None))
    cases.append((NORMAL, MADE_UP + PUT_READY + ['lncommon - 1 2' + where + large, 'lncommon Nothing 1 2' + where, 'lncommon None 1 3' + where + large, 'lncommon A 0 0', 'lnpool 0 0', 'lncommon A 0 0' + where], None))
    cases.append((NORMAL, MADE_UP + PUT_READY + ['lnpool 1 0', 'lncommon A 0 0' + where, 'lncommon B 0 0' + large, 'lnnumber ffffffff', 'lncommon C 0 0' + where], None))
    # with no CommonEffects, and one with no link
    for more, at in ((where, 0x4C8B30), (where + large, 0x4C8B30), (large, 0x4C8B58), ('', 0x4C8B80)):
        cases.append((NORMAL, MADE_UP + PUT_READY + ['lnbare c', 'lncommon A 0 0' + more], 'fault@%x' % at))
    cases.append((NORMAL, MADE_UP + PUT_READY + ['lnbare l', 'lncommon A 0 0' + where + large], None))
    startup_run.run(c, 'effect_put_at', cases, functions=[(0x004A2F38, 0xD8), (0x004C8AFC, 0x13C)], start=MADE_UP,
                    # an effect it would end first, which is always none; the entry just started has the number it was started with
                    dead=[(0x004C8BE0, 'failed'), *((a, 'run') for a in range(0x004C8BE4, 0x004C8BF4, 4)), (0x004C8C20, 'held')])
