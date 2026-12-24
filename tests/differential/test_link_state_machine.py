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
original's own. The ported kinds (PORTED_KINDS: kind 0, test_link_action_wait.py) run as the original's own code
instead, and kind 0's frame handler too (PORTED_FRAMES)."""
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
                   'src/game/player/player_states.h', 'src/game/player/player_states.cpp', 'src/game/player/player_events_order.h']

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


H.add_type('Model2', 0x104, {'m3C': (0x3C, 'p'), 'm4C': (0x4C, 'p'), 'm6C': (0x6C, 'p'), 'm50': (0x50, 'h'), 'm52': (0x52, 'h'), 'm5C': (0x5C, 'p'),
                             'mC8': (0xC8, 'b'), 'mFC': (0xFC, 'f'), 'm100': (0x100, 'f')})
# An actor, with a swinging door's own fields; the stairs, what he falls in and the warps have others there. Its vtable at +0 is c_block's.
ACTOR = {'m2E': (0x2E, 'h'), 'm30': (0x30, 'h'), 'm32': (0x32, 'h'), 'm50': (0x50, 'u'), 'm2CC': (0x2CC, 'u'), 'm3D0': (0x3D0, 'f'),
         'm3D4': (0x3D4, 'f'), 'm3D8': (0x3D8, 'f'), 'm3E8': (0x3E8, 'u')}
H.add_type('Actor', 0x4AC, dict(ACTOR, m484=(0x484, 'p'), m494=(0x494, 'b'), m4A8=(0x4A8, 'b'), m4A9=(0x4A9, 'b'), m4AA=(0x4AA, 'b')))
H.add_type('Stairs', 0x4AC, dict(ACTOR, m40C=(0x40C, 'p')))
H.add_type('Pit', 0x4AC, dict(ACTOR, m410=(0x410, 'p')))
H.add_type('Warp', 0x4AC, dict(ACTOR, m478=(0x478, 'b')))
H.add_type('P610', 0x1C, {'m10': (0x10, 'b'), 'm18': (0x18, 'p')})
H.add_type('Rail', 0x2C, {'m20': (0x20, 'u'), 'm28': (0x28, 'p')})
H.add_type('RailPt', 0x24, {'m18': (0x18, 'f'), 'm1C': (0x1C, 'f'), 'm20': (0x20, 'f')})
H.add_type('SRails', 0xC, {'count': (0, 'u'), 'list': (8, 'p')})
H.add_type('SRail', 0x2C, {'count': (0x20, 'u'), 'list': (0x28, 'p')})
H.add_type('SRailPt', 0xB4, dict(('m%X' % o, (o, 'f')) for o in range(0x18, 0x3C, 4)))
H.add_type('Entrance', 0x28, {})
H.add_type('AShape', 0x4C, dict(('m%X' % (0x34 + 4 * i), (0x34 + 4 * i, 'f')) for i in range(6)))
H.add_type('O70FB60', 0x20, {'m1C': (0x1C, 'p')})
H.add_type('A410', 0x1C, {'m10': (0x10, 'p'), 'm18': (0x18, 'p')})
H.add_type('Entry', 0x4, {'e': (0x0, 'p')})
H.add_type('P618', 0x34, {'m30': (0x30, 'u')})
H.add_type('Vec3', 0xC, {'x': (0, 'f'), 'y': (4, 'f'), 'z': (8, 'f')})
H.add_type('P604', 0x530, {'m28': (0x28, 'p'), 'm166': (0x166, 'b'), 'm52C': (0x52C, 'b'), 'm52A': (0x52A, 'b'), 'm168': (0x168, 'b'), 'm16B': (0x16B, 'b'), 'm324': (0x324, 'b'), 'm170': (0x170, 'f'), 'm174': (0x174, 'f'), 'm178': (0x178, 'f'),
                           'm328': (0x328, 'u'), 'm33C': (0x33C, 'b'), 'm4B8': (0x4B8, 'b'),
                           'm4F4': (0x4F4, 'f'), 'm4F8': (0x4F8, 'u'), 'm510': (0x510, 'f'), 'm514': (0x514, 'f'),
                           'm518': (0x518, 'f'), 'm528': (0x528, 'b'), 'm52B': (0x52B, 'b'), 'm44': (0x44, 'p'), 'm4C': (0x4C, 'p'),
                           'm4C0': (0x4C0, 'f'), 'm4C4': (0x4C4, 'f'), 'm4C8': (0x4C8, 'f'), 'm4CC': (0x4CC, 'f')})
H.add_type('Wall', 0x48, {'m4': (0x4, 'u')})
H.add_type('Sound', 0x80, {'m58': (0x58, 'p'), 'm7C': (0x7C, 'b'), 'm40': (0x40, 'p'), 'm4C': (0x4C, 'p'),
                           'm7D': (0x7D, 'b')})
H.add_type('SoundP40', 0x88, {'m84': (0x84, 'b')})
# the fissure's crossing (ALBW-254)
H.add_type('O7142C8', 0x340, {'m33E': (0x33E, 'h')})
H.add_type('O70B960', 0x2C20, {'m2C1E': (0x2C1E, 'b')})
H.add_type('O70BB80', 0x20, {'m1C': (0x1C, 'p')})
H.add_type('BB80c', 0x10, {'mC': (0xC, 'p')})
H.add_type('BB80cc', 0x8, {'m4': (4, 'u')})
H.add_type('P604_28', 0xC, {'m8': (8, 'p')})
H.add_type('P604_28_8', 0x220, dict(('a%X' % i, (0x1F0 + 4 * i, 'f')) for i in range(12)))
H.add_type('Pts', 0xC, {'count': (0, 'u'), 'list': (8, 'p')})
H.add_type('Pt9', 0x24, dict((n, (4 * i, 'f')) for i, n in enumerate(['x0', 'y0', 'z0', 'x1', 'y1', 'z1', 'x2', 'y2', 'z2'])))
H.add_type('SlitAnims', 0xE0, {'count': (0xD4, 'u'), 'list': (0xDC, 'p')})
H.add_type('SlitAnim', 4, {'data': (0, 'p')})
H.add_type('SlitAnimData', 0xC, {'m4': (4, 'b'), 'm8': (8, 'f')})
H.add_type('HitNode', 0xC, {'m0': (0, '-'), 'm8': (8, 'u')})
H.add_type('Ptr', 4, {'p': (0, 'p')})
H.add_type('P5F4', 0x3B70, {'m30': (0x30, 'f'), 'm34': (0x34, 'f'), 'm38': (0x38, 'f'), 'm54': (0x54, 'f'),
                            'm58': (0x58, 'f'), 'm5C': (0x5C, 'f'), 'm3B40': (0x3B40, 'f'), 'm3B44': (0x3B44, 'f'),
                            'm3B48': (0x3B48, 'f'), 'm3B58': (0x3B58, 'f'), 'm3B5C': (0x3B5C, 'f'), 'm3B60': (0x3B60, 'f'),
                            'm3B4C': (0x3B4C, 'f'), 'm3B50': (0x3B50, 'f'), 'm3B54': (0x3B54, 'f'),
                            'm3B64': (0x3B64, 'f'), 'm3B68': (0x3B68, 'f'), 'm3B6C': (0x3B6C, 'f')})
H.add_type('Item', 8, {'m7': (7, 'b')})
H.add_type('Obj70BB18', 0xFAC, {'m90': (0x90, 'u'), 'm98': (0x98, 'p'), 'mFA9': (0xFA9, 'b'), 'mFAA': (0xFAA, 'b')})
H.add_type('BB18E', 0x28, {'m20': (0x20, 'p'), 'm24': (0x24, 'p')})
H.add_type('Obj712450', 0x4C, dict(('m%X' % (0x10 + 4 * i), (0x10 + 4 * i, 'p')) for i in range(15)))
H.add_type('Entry712', 0x1EC, {'m1E9': (0x1E9, 'b')})   # its vtable at +0, written by c_block
H.add_type('StickC8', 0x120, {'m118': (0x118, 'f'), 'm11C': (0x11C, 'f')})
H.add_type('Mgr61C', 0x24, {'count': (0, 'u'), 'current': (4, 'b'), 'previous': (5, 'b')})
H.add_type('Game', 0x3DBCC, {'m3DBC0': (0x3DBC0, 'p'), 'm3DBC8': (0x3DBC8, 'p')})
H.add_type('Hit', 0x18, {'m0': (0, 'b'), 'm1': (1, 'b'), 'kind': (2, 'b'), 'm3': (3, 'b'), 'm10': (0x10, 'h'),
                         'm14': (0x14, 'f')})
H.add_type('Hits', 0x5D4, dict([('m%X' % (0x340 + 4 * i), (0x340 + 4 * i, 'f')) for i in range(3)] +
                               [('m34C', (0x34C, 'u')), ('m350', (0x350, 'p'))] +
                               [('m%X' % (0x354 + 4 * i), (0x354 + 4 * i, 'f')) for i in range(6)] +
                               [('m370', (0x370, 'u')), ('mD4', (0xD4, '-')), ('m130', (0x130, '-')),
                                ('m278', (0x278, 'u')), ('m374', (0x374, '-')), ('m384', (0x384, '-')),
                                ('m394', (0x394, 'u')), ('m39C', (0x39C, 'p')), ('m3A0', (0x3A0, 'p')),
                                ('m5D2', (0x5D2, 'b')),
                                ('m10', (0x10, 'p')), ('m1C', (0x1C, '-')), ('m78', (0x78, '-')), ('m18C', (0x18C, '-')),
                                ('m1B4', (0x1B4, 'h')), ('m1B8', (0x1B8, 'u')), ('m32C', (0x32C, '-')), ('m5A8', (0x5A8, '-')),
                                ('m5B8', (0x5B8, '-')), ('m33F', (0x33F, 'b')), ('m5C8', (0x5C8, 'p')), ('m5CC', (0x5CC, 'p')),
                                ('m5D0', (0x5D0, 'b')), ('m5D1', (0x5D1, 'b'))]))
H.add_type('Room', 0x24, {'m18': (0x18, 'b'), 'm1C': (0x1C, 'u'), 'm20': (0x20, 'h')})
H.add_type('Part70', 0x84, {'m7C': (0x7C, 'b')})
H.add_type('ObjD4', 0x30, {'m2E': (0x2E, 'h')})
H.add_type('Busy', 0xCC, {'m44': (0x44, 'p'), 'mC8': (0xC8, 'p')})
H.add_type('Obj8E0', 0x3C, {'m10': (0x10, 'f'), 'm14': (0x14, 'f'), 'm18': (0x18, 'f'), 'm28': (0x28, 'u'),
                            'm32': (0x32, 'h'), 'm38': (0x38, 'p')})
