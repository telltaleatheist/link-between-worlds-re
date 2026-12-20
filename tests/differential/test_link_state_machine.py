"""Link's state machine (src/game/player/state_machine, docs/link.md, "Link's state machine"): its constructor
(0x002933AC), the request (0x002D55D0), the action base (0x002D5C70) and the change of state (0x002908B8), each run as
the original and as ours through the Link harness (tests/link/link_harness.py), with these commands:

    machine NAME @PLAYER        the machine made as the Player constructor makes it; its action buffer is the block Buf
    request NAME STATE [P...]   0x002D55D0 on the machine's action (R: where it answers), the parameters written there
    change NAME                 0x002908B8 (R: what it answers)
    rate f:X                    what the next actor's rate (its vtable +0x60) answers

On the original's side each kind's constructor is traced as `T ctor <address>` when it starts, then runs as the
action base (0x002D5C70) and sets the kind's vtable (the kind's own fields are its own story's);
their destructors (vtable +0x08) and enter handlers (+0x10) are stubs that print `T leave <address>` and `T enter
<address> <the change>`. Ours prints the same from its stand-in kinds, so the order of leave, build and enter is the
original's own."""
import struct

from unicorn import UC_HOOK_CODE

import arm_original
from check import test
import test_link_effect_slots as slots
import test_link_player_parts as parts

H = slots.H
A = arm_original.A
SRC = parts.SRC + ['tests/differential/test_link_player_parts.py', 'tests/differential/test_link_state_machine.py',
                   'src/game/player/state_machine.h', 'src/game/player/state_machine.cpp',
                   'src/game/player/player_states.h', 'src/game/player/player_states.cpp']

# Each kind: its constructor, destructor (vtable +0x08) and enter handler (+0x10), read from the kinds' table
# (0x006A33C8) and the vtables by tests/differential/test_link_state_machine.py's kinds() below.
KIND_TABLE, STATE_TABLE = 0x006A33C8, 0x007111A8


def kinds():
    o = arm_original.original()
    out = []
    for k in range(25):
        builder = o.read_u32(KIND_TABLE + 8 * k)
        b = o.read_u32(builder + 20)                       # the builder's tail call: b <constructor>
        ctor = (builder + 20 + 8 + (((b & 0xFFFFFF) ^ 0x800000) - 0x800000) * 4) & 0xFFFFFFFF
        vt = None
        for at in range(ctor, ctor + 0x400, 4):            # the first word loaded that is a vtable of this family
            ins = o.read_u32(at)
            if (ins & 0x0F7F0000) == 0x051F0000:           # ldr rX, [pc, #imm]
                w = o.read_u32(at + 8 + (ins & 0xFFF) * (1 if ins & 0x00800000 else -1))
                if 0x00693000 <= w < 0x00700000 and o.read_u32(w + 0x1C) in (0x002D57F8,) or w == 0x006E4984:
                    vt = w
                    break
        out.append((ctor, o.read_u32(vt + 8), o.read_u32(vt + 0x10), vt))
    return out


H.add_type('Model2', 0x100, {'m3C': (0x3C, 'p'), 'm52': (0x52, 'h'), 'm5C': (0x5C, 'p')})
H.add_type('Actor', 0x10, {})
H.add_type('Action', 0x1CC, dict([('request', (4, 'h'))] + [('p%d' % i, (8 + 4 * i, 'u')) for i in range(8)] + [
    ('player', (0x28, 'p')), ('machine', (0x2C, 'p')), ('position', (0x30, 'p')), ('m34', (0x34, 'p')),
    ('m38', (0x38, 'p')), ('angle', (0x3C, 'p')), ('m40', (0x40, 'p')), ('m44', (0x44, 'p')), ('m48', (0x48, 'p')),
    ('model', (0x4C, 'p')), ('m50', (0x50, 'p')), ('m54', (0x54, 'p')), ('m58', (0x58, 'u')), ('m5C', (0x5C, 'u')),
    ('m60', (0x60, 'u'))]))


