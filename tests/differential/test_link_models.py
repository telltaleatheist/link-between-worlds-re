"""Link's models and motions (src/game/player/link_models.cpp; docs/link-models.md), against the original in Unicorn: the holder made
from the player's files, the items' models read by the quality Link has of each, every stage's own motions, and a new kind of place;
then files that are not there, no room and nulls. The holder, its models, GetItem.byaml's rows and each motion's object are compared
whole, with the heaps (tests/objects/link_models_read.py)."""
import os
import sys

_HERE = os.path.dirname(os.path.abspath(__file__))
for _p in (_HERE, os.path.join(_HERE, '..', 'objects')):
    if _p not in sys.path:
        sys.path.insert(0, _p)

import byaml_file  # noqa: E402
import startup_romfs  # noqa: E402
import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_link_models.py', 'tests/objects/byaml_file.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}


def start(size=0x500000):
    return ['run', 'rtask %x' % size, 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rdef']


FILES = ['brec 2 ActorCommon.szs', 'rload 20 0 0']
READY = start() + FILES + ['lm on']
MADE = READY + ['lm make']
ROWS = 'World/Byaml/GetItem.byaml'
ITEMS = (4, 3, 6, 0xB, 8, 7, 9, 0xA, 0xC, 0xD)   # Link's items with files of their own; the arrow and the bow are one


def levels(v):
    return ['lm level %x %x' % (i, v) for i in ITEMS]


ARROW, NONE = 'World/PlayerItem/ArrowA.bch', 'PlayerItem/ItemCommon.bch'   # the second has textures and no model
FULL = [k for k in range(2, 0x15) if k not in (14, 19)]   # Link's profile's files that are one model each
FIRST = {2: 0x346794, 3: 0x3467B4, 4: 0x3467D4, 5: 0x3467F4, 6: 0x346814, 7: 0x346834, 8: 0x346774, 9: 0x346854, 10: 0x346874, 11: 0x346894,
         12: 0x3468B4, 13: 0x3468D4, 15: 0x346948, 16: 0x346968, 17: 0x3469C0, 18: 0x3469E0, 20: 0x346A00}   # where each is read
# Each stage with motions of its own, and the numbers beside them that have none
STAGES = ((1, 0x25), (0, 0x21), (0, 6), (0, 0x1A), (2, 0), (3, 3), (5, 9), (9, 2), (0, 0x13), (1, 0xF), (2, 0x12), (0, 0xA), (0, 0x28), (0, 0x2B), (4, 0xE), (2, 0xB))


def rows(count, row):
    """GetItem.byaml made up: `count` rows, each `row`."""
    return ['lm rows ' + byaml_file.build([row] * count).hex()]


ROW = ['A', 'B', 0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5, 8.5, 9.5, 'C' * 40, 'D', 'E', 1, -2, 3, 4, 2]


def words(*pairs):
    return tuple((at, 'run') for a, b in pairs for at in range(a, b + 4, 4))


# What the functions' own code rules out: a loop's counter is always below the size of the table its jump goes by, so none takes the
# way past it; a text of the function's own ("LinkAnm2/", "PlayerItem/") is shorter than the longest it asks about and than its room;
# and the jump tables and the numbers between the code are no code.
LOOP = ((0x00346628, 'failed'), (0x0034662C, 'run'))
ITEM_LOOP = ((0x00345F44, 'failed'), (0x00345F48, 'run'), (0x00345FC8, 'run'), (0x00345FEC, 'failed'), (0x00345FF0, 'run'), (0x00346070, 'run'),
             (0x0034610C, 'failed'), (0x00346110, 'run'), (0x00346190, 'run'), (0x00346354, 'failed'), (0x00346358, 'run'))
ITEM_TEXT = ((0x0034628C, 'failed'), (0x00346290, 'run'), (0x00346298, 'failed'), (0x0034629C, 'run'), (0x003462B0, 'held'))
STAGE_TEXT = ((0x00345B08, 'failed'), (0x00345B0C, 'run'), (0x00345B14, 'failed'), (0x00345B18, 'run'), (0x00345B2C, 'held'))
LONGEST = ((0x005333C0, 'failed'),)   # two names alike for 0x40000 characters
MAKE_DEAD = LOOP + words((0x00346630, 0x003466AC), (0x0034698C, 0x003469B8), (0x00346B00, 0x00346B10))
ITEM_DEAD = ITEM_LOOP + ITEM_TEXT + words((0x00345F4C, 0x00345F74), (0x00345FF4, 0x0034601C), (0x00346114, 0x0034613C), (0x0034635C, 0x00346384),
                                          (0x0034648C, 0x003464D0))
STAGE_DEAD = STAGE_TEXT + LONGEST + words((0x00345C20, 0x00345C50), (0x00345C68, 0x00345CC8))


def make_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, READY + ops, stop))
    # A motion's name by its number: the first and the last, and numbers past them and below 0
    case(['lm name %x' % (n & 0xFFFFFFFF) for n in (0, 0xAF, 0xB0, 0x7FFF, -1, -0x8000)])
    case(['lm make', 'lm drop', 'lm make 1', 'lm drop 1', 'lm away'])
    # Files with no model, but for the first two and the fins' (looked for by their names)
    case(['lm file ' + NONE] + ['lm give %x' % k for k in FULL + [14]] + ['lm make'])
    case(['lm file ' + NONE, 'lm give 0', 'lm make'], 'fault@1337a4')
    case(['lm file ' + NONE, 'lm give 1', 'lm make'], 'fault@13379c')
    for k, at in sorted(FIRST.items()):
        case(['lm gone file%x' % k, 'lm make'], 'fault@%x' % at)
    case(['lm gone file0', 'lm make'], 'fault@53340c')
    case(['lm gone file1', 'lm make'], 'fault@533314')
    case(['lm gone filee', 'lm make'], 'fault@53340c')
    # GetItem.byaml with other rows: too few, too many, none that is a row, short ones, and words where numbers are
    case(rows(0x60, ROW))
    case(rows(0x62, ROW))
    case(rows(0x61, 7))
    case(rows(0x61, ROW))
    case(rows(0x61, ROW[:6]))
    case(rows(0x61, [5] + ROW[1:]))
    case(rows(0x61, ROW[:-1] + [4]))
    case(rows(0x61, ROW[:-1] + [-1]))
    case(rows(0x61, ['A'] + [3] * 11 + ['F', 2.5, 7, 1.5, 'G', 8, 2.5, 'H']))
    # The file by itself and not in its archive; and not there at all
    case(['lm gone record0', 'lm make'])
    case(['lm gone record0', 'jfile %s none' % ROWS, 'lm make'], 'fault@346aa8')
    # No room: for the holder, for its models, for the file, for the rows
    for k in (0x10, 0x40):
        case(['rfill %x' % k, 'lm make'])
    for k in (0x480, 0x4A0, 0x4C0, 0x600):
        case(['rfill %x' % k, 'lm make'])
    case(['rfill 4800', 'lm make'])
    case(['lm gone root', 'lm make'], 'fault@1e206c')
    case(['lm gone resources', 'lm make'])
    return out


