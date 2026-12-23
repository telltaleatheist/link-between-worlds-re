"""The resource root's load (0x001E1EDC), its slot search (0x001E1064 with its comparison 0x00437144), its device
lookup (0x001E2444), the manager's load without a buffer (0x0048BA30), a file device's check (0x00489CE0), and the
factory loader (0x0049A778) with the four factories' slot +0x1C, the resources' deletes, a device's read
(0x00489F08), the file-device manager's read (0x0048E4B4) and its path helpers, against the original in Unicorn after
main and the run (tests/objects/startup_resload.py's operations). The archives' devices are the test's own on both
sides, as its factory and resources are for the root's load; the 'any' device reads the player's dump
(startup_file_devices, below, tests the file devices themselves). Every block a load makes is compared byte for
byte."""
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


def ld(q='3', fac='s', dev='0', h='0', h2='0', b34='7', b35='0', b37='0', b38='0', path='Shader/x.bch', arch=None,
       size=None):
    """An 'lload'; `size` the read's buffer size with no buffer given (the archive name then 'World' when not given)."""
    if size is not None and arch is None:
        arch = 'World'
    return ((LOAD % (q, fac, dev, h, h2, b34, b35, b37, b38, path)) + ('' if arch is None else ' ' + arch) +
            ('' if size is None else ' ' + size))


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
    # the load's own factory through the 'any' device: a file the dump does not have, then one it has (read whole into
    # a block the read makes, in pieces of the argument's 0x77 bytes)
    ['run'] + RES + [ld(fac='0'), ld(fac='0', path='Byaml/Demo_course.byaml', size='0')],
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
    # empty drive, the default device, none; then the main device, whose open asks its "ctr" device (no such file)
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
    # made up: texts past a text's cap searched in and for, a path's drive taken off, and a load of such a path
    ['run', 'lidx %s a' % ('a' * 0x40001), 'lidx a %s' % ('a' * 0x40001), 'lnodrive ' + 'L' * 0x40001],
    ['run'] + RES + [ld(q='5', path='L' * 0x40001)],
    # the device lookup: a record's archive, the 'any' device (it allows no access), past the table's start
    ['run'] + RECS + ['lrec 4 x', 'ldev A 0', 'ldev A 1', 'ldev A 2', 'ldev A 3', 'ldev A 4', 'lany 0',
                      'ldev A 5', 'ldev A ffffffff', 'ldev Long' + 'x' * 300 + ' 4'],
    # ... and the 'any' device's own check over the dump: a file it does not have, then one it has
    ['run', 'ldev A ffffffff', 'ldev Byaml/Demo_course.byaml ffffffff'],
]


# Instructions no case can reach, each with its reason.
NO_NULL = 'the slot search compares a null entry\'s name first (0x00437148), so a match is never a null entry'
IN_LOOP = 'the search over every slot runs its index from 0 to 6, so the test against 7 always takes the slot'
ANSWER = 'the load gives the archives\' check its own stack word for the answer, never null'
GUARD = 'the type record\'s guard (0x00100174) answers 0 only while another thread sets it up'
NUL_FOUND = 'the length is compared to 0x40000 again only after its end was found within it'
TEXT = 'the words at 0x001E2360 are the text "%s/%s", not code'
FACTORY = 'its one caller, the root\'s load (0x001E228C), always gives a factory'
DRIVE_FOUND = ('a "://" is found only in a path of 0x40000 characters or fewer (0x006919D8), so no count after it runs past '
               'that (0x0049B388, 0x0049B46x and the scans of the tail)')
OUT_CLEARED = ('the string written to is cleared first (0x0049B2F4), so its own length is 0 (0x0049B3AC, 0x0049B4A8)')
DRIVE_NAME = ('a device\'s drive name is at most 31 characters (made sure of its end before the compare), so it ends long '
              'before 0x40000 (0x0057E2D4)')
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
PARSED = ('a .bch resource\'s +0x11D is set only by its create_ (0x00233F4C), which no case here runs to its end (it '
          'stops at the shader set-up; test_bch_file.py runs it in steps)')
