"""From the file taken to the main game asked for (docs/file-select.md, "To the game"), against the original in Unicorn ('rtitle',
tests/objects/startup_file_way.py), on the player's own layouts and messages: the save data's bytes, the write it asks for, the
faders and what the main game is left with. The Save thread's work is not run: its state is set by hand."""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects'))   # the helpers' folder

import startup_run  # noqa: E402
from check import test  # noqa: E402
from test_file_open import SOUNDS, calcs, finger, name  # noqa: E402
from test_file_select import BASE, COMMON, SLOT, STARTS, T, by_start, put, text, word  # noqa: E402
from test_file_way import HARD, ME as WAY, PRESSED, A  # noqa: E402
from test_game_ui_setup import NORMAL  # noqa: E402
from test_startup import _ran, _w  # noqa: E402

ME = WAY + ['tests/differential/test_file_open.py', 'tests/differential/test_file_start.py']
NAME, HARD_MARK, CHECKSUM, SECOND, FLAGS = 0xD60, 0xD76, 0xDFC, 0xE00, 0x1600
STATUS, DIRTY, LINK = 0x9C0, 0x4DD8, (0x4C, 0, 0x69, 0, 0x6E, 0, 0x6B, 0)
EMPTY, NAMED, PLAYED = 0, 1, 2

START = [(a, b - a) for a, b in ((0x29CD88, 0x29CF34), (0x29D004, 0x29D0A4), (0x2DFC88, 0x2DFCD0), (0x2DFF3C, 0x2DFF64))]
PARTS = [(a, b - a) for a, b in (
    (0x4C3F88, 0x4C4034), (0x19CDBC, 0x19CE50), (0x540270, 0x540288), (0x560AB8, 0x560C78), (0x370754, 0x3707B0),
    (0x37081C, 0x370A54), (0x4F01F4, 0x4F0200), (0x4F0230, 0x4F0240), (0x320DB0, 0x320E78), (0x5278B4, 0x527924))]   # a jump table between


def run(c, label, cases, **more):
    startup_run.run(c, label, [(NORMAL, ops, stop) for ops, stop in by_start(cases, STARTS)], start=STARTS, **more)


def wide(s):
    return tuple(s.encode('utf-16-le')) + (0, 0)


def file(i, kind, named=None, hard=0):
    """File i: its place, its name (none for an empty one) and its hard mode mark."""
    named = kind != EMPTY if named is None else named
    where = {EMPTY: (8, 0), NAMED: (8, 0), PLAYED: (3, 5)}[kind]
    return [put(SLOT[i], *word(where[0]), *word(where[1]), *word(0)),
            put(SLOT[i] + NAME, *(LINK if named else (0, 0))), put(SLOT[i] + HARD_MARK, hard)]


def saves(last, files, hard=0):
    """The save data filled with a pattern, so that every byte of it is the same on both sides, then the saves read."""
    ops = ['rzq bsfill', put(0x9B8, 0, 1, 0, 0), put(STATUS, 1, 0, 0, 0), put(DIRTY, *[0] * 12), put(COMMON + 4, *word(last)),
           put(HARD, hard)]
    for f in files:
        ops += f
    return ops


def go(last, files, hard=0, before=(), kind=3):
    """The scene from the start of the program to its list, with a Save thread to be asked. `kind`: that of the room behind's
    object as the scene begins, 3 for a last file that was played."""
    return (BASE + SOUNDS + saves(last, files, hard) + list(before) + T('make', 'slot 28', 'put kind %x' % kind, 'slot 60',
                                                                        'put cur 1', 'wthread 1') + PRESSED + T('wcalc 18'))


def on(status):
    """The write's state, as the Save thread would leave it."""
    return [put(STATUS, status, 0, 0, 0)]


# From the start pressed to the game asked for, looked at on the way: a new file's write held back by another work, then taken,
# then waited for while its status is over 1.
TAKEN = (T('wstart', 'wcalc 30', 'wstart', 'wcalc 4', 'wstart') + on(9) + T('wcalc 3', 'wstart') + on(1) + T('wcalc 1', 'wstart', 'wcalc 2',
         'wstart') + on(2) + T('wcalc 1', 'wstart') + on(1) + T('wcalc 1', 'wstart', 'wcalc 30', 'wstart'))


