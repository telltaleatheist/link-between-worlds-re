"""A place coming into being (src/game/common/stage_made.cpp) on the original's side of startup_run.py; tests/objects/stage_made_ops.cpp runs
ours. The world is world_kind_read.py's, with a kind of place made ready. One op, 'sm' and a verb; numbers are hex, floats their bits.

  on              0x002761A0, which reads the place's file, answered from here on (give) or run (real); Link's object
                  is the test's own, his state 0, with three models that note the number the lights give them
  room k n e      the world's room: its kind, number and entrance
  make            0x004ABA98 with that heap current, its free memory clear: how the loader found things, then the map's entrance
                  (+0x10 to +0x38), stages, names, origin and ring, the place to come back to, and the stage object whole
  give e [n w*9]..  the loader, when it is asked, leaves the entrance e ('-': as it was) and these nine words in each entrance n, and in the entrance 7 its name
  real            the loader runs, whole. 'make' then has with the stage its rails, its spare records, the camera's areas, the
                  collision's list of rooms and the actors queued, in order, then each one made at once ('makers'), the queue empty again, the numbers of Link's models and
                  the three marks of what the menus keep for StreetPass's Links (0x007142C8's +0x12C, the test's own when there is none)
  makers          every kind of actor's maker answered: it is told of (kind, number, serial, room, its heap) and makes none
  sky n           the map's +0x7ABE; 'screens n' the framework's +0x168; 'queue' and
                  'crowd k' 0x0027B7B4 on the world's room and 0x0027AE1C, as 'make' answers them
  light           0x0027170C on the world's room with that heap current, as the game does before the stage is loaded; 0x002738C0 first when
                  a place has its light, as 'empty' does
  heap n          a name for the entrance 7, then a heap of n bytes in the heap of the stage's task, as the game makes the two halves of its memory
  empty           all that heap holds given back, the stages in it taken down, as the game empties its halves of the memory
  forget          the map's pointers into a heap that is gone null, but for the older stage's, which the stages clear as they go
  visit k n       0x004AC884: the ring, the states and the lists of place flags; 'ring m f c v v' the ring's words, 'mark' each state and
                  each place marked, 'rows n' how many states there are said to be
  origin name|none|same|out   0x0052A0A0 on the current kind: for an empty name, for the first one's own text, or with nowhere to put it
  row n           0x001BBF24: which row is the current one
  far id here left   0x005821DC on those maps
  maps [h low id shown]..  the actors of the table while the next place is made: h 0 none, 1 a map of the field, 2 one of another kind, 3 one with no
                  model. 'maps' alone: whether each is shown and its slot is leaving, and the table as it was
  link v          Link's state, and the actors' +0x3DBE4's +0x30 set to 7
  near here left  those two maps' numbers
  kept w*5 b      the place kept (+0x770C on), and whether it is (+0x7ABD)
  bare k          the kind k's rows gone
  gone x          a pointer (GONE) null
"""
import struct
import zlib

import actor_make
import stage_read

OPS = ('sm',)
AT = 0x2D080000   # this module's own memory
LINK, PART, TABLE, PROFILE, OTHER, ROOM, TEXT, WORDS, OUT, HALF = (AT + a for a in (0, 0x100, 0x200, 0x300, 0x600, 0x900, 0x920, 0x940, 0xA00, 0xA20))
ACTORS, ACTOR, MODELS, MODEL, SLOTS = AT + 0x1000, 0x600, AT + 0x5000, 0x200, AT + 0x7000
PLAYER, HIS, INSTANCES = AT + 0x4000, AT + 0x4700, AT + 0x4800   # Link himself, what leads to his models, and the three
MAKE, LOAD, SKY, CROWD, MAKER_CALL = 0x004ABA98, 0x002761A0, 0x0027B7B4, 0x0027AE1C, 0x004C4A70
PREPARE_LIGHT, DROP_LIGHT, ASSETS = 0x0027170C, 0x002738C0, 0x0070BC60
LINKS_PTR, COLLISION_PTR = 0x007142C8, 0x00709D28
ENGINE, LIGHTS, AREAS, EMPTY_AREAS = 0x00712468, 0x0070BB18, 0x00708974, 0x00394794
RAIL_LIST, SPARE, SPARES = 0x15B4C, 0x61C, 0x40
VISIT, ORIGIN, ROW, FAR = 0x004AC884, 0x0052A0A0, 0x001BBF24, 0x005821DC
WORLD, MAP, ACTORS_PTR, LINK_PTR, ROOT, SAFE_STRING = 0x00709DF8, 0x0070C8E0, 0x00706E20, 0x0070FB60, 0x00712538, 0x006F5988
SET_HEAP, MAKE_HEAP = 0x0010983C, 0x0010B954
MAP_FIELD = 0x15B
NAMED = 7   # the entrance that is given a name
GONE = {'world': lambda u: WORLD, 'link': lambda u: LINK_PTR, 'actors': lambda u: ACTORS_PTR, 'lists': lambda u: u(ACTORS_PTR) + 0x3DBE4,
        'kind': lambda u: u(MAP) + 0x40, 'states': lambda u: u(MAP) + 0x76A0, 'root': lambda u: ROOT, 'map': lambda u: MAP, 'engine': lambda u: ENGINE,
        'framework': lambda u: u(ENGINE) + 0x1C, 'lights': lambda u: LIGHTS, 'areas': lambda u: AREAS}
