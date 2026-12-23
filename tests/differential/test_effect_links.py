"""The links to effects and sounds (src/game/effect/effect_links.cpp, sound_links.cpp, docs/effects.md, "The links") against the original in Unicorn
after main: the player's two files read (0x004C8C3C) and users of theirs started and ended, and made-up files for what they don't have.
tests/objects/links_read.py has the operations."""
import os
import struct
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import link_file  # noqa: E402
import ptcl_file  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_stage_file import ARCHIVES, NORMAL, bits  # noqa: E402

ME = ['tests/differential/test_effect_links.py', 'tests/differential/test_stage_file.py', 'tests/objects/link_file.py',
      'tests/objects/ptcl_file.py', 'tests/objects/byaml_file.py']

FUNCTIONS = [(0x004C8C3C, 0x174), (0x003529A0, 0x20), (0x004A20EC, 0x20), (0x003525AC, 0x33C), (0x0010DBBC, 0xA4), (0x005810A4, 0x114),
             (0x00581850, 0xD4), (0x00581048, 0x5C), (0x00564908, 0x74), (0x005648EC, 0x1C), (0x004A2650, 8), (0x004A2658, 0x50),
             (0x004A6CCC, 8), (0x004A6CD4, 0x50), (0x004A3968, 0x144), (0x004A27A4, 0x80), (0x004A25C8, 0x18), (0x004A2754, 0x50),
             (0x004A21EC, 0xC), (0x004A21F8, 0x3B0), (0x004A210C, 0xDC), (0x004A1BFC, 0xCC), (0x004A1D58, 0x1B8), (0x003529C0, 0x64),
             (0x0051E964, 8), (0x004A1D4C, 12), (0x004A1AE0, 12),
             (0x004A6848, 0x20), (0x004A6868, 0xC8), (0x004A6D68, 0x78), (0x004A6C38, 0x14), (0x004A72F4, 0x154), (0x004A6528, 0x3C),
             (0x004A6568, 0x12C), (0x004A6C10, 0x24), (0x004A693C, 0x220), (0x004A6B60, 0x2C), (0x004A6B8C, 0x84), (0x005817F0, 0x5C),
             (0x00581924, 0x94), (0x00352A28, 0xD0), (0x004A19EC, 0xE8), (0x004A1AD4, 12), (0x004A1B00, 0x9C), (0x004A1B9C, 0x60),
             (0x004A1FCC, 0xD4), (0x004A3700, 0x34), (0x004A3954, 0x14), (0x004A3AC4, 0x50), (0x004A3C5C, 0x6C), (0x004A7480, 0x54),
             (0x004A74D8, 0x50), (0x00544010, 0x74)]
MADE = 'the link is the one 0x004A3968 has just made, and all it was made with has been written through it'
FOUND = 'the user is one just read through'
WAIVE = [(0x004A3AA8, 'run'), (0x004A7444, 'run')]   # FOUND
TYPE = ("0x00581924 asks the audio manager's player for its type: the type's record is made on the first ask (0x00100174 answers not 0 then), and "
        'the player is always of that type')
DEAD = [(0x003527D8, 'failed'), (0x004A3AA4, 'failed'), (0x004A7440, 'failed'), (0x00581954, 'held'), (0x0058198C, 'failed')]   # MADE, FOUND, FOUND, TYPE

PLAYERS = ARCHIVES + ['eheap 200000', 'ehold', 'emake 1 1', 'r70a', 'jheap 60000']


def effect_file(**more):
    """Three sets: of emitters that end; of one that ends and one that never does; of one endless by its other word; none."""
    data = bytearray(ptcl_file.build([('ends', [0]), ('goes on', [0, 1]), ('and on', [2, 0]), ('nothing', [])],
                                     [{'tex': [('none', 0)] * 3} for _ in range(3)], [(1, 4, 1, 2)],
                                     [{'count': 3, 'colors': ('copy', 48), 'tex': 24}], **more))
    for n, entry, off in ((1, 1, 0x31C), (2, 0, 0x2CC)):
        listed, = struct.unpack_from('<I', data, 0x48 + 0x1C * n + 0x14)
        emitter, = struct.unpack_from('<I', data, listed + 8 * entry)
        struct.pack_into('<I', data, emitter + off, 0x7FFFFFFF)
    return 'efile ' + bytes(data).hex()


MADE_UP = ['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0', 'esys', effect_file(), 'eres 1 1', 'ehold', 'rtask 80000', 'r70a']


