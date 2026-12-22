"""The room behind the title and the file select (src/game/common/file_select_room.cpp; docs/title-scene.md, "The room behind"),
against the original in Unicorn ('rtitle', tests/objects/startup_title.py)."""
import os
import struct
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_select import BASE, ENDED, MADE as BUSY, SLOT, T, put, run, saved  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_startup import _ran, _w  # noqa: E402

ME = ['tests/differential/' + f for f in ('test_file_select_room.py', 'test_file_select.py', 'test_startup.py', 'test_game_ui_setup.py',
                                          'test_layout_build.py')]
MADE = BUSY + T('put busy 0', 'put kind 0')   # the world is made on its way to a room; here it is there, and the map has its kind
STATES = 7
ROOM = ((0x320, 'fault@29c86c'), (0x3A0, 'fault@29c8a8'), (0x3F0, 'fault@10bee4'))   # too little for each table, and for the names
STORY = (0x69, 0xD2, 0x134, 0x19A, 0x1FE)   # the event flags the six lists of rooms start at, but for the first
LISTS = (((0, 0x11), (0, 0x1A)), ((0, 0x11), (0, 0x1A), (0, 0x14)), ((0, 0x11), (0, 0x1A)), ((0, 0x11), (0, 0x18), (0, 0x14), (0, 0xF)),
         ((0, 0x11), (0, 0x18), (0, 0x14), (0, 0xD), (0, 1), (0, 6), (0, 0xF)),
         ((0, 0x11), (1, 0x11), (0, 0x18), (0, 0x14), (0, 0xD), (0, 1), (0, 6), (0, 0xF)))


def f(x):
    return '%x' % struct.unpack('<I', struct.pack('<f', x))[0]


def path(frames, at):
    return 'put path %s %s' % (f(frames), f(at))


def story(*reached):
    return ['put story %x %x' % (flag, i in reached) for i, flag in enumerate(STORY, 1)]


def shown(first, rooms):
    return 'put shown %x %x ' % (first, len(rooms)) + ' '.join('%x %x' % r for r in rooms)


NEW_FLAGS = put(SLOT[1] + 0x40, *[0] * 0x80)   # a file with no event flag set
RINGS = [(first, count) for first in (0, 1, 9) for count in (0, 1, 2, 9, 10)]


def rooms(count, n=0x40):
    return [(i % 3, n + i) for i in range(count)]


# Bounds the function's own code has met by then.
INNER = 'the ring\'s own bound checked again: the place is under the count'
WAIVE = (
    _w('the ring of the drawn list\'s places has room for 20, and the lists\' own counts, in the code, end at 8',
       (0x0029C174, 'held')) +
    _w('every list has a room or more', (0x0029C164, 'held')) +
    _w('the ring starts at its first place and never gets to its twentieth', (0x0029C194, 'held'), (0x0029C1FC, 'held'),
       (0x0029C208, 'held')) +
    _w('a place drawn of `left` is 0 or more and under it', (0x0029C1C8, 'held'), (0x0029C1D0, 'held'), (0x0029C1D8, 'held')) +
    _w(INNER, (0x0029C274, 'held'), (0x0029C278, 'held')))
HANDLERS = 'every handler is a plain function: the table at 0x006A49D0 the constructor copies has no virtual one'
ROOM_WAIVE = (
    _w('a member\'s address, never null', (0x0029C7BC, 'failed'), (0x0029C7C0, 'failed')) +
    _w('the ring\'s room for ten, set just before', (0x0029C7F8, 'held'), (0x0029C808, 'held'), (0x0029C050, 'held')) +
    _w('the constructor\'s own number of states, 7', (0x0029C890, 'held'), (0x0029C89C, 'held'), (0x0029C8B4, 'held'), (0x0029C8EC, 'held')) +
    _w('`bit + 1 <= 0`, the bit from 0x00120B44, whose own code ends in a halfword\'s read (0x00120B4C): 0 to 0xFFFF', (0x0029C4DC, 'held')) +
    _w('the static\'s guard (0x00100174) answers 0 only when another thread made the object since its byte was read', (0x0029C648, 'held')) +
    _w('the fader started is the set\'s fifth (vtable 0x006EAB10), whose own slot +0x08, 0x005394DC, answers yes to this type',
       (0x0029C680, 'failed')) +
    _w(HANDLERS, (0x0066BD54, 'failed'), *_ran(0x0066BD58, 0x0066BD60), (0x0066BD74, 'failed'), *_ran(0x0066BD78, 0x0066BD80),
       (0x0066BE18, 'failed'), *_ran(0x0066BE1C, 0x0066BE24), (0x0066BE38, 'failed'), *_ran(0x0066BE3C, 0x0066BE44)))
