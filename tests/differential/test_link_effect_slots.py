"""Link's effect slots (src/game/player/effect_slots, docs/link.md): the base and the slots at Player +0x630 to
+0x690, each run as the original and as ours through the Link harness (tests/link/link_harness.py), every call out
of a slot a tag, every field compared.

The slots' own commands:

    slot NAME CLASS @OWNER [SIDE]
                               a slot of the class with vtable CLASS (hex, no 0x) for OWNER (a PlayerState: the
                               Player's object at +0x40C), made as the Player constructor makes it: the base
                               constructor (0x002D43C8), the vtable, and the class's own starting values; SIDE is
                               the byte +0x1C of the two pairs (0x006EA700, 0x006E6C78)
    call NAME METHOD ARGS...   create; update @PLAYER; clear; setValue A @B; restoreWord K; isType own|root|other|0
                               (other: the +0x658 slot's type, or the first slot's for that slot itself); callback K
                               (the lamp's emitter callback 0x003B5790 for emitter K)
    move X Y Z                 where the lamp's emitter is after the next set update that has a callback: the set's
                               update (a stub) would call the callback, which moves it

A case makes a block named EffectTable: the original finds it at [0x00711010]+0x10.
"""
import importlib.util
import struct
import subprocess
import sys

import arm_original
import native
from check import test

ROOT = native.ROOT


def _load_harness():   # it lives in tests/link (not a harness folder): a source of the Link tests only
    spec = importlib.util.spec_from_file_location('link_harness', ROOT / 'tests' / 'link' / 'link_harness.py')
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


H = _load_harness()
BUILT = ['tests/link/link_cli.cpp', 'src/game/player/effect_slots.cpp', 'src/game/engine/mtx_math.cpp',
         'src/game/common/not_ported.cpp', 'src/game/engine/vec_math.cpp', 'src/game/engine/vec_leaves.cpp',
         'src/game/engine/camera_math.cpp', 'src/game/engine/euler_angles.cpp', 'src/game/sead/mathf.cpp',
         'src/game/common/game_tables.cpp', 'src/game/player/player_parts.cpp', 'src/game/common/state_mgr.cpp',
         'src/game/sead/safe_string.cpp', 'src/game/player/state_machine.cpp', 'src/game/player/link_walk.cpp', 'src/game/player/action_wait.cpp', 'src/game/player/action_items.cpp', 'src/game/player/action_door.cpp', 'src/game/player/action_stage.cpp', 'src/game/player/action_talk.cpp', 'src/game/player/action_scene.cpp', 'src/game/player/player_states.cpp',
         'src/game/common/object_00709df8.cpp', 'src/game/sead/list.cpp', 'src/game/sead/ptr_array.cpp', 'src/game/common/float_leaves.cpp',
         'src/game/crt/float_to_s64.cpp', 'src/game/crt/runtime_leaves.cpp']
SRC = BUILT + ['src/game/sead/delegate_event.h', 'src/game/common/float_leaves.h', 'src/game/common/field_access.h', 'src/game/crt/float_to_s64.h', 'src/game/player/state_machine.h', 'src/game/player/link_walk.h', 'src/game/player/state_action.h', 'src/game/player/action_wait.h', 'src/game/player/action_items.h', 'src/game/player/action_door.h', 'src/game/player/action_stage.h', 'src/game/player/action_talk.h', 'src/game/player/action_scene.h', 'src/game/player/action_sword.h', 'src/game/common/fader_set.h', 'src/game/common/stage_object.h', 'src/game/common/object_00709df8.h', 'src/crt/arm_arith.h', 'src/game/player/player_states.h', 'tests/link/link_world.h', 'src/game/player/effect_slots.h', 'src/game/engine/mtx_math.h',
               'src/game/engine/vec_math.h', 'src/game/engine/vec_leaves.h', 'src/game/engine/camera_math.h',
               'src/game/engine/euler_angles.h', 'src/game/sead/mathf.h', 'src/crt/arm_float.h',
               'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/game/player/player_parts.h', 'src/game/common/state_mgr.h',
               'src/game/sead/safe_string.h', 'src/game/sead/disposer.h', 'src/game/sead/heap.h',
               'tests/link/link_harness.py', 'tests/native/quiet_faults.h', 'src/crt/arm_mathf.h',
               'src/crt/arm_mathf_tables.h', 'src/crt/arm_mul_fz.h', 'src/game/common/not_ported.h',
               'src/game/crt/runtime_leaves.h', 'src/game/graphics/bch_file.h', 'src/game/graphics/render_mgr.h',
               'src/game/sdk/gr_shader.h', 'src/game/sdk/os_sync.h', 'src/game/sead/critical_section.h',
               'src/game/sead/delegate.h', 'src/game/sead/list.h', 'src/game/sead/ptr_array.h',
               'src/game/sead/resource_mgr.h', 'src/game/sead/singleton.h', 'src/game/sead/thread.h',
               'src/game/actor/actor_profile.h', 'src/game/collision/collider.h', 'src/game/collision/collision_mgr.h', 'src/game/collision/shape.h', 'src/game/collision/file_shape.h',
               'src/game/common/actors.h', 'src/game/common/object_0070bb18.h', 'src/game/common/stage_file.h', 'src/game/common/world_objects.h',
               'src/game/effect/effect_links.h', 'src/game/effect/sound_links.h', 'src/game/engine/fast_math.h', 'src/game/graphics/bch_model.h',
               'src/game/graphics/draw_item.h', 'src/game/graphics/light_buffers.h', 'src/game/graphics/light_ctrl.h',
               'src/game/graphics/model_animator.h', 'src/game/graphics/model_instance.h', 'src/game/player/hit_receiver.h',
               'src/game/player/link_models.h', 'src/game/player/player.h', 'src/game/player/player_model.h', 'src/game/sdk/h3d_animation.h',
               'src/game/sdk/h3d_model.h', 'src/game/sdk/h3d_pose.h', 'src/game/sead/obj_array.h', 'src/game/sead/str_tree_map.h']

