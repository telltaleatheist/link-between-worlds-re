"""The world made and ended (src/game/common/world_start.cpp) on the original's side of startup_run.py, after main;
tests/objects/world_ops.cpp runs ours. Everything is made in course_read.py's 'jheap', its free bytes cleared, so every byte
of an object is compared (what the original leaves unset reads 0). Numbers are hex, floats their bits.

  'womake x [c]'         x one of MADE: its createInstance twice with that heap, or (c) with none and that heap current; its
                         address and its disposer's; then the object whole. The rest of the collision's constructor is answered
  'wostart n'            0x004EEFA0 and 0x004EE6C8 with the render task as the scene, its slot +0x6C the test's: the first n (STOPS)
                         of what is not ported answered, the next one stopped at. What was called, in order; then everything made
  'wowhole'              everything made, where a scene of its own has made it (startup_title.py)
  'woleave n'            0x004EFCA0, answered so far, the race's object 0x11 all over; the light's +0xFA7 and that object after
  'wodel'                the heap destroyed; the pointers left
  'wodrop x [o]'         x's disposer's destructor, with (o) another said to be the one that counts; the pointers left
  'wogone x'             a pointer (GONE) null
  'woengine n'           the engine's +0x25
  'wofactory'            0x006881E4 with that heap: the task made
  'wolisten [x]'         0x004CD7C8 with the world's listener, or (x) with no object to tell it
  'worace k lo hi n b h s o e'   the race made said to be the kind k, +0x2C0 hi:lo, +0x2C8 n, +0x2B4 b; h what may hold it up: none,
                         bare, 0, or 1 or 2 with one of its two bytes set; s, o and e what its step and its over answer, and whether
                         its end is answered: - not (it stops)
  'worstep [x]'          0x001725D0 on it, or (x) on none
  'womark l|c|n'         the listener said to be out, though it is in a list (l); said to be in (c); its list forgotten (n)
  'wowalk k n', 'wowalk none'   0x004EE86C
  'wosquares [0]'        the areas on the field's squares; with 0 first forgotten
  'wowait add e w|step|again k|lose k'   the object at 0x00706CC8: one more with these counts; 0x00260E30; its k-th put among those
                         that end once more; its k-th taken out alone
  'wopitch none|bare|a'  0x004CD45C with no camera, a camera with no view, or a view of this pitch
  'wotarget new|drop k', 'wotarget put k l', 'wotarget put50 k'   what a collision asks: made (0x004EE484), destroyed (0x004EE540), put
                         in the list l of the object made (0x004A9948), or by its other node in that object's last list
  'woarch mask first n i*n'     the layouts' archives of these bits there, and a ring of these from `first` on; 'woarch none': no object
  'wodroparch i'         0x00503970. The archives and the ring after; the word it writes past the entries is not compared
  'woicon 0|1'           0x0012E7BC with an icon or none
  'wowords none|pool|words|w*'   0x004C90A4 with no object, none of its pool, none of its words, or these; the words after
  'woword i w*'          0x004A26B0 on these
"""
import struct

import arm_original
import world_step

MADE = {'world': (0x004EEFA0, 0x004EF258, 0x00709DF8, 0x200, 0), 'mgr': (0x004A90B8, 0x004A99AC, 0x00709D28, 0xBFA8, 0),
        'events': (0x004CD6EC, 0x004CD8BC, 0x0070B728, 0xCC, 0), 'map': (0x004AC7EC, 0x004ACDC0, 0x0070C8E0, 0x7AC0, 0),
        'waits': (0x00260D10, 0x00260DFC, 0x00706CC8, 0x5B0, 0), 'pitch': (0x004CD000, 0x004CD40C, 0x0070ADB0, 0x24, 0x10),
        'camera': (0x00328114, 0x00328178, 0x00708A50, 0x5B0, 0), 'race': (0x00171E8C, 0x0017234C, 0x0070D858, 0x2F8, 0)}
OPS = ('womake', 'wostart', 'wowhole', 'woleave', 'wodel', 'wodrop', 'wogone', 'woengine', 'wofactory', 'wolisten', 'womark', 'wowalk', 'wosquares', 'wowait', 'wopitch',
       'worace', 'worstep', 'wotarget', 'woarch', 'wodroparch', 'woicon', 'wowords', 'woword') + world_step.OPS   # world_step.py