def item_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    # None of anything; then each quality of all, and one at a time; the same again reads nothing
    all_items = ['lm items', 'lm items']
    case(['lm scene'] + all_items + [o for v in (1, 2, 3, 4) for o in levels(v) + all_items])
    case(['lm scene'] + levels(2) + ['lm items'] + [o for i, n in enumerate(ITEMS) for o in ('lm level %x %x' % (n, 1 + i % 4), 'lm items')])
    # Item 0x1F alone: read anew for each level but the first three, which count the same
    case(['lm scene'] + [o for v in (0, 1, 2, 3, 5, 82, 81, 0xFFFFFFFF, 0) for o in ('lm level 1f %x' % v, 'lm items')])
    # A quality no item has: the next item's names, then past them all
    case(['lm scene', 'lm level 4 5', 'lm items', 'lm level 3 9', 'lm items'])
    case(['lm scene', 'lm level d 5', 'lm items'], 'fault@6899b0')
    case(['lm scene', 'lm level 4 ffffffff', 'lm items'], 'fault@6899b0')
    # Files with no model
    blank = open_file('/World/' + NONE)
    names = ('Arrow', 'Boomerang', 'Bow', 'Hammer', 'Hookshot', 'RodFire', 'RodSand', 'RodIce', 'Tornado', 'Kandelaar', 'Net')
    case(['jfile World/PlayerItem/%sA.bch %s' % (n, blank) for n in names] + ['lm scene', 'lm items'])
    for i, (name, at) in enumerate(zip(names, (0x346388, 0x3463A4, 0x3463C0, 0x3463DC, 0x53340C, 0x34641C, 0x346438, 0x346454, 0x346470, 0x3464D4, 0x3464F0))):
        case(['jfile World/PlayerItem/%sA.bch none' % name, 'lm scene', 'lm items'], 'fault@%x' % at)
    # Something it needs is not there
    case(['lm items'], 'fault@1e1eb8')
    for name, at in (('link', 0x55696C), ('player', 0x55697C), ('root', 0x1E1EB4), ('render', 0x48BA9C)):
        case(['lm scene', 'lm gone ' + name, 'lm items'], 'fault@%x' % at)
    case(['lm gone file13', 'lm scene', 'lm items'])   # no shared textures
    return out