H.add_type('EmitterSet', 0x170, {'data': (0x20, 'p'), 'res': (0x24, 'p'), 'alive': (0x30, 'b'), 'm50': (0x50, 'p'),
                                 'm74': (0x74, 'u'), 'm78': (0x78, 'u'), 'm7C': (0x7C, 'u'), 'mtx': (0x80, 'm'),
                                 'flags': (0x164, 'u'), 'callback': (0x16C, 'p')})
H.add_type('EmitterSetData', 0x8, {'list': (0, 'p'), 'emitters': (4, 'u')})
H.add_type('EmitterData', 0x154, {'flags': (0, 'h'), 'c0': (0x24, 'u'), 'c1': (0x28, 'u'), 'm110': (0x110, 'f'),
                                   'm128': (0x128, 'f')})
H.add_type('EmitterSetRes', 0x18, {'entries': (0xC, 'p'), 'matrices': (0x14, 'p')})
H.add_type('EmitterEntry', 0x40, {'flags': (0, 'u')})
H.add_type('Part50', 0xC, {'m08': (8, 'p')})
H.add_type('Profile', 0x1F0, {'m1EC': (0x1EC, 'u')})
H.add_type('EffectTable', 0x430, dict([('m18', (0x18, 'p'))] + [('m%X' % o, (o, 'u')) for o in range(0x1C, 0x90, 4)] +
                                      [('m408', (0x408, 'u')), ('m424', (0x424, 'u')), ('m428', (0x428, 'u'))]))
H.add_type('ModelAnim', 0xA8, {'frames': (0xC, 'u'), 'frame': (0x14, 'p')})
H.add_type('AnimFrame', 0x28, {'m08': (8, 'f'), 'm0C': (0xC, 'f'), 'm10': (0x10, 'f'), 'm14': (0x14, 'f'),
                               'm18': (0x18, 'u'), 'm25': (0x25, 'b'), 'm26': (0x26, 'b')})
H.add_type('Raw', 0xA8, {})

BASE_FIELDS = {'set': (4, 'p'), 'owner': (8, 'p'), 'w0': (0xC, 'u'), 'w1': (0x10, 'u'), 'w2': (0x14, 'u'),
               'm18': (0x18, 'b')}
