"""Link's small parts (src/game/player/player_parts, docs/link.md): the slit image at Player +0x61C with its four
states, and the parts at +0x5F8, +0x5FC, +0x610 and +0x618, each run as the original and as ours through the Link
harness (tests/link/link_harness.py), on the effect slots' stubs (test_link_effect_slots.py) and these commands:

    slit NAME                  the slit image (0x002D4C30), given the case's EffectTable (the Player constructor
                               passes [0x00711010]+0x10)
    slitcall NAME change N     the change of state (0x00663BDC)
    slitcall NAME execute      the current state's per-frame handler, from the machine's table
    states NAME                each state's name and its enter, per-frame and exit handlers (as addresses)
    part NAME KIND [@ARG]      a part as the Player constructor makes it: 5F8; 5FC @PLAYER; 618 @PART614; 610 @PLAYER

A block named Input stands for the game's input singleton: the original finds it at [0x007124F0].
"""
import struct

from check import test
import test_link_effect_slots as slots

H = slots.H
SRC = slots.SRC + ['tests/differential/test_link_effect_slots.py']

H.add_type('Input', 0x670, {'m340': (0x340, 'u'), 'random': (0x660, '-')})
H.add_type('Big', 0x400, {})
H.add_type('EffectRes', 0xE0, {'count': (0xD4, 'u'), 'list': (0xDC, 'p')})
H.add_type('EffectResHandle', 4, {'res': (0, 'p')})
# A state machine's log, its two parts and their lines (src/game/common/state_mgr.h)
H.add_type('StateLog', 0x40, {'a': (0x20, 'p'), 'b': (0x24, 'p'), 'onA': (0x3B, 'b'), 'onB': (0x3C, 'b')})
H.add_type('StateLogA', 0x3C, {'lines': (0x38, 'p')})
H.add_type('StateLogB', 0x28, {'lines': (0x24, 'p')})
H.add_type('StateLogLine', 0xC, {'frame': (4, 'u')})
H.add_type('SlitImage', 0x3C, {
    'count': (0, 'u'), 'current': (4, 'b'), 'previous': (5, 'b'), 'states': (6, 'b'), 'nameNum': (8, 'u'),
    'names': (0xC, '-'), 'timeline': (0x10, 'p'), 'owner': (0x14, 'p'), 'enter': (0x18, 'p'), 'execute': (0x1C, 'p'),
    'exit': (0x20, 'p'), 'set': (0x24, 'p'), 'anim': (0x28, 'p'), 'frame': (0x2C, 'u'), 'fadeFrames': (0x30, 'u'),
    'fadeStep': (0x34, 'f'), 'm38': (0x38, 'b')})
H.add_type('Part5F8', 0x3C, {
    'heap': (4, 'p'), 'm10': (0x10, 'f'), 'm14': (0x14, 'f'), 'm18': (0x18, 'u'), 'm1C': (0x1C, 'u'), 'm20': (0x20, 'u'),
    'm24': (0x24, 'f'), 'm28': (0x28, 'f'), 'm30': (0x30, 'f'), 'm34': (0x34, 'f'), 'm38': (0x38, 'b'),
    'm39': (0x39, 'b')})
H.add_type('Part5FC', 0x38, {
    'heap': (4, 'p'), 'player': (0x10, 'p'), 'input': (0x14, 'p'), 'm18': (0x18, 'u'), 'm1C': (0x1C, 'u'),
    'm20': (0x20, 'u'), 'm24': (0x24, 'f'), 'm28': (0x28, 'f'), 'm2C': (0x2C, 'u'), 'm30': (0x30, 'f'),
    'm34': (0x34, 'f')})
H.add_type('Part618', 0x34, {
    'heap': (4, 'p'), 'part': (0x10, 'p'), 'm14': (0x14, 'f'), 'm18': (0x18, 'f'), 'm1C': (0x1C, 'f'),
    'm20': (0x20, 'f'), 'm24': (0x24, 'f'), 'm28': (0x28, 'f'), 'm2C': (0x2C, 'b'), 'm2D': (0x2D, 'b'),
    'm30': (0x30, 'u')})
H.add_type('Part610', 0x20, {
    'm04': (4, 'u'), 'm08': (8, 'u'), 'm0C': (0xC, 'u'), 'm10': (0x10, 'b'), 'm14': (0x14, 'u'), 'm18': (0x18, 'u'),
    'player': (0x1C, 'p')})

PARTS = {'5F8': 0x002D40FC, '5FC': 0x0031E4DC, '618': 0x002D1348, '610': 0x0038F174}


