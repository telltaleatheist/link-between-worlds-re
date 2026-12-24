"""A stage made ready and dropped (src/game/common/world_stage.cpp) on the original's side of startup_run.py;
tests/objects/world_stage_ops.cpp runs ours. The world is world_kind_read.py's, after its 'wk on'. One op, 'ws' and a verb;
numbers are hex.

  on              from here on the task of the stage is the game's own, and what its slots call that is not this module's (PARTS) is
                  answered: noted with its arguments and with how things stand at that moment (_now). What it leaves unset is cleared
  left n          only the first n of PARTS answered from here on, the next one stopped at
  go k n          world_kind_read.py's: the task of the kind before killed with its stage's, then both made for this place
  again k n       the stage's task alone killed and made anew for this place, as within a kind
  prepare, enter, calc, exit   the task's 0x00518C54, 0x00518C2C, 0x00518BBC and 0x00518BCC, its heap current
  make [none]     0x004EE8DC on the world, the same, or with no heap current; drop, 0x004EFCE8
  do f [x]        one of DO by itself, the task's heap current
  room k n        the world's place; next k n a b: the one it goes to
  fissures 0|1    the save's flag 0x1FE
  play, demo 0|1  StreetPass's part of the play there, and a cutscene's object
  counters 0|1    the first pool's counters there, told of nothing or of something
  busy 0|1        the byte that says a place is being made ready (+0x16 of the object at 0x00712588)
  dirty           everything a stage that is dropped lets go of there, each its own value
  actor l g       one more actor in the list l (0 those not set up yet, 1 those living), told to go already (g 1) or not, in a heap of its own in the stage's memory
  threads n       the first n of the engine's three threads in the list of those that end with the stage
  lists n         the map's lists of place flags said to be n; empty: the first of them of no flags
  rows k n        the camera's rows of the kind k said to be n
  root a v        the resource root's word at +0x1FA0 + a; root 8 0: the task's heap its current one
  past            what lies past the table of the camera's rows, as the kind 40 would read it: two rows of the test's
  full n          the task's heap taken until no block over n bytes fits
  gone x          a pointer (GONE) null

Each answers with what was called, then how things stand, then as world_kind_read.py's 'go' does; the heaps compared are the
scene's and the one the stages' resources are cut from."""
import struct
import zlib

import world_kind_read as kinds

OPS = ('ws',)
AT = 0x2D074000   # this module's own memory
PLAY, DEMO, COUNTERS, HELD, ACTORS, ACTOR_VT, GOING, GONE_NOW, HEAP_ARG, DUMMY, PAST = (
    AT + a for a in (0, 0x100, 0x200, 0x700, 0x1000, 0x800, 0x900, 0x910, 0x920, 0xA00, 0xB00))
MODELS, BATTLE, PLACE, PUT, SHADOW_LINK, CLEAR_DEMO, MAKE_DEMO, MENUS, KEEP_SAVE, SOUND, ENTER_SOUND, BATTLE_OVER, SOUND_GONE, MENUS_GONE, DEMO_GONE, END = PARTS = (
    0x001DCD9C, 0x004C65B8, 0x004ABA98, 0x001DB8D8, 0x004C6838, 0x004B1A6C, 0x004B0A0C, 0x00519594, 0x004C40E8, 0x004E9C00, 0x004E9584,
    0x004C77C8, 0x004EC784, 0x0051C900, 0x00122DC0, 0x0025D4F4)
PORTED = (MODELS, PLACE, PUT, SOUND, ENTER_SOUND, SOUND_GONE)   # answered in this module's cases, run as they are in the others'
STOPS = tuple(at for at in PARTS if at not in PORTED)
PREPARE_TASK, ENTER, CALC, EXIT, MAKE, DROP, MAKE_STAGE = 0x00518C54, 0x00518C2C, 0x00518BBC, 0x00518BCC, 0x004EE8DC, 0x004EFCE8, 0x00688770
PLAY_PTR, DEMO_PTR, LINKS70, RENDER_TASK, SHAPES, VALUES, AREAS, PITCH, EVENTS, FISSURES, SOUND_PTR, THREADS = (
    0x00709F30, 0x0070A210, 0x0070A500, 0x00712F70, 0x0070BCD0, 0x00708A50, 0x00708974, 0x0070ADB0, 0x0070B728, 0x00709C38, 0x00711F50, 0x007125B0)