FUNCTIONS = [
    (0x0029C760, 0x0029CB6C - 0x0029C760), (0x0029B930, 0x6C), (0x0029BCE4, 0x24), (0x0029BD08, 0x80), (0x0029BF74, 0x34), (0x0029BFA8, 0x20),
    (0x0029BFC8, 0x40), (0x0029C008, 0xA0), (0x0029C0A8, 0x10), (0x0029C3C4, 0x14), (0x0029C3D8, 0x48), (0x0029C420, 0x10),
    (0x0029C430, 0x15C), (0x0029C594, 0x34), (0x0029C5C8, 0x180), (0x0066BD18, 0x144), (0x0051D5CC, 0x24), (0x00122670, 0x14)]


@test('title_room', sources=startup_run.SOURCES + ME)
def title_room(c):
    """The room behind: made with the scene, too little room for each part of it included; its seven states, from the title's
    wait to the main game asked for, from one room to the next behind the files, and with a file chosen; each state's frame at
    every count and with the world still busy; the machine on states made up; and the event flags the shown room gives."""
    flow = T('slot 64', path(100.0, 99.5), 'slot 64', 'slot 64', path(100.0, 0.0), 'slot 64', ENDED, 'slot 64', 'slot 64') + ['rzstate']
    again = T('to 3', 'slot 64', ENDED, *['slot 64'] * 5, 'put busy 1', 'slot 64', 'slot 64', 'put capture 3 3 1', 'put busy 0', 'slot 64', 'slot 64',
              path(100.0, 101.0), *['slot 64'] * 8)
    chosen = T('put step 4', 'to 4', 'slot 64', ENDED, 'slot 64', 'rto 5', *['coverframe 1', 'slot 64'] * 20, 'put busy 1', *['slot 64'] * 6,
               'put busy 0', 'slot 64', *['coverframe 1', 'slot 64'] * 26)
    cases = [(NORMAL, MADE + ops, None) for ops in (flow, again, chosen)]
    # every state entered and stepped at each count; the world busy or not; the picture in place or not
    cases.append((NORMAL, MADE + T(ENDED, *[o for s in range(STATES) for o in ['put capture 0 0 1', 'rto %x' % s] + [
        'rexec %x %x' % (s, n) for n in (0, 1, 2, 3, 4, 0x7FFFFFFF, 0x80000000, 0xFFFFFFFF)]]), None))
    cases.append((NORMAL, MADE + T('put step 4', *[o for s in (4, 6) for b in (0, 1, 0xFF) for n in (2, 3) for k in (3, 4) for o in (
        'put step %x' % k, 'put busy %x' % b, 'put capture 3 3 1', 'put fast 1', 'rto %x' % s, 'rexec %x %x' % (s, n))]), None))
    # the camera's tour: none, short of its end, at it, past it, not a number; for each step and state of the scene
    ends = ['put path ffffffff 0', path(1.0, 0.5), path(1.0, 1.0), path(1.0, 2.0), 'put path 7fc00000 0', 'put path 3f800000 7fc00000']
    cases.append((NORMAL, MADE + T(*[o for e in ends for k in (3, 4, 0xFF) for s in (3, 4) for o in (
        'to %x' % s, 'put step %x' % k, 'rto 1', e, 'rexec 1 5')]), None))
    cases.append((NORMAL, MADE + T(*[o for s in range(5) for o in ('to %x' % s, 'rto 0', 'rexec 0 0')]), None))
    # the title's wait with the black fader at work already, and with a cover in the set's list
    cases += [(NORMAL, MADE + ops + T(ENDED, 'rexec 1 0', 'rexec 1 1') + ['rzstate'], None) for ops in (['fsbusy 5 1'], ['fslist 1'])]
    # the tour begun again, with a path and with none
    cases.append((NORMAL, MADE + T(path(3.0, 2.0), 'again', 'put path ffffffff 40000000', 'again'), None))
    # the cover's end told while it holds: the state goes on only between its coming in and its last held frame
    cases.append((NORMAL, MADE + T('rto 5', *[o for a in (0, 1, 20) for h in (0, 1, 2) for o in (
        'rto 5', 'put coverat %x %x 14 0' % (a, h), 'rexec 5 0')]), None))
    # its machine: a state with an exit handler, one with no enter handler, both; a logger with a name to tell, and none
    cases.append((NORMAL, MADE + T(*['rchange %x %x %s' % (a, b, how) for a in range(STATES) for b in range(STATES) for how in ('x', 'n', 'xn')],
                                   'rchange ff 1 n'), None))
    cases += [(NORMAL, MADE + T('rchange ' + w), 'notported@10beb4') for w in ('0 1 l', '2 4 xl', '0 7 l', '1 8 l')]
    # the shown room's flags alone: rooms of the table and not, with the story at each part
    places = [(0, 0x11), (0, 0x1A), (1, 0x11), (0, 1), (0, 6), (1, 1), (0, 0x3F), (2, 0x11), (-1, -1)]
    cases.append((NORMAL, MADE + T(*[o for p in range(6) for o in story(*range(p + 1)) + ['place %x %x' % (k & 0xFF, n & 0xFFFFFFFF) for k, n in places]],
                                   'put slot 0', 'place 0 11', 'put slot 2', 'place 0 11', 'put slot 1') + [NEW_FLAGS] + T(
                                       'place 0 11', 'place 1 11', *story(1), 'put lose c', 'place 0 11'), None))
    # entered: the listener told of the events, for the first time or again; and with the room's own kind
    cases.append((NORMAL, BASE + saved(1, 0, 0x11) + T('make', 'slot 28', 'put kind 0', 'slot 60', 'slot 60'), None))
    # too little room: for each of its tables, for its names
    cases += [(NORMAL, BASE + saved(1, 3, 5) + ['rfill %x' % n] + T('make'), stop) for n, stop in ROOM]
    # what each reads through null when it is not there
    cases.append((NORMAL, MADE + ['fsnone 5'] + T(ENDED, 'rexec 1 0'), 'fault@14a36c'))
    stops = [(['put lose 4', 'rexec 1 0'], 'fault@51d5cc'),
             (['put lose 4', 'rexec 4 3'], 'fault@29bd50'), (['put lose 4', 'rexec 6 3'], 'fault@29c094'), (['put lose 5', 'slot 60'], 'fault@29bd94'),
             ([ENDED, 'put lose 0', 'rexec 1 0'], 'fault@14a368'), (['put lose b', 'rexec 4 3'], 'fault@29bd24'), (['put lose b', 'rexec 6 3'], 'fault@29c024'),
             (['put lose 6', 'rto 2'], 'fault@12e714'), (['put lose 7', 'rto 3'], 'fault@12e710'), (['put step 3', 'put lose 7', 'rexec 4 3'], 'fault@12e79c'), (['put lose e', 'rto 2'], 'fault@111a68'), (['put lose 9', 'rto 2'], 'fault@29c114'),
             (['put lose 9', 'place 0 11'], 'fault@29c4c0'), (['put link 0', 'rto 1'], 'fault@1dbe44'), (['put lose f', 'place 0 11'], 'fault@29c448')]
    cases += [(NORMAL, MADE + T(*ops), stop) for ops, stop in stops]
    cases.append((NORMAL, BASE + saved(1, 3, 5) + T('make', 'put lose 5', 'slot 28'), 'fault@29c43c'))
    cases += [(NORMAL, MADE + T(*ops), stop) for ops, stop in ((['put slot 3', 'place 0 11'], 'ours@29c4c0'), (['put slot 3', 'rto 2'], 'ours@29c114'))]
    run(c, 'title_room', cases, functions=FUNCTIONS, waive=ROOM_WAIVE)


