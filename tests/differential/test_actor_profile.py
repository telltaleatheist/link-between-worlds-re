"""What an actor's own file says, put in its profile (0x00324AC4, src/game/actor/profile_file.cpp), against the original in Unicorn
after main (tests/objects/life_run.py's 'lvfile', 'lvprofs' and 'lvcalled'): made-up files with every name there is and some that
are none, values of every type, lists too short and too long; and the player's own. docs/stages.md, "The player's profiles"."""
import os
import random

import startup_run
import szs_reader
from byaml_file import F32, Raw, build
from check import test
from test_actor_life import BOOT, world
from test_stage_file import ARCHIVES, NORMAL

ME = ['tests/differential/test_actor_profile.py', 'tests/differential/test_actor_life.py', 'tests/differential/test_stage_file.py',
      'tests/objects/byaml_file.py', 'tests/objects/link_file.py', 'tools/szs_reader.py']
FUNCTIONS = [(0x00324AC4, 0x530), (0x00393508, 0x114), (0x0011F890, 204), (0x0011FBD4, 0x1A0), (0x00436758, 204), (0x00436824, 0x818), (0x0043377C, 0x1AC),
             (0x00433944, 0x16C), (0x00433B08, 0x180), (0x004349EC, 204), (0x00434AB8, 0x164), (0x00434C3C, 0x128)]
DROPS = ('Empty Normal_Low Normal Normal_High Rupee_Low Rupee Rupee_High Heart Rupee_1 Rupee_5 Rupee_20 Rupee_50 Rupee_100 Rupee_300 Fairy Magic Bee '
         'Grass MediumSoldier LiverPurple LiverBlue LiverYellow Rare Grass_Giri_Light Grass_Giri_Dark').split()
WEAPONS = ('Object FirePillar IcePillar Magic Shield Sword SwordBeam Arrow Hammer Hookshot Boomerang Tornade ShockWave Kandelaar Insectnet Bomb Bomber '
           'Body').split()
LISTS = ('Unknown MapObj Enemy EnemyItem Npc Object Tag Area PlayerBody PlayerSword PlayerHammer PlayerShield PlayerItem DoAction '
         'PlayerFlatBody').split()
DAMAGES = 'Normal Middle Big Boyoyon Boyoyon2 Piyori BiriBiri FireDamage FireDamageBig IceDamage'.split()
ELEMENTS = 'Normal Fire Sand Ice'.split()
PEOPLE = ('ShopManItem ShopManItemUra ItemHusband ShopManFortune ShopManFortuneUra NPCOctorok MiddleMan DressWoman OldLady KakarikoBoy '
          'NpcGameStadiumBoy MobWoman MiddleLady KakarikoGirl NpcGameStadiumGirl Dwarf DwarfUra BlacksmithWife BlacksmithWifeUra Blacksmith '
          'BlacksmithUra OldLadyUra MaskPriest MaskWoman GuardMan MaskMan NpcGameGiriGiriUra NpcGameGiriGiri NpcGameTower GossipMan '
          'MiniGameKokko CustomerUra Customer BirdLift Priest PriestUra CrossOldMan ZoraAttendant ShopManBomb NpcGameTreasure '
          'NpcGameTreasureUra DungeonStart DungeonGoal Danpei DanpeiUra Thief ThiefGirl Climber BridgeMan BridgeManUra TreasureHunter '
          'TreasureHunterUra MilkBarMaster MilkBarMasterUra NpcSoldier BugMan NPCHinox BardFlute MiddleManUra Scholar Commander NpcKinSta '
          'ShopManKinSta ShopManMagic ShopManMagicUra ShopManGoldenBee ShopManItemLake ShopManItemLakeUra LakeMan Bard FairyBigRupee '
          'NpcGameRaceStart NpcGameRaceGoal ShopManStallkeeper FairyBig BardFluteUra MiddleLadyUra TurtleMother TurtleWall TurtleBullied '
          'TurtleTurn CommanderUra MobWomanUra ShadowLink BirdUra').split()