FOUR = {'s0': (0x1C, 'p'), 's1': (0x20, 'p'), 's2': (0x24, 'p'), 's3': (0x28, 'p')}
ROOT_TYPE = 0x0072680C
# vtable: (size, type check, create, update, own fields, starting values the Player constructor gives)
CLASSES = {
    '6E6CF0': (0x2C, 0x0055B6B4, 0x0038B298, 0x0038B384, FOUR, {}),
    '6E88C4': (0x1C, 0x0055E378, 0x003A5990, 0x003A59E8, {}, {}),
    '6E8914': (0x1C, 0x0055E4E0, 0x003A5AB8, 0x003A5B10, {}, {}),
    '6E7FC0': (0x1C, 0x0055D3B0, 0x0039FA78, 0x0039FAD0, {}, {}),
    '6E495C': (0x1C, 0x00556ED8, 0x00363978, 0x003639D0, {}, {}),
    '6E6CA0': (0x30, 0x0055B54C, 0x0038B0D0, 0x0038B15C,
               {'bow': (0x1C, 'p'), 'emitter': (0x20, 'u'), 'wx': (0x24, 'f'), 'wy': (0x28, 'f'), 'wz': (0x2C, 'f')},
               {0x20: 0xFFFFFFFF}),
    '6E7F98': (0x1C, 0x0055D2FC, 0x0039F9D4, 0x0039FA3C, {}, {}),
    '6E893C': (0x20, 0x0055E594, 0x003A5B4C, 0x003A5C50, {'anim': (0x1C, 'p')}, {}),
    '6E8F7C': (0x20, 0x0055F040, 0x003AE590, 0x003AE634, {'hook': (0x1C, 'u')}, {0x1C: 0xFFFFFFFF}),
    '6E9904': (0x20, 0x0055F6D8, 0x003B54E0, 0x003B5688, {'anim': (0x1C, 'p')}, {}),
    '6E7FE8': (0x2C, 0x0055D464, 0x0039FB0C, 0x0039FB94, FOUR, {}),
    '6E992C': (0x1C, 0x0055F78C, 0x003B56FC, 0x003B5754, {}, {}),
    '6E58B8': (0x1C, 0x005591B4, 0x00377364, 0x003773BC, {}, {}),
    '6EA6D8': (0x1C, 0x005602DC, 0x003C0128, 0x003C0180, {}, {}),
    '6E9DD4': (0x1C, 0x0055FEB0, 0x003BB6CC, 0x003BB730, {}, {}),
    '6EAA68': (0x1C, 0x005606A8, 0x003C1EEC, 0x003C1F50, {}, {}),
    '6E88EC': (0x1C, 0x0055E42C, 0x003A5A24, 0x003A5A7C, {}, {}),
    '6E6CC8': (0x1C, 0x0055B600, 0x0038B204, 0x0038B25C, {}, {}),
    '6E7F70': (0x1C, 0x0055D248, 0x0039F940, 0x0039F998, {}, {}),
    # the lamp: its callback object at +0x1C (vtable 0x006EF844, the slot, the emitter)
    '6E9954': (0x60, 0x0055F840, 0x003B5840, 0x003B5A18,
               {'cb': (0x1C, '-'), 'cbOwner': (0x20, 'p'), 'cbEmitter': (0x24, 'u'), 'anim': (0x28, 'p'),
                'joint94': (0x2C, 'b'), 'emitter': (0x30, 'u'), 'angle': (0x34, 'u'), 'angleSpeed': (0x38, 'u'),
                'px': (0x3C, 'f'), 'py': (0x40, 'f'), 'pz': (0x44, 'f'), 'lx': (0x48, 'f'), 'ly': (0x4C, 'f'),
                'lz': (0x50, 'f'), 'qx': (0x54, 'f'), 'qy': (0x58, 'f'), 'qz': (0x5C, 'f')},
               {0x1C: 0x006EF844, 0x20: 'self', 0x24: 0xFFFFFFFF, 0x30: 0xFFFFFFFF}),
    '6E7F48': (0x20, 0x0055D194, 0x0039F260, 0x0039F548, {'anim': (0x1C, 'p')}, {}),
    '6EA700': (0x20, 0x00560390, 0x003C01BC, 0x003C0228, {'side': (0x1C, 'b')}, {}),
    '6E6C78': (0x2C, 0x0055B498, 0x0038AF80, 0x0038AFEC,
               {'side': (0x1C, 'b'), 'size': (0x20, 'f'), 'speed': (0x24, 'f'), 'frames': (0x28, 'u')},
               {0x20: 0x3F800000}),
}
for _v, _c in CLASSES.items():
    H.add_type('Slot' + _v, _c[0], dict(BASE_FIELDS, **_c[4]))


def _create_arg(w, regs):
    a = regs[0]
    word = lambda o: struct.unpack('<I', w.o.read(a + o, 4))[0]
    text = lambda o: w.cstr(word(o)) if word(o) else '0'
    byte = lambda o: '%X' % w.o.read(a + o, 1)[0]
    return ([text(4), text(0xC), w.name_of(word(0x10)), '%X' % word(0x14), '%X' % word(0x18), byte(0x1C), byte(0x1D)] +
            ['%X' % word(o) for o in range(0x20, 0x38, 4)] + [byte(0x38), byte(0x39)])


def _fill_create_arg(w, regs):
    w.o.write(regs[0], bytes(0x40))
    w.o.write(regs[0] + 0x18, struct.pack('<I', 0x10))   # so the slots' or with 1 shows


def _rate_fill(w, regs):
    w.o.write(regs[0], bytes(0x5C))
    w.o.write(regs[0] + 0x54, struct.pack('<I', 0xDEAD))   # so a slot's clearing it shows