def open_and_start(new=False):
    """The file used last opened by A, and started by A: a new one's cursor is on its name, so by a finger on start."""
    return T(*calcs(A, 0x40)) + (T(*finger('cin 6', 0x40)) if new else T(*calcs(A, 0x40)))


START_WAIVE = (
    _w('the guard of sead\'s type information was just seen clear (0x0029CE40, 0x0029CECC): taking it cannot fail', (0x29CE58, 'held'),
       (0x29CEE4, 'held'))
    + _w('the fader set makes its faders 0 and 5 of the classes asked about: the type check answers yes', (0x29CE84, 'held'), (0x29CE90, 'held'), (0x29CF10, 'held'), (0x29CF18, 'held')))


def _scene_cases():
    """The scene from a file opened to the main game asked for, every calc compared: a file never saved, one named before and never
    played, played ones of each kind of place the loading picture and the place's check tell apart, one with no name, hard mode
    files, one made a hard mode one, with every other byte of the save a pattern. {part: cases}."""
    parts = {p: [] for p in ('files', 'places_first', 'places_rest', 'waits', 'faders')}
    cases = parts['files']
    new = [file(0, EMPTY), file(1, PLAYED), file(2, NAMED)]
    cases.append((go(0, new, kind=0) + open_and_start(new=True) + TAKEN, None))
    cases.append((go(2, new, kind=0) + open_and_start() + TAKEN, None))   # named, never played: still a new game
    cases.append((go(1, new) + open_and_start() + TAKEN, None))
    # a new file while hard mode is open, the choice made hard by hand (the choice itself is not ported)
    cases.append((go(0, new, 0, kind=0) + T(*calcs(A, 0x40), 'wset 234 1') + [put(HARD, 1)] + T(*finger('cin 6', 0x40)) + TAKEN, None))
    # hard mode files: one named before, one played
    hard = [file(0, NAMED, hard=1), file(1, PLAYED, hard=1), file(2, EMPTY)]
    cases.append((go(0, hard, 1, kind=0) + open_and_start() + TAKEN, None))
    cases.append((go(1, hard, 1) + open_and_start() + TAKEN, None))
    # each place: the three pictures, a kind not in the list (6) and past it (0x1b, -1), a number past the kind's maps, kind 8
    # number 1 and kind 0 number 0 (played), and each sign of the third word
    places = ((0, 0, 0), (1, 1, -4), (8, 1, 0x7FFF), (0x12, 0, 0x8000), (0x16, 0, -1), (0xD, 0, 0x7FFFFFFF), (0x1A, 0, -0x80000000),
              (6, 0, 1), (0x1B, 0, 0), (0xFFFFFFFF, 0, 0), (2, 0x7FFF, 0))
    for n, (kind, number, m08) in enumerate(places):
        at = [put(SLOT[1], *word(kind), *word(number), *word(m08))]
        parts['places_first' if n < 6 else 'places_rest'].append((go(1, [file(1, PLAYED) + at]) + open_and_start() + TAKEN, None))
    cases = parts['waits']   # what the way to the game waits for
    # no name: given one, by the game's own code
    cases.append((go(1, [file(1, PLAYED, named=False)], before=T('wrealname')) + open_and_start() + TAKEN, None))
    # the engine left with no scene of its own, then given it back; a next scene that pauses this one
    cases.append((go(1, new) + open_and_start(new=False) + T('put cur 0', 'wstart') + on(1) + T('wcalc 3', 'wstart', 'put cur 1', 'wcalc 2',
                                                                                             'wstart'), None))
    cases.append((go(1, new) + T(*calcs(A, 0x40), 'put m22 1', *calcs(A, 0x40)) + TAKEN, None))
    # while the room behind is not at rest, and the world is busy, the game is not asked for
    cases.append((go(1, new) + T(*calcs(A, 0x40), 'wpad 1', 'wcalc 1', 'wpad 0', 'rto 1', 'wcalc 30', 'wstart', 'put busy 1', 'rto 1',
                                 'wcalc 4', 'wstart', 'put busy 0', 'wcalc 40', 'wstart'), None))
    cases = parts['faders']
    # the black fader not to be had as the file is taken: a fade is running; it keeps the times it had
    cases.append((go(0, new, kind=0) + T(*calcs(A, 0x40), *finger('cin 6', 0)) + ['fsbusy 1 2'] + T('wcalc 40', 'wstart') + ['fsbusy 1 0']
                  + TAKEN, None))
    # the loading fader not to be had for a played file: no picture is chosen
    cases.append((go(1, new) + T(*calcs(A, 0x40)) + ['fsbusy 1 2'] + T(*calcs(A, 0x40), 'wstart') + ['fsbusy 1 0'] + TAKEN, None))
    # the fader's type information set up already: both kinds of file
    cases.append((go(1, new) + T('wguard') + open_and_start() + T('wstart'), None))
    cases.append((go(0, new, kind=0) + T('wguard') + open_and_start(new=True) + T('wstart'), None))
    # the step that asks for the game, made up, with the room behind not at rest
    cases.append((go(1, new) + T('rto 2', 'put step 4', 'wcalc 1', 'wstart'), None))
    # the holder of the screens destroyed, as the scene's heap going does
    cases.append((go(1, new) + T('wdrop'), None))
    cases.append((go(1, new) + T('wdrop 1'), None))
    return parts