def files(effects, sounds=None):
    given = lambda path, data: 'jfile World/%s %s' % (path, 'none' if data is None else data.hex())
    return [given('Elink/Jack.bin', effects), given('Sound/Slink.bin', link_file.sounds(SOUNDS) if sounds is None else sounds)]


# A user with one of everything
CALLS = [{'set': 'ends', 'material': 'Ground', 'option': 'Option_3', 'light': 'FieldLight', 'pause': 'Default'},
         {'set': 'goes on', 'material': 'Soil', 'place': 'Hand', 'b30': 1, 'pause': 'Join_Dark'},
         {'set': 'and on', 'material': 'no such', 'option': 'no such', 'light': 'no such', 'pause': 'no such', 'place': 'Nowhere'},
         {'set': 'nothing', 'b30': 1}, {'set': 'no such', 'b32': 1}, {'set': 'ends', 'b3a': 1, 'b32': 2}, {'b32': 1, 'place': 'Hand'}]
FULL = link_file.user(CALLS, [('First', 0, 1), ('Second', 2, 2), ('Third', 3, 4), ('None', 3, 2), ('Fourth', 5, 6)],
                      [('Slot', 'Wind'), ('Slot', ''), ('Other', 'Nowhere')], [('Slot', 0, 1), ('Other', 2, 2), ('No value', 2, 1)], words=3)
CALLS_ONLY = link_file.user(CALLS[:3], [('First', 0, 2)])
EMPTY = link_file.user()
USERS = [('Full', FULL), ('Calls', CALLS_ONLY), ('Empty', EMPTY), ('Old', link_file.user(CALLS[:2], [('First', 0, 1)], slots=[('S', 0, -1)], version=8)),
         ('CommonUser', link_file.user([{'set': 'ends', 'b30': 1}], [('Only', 0, 0)]))]
USERS += [('Clean', link_file.user([dict(c, light='FieldLight') for c in CALLS[:2]], [('First', 0, 1)], [('Slot', 'Wind')], [('Slot', 0, 0)]))]
FILE = link_file.effects(USERS)
AT = ['lnplaces Hand 1 Wind 2', 'lnaudio yes']
# And for sounds: one with one of everything, by the file's names and by its own; one that never calls out; ones with nothing
SOUND_CALLS = [{'material': 'Ground', 'option': 'Option_3', 'sound': 'SE_A', 'place': 'Hand'},
               {'material': 'no such', 'option': 'no such', 'sound': 'SE_B', 'place': 'Nowhere'},
               {'material': 'Soil', 'option': 'Option_1', 'sound': 'SE_C', 'b42': 1}, {'id': 0x01000005}, {'sound': 'SE_none'}]
SLOT_CALLS = [{'sound': 'SE_A', 'flags': 0x10}, {'called': 1}, {'sound': 'SE_D', 'flags': 0x31, 'called': 0x01000007},
              {'sound': 'SE_none', 'flags': 0x7FFF}, {'called': 0}, {'sound': 'SE_B', 'flags': 0x10}]
PARTS = ([('First', 0, 1), ('None', 1, 0), ('Second', 2, 3)], [('Wait', 0, 1), ('Never', 0, -1), ('Walk', 2, 4)], SOUND_CALLS, SLOT_CALLS)
SOUNDS = [('Full', link_file.sound_user(*PARTS)), ('Calls', link_file.sound_user(*PARTS, own=True)),
          ('Silent', link_file.sound_user([('First', 0, 0)], [], [{'sound': 'SE_A', 'place': 'Hand'}])), 'Quiet', 'Empty', 'CommonUser']