# What is not ported, in the order it is reached; the last two are answered whenever the first are
STOPS = (0x004C6668, 0x004AB3EC, 0x005183CC, 0x005182D0, 0x0051AA64, 0x005191F4,
         0x0014B0D0, 0x0014B0C0, 0x00518488)
LIGHTS = 0x00271494   # the lights' set-up, run on the lights in test_place_light.py; answered while the others are
LINK = (0x005182D0, 0x00518488, 0x0051AA64, 0x005191F4)   # Link made and let go and the windows' owner, ported: answered while the others are
PORTED = 0x005183CC, 0x004AB3EC   # Link's models (link_models_read.py) and the collision's loader (collision_read.py): answered while the others are
DROP_LOADER, EXIT_COURSE = 0x004A99E0, 0x0014B08C
COURSE = (0x0014B0D0, 0x0014B0C0, EXIT_COURSE)
AT = arm_original.HEAP + 0x3C0000   # apart from the other modules' areas
VTABLE, CODE, LINKS, PLAY_UI, LIGHT, RACE, CAMERA, VIEW, ROOM, WORDS, POOL, SET, OBJ70A, LAYOUTS, UI = (
    AT + a for a in (0, 0x100, 0x200, 0x300, 0x1000, 0x2000, 0x3000, 0x3100, 0x3400, 0x3500, 0x3600, 0x3700, 0x3800, 0x4000, 0x5000))
TARGETS = AT + 0x8000   # 0x80 bytes each
MAKE_WORLD, START, LEAVE, LISTEN, WALK, STEP, PITCH = 0x004EEFA0, 0x004EE6C8, 0x004EFCA0, 0x004CD7C8, 0x004EE86C, 0x00260E30, 0x004CD45C
MAKE_TARGET, DROP_TARGET, PUT_TARGET, PUSH, DROP_ARCHIVE, DROP_ICON = 0x004EE484, 0x004EE540, 0x004A9948, 0x0010F1DC, 0x00503970, 0x0012E7BC
CLEAR_WORDS, LEAVE_WORDS, CREATE_COURSE = 0x004A26B0, 0x004C90A4, 0x006881E4
FRAMEWORK = 0x00714FA8
MAKE_TASK_HEAPS = 0x0049D4C4   # its frame's array at sp + 0x18, before it is filled
ENGINE, SAVE, LINKS_PTR, PLAY_UI_PTR, LIGHT_PTR, RACE_PTR, CAMERA_PTR, LAYOUTS_PTR, UI_PTR, OBJ70A_PTR, SHADOWS = (
    0x00712468, 0x00711DE8, 0x00711010, 0x007142C8, 0x0070BB18, 0x0070D858, 0x00708998, 0x0070B898, 0x0070B800, 0x0070A500, 0x0070BB68)
GONE = {'engine': ENGINE, 'save': SAVE, 'root': 0x00712538, 'busy': 0x00712588, 'light': LIGHT_PTR, 'race': RACE_PTR, 'layouts': LAYOUTS_PTR,
        'input': 0x007124F0}
SQUARES, AREAS, AREAS_PTR, AREA = 0x00766C10, 0x0070C4C8, 0x0070C4B4, 0x18
ACTORS_PTR = 0x00706E20
BX_LR = 0xE12FFF1E
KIND, ROW = 0x16C, 0x20
STEP_RACE, HOLDS = 0x001725D0, AT + 0x3C00
# Each race's step, over and end (world_objects.cpp's tables)
RACES = ((0x00171E4C, 0x00172218, 0x001720C0, 0x00171C14, 0x00172220, 0x00171E54),
         (0x00171670, 0x00171D88, 0x00171B2C, 0x00172704, 0x00171D90, 0x0017173C),
         (0x00171C1C, 0x001720D0, 0x00171F08, 0x001718C8, 0x001721F4, 0x00171D64))
BUDGET = 400_000_000


def words(*v):
    return struct.pack('<%dI' % len(v), *(a & 0xFFFFFFFF for a in v))


class WorldOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.left, self.log, self.targets, self.scene = orig, None, [], {}, 0
        self.kinds = False   # the task of the kind of place runs its own slots (world_kind_read.py)
        self.given = LINKS, PLAY_UI
        self.answers = '-', '-', '-'   # what a race's own functions answer
        self.step = world_step.StepOps(self)
        for at in STOPS + (LIGHTS, DROP_LOADER, EXIT_COURSE, CODE):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))
        for at in set(sum(RACES, ())):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._race, None, at, at))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._clear_heaps, None, MAKE_TASK_HEAPS, MAKE_TASK_HEAPS))

    def answer(self, links, play_ui):
        """From now on every one of STOPS is answered, for a scene that makes the world itself, with these for what is made."""
        self.given, self.left, self.log = (links, play_ui), 1 << 30, []

    def _clear_heaps(self, uc, pc, size, user):
        """A new task's heaps past the root heaps' count: the stack's leftovers (docs/fixes.md), cleared, as ours are 0."""
        if self.left is not None:
            self.orig.o.write(uc.reg_read(self.orig.A.UC_ARM_REG_SP) + 0x18, bytes(0x10))

    def _answer(self, uc, pc, size, user):
        """One of the functions that are not ported, answered while there are answers left."""
        o = self.orig
        if self.kinds and pc in COURSE or self.left is None and pc in LINK:
            return None
        if self.left is None or not self.left and pc in STOPS:
            return o._not_ported(uc, pc, size, user) if pc not in (CODE, LIGHTS, DROP_LOADER) + PORTED else None
        if pc in STOPS:
            self.left -= 1
        line = '%x' % (pc if pc != CODE else 0)
        if pc in (0x004C6668, 0x005182D0, 0x005191F4, 0x00518488, 0x005183CC, 0x0051AA64):
            line += ',%x' % o.reg(0)
        if pc in (0x005183CC, 0x005182D0):
            line += ',%x' % o.u32(SHADOWS)
        self.log.append(line)
        if pc == 0x005183CC:
            o.put(LINKS_PTR, self.given[0])
            self._clear_free(o.u32(o.u32(MADE['world'][2]) + 4))   # what reading the actors' profiles left in it
        elif pc == 0x0051AA64:
            o.put(PLAY_UI_PTR, self.given[1])
        if pc == 0x004AB3EC:
            mgr = o.reg(0) - 0xBF50
            o.put(mgr + 0xBF48, 0x104)
            uc.reg_write(o.A.UC_ARM_REG_R4, mgr)
            uc.reg_write(o.A.UC_ARM_REG_PC, 0x004AB48C)
        elif pc == DROP_LOADER:   # the call alone, of a function that is ported
            uc.reg_write(o.A.UC_ARM_REG_PC, pc + 4)
        else:
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _race(self, uc, pc, size, user):
        """One of a race's own functions, none of which is ported."""
        o = self.orig
        which = next(i for i, l in enumerate(RACES) if pc in l)
        if self.answers[which] == '-':
            return o._not_ported(uc, pc, size, user)
        self.log.append('%x' % pc + (',%x' % o.reg(1) if which == 2 else ''))
        if which < 2:
            uc.reg_write(o.A.UC_ARM_REG_R0, int(self.answers[which], 16))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _clear_free(self, heap):
        o = self.orig
        node = o.u32(heap + 0x7C)
        while node != heap + 0x78:
            o.o.write(node + 0x10, bytes(o.u32(node + 8)))
            node = o.u32(node + 4)

    # --- what is compared ---
    def _waits(self, at):
        o = self.orig
        data = bytearray(o.o.read(at, 0x5B0))
        used = set(struct.unpack_from('<%dI' % o.u32(at + 0x10), data, 0x4A4))
        for i in range(0x20):   # past its link a free one keeps what it was
            if at + 0x24 + 0x24 * i not in used:
                data[0x28 + 0x24 * i:0x48 + 0x24 * i] = bytes(0x20)
        for off, count in ((0x4A4, o.u32(at + 0x10)), (0x530, o.u32(at + 0x524))):   # and the pointers past the counts
            data[off + 4 * count:off + 0x80] = bytes(0x80 - 4 * count)
        return bytes(data)

    def _pieces(self, names=tuple(MADE)):
        o = self.orig
        u, read = o.u32, o.o.read
        pieces = []
        for name in names:
            at, size = u(MADE[name][2]), MADE[name][3]
            if not at:
                continue
            data = self._waits(at) if name == 'waits' else bytes(read(at, size))
            if name == 'world':   # its rooms' bytes between the members, as whatever they were copied from had them
                data = bytearray(data)
                for i in (0x18, 0x24, 0x30, 0x3C, 0x48, 0x54, 0xD8):
                    data[i + 1:i + 4], data[i + 0xB] = bytes(3), 0
                data = bytes(data)
            if name == 'map':   # the pointers to the lists of place flags past their count
                n = u(at + 0x76AC)
                data = data[:0x76B8 + 4 * n] + bytes(0x40 - 4 * n) + data[0x76F8:]
            if name == 'mgr':   # its loader, compared in collision_read.py
                data = data[:0xBF50] + bytes(0x58)
            pieces.append((at, data))
            if name == 'camera':
                for i in range(0x40):   # each kind's rows, then their pointers
                    block, most = u(at + 0x38 + 0x14 * i + 0x10), u(at + 0x38 + 0x14 * i + 4)
                    if block:
                        pieces.append((block, bytes(read(block, 0x2C * most))))
            if name == 'map':
                for i in range(0x40):
                    rows, count = u(at + 0x44 + KIND * i + 0xEC), u(at + 0x44 + KIND * i + 0xE8)
                    if rows:
                        pieces.append((rows, bytes(read(rows, ROW * count))))
                    kind = at + 0x44 + KIND * i
                    pieces += o.course.course_pieces(kind, [(u(kind + 0xF8), u(kind + 0x100))] if u(kind + 0xF8) else [])
                if u(at + 0x76A0):
                    pieces.append((u(at + 0x76A0), bytes(read(u(at + 0x76A0), 0x38 * u(at + 0x769C)))))
                for i in range(u(at + 0x76AC)):
                    count, flags = u(u(at + 0x76B8 + 4 * i) + 4), u(u(at + 0x76B8 + 4 * i) + 8)
                    if flags:
                        pieces.append((flags, bytes(read(flags, 0xC * count))))
        for k in sorted(self.targets):
            pieces.append((TARGETS + 0x80 * k, bytes(read(TARGETS + 0x80 * k, 0x64))))
        return pieces

    def _pointers(self, names=tuple(MADE)):
        return ' '.join('%x,%x' % (self.orig.u32(MADE[n][2]), self.orig.u32(MADE[n][2] + 4)) for n in names)

    def _shown(self, answer='-', pieces=None):
        o = self.orig
        o.bl = o.course._whole(self._pieces() if pieces is None else pieces)
        log, self.log = self.log, []
        return '%s;%s' % (answer, ' '.join(log)), [o.course.heap], False

    def _squares(self):
        return ','.join('%x' % (((p - AREAS) // AREA if p else -1) & 0xFF) for p in struct.unpack('<64I', self.orig.o.read(SQUARES, 0x100)))

    def _everything(self):
        """The kind's task, and every piece there is of the world."""
        o = self.orig
        u = o.u32
        course = u(u(MADE['world'][2]) + 0x10)
        data = bytearray(o.o.read(course, 0xC0))
        data[0x65:0x68] = bytes(3)   # past its kind's byte the argument's stack leftovers (0x0049D3D8)
        pieces = self._pieces() + [(course, bytes(data))]
        if u(course + 0xBC):   # the task of the stage, the same
            data = bytearray(o.o.read(u(course + 0xBC), 0xBC))
            data[0x65:0x68] = bytes(3)
            pieces.append((u(course + 0xBC), bytes(data)))
        pieces += o.life.world_pieces(u(ACTORS_PTR), True) + o.cameras.pieces() + o.play_camera.pieces()
        return course, dict(pieces).items()

    def _start(self, answered):
        o = self.orig
        u, put = o.u32, o.put
        tm = u(u(FRAMEWORK) + 0x1C)
        scene = o.render.task
        for name in MADE:
            put(MADE[name][2], 0)
            put(MADE[name][2] + 4, 0)
        for at in (ACTORS_PTR, CAMERA_PTR, 0x00708974, LINKS_PTR, PLAY_UI_PTR):
            put(at, 0)
        o.o.write(VTABLE, o.o.read(u(scene), 0x6C) + words(CODE))
        o.o.write(CODE, words(BX_LR))
        o.life.name_profiles()
        was = u(scene)
        put(scene, VTABLE)
        self.left, self.log = answered, []
        o.course._in_heap(lambda: (o.call(MAKE_WORLD, [0]), o.call(START, [u(MADE['world'][2]), tm, scene], budget=BUDGET)))
        self.left = None
        put(scene, was)
        course, pieces = self._everything()
        answer = '%x,%s' % (u(SHADOWS), self._squares())
        got = self._shown(answer, pieces)
        return got[0], got[1] + [u(course + 0x44)], False

    def op(self, kind, rest):
        if kind in world_step.OPS:
            return self.step.op(kind, rest)
        o = self.orig
        w = rest.split()
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        in_heap = lambda at, *args: o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        nothing = ('-', [], False)
        self.log = []
        if kind == 'womake':
            make, _, at, size, _ = MADE[w[0]]
            put(at, 0)
            put(at + 4, 0x55)   # cleared when there is no room
            self.left = 0x100
            for _ in range(2):   # the second time there is one already
                in_heap(make, 0 if len(w) > 1 else o.course.heap)
            self.left = None
            return self._shown(self._pointers((w[0],)), self._pieces((w[0],)))
        if kind == 'worace':
            r = u(RACE_PTR)
            write(r + 0x70, bytes([x(0)]))
            write(r + 0x2C0, words(x(1), x(2), x(3)))
            put(r + 0x2B4, x(4))
            put(PLAY_UI_PTR, 0 if w[5] == 'none' else PLAY_UI)
            put(PLAY_UI + 0x110, 0 if w[5] == 'bare' else HOLDS)
            write(HOLDS + 0xD, bytes([w[5] == '1', w[5] == '2']))
            self.answers = tuple(w[6:9])
            o.until.update(a for l, v in zip(RACES, self.answers) if v != '-' for a in l)
            return nothing
        if kind == 'worstep':
            o.call(STEP_RACE, [0 if w else u(RACE_PTR)])
            return self._shown(pieces=self._pieces(('race',)))
        if kind == 'wostart':
            return self._start(x(0))
        if kind == 'wowhole':
            course, pieces = self._everything()
            o.bl = o.course._whole(pieces)
            return '%x,%s' % (u(SHADOWS), self._squares()), [u(course + 0x44)], False
        if kind == 'woleave':
            write(LIGHT, bytes(0x1000))
            write(RACE, b'\x11' * 0x300)
            put(LIGHT_PTR, LIGHT)
            put(RACE_PTR, RACE)
            for name in w[1:]:
                put(GONE[name], 0)
            self.left = x(0)
            o.call(LEAVE, [u(MADE['world'][2])])
            self.left = None
            return ('%s;%x;%s' % (' '.join(self.log), o.o.read(LIGHT + 0xFA7, 1)[0],
                                  (bytes(o.o.read(RACE + 0x10, 0x60)) + bytes(o.o.read(RACE + 0x2B4, 4))).hex()), [], False)
        if kind == 'wodel':
            self.left = 0
            heap = o.course.heap
            o.call(u(u(heap) + 0x10), [heap], budget=BUDGET)
            self.left = None
            o.course.heap = 0
            return '%s;%s;%x,%x,%x' % (self._pointers(), ' '.join(self.log), u(ACTORS_PTR), u(CAMERA_PTR), u(0x00708974)), [], False
        if kind == 'wodrop':
            _, drop, at, _, inner = MADE[w[0]]
            disposer = u(at) + inner
            if len(w) > 1:
                put(at + 4, 0x55)
            self.left = 0
            o.call(drop, [disposer])
            self.left = None
            return '%x,%x;%s' % (u(at), u(at + 4), ' '.join(self.log)), [o.course.heap], False
        if kind == 'wogone':
            put(GONE[w[0]], 0)
            return nothing
        if kind == 'woengine':
            write(u(ENGINE) + 0x25, bytes([x(0)]))
            return nothing
        if kind == 'wolisten':
            slot = u(MADE['world'][2]) + 0x98
            o.call(LISTEN, [0 if w else u(MADE['events'][2]), slot])
            return self._shown(pieces=self._pieces(('world', 'events')))
        if kind == 'womark':
            slot = u(MADE['world'][2]) + 0x98
            if w[0] == 'l':
                write(slot + 0x38, b'\0')
            elif w[0] == 'c':
                write(slot + 0x38, b'\1')
            else:
                put(slot + 0x1C, 0)
            return nothing
        if kind == 'wofactory':
            write(ROOM, words(o.course.heap, 0, 0, 0, 0, 0, ROOM, u(u(FRAMEWORK) + 0x1C), 0x1234))
            at = in_heap(CREATE_COURSE, ROOM + 0x18)
            return self._shown('%x' % at, [(at, bytes(o.o.read(at, 0xC0)))] if at else [])
        if kind == 'wowalk':
            if w[0] != 'none':
                write(ROOM, words(x(0) & 0xFF, x(1), 0))
            return '%x' % o.call(WALK, [0 if w[0] == 'none' else ROOM]), [], False
        if kind == 'wosquares':
            if w:
                put(AREAS_PTR, 0)
                write(SQUARES, bytes(0x100))
                return nothing
            return self._squares(), [], False
        if kind == 'wowait':
            at = u(MADE['waits'][2])
            entry = lambda k: u(u(at + 0x18) + 4 * k)
            if w[0] == 'add':
                free, n = u(at + 0x1C), u(at + 0x10)
                put(at + 0x1C, u(free))
                write(free, bytes(0x1C) + words(x(1), x(2)))
                put(u(at + 0x18) + 4 * n, free)
                put(at + 0x10, n + 1)
            elif w[0] == 'again':
                n = u(at + 0x524)
                put(u(at + 0x52C) + 4 * n, entry(x(1)))
                put(at + 0x524, n + 1)
            elif w[0] == 'lose':
                o.call(0x0048C320, [at + 0x10, x(1), 1])
            else:
                o.call(STEP, [at])
            return self._shown(pieces=self._pieces(('waits',)))
        if kind == 'wopitch':
            write(CAMERA, bytes(0x100))
            put(CAMERA_PTR, 0 if w[0] == 'none' else CAMERA)
            if w[0] not in ('none', 'bare'):
                put(CAMERA + 0x18, VIEW)
                put(VIEW + 0x1A4, x(0))
            o.call(PITCH, [u(MADE['pitch'][2])])
            return '%x' % u(u(MADE['pitch'][2]) + 0x20), [], False
        if kind == 'wotarget':
            k, at, mgr = x(1), TARGETS + 0x80 * x(1), u(MADE['mgr'][2])
            if w[0] == 'new':
                write(at, bytes(0x80))
                in_heap(MAKE_TARGET, at)
                self.targets[k] = True
            elif w[0] == 'drop':
                o.call(DROP_TARGET, [at])
                del self.targets[k]
            elif w[0] == 'put':
                o.call(PUT_TARGET, [mgr, at, x(2)])
            else:
                o.call(PUSH, [mgr + 0xBF3C, at + 0x50])
                put(at + 0x5C, mgr + 0xBF3C)
                put(mgr + 0xBF44, u(mgr + 0xBF44) + 1)
            return self._shown(pieces=self._pieces(('mgr',)))
        if kind == 'woarch':
            write(LAYOUTS, bytes(0x400))
            put(LAYOUTS_PTR, 0 if w[0] == 'none' else LAYOUTS)
            if w[0] != 'none':
                for i in range(0x11):
                    if x(0) >> i & 1:
                        put(LAYOUTS + 0x10 + 4 * i, 1)
                        put(LAYOUTS + 0xAC + 4 * i, 1)
                write(LAYOUTS + 0x58, words(LAYOUTS + 0x68, 0x11, x(1), x(2)))
                for i in range(x(2)):
                    put(LAYOUTS + 0x68 + 4 * ((x(1) + i) % 0x11), x(3 + i))
            return nothing
        if kind in ('wodroparch', 'woicon'):
            if kind == 'woicon':
                put(UI_PTR, UI)
                put(UI + 0x1848, x(0))
                o.call(DROP_ICON, [UI])
            else:
                o.call(DROP_ARCHIVE, [u(LAYOUTS_PTR), x(0)])
            data = o.o.read(LAYOUTS, 0xF0)
            bits = lambda off: sum(1 << i for i in range(0x11) if u(LAYOUTS + off + 4 * i))
            return '%x,%x,%s,%x' % (bits(0x10), bits(0xAC), bytes(data[0x5C:0xAC]).hex(), u(UI + 0x1848)), [], False
        # 'wowords', 'woword'
        given = w if kind == 'wowords' else w[1:]
        n = len(given) if given and given[0] not in ('none', 'pool', 'words') else 0
        write(WORDS, words(*(int(v, 16) for v in given[:n]), 0x77))
        write(SET, words(0, n, WORDS, 0))
        put(OBJ70A_PTR, 0 if given[:1] == ['none'] else OBJ70A)
        put(OBJ70A + 0x10, 0 if given[:1] == ['pool'] else POOL)
        put(POOL + 0x2C, 0 if given[:1] == ['words'] else SET)
        if kind == 'wowords':
            o.call(LEAVE_WORDS, [u(OBJ70A_PTR)])
        else:
            o.call(CLEAR_WORDS, [SET, x(0)])
        return bytes(o.o.read(WORDS, 4 * n + 4)).hex(), [], False
