"""A kind of place made ready and dropped (src/game/common/world_kind.cpp) on the original's side of startup_run.py;
tests/objects/world_kind_ops.cpp runs ours. The world is the one the title's scene has made (startup_title.py), with every
object of the start-up there. One op, 'wk' and a verb; numbers are hex.

  on              from here on the task of the kind of place runs its own slots, and what they call that is not this module's (PARTS) is
                  answered: noted with its arguments. The stage's task is made as its base (0x0048D088). Link's part is the
                  test's own, clear
  left n          only the first n of PARTS answered from here on, the next one stopped at
  go k n          the game's way to another kind: the task of the kind before killed with the stage's under it (0x0049D774: its exit
                  0x0014B08C), the room asked for, and the task made anew (0x0049D4A8: its prepare 0x0014B0D0 and enter 0x0014B0C0)
  make, drop      0x004EECD4 with the task's heap current; 0x004EE5AC
  prepare, enter, exit   0x0014B0D0, 0x0014B0C0 and 0x0014B08C with the task
  link            0x001DB518
  effects k       0x002E3494 for the kind k, the task's heap current
  flow hex        FlowChart.byaml's bytes made up (after 'on')
  stage           0x00688770 in the task's heap: the task made
  next k n        the room the world goes to; asked k n a b: +0x62 set, and the engine's room (+0x1138)
  bc k n          the scene's room at +0xBC, for the next op alone
  room k          the world's current kind
  hold v t n      Link's part at +0x40C: +0x20 v, +0x24 t and +0x25 t + 1, +0x1C n, and words of its own at +0x04 to +0x18
  told a b        two actors that note what they are told, in the first two of the three places the actors' table has while the next
                  op runs: gone already (1) or not
  count n         how many heaps the effects have
  state c         the save's current slot's byte +0x1600
  wait e n [end]  one more thing that waits, with these counts, and among those that end
  busy            the loading thread asked for a file, as the game asks: its work is noted, and takes 10 ms
  sleep us w      0x001E256C
  see             nothing called: the state alone
  open, closed    a message open in what shows them (+0x14); whether it was told that that goes (+0xD9)
  gone x          a pointer (GONE) null
  full t|r n      the task's heap, or the resource root's current one, taken until no block over n bytes fits

Each answers with what was called, then the messages, the effects, the engine's room, Link's part and the save, then the world
whole; the task's scene's heap and the resource root's are compared with every block."""
import struct
import zlib

import startup_render
import world_read

OPS = ('wk',)
AT = 0x2D070000   # this module's own memory
PART14, PART614, ACTORS, ACTOR_VT, ACTOR_CODE, ARG, SHOWN, FLOW = (AT + a for a in (0, 0x800, 0x1000, 0x2000, 0x2100, 0x2200, 0x2400, 0x2800))
PREPARE, DROP, ENTER, EXIT, PREPARE_TASK, FACTORY, MAKE_STAGE, LINK_DROP, PREPARE_EFFECTS = (
    0x004EECD4, 0x004EE5AC, 0x0014B0C0, 0x0014B08C, 0x0014B0D0, 0x006881E4, 0x00688770, 0x001DB518, 0x002E3494)
KILL, MAKE_TASK, MAKE_ARG, SLEEP, BASE_TASK, STAGE_NAME = 0x0049D774, 0x0049D4A8, 0x001031B4, 0x001E256C, 0x0048D088, 0x006A4C28
LINKS_MODELS, MENUS, SOUND, STAGE, ENTER_SOUND, ACTORS_GONE, SOUND_GONE, MENUS_GONE, TELL694 = PARTS = (
    0x005183A4, 0x0051A350, 0x004EA08C, 0x00518CCC, 0x004E985C, 0x004C45C4, 0x004E977C, 0x00518D08, 0x002D455C)