THREAD_MGR, PROFILES, PROFILE_COUNT, GROUPS = 0x00715430, 0x00727C28, 0x280, 0x00693A60
MAKE_HEAP, PUSH, MAKE_ARG = 0x0010B954, 0x0010F1DC, 0x001031B4
W, MAP, ACTORS_PTR, ENGINE, ROOT, ASSETS, EFFECTS, CAMERA = (kinds.WORLD, kinds.MAP, kinds.ACTORS_PTR, kinds.ENGINE, kinds.ROOT, kinds.ASSETS,
                                                            kinds.EFFECTS, kinds.CAMERA)
GONE = {'shapes': lambda u: SHAPES, 'links70': lambda u: LINKS70, 'pool': lambda u: u(LINKS70) + 0x10, 'renderer': lambda u: RENDER_TASK,
        'values': lambda u: VALUES, 'areas': lambda u: AREAS, 'pitch': lambda u: PITCH, 'events': lambda u: EVENTS,
        'framework': lambda u: u(ENGINE) + 0x1C, 'list': lambda u: u(u(MAP) + 0x76B4), 'none': lambda u: DUMMY}
# The functions run by themselves: the object they are called on, and how many arguments follow it.
DO = {'open': (0x001E18A8, ROOT, 1), 'threads': (0x001E252C, THREADS, 0), 'bottom': (0x0014AC28, ENGINE, 1), 'screens': (0x0014A998, ENGINE, 1),
      'shapes': (0x001B966C, SHAPES, 0), 'group': (0x0026110C, None, 1), 'values': (0x003280C4, VALUES, 0), 'map': (0x004AD918, MAP, 0),
      'shared': (0x004C457C, ACTORS_PTR, 0), 'marked': (0x004C45C4, ACTORS_PTR, 0), 'actors': (0x004C5AF0, ACTORS_PTR, 0),
      'start': (0x004C8DE8, LINKS70, 1), 'stop': (0x004C90CC, LINKS70, 0)}
BUDGET = 1_500_000_000


class WorldStageOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.left, self.made = orig, None, 0
        for at in PARTS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    @property
    def log(self):
        return self.orig.world_kind.log

    def _answer(self, uc, pc, size, user):
        o, A = self.orig, self.orig.A
        u, r = o.u32, [o.reg(i) for i in range(3)]
        if self.left is None:
            return o._not_ported(uc, pc, size, user) if pc in STOPS and pc != END else None
        if not self.left:
            return o._not_ported(uc, pc, size, user) if pc in STOPS else None
        self.left -= 1
        on = lambda at: [r[0] == u(at)]
        room = lambda: [r[0] == u(SOUND_PTR), o.u8(r[1]), u(r[1] + 4)]
        args = {MODELS: lambda: on(kinds.LINKS), BATTLE: lambda: on(PLAY_PTR), PLACE: lambda: on(MAP),
                PUT: lambda: on(kinds.LINKS) + [r[1] == u(MAP) + 0x10, u(r[1] + 0x18)], SHADOW_LINK: lambda: on(PLAY_PTR), CLEAR_DEMO: lambda: [r[0]],
                MAKE_DEMO: lambda: on(DEMO_PTR), MENUS: lambda: on(kinds.MENUS_PTR), KEEP_SAVE: lambda: on(kinds.SAVE), SOUND: room,
                ENTER_SOUND: lambda: on(SOUND_PTR), BATTLE_OVER: lambda: on(PLAY_PTR), SOUND_GONE: lambda: on(SOUND_PTR),
                MENUS_GONE: lambda: on(kinds.MENUS_PTR), DEMO_GONE: lambda: on(DEMO_PTR),
                END: lambda: [[u(u(ENGINE) + 0x1128 + 4 * i) for i in range(3)].index(r[0])]}
        self.log.append(','.join('%x' % int(v) for v in [pc] + args[pc]()) + self._now())
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _now(self):
        """How what these functions write stands, in the order ours prints it."""
        o = self.orig
        u, b, read = o.u32, o.u8, o.o.read
        out = []

        def add(at, *v):   # `v`: what to read once the object is there
            out.append(','.join('%x' % f(u(at)) for f in v) if u(at) else '-')
        word = lambda off: lambda p: u(p + off)
        byte = lambda off: lambda p: b(p + off)
        half = lambda off: lambda p: u(p + off) & 0xFFFF
        some = lambda off: lambda p: int(u(p + off) != 0)
        mgr = u(THREAD_MGR)
        out.append('%x,%x' % (u(u(o.kernel.current.tls + 4 * u(mgr + 0x24)) + 0x68), b(FISSURES)))
        add(W, *(byte(a) for a in (0x60, 0x61, 0x65, 0x66, 0x18, 0x48, 0xD8)), word(0x1C), word(0x4C), word(0x80), half(0x6A), word(0x6C), word(0x70), some(0xD4))
        add(ROOT, *(word(a) for a in (0x1FA0, 0x1FA4, 0x1FA8, 0x1FE4)))
        add(ASSETS, word(0x7CB4), word(0x1C))
        add(ACTORS_PTR, *(word(a) for a in (0x30, 0x34, 0x3DB94, 0x3DBA4, 0x3DBB4, 0x3DBE8, 0x3DBC4)), lambda p: (u(p + 0x3DBC8) - u(p + 0x3DBC0)) // 4)
        add(AREAS, word(0x10))
        add(VALUES, lambda p: zlib.crc32(read(p + 0x10, 40)))
        add(CAMERA, word(0x80), word(0x84), byte(0x88), byte(0xE1), byte(0xE2))
        add(PITCH, word(0x20))
        add(LINKS70, byte(0x298), lambda p: int(bool(u(p + 0x10)) and bool(u(u(p + 0x10) + 0x24)) and u(u(u(p + 0x10) + 0x24) + 0x3C4) != 0))
        add(RENDER_TASK, byte(0x211))
        add(SHAPES, byte(0x151), lambda p: sum((u(p + 0x10 + 4 * i) != 0) << i for i in range(10)))
        add(ENGINE, byte(0x24), byte(0x25), lambda p: u(u(p + 0x1C) + 0x168) if u(p + 0x1C) else 0xFFFFFFFF)
        add(MAP, some(0x38), some(0x7728), some(0x772C), self._flags)
        add(kinds.WAITS, word(0x10), word(0x524))
        add(kinds.RENDER, word(0x1870))
        add(EVENTS, word(0x1C), word(0x2C))
        add(EFFECTS, lambda p: u(u(p + 0x10) + 0x474) if u(p + 0x10) else 0)
        add(THREADS, word(0x28))
        add(kinds.BUSY, byte(0x16))
        table = struct.unpack('<%dI' % PROFILE_COUNT, read(PROFILES, 4 * PROFILE_COUNT))
        groups, count = read(GROUPS, PROFILE_COUNT), [0, 0]
        for p, g in zip(table, groups):
            if p:
                count[g == 1] += sum(1 for m in struct.unpack('<32I', read(p + 0x1C8, 0x80)) if m)
        out.append('%x,%x' % tuple(count))
        return '(' + ';'.join(out) + ')'

    def _flags(self, m):
        """The place flags, each list's."""
        o = self.orig
        u, crc = o.u32, 0
        for i in range(u(m + 0x76AC)):
            at = u(u(m + 0x76B4) + 4 * i)
            if at and u(at + 8):
                crc = zlib.crc32(o.o.read(u(at + 8), 0xC * u(at + 4)), crc)
        return crc

    def _state(self, got=None):
        o = self.orig
        now = self._now()
        # what is only the test's own (_dirty), and no object of the game's, reads null as the world is compared: it is told above
        held = [at for at in (o.u32(W) + 0xD4, *(o.u32(MAP) + i for i in (0x38, 0x7728, 0x772C))) if o.u32(W) and o.u32(MAP) and o.u32(at) == DUMMY] if not got else []
        for at in held:
            o.put(at, 0)
        hidden = self._hide() if not got else []
        answer, heaps, fw = got or o.world_kind._state()
        for at in held:
            o.put(at, DUMMY)
        for at, was in hidden:
            o.o.write(at, was)
        return now + answer, [heaps[0], o.u32(o.u32(ROOT) + 0x10 + 0x328 * 2)] if o.u32(ROOT) else heaps[:1], fw

    # --- the actors ---
    def _hide(self):
        """The test's actors out of their table and lists, and what was there."""
        o = self.orig
        u, actors = o.u32, o.u32(ACTORS_PTR)
        if not self.made or not actors:
            return []
        table = u(actors + 0x3DBC0)
        was = [(at, bytes(o.o.read(at, n))) for at, n in ((table, 4 * self.made), (actors + 0x3DB8C, 12), (actors + 0x3DBAC, 12), (actors + 0x3DBC4, 8))]
        o.o.write(table, bytes(4 * self.made))
        for head in (actors + 0x3DB8C, actors + 0x3DBAC):
            o.o.write(head, struct.pack('<3I', head, head, 0))
        o.o.write(actors + 0x3DBC4, struct.pack('<2I', 0, table))
        return was

    def _told(self, uc, pc, size, user):
        o = self.orig
        place = (o.reg(0) - ACTORS) // 0x400
        if pc == GOING:
            self.log.append('g%x,%x,%x' % (place, o.reg(1), o.reg(2)))
        else:
            self.log.append('d%x' % place + self._now())

    def _on(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.map(AT, 0x4000)
        o.o.write(AT, bytes(0x4000))
        for at in (GOING, GONE_NOW):
            o.put(at, 0xE12FFF1E)
            o.uc.hook_add(UC_HOOK_CODE, self._told, None, at, at)
        o.put(ACTOR_VT + 0x24, GOING)
        o.put(ACTOR_VT + 0xC, GONE_NOW)
        o.uc.ctl_flush_tb()
        o.world_kind.stage_is_real = True
        self.left = 1 << 30
        self.made = 0

    def _actor(self, which, gone):
        o = self.orig
        u, put = o.u32, o.put
        actors, i = u(ACTORS_PTR), self.made
        self.made += 1
        at = ACTORS + 0x400 * i
        put(at, ACTOR_VT)
        o.o.write(HEAP_ARG, struct.pack('<2I', 0x006F5988, DUMMY))
        put(at + 0x2C8, o.world_kind._in(u(u(W) + 0x6C), lambda: o.call(MAKE_HEAP, [0x100, HEAP_ARG, 0, 1, 0])))
        put(at + 0x2CC, i << 22 | i + 1)
        o.o.write(at + 0x2D7, bytes([gone]))
        table = u(actors + 0x3DBC0)
        put(table + 4 * i, at)
        put(actors + 0x3DBC8, table + 4 * (i + 1))
        put(actors + 0x3DBC4, i + 1)
        head = actors + (0x3DB8C, 0x3DBAC)[which]
        o.call(PUSH, [head, at + 0x2D8])
        put(head + 8, u(head + 8) + 1)

    def _dirty(self):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        world, shapes, actors, m = u(W), u(SHAPES), u(ACTORS_PTR), u(MAP)
        write(world + 0x66, b'\1')
        put(world + 0xD4, DUMMY)
        write(world + 0xD8, b'\3')
        for i in range(5, 8):
            put(shapes + 0x10 + 4 * i, DUMMY)
        write(shapes + 0x151, b'\1')
        write(u(LINKS70) + 0x298, b'\1')
        put(u(kinds.RENDER) + 0x1870, 5)
        put(actors + 0x30, 3)
        put(actors + 0x34, 2)
        put(m + 0x38, DUMMY)
        put(m + 0x7728, DUMMY)
        put(m + 0x772C, DUMMY)
        for i in range(u(m + 0x76AC)):
            at = u(u(m + 0x76B4) + 4 * i)
            for k in range(u(at + 4)):
                write(u(at + 8) + 0xC * k, struct.pack('<3I', i + 1, k + 1, 7))
        write(u(RENDER_TASK) + 0x211, b'\1')
        put(u(PITCH) + 0x20, 0x3F000000)
        put(u(CAMERA) + 0x80, 0x3F800000)
        put(u(u(EFFECTS) + 0x10) + 0x474, 9)
        write(u(kinds.BUSY) + 0x16, b'\1')
        for p in struct.unpack('<%dI' % PROFILE_COUNT, o.o.read(PROFILES, 4 * PROFILE_COUNT)):
            if p:
                for i in (0, 1, 30, 31):
                    put(p + 0x1C8 + 4 * i, DUMMY)

    # --- the ops ---
    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        world = u(W)
        nothing = ('-', [], False)
        if verb == 'on':
            self._on()
            return nothing
        if verb == 'go':
            return self._state(o.world_kind.op('wk', rest))
        if verb == 'left':
            self.left = x(0)
            return nothing
        course = u(world + 0x10) if world else self.course
        self.course = course
        heap = u(course + 0x44)
        task = u(course + 0xBC)
        call = lambda pc, *args: o.world_kind._in(u(task + 0x44) if task else heap, lambda: o.call(pc, list(args), budget=BUDGET))
        if verb == 'again':
            tm = u(u(kinds.FRAMEWORK) + 0x1C)
            o.call(kinds.KILL, [tm, task], budget=BUDGET)
            self.log.append('-')
            write(world + 0x48, struct.pack('<B3xI4x', x(0), x(1)))
            o.world_kind._clear_free()
            write(kinds.ARG + 0x100, struct.pack('<2I', 2, MAKE_STAGE))
            o.call(MAKE_ARG, [kinds.ARG, kinds.ARG + 0x100])
            put(kinds.ARG + 0x5C, course)
            put(course + 0xBC, o.call(kinds.MAKE_TASK, [tm, kinds.ARG], budget=BUDGET))
            return self._state()
        if verb in ('prepare', 'enter', 'calc', 'exit'):
            call({'prepare': PREPARE_TASK, 'enter': ENTER, 'calc': CALC, 'exit': EXIT}[verb], task)
            return self._state()
        if verb in ('make', 'drop'):
            if w:   # with no heap current
                o.world_kind._in(0, lambda: o.call(MAKE, [world], budget=BUDGET))
            call(MAKE if verb == 'make' else DROP, world)
            return self._state()
        if verb == 'do':
            pc, on, n = DO[w[0]]
            args = ([u(on)] if on else []) + [x(1 + i) for i in range(n)]
            call(pc, *args)
            return self._state()
        if verb == 'room':
            write(world + 0x18, struct.pack('<B3xI', x(0), x(1)))
        elif verb == 'next':
            write(world + 0x48, struct.pack('<B3xIHBx', *(x(i) for i in range(4))))
        elif verb == 'fissures':
            at = u(EVENTS) + 0x48 + 4 * (0x1FE >> 5)
            put(at, u(at) & ~(1 << (0x1FE & 31)) | x(0) << (0x1FE & 31))
        elif verb == 'play':
            put(PLAY_PTR, PLAY if x(0) else 0)
        elif verb == 'demo':
            put(DEMO_PTR, DEMO if x(0) else 0)
        elif verb == 'counters':
            put(u(u(LINKS70) + 0x10) + 0x24, COUNTERS)
            put(COUNTERS + 0x3C4, HELD if x(0) else 0)
        elif verb == 'busy':
            write(u(kinds.BUSY) + 0x16, bytes([x(0)]))
        elif verb == 'dirty':
            self._dirty()
        elif verb == 'actor':
            self._actor(x(0), x(1))
        elif verb == 'threads':
            for i in range(x(0)):
                o.call(PUSH, [u(THREADS) + 0x20, u(u(ENGINE) + 0x1128 + 4 * i) + 0x98])
                put(u(THREADS) + 0x28, u(u(THREADS) + 0x28) + 1)
        elif verb == 'lists':
            put(u(MAP) + 0x76AC, x(0))
        elif verb == 'empty':
            put(u(u(u(MAP) + 0x76B4)) + 4, 0)
        elif verb == 'rows':
            put(u(VALUES) + 0x38 + 0x14 * x(0), x(1))
        elif verb == 'root':
            put(u(ROOT) + 0x1FA0 + x(0), u(task + 0x44) if x(0) == 8 else x(1))
        elif verb == 'past':
            write(u(VALUES) + 0x538, struct.pack('<3I', 2, 2, PAST))
            write(PAST, struct.pack('<2I', PAST + 8, PAST + 8))
        elif verb == 'full':
            at, got = u(task + 0x44), []
            while o.call(kinds.ROOM_IN, [at, 4]) > x(0):
                got.append('%x' % o.call(kinds.NEW, [max(1, o.call(kinds.ROOM_IN, [at, 4]) - x(0)), at, 4]))
            return ' '.join(got), [], False
        elif verb == 'gone':
            put({**kinds.GONE, **GONE}[w[0]](u), 0)
        else:
            raise ValueError(verb)
        return nothing