def _record(base, at):
    return ([(base + 'b%d' % i, (at + i, 'b')) for i in range(4)] +
            [(base + 'f%d' % i, (at + 4 + 4 * i, 'f')) for i in range(6)] +
            [(base + 'm1C', (at + 0x1C, 'u')), (base + 'm20', (at + 0x20, 'h'))] +
            [(base + 'm22_%d' % i, (at + 0x22 + 2 * i, 'h')) for i in range(3)] +
            [(base + 'm28', (at + 0x28, 'u')), (base + 'm38', (at + 0x38, 'f'))])


H.add_type('Machine', 0x17C, dict(
    [('player', (0x10, 'p')), ('m14', (0x14, 'p')), ('model', (0x18, 'p')), ('m1C', (0x1C, 'p')), ('m20', (0x20, 'b')),
     ('m24', (0x24, 'u')), ('m28', (0x28, 'u')), ('m2C', (0x2C, 'u')), ('m3C', (0x3C, 'u')), ('previous', (0x40, 'h')),
     ('current', (0x42, 'h')), ('frames', (0x44, 'u')), ('m4C', (0x4C, 'p')), ('m50', (0x50, 'p')),
     ('m54', (0x54, 'p')), ('m58', (0x58, 'p')), ('m5C', (0x5C, 'u'))] +
    [('part%d' % i, (0x60 + 4 * i, 'p')) for i in range(7)] +
    [('m7C', (0x7C, 'b')), ('m7E', (0x7E, 'b')), ('m7F', (0x7F, 'b')), ('m80', (0x80, 'b')), ('m84', (0x84, 'b')),
     ('m88', (0x88, 'u')), ('m8C', (0x8C, 'f')), ('m90', (0x90, 'u')), ('m94', (0x94, 'u')), ('m98', (0x98, 'p')),
     ('m9C', (0x9C, 'f')), ('mA0', (0xA0, 'f')), ('mA4', (0xA4, 'u')), ('mA8', (0xA8, 'u')), ('mAC', (0xAC, 'f')),
     ('mB0', (0xB0, 'b')), ('mB4', (0xB4, 'f')), ('mB8', (0xB8, 'f'))] +
    [('m%X' % (0xBC + i), (0xBC + i, 'b')) for i in range(0x15)] + [('mD4', (0xD4, 'u'))] +
    _record('mD8', 0xD8) + _record('m114', 0x114) +
    [('m150', (0x150, 'b')), ('m154', (0x154, 'b')), ('m158', (0x158, 'u')), ('m15C', (0x15C, 'h')),
     ('m15E', (0x15E, 'b')), ('m160', (0x160, 'b')), ('m161', (0x161, 'b')), ('m164', (0x164, 'b')),
     ('m168', (0x168, 'u')), ('m16C', (0x16C, 'h')), ('m16E', (0x16E, 'b')), ('m170', (0x170, 'f')),
     ('m174', (0x174, 'f')), ('m178', (0x178, 'f'))]))


def _hexbytes(w, a):
    b = w.o.read(a, 64).split(b'\0')[0]
    return ''.join('%X' % x for x in b)


def _camera_args(w, regs):
    sp = w.o.uc.reg_read(A.UC_ARM_REG_SP)
    text = struct.unpack('<I', w.o.read(regs[1] + 4, 4))[0]
    return [w.name_of(regs[0]), _hexbytes(w, text), '%X' % regs[2], '%X' % regs[3],
            '%X' % struct.unpack('<I', w.o.read(sp, 4))[0]]


def _play_args(w, regs):
    sp = w.o.uc.reg_read(A.UC_ARM_REG_SP)
    return [w.name_of(regs[0]), '%X' % regs[1], '%X' % regs[2], '%X' % regs[3],
            '%X' % struct.unpack('<I', w.o.read(sp, 4))[0]]


def _log_args(w, regs):
    return ['%X' % w.o.uc.reg_read(A.UC_ARM_REG_S0), w.name_of(regs[0]),
            w.cstr(struct.unpack('<I', w.o.read(regs[1] + 4, 4))[0]), '%X' % regs[2]]