def stage_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    rooms = [r for k, n in STAGES for r in ((k, n), (k, n + 1), (k + 1, n))]
    case(['lm of'] + ['lm of %x %x' % r for r in rooms] + ['lm of ff 0', 'lm of 0 ffffffff'])
    # Every stage that has some, one after another, and one with none between
    case(['lm scene'] + [o for k, n in STAGES for o in ('lm room %x %x' % (k, n), 'lm stage')] + ['lm room 0 1', 'lm stage', 'lm room 0 1a', 'lm stage', 'lm stage'])
    # Nothing made ready, or a file that is not there
    case(['lm room 0 6', 'lm stage'], 'fault@1e1e94')
    for name, at in (('root', 0x1E1E90), ('world', 0x345CD4), ('render', 0x48BA9C)):
        case(['lm scene', 'lm room 0 6', 'lm gone ' + name, 'lm stage'], 'fault@%x' % at)
    case(['lm scene', 'lm room 0 6', 'jfile World/LinkAnm2/Link_KnockDown.bch none', 'lm stage'], 'fault@533314')
    case(['lm scene', 'lm room 0 6', 'jfile World/LinkAnm2/Link_KnockDown.bch ' + open_file('/World/' + NONE), 'lm stage'], 'fault@13379c')
    case(['lm scene', 'lm room 0 6', 'lm gone model', 'lm stage'], 'fault@1337a4')
    case(['lm scene', 'lm room 0 6', 'lm gone second', 'lm stage'], 'fault@1337a4')
    case(['lm room 0 1', 'lm scene', 'lm gone model', 'lm gone second', 'lm stage'])   # none to read
    # An animation looked for by its name and kind, and bound to a model again: bones, materials with textures, shapes
    NET, DEMO = 'lm file GetItem/GtEvNet.bch', 'lm file Demo/Demo7.bch'
    case([NET, 'lm find 1 GtEvNet', 'lm find 0 GtEvNet', 'lm find 1 Nothing', 'lm find 1', 'lm find 1 @', 'lm bind 0 0', 'lm record 0 5 0', 'lm bind 0 0', 'lm record 0 5 2',
          'lm bind 0 0', 'lm record 0 5 3', 'lm bind 0 0', DEMO, 'lm bind 0 0', 'lm record 0 5 1', 'lm bind 0 0',
          'lm file PlayerItem/BoomerangA.bch', 'lm bind 0 0', NET, 'lm record 0 10 0', 'lm bind 0 0', 'lm file Demo/Demo10.bch', 'lm bind 0 0', 'lm bind 1 0', 'lm bind 4 0', 'lm bind 6 0', 'lm file ' + NONE, 'lm find 0 GtEvNet'])
    case([NET, 'lm find 1 GtEvNet x'], 'fault@533314')
    case([NET, 'lm bind - 0'], 'fault@13379c')
    case([NET, 'lm bind 0 -'], 'fault@1337a4')
    return out


