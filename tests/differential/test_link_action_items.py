"""Six small kinds of Link's state actions (src/game/player/action_items, docs/link.md, "The item kinds"): the shield
(kind 3), the Fire Rod (4), the bow (5), the boomerang (10), the Sand Rod (12) and the Ice Rod (13), each kind's
constructor, destructor, enter and frame handlers with the helpers only they call (0x001DB5B4, 0x0051131C,
0x001488B8), run as the original's own code and as ours through the state machine's world
(test_link_state_machine.py). A kind is entered from Wait (kind 0's action left, the kind's built and entered), its
frame handler run with `frame M STATE 0`, and left back to Wait (its destructor)."""
from check import test
import test_link_state_machine as sm

SRC = sm.SRC + ['tests/differential/test_link_action_items.py', 'src/game/player/action_items.h',
                'src/game/player/action_items.cpp', 'src/game/player/action_wait.h', 'src/game/player/state_action.h']

# The machine's world, with the Player's +0x5F8 gauge, the type objects' guards set (made already), an actor array,
# list entries for 0x005841A8 and a matrix for 0x0053ED3C.
IWORLD = sm.WORLD + '''part Gauge 5F8 @Player
set Player m5F8 @Gauge
set Gauge m10 f:600
global 725B24 1
global 726E88 1
global 7279C0 1
block Act Actor 3
set Act.0 m2CC 51
set Act.1 m2CC 52
set Act.2 m2CC 53
block L Ptr 5
block Prof Raw
block Hand Mtx34
set Hand m 1,2,3,4.5,5,6,7,-2.25,9,10,11,3.5
set Player m3D0 f:1.5
set Player m3D4 f:-0.5
set Player m3D8 f:2.25
'''

STILL = 'set Sword m24 f:0\n'


def into(state, setup='', params=''):   # the kind entered from Wait
    return IWORLD + setup + '\nrequest M %s %s\nchange M\n' % (state, params)


def frame(state, before='', setup='', frames=None):
    """`setup` before the kind is entered, `before` after, then its frame handler and a dump."""
    f = 'set M frames %X\n' % frames if frames is not None else ''
    return into(state, setup) + before + '\n' + f + 'frame M %s 0\ndump\n' % state


def leave(state, setup='', before=''):   # entered, then back to Wait
    return into(state, setup) + before + '\nrequest M 0\nchange M\ndump\n'


SPEEDS = ['f:0.5', 'f:0', 'f:-0', 'f:nan', 'f:-1', '1']   # the +0x5FC part's +0x24: above 0 or not (NaN not)


@test('link_items_shield', sources=SRC)
def items_shield(c):
    """Kind 3 (0x0034B1C0, 0x0034AFD0, 0x0034AFD4): ShieldUp and ShieldWait entered and left; their frames with
    0x002D55E8 or 0x002D5A38 answering, ShieldUp's way from the stick for frames up to 5 (each eighth's edges), the
    model's +0x3C ended, the button let go (Wait or Move by the stick, NaN included) or held (the sound on frame 2),
    ShieldWait's button, and another state given."""
    sm.run_case(c, 'enter 31, leave', leave('31'))
    sm.run_case(c, 'enter 32, leave', leave('32'))
    for st in ('31', '32'):
        sm.run_case(c, '%s, 0x002D55E8' % st, frame(st, 'ret call2D55E8 1'))
        sm.run_case(c, '%s, 0x002D5A38' % st, frame(st, 'ret call2D5A38 1'))
        for sp in SPEEDS:
            sm.run_case(c, '%s, let go, %s' % (st, sp), frame(st, 'set Sword m24 %s' % sp, frames=9))
        sm.run_case(c, '%s, held' % st, frame(st, 'ret in54C9CC 1', frames=9))
    for way in ['0', 'FFFFFFF', '10000000', 'EFFFFFFF', 'F0000000', 'FFFFFFFF', '9ABCDEF0']:
        for n in (0, 5, 6):
            sm.run_case(c, '31, way %s, frame %d' % (way, n),
                        frame('31', 'set Buf m58 77\nret call54C998 %s\nret in54C9CC 1' % way, frames=n))
    sm.run_case(c, '31, ended', frame('31', 'ret call53EDBC 1', frames=9))
    for n in (1, 2, 3):
        sm.run_case(c, '31, held, frame %d' % n, frame('31', 'ret in54C9CC 1', frames=n))
    sm.run_case(c, 'another state', into('31') + 'frame M 33 0\ndump\n')


