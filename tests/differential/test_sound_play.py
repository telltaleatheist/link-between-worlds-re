"""A link's sounds started, stepped and stopped (src/game/effect/sound_play.cpp, docs/effects.md, "The sounds that
go") against the original in Unicorn after main: made-up sounds' files with every mark a call and a slot's call can
have, names there and not, and the player's own file. tests/objects/sound_play_read.py has the operations."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects'), os.path.join(_HERE, '..', '..', 'tools')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import link_file  # noqa: E402
import szs_reader  # noqa: E402
import startup_run  # noqa: E402
import test_effect_links as links  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import NORMAL, bits  # noqa: E402
from test_startup import POPEN  # noqa: E402

ME = ['tests/differential/test_sound_play.py', 'tests/differential/test_effect_links.py', 'tests/differential/test_startup.py',
      'tests/differential/test_stage_file.py', 'tests/objects/link_file.py', 'tests/objects/ptcl_file.py',
      'tests/objects/byaml_file.py', 'tools/szs_reader.py', 'tools/dump_check.py']


def user(groups=(), slots=(), calls=(), slot_calls=()):
    """link_file.sound_user with every word the step reads of a call ('number', 'r20', 'r28', 'r30' pairs of floats,
    'r38' a pair of halfwords, 'held', 'follows') and of a slot's call ('start', 'end', 'fade', 'r1c', 'r24', 'r2c',
    'r34'); a range not given is what the made-up sounds play at: volume and pitch 1, the rest 0."""
    inner = link_file.sound_user(groups, slots, calls, slot_calls)

    def build(shared, name):
        b = bytearray(inner(shared, name))
        at = 0x3C + 0xC * (len(groups) + len(slots))
        ranges = (('r20', 0x20, '<2f', (1.0, 1.0)), ('r28', 0x28, '<2f', (1.0, 1.0)), ('r30', 0x30, '<2f', (0.0, 0.0)),
                  ('r38', 0x38, '<2h', (0, 0)))
        for i, c in enumerate(calls):
            p = at + 0x44 * i
            struct.pack_into('<I', b, p, c.get('number', i))
            for key, off, form, default in ranges:
                struct.pack_into(form, b, p + off, *c.get(key, default))
            struct.pack_into('<3B', b, p + 0x40, c.get('held', 0), c.get('follows', 0), c.get('b42', 0))
            if c.get('b42'):   # the two numbers are the file's own
                struct.pack_into('<I', b, p + 0xC, c['key0'])
                struct.pack_into('<I', b, p + 0x14, c['key1'])
        at += 0x44 * len(calls)
        ranges = (('r1c', 0x1C, '<2f', (1.0, 1.0)), ('r24', 0x24, '<2f', (1.0, 1.0)), ('r2c', 0x2C, '<2f', (0.0, 0.0)),
                  ('r34', 0x34, '<2h', (0, 0)))
        for j, c in enumerate(slot_calls):
            p = at + 0x3C * j
            struct.pack_into('<2i', b, p + 0x10, c.get('start', 0), c.get('end', -1))
            struct.pack_into('<h', b, p + 0x1A, c.get('fade', -1))
            for key, off, form, default in ranges:
                struct.pack_into(form, b, p + off, *c.get(key, default))
        return bytes(b)
    return build


# The groups: one call each but for 'many', whose calls differ by their two numbers. Calls: 0 plain, 1 held, 2 follows
# with a delay and a named place, 3 a place no call names, 4 to 7 'many'.
CALLS = [{'id': 5, 'sound': 'x'}, {'id': 6, 'held': 1, 'follows': 1},
         {'id': 7, 'follows': 1, 'r38': (2, 0), 'r20': (0.5, 0.0), 'r28': (2.0, 0.0), 'r30': (0.25, 0.0), 'place': 'Hand'},
         {'id': 8, 'place': 'Nowhere'},
         {'id': 9, 'b42': 1, 'key0': 1, 'key1': 2}, {'id': 10}, {'id': 11, 'material': 'Ground'}, {'id': 12, 'option': 'Option_1'}]
GROUPS = [('follow', 2, 2), ('held', 1, 1), ('many', 4, 7), ('plain', 0, 0), ('spot', 3, 3)]
# A slot's calls by their places; the slots are sorted by name. Flags: 1 once, 4 follows, 8 held, 0x10 by its own number.
ONE = dict(called=3, flags=0)          # 'plain' through its group
SLOT_CALLS = [
    ONE,                                                          # 0: 'a'
    dict(called=5, flags=0x10, fade=8), dict(called=6, flags=0x18, end=9, fade=0),           # 1, 2: 'b', own numbers
    dict(called=1, flags=8, start=2, end=6, fade=3), dict(called=0, flags=0, start=3, end=5, fade=4),   # 3, 4: 'c'
    dict(called=2, flags=1, start=1), dict(called=3, flags=4, start=2),                      # 5, 6: 'c'
    dict(called=2, flags=0, start=0), dict(called=2, flags=0x1C, start=0, r34=(3, 0), r1c=(0.5, 0.0), r24=(0.5, 0.0),
                                           r2c=(0.5, 0.0)),                                  # 7, 8: 'd'
    dict(called=0x99, flags=0x10, r34=(0, 0)),                    # 9: 'e'
    dict(called=0xFFFFFFFF, flags=0x10),                          # 10: 'n', no sound
    dict(called=4, flags=0),                                      # 11: 'f', a place its owner has not
]
SLOTS = [('a', 0, 0), ('b', 1, 2), ('c', 3, 6), ('d', 7, 8), ('e', 9, 9), ('empty', 1, 0), ('f', 11, 11), ('n', 10, 10)]
USERS = [('Thing', user(GROUPS, SLOTS, CALLS, SLOT_CALLS))]
PLAIN = [('Plain', user(GROUPS, [('a', 0, 0)], [{'id': 5}] * 8, [ONE]))]
MUTE = [('Mute', user(GROUPS, [], CALLS, []))]
BAD = [('Bad', user(GROUPS, [('g', 0, 0)], CALLS, [dict(called=9, flags=0)]))]

FUNCTIONS = [(0x0010F9AC, 0x19c), (0x00110080, 0x4c), (0x001100CC, 0x4c), (0x00110118, 0xc4), (0x001101DC, 0x68),
             (0x00110244, 0x68), (0x00110318, 0x6c), (0x001108B0, 0xd8), (0x00110988, 0x138), (0x00110AC0, 0x2c),
             (0x00110AEC, 0x58), (0x00110EE8, 0xb8), (0x00110FA0, 0x68), (0x001118B8, 0x40), (0x004A6354, 0x1bc),
             (0x004A6784, 0x48), (0x004A67CC, 0x7c), (0x004A6DE0, 0x60), (0x004A6E40, 0x1e0), (0x004A7058, 0x16c),
             (0x004A71C4, 0xf0), (0x005819C8, 0x40), (0x0019A364, 0x28), (0x0019A4D4, 0x1d8), (0x0029788C, 0x60),
             (0x002978EC, 0x10),
             (0x004A6694, 0x68)]


# Branch directions the code itself rules out
NULL = 'no link has been read through at 0x0010F9AC before the original asks whether there is one'
HAS = 'the handle was found holding a sound just before, and nothing between takes it out'
READY = ('a start given a holder answers true only for a sound whose preparing answered 0 (0x0019A020, 0x001E0364), so the '
         'start 0x004A7058 asked for leaves its number 0 and a sound in the handle')
SHORT = 'the loop before leaves a length of 0x40000 or less on the only way here (0x0019A544 to 0x0019A560)'
ONCE = 'the guard of a static was just tested not set, and there is one thread to set it'
WAIVED = {(0x0010F9C8, 'held'): NULL, (0x004A6EC8, 'held'): HAS, (0x004A6EDC, 'failed'): HAS, (0x004A6EEC, 'failed'): HAS,
          (0x004A6EFC, 'failed'): HAS, (0x004A6F64, 'failed'): HAS, (0x004A6F74, 'failed'): HAS, (0x004A6F84, 'failed'): HAS,
          (0x004A70F8, 'failed'): READY, (0x004A70FC, 'run'): READY, (0x004A7100, 'run'): READY, (0x004A7104, 'run'): READY,
          (0x004A7108, 'run'): READY, (0x004A7128, 'held'): READY, (0x004A713C, 'failed'): HAS, (0x004A714C, 'failed'): HAS,
          (0x004A715C, 'failed'): HAS, (0x0019A564, 'failed'): SHORT, (0x0019A5E0, 'held'): ONCE}

MATRIX = ' '.join(bits(v) for v in (1, 0, 0, 10, 0, 1, 0, 20, 0, 0, 1, 30))


def world(data, name, places=(), lookups=()):
    """A made-up sound world with `data` as the file of sounds' links, and a link of the user `name`."""
    return (links.MADE_UP + links.files(links.FILE, data) + ['jheap 80000', 'lnsys 1', 'lnread'] +
            [POPEN % 0xFFFFFFFF, 'sring 1', 'ssnd 0 0 1', 'sinfo 4000002 0 0', 'sworld 0', 'sactor 1 1 0 0 7',
             'sid x 5', 'slab x', 'sapos 0 3f800000 40000000 40400000', 'lk_new', 'lk_table 0', 'lk_owner 0'] +
            ['lk_place %s %s' % (p, MATRIX) for p in ('Hand',) + tuple(places)] + list(lookups) +
            ['lk_link %s 2 0 0' % name])