# file_start_scene in parts. Only the faders' cases, with two of the others run again, go every way of the functions watched.
def _register_scene(part):
    name = 'file_start_scene_' + part

    @test(name, sources=startup_run.SOURCES + ME)
    def scene_part(c):
        parts = _scene_cases()
        covering = part == 'faders'
        # hard mode chosen by hand, and the first of the places: the ways no case of the faders goes
        again = [parts['files'][3], parts['places_first'][0]] if covering else []
        run(c, name, again + parts[part], functions=START if covering else [], waive=START_WAIVE if covering else ())


for _part in ('files', 'places_first', 'places_rest', 'waits', 'faders'):
    _register_scene(_part)


def record(health=12, parts=(0, 0), modes=(1, 1), items=(0, 0), challenges=0, flag=0, kind=0, flags=0, bits=(0, 0), who='Ann',
           says='Hi'):
    """A Shadow Link's record as a save keeps it."""
    w = (health | bits[0] << 5 | parts[0] << 7 | parts[1] << 9 | modes[0] << 11 | modes[1] << 13 | items[0] << 15 | items[1] << 20
         | bits[1] << 25 | challenges << 26)
    b = bytearray(0x38)
    b[0:4] = word(w)
    for at, s in ((4, who), (0x1C, says)):
        raw = s.encode('utf-16-le')[:0x18]
        b[at:at + len(raw)] = raw
    b[0x32] = flag
    b[0x34] = kind & 0xFF
    b[0x36:0x38] = flags.to_bytes(2, 'little')
    return bytes(b)


GOOD = [record(3, kind=0), record(20, (2, 2), (2, 0), (11, 0), 50, kind=0x7F, flags=0xF000, bits=(3, 1), who='Abcdefghij', says=''),
        record(12, modes=(0, 1), items=(1, 28), flags=0x8000, who='', says='Abcdefghij'),
        record(12, modes=(1, 2), items=(28, 1), flags=0x4000, who='Abcdefghijk', says='Abcdefghijk'),
        record(12, flags=0x2000), record(12, flags=0x1000), record(12, items=(5, 7), modes=(0, 0), flags=0x0FFF)]
BAD = [record(2), record(21), record(parts=(3, 0)), record(parts=(0, 3)), record(modes=(3, 1)), record(modes=(1, 3)),
       record(items=(29, 0)), record(items=(0, 29)), record(modes=(0, 1), items=(12, 0)), record(modes=(1, 0), items=(0, 12)),
       record(modes=(2, 1), items=(28, 0)), record(modes=(1, 2), items=(0, 28)), record(challenges=51), record(challenges=63),
       record(flag=1), record(kind=-1), record(kind=-2), record(kind=0x80)]


def records(i, those):
    """Records in file i's second part, from the first."""
    return [put(SLOT[i] + SECOND + 0x38 * k, *r) for k, r in enumerate(those)]


PARTS_WAIVE = (
    _w('a name of 0x40000 characters is in no record: its second name or the record after it ends it', (0x560C04, 'failed'),
       (0x560C08, 'run'), (0x560C10, 'failed'), (0x560C14, 'run'), (0x370974, 'failed'), (0x370978, 'run'), (0x370980, 'failed'),
       (0x370984, 'run'), (0x370A00, 'failed'), (0x370A04, 'run'), (0x370A0C, 'failed'), (0x370A10, 'run'))
    + _w('the name filter the check goes on to is not ported: the run stops at it', *_ran(0x560C54, 0x560C60))
    + _w('a name of 0x40000 characters is no message of the game', (0x320E2C, 'failed'), (0x320E30, 'run'), (0x320E38, 'failed'),
         (0x320E3C, 'run'))
    + _w('no text is read through null by the count before it (0x00320E18)', (0x320E50, 'failed')))


