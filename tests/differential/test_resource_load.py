"""The resource root's load (0x001E1EDC), its slot search (0x001E1064 with its comparison 0x00437144), its device
lookup (0x001E2444), the manager's load without a buffer (0x0048BA30), a file device's check (0x00489CE0), and the
factory loader (0x0049A778) with the four factories' slot +0x1C, the resources' deletes, a device's read
(0x00489F08), the file-device manager's read (0x0048E4B4) and its path helpers, against the original in Unicorn after
main and the run (tests/objects/startup_resload.py's operations). The devices' own checks and reads are not ported:
the test's own devices stand in for them on both sides, as its factory and resources do for the root's load. Every
block a load makes is compared byte for byte."""
import startup_run
from check import test

ME = ['tests/differential/test_resource_load.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x001E1EDC, 1384), (0x001E1064, 452), (0x001E2444, 216), (0x0048BA30, 132), (0x00489CE0, 36),
             (0x00437144, 136),
             (0x0049A778, 372), (0x00489F08, 32), (0x0048E4B4, 232), (0x0057E2F8, 156), (0x0057E254, 164),
             (0x0049B1BC, 276), (0x0049B2D0, 672), (0x006919D8, 404),
             (0x00689240, 128), (0x006893EC, 32), (0x00689420, 156), (0x00689544, 32), (0x00234700, 200),
             (0x0048FB4C, 52), (0x0048FBB4, 44), (0x0048FB80, 48), (0x0058FA4C, 16), (0x00234A44, 16),
             (0x002347C8, 68)]

RES = ['lres 0 1 A', 'lres 1 1 B', 'lres 2 1 A', 'lres 3 1 Fresh', 'lres 4 0 Other', 'lres 5 1 Five']
# the slot search: each slot, the current one, every slot, the fall-backs, empty and negative counts
FIND = ['lslot 0 0 1', 'lfind A 0', 'lfind B 0', 'lfind C 0', 'lfind A ffffffff', 'lfind A 7', 'lfind C 7',
        'lfind B 7', 'lslot 3 2', 'lfind A 3', 'lfind A 1', 'lslot 1 1', 'lfind A 1', 'lfind B 1', 'lfind A 2',
        'lslot 2 1', 'lfind A 2', 'lfind A 4', 'lslot 4 1', 'lfind A 4', 'lfind A 5', 'lslot 5 1', 'lfind A 5',
        'lslot 6 1', 'lfind A 6', 'lfind A 8', 'lfind A fffffffe', 'lcur 3', 'lfind A ffffffff', 'lcur ff',
        'lfind A ffffffff', 'lcur 0', 'lslot 2', 'lfind A 4', 'lslot 1', 'lfind A 4', 'lfind A 2', 'lslot 4 1 0',
        'lfind A 4', 'lcnt 0 ffffffff', 'lfind A 0', 'lslot 1 1', 'lfind A 1', 'lfind A 7', 'lfind A 2',
        'lslot 0', 'lfind A 1', 'lslot 2 1', 'lslot 1', 'lfind A 2', 'lslot 2 2', 'lfind A 5', 'lfind A 4']
LOAD = 'lload %s %s %s %s %s %s %s %s %s %s'   # q fac dev h h2 b34 b35 b37 b38 path [arch]


def ld(q='3', fac='s', dev='0', h='0', h2='0', b34='7', b35='0', b37='0', b38='0', path='Shader/x.bch', arch=None):
    return (LOAD % (q, fac, dev, h, h2, b34, b35, b37, b38, path)) + ('' if arch is None else ' ' + arch)