H.add_type('Obj998', 0x1C, {'m18': (0x18, 'p')})
H.add_type('Obj998b', 0x1C0, {'m188': (0x188, 'u'), 'm1BC': (0x1BC, 'f')})
# Kind 18's own (action_door.h's DoorAction).
K18 = [('k18m70', (0x70, 'u')), ('k18m74', (0x74, 'b')), ('k18m78', (0x78, 'u')), ('k18m7C', (0x7C, 'f')),
       ('k18m80', (0x80, 'f')), ('k18m84', (0x84, 'f')), ('k18m88', (0x88, 'f')), ('k18m8C', (0x8C, 'f')),
       ('k18m90', (0x90, 'f')), ('k18m94', (0x94, 'b')), ('k18m98', (0x98, 'u'))]
# Kind 14's own (action_stage.h's StageAction).
K14 = ([('k14m%X' % o, (o, 'f')) for o in (0x70, 0x74, 0x78, 0x7C, 0x80, 0x84, 0xA0, 0xA4, 0xA8, 0xAC, 0xC0, 0xC4,
                                           0xC8, 0xCC, 0xD0, 0xD4)] +
       [('k14m%X' % o, (o, 'b')) for o in (0x88, 0x89, 0x8A, 0x8B, 0x8C, 0x8D, 0xB4, 0xB8, 0xB9, 0xBA, 0xBB, 0xE0, 0xE1,
                                           0xE2, 0xE4, 0xEC)] +
       [('k14m%X' % o, (o, 'u')) for o in (0x94, 0xB0, 0xBC, 0xD8, 0xDC, 0xE8, 0xF0)] +
       [('k14m90', (0x90, 'p')), ('k14m98', (0x98, 'p')), ('k14m9C', (0x9C, 'p')), ('k14mEE', (0xEE, 'h')), ('k14mF6', (0xF6, 'h'))])
K14.sort(key=lambda f: f[1][0])   # dumped in the order of their offsets, as ours
# Kind 21's own (action_talk.h's TalkAction).
K21 = [('k21m70', (0x70, 'p')), ('k21m74', (0x74, 'u')), ('k21m78', (0x78, 'u')), ('k21m7C', (0x7C, 'f')),
       ('k21m80', (0x80, 'f')), ('k21m84', (0x84, 'f')), ('k21m88', (0x88, 'b')), ('k21m89', (0x89, 'b')),
       ('k21m8A', (0x8A, 'b')), ('k21m8B', (0x8B, 'b')), ('k21m8C', (0x8C, 'h')), ('k21m8E', (0x8E, 'h')),
       ('k21m90', (0x90, 'h')), ('k21m94', (0x94, 'f')), ('k21m98', (0x98, 'b')), ('k21m9C', (0x9C, 'u')),
       ('k21mA0', (0xA0, 'f')), ('k21mA4', (0xA4, 'f')), ('k21mA8', (0xA8, 'b'))]
# Kind 20's own (action_scene.h's SceneAction).
K20 = [('k20m70', (0x70, 'p')), ('k20m74', (0x74, 'b')), ('k20m75', (0x75, 'b')), ('k20m76', (0x76, 'b')),
       ('k20m77', (0x77, 'b')), ('k20m78', (0x78, 'b')), ('k20m7C', (0x7C, 'u')), ('k20m80', (0x80, 'f')),
       ('k20m84', (0x84, 'f')), ('k20m88', (0x88, 'f')), ('k20m8C', (0x8C, 'f')), ('k20m90', (0x90, 'u')),
       ('k20m94', (0x94, 'f')), ('k20m98', (0x98, 'f')), ('k20m9C', (0x9C, 'f')), ('k20mA0', (0xA0, 'u')),
       ('k20mA4', (0xA4, 'f')), ('k20mA8', (0xA8, 'f')), ('k20mAC', (0xAC, 'f')), ('k20mB0', (0xB0, 'f')),
       ('k20mB4', (0xB4, 'u')), ('k20mF0', (0xF0, 'p')), ('k20mF4', (0xF4, 'p')), ('k20mF8', (0xF8, 'b')),
       ('k20mF9', (0xF9, 'b')), ('k20mFA', (0xFA, 'b')), ('k20mFB', (0xFB, 'b')), ('k20mFC', (0xFC, 'b')),
       ('k20mFD', (0xFD, 'b')), ('k20m100', (0x100, 'f')), ('k20m104', (0x104, 'f')), ('k20m108', (0x108, 'f')),
       ('k20m10C', (0x10C, 'f')), ('k20m110', (0x110, 'f')), ('k20m114', (0x114, 'f')), ('k20m118', (0x118, 'f')),
       ('k20m11C', (0x11C, 'f')), ('k20m120', (0x120, 'f')), ('k20m124', (0x124, 'h')), ('k20m128', (0x128, 'u')),
       ('k20m12C', (0x12C, 'b')), ('k20mFE', (0xFE, 'h'))]
H.add_type('Action', 0x1CC, dict([('request', (4, 'h'))] + [('p%d' % i, (8 + 4 * i, 'u')) for i in range(8)] + [
    ('player', (0x28, 'p')), ('machine', (0x2C, 'p')), ('position', (0x30, 'p')), ('m34', (0x34, 'p')),
    ('m38', (0x38, 'p')), ('angle', (0x3C, 'p')), ('m40', (0x40, 'p')), ('m44', (0x44, 'p')), ('m48', (0x48, 'p')),
    ('model', (0x4C, 'p')), ('m50', (0x50, 'p')), ('m54', (0x54, 'p')), ('m58', (0x58, 'u')), ('m5C', (0x5C, 'u')),
    ('m60', (0x60, 'f')),
    # each ported kind's own, dumped only while the buffer holds that kind's vtable (KIND_FIELDS)
    ('m70', (0x70, 'b')), ('m71', (0x71, 'b')), ('m74', (0x74, 'b')), ('m78', (0x78, 'u')), ('m7C', (0x7C, 'u')),
    ('m80', (0x80, 'u')), ('m84', (0x84, 'u')), ('m88', (0x88, 'f')),
    ('k4m70', (0x70, 'b')), ('k4m71', (0x71, 'b')),
    ('k5m70', (0x70, 'p')), ('k5m74', (0x74, 'b')), ('k5m78', (0x78, 'f')), ('k5m7C', (0x7C, 'f')), ('k5m80', (0x80, 'f')),
    ('k10m70', (0x70, 'u')), ('k12m70', (0x70, 'u'))] + K14 + K18 + K20 + K21))
# The vtable of the kind each of those fields belongs to.
KIND_FIELDS = dict([(f, 0x006E3098) for f in ('m70', 'm71', 'm74', 'm78', 'm7C', 'm80', 'm84', 'm88')] +
                   [(f, 0x006E49B4) for f in ('k4m70', 'k4m71')] +
                   [(f, 0x006DA434) for f in ('k5m70', 'k5m74', 'k5m78', 'k5m7C', 'k5m80')] +
                   [('k10m70', 0x006E6D18), ('k12m70', 0x006E49E4)] + [(f, 0x006E8964) for f, _ in K14] + [(f, 0x006DD750) for f, _ in K18] + [(f, 0x006DD720) for f, _ in K20] +
                   [(f, 0x006DD810) for f, _ in K21])


def _record(base, at):
    return ([(base + 'b%d' % i, (at + i, 'b')) for i in range(4)] +
            [(base + 'f%d' % i, (at + 4 + 4 * i, 'f')) for i in range(6)] +
            [(base + 'm1C', (at + 0x1C, 'u')), (base + 'm20', (at + 0x20, 'h'))] +
            [(base + 'm22_%d' % i, (at + 0x22 + 2 * i, 'h')) for i in range(3)] +
            [(base + 'm28', (at + 0x28, 'u')), (base + 'm38', (at + 0x38, 'f'))])


