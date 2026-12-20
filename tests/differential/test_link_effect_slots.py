"""Link's effect slots (src/game/player/effect_slots, docs/link.md): the base and the eleven slots at Player +0x630 to
+0x658, each run as the original and as ours through the Link harness (tests/link/link_harness.py), every call out
of a slot a tag, every field compared.

The slots' own commands:

    slot NAME CLASS @OWNER     a slot of the class with vtable CLASS (hex, no 0x) for OWNER (a PlayerState: the
                               Player's object at +0x40C), made as the Player constructor makes it: the base
                               constructor (0x002D43C8), the vtable, and the class's own starting values
    call NAME METHOD ARGS...   create; update @PLAYER; clear; setValue A @B; restoreWord K; isType own|root|other|0
                               (other: the +0x658 slot's type, or the first slot's for that slot itself)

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
         'src/game/common/not_ported.cpp']
SRC = BUILT + ['tests/link/link_world.h', 'src/game/player/effect_slots.h', 'src/game/engine/mtx_math.h',
               'tests/link/link_harness.py', 'tests/native/quiet_faults.h']

H.add_type('EmitterSet', 0x170, {'data': (0x20, 'p'), 'res': (0x24, 'p'), 'alive': (0x30, 'b'), 'm74': (0x74, 'u'),
                                 'm78': (0x78, 'u'), 'm7C': (0x7C, 'u'), 'mtx': (0x80, 'm'), 'flags': (0x164, 'u')})
H.add_type('EmitterSetData', 0x8, {'emitters': (4, 'u')})
H.add_type('EmitterSetRes', 0x18, {'matrices': (0x14, 'p')})
H.add_type('EffectTable', 0x430, dict([('m%X' % o, (o, 'u')) for o in range(0x1C, 0x58, 4)] +
                                      [('m408', (0x408, 'u')), ('m424', (0x424, 'u'))]))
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
    '6E8F7C': (0x20, 0x0055F040, 0x003AE590, 0x003AE634, {'hook': (0x1C, 'p')}, {0x1C: 0xFFFFFFFF}),
    '6E9904': (0x20, 0x0055F6D8, 0x003B54E0, 0x003B5688, {'anim': (0x1C, 'p')}, {}),
    '6E7FE8': (0x2C, 0x0055D464, 0x0039FB0C, 0x0039FB94, FOUR, {}),
}
for _v, _c in CLASSES.items():
    H.add_type('Slot' + _v, _c[0], dict(BASE_FIELDS, **_c[4]))


def _create_arg(w, regs):
    a = regs[0]
    m0c = struct.unpack('<I', w.o.read(a + 0xC, 4))[0]
    return [w.cstr(m0c) if m0c else '0', '%X' % struct.unpack('<I', w.o.read(a + 0x18, 4))[0],
            '%X' % w.o.read(a + 0x1C, 1)[0]]


def _fill_create_arg(w, regs):
    w.o.write(regs[0], bytes(0x40))
    w.o.write(regs[0] + 0x18, struct.pack('<I', 0x10))   # so the slots' or with 1 shows


STUBS = {
    0x002C2C9C: H.Stub('initCreateArg', '-i', fill=_fill_create_arg),
    0x002C2D00: H.Stub('createEmitterSet', _create_arg),
    0x00584CA8: H.Stub('emitterWord', 'pii'),
    0x004CF5DC: H.Stub('setEmitterValue', 'piip'),
    0x004CF478: H.Stub('fadeEmitterSet', 'pii'),
    0x004CEAF0: H.Stub('updateEmitterSet', 'p'),
    0x00564A78: H.Stub('emitterIndex', 'ps'),
    0x00584C14: H.Stub('emitterByName', 'ps'),
    0x0053ED3C: H.Stub('jointMatrix90', 'p'),
    0x0053ED74: H.Stub('jointMatrix94', 'p'),
    0x00537B48: H.Stub('stateLevel', 'p'),
    0x0019B04C: H.Stub('actorProfile', 'i'),
    0x0010BAB4: H.Stub('allocate', 'i'),
    0x0016A2FC: H.Stub('makeModelAnim', 'pi-i'),
    0x00169688: H.Stub('bindAnim', 'pisi'),
    0x0016A02C: H.Stub('setAnimRange', 'piii'),
    0x002C11E8: H.Stub('makeAnimRate', 'liii', default='r0'),
    0x0016898C: H.Stub('setAnimRate', 'pl'),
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
    def c_block(self, name, t, n='1'):
        super().c_block(name, t, n)
        if name == 'EffectTable':
            mgr = self.o.alloc(0x20, 8)
            self.o.write(mgr, bytes(0x20))
            self.o.write(mgr + 0x10, struct.pack('<I', self.blocks[name][0]))
            self.o.write(0x00711010, struct.pack('<I', mgr))

    def c_slot(self, name, cls, owner):
        self.c_block(name, 'Slot' + cls)
        a = self.blocks[name][0]
        self.o.call(0x002D43C8, [a, self.addr(owner)])
        self.o.write(a, struct.pack('<I', int(cls, 16)))
        for off, v in CLASSES[cls][5].items():
            self.o.write(a + off, struct.pack('<I', v))

    def c_call(self, name, method, *args):
        a = self.blocks[name][0]
        cls = self.blocks[name][1][4:]
        size, check, create, update, _, _ = CLASSES[cls]
        if method == 'isType':
            other = CLASSES['6E6CF0' if cls == '6E7FE8' else '6E7FE8'][1]
            t = {'own': type_object(check), 'root': ROOT_TYPE, 'other': type_object(other)}.get(args[0], 0)
            self.out.append('R %X' % (self.o.call(check, [a, t])[0] & 0xFF))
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
        cmd = [native.compiler(), '-std=c++17', '-O1', '-Wall', '-fwrapv', '-ffp-contract=off', '-fno-fast-math',
               '-I' + str(ROOT), '-I' + str(ROOT / 'src')] + [str(ROOT / s) for s in BUILT] + ['-o', str(path)]
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode:
            raise RuntimeError('link_cli did not build:\n' + r.stderr[-2000:])
        _exe.append(path)
    return _exe[0]


def run_case(c, label, text):
    lines = [l.strip() for l in text.strip().splitlines()]
    w = SlotWorld(STUBS)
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
ret emitterByName @W.1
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