RECS = ['lrec 0 x', 'lrec 1 a', 'lrec 2 f', 'lrec 3 p']
CASES = [
    ['run'] + RES + FIND,
    # found in the slots before anything is made; +0x37 or +0x38 skip the search
    ['run'] + RES + ['lslot 0 0', ld(path='A'), ld(path='A', b37='1'), ld(path='A', b38='1'), ld(path='B')],
    # the 'any' device (no records, a negative +0x35, given), each slot and heap choice
    ['run'] + RES + [ld(), ld(b35='ff', path='Two'), ld(dev='any', path='Three', b37='1'), ld(q='5', b34='3'),
                     'lsh 3 r', ld(q='0', b34='3', path='Again'), ld(q='1', b34='fe', path='Neg'),
                     ld(q='2', h='r', path='HeapOnly'), ld(q='5', h='r', h2='r', path='Both'),
                     ld(q='5', h2='r', path='Heap2Only'), 'lcur 2', ld(q='0', path='Cur'), 'lcur ffffffff',
                     ld(q='1', path='CurNeg')],
    # the records: the first from +0x35 down whose archive has the file
    ['run'] + RES + RECS + [ld(b35='3'), ld(q='5', b35='1', path='One'), ld(q='0', b35='6', path='Six'),
                            'lrec 1 x', ld(q='1', b35='3', path='Hit'), ld(q='2', b35='1', b37='1', path='Kept')],
    # a device given: a record's archive, the 'any' device, one in no record; a +0x35 below -1
    ['run'] + RES + RECS + ['lzdev x', ld(dev='d2', path='a'), ld(q='5', dev='d3', b37='1', path='b'),
                            ld(q='0', dev='z', path='c'), ld(q='1', dev='z', b35='fe', path='d'),
                            ld(q='2', dev='z', b35='ff', path='e'), ld(q='5', dev='any', b35='2', path='f'),
                            'lrec 2 n', ld(q='0', dev='d2', b35='1', path='g')],
    # what the factory gives: nothing, another kind; kept only when asked (+0x38) and when the slot has room
    ['run'] + RES + [ld(q='n'), ld(q='4'), ld(b38='1', path='NotKept'), 'lmax 0 1', ld(q='5', path='Full'),
                     'lmax 0 0', ld(q='0', path='None')],
    # names: long (cut to 127), empty; another archive name
    ['run'] + RES + [ld(path='L' * 200), ld(q='5', path=''), ld(q='0', path='p', arch='Archive')],
    # the load's own factory through the 'any' device: its read (not ported) stops both
    ['run'] + RES + [ld(fac='0')],
    # ... through a record's archive: kept, read into a block given back with it, not read, not kept, found again
    ['run'] + RES + ['lrec 0 x', 'lbuf 40', 'lread k', ld(q='n', fac='0', b35='0', path='Real.bch'),
                     'lread u', ld(q='n', fac='0', b35='0', path='Two', b37='1'), 'lread n',
                     ld(q='n', fac='0', b35='0', path='Gone'), 'lread k',
                     ld(q='n', fac='0', b35='0', b38='1', path='Unkept'),
                     ld(q='n', fac='0', b35='0', path='Real.bch')],
    # the factories' slot +0x1C, each deleted; at the heap's end; the current heap
    ['run', 'lnew n r 4', 'ldel', 'lnew b r 4', 'ldel', 'lnew c r 4', 'ldel', 'lnew d r 4', 'ldel',
     'lnew n r ffffffe0', 'lnew b 0 8', 'ldel', 'lnew c 0 ffffffc0', 'lnew d r 80', 'ldel', 'lnew b r 4 c',
     'lnew n 0 4 c', 'lnew b r 4 c', 'ldel'],
    # ... with no room: nothing made, and the loader gives nothing
    ['run', 'lfill 10', 'lnew n r 4', 'lnew b r 4', 'lnew c r 4', 'lnew d r 4', 'lrec 0 x', 'lread k',
     'fload n A d0 r r 20 0 0'],
    # the loader through a device given: each kind, the heaps, the alignments (its own, the read's, negative), a
    # buffer; nothing read (each kind deleted); a device that allows no access; the bytes given back on a delete
    ['run', 'lrec 0 x', 'lrec 1 p', 'lbuf 40', 'lread k', 'fload n A d0 r r 20 0 0', 'fload d B d0 r 0 20 10 b',
     'fload n C d0 r r ffffffe0 0 0', 'fload d D d0 0 0 ffffff80 c0 b', 'fload d D2 d0 r 0 ffffff80 0 b', 'lread n', 'fload n E d0 r r 20 0 0',
     'fload b F d0 r r 20 0 0', 'fload c G d0 r r 20 0 0', 'fload d H d0 r r 20 0 0', 'lread k',
     'fload n I d1 r r 20 0 0', 'lread u', 'fload n J d0 r r 20 0 0', 'ldel', 'lbuf 20', 'lread u',
     'fload d K d0 r r 20 0 0', 'ldel', 'lread k', 'lbuf 30', 'fload n L d0 r r 20 0 0'],
    # ... a .bch and a .ctpk read: their parsers (not ported) stop both
    ['run', 'lrec 0 x', 'lbuf 40', 'lread k', 'fload b A.bch d0 r r 20 0 0'],
    ['run', 'lrec 0 x', 'lbuf 40', 'lread k', 'fload c A.ctpk d0 r r 20 0 0'],
    # the file-device manager's read: a drive, a drive with "://", no such drive, a device that allows no access, an
    # empty drive, the default device, none; then the main device's read (not ported) stops both
    ['run', 'lmount dev 1', 'lmount dv2 0', 'lmount - 1', 'lbuf 40', 'lread k', 'fload n dev:a.bch 0 r r 20 0 0',
     'fload n dev://b 0 r r 20 0 0', 'fload n nodev:c 0 r r 20 0 0', 'fload n dv2:d 0 r r 20 0 0',
     'fload n :e 0 r r 20 0 0', 'fload n dev://' + 'L' * 300 + ' 0 r r 20 0 0', 'ldefault v0',
     'fload n f 0 r r 20 0 0', 'ldefault 0', 'fload n g 0 r r 20 0 0', 'fload n nodev://h 0 r r 20 0 0',
     'lfrom dev:x 0', 'lfrom dev://x 1', 'lfrom nodev:x 1', 'lfrom nodev:x 0', 'lfrom y 1', 'ldefault 0',
     'lfrom y 1', 'lfrom y 0', 'ldefault main', 'fload n i 0 r r 20 0 0'],
    # the path helpers
    ['run', 'lidx abc b', 'lidx abc =', 'lidx - =', 'lidx abc -', 'lidx - a', 'lidx - -', 'lidx abc abcd', 'lidx aXbXc Xc', 'lidx abc abc',
     'lidx ab:// ://', 'lidx abab ba', 'ldrive abc', 'ldrive a:b', 'ldrive :x', 'ldrive ' + 'L' * 40 + ':x',
     'ldrive -', 'ldrive a:b:c', 'lnodrive abc', 'lnodrive a://b', 'lnodrive a://', 'lnodrive ://',
     'lnodrive ' + 'L' * 300, 'lnodrive -', 'lnodrive x://' + 'L' * 300, 'lnodrive a:b', 'lnodrive a://b://c'],
    # the device lookup: a record's archive, the 'any' device (it allows no access), past the table's start
    ['run'] + RECS + ['lrec 4 x', 'ldev A 0', 'ldev A 1', 'ldev A 2', 'ldev A 3', 'ldev A 4', 'lany 0',
                      'ldev A 5', 'ldev A ffffffff', 'ldev Long' + 'x' * 300 + ' 4'],
    # ... and the 'any' device's own check (not ported): both stop
    ['run', 'ldev A ffffffff'],
]