@test('title_room_pick', sources=startup_run.SOURCES + ME)
def title_room_pick(c):
    """The next room behind the files picked at random (0x0029C0B8), the generator's seed fixed: from each of the six lists the
    story opens, one after another until each has been through several times; with rooms shown before in the ring of ten, from
    any place of it, full or not; and with every room of the list shown already."""
    cases = []
    for part, places in enumerate(LISTS):
        ops = story(*range(part + 1)) + ['put seed %x' % (0x1234 + part), 'put at 0 11']
        cases.append((NORMAL, MADE + T(*ops, *['rto 2'] * 24), None))
        # every room shown, the last of them the one to leave out; and all but one
        for k, now in enumerate(places):
            ops = story(part) if part else story()
            ops += [o for s in range(3) for o in ('put seed %x' % (s + 16 * k), shown((k + s) % 10, places), 'put at %x %x' % now, 'rto 2')]
            ops += [o for s in range(3) for o in ('put seed %x' % (s + 7), shown(s, places[:k] + places[k + 1:]), 'put at %x %x' % now, 'rto 2')]
            cases.append((NORMAL, MADE + T(*ops), None))
    # the parts of the story out of order: the latest one counts
    cases.append((NORMAL, MADE + T(*[o for r in ((5,), (1, 4), (3,), (2, 3), (1,), ()) for o in story(*r) + ['put seed 99', shown(0, []), 'rto 2']]), None))
    # the ring at each place and fill
    cases.append((NORMAL, MADE + T(*story(5), *[o for a, n in RINGS for o in ('put seed %x' % (a * 16 + n), shown(a, rooms(n)), 'rto 2')]), None))
    # the numbers alike and the kinds not
    cases.append((NORMAL, MADE + T(*[o for s in range(6) for o in ('put seed %x' % s, shown(9, [(1, 0x11), (2, 0x1A), (0, 0x12)]), 'rto 2')]), None))
    run(c, 'title_room_pick', cases, functions=[(0x0029C0B8, 0x2F8)], waive=WAIVE)