STRS = 'the words at 0x0049B2C8 and 0x0049B564 are the texts ":" and "://", not code'
WAIVE = ([(0x001E1150, 'held'), (0x001E1174, 'held')] +                                   # IN_LOOP
         [(0x001E11E0, 'failed'), (0x001E11E4, 'run'), (0x001E11F4, 'held')] +             # NO_NULL
         [(0x001E20BC, 'failed'), (0x001E22B4, 'held'), (0x001E2394, 'failed')] +          # ANSWER, GUARD, NUL_FOUND
         [(0x001E2360, 'run'), (0x001E2364, 'run')] +                                      # TEXT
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
         [(0x0049B388, 'failed'), (0x0049B38C, 'run'), (0x0049B464, 'failed'), (0x0049B468, 'run'),       # DRIVE_FOUND
          (0x0049B4FC, 'failed'), (0x0049B500, 'run'), (0x0049B508, 'failed'), (0x0049B50C, 'run')] +
         [(0x0049B3B4, 'failed'), (0x0049B3CC, 'failed'), (0x0049B3D0, 'run'), (0x0049B4B0, 'failed'),    # OUT_CLEARED
          (0x0049B4C8, 'failed'), (0x0049B4CC, 'run')] +
         [(a, 'run') for a in range(0x0049B3B8, 0x0049B3C8, 4)] + [(a, 'run') for a in range(0x0049B4B4, 0x0049B4C4, 4)] +
         [(0x0057E2D4, 'failed')] +                                                                       # DRIVE_NAME
         [(0x0049B40C, 'failed'), (0x00691A24, 'failed'), (0x00691A64, 'failed')] +                       # NUL_FOUND
         [(0x00691AD8, 'held'), (0x00691ADC, 'held'), (0x00691AE0, 'held')] +                             # COUNTED
         [(0x00691AFC, 'held'), (0x00691B00, 'held'), (0x00691B04, 'held'), (0x00691B0C, 'held'),          # ROOM
          (0x00691B18, 'held')] +
         [(0x002347E8, 'held'), (0x002347EC, 'held')] +                                                   # PARSED
         [(0x0049B2C8, 'run'), (0x0049B564, 'run')])                                                      # STRS


@test('startup_resource_load', sources=startup_run.SOURCES + ME)
def resource_load(c):
    startup_run.run(c, 'startup_resource_load', [(NORMAL, o) for o in CASES], waive=WAIVE, functions=FUNCTIONS)


# The file devices over the dump's RomFS (docs/file-devices.md): the 'any' device the resource root makes and the "ctr"
# device it holds, read through nn::fs answered from ALBW_DUMP on both sides (tests/objects/startup_romfs.py).
DEV_FUNCTIONS = [(0x0048C5C0, 44), (0x0048C590, 48), (0x0057DE78, 120), (0x0057D224, 32), (0x0057D244, 20),
                 (0x0057FA9C, 136), (0x00489D04, 516), (0x00489F74, 264), (0x0048A218, 120), (0x00499974, 380),
                 (0x00499AF0, 172), (0x00499B9C, 196), (0x004994FC, 76), (0x00499C60, 288), (0x0049991C, 88),
                 (0x00499D80, 120), (0x00499DF8, 116), (0x0057E1C0, 12), (0x0056137C, 88), (0x003C7AB0, 60)]