# Instructions no case can reach, each with its reason.
NO_NULL = 'the slot search compares a null entry\'s name first (0x00437148), so a match is never a null entry'
IN_LOOP = 'the search over every slot runs its index from 0 to 6, so the test against 7 always takes the slot'
ANSWER = 'the load gives the archives\' check its own stack word for the answer, never null'
GUARD = 'the type record\'s guard (0x00100174) answers 0 only while another thread sets it up'
NUL_FOUND = 'the length is compared to 0x40000 again only after its end was found within it'
TEXT = 'the words at 0x001E2360 are the text "%s/%s", not code'
FACTORY = 'its one caller, the root\'s load (0x001E228C), always gives a factory'
LONG = ('a path of more than 0x40000 characters: the original\'s formatting of it (0x00689650) runs past the '
        'harness\'s instruction budget, and no file name is that long')
OWN_NAME = 'the name compared is the resource\'s own text, never the argument\'s, and is at most 127 characters'
HAS_BYTES = 'every factory\'s slot +0x1C makes a resource with no bytes, so the loader always gives it the ones read'
ONE_CALLER = 'its one caller, 0x0048E4B4, always gives a place for the path without its drive'
OTHER_TEXT = 'a device\'s name and the drive looked for are two strings, never the same text'
FIXED = ('the string is a FixedSafeString the caller makes, of 32 or 256 bytes: its size is never 0 or below, so it is '
         'cleared by its first byte')
FOUND = 'the index of a text found is 0 or more, and -1 (not found) returns before'
CLEARED = 'the copy goes into a string just cleared (length 0), so any text copied is longer and gets its end'
INSIDE = 'the text after "://" starts inside the path, never past its end'
COUNTED = 'a length counted by the loop is at most 0x40000'
ROOM = ('the haystack is only compared where at least the needle\'s length is left, and the needle has no end within '
        'its length: neither text ends inside the comparison')
