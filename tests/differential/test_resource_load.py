"""The resource root's load (0x001E1EDC), its slot search (0x001E1064 with its comparison 0x00437144), its device
lookup (0x001E2444), the manager's load without a buffer (0x0048BA30) and a file device's check (0x00489CE0), against
the original in Unicorn after main and the run (tests/objects/startup_resload.py's operations). The factory loader
(0x0049A778) and the archives' devices are not ported: the test's own factory, resources and devices stand in for
them on both sides, and a load with the load's own factory stops at the loader on both."""
import startup_run
from check import test

ME = ['tests/differential/test_resource_load.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
FUNCTIONS = [(0x001E1EDC, 1384), (0x001E1064, 452), (0x001E2444, 216), (0x0048BA30, 132), (0x00489CE0, 36),
             (0x00437144, 136)]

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
    # the load's own factory: the factory loader stops both
    ['run'] + RES + [ld(fac='0')],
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
WAIVE = ([(0x001E1150, 'held'), (0x001E1174, 'held')] +                                   # IN_LOOP
         [(0x001E11E0, 'failed'), (0x001E11E4, 'run'), (0x001E11F4, 'held')] +             # NO_NULL
         [(0x001E20BC, 'failed'), (0x001E22B4, 'held'), (0x001E2394, 'failed')] +          # ANSWER, GUARD, NUL_FOUND
         [(0x001E2360, 'run'), (0x001E2364, 'run')] +                                      # TEXT
         [(0x001E2354, 'failed'), (0x001E2358, 'run'), (0x001E2398, 'run')] +              # LONG
         [(0x0048BA48, 'failed')] + [(a, 'run') for a in range(0x0048BA4C, 0x0048BA9C, 4)] +   # FACTORY
         [(0x0043718C, 'failed'), (0x00437190, 'failed'), (0x00437194, 'held'), (0x004371B8, 'failed')])   # OWN_NAME


@test('startup_resource_load', sources=startup_run.SOURCES + ME)
def resource_load(c):
    startup_run.run(c, 'startup_resource_load', [(NORMAL, o) for o in CASES], waive=WAIVE, functions=FUNCTIONS)
