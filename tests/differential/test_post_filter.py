"""The post-effect filter's set-up (0x0016CF38; src/game/graphics/asset_singleton.cpp, docs/render-task.md, "The
post-effect filter") and the model animator it makes (0x0016A2FC, 0x0016A2A4, 0x0016A02C; model_animator.cpp), on
the filter the asset singleton's holder made, with the player's environment model files: what it wrote of the filter
and its task, the animator and its arrays, each animation's object as bound again to the instance (0x0013388C), and
the instance's material states' flags, compared byte for byte (tests/objects/startup_render.py, 'rfset'), against the
original in Unicorn after main and the run."""
import os
import sys

_OBJECTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'objects')   # the helpers' folder
if _OBJECTS not in sys.path:
    sys.path.insert(0, _OBJECTS)

import startup_run  # noqa: E402
from check import test  # noqa: E402

ME = ['tests/differential/test_post_filter.py']
NORMAL = {'prio': 0x30, 'id': 0x20, 'rom': 0x1000}
# the start-up's region record, the render manager with its default files and the render singleton, as the render
# task's prepare makes them; then the asset singleton with its holder and filter (GlassFilter.bch set up)
BASE = ['run', 'rtask 200000', 'bsing 20000 1', 'bcfg 1 1 31 1 0 0', 'brec 0 RegionBoot.szs', 'rgx 1', 'rmk', 'rdef',
        'rcfg 40', 'rsing 0', 'rasset']
ENV = 'Environment/'

FUNCTIONS = [(0x0016CF38, 1092), (0x0016A2FC, 508), (0x0016A2A4, 88), (0x0016A02C, 632), (0x0013388C, 248),
             (0x003FAF74, 100), (0x00270A2C, 76), (0x00169A28, 24), (0x0010BA78, 60)]

# Not reached, each for the reason given (docs/render-task.md, "The post-effect filter"):
WAIVE = (
    # a filter's heap destroyed when it is set up again (only 0x0027054C does that, not ported): the destroy lets the
    # .bch file go (0x003FD0C8) and reaches the model instance's destructor 0x004D0A60, not ported, so the set-up
    # stops there
    [(a, 'run') for a in range(0x0016CF70, 0x0016CF80, 4)] +
    # the set-up's texts after its code (0x0016D324 to 0x0016D36F: "Filter", "World", "Environment/PEMorningFog.bch",
    # "$scroll"), which the coverage reads as instructions
    [(a, 'run') for a in (0x0016D324, 0x0016D328, 0x0016D338, 0x0016D33C) + tuple(range(0x0016D348, 0x0016D370, 4))] +
    # a text equal to "Environment/PEMorningFog.bch" for more than 0x40000 characters
    [(0x0016D1BC, 'failed')] +
    # the models' list read again: the same list as at 0x0016D06C, where with no model the instance's lookup faulted
    [(0x0016D1D8, 'failed'), (0x0016D1DC, 'failed'), (0x0016D1E0, 'held')] +
    # the first model's user data without "$scroll": of the dump's loose World model files only PEMorningFog.bch and
    # PEForestFog.bch have user data (+0x94), both naming it; both have one material, so the states' loop runs once
    [(0x0016D20C, 'held'), (0x0016D228, 'held'), (0x0016D258, 'held')] +
    # the animations' loop runs to the list's own count, so each index is in the list
    [(0x0016D2A4, 'failed'), (0x0016D2AC, 'held'), (0x0016D2B0, 'failed')] +
    # with no "Filter" heap the set-up faults reading its vtable (0x0016D2F4) before the heap's restore
    [(0x0016D308, 'held')] +
    # the animator's constructor: its fixed array's +0x30 is never at address 0; the set-up asks for one play of each
    # array, so two slots, and for a table of the file's animations (at least one)
    [(0x0016A34C, 'failed'), (0x0016A3C0, 'held'), (0x0016A404, 'held'), (0x0016A42C, 'held'), (0x0016A470, 'held')] +
    # set: the set-up gives each animation object of the file, none null, at an index below the table's count
    [(0x0016A2B4, 'held')] + [(a, 'run') for a in range(0x0016A2E4, 0x0016A2FC, 4)] +
    # setUp: the table has the file's animations (an animator with no table faults in set first), each index below its
    # count and each entry an animation; the set-up gives -1 for both sizes and its instance; every animation of the
    # dump's loose World model files has tracks (only BoomerangA, B and R's have no frames), and the slots loop runs
    # to their count
    [(0x0016A050, 'held'), (0x0016A060, 'failed'), (0x0016A064, 'held'), (0x0016A070, 'held'),
     (0x0016A078, 'failed'), (0x0016A07C, 'held'), (0x0016A080, 'failed'), (0x0016A088, 'held'),
     (0x0016A0C0, 'held'), (0x0016A0C8, 'held'), (0x0016A0E8, 'failed'), (0x0016A0EC, 'failed'),
     (0x0016A144, 'held'), (0x0016A148, 'held'), (0x0016A164, 'failed'), (0x0016A168, 'failed'),
     (0x0016A16C, 'failed'), (0x0016A170, 'held'), (0x0016A1A0, 'failed'), (0x0016A1A4, 'failed'),
     (0x0016A1A8, 'failed'), (0x0016A1AC, 'held'), (0x0016A1C8, 'failed'), (0x0016A1CC, 'failed'),
     (0x0016A1D4, 'failed'), (0x0016A1D8, 'held'), (0x0016A1FC, 'held'), (0x0016A228, 'held'),
     (0x0016A238, 'held'), (0x0016A248, 'failed'), (0x0016A24C, 'held'), (0x0016A250, 'failed'),
     (0x0016A25C, 'held'), (0x0016A268, 'failed'), (0x0016A26C, 'held'), (0x0016A270, 'failed')] +
    # the rebind: no animation's kind is past 2 and every one has tracks (the dump's loose World model files); the
    # set-up's instance has states of its own
    [(0x001338C8, 'held'), (0x00133908, 'failed'), (0x0013390C, 'held'), (0x00133930, 'held')] +
    # 0x0010BA78: there is always a current heap here
    [(0x0010BA90, 'held'), (0x0010BAAC, 'run')])