LINK_FUNCTIONS = [(0x001DBE44, 0x9C), (0x003879AC, 0x50), (0x004CDA94, 0xC), (0x003673F4, 0x68), (0x0036746C, 0x58), (0x0036720C, 0x11C),
                  (0x00367328, 0xC8), (0x00367324, 4), (0x003673F0, 4), (0x0012E708, 0x34), (0x0012E794, 0x24)]


@test('title_room_parts', sources=startup_run.SOURCES + ME)
def title_room_parts(c):
    """What the room behind uses: its cover of a color, made ready with each color, for no frames and for many, on the set's
    list and not, its frames to the end and destroyed; the screen's picture taken and let go in each state; Link put
    somewhere with the lights of the areas there; the events listened to."""
    colors = [0, 1, 2, 3, 0xFFFFFFFF]
    cases = [(NORMAL, MADE + T(*[o for k in colors for a, h, z in ((1, 1, 1), (0, 2, 3), (3, 0, 2), (2, 1, 0), (0, 0, 0)) for add in (0, 1) for o in (
        'cover %x %x %x %x %x %x' % (a, h, z, k, k & 3, add), 'coverframe 8')]), None),
             (NORMAL, MADE + T('cover 14 2 14 2 1 1', 'coverframe 30', 'cover 10003 10001 10002 0 3 1', 'coverframe 8', 'cover 3 2 1 1 2 0',
                               'coverframe 1', 'put coverat 2 2 2 1', 'coverframe 3', 'put coverat 2 2 2 0', 'coverframe 7'), None),
             (NORMAL, MADE + T('covergone'), None), (NORMAL, MADE + T('cover 1 1 1 0 1 1', 'cover 1 1 1 0 1 1', 'covergone'), None)]
    # the set's list says it has one already, and this cover is not on it
    cases.append((NORMAL, MADE + ['fslist 1'] + T('cover 1 1 1 0 0 1', 'cover 1 1 1 0 0 1', 'covergone'), None))
    cases.append((NORMAL, MADE + T(*[o for s in range(5) for x in range(5) for o in (
        'put capture %x %x 1' % (s, x), 'grab 0', 'put capture %x %x 1' % (s, x), 'grab 1', 'put capture %x %x' % (s, x), 'fadeaway')]), None))
    at = ' '.join(f(x) for x in (1000.0, -3.1, 1e-3))
    cases.append((NORMAL, MADE + T('putlink %s 1234' % at, *[o for n in (3, 1, 0) for o in ('put areas %x' % n, 'putlink %s ffffffff' % at)],
                                   'put areas 3', 'putlink 7fc00000 7f800000 80000000 0', 'putlink 0 0 0 1'), None))
    cases.append((NORMAL, MADE + T('put heard 0 0', 'listen', 'listen', 'put heard 1 0', 'listen', 'put heard 1 1', 'listen'), None))
    stops = [(['put lose 0', 'cover 1 1 1 0 1 1'], 'fault@3672d8'), (['put lose 0', 'covergone'], 'fault@36748c'),
             (['put lose 6', 'grab 1'], 'fault@12e714'), (['put lose 6', 'fadeaway'], 'fault@12e7a0'), (['put link 0', 'putlink %s 0' % at], 'fault@1dbe44'), (['put link 2', 'putlink %s 0' % at], 'fault@1dbe5c'),
             (['put lose d', 'putlink %s 0' % at], 'fault@1dbe88'), (['put lose c', 'listen'], 'fault@10f1dc')]
    cases += [(NORMAL, MADE + T(*ops), stop) for ops, stop in stops]
    run(c, 'title_room_parts', cases, functions=LINK_FUNCTIONS, waive=_w(
        'the loop\'s own bound checked again', (0x001DBEA0, 'failed'), (0x001DBEA4, 'held'), (0x001DBEA8, 'failed')))