PORTED = (LINKS_MODELS, SOUND, STAGE, ENTER_SOUND, ACTORS_GONE, SOUND_GONE)   # answered in this module's cases, run as they are in the others'
STATE_CALL, LOAD = 0x0016B1D4, 0x003AE758
LOADER, LOADER_CODE = AT + 0x20C0, AT + 0x2120   # what the loading thread is asked, after the actors' table
FRAMEWORK, ENGINE, ROOT, SAVE, WORLD, MAP, ACTORS_PTR, LINKS, MENUS_PTR, EVENTS, MESSAGES, EFFECTS, ASSETS, RENDER, CAMERA, WAITS, BUSY = (
    0x00714FA8, 0x00712468, 0x00712538, 0x00711DE8, 0x00709DF8, 0x0070C8E0, 0x00706E20, 0x00711010, 0x007142C8, 0x0070B728,
    0x0070D7D0, 0x0070A518, 0x0070BC60, 0x0070B960, 0x00708998, 0x00706CC8, 0x00712588)
WAKE_ALL, SEND_MESSAGE, RESUME, LOAD_NS = 0x001E2720, 0x0048C0EC, 0x0025D624, 10_000_000
SLEEPERS, NEW, ROOM_IN = 0x007125B0, 0x0010CF28, 0x0058035C
OTHER_HEAPS = startup_render.FRAME_HEAP_VTABLE, startup_render.UNIT_HEAP_VTABLE
HEAP_MGR_PTR, SET_HEAP = 0x00715210, 0x0010983C
GONE = {'engine': lambda u: ENGINE, 'map': lambda u: MAP, 'root': lambda u: ROOT, 'assets': lambda u: ASSETS, 'actors': lambda u: ACTORS_PTR,
        'links': lambda u: LINKS, 'player': lambda u: u(LINKS) + 0x14, 'p614': lambda u: PART14 + 0x614, 'messages': lambda u: MESSAGES,
        'effects': lambda u: EFFECTS, 'system': lambda u: u(EFFECTS) + 0x10, 'heaps': lambda u: u(EFFECTS) + 0x30,
        'waits': lambda u: WAITS, 'render': lambda u: RENDER, 'busy': lambda u: BUSY, 'camera': lambda u: CAMERA, 'save': lambda u: SAVE,
        'current': lambda u: u(SAVE) + 0x14, 'scene': lambda u: u(WORLD) + 0x14, 'world': lambda u: WORLD,
        'kind': lambda u: u(MAP) + 0x40, 'flags': lambda u: u(u(u(MAP) + 0x76B4)) + 8, 'texts': lambda u: u(MESSAGES) + 0x4C, 'sleepers': lambda u: SLEEPERS}
RESET, STATICS = 0x001B8B1C, (0x005A3A28, 0x005A1414, 0x005C4138)   # startup_place_light.py's
BUDGET = 400_000_000


class WorldKindOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.left, self.log, self.after, self.course = orig, None, [], [], 0
        self.stage_is_real = False   # the stage's task is the game's own, and the actors' end (world_stage_read.py)
        for at in PARTS + (STATE_CALL,):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    def _answer(self, uc, pc, size, user):
        o, A = self.orig, self.orig.A
        r = [o.reg(i) for i in range(4)]
        u = o.u32
        if self.stage_is_real and pc in (STAGE, ACTORS_GONE):
            return None
        if self.left is None:
            return o._not_ported(uc, pc, size, user) if pc in PARTS and pc not in PORTED else None
        if pc == STATE_CALL:   # what 0x003CBCDC leaves unset: the stack's leftovers (docs/fixes.md), cleared, as ours are 0
            return o.o.write(r[0], bytes(0x1B0))
        if pc in PARTS:
            if not self.left:
                return o._not_ported(uc, pc, size, user)
            self.left -= 1
        args = {LINKS_MODELS: lambda: [r[0] == u(LINKS)], MENUS: lambda: [r[0] == u(MENUS_PTR)],
                SOUND: lambda: [o.o.read(r[1], 1)[0], u(r[1] + 4)], ACTORS_GONE: lambda: [r[0] == u(ACTORS_PTR)],
                MENUS_GONE: lambda: [r[0] == u(MENUS_PTR)],
                TELL694: lambda: [(r[0] - PART14 - 0x694) // 12, *r[1:4]], STAGE: lambda: [r[0]]}
        self.log.append(','.join('%x' % int(v) for v in [pc] + args.get(pc, list)()))
        if pc == STAGE:   # its base's constructor, with its name
            uc.reg_write(A.UC_ARM_REG_R2, STAGE_NAME)
            uc.reg_write(A.UC_ARM_REG_PC, BASE_TASK)
        else:
            uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _load(self, uc, pc, size, user):
        """The loading thread's request: told, and 10 ms gone."""
        o, A = self.orig, self.orig.A
        self.log.append('%x' % LOAD)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))
        return o.kernel.wait(LOAD_NS)

    def _told(self, uc, pc, size, user):
        o = self.orig
        self.log.append('a%x,%x,%x' % ((o.reg(0) - ACTORS) // 0x400, o.reg(1), o.reg(2)))

    # --- the state ---
    def _found(self, node):
        o = self.orig
        if not node:
            return ''
        return self._found(o.u32(node + 4)) + '/%s:%x' % (o.cstr(o.u32(node + 0x14)), o.u32(node + 0x18)) + self._found(o.u32(node + 8))

    def _line(self):
        o = self.orig
        u, b, read = o.u32, o.u8, o.o.read
        out = ' '.join(self.log)
        self.log = []
        add = lambda name, *v: '|' + name + ','.join('%x' % x for x in v)
        m = u(MESSAGES)
        if m:
            out += add('m', u(m + 0x60), u(m + 0x64)) + self._found(u(m + 0x4C))
        s = u(m + 0x64) if m else 0
        if s:
            out += add('s', u(s + 0x10), u(s + 0x14) != 0, b(s + 0x18))
        h = u(EFFECTS)
        if h:
            table = u(u(h + 0x10) + 0xC) if u(h + 0x10) else 0
            out += add('h', u(h + 0x14), u(h + 0x18), *(u(u(h + 0x30) + 8 * i + 4) if u(h + 0x30) else 0 for i in range(u(h + 0x2C))),
                       *(u(table + 4 * i) for i in range(2 if table else 0)))
        e = u(ENGINE)
        if e:
            out += add('e', b(e + 0x25), b(e + 0x1138), u(e + 0x113C), u(e + 0x1140) & 0xFFFF, b(e + 0x1142))
        if u(ROOT):
            out += add('r', u(u(ROOT) + 0x1FD4 + 12), u(u(ROOT) + 0x1FA8))
        if u(RENDER):
            out += add('d', b(u(RENDER) + 0x2C1A), u(u(RENDER) + 0x1870))
        if u(BUSY):
            out += add('b', b(u(BUSY) + 0x16))
        if u(SAVE):
            out += add('c', zlib.crc32(read(u(SAVE) + 0x18, 0x800)))
        return out + '|p' + bytes(read(PART14 + 0x40C, 0x18C)).hex() + '%02x' % b(PART614 + 0x7C)

    def _state(self, answer=''):
        o = self.orig
        u, world = o.u32, o.u32(WORLD)
        for at, was in self.after:   # the actors told and the scene's room were the test's own
            o.put(at, was)
        self.after = []
        _, pieces = o.world._everything()
        o.bl = o.course._whole(pieces)
        text = '%s%s|%x,%s' % (answer, self._line(), u(world_read.SHADOWS), o.world._squares())
        return text, [u(u(world + 0x14) + 0x44), u(u(ROOT) + 0x1FA8)], False

    # --- the ops ---
    def _in(self, heap, call):
        o = self.orig
        mgr = o.u32(HEAP_MGR_PTR)
        prev = o.call(SET_HEAP, [mgr, heap])
        got = call()
        o.call(SET_HEAP, [mgr, prev])
        return got

    def _clear_free(self):
        """The free memory of the scene's heap and of those in it: what an object leaves unset reads 0 then, as ours prints it."""
        o = self.orig
        u = o.u32
        scene = u(u(WORLD) + 0x14)
        todo = [u(scene + 0x44)] if scene else []
        while todo:
            heap = todo.pop()
            node = u(heap + 0x2C)
            while node != heap + 0x28:
                todo.append(node - 0x38)
                node = u(node + 4)
            if u(heap) not in OTHER_HEAPS:
                o.world._clear_free(heap)

    def _on(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.map(AT, 0x3000)
        o.o.write(AT, bytes(0x3000))
        o.put(ACTOR_CODE, 0xE12FFF1E)
        o.put(ACTOR_VT + 0x24, ACTOR_CODE)
        o.uc.hook_add(UC_HOOK_CODE, self._told, None, ACTOR_CODE, ACTOR_CODE)
        o.put(LOADER, LOADER + 4)
        o.put(LOADER + 4, LOADER_CODE)
        o.put(LOADER_CODE, 0xE12FFF1E)
        o.uc.hook_add(UC_HOOK_CODE, self._load, None, LOADER_CODE, LOADER_CODE)
        o.put(o.u32(LINKS) + 0x14, PART14)
        o.put(PART14 + 0x614, PART614)
        o.o.write(PART14 + 0x40C + 0x1C, b'\xff')
        o.put(PART14 + 0x40C, PART14)
        o.world.kinds = True
        o.rom.active = True   # the main thread reads the game's files from here on, no longer the save's
        self.left = 1 << 30
        o.o.write(o.u32(WORLD) + 0x62, b'\0')   # the title has asked for a room: from here on a case says so itself
        for initializer in STATICS:
            o.call(initializer, [])
        a = o.u32(ASSETS)
        for i in range(1, 0x2A):   # the environments as made: what they left unset
            if i < 3 or 0x10 <= i < 0x1A or i >= 0x20:
                e = o.u32(a + 0x10 + 4 * i) if i < 0x10 else a + (0x28 if i < 0x20 else 0x3D80) + 0x620 * (i & 0xF)
                o.call(RESET, [e])
                o.o.write(e + 0x581, b'\0')

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        room = lambda k, n, a=0, b=0: struct.pack('<B3xIHBx', k, n, a, b)
        world = u(WORLD)
        nothing = ('-', [], False)
        if verb == 'on':
            self._on()
            return nothing
        course = self.course = u(world + 0x10) if world else self.course
        heap = u(course + 0x44) if course else 0
        call = lambda pc, *args: self._in(heap, lambda: o.call(pc, list(args), budget=BUDGET))
        if verb == 'go':
            tm = u(u(FRAMEWORK) + 0x1C)
            o.call(KILL, [tm, course], budget=BUDGET)
            self.log.append('-')
            write(world + 0x48, room(x(0), x(1)))
            self._clear_free()
            write(ARG + 0x100, struct.pack('<2I', 2, FACTORY))
            o.call(MAKE_ARG, [ARG, ARG + 0x100])
            put(ARG + 0x5C, u(world + 0x14))
            put(world + 0x10, o.call(MAKE_TASK, [tm, ARG], budget=BUDGET))
            if o.u8(world + 0x18) != x(0) and o.u8(u(ENGINE) + 0x25) not in (2, 3):
                raise ValueError('kind %x was made, not %x' % (o.u8(world + 0x18), x(0)))
            return self._state()
        if verb in ('make', 'drop'):
            if verb == 'make':
                self._clear_free()
            call(PREPARE if verb == 'make' else DROP, world)
            return self._state()
        if verb in ('prepare', 'enter', 'exit'):
            call({'prepare': PREPARE_TASK, 'enter': ENTER, 'exit': EXIT}[verb], course)
            return self._state()
        if verb == 'see':
            return self._state()
        if verb == 'effects':
            call(PREPARE_EFFECTS, u(EFFECTS), x(0))
            return self._line(), [u(u(ROOT) + 0x1FA8)], False
        if verb == 'link':
            o.call(LINK_DROP, [u(LINKS)])
            return self._line(), [], False
        if verb == 'stage':
            write(ARG, struct.pack('<9I', heap, 0, 0, 0, 0, 0, ARG, u(u(FRAMEWORK) + 0x1C), 0))
            self._clear_free()
            return self._state('%x ' % call(MAKE_STAGE, ARG + 0x18))
        if verb == 'sleep':
            o.call(SLEEP, [x(0), x(1)], budget=BUDGET)
        elif verb == 'left':
            self.left = x(0)
        elif verb == 'next':
            write(world + 0x48, room(x(0), x(1)))
        elif verb == 'asked':
            write(world + 0x62, b'\1')
            write(u(ENGINE) + 0x1138, room(*(x(i) for i in range(4))))
        elif verb == 'bc':
            at = u(world + 0x14) + 0xBC
            self.after = [(at + i, u(at + i)) for i in (0, 4, 8)]
            write(at, room(x(0), x(1)))
        elif verb == 'room':
            write(world + 0x18, bytes([x(0)]))
        elif verb == 'hold':
            at = PART14 + 0x40C
            write(at + 0x1C, bytes([x(2), 0, 0, 0, x(0), 0, 0, 0, x(1), x(1) + 1]))
            write(at + 4, struct.pack('<6I', *range(0x101, 0x107)))
        elif verb == 'told':
            table = u(u(ACTORS_PTR) + 0x3DBC0)
            end = u(ACTORS_PTR) + 0x3DBC8
            self.after += [(end, u(end)), (table + 8, u(table + 8))]
            put(end, table + 12)
            put(table + 8, 0)
            for i in range(2):
                put(ACTORS + 0x400 * i, ACTOR_VT)
                write(ACTORS + 0x400 * i + 0x2D7, bytes([x(i)]))
                self.after.append((table + 4 * i, u(table + 4 * i)))
                put(table + 4 * i, ACTORS + 0x400 * i)
        elif verb == 'count':
            put(u(EFFECTS) + 0x2C, x(0))
        elif verb == 'state':
            write(u(u(SAVE) + 0x14) + 0x1600, bytes([x(0)]))
        elif verb == 'flow':
            write(FLOW, bytes.fromhex(w[0]))
            put(u(u(MESSAGES) + 0x14) + 0x14, FLOW)
        elif verb == 'wait':
            at = u(WAITS)
            free, n = u(at + 0x1C), u(at + 0x10)
            put(at + 0x1C, u(free))
            write(free, bytes(0x1C) + struct.pack('<2I', x(0), x(1)))
            put(u(at + 0x18) + 4 * n, free)
            put(at + 0x10, n + 1)
            if len(w) > 2:
                put(u(at + 0x52C) + 4 * u(at + 0x524), free)
                put(at + 0x524, u(at + 0x524) + 1)
        elif verb == 'busy':
            thread = u(u(ENGINE) + 0x1128)
            o.call(WAKE_ALL, [u(SLEEPERS)])
            o.call(SEND_MESSAGE, [thread, 1, 1])
            put(thread + 0x108, LOADER)
            write(thread + 0x10C, b'\1')
            o.call(RESUME, [thread])
        elif verb == 'open':
            put(u(u(MESSAGES) + 0x64) + 0x14, SHOWN)
            write(SHOWN + 0xD9, b'\1')
        elif verb == 'closed':
            return '%x' % o.u8(SHOWN + 0xD9), [], False
        elif verb == 'gone':
            put(GONE[w[0]](u), 0)
        elif verb == 'full':
            at = heap if w[0] == 't' else u(u(ROOT) + 0x1FA8)
            got = []
            while o.call(ROOM_IN, [at, 4]) > x(1):
                got.append('%x' % o.call(NEW, [max(1, o.call(ROOM_IN, [at, 4]) - x(1)), at, 4]))
            return ' '.join(got), [], False
        else:
            raise ValueError(verb)
        return nothing