BYAML = 'World/Byaml/Demo_course.byaml'          # 0xBC bytes: a read rounded up to 0xC0 comes back short
EVEN = 'World/Byaml/CrossBattle_course.byaml'    # 0xC0 bytes
BCH = 'World/Environment/Fog/cave_LiftDark.bch'
CTPK = 'World/Layout/Field.ctpk'
NOT_FOUND, WRONG_KIND = 'c8804478', 'c92044fa'
DEV_CASES = [
    # the "ctr" device's checks: ready (its root folder opens) or not; a file, a folder, nothing, the empty path, a
    # path past 255 units; the folder's answer at each edge of "not found" (descriptions 100 to 179 of module 0x11),
    # another module's, a success, and a file that will not open
    ['run', 'cavail ctr', 'rq d ' + NOT_FOUND, 'cavail ctr', 'cperm ctr 0', 'cavail ctr', 'cperm ctr 1',
     'cex %s ctr' % BYAML, 'cex World/Byaml ctr', 'cex Nothing/here ctr', 'cex - ctr', 'cex /World//Byaml/ ctr',
     'cex ' + 'L' * 300 + ' ctr', 'cex World/' + 'L' * 260 + ' ctr',
     'rq d c8804464', 'cex %s ctr' % BYAML, 'rq d c88044b3', 'cex %s ctr' % BYAML, 'rq d c8804463',
     'cex %s ctr' % BYAML, 'rq d c88044b4', 'cex %s ctr' % BYAML, 'rq d c8a00478', 'cex %s ctr' % BYAML,
     'rq d 4478', 'cex %s ctr' % BYAML, 'rq d %s' % WRONG_KIND, 'rq o %s' % NOT_FOUND, 'cex %s ctr' % BYAML],
    # its open in each of sead's modes, of a file and of nothing; the create mode on a file that is there; a check that
    # fails; then size, reads (whole, past the end, nothing, no place for the count), a read that fails, a close
    ['run', 'copen %s 0' % BYAML, 'copen Nothing 0', 'copen %s 1' % BYAML, 'copen %s 2' % BYAML,
     'copen %s 3' % BYAML, 'copen Nothing 3', 'copen %s 4' % BYAML, 'copen World/Byaml 0',
     'rq d %s' % WRONG_KIND, 'rq o %s' % NOT_FOUND, 'copen %s 0' % BYAML,
     'copen %s 0' % BYAML, 'csize', 'cread 40 1', 'cread 100 1', 'cread 10 1', 'cread 0 1', 'cread 10 0',
     'rq R %s' % NOT_FOUND, 'cread 10 1', 'rq S %s' % NOT_FOUND, 'csize', 'rq s 100000040', 'csize',
     'rq s 8000000000000040', 'csize', 'cclose', 'cclose', 'cdrop'],
    # files opened for writing as far as nn::fs is told (the answers queued: the check's open, then the device's,
    # with no file given): sead's mode 1 (reads refused, a flush that fails on close), 2 (a read and a flush that
    # fail) and 3 on a new file (reads refused, no flush); a handle let go whose close fails; the handle let go while
    # its file is open, and after a close
    ['run', 'rq o 0 0', 'copen %s 1' % BYAML, 'cread 10 1', 'cclose', 'rq o 0 0', 'copen %s 2' % BYAML, 'cread 10 1',
     'cclose', 'rq o 0', 'copen Nothing 3', 'cread 10 1', 'cclose', 'rq o 0 0', 'copen %s 1' % BYAML, 'cdrop',
     'copen %s 0' % BYAML, 'cdrop',
     'copen %s 0' % BYAML, 'cclose', 'cdrop', 'copen %s 0' % BYAML, 'chd any', 'cdrop', 'chd ctr', 'cperm ctr 0',
     'cdrop', 'cperm ctr 1', 'cdrop'],
    # the device's read in pieces (0x00489F74): one piece, pieces that end short or even, a piece larger than the
    # read, a negative piece size, a piece that fails after one that did not; no handle, no buffer, another device's
    # handle, no access; no place for the count
    ['run', 'copen %s 0' % EVEN, 'ctry c0 0 -', 'copen %s 0' % EVEN, 'ctry c0 40 -', 'copen %s 0' % BYAML,
     'ctry c0 40 -', 'copen %s 0' % BYAML, 'ctry 10 40 -', 'copen %s 0' % BYAML, 'ctry 40 ffffffff -',
     'copen %s 0' % BYAML, 'rq R 0 %s' % NOT_FOUND, 'ctry c0 40 -', 'copen %s 0' % BYAML, 'rq R 0 %s' % NOT_FOUND,
     'ctry c0 40 o', 'copen %s 0' % BYAML, 'ctry c0 40 o', 'ctry 10 0 h', 'ctry 10 0 b', 'chd any',
     'ctry 10 0 -', 'chd ctr', 'cperm ctr 0', 'ctry 10 0 -', 'cperm ctr 1', 'rq r 10', 'ctry c0 40 -'],
    # the 'any' device: the device that has the file (none when it is not ready or allows no access), its check
    ['run', 'cfind %s' % BYAML, 'cfind Nothing', 'cfind World', 'rq d ' + NOT_FOUND, 'cfind %s' % BYAML,
     'cperm ctr 0', 'cfind %s' % BYAML, 'cex %s any' % BYAML, 'cperm ctr 1', 'cex %s any' % BYAML,
     'cex Nothing any', 'cex %s any' % EVEN],
    # a read through 'any' and 'ctr': into a block it makes (alignments of 0, under 32, 0x40, negative, -0x80000000;
    # the current heap), pieces, into a buffer given (big enough, exactly, too small, of size 0), a file that is not
    # there, no access
    ['run', 'cload %s any 0 0 r 0 0' % BYAML, 'cload %s any 0 0 r 10 0' % EVEN, 'cload %s ctr 0 0 r 40 0' % BYAML,
     'cload %s ctr 0 0 r ffffffc0 0' % BYAML, 'cload %s ctr 0 0 r 80000000 0' % BYAML,
     'cload %s ctr 0 0 0 20 0' % BYAML, 'cload %s any 0 0 r 20 40' % BYAML, 'lbuf 100',
     'cload %s any b 100 r 20 0' % BYAML, 'cload %s any b bc r 20 0' % BYAML, 'cload %s any b bb r 20 0' % BYAML,
     'cload %s any b 0 r 20 0' % BYAML, 'cload %s any 0 0 r 20 0' % EVEN, 'cload Nothing any 0 0 r 20 0',
     'cload Nothing ctr 0 0 r 20 0', 'cload World ctr 0 0 r 20 0', 'cperm ctr 0', 'cload %s ctr 0 0 r 20 0' % BYAML,
     'cload %s any 0 0 r 20 0' % BYAML, 'cload %s !ctr 0 0 r 20 0' % BYAML, 'cperm ctr 1',
     'cload %s !ctr 0 0 r 20 0' % BYAML, 'lany 0', 'cload %s any 0 0 r 20 0' % BYAML, 'lany 1'],
    # ... the file's size 0 or failing, a read that fails or comes back short, no room for the block
    ['run', 'rq s 0', 'cload %s ctr 0 0 r 20 0' % BYAML, 'rq S %s' % NOT_FOUND, 'cload %s ctr 0 0 r 20 0' % BYAML,
     'rq R %s' % NOT_FOUND, 'cload %s ctr 0 0 r 20 0' % BYAML, 'rq r 10', 'cload %s ctr 0 0 r 20 0' % BYAML,
     'rq R 0 %s' % NOT_FOUND, 'cload %s ctr 0 0 r 20 40' % BYAML, 'rq s ffffffe8', 'cload %s ctr 0 0 r 20 0' % BYAML,
     'lbuf 100', 'rq R %s' % NOT_FOUND, 'cload %s ctr b 100 r 20 0' % BYAML, 'lfill 10', 'cload %s ctr 0 0 r 20 0' % BYAML],
    # the factory loader and the resource root's load on real files: a named resource and the manager's default kind
    # take the bytes; the root's load keeps one; a file the dump does not have gives nothing
    ['run', 'fload n %s any r r 20 0 0 0' % BYAML, 'fload d %s any r 0 20 0 0 0' % EVEN, 'fload n Nothing any r r 20 0 0 0',
     'lbuf 100', 'fload d %s any r r 20 0 b 100' % BYAML] + RES +
    [ld(q='n', fac='0', dev='any', path=BYAML, size='0'), ld(q='n', fac='0', path=EVEN, size='0'),
     ld(q='n', fac='0', path=BYAML, size='0'), ld(q='n', fac='0', path=BYAML, size='bb')],
]
DEV_STOPS = [
    # a .bch and a .ctpk from the dump through the 'any' device: read whole; the .bch is placed, prepared and set up
    # (it has no shader records) and has no models or animations, so create_ runs to its end; the .ctpk's two
    # textures are given their units and commands (0x0023480C)
    (['run', 'fload b %s any r r 20 0 0 0' % BCH], None),
    (['run', 'fload c %s any r r 20 0 0 0' % CTPK], None),
    # a read through the main device, whose open, size, read and close ask its "ctr" device
    (['run', 'cload %s main 0 0 r 20 0' % BYAML], None),
    # a file closed with a write not flushed panics: the check's stream, then the device's
    (['run', 'rq b 1', 'cex %s ctr' % BYAML], 'fault@3c7acc'),
    (['run', 'rq b 0 1', 'copen %s 0' % BYAML, 'cclose'], 'fault@499e40'),
]
POOL = 'the words are a literal pool after the function\'s return, not code'
OVERFLOW = ('the C library\'s wide formatting (0x001006FC) gives -1 when the text does not fit, never the buffer\'s size or '
            'more')