H.add_type('Machine', 0x17C, dict(
    [('player', (0x10, 'p')), ('m14', (0x14, 'p')), ('model', (0x18, 'p')), ('m1C', (0x1C, 'p')), ('m20', (0x20, 'b')),
     ('m24', (0x24, 'u')), ('m28', (0x28, 'u')), ('m2C', (0x2C, 'u')), ('m30', (0x30, 'u')), ('m34', (0x34, 'u')),
     ('m38', (0x38, 'u')), ('m3C', (0x3C, 'u')), ('previous', (0x40, 'h')),
     ('current', (0x42, 'h')), ('frames', (0x44, 'u')), ('m4C', (0x4C, 'p')), ('m50', (0x50, 'p')),
     ('m54', (0x54, 'p')), ('m58', (0x58, 'p')), ('m5C', (0x5C, 'u'))] +
    [('part%d' % i, (0x60 + 4 * i, 'p')) for i in range(7)] +
    [('m7C', (0x7C, 'b')), ('m7E', (0x7E, 'b')), ('m7F', (0x7F, 'b')), ('m80', (0x80, 'b')), ('m84', (0x84, 'b')),
     ('m88', (0x88, 'u')), ('m8C', (0x8C, 'f')), ('m90', (0x90, 'u')), ('m94', (0x94, 'b')), ('m95', (0x95, 'b')),
     ('m96', (0x96, 'b')), ('m97', (0x97, 'b')), ('m98', (0x98, 'p')),
     ('m9C', (0x9C, 'f')), ('mA0', (0xA0, 'f')), ('mA4', (0xA4, 'u')), ('mA8', (0xA8, 'u')), ('mAC', (0xAC, 'f')),
     ('mB0', (0xB0, 'b')), ('mB4', (0xB4, 'f')), ('mB8', (0xB8, 'f'))] +
    [('m%X' % (0xBC + i), (0xBC + i, 'b')) for i in range(0x15)] + [('mD4', (0xD4, 'p'))] +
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


def _found_fill(w, regs):   # what 0x0053B3E8 writes at r1: the case's `ret found`
    q = w.rets.get('found', [])
    w.o.write(regs[1], struct.pack('<I', int(q.pop(0), 16) if q else 0))


def _facing_args(w, regs):
    return ['%X' % regs[1], '%X' % w.o.uc.reg_read(A.UC_ARM_REG_S0)]


def _facing_fill(w, regs):   # what 0x004D80A4 writes at r0: the case's `ret facing`, three words
    q = w.rets.get('facing', [])
    for i in range(3):
        w.o.write(regs[0] + 4 * i, struct.pack('<I', int(q.pop(0), 16) if q else 0))


def _turn_args(w, regs):
    return ['%X' % struct.unpack('<I', w.o.read(regs[0], 4))[0]]


def _type_args(w, regs):
    return [w.name_of(regs[0]), '%X' % regs[1]]


def _collide_args(w, regs):   # 0x004A9640's query
    q = regs[1]
    u = lambda o: w.o.read_u32(q + o)
    return [w.name_of(regs[0]), w.name_of(u(0)), w.name_of(u(4)), w.name_of(u(8)), '%X' % u(0xC),
            '%X' % (u(0x10) & 0xFFFF), '%X' % u(0x14), w.name_of(u(0x18)), w.name_of(u(0x1C)),
            '%X' % w.o.read(q + 0x20, 1)[0], '%X' % regs[2]]


def _collide_fill(w, regs):   # the case's `ret hitMark` and `ret hitFound` left at +0x33F and +0x350, as a contact would
    q = regs[1]
    delegate = w.o.read_u32(q + 4)
    guarded = w.o.read_u32(q + 0x1C) - delegate == 0x18C - 0x5A8
    if w.rets.get('hitMark'):
        receiver = delegate - (0x5A8 if guarded else 0x32C)
        w.o.write(receiver + 0x33F, bytes([int(w.rets['hitMark'].pop(0), 16) & 0xFF]))
        if w.rets.get('hitFound'):
            w.o.write(receiver + 0x350, struct.pack('<I', w.addr(w.rets['hitFound'].pop(0))))


def _under_args(w, regs):
    return [w.name_of(regs[0]), w.name_of(regs[1]), '%X' % w.o.uc.reg_read(A.UC_ARM_REG_S0), '%X' % regs[2]]


def _button_args(w, regs):
    return [w.name_of(regs[0]), '%X' % w.o.read_u32(regs[1]), '%X' % regs[2], w.name_of(regs[3] - 0x5AC)]   # r3 is his +0x5AC


def _button_fill(w, regs):
    if w.rets.get('turn'):
        w.o.write(regs[1], struct.pack('<I', int(w.rets['turn'].pop(0), 16)))


def _frame_args(addr):
    return lambda w, regs: ['%X' % addr, '%X' % (regs[1] & 0xFFFF), '%X' % regs[2]]


def _s(w, reg):
    return '%X' % w.o.uc.reg_read(reg)


def _leap_args(w, regs):   # 0x005465D0: the action, the angle it is given, the two distances
    return [w.name_of(regs[0]), '%X' % w.o.read_u32(regs[2]), _s(w, A.UC_ARM_REG_S0), _s(w, A.UC_ARM_REG_S1)]


def _leap_fill(w, regs):   # the case's `ret leapTurn`, when it has one, written at the angle
    q = w.rets.get('leapTurn', [])
    if q:
        w.o.write(regs[2], struct.pack('<I', int(q.pop(0), 16)))


def _frame_fill(w, regs):   # 0x0053EDAC answers a float: the case's `ret animFrame`
    q = w.rets.get('animFrame', [])
    w.o.uc.reg_write(A.UC_ARM_REG_S0, int(q.pop(0), 16) if q else 0)


def _turn_fill(w, regs):   # the case's `ret turn`, when it has one, written at the angle 0x005466E8 is given
    q = w.rets.get('turn', [])
    if q:
        w.o.write(regs[1], struct.pack('<I', int(q.pop(0), 16)))


def _float_fill(key):   # a float answered in s0: the case's `ret KEY`
    def fill(w, regs):
        q = w.rets.get(key, [])
        w.o.uc.reg_write(A.UC_ARM_REG_S0, int(q.pop(0), 16) if q else 0)
    return fill


def _hit_query_args(w, regs):   # 0x004A8F40's query (0x00361A20 and 0x00362104)
    q = regs[1]
    u = lambda o: w.o.read_u32(q + o)
    return [w.name_of(regs[0]), '%X' % u(0), w.name_of(u(4)), '%X' % u(8), '%X' % u(0xC), '%X' % (u(0x10) & 0xFFFF),
            '%X' % u(0x14), '%X' % u(0x18), w.name_of(u(0x1C)), '%X' % w.o.read(q + 0x20, 1)[0], '%X' % regs[2]]


def _hit_query_fill(w, regs):   # the case's `ret hitCount` nodes (`ret hitNode`, each `ret hitId`) added to the list
    q = regs[1]
    m04 = w.o.read_u32(q + 4)
    r = m04 - 0x374 if w.o.read_u32(q + 0x1C) - m04 == 0xD4 - 0x374 else m04 - 0x384
    pop = lambda key: w.rets.get(key, []).pop(0) if w.rets.get(key) else '0'
    for _ in range(int(pop('hitCount'), 16)):
        node = w.addr(pop('hitNode'))
        w.o.write(node, struct.pack('<I', int(pop('hitId'), 16)))
        n = w.o.read_u32(r + 0x394)
        w.o.write(w.o.read_u32(r + 0x39C) + 4 * n, struct.pack('<I', node))
        w.o.write(r + 0x394, struct.pack('<I', n + 1))
    if w.rets.get('m5D2'):
        w.o.write(r + 0x5D2, bytes([int(pop('m5D2'), 16) & 0xFF]))


def _line_query_args(w, regs):   # 0x004A8030's query (0x00348558's line check)
    q = regs[1]
    u = lambda o: w.o.read_u32(q + o)
    vec = lambda a: ','.join('%X' % w.o.read_u32(a + 4 * i) for i in range(3))
    b = w.o.read(q + 0x28, 2)
    return [w.name_of(regs[0]), '%X' % u(0), '%X' % u(4), '%X' % u(8), '%X' % u(0xC), '%X' % (u(0x10) & 0xFFFF),
            '%X' % u(0x14), '%X' % u(0x18), vec(u(0x1C)), vec(u(0x20)), '%X' % u(0x24), '%X' % b[0], '%X' % b[1],
            '%X' % u(0x2C), vec(q + 0x30), '%X' % regs[2]]


def _plus(w, a, off):   # a pointer given as an object's +off: the object's name and the offset
    return (w.name_of(a - off) + '+%X' % off) if a != off else '%X' % off


# The block 0x004C4AF4 is given (0x2C4 bytes; action_items.h's ActorSpawn): the members the callers set, then whether
# every other byte is zero.
_SPAWN_WORDS = (0x04, 0x08, 0x0C, 0x10, 0x14, 0x18, 0x1C, 0x20, 0x24, 0x44, 0x48, 0x4C)


def _spawn_args(w, at):
    b = w.o.read(at, 0x2C4)
    u = lambda o: struct.unpack_from('<I', b, o)[0]
    out = [w.name_of(u(0))] + ['%X' % u(o) for o in _SPAWN_WORDS]
    out += ['%X' % struct.unpack_from('<H', b, 0x50 + 2 * i)[0] for i in range(4)] + ['%X' % u(0x2C0)]
    named = set(range(0, 0x28)) | set(range(0x44, 0x58)) | set(range(0x2C0, 0x2C4))
    out.append('0' if all(b[i] == 0 for i in range(0x2C4) if i not in named) else 'X')
    return out


def _place_fill(w, regs):   # what an actor's vtable +0x20 writes at r1: the case's `ret place`, three words
    q = w.rets.get('place', [])
    for i in range(3):
        w.o.write(regs[1] + 4 * i, struct.pack('<I', int(q.pop(0), 16) if q else 0))


def _kind_name(w, a):   # a pointer into the action named by the field of the kind it holds now (as ours, bufField)
    if 'Buf' in w.blocks:
        base, t, _ = w.blocks['Buf']
        if base <= a < base + H.TYPES[t][0]:
            for f, (o, _) in H.TYPES[t][1].items():
                if o == a - base and not w.hidden(t, base, f):
                    return 'Buf+' + f
    return w.name_of(a)


def _rate_fill(w, regs):
    bits = struct.unpack('<I', struct.pack('<f', w.rates.pop(0)))[0] if w.rates else 0
    w.o.uc.reg_write(A.UC_ARM_REG_S0, bits)


def _query_fill(w, regs):   # what 0x0052138C writes at r1: the case's three `ret query` (a byte, a word, a halfword)
    q = w.rets.get('query', [])
    v = [int(q.pop(0), 16) if q else 0 for _ in range(3)]
    w.o.write(regs[1], struct.pack('<B3xIH', v[0] & 0xFF, v[1], v[2] & 0xFFFF))


def _words3(w, a):
    return ','.join('%X' % w.o.read_u32(a + 4 * i) for i in range(3))


def _view_args(w, r):   # 0x00120FBC: the object, the handle, the place, the 11 words of the row, then on the stack two words and a vector
    sp = w.o.uc.reg_read(A.UC_ARM_REG_SP)
    a, b, v = (w.o.read_u32(sp + 4 * i) for i in range(3))
    return [w.name_of(r[0]), _kind_name(w, r[1]), _words3(w, r[2]),
            ','.join('%X' % w.o.read_u32(r[3] + 4 * i) for i in range(11)), '%X' % a, '%X' % b, _words3(w, v)]


def _blend_args(w, r):   # 0x001696F8: the object, then the list's words and its one entry's (+0x14's low byte alone:
    u = w.o.read_u32     # its upper bytes are lr's, never read; docs/link.md, "The blend's leftover")
    e = u(r[1] + 8)
    return [w.name_of(r[0]), '%X' % u(r[1]), '%X' % u(r[1] + 4)] + ['%X' % u(e + 4 * i) for i in range(5)] + \
        ['%X' % w.o.read(e + 0x14, 1)[0]] + \
        ['%X' % u(r[1] + 0x54), '%X' % w.o.read(r[1] + 0x58, 1)[0]]


def _load_args(w, r):   # 0x00504D48: the manager, then RenderMgr::LoadArg's fields
    u = w.o.read_u32
    a = r[1]
    text = lambda at: w.cstr(u(at + 4))
    b = w.o.read(a + 0x34, 5)
    return [w.name_of(r[0]), text(a), w.name_of(u(a + 8)), w.name_of(u(a + 0xC)), '%X' % u(a + 0x10), '%X' % u(a + 0x14),
            w.name_of(u(a + 0x18)), '%X' % u(a + 0x1C), w.name_of(u(a + 0x20)), w.name_of(u(a + 0x24)), '%X' % u(a + 0x28),
            text(a + 0x2C)] + ['%X' % x for x in b] + [text(a + 0x3C), w.name_of(u(a + 0x44)), w.name_of(u(a + 0x48)),
                                                       '%X' % w.o.read(a + 0x4C, 1)[0]]


def _remade_fill(w, regs):   # what the 0x001E45E0 stub writes at r0: the case's `ret remade` word
    q = w.rets.get('remade', [])
    w.o.write(regs[0], struct.pack('<I', int(q.pop(0), 16) if q else 0))


def _sample_fill(w, regs):   # what 0x00568068 writes at r1: the case's `ret sample` words, the scale at +4, the matrix at +0x10
    q = w.rets.get('sample', [])
    for i in range(15):
        w.o.write(regs[1] + 4 + 4 * i, struct.pack('<I', int(q.pop(0), 16) if q else 0))


STUBS = dict(slots.STUBS)
STUBS.update({
    # kind 14 (action_stage)
    0x004CDB2C: H.Stub('call4CDB2C', 'pp'),
    0x0028C76C: H.Stub('call28C76C', 'p'),
    0x003879AC: H.Stub('call3879AC', lambda w, r: [w.name_of(r[0]), w.name_of(r[1]), _words3(w, r[1])]),
    # kind 14's scroll and stairs (ALBW-253)
    0x002DEFCC: H.Stub('call2DEFCC', 'p'),
    0x004EA118: H.Stub('call4EA118', 'p'),
    0x00341A34: H.Stub('call341A34', 'ppii'),
    0x00120FBC: H.Stub('call120FBC', lambda w, r: _view_args(w, r)),
    # kind 14's fissure (ALBW-254)
    0x001FE4C0: H.Stub('call1FE4C0', 'p'),
    0x001E45E0: H.Stub('call1E45E0', 'p', fill=_remade_fill),
    0x002C1658: H.Stub('call2C1658', 'p'),
    0x0027033C: H.Stub('call27033C', 'pspi'),
    0x00270784: H.Stub('call270784', 'pi'),
    0x00270878: H.Stub('call270878', 'pi'),
    0x00270954: H.Stub('call270954', 'p'),
    0x002706E0: H.Stub('call2706E0', 'pi'),
    0x001696F8: H.Stub('call1696F8', _blend_args),
    0x00271D94: H.Stub('call271D94', 'p'),
    0x004102BC: H.Stub('call4102BC', 'ii'),
    0x00584B94: H.Stub('call584B94', 'pi'),
    0x004CDF40: H.Stub('call4CDF40', 'pii'),
    0x00504D48: H.Stub('call504D48', _load_args),
    0x00568068: H.Stub('call568068', lambda w, r: [w.name_of(r[0]), w.name_of(r[1]), '%X' % r[2], _s(w, A.UC_ARM_REG_S0)],
                       fill=_sample_fill),
    0x00540304: H.Stub('call540304', 'p'),
    0x0058843C: H.Stub('call58843C', 'pp'),
    0x004EC4FC: H.Stub('call4EC4FC', 'pii'),
    0x00587B50: H.Stub('call587B50', 'psi'),
    0x00296098: H.Stub('call296098', 'p'),
    0x002964B8: H.Stub('call2964B8', 'pi'),
    0x001DE378: H.Stub('call1DE378', lambda w, r: [w.name_of(r[0]), _words3(w, r[1]), '%X' % r[2]]),
    0x0052138C: H.Stub('call52138C', 'p', fill=_query_fill),
    0x0052FBDC: H.Stub('actorByNumber', '-ii'),
    0x00520A8C: H.Stub('call520A8C', 'p'),
    0x00520B48: H.Stub('call520B48', 'p'),
    0x001DC928: H.Stub('call1DC928', 'pi'),
    0x005416A0: H.Stub('call5416A0', 'p'),
    0x002FDB08: H.Stub('call2FDB08', 'pi'),
    0x002D3110: H.Stub('call2D3110', 'pi'),
    0x002E1B70: H.Stub('call2E1B70', 'p'),
    0x001E4090: H.Stub('call1E4090', 'pi'),
    0x003249B4: H.Stub('call3249B4', 'p'),
    0x004A8304: H.Stub('call4A8304', 'pp'),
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
    0x0052FBA0: H.Stub('actorById', '-i'),
    0x0028D580: H.Stub('playAnim', _play_args),
    0x0052E920: H.Stub('call52E920', 'pi'),
    0x0028C8EC: H.Stub('call28C8EC', 'pi'),
    0x0010DBBC: H.Stub('logState', _log_args),
    # each frame
    0x0052E8A0: H.Stub('call52E8A0', 'p'),
    0x0052EE58: H.Stub('call52EE58', 'p'),
    0x0052E5E4: H.Stub('call52E5E4', 'pi'),
    0x00584A38: H.Stub('call584A38', 'pp'),
    0x00552FC0: H.Stub('call552FC0', 'p'),
    0x005530A4: H.Stub('call5530A4', 'p'),
    0x005591A0: H.Stub('call5591A0', 'p'),
    0x0053B3E8: H.Stub('call53B3E8', 'p-p', fill=_found_fill),
    0x00361910: H.Stub('call361910', 'p'),
    0x003617B0: H.Stub('call3617B0', 'pii'),
    0x004D80EC: H.Stub('call4D80EC', lambda w, r: [w.name_of(r[0]), _kind_name(w, r[1]), '%X' % r[2], _words3(w, r[1])]),
    0x004D80A4: H.Stub('call4D80A4', _facing_args, fill=_facing_fill),
    0x0068C690: H.Stub('call68C690', lambda w, r: [w.name_of(r[0])] + ([_words3(w, r[0])] if w.name_of(r[0]) == 'L' else [])),
    0x0058E2B8: H.Stub('call58E2B8', _turn_args),
    0x0053F2D4: H.Stub('call53F2D4', 'pppi'),
    0x0052E7D8: H.Stub('call52E7D8', 'pi'),
    0x001DD48C: H.Stub('call1DD48C', 'pii'),
    0x0053EDBC: H.Stub('call53EDBC', 'p'),
    0x002FD11C: H.Stub('call2FD11C', 'pi'),
    0x001E8A70: H.Stub('call1E8A70', 'p'),
    0x0028FE68: H.Stub('call28FE68', 'p'),
    0x00377308: H.Stub('call377308', 'pi'),
    # kind 0 (ALBW-226)
    0x005841A8: H.Stub('call5841A8', lambda w, r: ['%X' % r[1], w.name_of(r[2])]),
    0x004EA104: H.Stub('call4EA104', 'psi'),
    0x00377220: H.Stub('call377220', lambda w, r: ['%X' % r[1], _s(w, A.UC_ARM_REG_S0), '%X' % r[2], '%X' % r[3]]),
    0x005465D0: H.Stub('call5465D0', _leap_args, fill=_leap_fill),
    0x0053EDAC: H.Stub('call53EDAC', 'p', fill=_frame_fill),
    0x0028D700: H.Stub('call28D700', lambda w, r: [w.name_of(r[0]), _s(w, A.UC_ARM_REG_S0), _s(w, A.UC_ARM_REG_S1)]),
    0x0029218C: H.Stub('call29218C', 'piiii'),
    # kind 0's frame (ALBW-227)
    0x0054CCD0: H.Stub('in54CCD0', 'pi'),
    0x0054C998: H.Stub('call54C998', 'pi'),
    0x001DDAF0: H.Stub('item', 'pi'),
    0x001DD3A0: H.Stub('call1DD3A0', 'p'),
    0x0052E2B8: H.Stub('call52E2B8', 'p'),
    0x00537C14: H.Stub('call537C14', 'pi'),
    0x00587F74: H.Stub('call587F74', 'psi'),
    0x00519D38: H.Stub('call519D38', 'p'),
    0x004E9BEC: H.Stub('call4E9BEC', 'psi'),
    0x002DF0B0: H.Stub('call2DF0B0', 'psi'),
    0x004EB418: H.Stub('call4EB418', 'pii'),
    0x004EB5E8: H.Stub('call4EB5E8', 'p'),
    0x004A1B9C: H.Stub('call4A1B9C', 'lin'),
    0x0014E500: H.Stub('call14E500', 'psi'),
    0x00688F58: H.Stub('call688F58', 'ls'),
    0x004EBC10: H.Stub('call4EBC10', 'pl'),
    # (kind 0 gives it 0x00688F58's record, printed L; 0x0030598C a sead::SafeString, printed as its text)
    0x00150A84: H.Stub('call150A84', lambda w, r: [w.name_of(r[0]),
                                                   w.cstr(w.o.read_u32(r[1] + 4)) if w.o.read_u32(r[1]) == 0x006F5988 else 'L',
                                                   '%X' % r[2]]),
    0x005466E8: H.Stub('call5466E8', lambda w, r: [w.name_of(r[0]), '%X' % w.o.read_u32(r[1]), '%X' % r[2]],
                       fill=_turn_fill),
    0x0053F5E0: H.Stub('call53F5E0', 'p'),
    0x0054000C: H.Stub('call54000C', 'p'),
    0x0053F958: H.Stub('call53F958', 'p'),
    0x002919DC: H.Stub('call2919DC', 'p'),
    0x00588BE4: H.Stub('call588BE4', 'p'),
    0x002D55E8: H.Stub('call2D55E8', 'p'),
    0x002D5AB0: H.Stub('call2D5AB0', 'p'),
    0x002D5A38: H.Stub('call2D5A38', 'p'),
    0x002D5350: H.Stub('call2D5350', lambda w, r: [w.name_of(r[0]), '%X' % r[1], '%X' % r[2], _s(w, A.UC_ARM_REG_S0)]),
    0x001DCD60: H.Stub('call1DCD60', lambda w, r: [w.name_of(r[0]), w.name_of(r[1]), _s(w, A.UC_ARM_REG_S0)]),
    0x001DC3C4: H.Stub('call1DC3C4', 'pli'),
    # kind 20 (action_scene)
    0x003673F4: H.Stub('cover', '-i', default='r0'),
    0x0036746C: H.Stub('coverGone', ''),
    0x001DC844: H.Stub('call1DC844', 'pi'),
    0x001DE2B0: H.Stub('call1DE2B0', 'pi'),
    0x001DE330: H.Stub('call1DE330', 'pi'),
    0x0053EE20: H.Stub('call53EE20', 'p', fill=_float_fill('animRate')),
    0x004EB178: H.Stub('call4EB178', 'p'),
    0x00297298: H.Stub('call297298', 'pi'),
    0x0019C330: H.Stub('call19C330', 'p'),
    0x00581B9C: H.Stub('hasRails', 'p'),
    0x00582250: H.Stub('rails', 'p'),
    0x0053EE30: H.Stub('call53EE30', 'p', fill=_float_fill('animEnd')),
    0x0028D7A4: H.Stub('call28D7A4', lambda w, r: [w.name_of(r[0]), _s(w, A.UC_ARM_REG_S0)]),
    0x002900EC: H.Stub('call2900EC', 'pi', fill=_float_fill('speed')),
    # kind 0's action button (ALBW-229)
    0x004A8F40: H.Stub('call4A8F40', _hit_query_args, fill=_hit_query_fill),
    0x004A9640: H.Stub('call4A9640', _collide_args, fill=_collide_fill),
    0x00581D60: H.Stub('call581D60', ''),
    0x0052E454: H.Stub('call52E454', _under_args),
    0x0054CB00: H.Stub('call54CB00', _button_args, fill=_button_fill),
    0x004EB78C: H.Stub('call4EB78C', lambda w, r: ['%X' % w.o.uc.reg_read(A.UC_ARM_REG_S0)]),
    0x0048C258: H.Stub('sortHits', 'pi'),
    0x004A8030: H.Stub('call4A8030', _line_query_args),
    0x0052E620: H.Stub('call52E620', 'pi'),
    0x0052E83C: H.Stub('call52E83C', 'p'),
    0x00588BF0: H.Stub('call588BF0', 'pi'),
    0x001DCE44: H.Stub('call1DCE44', 'pii'),
    0x004EAF8C: H.Stub('call4EAF8C', 'psi'),
    # the item kinds (ALBW-232)
    0x002D56A8: H.Stub('call2D56A8', lambda w, r: [w.name_of(r[0]), _s(w, A.UC_ARM_REG_S0)]),
    0x0053EE40: H.Stub('call53EE40', lambda w, r: [w.name_of(r[0]), _s(w, A.UC_ARM_REG_S0)]),
    0x0018B874: H.Stub('call18B874', lambda w, r: [w.name_of(r[0]), w.name_of(r[1]), '%X' % r[2], '%X' % r[3],
                                                    '%X' % w.o.read_u32(w.o.uc.reg_read(A.UC_ARM_REG_SP))]),
    0x004E2880: H.Stub('call4E2880', lambda w, r: [_plus(w, r[0], 0x24), '%X' % r[1], '%X' % r[2], '%X' % r[3],
                                                    '%X' % w.o.read_u32(w.o.uc.reg_read(A.UC_ARM_REG_SP)),
                                                    _s(w, A.UC_ARM_REG_S0)]),
    0x00147DA0: H.Stub('call147DA0', 'p'),
    0x00147DBC: H.Stub('call147DBC', 'p'),
    0x00148354: H.Stub('call148354', 'p'),
    0x00510288: H.Stub('call510288', 'p'),
    0x00510388: H.Stub('call510388', 'p'),
    0x00148724: H.Stub('call148724', lambda w, r: ['%X' % r[0], w.name_of(r[1]), '%X' % r[2], '%X' % r[3],
                                                    '%X' % w.o.read_u32(w.o.uc.reg_read(A.UC_ARM_REG_SP))]),
    0x0053ED3C: H.Stub('call53ED3C', 'p'),
    0x0019B04C: H.Stub('actorProfile', 'i'),
    0x004C4AF4: H.Stub('spawnActor', lambda w, r: _spawn_args(w, r[1]) + ['%X' % r[2]]),
    # kind 21 (ALBW-244)
    0x005822A0: H.Stub('mapFlag', lambda w, r: ['%X' % r[1], '%X' % r[2]]),
    0x0028C920: H.Stub('setLookAt', lambda w, r: [w.name_of(r[0]), '%X' % (r[1] & 0xFF),
                                                   ','.join('%X' % w.o.read_u32(r[2] + 4 * i) for i in range(3)),
                                                   _s(w, A.UC_ARM_REG_S0), _s(w, A.UC_ARM_REG_S1)]),
    0x00556068: H.Stub('refindActor', 'p'),
    0x0068C794: H.Stub('chaseByRate', lambda w, r: [_kind_name(w, r[0]), _s(w, A.UC_ARM_REG_S0), _s(w, A.UC_ARM_REG_S1),
                                                     _s(w, A.UC_ARM_REG_S2), _s(w, A.UC_ARM_REG_S3)]),
    0x004EBA34: H.Stub('playSwordPutIn', 'p'),
    0x002D57FC: H.Stub('footstepSounds', lambda w, r: [w.name_of(r[0]), '%X' % r[1], _s(w, A.UC_ARM_REG_S0)]),
    0x001E6778: H.Stub('call1E6778', lambda w, r: [w.name_of(r[0]), w.name_of(r[1]), '%X' % r[2], '%X' % r[3],
                                                    '%X' % w.o.read_u32(w.o.uc.reg_read(A.UC_ARM_REG_SP)),
                                                    _s(w, A.UC_ARM_REG_S0)]),
    0x001E5FC4: H.Stub('call1E5FC4', lambda w, r: [w.name_of(r[0]), w.name_of(r[1]), w.name_of(r[2]), '%X' % r[3],
                                                    '%X' % w.o.read_u32(w.o.uc.reg_read(A.UC_ARM_REG_SP)),
                                                    _s(w, A.UC_ARM_REG_S0)]),
    0x0051E5F8: H.Stub('call51E5F8', lambda w, r: ['%X' % w.o.read_u32(r[2] + 4 * i) for i in range(3)] +
                       [_s(w, A.UC_ARM_REG_S0), _s(w, A.UC_ARM_REG_S1)]),
})
# the +0x5FC part's checks that take only the part, and the checks of the Player's +0x5F8, each by its address
for _a in (0x0054CA3C, 0x0054CAB4, 0x0054CBB4, 0x0054CC2C,
           0x0054C984, 0x0054C9CC, 0x0054C9F0, 0x0054CA0C, 0x0054CA88, 0x0054CB5C, 0x0054CB88, 0x0054CC00,
           0x0054CC78, 0x0054CCA4, 0x0054CD04, 0x0054CD30, 0x0054CD5C, 0x0054CE38, 0x0054CE94, 0x0054CF70,
           0x0054CF9C, 0x0054CFC8, 0x0054D020, 0x0054D108, 0x0054D11C):
    STUBS[_a] = H.Stub('in%X' % _a, 'p')
for _a in (0x005462AC, 0x005462CC, 0x0054630C, 0x0054632C, 0x0054634C, 0x0054638C, 0x005463AC, 0x005463CC,
           0x005463EC, 0x0054640C):
    STUBS[_a] = H.Stub('chk%X' % _a, 'p')


# The kinds whose constructor, destructor and enter handler run as the original's own code: kind 0 (ALBW-226); and
# those whose frame handler does too: kind 0 (ALBW-227).
PORTED_KINDS = (0, 3, 4, 5, 10, 12, 13, 14, 18, 20, 21)
PORTED_FRAMES = (0, 3, 4, 5, 10, 12, 13, 14, 18, 21)


class MachineWorld(parts.PartsWorld):
    def __init__(self, stubs):
        self.kinds = kinds()
        stubs = dict(stubs)
        for k, (ctor, dtor, enter, vt) in enumerate(self.kinds):
            if k not in PORTED_KINDS:
                stubs[dtor] = H.Stub('leave', lambda w, r, a=dtor: ['%X' % a])
                stubs[enter] = H.Stub('enter', _enter_args(enter))
            frame = arm_original.original().read_u32(vt + 0x14)
            if k not in PORTED_FRAMES:
                stubs[frame] = H.Stub('frame', _frame_args(frame))
            hit = arm_original.original().read_u32(vt + 0x20)
            if hit != 0x002D5AD8:   # the base's, which does nothing, runs as it is
                stubs[hit] = H.Stub('hit', lambda w, r, a=hit: ['%X' % a])
        # the actor's vtable +0x00 and +0x60, in the stubs' scratch code
        self.is_rate = arm_original.original().stub([0xE12FFF1E], slot=10)
        self.rate_fn = arm_original.original().stub([0xE12FFF1E], slot=11)
        self.is_type = arm_original.original().stub([0xE12FFF1E], slot=13)
        self.action_fn = arm_original.original().stub([0xE12FFF1E], slot=14)
        self.call50_fn = arm_original.original().stub([0xE12FFF1E], slot=15)
        self.place_fn = arm_original.original().stub([0xE12FFF1E], slot=16)
        self.entry10_fn = arm_original.original().stub([0xE12FFF1E], slot=17)
        self.call6C_fn = arm_original.original().stub([0xE12FFF1E], slot=22)
        stubs[self.call6C_fn] = H.Stub('actor6C', 'p')
        stubs[self.entry10_fn] = H.Stub('entry10', 'pi')
        self.mgr_enter_fn = arm_original.original().stub([0xE12FFF1E], slot=18)
        self.mgr_exit_fn = arm_original.original().stub([0xE12FFF1E], slot=19)
        stubs[self.mgr_enter_fn] = H.Stub('mgrEnter', '')
        stubs[self.mgr_exit_fn] = H.Stub('mgrExit', lambda w, r: ['%X' % r[1]])
        stubs[self.place_fn] = H.Stub('actorPlace20', 'pl', fill=_place_fill)
        stubs[self.is_rate] = H.Stub('actorType0', 'pp')
        stubs[self.action_fn] = H.Stub('actorAction', lambda w, r, fn=self.action_fn:
                                       [w.name_of(r[0]), 'itself' if r[1] == fn else w.name_of(r[1])])   # kind 20 gives it no more
        stubs[self.call50_fn] = H.Stub('actor50', lambda w, r: [w.name_of(r[0])] + ['%X' % w.o.read_u32(r[1] + o) for o in (0, 4, 0x14)])
        stubs[self.is_type] = H.Stub('isType', _type_args)
        stubs[self.rate_fn] = H.Stub('actorRate', 'p', fill=_rate_fill)
        self.rates = []
        super().__init__(stubs)
        # sead's Vector3f::ey and ::ones, as their static initializer (0x005A8AD0) leaves them (0x00348558 reads ey,
        # 0x002DFF7C ones); the arrows' spread at 0x00711088, as 0x005C87A0 leaves it
        self.o.write(0x007A923C, struct.pack('<3f', 0.0, 1.0, 0.0))
        self.o.write(0x007A9254, struct.pack('<3f', 1.0, 1.0, 1.0))
        self.o.write(0x00711088, struct.pack('<I', 0x071C71C8))
        # one degree in angle units, as the static initializer 0x005F77F0 leaves it (kind 14's stairs read it)
        self.o.write(0x00711D18, struct.pack('<I', 0x00B60B61))
        # the fissure's offset (0, 0, -5), as the same initializer leaves it at 0x007965E4 (kind 14's UraOmote reads it)
        self.o.write(0x007965E4, struct.pack('<3f', 0.0, 0.0, -5.0))
        # each kind's constructor, past its trace, runs as the action base (0x002D5C70) and then sets its own vtable:
        # its own fields are the kind's story, not the machine's
        self.finish = self.o.stub([0xE59F1004, 0xE5801000, 0xE59FF000, 0, 0], slot=12)
        self.o.call(0x005C88D4)   # the state table's names, as at start-up (ALBW-223)
        for ctor, _, _, vt in [x for k, x in enumerate(self.kinds) if k not in PORTED_KINDS]:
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
        if t in ('Actor', 'Stairs', 'Pit', 'Warp'):   # its vtable: +0x00 and +0x08 type checks, +0x20 its place, +0x4C and +0x50 the action button's, +0x60 the rate, +0x6C
            vt = self.o.alloc(0x70, 8)
            self.o.write(vt, struct.pack('<III', self.is_rate, 0, self.is_type) + bytes(0x14) +
                         struct.pack('<I', self.place_fn) + bytes(0x28) +
                         struct.pack('<II', self.action_fn, self.call50_fn) + bytes(0xC) + struct.pack('<I', self.rate_fn) +
                         bytes(8) + struct.pack('<I', self.call6C_fn))
            for i in range(int(n)):
                self.o.write(self.blocks[name][0] + i * H.TYPES[t][0], struct.pack('<I', vt))
        if t == 'Entry712':   # its vtable: +0x10 what 0x0014A204 calls
            vt = self.o.alloc(0x14, 8)
            self.o.write(vt, bytes(0x10) + struct.pack('<I', self.entry10_fn))
            for i in range(int(n)):
                self.o.write(self.blocks[name][0] + i * H.TYPES[t][0], struct.pack('<I', vt))

    def hidden(self, t, at, field):
        if field == 'k20mFE' and self.o.read(at + 0xFD, 1)[0] != 3:   # the constructor leaves it: seen once it is written
            return True
        return t == 'Action' and field in KIND_FIELDS and self.o.read_u32(at) != KIND_FIELDS[field]

    def c_row(self, i, *words):   # a row of 0x00708AA0 (the stairs' view)
        self.o.write(0x00708AA0 + 44 * int(i, 16), struct.pack('<11I', *(int(x, 16) for x in words)))

    def c_global(self, at, ref):
        self.o.write(int(at, 16), struct.pack('<I', self.addr(ref)))

    def c_update(self, name, hits, flag):
        self.o.call(0x002927A0, [self.blocks[name][0], self.addr(hits), int(flag, 16)])

    def c_burn(self, name):
        self.out.append('R %X' % self.o.call(0x0028FA44, [self.blocks[name][0]])[0])

    def c_ce(self, name):
        self.o.call(0x002904F8, [self.blocks[name][0]])

    def c_check(self, name, flag):
        self.out.append('R %X' % (self.o.call(0x0053FD30, [self.blocks[name][0], int(flag, 16)])[0] & 0xFF))

    def c_real(self, *addresses):   # run_case leaves these unanswered
        pass

    def c_l5(self, at, *args):
        at = int(at, 16)
        word = lambda i: int(args[i], 16)
        action = lambda: self.word(self.addr(args[0]) + 0x48)
        say = lambda *v: self.out.append('R ' + ' '.join('%X' % x for x in v))
        call = lambda ints, floats=(): self.o.call(at, ints, floats)
        if at == 0x00552FDC:
            say(call([self.addr(args[0])], [word(1)])[0])
        elif at in (0x005531F8, 0x001DCD60, 0x005466E8):
            way = self.o.alloc(4, 4)
            self.o.write(way, struct.pack('<I', word(1)))
            first = action() if at == 0x005466E8 else self.addr(args[0])
            ints = [first, way] + ([word(2)] if at == 0x005466E8 else [])
            r = call(ints, [word(2)] if at == 0x001DCD60 else ())[0]
            say(r, self.word(way))
        elif at in (0x0028D7A4, 0x0053EE40):
            name, field = args[0].split('+')
            r = call([self.addr(name) + int(field[1:], 16)], [word(1)])[0]
            if at == 0x0053EE40:
                say(r)
        elif at == 0x002900EC:
            say(call([self.addr(args[0]), word(1)])[2])
        elif at == 0x002D5350:
            call([action(), word(1), word(2)], [word(3)])
        elif at == 0x002D56A8:
            call([action()], [word(1)])
        elif at == 0x002D57FC:
            call([action(), word(1)], [word(2)])
        elif at == 0x002D5AB0:
            call([action()])
        elif at in (0x002D55E8, 0x002D5A38):
            say(call([action()])[0])
        elif at == 0x0054682C:
            say(call([action(), word(1)])[0])
        elif at in (0x003617B0, 0x00361910):
            say(call([self.addr(args[0])] + [int(x, 16) for x in args[1:]])[0])
        elif at == 0x0053F5F4:
            say(call([self.addr(args[0])])[0] & 0xFF)
        elif at in (0x0052E58C, 0x005299E4, 0x005530A4):
            say(call([self.addr(args[0])])[0])
        elif at == 0x0055365C:
            out = self.o.alloc(12, 4)
            self.o.write(out, bytes(12))
            r = call([action(), out])[0] & 0xFF
            say(r, *struct.unpack('<3I', self.o.read(out, 12)))
        else:
            raise ValueError('l5 %X is not one' % at)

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
                self.o.write(r + 4 * i, struct.pack('<I', self.addr(p)))

    def c_byte7128A8(self):
        self.out.append('B %X' % self.o.read(0x7128A8, 1)[0])

    def c_change(self, name):
        self.out.append('R %X' % self.o.call(0x002908B8, [self.blocks[name][0]])[0])

    def c_interact(self, name):   # kind 0's action button, 0x00348558
        buf = self.word(self.blocks[name][0] + 0x48)
        self.out.append('R %X' % self.o.call(0x00348558, [buf])[0])

    def c_act18(self, name):   # the action's vtable +0x18
        buf = self.word(self.blocks[name][0] + 0x48)
        self.o.call(self.o.read_u32(self.word(buf) + 0x18), [buf])

    def c_frame(self, name, state, flag):   # the action's vtable +0x14
        buf = self.word(self.blocks[name][0] + 0x48)
        s = int(state, 16) & 0xFFFF   # as the machine passes it: a halfword, sign-extended
        s = (s - 0x10000 if s & 0x8000 else s) & 0xFFFFFFFF
        self.o.call(self.o.read_u32(self.word(buf) + 0x14), [buf, s, int(flag, 16)])

    def c_mgr61c(self, name, current, exit_form, enter_form):
        """The +0x61C machine NAME in state CURRENT with handlers: its exit handler for that state and its enter
        handler for state 0, each as a member-function pointer of the form n (none), z (none, the adjustment even
        and not 0), f (the function), v (virtual, at the vtable's +0) or w (virtual, at its +4). The owner holds two
        vtables, the enter handler's at +0 and the exit handler's at +4 (the adjustment's half)."""
        base = self.blocks[name][0]
        own = self.o.alloc(8, 8)
        vt = self.o.alloc(16, 8)
        self.o.write(vt, struct.pack('<4I', self.mgr_enter_fn, self.mgr_enter_fn, self.mgr_exit_fn, self.mgr_exit_fn))
        self.o.write(own, struct.pack('<II', vt, vt + 8))

        def entry(form, fn, half):
            return {'n': (0, 0), 'z': (0, 2), 'f': (fn, 0), 'v': (0, 2 * half + 1), 'w': (4, 2 * half + 1)}[form]
        cur = int(current, 16)
        tabs = []
        for form, fn, half, at in ((exit_form, self.mgr_exit_fn, 4, cur), (enter_form, self.mgr_enter_fn, 0, 0)):
            t = self.o.alloc(24, 8)
            self.o.write(t, bytes(24))
            if 0 <= at < 3:
                self.o.write(t + 8 * at, struct.pack('<II', *entry(form, fn, half)))
            tabs.append(t)
        self.o.write(base + 4, struct.pack('<B', cur & 0xFF))
        self.o.write(base + 0x10, struct.pack('<IIII', 0, own, tabs[1], 0))
        self.o.write(base + 0x20, struct.pack('<I', tabs[0]))

    def c_rate(self, value):
        self.rates.append(float(value[2:]))


def run_case(c, label, text):
    lines = [l.strip() for l in text.strip().splitlines()]
    real = {int(a, 16) for l in lines if l.startswith('real ') for a in l.split()[1:]}
    real |= {int(l.split()[1], 16) for l in lines if l.startswith('l5 ')}
    w = MachineWorld({a: s for a, s in STUBS.items() if a not in real})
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
block Gnd P604
block P608 Hits
block Game Game
block Snd Sound
global 706E20 @Game
global 711F50 @Snd
set Player model @Mdl
set Player m604 @Gnd
set Player m608 @P608
set Player m3E8 1234567
part Sword 5FC @Player
set Player m5FC @Sword
set Sword m24 f:0.5
block Mem Raw 7
ret allocate @Mem.0 @Mem.1 @Mem.2 @Mem.3 @Mem.4 @Mem.5 @Mem.6
machine M @Player
'''


# What StageIn (kind 14, action_stage) reads, for the cases that enter 0x58 as a state of their own kind:
# [0x0070BB18], whose entries it gives Link's place to (none here), and [0x00712450], whose 15 entries its frame tells.
STAGE_IN = ('block GBB18 Obj70BB18\nglobal 70BB18 @GBB18\nblock G712 Obj712450\nblock E712 Entry712 15\n' +
            ''.join('set G712 m%X @E712.%d\n' % (0x10 + 4 * i, i) for i in range(15)) + 'global 712450 @G712\n')


@test('link_machine_build', sources=SRC)
def machine_build(c):
    """0x002933AC: the machine's fields, its seven parts (each one's allocation failing in turn), and the first action, Wait's
    kind 0, built through the kinds' table on the action base (0x002D5C70)."""
    run_case(c, 'all parts', WORLD + 'dump\n')
    for i in range(7):
        run_case(c, 'part %d not allocated' % i, WORLD.replace('@Mem.%d' % i, '0') + 'dump\n')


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
# What the item kinds' enters (action_items) read, for the cases that enter one: the gauge part at the Player's +0x5F8,
# the type objects taken as made, and an actor for the Ice Rod's shot to be made as.
ITEMS = '''part Gauge 5F8 @Player
set Player m5F8 @Gauge
set Gauge m10 f:600
global 725B24 1
global 726E88 1
global 7279C0 1
block IAct Actor
block IProf Raw
ret actorProfile @IProf
ret spawnActor @IAct
'''


# What a scene's states (kind 20, action_scene) read: the type objects taken as made, the map, the lights, a stage's rails and their points.
SCENE = '''global 726A60 1
global 725B44 1
global 726888 1
global 725FB4 1
global 725E84 1
block Map Obj8E0
global 70C8E0 @Map
block BB Obj70BB18
global 70BB18 @BB
'''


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
    # every state of kind 20, plain (test_link_action_scene.py has the rest of each)
    cases += [('kind 20, %X' % s, SCENE, '%X' % s) for s in range(0x7E, 0x91)]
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
        ('to 0x58', STAGE_IN + 'block Room Room\nglobal 709DF8 @Room\nset Player m434 1', '58'),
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
        ('Move, an actor', 'set Player m620 1\nblock Act Actor\nret actorById @Act\nret actorType0 1\nrate f:0.1', '1'),
        ('Move, not that actor', 'set Player m620 1\nblock Act Actor\nret actorById @Act\nret actorType0 0', '1'),
        ('Move, no actor', 'set Player m620 1', '1'),
    ]
    for state in ['5', '17', '4B', '51', '84', '2C']:
        runs.append(('frames to %s' % state, '', state))
    for state in ['84', '88']:
        runs.append(('frames from %s' % state, 'request M %s\nchange M' % state, '31'))
    # +0x84 by kind, for the states with flag 0x400 (the item kinds' enters given what they read: ITEMS)
    for state in ['2C', '33', '35', '37', '3A', '4A', '4C', '53', '56', 'AD', '9C', '9D', 'A0', 'A1', 'A4', 'A6', 'A7']:
        runs.append(('+0x84 for %s' % state, ITEMS, state))
    for label, setup, state in runs:
        run_case(c, label, change_case(setup, state, '3 0 0 0 0 0 0 0'))
    for p0 in ['0', '1', '2', '3', '4', '5', 'FFFFFFFF']:
        run_case(c, '0x9E with %s' % p0, change_case('', '9E', p0))
    run_case(c, '0x9F with 4', change_case('', '9F', '4'))


# The machine with what its frame reads: the Player's +0x604, the hit receiver, the room ([0x00709DF8], kind 7 unless
# a case changes it), [0x0070B728] (busy with nothing), [0x0070C8E0], [0x00708998], and the part at +0x70 (P70) and an
# object for +0xD4 that the cases can set.
UWORLD = WORLD.replace('ret allocate @Mem.0 @Mem.1 @Mem.2 @Mem.3 @Mem.4 @Mem.5 @Mem.6\nmachine M @Player', '''
set Player m5B0 3F800000
block Room Room
set Room m18 7
global 709DF8 @Room
block Busy Busy
global 70B728 @Busy
block G8E0 Obj8E0
block Near Raw
set G8E0 m38 @Near
global 70C8E0 @G8E0
block G998 Obj998
block G998b Obj998b
set G998b m188 FFFFFFFF
set G998 m18 @G998b
global 708998 @G998
block Hits Hits
block Hit Hit
block P70 Part70
block D4 ObjD4
block Act Actor
ret allocate @Mem.0 @Mem.1 @Mem.2 @Mem.3 @P70 @Mem.5 @Mem.6
machine M @Player
''')
assert UWORLD != WORLD


def upd(setup, flag='0'):
    return UWORLD + setup + '\nupdate M @Hits %s\ndump\n' % flag


def go(state):   # the machine put in a state first
    return 'request M %s\nchange M\n' % state


# A hit taken: the hit receiver's +0x350 set, 0x003617B0 saying there is one, the Player able to take it.
HIT = '''set Hits m350 @Hit
set Player m598 1
ret call3617B0 1
ret call4D80EC 1000
set Player m3E8 300
set Hit m10 5
set Hit m14 f:2
set Hits m34C 77
'''
BEHIND = 'ret call58E2B8 40B60B61\n'


@test('link_machine_update', sources=SRC)
def machine_update(c):
    """0x002927A0 without a hit: the counters, +0x84, the pending request's early way to the change (no frame
    handler), the fall (state 0x11) and what keeps it, dying (0x98), the +0x114 record from 0x0053B3E8, the frame
    handler, the animations after no change, the part at +0x70, +0x90's count, +0xC1 to +0xC4, and the flag."""
    runs = [
        ('plain', ''),
        ('the flag', '', '1'),
        ('a request pending', 'request M 31'),
        ('counters, +0x80', 'set M m80 2\nset M m7F 3'),
        ('counters, +0x7F', 'set M m7F 3'),
        ('counters, the flag', 'set M m80 2\nset M m7F 3', '1'),
        ('+0x84 0xF', 'set M m84 F'),
        ('+0x84 -1', 'set M m84 FF'),
        ('+0x84, 0x0052EE58', 'set M m84 3\nret call52EE58 1'),
        ('+0x84, 0x0052E5E4', 'set M m84 3\nret call52E5E4 1'),
        ('+0x84, +0xC7 clear', 'set M m84 3\nset M mC7 0'),
        ('flags 0x1000', go('3B')),
        ('flags 0x1000, 0x0052E8A0', go('3B') + 'ret call52E8A0 1'),
        ('a fall', 'set Gnd m4B8 1'),
        ('a fall, 0x005530A4', 'ret call5530A4 1'),
        ('a fall, 0x0052E8A0', 'set Gnd m4B8 1\nret call52E8A0 0 0 0 1'),
        ('a fall, busy with +0x74', 'set Gnd m4B8 1\nset Busy m44 @Mem.5'),
        ('a fall, busy with another', 'set Gnd m4B8 1\nset Busy m44 @Mem.2'),
        ('a fall in 0x11', go('11') + 'set Gnd m4B8 1'),
        ('a fall in 0x29', go('29') + 'set Gnd m4B8 1'),
        ('a fall in 0x7B', go('7B') + 'set Gnd m4B8 1'),
        ('a fall in 0x5D', go('5D') + 'set Gnd m4B8 1'),
        ('a fall in kind 0x15', go('91') + 'block Look P610\nset Player m610 @Look\nset Gnd m4B8 1'),
        ('dying', 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nret call552FC0 0 1'),
        ('dying, +0xBD', 'ret call52E8A0 0 1\nret call584A38 1'),
        ('dying, +0x6C1', 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nret call552FC0 0 1\nset Player m6C1 1'),
        ('dying, in 0x28', go('28') + 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nret call552FC0 0 1'),
        ('dying, in 0x58', STAGE_IN + go('58') + 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nret call552FC0 0 1'),
        ('dying, +0x5B0', 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nset Player m5B0 0'),
        ('dying, 0x005591A0', 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nret call5591A0 1'),
        ('dying, nothing', 'ret call52E8A0 0 1\nset Busy m44 @Mem.2'),
        ('dying, not flag 0x800', go('31') + 'ret call52E8A0 0 1\nset Busy m44 @Mem.2\nret call552FC0 0 1'),
        ('+0x114 found', 'ret call584A38 1\nret call53B3E8 1\nret found 1234'),
        ('+0x114 not found', 'ret call584A38 1\nret call53B3E8 0'),
        ('+0x114, the flag', 'ret call584A38 1\nret call53B3E8 1', '1'),
        ('no change, +0xC5', 'set M mC5 1'),
        ('no change, +0xC7', 'set M mC7 0'),
        ('no change, row halfword', go('1')),
        ('0x87 on +0x3C', 'set Mdl m52 87\nret call53EDBC 1\nset M mC5 1'),
        ('0x87 on +0x3C, no', 'set Mdl m52 87\nset M mC5 1'),
        ('part +0x70 busy, 2', 'set Busy m44 @P70\nset P70 m7C 2\nset Gnd m4B8 1'),
        ('part +0x70 busy, 4', 'set Busy m44 @P70\nset P70 m7C 4\nret call552FC0 1'),
        ('part +0x70 busy, 3', 'set Busy m44 @P70\nset P70 m7C 3\nret call552FC0 1'),
        ('part +0x70 busy, none', 'set Busy m44 @P70\nset P70 m7C 2'),
        ('+0x90 counts', 'set M m96 1\nset M m90 2'),
        ('+0x90 at the limit', 'set M m96 1\nset M m90 5\nset M m95 5'),
        ('+0x90 past it', 'set M m96 1\nset M m90 6\nset M m95 5'),
        ('+0xC1 to +0xC2', 'set M mC1 1\nset M mC4 0'),
        ('+0xC4, another room', 'set M mC4 0\nset Room m18 3'),
        ('+0xC4, room 0x25', 'set M mC4 0\nset Room m18 25'),
        ('+0xC4, +0x6BD', 'set M mC4 0\nset Room m18 3\nset Player m6BD 1'),
    ]
    for r in runs:
        run_case(c, r[0], upd(r[1], r[2] if len(r) > 2 else '0'))


@test('link_machine_hits', sources=SRC)
def machine_hits(c):
    """0x002927A0's hit: each kind (0 to 9, -1, and others) from in front and behind, the force, the direction (from
    where the hit came, or its own when it has one), what stops it, the fire pillar, swimming, the shield, the
    hammer, the tornado and the boomerang's pull, and the parameters the damage state is given."""
    runs = []
    for k in ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', 'A', '80', 'FE']:
        runs.append(('kind %s' % k, HIT + 'set Hit kind %s' % k))
        runs.append(('kind %s behind' % k, HIT + BEHIND + 'set Hit kind %s' % k))
    runs += [
        ('a push', HIT + 'set Hit kind FF\nset Hits m354 f:1.5\nset Hits m358 f:7\nset Hits m35C f:-2\nset Player m3D0 f:1'),
        ('a push in 0x3C', go('3C') + HIT + 'set Hit kind FF\nset Hits m354 f:1.5'),
        ('its own direction', HIT + 'set Hits m364 f:1\nret call68C690 2000'),
        ('its own direction, -0', HIT + 'set Hits m368 f:-0'),
        ('its own direction, NaN', HIT + 'set Hits m360 f:nan\nret call68C690 2000'),
        ('no hit', 'set Player m598 1\nret call3617B0 1'),
        ('flags 0x100', go('2F') + HIT),
        ('+0x6C6', HIT + 'set Player m6C6 1'),
        ('+0x5B0', HIT + 'set Player m5B0 0'),
        ('0x00361910', HIT + 'ret call361910 1'),
        ('+0xB0', HIT + 'set M mB0 1'),
        ('spinning', go('3B') + HIT),
        ('0x003617B0 says none', HIT.replace('ret call3617B0 1', 'ret call3617B0 0')),
        ('+0x598', HIT + 'set Player m598 0'),
        ('the flag', HIT, '1'),
        ('+0x7F', HIT + 'set M m7F 2'),
        ('kind 3 in 0x17', go('17') + HIT + 'set Hit kind 3'),
        ('kind 4 in 0x17', go('17') + HIT + 'set Hit kind 4'),
        ('kind 5 in 0x16', go('16') + HIT + 'set Hit kind 5'),
        ('kind 5 in 0x21, no damage', go('21') + HIT + 'set Hit kind 5'),
        ('kind 5 in 0x21, damage', go('21') + HIT + 'set Hit kind 5\nret call52E7D8 3'),
        ('kind 9 in 0x21', go('21') + HIT + 'set Hit kind 9'),
        ('no damage', HIT + 'set Hit m10 0'),
        ('fire pillar, no actor', HIT + 'set Hit m3 1\nset Hit m1 D'),
        ('fire pillar, no actor, behind', HIT + BEHIND + 'set Hit m3 1\nset Hit m1 D'),
        ('fire pillar, the Player', HIT + 'set Hit m3 1\nret actorById @Act\nset Act m50 9\nset Player m2CC 9\nset Hit m0 3\nset Hit m1 3'),
        ('fire pillar, 3 3', HIT + 'set Hit m3 1\nret actorById @Act\nset Act m50 9\nset Hit m0 3\nset Hit m1 3'),
        ('fire pillar, m1 1', HIT + 'set Hit m3 1\nret actorById @Act\nset Hit m1 1'),
        ('fire pillar, m0 2', HIT + 'set Hit m3 1\nret actorById @Act\nset Hit m0 2'),
        ('fire pillar, another room', HIT + 'set Hit m3 1\nret actorById @Act\nset Hit m0 2\nset Room m18 3'),
        ('fire pillar, fire', HIT + 'set Hit m3 1\nret actorById @Act\nset Hit m1 D\nset Room m18 3'),
        ('m3 2, 3 3', HIT + 'set Hit m3 2\nret actorById @Act\nset Act m50 9\nset Hit m0 3\nset Hit m1 3'),
        ('m3 2, 3 3, in 0x16', go('16') + HIT + 'set Hit m3 2\nret actorById @Act\nset Act m50 9\nset Hit m0 3\nset Hit m1 3'),
        ('m3 2, +0x50 0', HIT + 'set Hit m3 2\nret actorById @Act\nset Hit m0 3\nset Hit m1 3'),
        ('m3 2, none', HIT + 'set Hit m3 2\nset Hit m0 3\nset Hit m1 3'),
        ('a hammer', HIT + 'set Hit m1 C'),
        ('a tornado', HIT + 'set Hit m1 B'),
        ('a tornado in 0x3E', go('3E') + HIT + 'set Hit m1 B'),
        ('a boomerang', HIT + 'set Hit m1 A'),
        ('ice', HIT + 'set Hit m1 9'),
        ('ice, a shield', HIT + 'set Hit m1 9\nret call53F2D4 1\nset Hits m370 8'),
        ('swimming', HIT + 'set Gnd m328 80\nset Gnd m33C C'),
        ('swimming, behind', HIT + BEHIND + 'set Gnd m328 80\nset Gnd m33C C'),
        ('swimming, not deep', HIT + 'set Gnd m328 80\nset Gnd m33C B'),
        ('a shield', HIT + 'ret call53F2D4 1\nset Hits m370 8'),
        ('a shield, not flag 8', HIT + 'ret call53F2D4 1\nset Hits m370 7'),
        ('a shield in 0x27', go('27') + HIT + 'ret call53F2D4 1\nset Hits m370 8'),
        ('a shield in 0x27, later', go('27') + 'set M frames 9\n' + HIT + 'ret call53F2D4 1\nset Hits m370 8'),
        ('dazed by 0x001DD48C', HIT + 'set Hit kind 5\nret call1DD48C 1\nret call52E8A0 0 0 1'),
        ('0x001DD48C, not dazed', HIT + 'ret call1DD48C 1\nret call52E8A0 0 0 1'),
        ('0x001DD48C, not 0x0052E8A0', HIT + 'set Hit kind 5\nret call1DD48C 1'),
        ('a hit handler, kind 11', go('4C') + HIT),
        ('a hit handler, kind 17', go('73') + HIT),
        ('a hit handler, kind 23', go('9C') + HIT),
    ]
    for r in runs:
        run_case(c, r[0], upd(r[1], r[2] if len(r) > 2 else '0'))


@test('link_machine_burn', sources=SRC)
def machine_burn(c):
    """0x0028FA44: on ground that burns, the fire damage state in front (0x1F) or behind (0x20) by the sign of the
    ground's vector against the way Link faces (y left out), and what stops it."""
    face = 'set Gnd m16B 1\nset Player m3E8 4000\nret facing 3F800000 3F800000 0\n'
    runs = [
        ('none', ''),
        ('in front', face + 'set Gnd m170 f:-1'),
        ('behind', face + 'set Gnd m170 f:1'),
        ('zero', face),
        ('y left out', face + 'set Gnd m174 f:5'),
        ('y infinite', face + 'set Gnd m174 f:inf\nset Gnd m170 f:1'),
        ('NaN', face + 'set Gnd m178 f:nan\nret facing 0 0 3F800000'),
        ('+0x7F', face + 'set M m7F 1'),
        ('+0xB0', face + 'set M mB0 1'),
        ('kind 1', go('B') + face),
        ('0x1F pending', face + 'request M 1F'),
        ('0x20 pending', face + 'request M 20'),
        ('0x0052E8A0', face + 'ret call52E8A0 1'),
        ('flags 0x100', go('2F') + face),
        ('a hit handler', go('4C') + face),
    ]
    for label, setup in runs:
        run_case(c, label, UWORLD + setup + '\nburn M\ndump\n')


@test('link_machine_ce', sources=SRC)
def machine_ce(c):
    """0x002904F8: +0xCE set only where its rules allow, including the first frames, when the previous state is -1
    and the row read for it is the statics at 0x00711198."""
    runs = [
        ('Wait', ''),
        ('first frames, in 7', 'ret call552FC0 0\n' + go('7') + 'set M previous FFFF'),
        ('first frames, Landing', go('7') + 'set M previous FFFF'),
        ('first frames, Jump', go('2') + 'set M previous FFFF'),
        ('first frames, later', go('2') + 'set M previous FFFF\nset M frames 3'),
        ('Jump', go('2')),
        ('Grab', go('6B')),
        ('ReverseGrab', go('6C')),
        ('Move', go('1')),
        ('0x00552FC0, Jump', go('2') + 'ret call552FC0 1'),
        ('0x00552FC0, 0x5F', 'set M current 5F\nret call552FC0 1'),   # 0x5F's enter is ALBW-253's
        ('0x00552FC0, 0x1D', go('1D') + 'ret call552FC0 1'),
        ('+0x620', 'set Player m620 1'),
        ('+0x5B0', 'set Player m5B0 0'),
        ('busy', 'set Busy m44 @Mem.2'),
        ('+0x7C', 'set M m7C 1'),
        ('kind 8', go('3F')),
        ('kind 0x11', go('73')),
        ('kind 0x12', go('78')),
        ('0x0052EE58', 'ret call52EE58 1'),
        ('deep water', 'set Gnd m328 80\nset Gnd m33C C'),
        ('water', 'set Gnd m328 80'),
        ('from a state with flag 2', STAGE_IN + go('58') + go('0') + 'set M frames 1'),
        ('from a state with flag 2, to 7', STAGE_IN + go('58') + go('7') + 'set M frames 2'),
        ('from a state with flag 2, later', STAGE_IN + go('58') + go('2') + 'set M frames 3'),
    ]
    for label, setup in runs:
        run_case(c, label, UWORLD + 'set M mCE 5\n' + setup + '\nce M\ndump\n')


@test('link_machine_check', sources=SRC)
def machine_check(c):
    """0x0053FD30: false in kind 0x13 or with 0x7B asked; otherwise true by the room (7, 0x25, then 8 and 0x26 through
    0x004B083C), by the actor [0x0070B728] is busy with (two types), or the state's flag 1, or with the argument the
    state's flag 0x40000; then, true or with +0xD4's +0x2E low byte 1, 0x00584A38 on the part at +0x70."""
    runs = [
        ('room 7', 'ret call584A38 1', '0'),
        ('room 7, 0x00584A38 no', '', '0'),
        ('room 0x25', 'set Room m18 25\nret call584A38 1', '0'),
        ('room 8', 'set Room m18 8\nret call584A38 1', '0'),
        ('room 0x26', 'set Room m18 26\nret call584A38 1', '0'),
        ('room 3, Wait', 'set Room m18 3\nret call584A38 1', '0'),
        ('room 3, flag 1', 'set Room m18 3\nret call584A38 1\n' + go('1'), '0'),
        ('room 3, flag 0x40000', 'set Room m18 3\nret call584A38 1\n' + ITEMS + go('34'), '1'),
        ('room 3, flag 0x40000, no argument', 'set Room m18 3\nret call584A38 1\n' + ITEMS + go('34'), '0'),
        ('room 3, busy, first type', 'set Room m18 3\nret call584A38 1\nset Busy m44 @Act\nret isType 1', '0'),
        ('room 3, busy, second type', 'set Room m18 3\nret call584A38 1\nset Busy m44 @Act\nret isType 0 1\n' + go('4'), '0'),
        ('room 3, busy, neither', 'set Room m18 3\nret call584A38 1\nset Busy m44 @Act\n' + go('4'), '0'),
        ('room 3, no flag 1', 'set Room m18 3\nret call584A38 1\n' + go('4'), '0'),
        ('+0xD4 1', 'set Room m18 3\nret call584A38 1\nset M mD4 @D4\nset D4 m2E 101', '0'),
        ('+0xD4 2', 'set Room m18 3\nret call584A38 1\nset M mD4 @D4\nset D4 m2E 2', '0'),
        ('kind 0x13', go('7B') + 'ret call584A38 1', '0'),
        ('0x7B asked', 'request M 7B\nret call584A38 1', '0'),
        ('0x10007B asked', 'request M 1007B\nret call584A38 1', '0'),
    ]
    for label, setup, flag in runs:
        run_case(c, label, UWORLD + setup + '\ncheck M %s\n' % flag)