def _enter_args(addr):
    def args(w, regs):
        c = regs[1]
        frm, to, fk, tk = struct.unpack('<HHBB', w.o.read(c, 6))
        return ['%X' % addr, '%X' % frm, '%X' % to, '%X' % fk, '%X' % tk] + \
               ['%X' % x for x in struct.unpack('<8I', w.o.read(c + 8, 32))]
    return args


def _rate_fill(w, regs):
    bits = struct.unpack('<I', struct.pack('<f', w.rates.pop(0)))[0] if w.rates else 0
    w.o.uc.reg_write(A.UC_ARM_REG_S0, bits)


STUBS = dict(slots.STUBS)
STUBS.update({
    0x0010DB90: H.Stub('heapOf', '', silent=True),            # the current heap, for the action buffer
    0x0010CF28: H.Stub('actionBuffer', '', silent=True),      # the 0x1CC-byte buffer: the block Buf
    0x001663BC: H.Stub('cameraEvent', _camera_args, default='r0'),
    0x002FCDA0: H.Stub('part2FCDA0', 'p', default='r0'),
    0x00502E5C: H.Stub('part502E5C', 'p', default='r0'),
    0x001B687C: H.Stub('part1B687C', 'p', default='r0'),
    0x002FDFE8: H.Stub('part2FDFE8', 'p', default='r0'),
    0x00230174: H.Stub('part230174', 'p', default='r0'),
    0x002FCFC8: H.Stub('part2FCFC8', 'p', default='r0'),
    0x0053F7CC: H.Stub('machineAnim', 'p'),
    0x0052FBA0: H.Stub('actor3DBBC', ''),
    0x0028D580: H.Stub('playAnim', _play_args),
    0x0052E920: H.Stub('call52E920', 'pi'),
    0x0028C8EC: H.Stub('call28C8EC', 'pi'),
    0x0010DBBC: H.Stub('logState', _log_args),
})


class MachineWorld(parts.PartsWorld):
    def __init__(self, stubs):
        self.kinds = kinds()
        stubs = dict(stubs)
        for ctor, dtor, enter, _ in self.kinds:
            stubs[dtor] = H.Stub('leave', lambda w, r, a=dtor: ['%X' % a])
            stubs[enter] = H.Stub('enter', _enter_args(enter))
        # the actor's vtable +0x00 and +0x60, in the stubs' scratch code
        self.is_rate = arm_original.original().stub([0xE12FFF1E], slot=10)
        self.rate_fn = arm_original.original().stub([0xE12FFF1E], slot=11)
        stubs[self.is_rate] = H.Stub('isRateActor', 'p')
        stubs[self.rate_fn] = H.Stub('actorRate', 'p', fill=_rate_fill)
        self.rates = []
        super().__init__(stubs)
        # each kind's constructor, past its trace, runs as the action base (0x002D5C70) and then sets its own vtable:
        # its own fields are the kind's story, not the machine's
        self.finish = self.o.stub([0xE59F1004, 0xE5801000, 0xE59FF000, 0, 0], slot=12)
        self.o.call(0x005C88D4)   # the state table's names, as at start-up (ALBW-223)
        for ctor, _, _, vt in self.kinds:
            self.hooks.append(self.o.uc.hook_add(UC_HOOK_CODE, self._ctor, user_data=(ctor, vt), begin=ctor, end=ctor))
        self.o.uc.ctl_flush_tb()

    def _ctor(self, uc, address, size, user):
        ctor, vt = user
        self.out.append('T ctor %X' % ctor)
        self.o.write(self.finish + 12, struct.pack('<II', vt, uc.reg_read(A.UC_ARM_REG_LR)))
        uc.reg_write(A.UC_ARM_REG_LR, self.finish)
        uc.reg_write(A.UC_ARM_REG_PC, 0x002D5C70)

    def c_block(self, name, t, n='1'):
        super().c_block(name, t, n)
        if t == 'Actor':   # its vtable: +0x00 the type check, +0x60 the rate
            vt = self.o.alloc(0x64, 8)
            self.o.write(vt, struct.pack('<I', self.is_rate) + bytes(0x5C) + struct.pack('<I', self.rate_fn))
            self.o.write(self.blocks[name][0], struct.pack('<I', vt))

    def c_machine(self, name, player):
        self.c_block(name, 'Machine')
        self.c_block('Buf', 'Action')
        self.rets['actionBuffer'] = ['@Buf']
        self.o.call(0x002933AC, [self.blocks[name][0], self.addr(player)])

    def c_request(self, name, state, *params):
        buf = self.word(self.blocks[name][0] + 0x48)
        r = self.o.call(0x002D55D0, [buf, int(state, 16)])[0]
        self.out.append('R ' + self.name_of(r))
        if r:
            for i, p in enumerate(params):
                self.o.write(r + 4 * i, struct.pack('<I', int(p, 16) & 0xFFFFFFFF))

    def c_change(self, name):
        self.out.append('R %X' % self.o.call(0x002908B8, [self.blocks[name][0]])[0])

    def c_rate(self, value):
        self.rates.append(float(value[2:]))