COUNT = 'a read\'s count is the bytes read, at most the size asked, and no RomFS file holds 2 GB: it is never negative'
OWN = ('the device a "ctr" open gives is the device itself, which allows access throughout and closes a file it opened '
       'for reading (mode 0, the only mode 0x00489D04 asks); the main device\'s open gives its "ctr" device, which its '
       'match and close ask, so they succeed the same way; the base\'s own read is not reached here')
DEV_WAIVE = ([(a, 'run') for a in (0x00499B8C, 0x00499B90, 0x00499B94, 0x00499B98, 0x00499C50, 0x00499C54,
                                   0x00499C58, 0x00499C5C, 0x0057FB1C, 0x0057E1C8)] +            # POOL
             [(0x00499530, 'failed')] +                                                         # OVERFLOW
             [(0x00499DD4, 'failed')] +                                                         # COUNT
             [(0x00489DA8, 'held'), (0x00489E60, 'held'), (0x00489E7C, 'held'), (0x00489E98, 'held'),
              (0x00489EE8, 'run'), (0x00489EEC, 'run')])                                        # OWN


@test('startup_file_devices', sources=startup_run.SOURCES + ME)
def file_devices(c):
    """The file devices over the dump's RomFS: the 'any' device's read (0x0048C5C0), check (0x0048C590) and device
    search (0x0057DE78), the generic read (0x00489D04) with its pieces (0x00489F74) and handle (0x0048A218), and the
    "ctr" device's check, open, size, read, close and readiness (0x00499974, 0x00499C60, 0x0049991C, 0x00499D80,
    0x00499DF8, 0x0057FA9C) with their path (0x004994FC over 0x00499AF0, 0x00499B9C), on real files of the player's
    dump, against the original in Unicorn after main and the run, nn::fs answered from the same dump on both sides
    (tests/objects/startup_romfs.py; queued answers for what a real file cannot give: a size of 0, failures)."""
    cases = [(NORMAL, o) for o in DEV_CASES] + [(NORMAL, o, stop) for o, stop in DEV_STOPS]
    startup_run.run(c, 'startup_file_devices', cases, waive=DEV_WAIVE, functions=DEV_FUNCTIONS)