def kind_cases():
    out = []

    def case(ops, stop=None):
        out.append((NORMAL, MADE + ops, stop))
    # Twice, and after another kind; every kind with the player's places holding each what is looked for or not
    twice = lambda k: ['lm room %x 1' % (k & 0xFF), 'lm kind', 'lm kind']
    case(['lm hold 11 1 2'] + twice(7) + twice(0) + twice(7))
    case(['lm hold 1 11 11'] + twice(0x25) + twice(8))
    case(['lm hold 1 2 11'] + twice(7))
    case(['lm hold 1 2 3'] + [o for k in list(range(0x42)) + [0x7F, -1, -0x80] for o in ('lm room %x 1' % (k & 0xFF), 'lm kind')])
    case(['lm hold 11 1 2', 'lm gone p344'] + twice(7))
    # Something it needs is not there
    case(['lm hold 11 1 2'] + ['lm room 7 1', 'lm gone world', 'lm part 0', 'lm part 1'])   # with no world the part keeps no bytes
    H, R = ['lm hold 11 1 2'], ['lm room 7 1']
    for name, at in (('links', 0x5183B4), ('own', 0x1DBD84), ('world', 0x1DBD94), ('owner', 0x52EB54), ('p608', 0x3619FC), ('actor', 0x54DDF4)):
        case(H + R + ['lm gone ' + name, 'lm kind'], 'fault@%x' % at)
    case(H + ['lm room 8 1', 'lm gone p614', 'lm kind'], 'fault@28f7dc')
    case(H + ['lm room 7 1', 'lm gone p614', 'lm kind'])
    case(H + R + ['lm gone profile', 'lm kind'], 'ours@54ddf4')
    return out


def open_file(path):
    rom = startup_romfs.romfs()
    entry = rom.find(path)
    return rom.read(entry, 0, entry[2]).hex()


MAKE = [(0x005183CC, 136), (0x00518454, 52), (0x00346B20, 4), (0x00346538, 1512), (0x003A56A8, 744), (0x003A55E8, 192), (0x0028E064, 32)]
ITEM = [(0x00345F20, 1560), (0x0055696C, 24), (0x001E1EA8, 36)]
STAGE = [(0x003459C8, 652), (0x00345C54, 716), (0x001E1E84, 36), (0x00533304, 252), (0x00133790, 224)]
KIND = [(0x005183A4, 40), (0x001DBD7C, 88), (0x0028F7C8, 28), (0x003521A8, 16), (0x002557A0, 156), (0x0052EB40, 60), (0x003619F4, 44),
        (0x0054DDF4, 12)]


@test('link_models', sources=startup_run.SOURCES + ME)
def link_models(c):
    startup_run.run(c, 'link_models', make_cases(), functions=MAKE, dead=MAKE_DEAD, start=READY)


@test('link_items', sources=startup_run.SOURCES + ME)
def link_items(c):
    startup_run.run(c, 'link_items', item_cases(), functions=ITEM, dead=ITEM_DEAD, start=MADE)


@test('link_stage_motions', sources=startup_run.SOURCES + ME)
def link_stage_motions(c):
    startup_run.run(c, 'link_stage_motions', stage_cases(), functions=STAGE, dead=STAGE_DEAD, start=MADE)


@test('link_kind', sources=startup_run.SOURCES + ME)
def link_kind(c):
    startup_run.run(c, 'link_kind', kind_cases(), functions=KIND, start=MADE)