FREE_ALL = 0x28   # a heap's slot
BUDGET = 400_000_000


class StageMadeOps:
    def __init__(self, orig):
        self.orig, self.real, self.given, self.entry, self.log = orig, False, ('-', []), None, []
        self.makers, self.asked, self.lit = False, [], False
        self.table, self.maps, self.states, self.heap, self.half, self.door = None, 0, 0, 0, 0, 0

    # --- the loader ---
    def _load(self, uc, pc, size, user):
        o, A = self.orig, self.orig.A
        u, read = o.u32, o.o.read
        stage, number = o.reg(0), o.reg(1)
        m = u(MAP)
        self.log.append(','.join('%x' % v for v in (stage, u(number), u(m + 0x38), u(m + 0x3C), self.heap, *struct.unpack('<3I', read(m + 0x5B44, 12)))))
        regs = [A.UC_ARM_REG_R4 + i for i in range(8)] + [A.UC_ARM_REG_SP]
        self.entry = stage, number, [(r, uc.reg_read(r)) for r in regs], uc.reg_read(A.UC_ARM_REG_LR)
        if self.real:
            self.entry = None
        else:
            self._leave(uc)

    def _heap(self, uc, pc, size, user):
        self.heap = self.orig.reg(1)

    def _maker(self, uc, pc, size, user):
        """An actor's maker, in the place of the call: told of, and none made."""
        o = self.orig
        if not self.makers:
            return
        at = o.reg(0)
        unique, serial, room = struct.unpack('<HH', o.o.read(at + 0x54, 4)) + struct.unpack('<H', o.o.read(at + 0x50, 2))
        self.asked.append('%x.%x.%x.%x@%x' % (o.u32(o.u32(at) + 8), unique, serial, room, self.heap_now()))
        uc.reg_write(o.A.UC_ARM_REG_R0, 0)
        uc.reg_write(o.A.UC_ARM_REG_PC, pc + 4)

    def heap_now(self):
        """The heap that is current: the last one the actors' object made."""
        return self.heap

    def _things(self):
        """What the actors' object was asked for: those made at once, how many queued, and the blocks of the queue's records."""
        o = self.orig
        u = o.u32
        actors = u(ACTORS_PTR)
        ring, most, first, count = struct.unpack('<4I', o.o.read(actors + 0x28, 0x10))
        pieces = []
        for i in range(count):
            o.stage.record(ring + stage_read.RECORD_SIZE * ((first + i) % most), pieces)
        asked, self.asked = self.asked, []
        o.o.write(actors + 0x30, bytes(8))
        o.o.write(ring, self.ring)
        return '%s;%x,%x,%x' % (' '.join(asked), count, o.u8(u(MAP) + 0x7ABE), u(u(u(ENGINE) + 0x1C) + 0x168)), pieces

    def _leave(self, uc):
        """Out of the loader from wherever it is, its answers given."""
        o, A = self.orig, self.orig.A
        (stage, number, saved, back), self.entry = self.entry, None
        entrance, places = self.given
        at = lambda n: stage + stage_read.ENTRANCES + stage_read.ENTRANCE_SIZE * n
        if stage:
            for n, w in places:
                o.o.write(at(n), struct.pack('<10I', *w, self.door if n == NAMED else 0))
        if entrance != '-':
            o.put(number, int(entrance, 16) & 0xFFFFFFFF)
        for r, v in saved:
            uc.reg_write(r, v)
        uc.reg_write(A.UC_ARM_REG_PC, back)

    # --- the state ---
    def _ring(self):
        o = self.orig
        m = o.u32(MAP)
        most, first, count, *seen = struct.unpack('<5I', o.o.read(m + 0x7688, 20))
        return '%x,%x,%x:%x,%x' % (most, first, count, *seen)

    def _marks(self):
        o = self.orig
        u, read = o.u32, o.o.read
        m = u(MAP)
        n = self.states
        out = ['%x' % zlib.crc32(read(u(m + 0x76A0) + 0x38 * i, 0x38)) for i in range(n)] if u(m + 0x76A0) else []
        for i in range(u(m + 0x76AC)):
            count, flags = struct.unpack('<2I', read(u(m + 0x76B8 + 4 * i) + 4, 8))
            out.append(read(flags, 12 * count).hex())
        return ' '.join(out)

    def _text(self, at):
        out = b''
        while not out.endswith(b'\0'):
            out += self.orig.o.read(at + len(out), 1)
        return out[:-1].hex()

    def _map(self):
        o = self.orig
        u, read = o.u32, o.o.read
        m = u(MAP)
        names = '/'.join(self._text(u(m + 0x5B5C + 8 * i)) for i in range(3))
        world = u(WORLD)
        back = bytes(read(world + 0x24, 12)) if world else bytes(12)
        lists = u(u(ACTORS_PTR) + 0x3DBE4) if u(ACTORS_PTR) else 0
        return '%s|%s|%x,%x|%s|%s|%s|%s,%x|%x' % (
            bytes(read(m + 0x10, 0x28)).hex(), bytes(read(m + 0x38, 8)).hex(), u(m + 0x5B50), u(m + 0x5B54), bytes(read(m + 0x5B44, 12)).hex(), names, self._ring(),
            back[:1].hex() + back[4:11].hex(), o.u8(m + 0x7ABD), u(lists + 0x30) & 0xFFFF if lists else 0)

    def _shown(self):
        o = self.orig
        out = ['%x,%x' % (o.u8(MODELS + MODEL * i + 0x30), o.u8(SLOTS + 8 * i + 4)) for i in range(self.maps)]
        if self.table:
            at = o.u32(ACTORS_PTR) + 0x3DBC0
            o.put(at, self.table[0])
            o.put(at + 8, self.table[1])
        self.table, self.maps = None, 0
        return ' '.join(out)

    def _dark(self):
        if self.lit:
            self.orig.call(DROP_LIGHT, [self.orig.u32(ASSETS), 0], budget=BUDGET)
        self.lit = False

    # --- the ops ---
    def _on(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.map(AT, 0x8000)
        o.o.write(AT, bytes(0x8000))
        for at, hook in ((LOAD, self._load), (MAKER_CALL, self._maker), (SET_HEAP, self._heap)):
            o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, hook, None, at, at))
        o.uc.ctl_flush_tb()
        o.put(PROFILE + 8, MAP_FIELD)
        o.put(OTHER + 8, MAP_FIELD + 1)
        o.put(LINK + 0x14, PART)
        o.put(LINK + 0x10, PLAYER)
        states, model, moves, flat, effect = (HIS + a for a in (0, 0x10, 0x30, 0x60, 0x80))
        for at, to in ((PLAYER + 0x600, model), (PLAYER + 0x604, moves), (PLAYER + 0x630, effect), (moves + 0x28, flat), (model + 0x10, INSTANCES),
                       (flat + 8, INSTANCES + MODEL), (effect + 4, INSTANCES + 2 * MODEL), *((INSTANCES + MODEL * i + 0x20, states) for i in range(3))):
            o.put(at, to)
        o.put(LINK_PTR, LINK)
        if not o.u32(o.u32(LINKS_PTR) + 0x12C):
            o.put(o.u32(LINKS_PTR) + 0x12C, INSTANCES + 3 * MODEL)
        self.states = o.u32(o.u32(MAP) + 0x769C)
        at, most = struct.unpack('<2I', o.o.read(o.u32(ACTORS_PTR) + 0x28, 8))
        self.ring = bytes(o.o.read(at, stage_read.RECORD_SIZE * most))   # as nothing has been queued

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        m = u(MAP)
        if verb == 'on':
            self._on()
            return nothing
        if verb == 'room':
            write(u(WORLD) + 0x18, struct.pack('<B3xIH2x', x(0) & 0xFF, x(1), x(2) & 0xFFFF))
            return nothing
        if verb == 'make':
            heap = self.half
            o.world._clear_free(heap)
            self.states = u(m + 0x769C)
            o.world_kind._in(heap, lambda: o.call(MAKE, [m], budget=BUDGET))
            put(stage_read.OBJECT + 0x38, u(m + 0x38))
            stage = u(m + 0x38)
            log, self.log = self.log, []
            answer = '%s;%s' % (' '.join(log), self._map())
            if self.real:
                things, pieces = self._things()
                links = u(LINKS_PTR) + 0x12C
                answer += ';%s;%s' % (things, ','.join(['%x' % u(INSTANCES + MODEL * i + 0x15C) for i in range(3)] + ['%x%x%x' % tuple(o.o.read(u(links) + 0x10, 3))]))
                write(u(links) + 0x10, bytes(3))
                block = u(stage + SPARE + 0x10)
                pieces += o.stage.rails(stage + RAIL_LIST)[1:]   # the list's own words are the stage's
                pieces += [(block + stage_read.RECORD_SIZE * i, bytes(o.o.read(block + stage_read.RECORD_SIZE * i, 4))) for i in range(SPARES if block else 0)]
                pieces += o.cameras.pieces()
                mgr = u(COLLISION_PTR)
                pieces += [(mgr + at, bytes(o.o.read(mgr + at, size))) for at, size in ((0x114, 8), (0xBF3C, 12))]
                o.bl = o.stage._stage() + ' ' + o.course._whole(pieces)
            else:
                o.bl = o.stage._stage()
            return answer, [heap], False
        if verb in ('queue', 'crowd'):
            heap = self.half
            o.world._clear_free(heap)
            args = [SKY, [u(WORLD) + 0x18]] if verb == 'queue' else [CROWD, [x(0) - ((x(0) & 0x80) << 1) & 0xFFFFFFFF]]
            o.world_kind._in(heap, lambda: o.call(*args, budget=BUDGET))
            answer, pieces = self._things()
            o.bl = o.course._whole(pieces)
            return answer, [heap], False
        if verb == 'give':
            self.real = False
            self.given = w[0], [(int(w[i], 16), [int(v, 16) for v in w[i + 1:i + 10]]) for i in range(1, len(w), 10)]
        elif verb == 'light':
            self._dark()
            self.lit = True
            o.world_kind._in(self.half, lambda: o.call(PREPARE_LIGHT, [u(ASSETS), u(WORLD) + 0x18], budget=BUDGET))
        elif verb == 'empty':
            self._dark()
            o.call(u(u(self.half) + FREE_ALL), [self.half], budget=BUDGET)
            o.call(EMPTY_AREAS, [u(AREAS)])
        elif verb == 'heap':
            stage = u(u(u(u(WORLD) + 0x10) + 0xBC) + 0x44)
            write(TEXT, struct.pack('<2I', SAFE_STRING, HALF))
            write(HALF, b'Half\0')   # the heap keeps the pointer
            o.world._clear_free(stage)
            self.door = o.world_kind._in(stage, lambda: o.call(stage_read.MAKE_TEXT, [o.call(stage_read.NEW, [0xC]), 0, TEXT]))
            self.half = o.call(MAKE_HEAP, [x(0), TEXT, stage, 1, 0])
            return '%x' % self.half, [], False
        elif verb == 'real':
            self.real, self.given = True, ('-', [])
        elif verb == 'makers':
            self.makers = True
            for i in range(stage_read.ACTOR_COUNT):   # one the actors' helper knows, never reached
                put(u(stage_read.PROFILES + 4 * i) + 4, actor_make.CODE)
        elif verb == 'sky':
            write(m + 0x7ABE, bytes([x(0)]))
        elif verb == 'screens':
            put(u(u(ENGINE) + 0x1C) + 0x168, x(0))
        elif verb == 'forget':
            for at in (0x34, 0x38, 0x7728, 0x772C):
                put(m + at, 0)
        elif verb == 'ring':
            write(m + 0x7688, struct.pack('<5I', *(x(i) & 0xFFFFFFFF for i in range(5))))
        elif verb == 'mark':
            self.states = u(m + 0x769C)
            write(u(m + 0x76A0), struct.pack('<%dI' % (14 * self.states), *range(1, 14 * self.states + 1)))
            for i in range(u(m + 0x76AC)):
                count, flags = struct.unpack('<2I', o.o.read(u(m + 0x76B8 + 4 * i) + 4, 8))
                write(flags, struct.pack('<%dI' % (3 * count), *range(0x100 * i + 1, 0x100 * i + 3 * count + 1)))
        elif verb == 'rows':
            put(m + 0x769C, x(0))
        elif verb == 'visit':
            write(ROOM, struct.pack('<B3xI4x', x(0) & 0xFF, x(1)))
            o.call(VISIT, [m, ROOM])
            return '%s;%s' % (self._ring(), self._marks()), [], False
        elif verb == 'origin':
            write(WORDS, b'\xAA' * 0x80)
            write(WORDS, (w[0] if w[0] not in ('none', 'out') else '').encode() + b'\0')
            write(TEXT, struct.pack('<2I', SAFE_STRING, WORDS))
            if w[0] == 'same':
                put(TEXT + 4, u(u(u(m + 0x40) + 0xF0) + 0x14))
            write(OUT, b'\xAA' * 16)
            o.call(ORIGIN, [u(m + 0x40), 0 if w[0] == 'out' else OUT, TEXT])
            return bytes(o.o.read(OUT, 16)).hex(), [], False
        elif verb == 'row':
            k = u(m + 0x40)
            o.call(ROW, [k, x(0)])
            return '%x' % ((u(k + 0x10) - u(k + 0xEC)) // 0x20), [], False
        elif verb == 'far':
            if m:
                write(m + 0x7704, struct.pack('<2I', x(1), x(2)))
            return '%x' % o.call(FAR, [m, x(0)]), [], False
        elif verb == 'near':
            write(m + 0x7704, struct.pack('<2I', x(0), x(1)))
        elif verb == 'maps':
            if not w:
                return self._shown(), [], False
            self.maps = len(w) // 4
            at = u(ACTORS_PTR) + 0x3DBC0
            self.table = u(at), u(at + 8)
            for i in range(self.maps):
                how, far, number, shown = (x(4 * i + j) for j in range(4))
                a, model, slot = ACTORS + ACTOR * i, MODELS + MODEL * i, SLOTS + 8 * i
                write(a, bytes(ACTOR))
                write(model, bytes(MODEL))
                put(a + 0x2D0, OTHER if how == 2 else PROFILE)
                put(a + 0x530, 0 if how == 3 else model)
                put(a + 0x560, number)
                write(a + 0x564, bytes([far]))
                write(model + 0x30, bytes([shown]))
                put(model + 0x4C, slot)
                put(model + 0x164, 0x3E)
                write(slot, struct.pack('<2I', model, 0))
                put(TABLE + 4 * i, a if how else 0)
            put(at, TABLE)
            put(at + 8, TABLE + 4 * self.maps)
        elif verb == 'link':
            write(PART + 0x42, struct.pack('<H', x(0) & 0xFFFF))
            write(u(u(ACTORS_PTR) + 0x3DBE4) + 0x30, struct.pack('<H', 7))
        elif verb == 'kept':
            write(m + 0x770C, struct.pack('<5I', *(x(i) for i in range(5))))
            write(m + 0x7ABD, bytes([x(5)]))
        elif verb == 'bare':
            put(m + 0x44 + 0x16C * x(0) + 0xE8, 0)
            put(m + 0x44 + 0x16C * x(0) + 0xEC, 0)
        elif verb == 'gone':
            put(GONE[w[0]](u), 0)
        else:
            raise ValueError(verb)
        return nothing