def run_case(c, label, text):
    lines = [l.strip() for l in text.strip().splitlines()]
    w = MachineWorld(STUBS)
    try:
        theirs = w.run(lines)
    finally:
        w.close()
    r = slots.subprocess.run([str(slots.exe()), str(arm_original.code_bin_path())], input='\n'.join(lines) + '\n',
                             capture_output=True, text=True, timeout=60)
    c.check(r.returncode == 0, '%s: ours stopped (exit %d): %s' % (label, r.returncode, r.stderr[-300:]))
    ours = r.stdout.splitlines()
    c.check(len(theirs) > 0, '%s: the original printed nothing' % label)
    for i, a, b in H.compare(ours, theirs):
        c.check(False, '%s line %d: ours %s, the original %s' % (label, i, a, b))
    c.total += len(theirs)


# The Player with its parts as the machine reads them, and the machine made.
WORLD = '''
block Input Input
block Player Player
block Mdl Model2
block P604 Word
block P608 Word
set Player model @Mdl
set Player m604 @P604
set Player m608 @P608
set Player m3E8 1234567
part Sword 5FC @Player
set Player m5FC @Sword
set Sword m24 f:0.5
block Mem Raw 7
ret allocate @Mem.0 @Mem.1 @Mem.2 @Mem.3 @Mem.4 @Mem.5 @Mem.6
machine M @Player
'''


@test('link_machine_build', sources=SRC)
def machine_build(c):
    """0x002933AC: the machine's fields, its seven parts (one allocation failing), and the first action, Wait's
    kind 0, built through the kinds' table on the action base (0x002D5C70)."""
    run_case(c, 'all parts', WORLD + 'dump\n')
    run_case(c, 'a part not allocated', WORLD.replace('@Mem.0 @Mem.1 @Mem.2', '@Mem.0 0 @Mem.2') + 'dump\n')


@test('link_machine_request', sources=SRC)
def machine_request(c):
    """0x002D55D0: a state asked for and its parameters; 0xFFFFFFFE and up ask nothing; 0x10000 and up wrap to a
    halfword; with nothing asked the change answers 0 and does nothing."""
    run_case(c, 'requests', WORLD + '''
change M
request M 31 11 22 33 44 55 66 77 88
dump
request M FFFFFFFE
request M FFFFFFFF
request M 10005
dump
''')


# A change of state: the setup, then the state asked for and its parameters.
def change_case(setup, state, params=''):
    return WORLD + setup + '\nrequest M %s %s\nchange M\ndump\n' % (state, params)