NO_NAMES = ['None', 'Unknown', '', 'normal', 'Normal ', 'Norma', 'Fir', 'Swords', 'ENEMY', '\u00e9', 'x' * 200]
GUARD = 'the static\'s guard (0x00100174) answers 0 only when another thread filled the names in since its byte was read'
COUNTED = 'the number looked up is the loop\'s own, from 0 on: it is never -1'
KNOWN = 'the row\'s number is the loop\'s own, below 0x12'
# Texts and addresses among the code, jumped over (0x00324E70, 0x00436B8C)
TEXTS = [(at, 'run') for first, past in ((0x00324E74, 0x00324EBC), (0x00436B94, 0x00436F30)) for at in range(first, past, 4)]
SHORT = 'the compare of two names gives up past 0x40000 characters: the names of its own list have ended long before'
ENDS = [(at, 'failed') for at in (0x0011F920, 0x004367E8, 0x004338EC, 0x004339D8, 0x00433A74, 0x00434A7C, 0x00434BE0)]
WAIVE = TEXTS + ENDS + [(at, 'held') for at in (0x0011FC04, 0x00436864, 0x004337CC, 0x00433B68, 0x00434B08, 0x00434C6C)] + [   # GUARD
    (0x004337A4, 'held'), (0x004337A8, 'held'), (0x004337AC, 'held'), (0x00434AE0, 'held'), (0x00434AE4, 'held'), (0x00434AE8, 'held'),   # COUNTED
    (0x00324FCC, 'failed')]   # KNOWN
KEYS = ['IsValid', 'IsClip', 'LightType', 'GroundColor', 'MassByteSize', 'RotaionScale', 'RotateNorthScale', 'ExecutableDistance', 'ExtraName']
REACTION = ['A_Attack', 'A_Damage', 'A_DmgAttr', 'A_Weapon', 'A_Group', 'D_Life', 'D_Release'] + WEAPONS
FLOATS = [0.0, -0.0, 1.0, -2.5, 400.0, 1e-41, 3e38]
NAN = Raw(F32, 0x7FC01234)
INTS = [0, 1, 2, -1, 255, 256, 0x7FFF, 0x8000, -0x8000, 0x12345, 0x7FFFFFFF, -0x80000000]
ODD = [None, True, False, 7, 1.5, 'Normal', [], [1, 2.0], {'X': 1.0}]   # a value of every type


def on(actor, root):
    return 'lvfile %x %s' % (actor, build(root).hex())


def names_cases(case):
    """Every name in every list, and some that are in none."""
    lists = (DROPS, WEAPONS, LISTS, DAMAGES, ELEMENTS, PEOPLE)
    case(['lvfound %x %x %s' % (k, i, n) for k, names in enumerate(lists) for i, n in enumerate(names)] + ['lvfound 1 ffffffff None'])
    ops = [on(4, {'General': {'ExtraName': n}}) for n in PEOPLE + NO_NAMES]
    columns = (('A_Damage', DAMAGES), ('A_DmgAttr', ELEMENTS), ('A_Weapon', WEAPONS), ('A_Group', LISTS), ('D_Release', DROPS))
    for key, names in columns:
        full = names + NO_NAMES
        for i in range(0, len(full), 4):
            ops.append(on(5, {'Reaction': [{key: n} for n in full[i:i + 4]]}))
    case(ops)
    case(['lvcalled 0 %x' % i for i in range(len(DROPS))] + ['lvcalled 1 %x' % (i & 0xFFFFFFFF) for i in [*range(len(WEAPONS)), 0x1F, -1]] +
         ['lvcalled 2 %x' % i for i in range(len(LISTS))] + ['lvcalled 3 %x' % (i & 0xFFFFFFFF) for i in [*range(len(PEOPLE) + 2), -1, 0x80000000]])
    case(['lvcalled 1 5', 'lvcalled 3 5'])   # the first to be asked, no file read before


def values_cases(case):
    """Each key alone with a value of each type, over what was there, and numbers at their edges."""
    ops = [on(6, r) for r in ({}, {'General': None}, {'Collision': None, 'Shadow': None, 'Reaction': None, 'Attack': None})]
    for key in KEYS:
        ops += [on(6, {'General': {key: v}}) for v in ODD + INTS + FLOATS + [NAN]]
    for key in REACTION:
        ops += [on(7, {'Reaction': [{key: v}, {key: w}]}) for v, w in zip(ODD + INTS, INTS + ODD)]
    for part, keys in (('Collision', ('Type', 'Scale')), ('Shadow', ('Type', 'IsXlu', 'Scale', 'Offset'))):
        for key in keys:
            ops += [on(8, {part: [{key: v}, {'Type': 3, key: w}]}) for v, w in zip(ODD + INTS, INTS + ODD)]
        ops += [on(8, {part: [{'IsXlu': Raw(0xD0, 0x100), 'Type': 1}]})]
    for part in ('General', 'Collision', 'Shadow', 'Reaction'):
        ops += [on(9, {part: v}) for v in ODD]
    case(ops)
    case([on(9, v) for v in ([], [1], {'Collision': {'a': {'Type': 1}, 'b': {'Type': 2}}})])   # no hash at all, and a hash for a list