@test('effect_links', sources=startup_run.SOURCES + ME)
def effect_links(c):
    cases = []

    def case(ops, stop=None, start=MADE_UP):
        cases.append((NORMAL, start + ops, stop))

    ready = files(FILE) + ['jheap 40000', 'lnsys 1', 'lnread'] + AT
    # The player's files, and users of theirs from first to last
    case(['lnread', 'lnfind e CommonUser', 'lnfind s CommonUser', 'lnfind e no', 'lnfind s no', 'lnback'], start=PLAYERS)
    for first in range(0, 592, 74):
        case(['lnread', 'lnanswer', 'lnworld 3'] + [o for k in range(4) for o in ('lnmake %x' % k, 'lnstart %x #%x 0' % (k, first + 19 * k))],
             start=PLAYERS)
    # and of the sounds' users, then ended: while links are stepped and while they are not
    for first in range(0, 336, 42):
        case(['lnread', 'lnanswer', 'lnaudio yes', 'lnrun %x' % (first // 42 & 1)] +
             [o for k in range(6) for o in ('lnmake %x' % k, 'lnstart %x $%x 1' % (k, first + 7 * k))] + ['lnend %x' % k for k in (2, 0, 5, 1, 4, 3)],
             start=PLAYERS)

    # What it reads is not there, or there is no room
    case(['jheap 40000', 'lnread none'], 'fault@4c8c48')
    for how, at in (('pool1', 0x004A2650), ('room1', 0x004A265C), ('pool2', 0x004A6CCC), ('room2', 0x004A6CD8)):
        case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lnread ' + how], 'fault@%x' % at)
    case(files(None) + ['jheap 40000', 'lnread'], 'fault@4c8cd4')
    case([files(FILE)[0], 'jfile World/Sound/Slink.bin none', 'jheap 40000', 'lnread'], 'fault@4c8d40')
    case(files(FILE) + ['jheap b0', 'lnsys 1', 'lnread'])
    case(files(FILE) + ['jheap 40000', 'lnsys 0', 'lnread'], 'fault@4a23ec')
    case(files(FILE) + ['jheap 40000', 'lnsys 2', 'lnread'], 'fault@564938')
    case(files(FILE) + ['jheap 40000', 'lnsys 3', 'lnread'])
    case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lncount 0', 'lnread'])
    # read until its files are full: every one of them the same
    case(files(FILE) + ['jheap 40000', 'lnsys 1'] + ['lnread'] * 18)

    # A thing's effects: each kind of user, in one heap, with what a caller gives and without
    case(ready + ['lnanswer', 'lnworld 7f', 'lnmake 0', 'lnstart 0 Full 0', 'lnstart 0 Full 0', 'lnmake 1', 'lnstart 1 Full 0 m 3',
                  'lnmake 2', 'lnstart 2 Full 0 p 4 s 5 18 7 1c 8', 'lnmake 3', 'lnstart 3 Calls 0', 'lnmake 4', 'lnstart 4 Empty 0',
                  'lnmake 5', 'lnstart 5 Nobody 0', 'lnmake 6', 'lnstart 6 Old 0'])
    case(ready + ['lnworld none', 'lnmake 0', 'lnstart 0 Calls 0 m 3 p 4'])
    # with a sounds' link there already: a link is made for one with no effects too
    case(ready + ['lnanswer', 'lnworld ff'] + [o for k, n in enumerate(('Full', 'Calls', 'Empty', 'Nobody')) for o in (
        'lnmake %x' % k, 'lngive %x s' % k, 'lnstart %x %s %x%s' % (k, n, k & 1, ' 18 12 1c 34' if k & 2 else ''))])
    # its states and its clips told, and what they are at called for
    one = bits(1.0)
    for more in (['lngive 0 t 1 3 a b c'], ['lngive 0 t 5 3 a b c'], ['lngive 0 t ff 3 a b c'], ['lngive 0 t 0 0 a'], 
                 ['lngive 0 c 0 Walk ' + one], ['lngive 0 c 2 Walk ' + bits(3.99)], ['lngive 0 c 1 Walk ' + bits(-1.5), 'lngive 0 t 2 3 a b c'],
                 ['lngive 0 c ffffffff Walk ' + one, 'lngive 0 s'], ['lngive 0 c 1 Walk 7f800000', 'lngive 0 s', 'lngive 0 t 0 1 a']):
        case(ready + ['lnanswer', 'lnmake 0'] + more + ['lnstart 0 Full 0'])
    # called for by name
    case(ready + ['lnanswer', 'lnmake 0', 'lnplay 0 Name 0 0', 'lngive 0 s', 'lnplay 0 Name %s 1' % one, 'lnstart 0 Full 0'] +
         ['lnplay 0 %s %s %x' % a for a in (('-', one, 0), ('Name', one, 2), ('x', bits(-2.75), 1), ('x', '7fc00000', 1), ('x', 'ff800000', 1),
                                            ('x', '4f000000', 1), ('x', '1', 0))] +
         [o for off, v in ((0x3B, 0), (0x3C, 0), (0x3B, 1)) for o in ('lnset 0 %x %x' % (off, v), 'lnplay 0 Name %s 0' % one)])

    # Each thing that is not ported
    for ops, at in ((['lnmake 0', 'lnstart 0 Full 0'], 0x0010F958), (['lnmake 0', 'lnstart 0 Silent 1', 'lnrun 1', 'lnend 0'], 0x004A1F20),
                    (['lnmake 0', 'lnstart 0 Calls 0', 'lnplays 0 e 3 n n 0', 'lnrun 1', 'lnset 0 3a 0', 'lnend 0'], 0x00110848),
                    (['lnmake 0', 'lnstart 0 Calls 0', 'lnemit 1 5 1', 'lnplays 0 e 3 n 1 5', 'lnreset 0'], 0x003F7FA0),
                    (['lnmake 0', 'lnstart 0 Silent 1', 'lnplays 0 s 3', 'lnend 0'], 0x004A6DE0),
                    (['lnmake 0', 'lnstart 0 Calls 0', 'lnbegin 0 First'], 0x00111008), (['lnjoint skin Hand 2'], 0x00564A78),
                    (['lnmake 0', 'lngive 0 s', 'lnplay 0 Name 0 0'], 0x0010F9AC), (['lnmake 0', 'lngive 0 s', 'lnstart 0 Calls 0'], 0x0010F9AC),
                    (['lnmake 0', 'lngive 0 c 1 Walk 0', 'lnstart 0 Calls 0'], 0x005229E8)):
        case(ready + ops, 'notported@%x' % at)
    case(ready + ['lncount 0', 'lnmake 0', 'lnstart 0 Calls 0'], 'notported@11130c')

    # The counters of a user's name stop as its part of the file is taken in, but while held
    for held in (0, 1):
        case(ready + ['lnanswer', 'lncount %x 1 Clean 1 Cleane 0 Clean 1 Clea 1 Clean 1 Full' % held, 'lnmake 0', 'lnstart 0 Clean 0'])

    # A thing's sounds, of each kind of user, with what a caller gives and without; and each made to go again
    sound = ready + ['lnanswer', 'lnworld 2']
    names = ('Full', 'Calls', 'Silent', 'Quiet', 'Nobody', 'Clean', 'Full', 'Calls')
    more = ['', ' m 3', ' p 4', ' s 5 18 7 1c 8', ' 18 7', ' 1c 8', ' m 3 p 4', '']
    case(sound + [o for k, n in enumerate(names) for o in ('lnmake %x' % k, 'lnstart %x %s 1%s' % (k, n, more[k]))] + ['lnplay 0 Name 0 2', 'lnplay 2 Name 0 2'])
    # with other answers from the sound archive, and none
    case(sound + ['lnaudio yes SE_A ffffffff SE_B 5 SE_none 1', 'lnmake 0', 'lnstart 0 Full 1', 'lnmake 1', 'lnstart 1 Full 1'])
    for how, stop in (('none', None), ('nodata', 'fault@57f264'), ('noplayer', 'fault@581994'), ('no', 'fault@581934')):
        case(sound + ['lnaudio ' + how, 'lnmake 0', 'lnstart 0 Full 1', 'lnmake 1', 'lnstart 1 Full 1'], stop)
    # a sound numbered 0 is looked up again each time: a user's own by its name, a slot's by what is written over that
    case(sound + ['lnaudio yes SE_C 0 SE_none 1', 'lnmake 0', 'lnstart 0 Full 1', 'lnmake 1', 'lnstart 1 Full 1'])
    case(sound + ['lnaudio yes SE_none 0', 'lnmake 0', 'lnstart 0 Full 1', 'lnmake 1', 'lnstart 1 Full 1'], 'fault@56d3e4')
    # the names' lists not there, and with nothing in them
    for name in 'MO':
        case(sound + ['lnlist ' + name, 'lnmake 0', 'lnstart 0 Full 1'])
        case(sound + ['lnlist %s 0' % name, 'lnmake 0', 'lnstart 0 Full 1'])
    # a link by itself: how many lists, where it is, in another heap
    case(sound + ['lnslink Full 1 1 0', 'lnslink Full 0 2 ff m 3', 'lnslink Fulle 0 0 1 p 4', 'jheap 20000', 'lnslink Full 0 1 0'])
    # nothing of one kind by the header's number, or below nothing; a user's sounds past the number of them
    odd = lambda **k: link_file.sounds([('Odd', link_file.sound_user(**k))])
    begin = lambda data: files(FILE, data) + ['jheap 40000', 'lnsys 1', 'lnread', 'lnanswer'] + AT + ['lnmake 0', 'lnstart 0 Odd 1']
    for n in (0, -1):
        case(begin(odd(calls=[], slot_calls=[], head={3: n, 4: n})))
        case(begin(odd(groups=[('First', 0, 1)], calls=[SOUND_CALLS[0], {'sound': 'SE_B'}], head={5: n} if n == 0 else {6: n})))
    # no room for a user, a link or its parts
    for room, stop in SOUND_ROOM:
        case(ready + ['jheap %x' % room, 'lnanswer', 'lnmake 0', 'lnstart 0 Full 1'], stop)
    for ops, stop in ((['lnrun none'], 'fault@352608'),):
        case(ready + ['lnanswer', 'lnmake 0'] + ops + ['lnstart 0 Full 1'], stop)
    case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lnread', 'lnmake 0', 'lnfiles s 0', 'lnanswer', 'lnstart 0 Full 1'])

    # What a link has going: a list closed, all of it reset, and the thing's end, with sounds and without
    going = ['lnemit 0 5 1', 'lnemit 1 5 0', 'lnemit 2 6 ffffffff', 'lnemit 3 ffffffff 7fffffff']
    plays = ['lnplays 0 e 7 0 0 5', 'lnplays 0 e 1 1 0 4', 'lnplays 0 e 2 1 1 5', 'lnplays 0 e 3 0 2 6', 'lnplays 0 e 4 2 3 ffffffff', 'lnplays 0 e 5 1 n 5']
    slots = ['lnslot 0 0 0', 'lnslot 0 1 1', 'lnslot 0 2 2']
    for sounds in (0, 1):
        began = sound + ['lnmake 0', 'lnstart 0 Full %x' % sounds, 'lnmake 1', 'lnstart 1 Full %x' % sounds] + going + plays
        if sounds:
            began += ['lnplays 0 s 2', 'lnplays 0 s 0', 'lnplays 1 s 4']
        case(began + ['lnslot 0 0 0', 'lnclose 0 0', 'lnslot 0 1 1', 'lnclose 0 1', 'lnclose 0 1', 'lnslot 0 2 2', 'lnclose 0 2', 'lnend 0'])
        case(began + slots + ['lnreset 0', 'lnreset 0', 'lnend 1'])
        for run in (0, 1):
            case(began + slots + ['lnrun %x' % run, 'lnend 0', 'lnend 1'])
            case(began + slots + ['lnrun %x' % run, 'lnset 0 3a 0', 'lnend 0', 'lnset 1 3b 0', 'lnset 1 3c 0', 'lnend 1'])
    case(sound + ['lnmake 0', 'lnstart 0 Calls 0', 'lnplays 0 e 0 n n 0', 'lnreset 0', 'lnplays 0 e 0 n n 0', 'lnclose 0 n'], 'fault@4a1a7c')
    # things of one name end in another order than they came, among others
    case(sound + [o for k, n in enumerate(('Full', 'Clean', 'Full', 'Calls', 'Full')) for o in ('lnmake %x' % k, 'lnstart %x %s 1' % (k, n))] +
         ['lnend %x' % k for k in (2, 3, 0, 4, 1)])
    # a link never set up: closed with no values, and ended while its thing is among no others
    case(sound + ['lnmake 0', 'lnstart 0 Full 0', 'lnmake 1', 'lngive 1 e Full', 'lnslot 1 0 1', 'lnclose 1 0', 'lnend 1', 'lnend 0'])
    case(sound + ['lnmake 0', 'lnend 0', 'lnmake 1', 'lnstart 1 Nobody 0', 'lnend 1'])
    case(sound + ['lnmake 0', 'lnstart 0 Full 0', 'lnrun none', 'lnend 0'], 'fault@352a54')
    # an effect started for good, and where a thing's own places are
    case(sound + ['lnmake 0', 'lnstart 0 Full 0 18 7 1c 8', 'lnbegin 0 First', 'lnbegin 0 Second', 'lnmake 1', 'lnstart 1 Silent 1', 'lnbegin 1 First'])
    case(sound + ['lnjoint none Hand', 'lnjoint plain Hand', 'lnjoint skin Hand 0', 'lnjoint skin Hand 5', 'lnjoint skin Hand', 'lnjoint bare Hand'])
    case(sound + ['lnjoint bare Hand 1'], 'fault@544068')

    # The names' lists not there
    for name in 'molg':
        case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lnread', 'lnlist ' + name, 'lnmake 0', 'lnstart 0 Calls 0'])
    # No room for a user, a link, its places or its values
    for room, stop in ROOM:
        case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lnread', 'jheap %x' % room, 'lnanswer', 'lnmake 0', 'lnstart 0 Full 0'], stop)

    # The same name in another heap is another user; a link by itself, in the current heap; a thing's link made again
    case(ready + ['lnanswer', 'lnlink Full 1', 'lnlink Full 0', 'jheap 20000', 'lnlink Full 0', 'lnmake 0', 'lnstart 0 Full 0', 'lnmake 1', 'lnstart 1 CommonUser 0'])
    case(ready + ['lnanswer', 'lnworld 0', 'lnmake 0', 'lnstart 0 Full 0', 'lnagain 0', 'lnstart 0 Calls 0', 'lnagain 0', 'lnstart 0 Nobody 0'])

    # What looks the names up: lists and tables of none, and below none
    for n in ('0', 'ffffffff'):
        case(files(FILE) + ['jheap 40000', 'lnsys 1'] + ['lnlist %s %s' % (k, n) for k in 'molg'] + ['lnread'])
        case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lnfiles e ' + n, 'lnfiles s ' + n, 'lnread', 'lnfind e Full', 'lnfind s Quiet'])
    sets = ['lnset2 %s %x' % (n, i) for n in ('ends', 'nothing', 'and on', 'no such') for i in range(3)]
    case(['jheap 40000'] + sets)
    for n in (0, -1):
        case(['run', 'eheap 100000', 'ecfg 80 100 80 2 8 0 0 1 0', 'esys', effect_file(set_count=n), 'eres 1 1'] + sets, start=['run'][:0])

    # Files that are not ones, before one that is
    put = lambda which, data: 'lnput %s %s' % (which, data.hex())
    wrong = [link_file.effects(USERS, magic=m) for m in (b'flke', b'eklf', b'efkl', b'eflc')] + [
        link_file.effects(USERS, version=8), link_file.effects([]), link_file.effects(USERS[1:])]
    case(['jheap 40000', 'lnsys 1'] + [o for data in wrong + [FILE] for o in (put('e', data), 'lnfind e Full')] + ['lnfind e Fulle', 'lnfind e Ful', 'lnfind e Calls'])
    wrong = [link_file.sounds(['Full'], magic=m) for m in (b'LNKS', b'SKNL', b'SLKN', b'SLNC')] + [
        link_file.sounds(['Full'], version=0x31), link_file.sounds([]), link_file.sounds(['Quiet'])]
    case(['jheap 40000', 'lnsys 1', 'lnfind s Full'] + [o for data in wrong + [link_file.sounds(['a', 'Quiet', 'Full'])]
                                                        for o in (put('s', data), 'lnfind s Full')] + ['lnfind s Quiet', 'lnfind s Fulle'])
    for which in 'es':   # more than there are places for
        case(['jheap 40000'] + [put(which, b'none' + bytes([i, 0, 0, 0])) for i in range(18)])
    for word in (1, 2, 3):   # nothing of one kind by the header's number, or below nothing
        for n in (0, -1):
            user = link_file.user(CALLS[:2], [('First', 0, 1)] if word != 1 else [], [('Slot', 'Wind')] if word != 3 else [], head={word: n})
            case(files(link_file.effects([('CommonUser', user)])) + ['jheap 40000', 'lnsys 1', 'lnread'])
    startup_run.run(c, 'effect_links', cases, functions=FUNCTIONS, waive=WAIVE, dead=DEAD, start=[PLAYERS, MADE_UP])


ROOM = [(0xF0, 'fault@10f1e4'), (0x130, 'fault@10f1e4'), (0x1B0, 'fault@10f1e4'), (0x1D0, 'fault@4a1a7c'), (0x230, 'fault@4a1e14'),
        (0x250, 'fault@4a1ed8'), (0x270, 'fault@4a1ed8'), (0x2B0, None)]
SOUND_ROOM = ([(n, 'fault@10f1e4') for n in range(0x100, 0x1C0, 0x20)] + [(0x1C0, 'fault@4a65e4'), (0x1E0, 'fault@4a6670'), (0x200, 'fault@4a65e4')] +
              [(n, 'fault@10f1e4') for n in range(0x220, 0x320, 0x20)] + [(0x320, 'fault@4a1a7c')])