@test('link_items_fire', sources=SRC)
def items_fire(c):
    """Kind 4 (0x00366118, 0x0036613C, 0x00365E40, 0x00365EE0): FireShotWait's way and sound, FireShot's gauge and
    the machine's +0xC7; leaving sets +0xC7. The frame: 0x0052E5E4 with 8 (none: Wait or Move); FireShotWait's turn to
    the nearest eighth, the button let go (0x0054CAB4) kept at +0x71 across frames, FireShot after frame 5; FireShot's
    early Move by the second channel's frame less its end against 25.0 as a word (NaN and negatives included), its end,
    and the fire at 0x0053EE40's frame 10 (0x0018B874, strong at the Player's +0x454 of 3 and up)."""
    sm.run_case(c, 'enter 33, leave', leave('33', before='set M mC7 0'))
    sm.run_case(c, 'enter 34, leave', leave('34'))
    for sp in SPEEDS[:4]:
        sm.run_case(c, 'no item, %s' % sp, frame('33', 'set Sword m24 %s' % sp))
    ok = 'ret call52E5E4 1\n'
    for st in ('33', '34'):
        sm.run_case(c, '%s, 0x002D55E8' % st, frame(st, ok + 'ret call2D55E8 1'))
    sm.run_case(c, '33, 0x002D5A38', frame('33', ok + 'ret call2D5A38 1'))
    for way in ['0', 'FFFFFFF', '10000000', 'F0000000', '9ABCDEF0']:
        for n in (4, 5):
            sm.run_case(c, '33, way %s, let go, frame %d' % (way, n),
                        frame('33', ok + 'set Player m3E8 %s\nret in54CAB4 1' % way, frames=n))
    sm.run_case(c, '33, held', frame('33', ok, frames=9))
    sm.run_case(c, '33, let go before', frame('33', ok + 'set Buf k4m71 1', frames=4))
    sm.run_case(c, '33, let go before, frame 5', frame('33', ok + 'set Buf k4m71 1', frames=5))
    sm.run_case(c, '33, two frames', into('33') + ok + 'ret in54CAB4 1\nset M frames 3\nframe M 33 0\n'
                'ret call52E5E4 1\nset M frames 6\nframe M 33 0\ndump\n')
    for gap in [('41C80000', '0'), ('41C80001', '0'), ('0', '41C80000'), ('C1C80000', '0'), ('7FC00000', '0'),
                ('FFC00000', '0'), ('0', '7F800000')]:
        for sp in ('f:0.5', 'f:0', 'f:nan'):
            sm.run_case(c, '34, frame %s end %s, %s' % (gap[0], gap[1], sp),
                        frame('34', ok + 'set Sword m24 %s\nret animFrame %s\nret animEnd %s' % (sp, gap[0], gap[1])))
    sm.run_case(c, '34, ended', frame('34', ok + STILL + 'ret call53EDBC 1'))
    sm.run_case(c, '34, ended, pushed', frame('34', ok + 'ret animFrame 42000000\nret call53EDBC 1'))
    for lvl in ('2', '3', '4'):
        sm.run_case(c, '34, fire, level %s' % lvl,
                    frame('34', ok + STILL + 'ret call53EE40 1\nset Player m454 %s\nset Player m2CC 99' % lvl))
    sm.run_case(c, '34, nothing', frame('34', ok + STILL))


