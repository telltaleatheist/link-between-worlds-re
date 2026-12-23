"""The links to effects and sounds (src/game/effect/effect_links.cpp, docs/effects.md, "The links") against the original in Unicorn
after main: the player's two files read (0x004C8C3C) and users of theirs started, and made-up files for what they don't have.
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
             (0x0051E964, 8), (0x004A1D4C, 12), (0x004A1AE0, 12)]
MADE = 'the link is the one 0x004A3968 has just made, and all it was made with has been written through it'
FOUND = 'the user is one just read through'
AFTER_STOP = 'what 0x003525AC does with the sounds\' link that 0x004A6848, not ported, would make'
WAIVE = [(at, 'run') for at in range(0x00352614, 0x00352690, 4)] + [(0x004A3AA8, 'run')]   # AFTER_STOP, FOUND
DEAD = [(0x003527D8, 'failed'), (0x004A3AA4, 'failed')]   # MADE, FOUND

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
    return [given('Elink/Jack.bin', effects), given('Sound/Slink.bin', link_file.sounds(['Quiet']) if sounds is None else sounds)]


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
FILE = link_file.effects(USERS)
AT = ['lnplaces Hand 1 Wind 2']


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
    case(files(FILE) + ['jheap 40000', 'lnsys 1', 'lncount', 'lnread'], 'notported@4a3c5c')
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
    for ops, at in ((['lnmake 0', 'lnstart 0 Full 1'], 0x004A6848), (['lnmake 0', 'lnstart 0 Full 0'], 0x004A19EC),
                    (['lnmake 0', 'lngive 0 s', 'lnplay 0 Name 0 0'], 0x0010F9AC), (['lnmake 0', 'lngive 0 s', 'lnstart 0 Calls 0'], 0x0010F9AC),
                    (['lnmake 0', 'lngive 0 c 1 Walk 0', 'lnstart 0 Calls 0'], 0x005229E8)):
        case(ready + ops, 'notported@%x' % at)
    case(ready + ['lncount', 'lnmake 0', 'lnstart 0 Calls 0'], 'notported@4a3c5c')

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


ROOM = [(0xF0, 'fault@10f1e4'), (0x130, 'fault@10f1e4'), (0x1B0, 'fault@10f1e4'), (0x1D0, 'fault@4a1e14'), (0x230, 'fault@4a1e14'),
        (0x250, 'fault@4a1ed8'), (0x270, 'fault@4a1ed8'), (0x2B0, None)]