PARSED = 'a .bch resource\'s +0x11D is set only by its parser (0x00233F4C, not ported, ALBW-171)'
STRS = 'the words at 0x0049B2C8 and 0x0049B564 are the texts ":" and "://", not code'
WAIVE = ([(0x001E1150, 'held'), (0x001E1174, 'held')] +                                   # IN_LOOP
         [(0x001E11E0, 'failed'), (0x001E11E4, 'run'), (0x001E11F4, 'held')] +             # NO_NULL
         [(0x001E20BC, 'failed'), (0x001E22B4, 'held'), (0x001E2394, 'failed')] +          # ANSWER, GUARD, NUL_FOUND
         [(0x001E2360, 'run'), (0x001E2364, 'run')] +                                      # TEXT
         [(0x001E2354, 'failed'), (0x001E2358, 'run'), (0x001E2398, 'run')] +              # LONG
         [(0x0048BA48, 'failed')] + [(a, 'run') for a in range(0x0048BA4C, 0x0048BA9C, 4)] +   # FACTORY
         [(0x0043718C, 'failed'), (0x00437190, 'failed'), (0x00437194, 'held'), (0x004371B8, 'failed')] +  # OWN_NAME
         [(0x0049A884, 'failed'), (0x0049A888, 'run')] +                                                  # HAS_BYTES
         [(0x0057E2A8, 'failed'), (0x0057E2AC, 'failed'), (0x0057E2B0, 'held')] +                         # OTHER_TEXT
         [(0x0049B1D8, 'failed'), (0x0049B1E0, 'failed'), (0x0049B1E4, 'failed')] +                       # FIXED
         [(a, 'run') for a in range(0x0049B1E8, 0x0049B218, 4)] +
         [(0x0049B2F0, 'failed'), (0x0049B2F4, 'failed'), (0x0049B2F8, 'failed')] +
         [(a, 'run') for a in range(0x0049B2FC, 0x0049B32C, 4)] +
         [(0x0049B248, 'failed')] + [(a, 'run') for a in range(0x0049B24C, 0x0049B28C, 4)] +              # FOUND
         [(0x0049B458, 'held'), (0x0049B554, 'held')] +                                                   # CLEARED
         [(0x0049B470, 'failed'), (0x0049B474, 'failed'), (0x0049B478, 'held'), (0x0049B484, 'held'),     # INSIDE
          (0x0049B488, 'failed')] +
         [(0x0049B388, 'failed'), (0x0049B38C, 'run'), (0x0049B3B4, 'failed'), (0x0049B3CC, 'failed'),     # LONG
          (0x0049B3D0, 'run'), (0x0049B400, 'failed'), (0x0049B404, 'run'), (0x0049B40C, 'failed'),
          (0x0049B410, 'run'), (0x0049B464, 'failed'), (0x0049B468, 'run'), (0x0049B4B0, 'failed'),
          (0x0049B4C8, 'failed'), (0x0049B4CC, 'run'), (0x0049B4FC, 'failed'), (0x0049B500, 'run'),
          (0x0049B508, 'failed'), (0x0049B50C, 'run'), (0x0057E2D4, 'failed'), (0x00691A18, 'failed'),
          (0x00691A1C, 'run'), (0x00691A24, 'failed'), (0x00691A28, 'run'), (0x00691A58, 'failed'),
          (0x00691A5C, 'run'), (0x00691A64, 'failed'), (0x00691A68, 'run')] +
         [(a, 'run') for a in range(0x0049B3B8, 0x0049B3C8, 4)] + [(a, 'run') for a in range(0x0049B4B4, 0x0049B4C4, 4)] +
         [(0x00691AD8, 'held'), (0x00691ADC, 'held'), (0x00691AE0, 'held')] +                             # COUNTED
         [(0x00691AFC, 'held'), (0x00691B00, 'held'), (0x00691B04, 'held'), (0x00691B0C, 'held'),          # ROOM
          (0x00691B18, 'held')] +
         [(0x002347E8, 'held'), (0x002347EC, 'held')] +                                                   # PARSED
         [(0x0049B2C8, 'run'), (0x0049B564, 'run')])                                                      # STRS


@test('startup_resource_load', sources=startup_run.SOURCES + ME)
def resource_load(c):
    startup_run.run(c, 'startup_resource_load', [(NORMAL, o) for o in CASES], waive=WAIVE, functions=FUNCTIONS)