@test('link_items_bow', sources=SRC)
def items_bow(c):
    """Kind 5 (0x0028E3D0, 0x0028E084, 0x0028E210): the bow at the Player's +0x644 kept when of its type (none, not
    of it, of it); BowWait's way to the nearest eighth (0x0051D134) and sound, BowShot's arrows (three at the Player's
    +0x444 of 3, [0x00711088] either side), sound and gauge; +0x74 cleared on each enter. The frame: 0x0052E5E4 with
    4; BowWait's turn, the button let go (0x0054CA3C) at +0x74, BowShot from frame 10; BowShot's turn, early Move
    against 4.0 as a word, and its end from frame 12."""
    for setup in ('', 'set Player m644 @Act.0', 'set Player m644 @Act.0\nret actorType0 1'):
        sm.run_case(c, 'built, %s' % setup.replace('\n', ', '), leave('35', setup))
    for way in ['0', 'FFFFFFF', '10000000', '17FFFFFF', '18000000', 'F0000000', 'F7FFFFFF', 'F8000000', 'FFFFFFFF',
                '9ABCDEF0']:
        sm.run_case(c, 'enter 35, way %s' % way, into('35', 'ret call54C998 %s' % way) + 'dump\n')
    for lvl in ('2', '3'):
        for ang in ('0', '3000000', 'FA000000'):
            sm.run_case(c, 'enter 36, level %s, way %s' % (lvl, ang),
                        IWORLD + 'set Player m644 @Act.0\nret actorType0 1\nset Player m444 %s\nrequest M 35\nchange M\n'
                        'set Buf m58 %s\nset Buf k5m74 1\nrequest M 36\nchange M\ndump\n' % (lvl, ang))
    sm.run_case(c, 'enter 36, no bow', into('35') + 'request M 36\nchange M\ndump\n')
    for sp in SPEEDS[:4]:
        sm.run_case(c, 'no item, %s' % sp, frame('35', 'set Sword m24 %s' % sp))
    ok = 'ret call52E5E4 1\n'
    sm.run_case(c, '35, 0x002D55E8', frame('35', ok + 'ret call2D55E8 1'))
    sm.run_case(c, '35, 0x002D5A38', frame('35', ok + 'ret call2D5A38 1'))
    for n in (9, 10):
        sm.run_case(c, '35, let go, frame %d' % n, frame('35', ok + 'set Buf m58 20000000\nret in54CA3C 1', frames=n))
        sm.run_case(c, '35, let go before, frame %d' % n, frame('35', ok + 'set Buf k5m74 1', frames=n))
    sm.run_case(c, '35, held', frame('35', ok, frames=20))
    for gap in [('40800000', '0'), ('40800001', '0'), ('C0800000', '0'), ('7FC00000', '0'), ('0', 'FF800000')]:
        for sp in ('f:0.5', 'f:0', 'f:nan'):
            for n in (11, 12):
                sm.run_case(c, '36, frame %s end %s, %s, frame %d' % (gap[0], gap[1], sp, n),
                            frame('36', ok + 'set Buf m58 40000000\nset Sword m24 %s\nret animFrame %s\nret animEnd %s\n'
                                  'ret call53EDBC 1' % (sp, gap[0], gap[1]), frames=n))
    sm.run_case(c, '36, not ended', frame('36', ok + STILL, frames=12))