@test('file_start_parts', sources=startup_run.SOURCES + ME)
def file_start_parts(c):
    """By themselves: the slot's write asked for (0x004C3F88) with each thing that holds it back, a file's Shadow Links taken in
    (0x0019CDBC) from records that are good and bad in every field, the checks of one record, and a played file with no name
    given the console's (0x00320DB0)."""
    made = BASE + SOUNDS + saves(1, [file(0, PLAYED), file(1, PLAYED), file(2, EMPTY)])
    real = made + ['rzinit'] + T('make', 'pass 0', 'slot 28', 'wthread 1')
    cases = []
    # the write: held by the status the saves' reading left; asked once, then the same bytes ask for none; changed ones ask again;
    # not while it may not (the status, the busy word, no thread, the saves not read); not a slot marked as not to be written
    write = T('set 1') + [put(SLOT[1] + FLAGS, 0), put(SLOT[2] + FLAGS, 0)] + T('wwrite') + on(1) + T('wwrite') + on(1) + T('wwrite')
    write += [put(SLOT[1] + 0x100, 0x5A)] + T('wwrite') + on(0) + T('wwrite') + [put(SLOT[1] + 0x101, 1)] + T('wwrite')
    write += on(2) + [put(SLOT[1] + 0x102, 1)] + T('wwrite') + on(1)
    write += T('wbusy 1', 'wwrite', 'wbusy 0', 'wthread 0', 'wwrite', 'wthread 1') + [put(0x9B9, 0)] + T('wwrite') + [put(0x9B9, 1)]
    write += T('wwrite') + on(1) + [put(SLOT[1] + FLAGS, 1), put(SLOT[1] + 0x103, 1)] + T('wwrite') + [put(SLOT[1] + FLAGS, 0)] + T('wwrite')
    cases.append((real + write, None))
    # the third slot's
    cases.append((real + T('set 2', 'wwrite'), None))
    # the records taken in as a slot is made the current one: all good, then all bad over them, then none, then mixed
    links = real + records(0, GOOD + BAD[:13]) + T('set 0', 'wshadows') + records(0, BAD + GOOD[:2]) + T('set 0', 'wshadows')
    links += records(0, [record(kind=-1)] * 20) + T('set 0', 'wshadows') + records(0, (GOOD + BAD)[-20:]) + T('set 0', 'wshadows')
    cases.append((links, None))
    checks = [o for r in GOOD + BAD for o in ('wrecord 0 ' + r.hex(), 'wrecord 1 ' + r.hex())]
    checks += ['witem %x' % i for i in (0, 1, 11, 12, 28, 0x80000000, 0xFFFFFFFF)]
    cases.append((real + T(*checks), None))
    cases.append((real + T('wrecord 2 ' + BAD[14].hex()), None))   # flagged: its name is not asked about
    cases.append((real + T('wrecord 2 ' + GOOD[0].hex()), 'notported@539210'))
    cases.append((real + T('wrecord 2 ' + record(who='Abcdefghijkl', says='mn').hex()), 'notported@539210'))   # a name with no end
    # a name given: none there, one there, with the message, without it, with no messages; the input's own name long, and empty
    none = [put(SLOT[1] + NAME, 0, 0)]
    named = real + T('wrealname') + none + T('set 1', 'wstart') + T('set 1', 'wstart')
    named += [put(SLOT[1] + NAME, 0, 1)] + T('set 1', 'wstart')
    named += T('wlabel %s %s' % (text('cmn_initial_playername'), text('Common'))) + none + T('set 1', 'wstart')
    named += T('wdefault ' + name('Abcdefghijklm')) + none + T('set 1', 'wstart')
    named += T('wdefault') + none + T('set 1', 'wstart')
    named += T('wlose 5', 'wdefault ' + name('Zelda')) + none + T('set 1', 'wstart')
    cases.append((named, None))
    run(c, 'file_start_parts', cases, functions=PARTS, waive=PARTS_WAIVE)