def start(users=USERS):
    return world(link_file.sounds(users), users[0][0])


def players_links():
    """The player's own file of sounds' links, where the game finds it: in the boot archive of the dump's region."""
    boot = szs_reader.open_dump(os.environ['ALBW_DUMP']).open_szs('US/RegionBoot.szs')
    return boot.read(boot.find('World/Sound/Slink.bin'))


def players_users(data, count):
    """From the player's own link file, by the layout of docs/effects.md: `count` sounds' users spread through it that
    have slots, each as (its name, its slots' names, the places its calls name, the sounds it names)."""
    word = lambda at: struct.unpack_from('<I', data, at)[0]
    text = lambda at: data[at:data.index(0, at)].decode('ascii')
    n = word(0xC)
    shared = 0x10 + 4 * n
    found = []
    for i in range(n):
        at = word(0x10 + 4 * i)
        _, _, name, groups, slots, calls, slot_calls = struct.unpack_from('<7I', data, at)
        if not slots or not calls:
            continue
        own = at + 0x3C + 0xC * (groups + slots) + 0x44 * calls + 0x3C * slot_calls
        names = own if word(own) else shared
        listed = [text(names + word(at + 0x3C + 0xC * (groups + k))) for k in range(slots)]
        first = at + 0x3C + 0xC * (groups + slots)
        places = sorted({text(shared + word(first + 0x44 * k + 0x3C)) for k in range(calls)} - {''})
        sounds = {text(names + word(first + 0x44 * k + 0x18)) for k in range(calls)}
        first += 0x44 * calls
        sounds |= {text(names + word(first + 0x3C * k + 0xC)) for k in range(slot_calls)
                   if data[first + 0x3C * k + 0x18] & 0x10}
        found.append((text(shared + name), listed, places, sorted(sounds - {''})))
    return found[::max(1, len(found) // count)][:count]


@test('startup_sound_play', sources=startup_run.SOURCES + ME)
def sound_play(c):
    """A link's sounds by name: 0x0010F9AC (and 0x00110318, 0x00110118, 0x00110AC0, 0x00110080, 0x001100CC,
    0x001101DC, 0x00110244, 0x00110AEC, 0x001108B0, 0x00110988, 0x00110FA0, 0x00110EE8, 0x001118B8), 0x004A6784 (and
    0x004A6354, 0x004A67CC, 0x004A6E40, 0x004A7058, 0x004A71C4, 0x005819C8, 0x0019A4D4, 0x0019A364, 0x0029788C,
    0x002978EC) and 0x004A6DE0: every library call in order with what it is given, the links' lists and played calls,
    the entries, the sound objects and their positions."""
    cases = []

    def case(*ops, stop=None, began=None):
        cases.append((NORMAL, (began or start()) + list(ops), stop))

    play = lambda name, frame=0, how=0, k=0: 'lk_play %x %s %x %x' % (k, name, frame & 0xFFFFFFFF, how)
    step = lambda n=1, k=0: ['lk_step %x' % k] * n
    frames = lambda k, l, *f: [x for n in f for x in ('lk_frame %x %x %x' % (k, l, n & 0xFFFFFFFF), 'lk_step %x' % k)]
    # Each name, said and stepped until what it starts is started; names there are not; no link
    for name in ('a', 'b', 'c', 'd', 'e', 'empty', 'n', 'aa', 'z', '0', '-'):
        case(play(name), *step(5), 'lk_end 0')
    case(play('zz'), *step(), play('a'), play('zz'), *step(3))
    case('lk_nolink', stop='fault@10f9ac')
    # One name after another on a list: what goes is stopped over its frames or left; on two lists at once
    for first in ('a', 'b', 'c', 'd'):
        for then in ('a', 'b', 'zz'):
            case(play(first), *step(5), play(then), *step(4), play(first, 0, 1), *step(2), play(then, 0, 1), *step(2))
    # A name said at each frame about its calls' starts and ends
    for frame in (-1, 0, 1, 2, 3, 5, 6, 9, 10):
        case(play('c', frame), *step(3), play('b', frame), *step(3))
    # Frames going by: the list's frame written as the animation does is what the step reads ('lk_play' sets it), so the
    # name said again with a later frame and an earlier one
    case(play('c', 0), *step(2), play('c', 4), *step(3), play('c', 1), *step(3), play('c', 8), *step(2))
    # The sound gone from its handle; the handle held on by the sound; a held one asked for again
    case(play('a'), *step(3), 'lk_entry 0 sound 0', *step(2))
    case(play('b'), *step(4), 'lk_entry 0 sound 0', 'lk_entry 1 sound 0', *step(3))
    case(play('d'), *step(6), 'lk_entry 1 sound 0', *step(3))
    # Prepared and not yet started: the answers, and gone while waiting
    case('ssnd 1 0 1', play('a'), *step(3), 'ssnd 0 0 1', *step(2))
    case('ssnd 1 0 1', play('a'), *step(), 'lk_entry 0 sound 0', *step(2))
    case('ssnd 1 0 1', play('b'), *step(3))
    case('ssnd 0 0 0', play('a'), play('b', 0, 1), *step(3))
    # A delay counted down, one below nothing
    case(play('a'), 'lk_entry 0 delay 3', *step(6))
    case(play('a'), 'lk_entry 0 delay ffffffff', *step(3))
    case(play('a'), 'lk_entry 0 delay 80000000', *step(3))
    # A state no step knows, and one over; held for some steps
    for v in (0, 4, 5):
        case(play('a'), 'lk_entry 0 state %x' % v, *step(2))
    case(play('b'), *step(3), 'lk_entry 0 hold 3', 'lk_entry 1 hold ffffffff', *step(5))
    # The object asked again when it has one; an actor's marks on its sounds (not while it plays it; its own stopped)
    case(play('a'), *step(3), 'lk_entry 0 state 1', *step(3))
    for marks in (1, 2, 4, 8, 0x40000000):
        case('psup 5 %x' % marks, play('a'), *step(3), play('a', 0, 1), *step(3))
    case('psup 5 8000', 'pskind 0 2 3', play('a'), *step(3))
    # Its kind's own sound: the entry answers to both names
    own = startup_run.startup_soundcmd.startup_placed_sound.kind_name(startup_run.arm_original.code_bin_path().read_bytes(), 1)
    case('sid x_%s 21' % own, 'psup 5 8000', 'pskind 0 2 3', play('a'), *step(3))
    # The owner with no actor, or an actor of another class
    case('lk_owner ffffffff', play('a'), *step(3), 'lk_end 0')
    case('lk_owner 0', 'sactor 0 1 0 0 8', 'lk_owner 1', play('a'), *step(3))
    # The sounds' two numbers: each call of 'many' in turn, and neither
    for one, two in ((0xFFFF, 0xFFFF), (1, 0xFFFF), (0, 0xFFFF), (0xFFFF, 1), (7, 9)):
        case('lk_link Thing 1 0 0', 'lk_set 1 %x %x' % (one, two), play('d', 0, 0, 1), *step(3, 1))
    # Where it is: a named place, a place there is not, a position, the matrix
    case('lk_link Thing 1 0 1 %s %s %s' % (bits(4), bits(5), bits(6)), play('a', 0, 0, 1), *step(3, 1), play('d', 0, 0, 1), *step(3, 1))
    case(play('d'), *step(4))
    # The entries: a number that wraps, the search from anywhere, a full pool, none
    case('lk_serial ffffffff', play('b'), *step(3))
    case('lk_cursor ff', play('b'), *step(3))
    case('lk_count 1', play('b'), *step(3), play('a', 0, 1), *step(3))
    case('lk_count 0', play('a'), *step(2))
    case('lk_entry 0 taken 1', 'lk_entry 1 taken 1', play('a'), 'lk_entry 0 taken 0', 'lk_entry 1 taken 0', *step(2))
    # No sound object to take
    case(*['soget ffffffff'] * 0x60, play('a'), *step(3))
    # A filter over the pool: refusing, not, gone again
    case('lk_filter 1', play('a'), *step(2), 'lk_filter 0', play('b'), *step(4), 'lk_filter ffffffff', *step())
    case('ssnd 1 0 1', 'lk_filter 0', play('a'), *step(3))
    # A link whose byte +0x38 is set: no entry is made, a sound object is taken each time it would be asked
    case('lk_link Thing 1 1 0', play('a', 0, 0, 1), *step(2, 1), play('b', 0, 0, 1), *step(2, 1), play('a', 0, 0, 1))
    # The link's end with sounds going, held and not
    case(play('b'), play('a', 0, 1), *step(4), 'lk_end 0')
    case(play('d'), 'lk_end 0')
    # The frames go by: each held or once call at, inside and past its frames, forward and back
    for name in ('b', 'c', 'd'):
        case(play(name), *frames(0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 9, 10, 20), *frames(0, 0, 2, 0), *frames(0, 0, -1, 3))
        case(play(name, -1), *frames(0, 0, 5, 5, 1, 9, 9, 2))
        case(play(name, 7), *frames(0, 0, 1, 2, 3))
    # A link with no lists, a user with no slots, one whose calls name no place
    case('lk_link Thing 0 0 0', 'lk_step 1')
    case(play('a'), *step(3), began=start(MUTE))
    case(play('a'), *step(3), began=start(PLAIN))
    # A link whose byte is set, with calls to stop
    case('lk_link Thing 1 1 0', play('c', 0, 0, 1), play('a', 0, 0, 1))
    case('lk_link Thing 1 1 0', 'lk_add 1', 'lk_hold 1')
    # made up: a start with neither record, one with only a call's, the mark given back with no object
    case('lk_add 0', 'lk_hold 0', 'lk_giveback')
    case(*['lk_fill %x %x' % (a, b) for a in (0, 1) for b in (0, 1)])
    # made up: entries of the other modes (the call's record alone says whether it is held and follows), prepared
    # ones, and one with no sound object
    for mode in (0, 1, 4):
        for call in (0, 1, 2):
            case(play('b'), *step(3), 'lk_entry 0 mode %x' % mode, 'lk_entry 0 call %x' % call, *step(2), 'lk_end 0')
    for sound in ((), ('lk_entry 0 sound 0',)):
        case(play('a'), *step(3), 'lk_entry 0 state 2', *sound, *step(2))
    case(play('a'), *step(3), 'lk_entry 0 state 2', 'lk_entry 0 object 0', *step(2))
    # A link at a position that moves once its sounds go: the ones whose call follows are placed again, the others not
    at, on = ' '.join(bits(v) for v in (1, 2, 3)), ' '.join(bits(v) for v in (4, 5, 6))
    for name in ('c', 'd'):
        case('lk_link Thing 1 0 1 ' + at, play(name, k=1), *frames(1, 0, 0, 1, 2, 3, 4), 'lk_move ' + on, *step(3, 1))
    # A held sound whose hold is refused
    case(play('b'), *step(3), 'lk_entry 0 sound 0', 'ssnd 1 0 1', 'lk_entry 0 hold 2', *step(3))
    # No sound object, with no actor
    case('lk_owner ffffffff', *['soget ffffffff'] * 0x60, play('a'), *step(3))
    # An actor of another class in the table, and names longer than the start keeps
    case('sactor 0 1 0 0 8', 'lk_table 1', 'lk_owner 1', play('a'), *step(3))
    case('slab ' + 'a' * 80, play('a'), *step(3))
    case('slab ' + 'a' * 0x40001, play('a'), *step(3))
    # The sound of an effect's name: each group by its two numbers, no such group, under a filter and on a link whose
    # byte is set
    for name in ('plain', 'follow', 'held', 'many', 'none'):
        case('lk_named 0 ' + name, *step(3), 'lk_named 0 ' + name, *step(2), 'lk_end 0')
    for one, two in ((1, 0xFFFF), (0xFFFF, 1), (7, 9)):
        case('lk_set 0 %x %x' % (one, two), 'lk_named 0 many', *step(3))
    case('lk_filter 1', 'lk_named 0 plain', 'lk_filter 0', 'lk_named 0 plain', *step(2))
    case('lk_link Thing 1 1 0', 'lk_named 1 plain', 'lk_named 1 none', *step(2, 1))
    # What the original reads past: a group there is not
    case(play('g'), stop='fault@10fc34', began=start(BAD))
    case(play('a', 0, 2), stop='ours@10f9f4')
    case(play('f'), *step(2), stop='fault@4a7220')
    case('lk_named 0 spot', *step(3), stop='fault@4a7220')
    case(play('a'), *step(3), 'lk_entry 0 state 2', 'lk_entry 0 part 0', *step(), stop='fault@19a6b0')
    # The player's own file: users from all through it, their slots' names said and stepped
    data = players_links()
    users = players_users(data, 8)
    c.check(len(users) == 8, "the player's link file: %d users with slots" % len(users))
    for name, slots, places, sounds in users:
        # the made-up archive numbers the sounds it names; 'lnaudio' gives the audio manager the player they are
        # asked of
        audio = (['sid %s %x' % (s, 0x1000010 + i) for i, s in enumerate(sounds)] +
                 ['lk_keep', 'lnaudio yes', 'lk_back'])
        said = [op for i, slot in enumerate(slots[:12]) for op in [play(slot, 0, i & 1)] + step(2)]
        case(*said, play(slots[0], 30), *step(3), 'lk_end 0', began=world(data, name, places, audio))
    startup_run.run(c, 'startup_sound_play', cases, functions=FUNCTIONS, waive=WAIVED)