@test('link_machine_change', sources=SRC)
def machine_change(c):
    """0x002908B8: within a kind (Wait to Move: no leave, no build) and across kinds (leave, then build, then
    enter), the animations started on both channels, the state's frames, +0x40 to +0x44, and the name logged; every
    kind's builder in the kinds' table (0x006541A4 to 0x00654444)."""
    cases = [
        ('same kind, Move', '', '1'),
        ('same kind, Jump', '', '2'),
        ('to ShieldUp, kind 3', '', '31'),
        ('to FireShot, kind 4', '', '33'),
        ('to Talk, kind 21', '', '91'),
        ('to Swim, kind 8', '', '3F'),
        ('to Grab, kind 16', '', '6B'),
        ('name logged', 'set Player m344 1', '31'),
        ('two in a row', 'request M 31\nchange M', '3B'),
    ]
    # one state of each kind not reached above, so every builder in the kinds' table runs
    cases += [('to kind of %s' % s, '', s) for s in ['44', '67', '73', '78', '7B', '98']]
    for label, setup, state in cases:
        run_case(c, label, change_case(setup, state, '1 2 3 4 5 6 7 8'))


@test('link_machine_anims', sources=SRC)
def machine_anims(c):
    """0x002908B8's choices: +0x84 by the new kind and state, +0xC5 and the +0x3C channel, the state's animation (its
    row's halfword, or 0x0053F7CC's when that is 0, -2 for 0x12 on 0x12), Move's walk or run by the sword's rate
    (an actor's rate on top when the Player's +0x620 is set; the rate compared with 0.065 as a word), the blend frames
    by state, and the 0x0052E920 extra animation."""
    runs = []
    for s in ['0', '1']:
        runs.append(('to %s, +0x620 0, +0x434 set' % s, 'request M 31\nchange M\nset Player m434 1', s))
    runs += [
        ('+0x7C set', 'set M m7C 1', '31'),
        ('+0xC9 set, to kind 0', 'request M 31\nchange M\nset M mC9 1', '2'),
        ('+0xC5 set', 'set M mC5 1', '31'),
        ('+0xC5 set, to Wait', 'request M 31\nchange M\nset M mC5 1', '0'),
        ('to 0x58', 'set Player m434 1', '58'),
        ('to 0x59, +0xC9 set', 'set Player m434 1\nset M mC9 1', '59'),
        ('row halfword 0', 'ret machineAnim 3', '0'),
        ('row halfword 0, not 3', 'ret machineAnim 5', '0'),
        ('0x12 on 0x12', 'set Mdl m52 12', '7'),
        ('0x12, not on 0x12', 'set Mdl m52 11', '7'),
        ('flag 0x200', '', '12'),
        ('from 0x11', 'request M 11\nchange M', '31'),
        ('the extra animation', 'ret call52E920 1', '2'),
        ('no extra animation', 'ret call52E920 0', '2'),
        ('Move, 1.0', 'set Player m5B0 3F800000', '1'),
        ('Move, slow', 'set Sword m24 f:0.1', '1'),
        ('Move, NaN rate', 'set Sword m24 f:nan', '1'),
        ('Move, -NaN rate', 'set Sword m24 f:-nan', '1'),
        ('Move, an actor', 'set Player m620 1\nblock Act Actor\nret actor3DBBC @Act\nret isRateActor 1\nrate f:0.1', '1'),
        ('Move, not that actor', 'set Player m620 1\nblock Act Actor\nret actor3DBBC @Act\nret isRateActor 0', '1'),
        ('Move, no actor', 'set Player m620 1', '1'),
    ]
    for state in ['5', '17', '4B', '51', '84', '2C']:
        runs.append(('frames to %s' % state, '', state))
    for state in ['84', '88']:
        runs.append(('frames from %s' % state, 'request M %s\nchange M' % state, '31'))
    # +0x84 by kind, for the states with flag 0x400
    for state in ['2C', '33', '35', '37', '3A', '4A', '4C', '53', '56', 'AD', '9C', '9D', 'A0', 'A1', 'A4', 'A6', 'A7']:
        runs.append(('+0x84 for %s' % state, '', state))
    for label, setup, state in runs:
        run_case(c, label, change_case(setup, state, '3 0 0 0 0 0 0 0'))
    for p0 in ['0', '1', '2', '3', '4', '5', 'FFFFFFFF']:
        run_case(c, '0x9E with %s' % p0, change_case('', '9E', p0))
    run_case(c, '0x9F with 4', change_case('', '9F', '4'))