@test('link_items_boomerang', sources=SRC)
def items_boomerang(c):
    """Kind 10 (0x0038B648, 0x0038B424, 0x0038B4C0) and 0x001DB5B4: the Player's +0x654 kept; both enters' way and
    BoomerangShot's sound. The frame: 0x0052E5E4 with 3; BoomerangWait ends unless the +0x604's +0x324 bit 1 or 8 or
    +0x168, else turns, and BoomerangShot on the button (0x0054CE94) from frame 10; BoomerangShot's turn, the throw on
    frame 5 with the gauge, and its end. The throw: one out already (the Player's +0x62C found), or with +0x440 at 3
    the actors of kind 0x37 counted (0 to 3); the place in 0x0053ED3C's matrix, the reach along the way
    (0x004D80A4), the height, the kind by +0x440 (0x35, 0x36, 0x37) and the block given to 0x004C4AF4."""
    sm.run_case(c, 'enter 4A, leave', leave('4A', 'set Player m654 1234'))
    sm.run_case(c, 'enter 4B', into('4B', 'ret call54C998 1357') + 'dump\n')
    for sp in SPEEDS[:4]:
        sm.run_case(c, 'no item, %s' % sp, frame('4A', 'set Sword m24 %s' % sp))
    ok = 'ret call52E5E4 1\n'
    sm.run_case(c, '4A, 0x002D55E8', frame('4A', ok + 'ret call2D55E8 1'))
    for g in ('0', '1', '8', '6', 'F7'):
        sm.run_case(c, '4A, +0x324 %s' % g, frame('4A', ok + 'set Gnd m324 %s\nret in54CE94 1' % g, frames=10))
    sm.run_case(c, '4A, +0x168', frame('4A', ok + 'set Gnd m168 1\nret in54CE94 1', frames=10))
    for n in (9, 10):
        sm.run_case(c, '4A, button, frame %d' % n, frame('4A', ok + 'set Gnd m324 1\nret in54CE94 1', frames=n))
    sm.run_case(c, '4A, no button', frame('4A', ok + 'set Gnd m324 1', frames=12))
    for n in (4, 6):
        sm.run_case(c, '4B, frame %d' % n, frame('4B', ok + 'ret call53EDBC 1', frames=n))
    sm.run_case(c, '4B, not ended', frame('4B', ok, frames=7))
    throw = ok + 'set Buf m58 2C000000\nret call53ED3C @Hand\nret facing 3F000000 40000000 C0400000\nret actorProfile @Prof\nret spawnActor @Act.1\nset Player m2CC 77\n'
    for lvl in ('0', '1', '2'):
        sm.run_case(c, '4B, throw, +0x440 %s' % lvl, frame('4B', throw + 'set Player m440 %s' % lvl, frames=5))
    sm.run_case(c, '4B, one out', frame('4B', throw + 'ret actorById @Act.2', frames=5))
    ends = 'set Player m440 3\nset Game m3DBC0 @L.0\nset Game m3DBC8 @Snd\n'
    for found in ('@Snd', '@L.1 @Snd', '@L.1 @L.2 @Snd', '@L.1 @L.2 @L.3 @Snd', '@L.1 @L.2 @L.3 @L.0 @Snd'):
        sm.run_case(c, '4B, three, found %s' % found,
                    frame('4B', throw + ends + 'ret call5841A8 %s' % found, frames=5))
    sm.run_case(c, '4B, throw, still', frame('4B', throw.replace('ret facing 3F000000 40000000 C0400000\n', '') +
                                                 'set Player m3D0 f:4.5\nset Player m3D8 f:-2.25', frames=5))


@test('link_items_sand', sources=SRC)
def items_sand(c):
    """Kind 12 (0x003665B4, 0x003665D4, 0x00366158, 0x003662C8) and 0x001488B8: SandRodWait's way to its nearest
    quarter, the sand raised (0x00148724, strong at the Player's +0x450 of 3 and up) and its number kept, the sound;
    SandRodShot's sand (of its type: 0x00147DBC), gauge and +0xC7; leaving lets the sand go (0x00147DA0) and sets
    +0xC7. The frame: 0x0052E5E4 with 7; SandRodWait's turn and SandRodShot on the button let go (0x0054CC2C) from
    frame 10 with its sound; SandRodShot's end or early Move against 10.0 as a word; SandRodDestroy's sand on frame 15
    (0x00148354) and its end."""
    for way in ['0', '1FFFFFFF', '20000000', 'DFFFFFFF', 'E0000000', '9ABCDEF0']:
        for lvl in ('2', '3'):
            sm.run_case(c, 'enter 53, way %s, level %s' % (way, lvl),
                        into('53', 'ret call54C998 %s\nset Player m450 %s\nset Player m624 31\nret call148724 44' % (way, lvl)) + 'dump\n')
    for typed in ('', 'ret actorById @Act.0', 'ret actorById @Act.0\nret actorType0 1'):
        sm.run_case(c, 'enter 54, %s' % typed.replace('\n', ', '), into('54', typed) + 'dump\n')
        sm.run_case(c, 'leave, %s' % typed.replace('\n', ', '), leave('55', before=typed + '\nset M mC7 0'))
    for sp in SPEEDS[:4]:
        sm.run_case(c, 'no item, %s' % sp, frame('53', 'set Sword m24 %s' % sp))
    ok = 'ret call52E5E4 1\n'
    for st in ('53', '54', '55'):
        sm.run_case(c, '%s, 0x002D55E8' % st, frame(st, ok + 'ret call2D55E8 1'))
    sm.run_case(c, '53, 0x002D5A38', frame('53', ok + 'ret call2D5A38 1'))
    for n in (9, 10):
        sm.run_case(c, '53, let go, frame %d' % n, frame('53', ok + 'set Buf m58 40000000\nret in54CC2C 1', frames=n))
    sm.run_case(c, '53, held', frame('53', ok, frames=10))
    for gap in [('41200000', '0'), ('41200001', '0'), ('C1200000', '0'), ('7FC00000', '0')]:
        for sp in ('f:0.5', 'f:nan'):
            for ended in ('0', '1'):
                sm.run_case(c, '54, frame %s, %s, ended %s' % (gap[0], sp, ended),
                            frame('54', ok + 'set Sword m24 %s\nret animFrame %s\nret animEnd %s\nret call53EDBC %s'
                                  % (sp, gap[0], gap[1], ended)))
    sm.run_case(c, '54, still', frame('54', ok + STILL))
    for n in (14, 15):
        for typed in ('', 'ret actorById @Act.0', 'ret actorById @Act.0\nret actorType0 1'):
            sm.run_case(c, '55, frame %d, %s' % (n, typed.replace('\n', ', ')),
                        frame('55', ok + typed + '\nret call53EDBC 1', frames=n))