class PartsWorld(slots.SlotWorld):
    def word(self, a):
        return struct.unpack('<I', self.o.read(a, 4))[0]

    def c_slit(self, name):
        self.c_block(name, 'SlitImage')
        self.o.call(0x002D4C30, [self.blocks[name][0], self.blocks['EffectTable'][0]])

    def c_part(self, name, kind, arg='0'):
        self.c_block(name, 'Part' + kind)
        a = self.blocks[name][0]
        # the Player in r1, or for +0x618 its +0x614 object in r2
        self.o.call(PARTS[kind], [a, 0, self.addr(arg)] if kind == '618' else [a, self.addr(arg)])

    def c_slitcall(self, name, method, n='0'):
        a = self.blocks[name][0]
        if method == 'change':
            self.o.call(0x00663BDC, [a, int(n, 16)])
            return
        current = struct.unpack('<b', self.o.read(a + 4, 1))[0]
        fn = self.word(self.word(a + 0x1C) + 8 * current)
        if fn:
            self.o.call(fn, [a])

    def c_states(self, name):
        a = self.blocks[name][0]
        names = self.word(a + 0xC)
        for i in range(self.o.read(a + 6, 1)[0]):
            text = self.cstr(self.word(names + 0x24 * i + 4))[1:-1] if names else '-'
            ex = self.word(self.word(a + 0x20) + 8 * i)
            self.out.append('N %d %s %X %X %X' % (i, text, self.word(self.word(a + 0x18) + 8 * i),
                                                    self.word(self.word(a + 0x1C) + 8 * i), 0xFFFFFFFF if ex else 0))


def run_case(c, label, text):
    slots.run_case(c, label, text, world=PartsWorld)


# The slit image's world: its effect through the table's +0x18, a set of three emitters, the animation and its
# frames, the tables and names the machine takes from the heap, and the input singleton.
SLIT = '''
block EffectTable EffectTable
block Res EffectRes
block ResList Word 2
set ResList.0 w 5110
set Res list @ResList
set Res count 2
block Handle EffectResHandle
set Handle res @Res
set EffectTable m18 @Handle
block Em EmitterData 3
set Em.0 flags 0401
set Em.0 c0 11223344
set Em.1 flags 1234
set Em.2 flags FBFF
set Em.2 c0 AABBCCDD
block Data EmitterSetData
set Data list @Em
set Data emitters 3
block Sets EmitterSet 1
set Sets data @Data
set Sets flags 20
block Mem Raw
block Anim ModelAnim
block Frames AnimFrame 2
set Anim frames 2
set Anim frame @Frames
set Frames.0 m14 f:30
block Heap1 Big
block Heap2 Big
block Heap3 Big
block Input Input
ret createEmitterSet @Sets
ret allocate @Mem
ret makeModelAnim @Anim
ret heapNew @Heap1 @Heap2
ret heapNewIn @Heap3
'''


@test('link_slit_image', sources=SRC)
def slit_image(c):
    """0x002D4C30: the slit image's set and animation made, its machine built (names, handler table 0x006A3340) and
    put to Sleep (0x00663BDC, 0x004D02B0, 0x004D02E8), and the animation started at a random frame up to the first
    frame's end, rounded up."""
    for label, rand, end, m08, count in [
            ('start', '0', '30', '0', '2'), ('top', 'FFFFFFFF', '30', '7', '2'), ('half', '80000000', '29.5', '5', '0'),
            ('fraction', '12345678', '30', '0', '2'), ('end 0', '9ABCDEF0', '0', '0', '2'),
            ('negative end', 'C0000000', '-10', '0', '2'), ('nan end', '40000000', 'nan', '0', '2'),
            ('the same frame', '80000000', '30', '15', '2'), ('-0', '0', '-0', '0', '1'),
            # just past frame 1 exactly, but the float rounding of the number lands on it
            ('rounding', '8888892', '30', '0', '2')]:
        run_case(c, label, SLIT + '''
set Frames.0 m14 f:%s
set Frames.0 m08 f:%s
set Res count %s
ret randomU32 %s
slit S
states S
dump
''' % (end, m08, count, rand))


@test('link_slit_image_states', sources=SRC)
def slit_states(c):
    """The slit image's states: FadeIn (0x002D481C, 0x002D46AC) and FadeOut (0x002D4868, 0x002D4760) set the first
    emitter's alpha frame by frame (0x004CF5B0) and move on to Active and Sleep at the end; Sleep and Active do nothing
    each frame."""
    head = SLIT + '''
ret randomU32 0
slit S
'''
    for state in ['1', '3']:
        for label, frames, step, start in [('10 frames', 'A', 'f:0.1', '0'), ('3 frames', '3', 'f:0.33333334', '0'),
                                           ('no length', '0', 'f:0.1', '0'), ('step 2', '4', 'f:2', '0'),
                                           ('step -0.3', '4', 'f:-0.3', '0'), ('nan step', '4', 'f:nan', '0'),
                                           ('started late', '5', 'f:0.2', '9'), ('huge', 'FFFFFFFF', 'f:1e-9', 'FFFFFFF0')]:
            case = head + 'slitcall S change %s\nset S fadeFrames %s\nset S fadeStep %s\nset S frame %s\ndump\n' % (
                state, frames, step, start)
            case += 'slitcall S execute\ndump\n' * 14
            run_case(c, 'state %s %s' % (state, label), case)
    run_case(c, 'sleep and active', head + '''
slitcall S execute
slitcall S change 2
slitcall S execute
dump
slitcall S change 0
slitcall S execute
dump
''')


@test('link_player_parts', sources=SRC)
def player_parts(c):
    """The parts at +0x5F8 (0x002D40FC), +0x5FC (0x0031E4DC), +0x618 (0x002D1348) and +0x610 (0x0038F174, with its base
    0x0035D69C)."""
    run_case(c, 'parts', '''
block Player Player
set Player m2CC 12345
block P614 Player614
block Input Input
block A Raw
part A5F8 5F8
part A5FC 5FC @Player
part A618 618 @P614
part A610 610 @Player
dump
''')