def counts_cases(case):
    """Lists of none to too many, with entries that are nothing: what is too much goes on into what follows."""
    row = lambda i: {'Type': i + 1, 'Scale': {'X': i + 0.5, 'Y': 2.0, 'Z': -3.0}, 'Offset': [1.0, i + 4.0, 7.0], 'IsXlu': bool(i & 1),
                     'D_Life': i + 3, 'A_Attack': i, 'Sword': i + 1, 'Body': i}
    ops = []
    for part in ('Collision', 'Shadow', 'Reaction'):
        for n in range(5):
            ops += [on(10 + n, {part: [row(i) for i in range(n)]}), on(10 + n, {part: [None] + [row(i) for i in range(n)][1:]}),
                    on(10 + n, {part: [5, row(1), 'Normal', row(3)][:n]})]
    case(ops)
    for part, most in (('Collision', 26), ('Shadow', 15), ('Reaction', 6)):   # the last of each goes past the profile's rows
        for n in range(5, most + 1):
            case([on(20, {part: [row(i) for i in range(n)]})])
    for n in (0, 1, 2, 4, 5, 9, 20):
        numbers = [i + 0.25 for i in range(n)]
        case([on(21, {'Collision': [{'Scale': numbers}, {'Type': 2}]}), on(22, {'Collision': [{'Type': 1}] * 3 + [{'Scale': numbers}]}),
              on(23, {'Shadow': [{'Scale': numbers, 'Offset': [9.0] * n}, {'Type': 2}]}), on(24, {'Shadow': [{'Type': 1}] * 3 + [{'Offset': numbers}]}),
              on(25, {'Shadow': [{'Scale': [7, None, 2.0, 'a', NAN][:n]}]})])
    # all of them too long at once: each list goes over what the one before left there
    case([on(26, {part: [row(i) for i in range(n)] for part, n in (('Collision', 9), ('Shadow', 7), ('Reaction', 4))})])


def drawn_cases(case):
    """Whole files of drawn values, one after another on the same few profiles."""
    r = random.Random(454)
    some = lambda d: {k: v for k, v in d.items() if r.random() < 0.85}
    f = lambda: r.choice(FLOATS + [NAN]) if r.random() < 0.2 else r.uniform(-50, 50)
    three = lambda: some({'X': f(), 'Y': f(), 'Z': f()})
    n = lambda: r.choice(INTS) if r.random() < 0.2 else r.randrange(-3, 12)
    for _ in range(6):
        ops = []
        for _ in range(60):
            general = {k: n() for k in KEYS[:5]} | {k: f() for k in KEYS[5:8]} | {'ExtraName': r.choice(PEOPLE + NO_NAMES[:4])}
            root = {'General': some(general),
                    'Collision': [some({'Type': n(), 'Scale': three()}) for _ in range(r.randrange(5))],
                    'Shadow': [some({'Type': n(), 'IsXlu': r.random() < 0.5, 'Scale': three(), 'Offset': three()}) for _ in range(r.randrange(5))],
                    'Reaction': [some({'A_Attack': n(), 'A_Damage': r.choice(DAMAGES + NO_NAMES[:4]), 'A_DmgAttr': r.choice(ELEMENTS + NO_NAMES[:4]),
                                       'A_Weapon': r.choice(WEAPONS + NO_NAMES[:4]), 'A_Group': r.choice(LISTS + NO_NAMES[:4]), 'D_Life': n(),
                                       'D_Release': r.choice(DROPS + NO_NAMES[:4])} | {w: n() for w in WEAPONS}) for _ in range(r.randrange(5))]}
            ops.append(on(r.randrange(100, 104), some(root)))
        case(ops)


def made_up():
    out = []
    for f in (names_cases, values_cases, counts_cases, drawn_cases):
        f(lambda ops: out.append((NORMAL, BOOT + ops, None)))
    return out


def players():
    """The player's: every file, one after another, whatever its name; then all 640 profiles as the actors' object leaves them."""
    archive = szs_reader.open_dump(os.environ['ALBW_DUMP']).open_szs('Archive/ActorProfile.szs')
    files = [bytes(archive.read(e)) for e in archive.entries]
    assert len(files) > 600
    each = ['lvfile %x %s' % (i % 640, f.hex()) for i, f in enumerate(files)]
    return [(NORMAL, BOOT + ['lvprofs'] + each, None), (NORMAL, ARCHIVES + world(0xC00000) + ['lvheaps c', 'lvprofs', 'lvheaps c', 'lvprofs'], None)]


@test('actor_profile', sources=startup_run.SOURCES + ME)
def actor_profile(c):
    """Made-up files: the whole profile after each."""
    startup_run.run(c, 'actor_profile', made_up(), waive=WAIVE, functions=FUNCTIONS, start=BOOT)


@test('actor_profile_player', sources=startup_run.SOURCES + ME)
def actor_profile_player(c):
    """The player's own files: the whole profile after each."""
    startup_run.run(c, 'actor_profile_player', players(), functions=[])