def _rate_args(w, regs):
    r = regs[1]
    word = lambda o: struct.unpack('<I', w.o.read(r + o, 4))[0]
    return ([w.name_of(regs[0]), 'L', '%X' % word(0), '%X' % word(4), w.name_of(word(8))] +
            ['%X' % word(o) for o in range(0xC, 0x24, 4)] + ['%X' % word(0x54), '%X' % w.o.read(r + 0x58, 1)[0]])


def _disposer_fill(w, regs):
    w.o.write(regs[0] + 4, struct.pack('<3I', regs[1], 0, 0))   # no heap manager: the heap given, in no list


def _rate2_args(w, regs):
    return [w.name_of(regs[0]), 'L', '%X' % struct.unpack('<I', w.o.read(regs[1] + 0x54, 4))[0]]


def _update_fill(w, regs):
    # The set's update calls its emitter callback, which moves the lamp's emitter: the case's `move` positions stand
    # in for it, one an update while the set has a callback.
    cb = struct.unpack('<I', w.o.read(regs[0] + 0x16C, 4))[0]
    if cb and w.moves:
        owner = struct.unpack('<I', w.o.read(cb + 4, 4))[0]
        w.o.write(owner + 0x3C, struct.pack('<3f', *w.moves.pop(0)))


STUBS = {
    0x002C2C9C: H.Stub('initCreateArg', '-i', fill=_fill_create_arg),
    0x002C2D00: H.Stub('createEmitterSet', _create_arg),
    0x00584CA8: H.Stub('emitterWord', 'pii'),
    0x004CF5DC: H.Stub('setEmitterValue', 'piip'),
    0x004CF478: H.Stub('fadeEmitterSet', 'pii'),
    0x004CEAF0: H.Stub('updateEmitterSet', 'p', fill=_update_fill),
    0x00564A78: H.Stub('emitterIndex', 'ps'),
    0x00584C14: H.Stub('emitterByName', 'ps'),
    0x0053ED3C: H.Stub('jointMatrix90', 'p'),
    0x0053ED74: H.Stub('jointMatrix94', 'p'),
    0x0053ECF8: H.Stub('jointMatrix80', 'p'),
    0x0053ECB4: H.Stub('jointMatrix88', 'p'),
    0x0053ED14: H.Stub('jointMatrix9C', 'p'),
    0x0053ED58: H.Stub('jointMatrixA0', 'p'),
    0x00169608: H.Stub('bindAnim2', 'pisi'),
    0x004CEA18: H.Stub('setSetFlags', 'pii'),
    0x001692F8: H.Stub('setAnimRate2', _rate2_args),
    0x00566750: H.Stub('call566750', 'pp'),
    0x00537B48: H.Stub('stateLevel', 'p'),
    0x0019B04C: H.Stub('actorProfile', 'i'),
    0x0010BAB4: H.Stub('allocate', 'i'),
    0x0016A2FC: H.Stub('makeModelAnim', 'pisi'),
    0x0016A2A4: H.Stub('bindAnimRes', 'pii'),
    0x004CF864: H.Stub('call4CF864', 'pii'),
    0x0010BA78: H.Stub('heapNew', 'i'),
    0x0010CEE0: H.Stub('heapNewIn', 'ipi'),
    0x0010DA7C: H.Stub('disposer', 'ppi', fill=_disposer_fill, default='r0'),
    0x00111A64: H.Stub('randomU32', 'p'),
    0x00169688: H.Stub('bindAnim', 'pisi'),
    0x0016A02C: H.Stub('setAnimRange', 'piip'),
    0x002C11E8: H.Stub('makeAnimRate', 'liii', fill=_rate_fill, default='r0'),
    0x0016898C: H.Stub('setAnimRate', _rate_args),
    0x00169A80: H.Stub('stepAnim', 'p'),
    0x00168E9C: H.Stub('applyAnim', 'ppi'),
    0x00100174: H.Stub('guard', '', default=1, silent=True),   # __cxa_guard_acquire: the type objects made each time
}


def type_object(check):
    """A class's type object: the word after the guard its type check loads first (ldr r0, [pc, #imm])."""
    o = arm_original.original()
    ins = o.read_u32(check)
    return o.read_u32(check + 8 + (ins & 0xFFF)) + 4