@test('link_items_ice', sources=SRC)
def items_ice(c):
    """Kind 13 (0x00347F08, 0x00347F28, 0x00347B98, 0x00347D08) and 0x0051131C: IceRodWait's way to the nearest
    eighth and the shot made (its block for 0x004C4AF4: the profile 0x33, the place, the way, +0x44 1.0 at the
    Player's +0x458 of 3 and up, +0x2C0's bit 0; 0x004D80A4 and 0x0051E5F8), its number kept, the sound; IceRodShot's
    shot (of its type: 0x00510388) and gauge; leaving lets it go (0x00510288) and sets +0xC7. The frame: 0x0052E5E4
    with 9; IceRodWait's turn and IceRodShot on the button let go (0x0054CBB4) from frame 10 with its sound;
    IceRodShot's end or early Move against 10.0, and +0xC7 cleared."""
    spawn = 'ret facing 3F800000 0 BF800000\nret actorProfile @Prof\nret spawnActor @Act.2\n'
    for way in ['0', 'FFFFFFF', '10000000', '9ABCDEF0']:
        for lvl in ('2', '3'):
            sm.run_case(c, 'enter 56, way %s, level %s' % (way, lvl),
                        into('56', spawn + 'ret call54C998 %s\nset Player m458 %s' % (way, lvl)) + 'dump\n')
    for typed in ('', 'ret actorById @Act.0', 'ret actorById @Act.0\nret actorType0 1'):
        sm.run_case(c, 'enter 57, %s' % typed.replace('\n', ', '), into('57', typed) + 'dump\n')
        sm.run_case(c, 'leave, %s' % typed.replace('\n', ', '), leave('57', before=typed + '\nset M mC7 0'))
    for sp in SPEEDS[:4]:
        sm.run_case(c, 'no item, %s' % sp, frame('56', setup=spawn, before='set Sword m24 %s' % sp))
    ok = 'ret call52E5E4 1\n'
    for st in ('56', '57'):
        sm.run_case(c, '%s, 0x002D55E8' % st, frame(st, setup=spawn if st == '56' else '', before=ok + 'set M mC7 1\nret call2D55E8 1'))
    sm.run_case(c, '56, 0x002D5A38', frame('56', setup=spawn, before=ok + 'ret call2D5A38 1'))
    for n in (9, 10):
        sm.run_case(c, '56, let go, frame %d' % n, frame('56', setup=spawn, before=ok + 'set Buf m58 40000000\nret in54CBB4 1', frames=n))
    sm.run_case(c, '56, held', frame('56', setup=spawn, before=ok, frames=10))
    for gap in [('41200000', '0'), ('41200001', '0'), ('C1200000', '0'), ('7FC00000', '0')]:
        for sp in ('f:0.5', 'f:nan'):
            for ended in ('0', '1'):
                sm.run_case(c, '57, frame %s, %s, ended %s' % (gap[0], sp, ended),
                            frame('57', ok + 'set M mC7 1\nset Sword m24 %s\nret animFrame %s\nret animEnd %s\n'
                                  'ret call53EDBC %s' % (sp, gap[0], gap[1], ended)))
    sm.run_case(c, '57, still', frame('57', ok + 'set M mC7 1\n' + STILL))
    sm.run_case(c, 'another state', into('56', spawn) + 'frame M 31 0\ndump\n')