def _set(*names, heap=0, keep=0):
    return ['rfset %s %x %x' % (n if n == '=' else ENV + n, heap, keep) for n in names]


CASES = [
    # the start-up's own file again, then the plain filter in the task's heap
    (BASE + _set('GlassFilter.bch') + _set('PEFilter.bch', heap=1), None),
    # "$scroll" in the model's user data; the path's text compared by its characters, then the set-up's own text
    (BASE + _set('PEMorningFog.bch', '=', 'PEForestFog.bch', 'StoryIllustFilter.bch'), None),
    # files with animations: one material animation, two, four, and a skeletal one with material ones
    (BASE + _set('PEHildaFilter.bch', 'PESlitFilter.bch', 'SlitChange.bch', 'BattleChange.bch', 'TitleLogo.bch'), None),
    # a material animation with a texture track (kind 6), and a cutscene's model with visibility animations (kind 2)
    (BASE + ['rfset GetItem/GtEvNet.bch 0 0', 'rfset Demo/Demo7.bch 0 0'], None),
    # an animation with no frames (the slots' frames none)
    (BASE + ['rfset PlayerItem/BoomerangA.bch 0 0'], None),
    # a file with no models (no model given: the instance's lookup by the empty name), and one the archive lacks
    (BASE + _set('TitleCamera.bch'), 'fault@53340c'),
    (BASE + _set('Nothing.bch'), 'fault@16d064'),
    # no room in the task's heap: for the "Filter" heap (the file then loaded in the current heap); with room for the
    # file and its instance, none for the animator; for none of its arrays (its table's then faults); for its slots
    # alone; for the slots' block; for the plays and slots but the table; for the steps alone
    (BASE + ['rfill 0'] + _set('GlassFilter.bch'), 'fault@566394'),
    (BASE + ['rfill 179d8'] + _set('PESlitFilter.bch'), 'fault@16a2a8'),
    (BASE + ['rfill 17a80'] + _set('PESlitFilter.bch'), 'fault@16a2d8'),
    (BASE + ['rfill 17b00'] + _set('PESlitFilter.bch'), None),
    (BASE + ['rfill 17b80'] + _set('PESlitFilter.bch'), 'fault@3fa418'),
    (BASE + ['rfill 3980'] + _set('SlitChange.bch'), None),
    (BASE + ['rfill 3a80'] + _set('SlitChange.bch'), None),
    # the start-up's filter set up again: its heap destroyed first, the .bch file let go of before the instance
    (BASE + _set('PEFilter.bch', keep=1), 'notported@4d0a60'),
]


@test('startup_post_filter', sources=startup_run.SOURCES + ME)
def post_filter(c):
    startup_run.run(c, 'startup_post_filter', [(NORMAL, o, s) for o, s in CASES], waive=WAIVE, functions=FUNCTIONS)