class SlotWorld(H.ArmWorld):
    moves = None

    def c_move(self, x, y, z):
        if self.moves is None:
            self.moves = []
        self.moves.append((float(x), float(y), float(z)))

    def c_block(self, name, t, n='1'):
        super().c_block(name, t, n)
        if not getattr(self, '_empty', False):
            # sead's cEmptyString (0x00725974) as its static initializer 0x005CB7A0 leaves it: its own empty text
            self.o.write(0x00725974, struct.pack('<II', 0x006F5988, 0x005CB814))
            self._empty = True
        if name == 'Input':
            self.o.write(0x007124F0, struct.pack('<I', self.blocks[name][0]))
        if name == 'EffectTable':
            mgr = self.o.alloc(0x20, 8)
            self.o.write(mgr, bytes(0x20))
            self.o.write(mgr + 0x10, struct.pack('<I', self.blocks[name][0]))
            self.o.write(0x00711010, struct.pack('<I', mgr))

    def c_slot(self, name, cls, owner, side='0'):
        self.c_block(name, 'Slot' + cls)
        a = self.blocks[name][0]
        self.o.call(0x002D43C8, [a, self.addr(owner)])
        self.o.write(a, struct.pack('<I', int(cls, 16)))
        for off, v in CLASSES[cls][5].items():
            self.o.write(a + off, struct.pack('<I', a if v == 'self' else v))
        if cls in ('6EA700', '6E6C78'):
            self.o.write(a + 0x1C, bytes([int(side, 16)]))

    def c_call(self, name, method, *args):
        a = self.blocks[name][0]
        cls = self.blocks[name][1][4:]
        size, check, create, update, _, _ = CLASSES[cls]
        if method == 'isType':
            other = CLASSES['6E6CF0' if cls == '6E7FE8' else '6E7FE8'][1]
            t = {'own': type_object(check), 'root': ROOT_TYPE, 'other': type_object(other)}.get(args[0], 0)
            self.out.append('R %X' % (self.o.call(check, [a, t])[0] & 0xFF))
            return
        if method == 'callback':
            self.out.append('R %X' % self.o.call(0x003B5790, [a + 0x1C, 0, int(args[0], 16)])[0])
            return
        fn = {'create': create, 'update': update, 'clear': 0x002D4390, 'setValue': 0x002D429C,
              'restoreWord': 0x002D433C}[method]
        self.o.call(fn, [a] + [self.addr(x) for x in args])


_exe = []


def exe():
    if not _exe:
        out = native.build_dir()
        out.mkdir(parents=True, exist_ok=True)
        path = out / ('link_cli.exe' if sys.platform == 'win32' else 'link_cli')
        cmd = [native.compiler(), native.std_flag(), '-O1', '-Wall', '-fwrapv', '-ffp-contract=off', '-fno-fast-math',
               '-I' + str(ROOT), '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('link_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def run_case(c, label, text, world=None):
    lines = [l.strip() for l in text.strip().splitlines()]
    w = (world or SlotWorld)(STUBS)
    try:
        theirs = w.run(lines)
    finally:
        w.close()
    r = subprocess.run([str(exe()), str(arm_original.code_bin_path())], input='\n'.join(lines) + '\n',
                       capture_output=True, text=True, timeout=60)
    c.check(r.returncode == 0, '%s: ours stopped (exit %d): %s' % (label, r.returncode, r.stderr[-300:]))
    ours = r.stdout.splitlines()
    c.check(len(theirs) > 0, '%s: the original printed nothing' % label)
    for i, a, b in H.compare(ours, theirs):
        c.check(False, '%s line %d: ours %s, the original %s' % (label, i, a, b))
    c.total += len(theirs)


# What every case starts from: the effect table, the Player and its parts, four sets with three emitters each, the
# words 0x00584CA8 answers, two joint matrices.
WORLD = '''
block EffectTable EffectTable
''' + '\n'.join('set EffectTable m%X %X' % (o, 0x100 + o) for o in range(0x1C, 0x58, 4)) + '''
set EffectTable m408 4408
set EffectTable m424 4424
block State PlayerState
block Player Player
block Model Model
set Player model @Model
block P614 Player614
set Player m614 @P614
set P614 m9C 3FC00000
set Player m3D4 f:2.25
set Player m3E8 1234567
block Data EmitterSetData
set Data emitters 3
block Sets EmitterSet 4
set Sets.0 data @Data
set Sets.1 data @Data
set Sets.2 data @Data
set Sets.3 data @Data
set Sets.0 flags 5
set Sets.1 flags 80000000
block W Word 3
set W.0 w 11
set W.1 w 22
set W.2 w 33
block J Mtx34 2
set J.0 m 1,2,3,4,5,6,7,8,9,10,11,12
set J.1 m -1.5,0.25,3,-4,5.5,6,7,8,-9,10,11,12.75
ret emitterWord @W.0 @W.1 @W.2
ret jointMatrix90 @J.0
ret jointMatrix94 @J.1
'''

# The base's own calls after a create and an update: every emitter given a value and a kept word, the type checks,
# the set let go.
TAIL = '''
call S setValue 7 @W.2
call S restoreWord 1
call S restoreWord 2
call S isType own
call S isType root
call S isType other
call S isType 0
dump
call S clear
dump
'''


def joint_case(cls):
    return WORLD + '''
slot S %s @State
dump
ret createEmitterSet @Sets.1
call S create
call S update @Player
''' % cls + TAIL


@test('link_slots_joint', sources=SRC)
def joint_slots(c):
    """The five that put one set on a joint (0x006E88C4, 0x006E8914, 0x006E7FC0, 0x006E495C, 0x006E7F98)."""
    for cls in ['6E88C4', '6E8914', '6E7FC0', '6E495C', '6E7F98']:
        run_case(c, cls, joint_case(cls))


@test('link_slots_levels', sources=SRC)
def level_slot(c):
    """0x006E6CF0's four sets, one for each level 0x00537B48 answers: the others faded, none placed at level 4."""
    head = WORLD + '''
slot S 6E6CF0 @State
ret createEmitterSet @Sets.0 @Sets.1 @Sets.2 @Sets.3
'''
    run_case(c, 'level 2, then 1', head + '''
ret stateLevel 2
call S create
ret stateLevel 1 1 1 1 1 1
call S update @Player
''' + TAIL)
    run_case(c, 'level 4, then 4', head + '''
ret stateLevel 4
call S create
ret stateLevel 4 4 4 4 4
call S update @Player
dump
''')
    run_case(c, 'levels change between asks', head + '''
ret stateLevel 3
call S create
ret stateLevel 0 0 3 3 2 0
call S update @Player
dump
''')


@test('link_slots_arrow', sources=SRC)
def arrow_slot(c):
    """0x006E6CA0: the arrow on the bow slot's "Arrow_pos" emitter, raised by the Player's +0x3D4 and a half and turned
    by its angle (0x004D8AEC)."""
    head = WORLD + '''
block Res EmitterSetRes
set Res matrices @J
set Sets.3 res @Res
slot Bow 6E495C @State
set Bow set @Sets.3
slot S 6E6CA0 @State
set S bow @Bow
dump
ret createEmitterSet @Sets.0
'''
    for angle in ['0', '1234567', '40000000', 'C0FFEE00', 'FFFFFFFF']:
        for emitter in ['0', '1']:
            run_case(c, 'angle %s emitter %s' % (angle, emitter), head + '''
set Player m3E8 %s
ret emitterIndex %s
call S create
call S update @Player
''' % (angle, emitter) + TAIL)


ANIM = '''
block Mem Raw
block Anim ModelAnim
block Frames AnimFrame 3
set Anim frames 2
set Anim frame @Frames
set Frames.0 m08 f:7
set Frames.0 m0C f:8
set Frames.0 m14 f:9.5
set Frames.0 m18 77
set Frames.1 m14 f:-3
set Frames.1 m10 f:4
set Frames.2 m08 f:5
'''


@test('link_slots_anim', sources=SRC)
def anim_slots(c):
    """0x006E893C and 0x006E9904: a model animation made and bound, stepped and applied while the set is alive and
    the slot not stopped; the boomerang's frames put back to their start."""
    for cls in ['6E893C', '6E9904']:
        head = WORLD + ANIM + '''
slot S %s @State
ret createEmitterSet @Sets.2
''' % cls
        for alive, stop in [('1', '0'), ('0', '0'), ('1', '1')]:
            run_case(c, '%s alive %s stop %s' % (cls, alive, stop), head + '''
ret allocate @Mem
ret makeModelAnim @Anim
call S create
set Sets.2 alive %s
set S m18 %s
call S update @Player
''' % (alive, stop) + TAIL)
        if cls == '6E9904':
            for frames in ['0', '3', 'FFFFFFFF']:
                run_case(c, '%s %s frames' % (cls, frames), head + '''
set Anim frames %s
ret allocate @Mem
ret makeModelAnim @Anim
call S create
dump
''' % frames)
        else:
            run_case(c, '%s no heap' % cls, head + '''
call S create
call S update @Player
dump
''')


@test('link_slots_hook', sources=SRC)
def hook_slot(c):
    """0x006E8F7C: the hookshot's set and its "hook" emitter."""
    run_case(c, 'hook', WORLD + '''
slot S 6E8F7C @State
dump
ret createEmitterSet @Sets.3
ret emitterByName 2
call S create
call S update @Player
''' + TAIL)


@test('link_slots_two_sets', sources=SRC)
def two_sets_slot(c):
    """0x006E7FE8: two sets, the owner's +0x2C picking which (2 to 5, else the first), the others faded when there,
    and the +0x614 object's +0x9C given three times."""
    for kind in ['2', '3', '4', '5', '1', '7', 'FFFFFFFF', '80000001']:
        # the fourth set only when it is picked: the others' fades skip it
        run_case(c, 'kind %s' % kind, WORLD + '''
slot S 6E7FE8 @State
ret createEmitterSet @Sets.0 @Sets.1
call S create
set S s2 @Sets.2
%s
set State m2C %s
call S update @Player
''' % ('set S s3 @Sets.3' if kind == '5' else '', kind) + TAIL)


# What the slots from +0x65C on also read: the rest of the effect table, the other joints.
MORE = '\n'.join('set EffectTable m%X %X' % (o, 0x100 + o) for o in range(0x58, 0x90, 4)) + '''
set EffectTable m428 4428
ret jointMatrix90 %s
ret jointMatrix80 %s
ret jointMatrix88 @J.1
ret jointMatrix9C @J.0
ret jointMatrixA0 @J.1
''' % (' '.join(['@J.0'] * 80), ' '.join(['@J.1'] * 20))   # after WORLD's one: enough for the cases that update many times


@test('link_slots_joint2', sources=SRC)
def joint_slots2(c):
    """The eight from +0x660 on that put one set on a joint (0x006E992C, 0x006E58B8, 0x006EA6D8, 0x006E9DD4,
    0x006EAA68, 0x006E88EC, 0x006E6CC8, 0x006E7F70): two of them also set bit 19 of the new set's flags."""
    for cls in ['6E992C', '6E58B8', '6EA6D8', '6E9DD4', '6EAA68', '6E88EC', '6E6CC8', '6E7F70']:
        run_case(c, cls, WORLD + MORE + joint_case(cls)[len(WORLD):])


@test('link_slots_pair', sources=SRC)
def pair_slot(c):
    """0x006EA700, made twice: the byte +0x1C picks the effect (+0x74 or +0x78) and the joint (0x0053ED58 or
    0x0053ED14)."""
    for side in ['0', '1', '80']:
        run_case(c, 'side %s' % side, WORLD + MORE + '''
slot S 6EA700 @State %s
dump
ret createEmitterSet @Sets.1
call S create
call S update @Player
''' % side + TAIL)


@test('link_slots_fade', sources=SRC)
def fade_slot(c):
    """0x006E6C78, made twice: while its set is alive the size springs toward 0.8, 0.56 from the 20th frame and 0 from
    the 50th, held at 0.01 or more by its bits (a negative size gives 0.01 too); else it starts again at 0.8."""
    for side in ['0', '1']:
        head = WORLD + MORE + '''
slot S 6E6C78 @State %s
dump
ret createEmitterSet @Sets.2
call S create
''' % side
        # 70 frames alive (through both changes of target and down to the floor), then one not alive
        run_case(c, 'side %s fades' % side, head + 'set Sets.2 alive 1\n' +
                 'call S update @Player\ndump\n' * 70 + 'set Sets.2 alive 0\ncall S update @Player\n' + TAIL)
    head = WORLD + MORE + '''
slot S 6E6C78 @State 1
ret createEmitterSet @Sets.2
call S create
set Sets.2 alive 1
'''
    for label, size, speed, frames in [('negative', '-0.5', '0', '3'), ('just under the floor', '0.00999', '0', '60'),
                                       ('the floor', '0.01', '0', '60'), ('frames wrap', '0.5', '0.25', '7FFFFFFF'),
                                       ('19 to 20', '0.8', '0', '13'), ('49 to 50', '0.5', '0', '31'),
                                       ('nan', 'nan', '0', '0'), ('-0', '-0', '0', '60')]:
        run_case(c, label, head + '''
set S size f:%s
set S speed f:%s
set S frames %s
call S update @Player
call S update @Player
dump
''' % (size, speed, frames))


BOTTLE = '''
block Prof Profile
set Prof m1EC 51EC
ret actorProfile @Prof
'''


@test('link_slots_bottle', sources=SRC)
def bottle_slot(c):
    """0x006E7F48: the "Bottle" animation bound to the Player's profile's resource, its first frame put back to the
    start and stepped once; stepped and applied while the set is alive, whatever the stop byte."""
    head = WORLD + MORE + ANIM + BOTTLE + '''
slot S 6E7F48 @State
ret createEmitterSet @Sets.2
ret allocate @Mem
ret makeModelAnim @Anim
'''
    for m08 in ['7', '0', '-0', 'nan']:
        run_case(c, 'frame %s' % m08, head + '''
set Frames.0 m08 f:%s
call S create
dump
''' % m08)
    for alive, stop in [('1', '0'), ('0', '0'), ('1', '1')]:
        run_case(c, 'alive %s stop %s' % (alive, stop), head + '''
call S create
set Sets.2 alive %s
set S m18 %s
call S update @Player
''' % (alive, stop) + TAIL)


LAMP = ANIM + '''
block Entries EmitterEntry 4
set Entries.1 flags 3
set Entries.2 flags 100
block Mats Mtx34 4
set Mats.0 m 1,0,0,1,0,1,0,2,0,0,1,3
set Mats.1 m 0.5,0.25,-0.75,4,0.125,1,0,5.5,0.8,0,0.6,-6
set Mats.2 m 0,0,1,-1,0,1,0,2.5,-1,0,0,7
block Res EmitterSetRes
set Res entries @Entries
set Res matrices @Mats
block P50 Part50
set P50 m08 @W.2
set Sets.0 res @Res
set Sets.0 m50 @P50
slot S 6E9954 @State
dump
ret createEmitterSet @Sets.0
ret allocate @Mem
ret makeModelAnim @Anim
'''


@test('link_slots_lamp', sources=SRC)
def lamp_slot(c):
    """0x006E9954, the lamp's: its "Rot_jnt" emitter marked and given the slot's callback; each update the angle
    chases the way the emitter moved (0x00324610), seen from Link's facing (0x004D7F70), lifted by 0.2, its up part
    five times as strong when the +0x614 object's +0x42 is 1 and Link's speed changed by 0.01 at most."""
    head = WORLD + MORE + LAMP
    run_case(c, 'create', head + '''
ret emitterIndex 1 2
call S create
''' + TAIL)
    # where the emitter goes, frame by frame: each octant of (y + 0.2, z), the (0, 0) case, and still
    path = ['0 0 0', '0 1 3', '0 3 1', '0 -1 3', '0 -3 1', '0 1 -3', '0 3 -1', '0 -3 -1', '0 -1 -3',
            '0 -0.2 0', '0 -0.2 0', '2 0.5 -0.25', '1e-30 -0.2 1e-30', '0 0 0']
    # the Player's +0x3DC alternates between two lengths (its z held at 0.5): within 0.01 of each other or not
    for m42, speeds in [('0', None), ('1', ('1', '1')), ('1', ('1', '1.5')), ('1', ('1', '1.005')),
                        ('1', ('1', '0.995')), ('1', ('1', '1.015')), ('1', ('1', '0.985')), ('2', ('1', '1'))]:
        case = head + '''
ret emitterIndex 2 2
call S create
set Sets.0 alive 1
set P614 m42 %s
set Player m3E4 f:0.5
''' % m42
        for k, p in enumerate(path):
            case += 'move %s\n' % p
            if speeds:
                case += 'set Player m3DC f:%s\n' % speeds[k % 2]
            case += 'set Player m3E8 %X\ncall S update @Player\ndump\n' % ((0x13579BDF * k) & 0xFFFFFFFF)
        run_case(c, 'm42 %s speeds %s' % (m42, speeds), case)
    for label, setup in [('not alive', 'set Sets.0 alive 0'), ('stopped', 'set S m18 1'),
                         ('joint 0x94', 'set S joint94 1'), ('alive goes', 'move 1 2 3\nset Sets.0 alive 1'),
                         # the gap from the angle to the target wraps past 2^31
                         ('gap wraps', 'set S angle 7FFF0000\nset S angleSpeed 0\nmove 0 -1 -0.0001')]:
        run_case(c, label, head + '''
ret emitterIndex 0 0
call S create
set S angle 12345678
set S angleSpeed FEDCBA98
set Sets.0 alive 1
call S update @Player
%s
call S update @Player
dump
''' % setup)
    run_case(c, 'a nan', head + '''
ret emitterIndex 0 0
call S create
set Sets.0 alive 1
move nan 1 2
call S update @Player
move 0 nan 2
call S update @Player
move 0 1 nan
call S update @Player
dump
''')


@test('link_slots_lamp_callback', sources=SRC)
def lamp_callback(c):
    """0x003B5790: for the slot's emitter only, its matrix turned round y by the slot's angle (0x00491E80, 0x001157FC)
    and where it lands kept at the slot's +0x3C."""
    head = WORLD + MORE + LAMP + '''
ret emitterIndex 1 1
call S create
'''
    for angle in ['0', '40000000', '12345678', 'C0FFEE00', 'FFFFFFFF']:
        run_case(c, 'angle %s' % angle, head + '''
set S angle %s
call S callback 1
dump
call S callback 2
call S callback 0
dump
''' % angle)
