"""A world, a set of caves or a dungeon made ready (0x004AC000 and what it calls, src/game/common/kind_ready.cpp) on the
original's side of startup_run.py, after main; tests/objects/kind_ops.cpp runs ours. The objects are the test's own; the
files are the player's or 'jfile's (course_read.py), the save data 'bsave's, the engine singleton 'bsing's and its +0x25
'seng's. Numbers are hex.

  'yobj none|n [i]'        no object at 0x0070C8E0; or one made anew, each kind as 0x001BC1BC makes it, with n lists of place
                           flags (as 0x002E011C makes them) in its list, the i-th of them null (on the original's side the static initializer
                           0x005CAAD4 is run first, once)
  'ymap'                   Mapdata.byaml read into it (0x004AB7F0), the render task's heap current when there is one
  'ycount k n'             the kind k's count of rows (+0x00)
  'yroom none|k n'         no object at 0x00709DF8; or one in the room n of the kind k
  'ypart none|nop|noback|s k n'   its +0x14: none; one with no +0x138; one whose +0x138 leads nowhere; or one with the save
                           slot s chosen and the room k, n shown
  'ylive none|w'           no object at 0x0070B728; or one whose every word of flags is w
  'yfile s <flags> [<entries>]'   the save slot s's flags (0x80 bytes) and its entries (from entry 0 on)
  'ypass none|i [own]'     no StreetPass manager; or one in the pointer i (play, file select, staff roll) that only logs what
                           it is given; with 'own' one of the game's class, which takes the Shadow Links in
  'yjunk'                  the free block of 'jheap's heap filled with 0x5A
  'yready [j]'             0x004AC000, the render task's heap current ('rtask'), or 'jheap's
  'ygive k n'              0x0029BD88 for the room k, n on +0x14's +0x138
  'yrow k|none n'          the current kind: k, its current row its n-th (0x001BBF24)
  'yflag id bank value'    0x004AD9E8
  'yworld none|<actor>...' no object at 0x00706E20; or one with these actors: '-' (null), or <kind>:<+0x2D7>:<waits> with
                           the kind a (an actor), l (of the class 0x006F64F4, which listens) or g (a group, of the class
                           0x006F6314), and the waits <bank>.<id>.<bank>.<id>; a group's then :<listeners>:<waits>/<waits>...
                           (a listener '-' is null, and so is an entry)
  'yname k name'           the original only: a name put where 0x00120024 reads the kind k's (k below 0, before the 64), and a
                           kind made where 0x004AC000 takes it to be, before the object
  'yrooms'                 the rows at 0x00712978, after 'yobj'

What each answers: 'yready' and 'ygive' the whole state ('_state'), 'yready' with the heap's tree and that of the resources'
heap,  'yflag' the flag sets and who was told what.
"""
import struct

import arm_original

OPS = ('yobj', 'ymap', 'ycount', 'yroom', 'ypart', 'ylive', 'yfile', 'ypass', 'yjunk', 'yready', 'ygive', 'yrow', 'yflag',
       'yworld', 'yrooms', 'yname')
AT = arm_original.HEAP + 0x310000   # apart from the other modules' areas
OBJ, OBJ_SIZE = AT, 0x7740
KINDS, KIND_SIZE, ROW_SIZE = OBJ + 0x44, 0x16C, 0x20
LISTS, LIST_PTRS, MAX_LISTS = AT + 0x7800, AT + 0x7900, 8
GAME, PART, BACK, ROOM, LIVE = AT + 0x7A00, AT + 0x7B00, AT + 0x7D00, AT + 0x7E00, AT + 0x7F00
PASS, PASS_VT, LOG = AT + 0x8000, AT + 0x8020, AT + 0x8100   # the log: its next place, then its words
ACTOR_VTS, LISTENER_VT, SLOTS = AT + 0x9000, AT + 0x9100, AT + 0x9200
ACTORS, ACTOR_SIZE, MAX_ACTORS = AT + 0xA000, 0x800, 12
MAKE_KIND, READ_MAPDATA, READY, GIVE, ROW, FLAG = 0x001BC1BC, 0x004AB7F0, 0x004AC000, 0x0029BD88, 0x001BBF24, 0x004AD9E8
ROOMS_INIT, ROOMS, ROOM_COUNT = 0x005CAAD4, 0x00712978, 27
OBJ_PTR, GAME_PTR, LIVE_PTR, WORLD_PTR, SAVE = 0x0070C8E0, 0x00709DF8, 0x0070B728, 0x00706E20, 0x00711DE8
PASS_PTRS = (0x00709F30, 0x00709EC0, 0x0070A1A8)
WORLD = AT + 0x9400 - 0x3DBC0   # only its +0x3DBC0 (the first actor's place) and +0x3DBC8 (the end) are used
SET_HEAP, RESOURCE_ROOT = 0x0010983C, 0x00712538
NAMES, SAFE_STRING, NAME_TEXT = 0x00735044, 0x006F5988, AT + 0x9600   # the kinds' names, and a made-up one's text
SLOT_SIZE, FILES = 0x1604, 0x9CC
BUDGET = 400_000_000
# The stand-ins' code: the first stub slot free, then slot 0 for the two classes (whether the type asked for is it) and for
# neither, the listeners' four slots, and the StreetPass manager's.
FIRST_STUB = 32
CLASSES = {'a': 0, 'l': 0x006F64F4, 'g': 0x006F6314}
BX_LR = 0xE12FFF1E


class KindOps:
    def __init__(self, orig, heap_mgr_ptr):
        self.orig, self.hm = orig, heap_mgr_ptr

    def _in(self, heap, call):
        o = self.orig
        mgr = o.u32(self.hm)
        prev = o.call(SET_HEAP, [mgr, heap])
        call()
        o.call(SET_HEAP, [mgr, prev])

    def _w(self, at, *words):
        self.orig.o.write(at, struct.pack('<%dI' % len(words), *words))

    def _stubs(self):
        """The stand-ins' code and vtables."""
        o = self.orig.o
        for i, k in enumerate('alg'):   # r1 a type's object: its word is the class's
            self._w(ACTOR_VTS + 0x40 * i, o.stub([0xE5911000,                # ldr r1, [r1]
                                                  0xE59F200C,                # ldr r2, =the class
                                                  0xE1510002,                # cmp r1, r2
                                                  0x03A00001, 0x13A00000,    # moveq r0, #1; movne r0, #0
                                                  BX_LR, CLASSES[k]], slot=FIRST_STUB + i))
        for i in range(4):   # {the listener, the slot} logged
            self._w(LISTENER_VT + 0x48 + 4 * i,
                    o.stub([0xE59FC014,           # ldr ip, =LOG
                            0xE59C1000,           # ldr r1, [ip]
                            0xE4810004,           # str r0, [r1], #4
                            0xE3A02000 | i,       # mov r2, #i
                            0xE4812004,           # str r2, [r1], #4
                            0xE58C1000,           # str r1, [ip]
                            BX_LR, LOG], slot=FIRST_STUB + 4 + i))
        self._w(PASS_VT, o.stub([0xE59FC010, 0xE59C2000,   # ldr ip, =LOG; ldr r2, [ip]
                                 0xE4820004, 0xE4821004,   # str r0, [r2], #4; str r1, [r2], #4
                                 0xE58C2000, BX_LR, LOG], slot=FIRST_STUB + 8))
        self._w(LOG, LOG + 4)

    def _log(self):
        u = self.orig.u32
        out = []
        for at in range(LOG + 4, u(LOG), 8):
            who, what = u(at), u(at + 4)
            if PASS <= who < PASS + 12:
                out.append('p%x:%x' % ((who - PASS) // 4, what - u(SAVE) - FILES))
            else:
                i, part = divmod(who - ACTORS, ACTOR_SIZE)
                out.append('l%x%s:%x' % (i, '' if part == 0x320 else '.%x' % ((part - 0x700) // 4), what))
        self._w(LOG, LOG + 4)
        return ' '.join(out)

    def _words(self, at, n):
        return ','.join('%x' % self.orig.u32(at + 4 * i) for i in range(n))

    def _sets(self):
        """The flag sets: the object's own, the current row's word, the current kind's, and the live ones."""
        u = self.orig.u32
        kind = u(OBJ + 0x40)
        out = [self._words(OBJ + 0x76A4, 2)]
        if kind:
            out += ['%x' % u(u(kind + 0x10) + 0x1C) if u(kind + 0x10) else 'n', self._words(kind + 0x11C, 20)]
        if u(LIVE_PTR):
            out.append(self._words(LIVE + 0x48, 32))
        return ' '.join(out)

    def _made(self, at, size):
        """A counted list: its count, its address and its bytes ('0' when all are)."""
        o = self.orig
        count, p = o.u32(at), o.u32(at + 4)
        data = o.o.read(p, size * count) if p else b''
        return '%x@%x=%s' % (count, p, data.hex() if any(data) else '0')

    def _state(self):
        """The current kind, +0x7730, the stages' states, each list of place flags, the common model's resource, what the course
        gave the kind, the flag sets and the log."""
        u = self.orig.u32
        kind = u(OBJ + 0x40)
        out = ['k%x' % ((kind - KINDS) // KIND_SIZE) if kind else 'k-', '%x' % u(OBJ + 0x7730),
               self._made(OBJ + 0x769C, 0x38)]
        out += [self._made(LISTS + 0x10 * i + 4, 0xC) if u(LIST_PTRS + 4 * i) else 'n' for i in range(u(OBJ + 0x76AC))]
        out.append('b%x' % u(OBJ + 0x7728))
        if kind:
            floors = struct.unpack('<5h', self.orig.o.read(kind + 4, 10))
            out.append('%x:%s:%x:%x:%x:%x' % (u(kind), ','.join('%d' % f for f in floors), u(kind + 0xFC),
                                              u(kind + 0x100), u(kind + 0x104), u(kind + 0x114)))
        return ' '.join(out + [self._sets(), self._log()]).strip()

    def _waits(self, at, bank, text):
        """`text`'s two flags: the banks at `at` + `bank`, the ids two bytes on."""
        b0, i0, b1, i1 = (int(x, 16) for x in text.split('.'))
        self.orig.o.write(at + bank, struct.pack('<2B2H', b0, b1, i0, i1))

    def _world(self, words):
        o = self.orig
        slots = AT + 0x9500
        self._stubs()
        for i, word in enumerate(words):
            at = ACTORS + i * ACTOR_SIZE
            o.o.write(at, bytes(ACTOR_SIZE))
            o.put(slots + 4 * i, 0 if word == '-' else at)
            if word == '-':
                continue
            kind, passed, waits, *group = word.split(':')
            o.put(at, ACTOR_VTS + 0x40 * 'alg'.index(kind))
            o.o.write(at + 0x2D7, bytes([int(passed, 16)]))
            self._waits(at, 0x34, waits)
            if kind == 'l':
                o.put(at + 0x320, LISTENER_VT)
            if kind == 'g':
                entries = group[1].split('/') if group[1] else []
                self._w(at + 0x478, len(entries), len(entries), at + 0x620)
                for j, e in enumerate(entries):
                    record = at + 0x640 + 8 * j   # only its +0x30 to +0x35 are read
                    o.put(at + 0x620 + 4 * j, 0 if e == '-' else record - 0x30)
                    if e != '-':
                        self._waits(record - 0x30, 0x30, e)
                self._w(at + 0x610, len(group[0]), len(group[0]), at + 0x6E0)
                for j, c in enumerate(group[0]):
                    o.put(at + 0x700 + 4 * j, LISTENER_VT)
                    o.put(at + 0x6E0 + 4 * j, 0 if c == '-' else at + 0x700 + 4 * j)
        self._w(WORLD + 0x3DBC0, slots)
        self._w(WORLD + 0x3DBC8, slots + 4 * len(words))
        o.put(WORLD_PTR, WORLD)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        x = [int(s, 16) if all(c in '0123456789abcdef' for c in s) else None for s in w]
        if kind == 'yobj':
            if w[0] == 'none':
                o.put(OBJ_PTR, 0)
                return '-', [], False
            if not o.o.read(ROOMS + 0xA, 1)[0]:
                o.call(ROOMS_INIT, [])   # as the 3DS runs it before main
            o.o.write(OBJ, bytes(OBJ_SIZE))
            for k in range(0x40):
                o.call(MAKE_KIND, [KINDS + KIND_SIZE * k])
            o.put(OBJ + 0x7730, 1)
            for i in range(x[0]):
                self._w(LISTS + 0x10 * i, 0xFFFFFFFF, 0, 0)
                o.put(LIST_PTRS + 4 * i, 0 if len(x) > 1 and x[1] == i else LISTS + 0x10 * i)
            self._w(OBJ + 0x76AC, x[0], MAX_LISTS, LIST_PTRS)
            o.put(OBJ_PTR, OBJ)
            self._stubs()
        elif kind == 'ymap':
            self._in(o.render.heap or o.root(), lambda: o.call(READ_MAPDATA, [OBJ], budget=BUDGET))
        elif kind == 'ycount':
            o.put(KINDS + KIND_SIZE * x[0], x[1])
        elif kind == 'yroom':
            if w[0] == 'none':
                o.put(GAME_PTR, 0)
            else:
                part = o.u32(GAME + 0x14) if o.u32(GAME_PTR) else 0
                o.o.write(GAME, bytes(0x100))
                o.put(GAME + 0x14, part)
                o.o.write(GAME + 0x18, struct.pack('<B3xI', x[0], x[1]))
                o.put(GAME_PTR, GAME)
        elif kind == 'ypart':
            o.o.write(PART, bytes(0x200))
            o.put(GAME + 0x14, 0 if w[0] == 'none' else PART)
            o.put(PART + 0x138, 0 if w[0] == 'nop' else BACK)
            o.put(BACK, 0 if w[0] == 'noback' else PART)
            if len(w) > 1:
                o.o.write(PART + 0xE0, struct.pack('<B3xI', x[1], x[2]))
                o.put(PART + 0x13C, x[0])
        elif kind == 'ylive':
            o.o.write(LIVE, bytes(0x100))
            o.put(LIVE_PTR, 0 if w[0] == 'none' else LIVE)
            if w[0] != 'none':
                self._w(LIVE + 0x48, *[x[0]] * 32)
        elif kind == 'yfile':
            slot = o.u32(SAVE) + FILES + SLOT_SIZE * x[0]
            o.o.write(slot + 0x40, bytes.fromhex(w[1]))
            if len(w) > 2:
                o.o.write(slot + 0x560, bytes.fromhex(w[2]))
        elif kind == 'ypass':
            for i, p in enumerate(PASS_PTRS):
                self._w(PASS + 4 * i, PASS_VT)
                if w[0] == 'none':
                    o.put(p, 0)
                elif x[0] == i:
                    o.put(p, PASS + 4 * i)
                    if len(w) > 1:   # the class of the file select's, whose vtable is 0x006DAF94
                        o.put(PASS + 4 * i, 0x006DAF94)
        elif kind == 'yjunk':
            block = o.u32(o.course.heap + 0x7C)
            o.o.write(block + 0x10, b'\x5A' * o.u32(block + 8))
        elif kind == 'yready':
            heap = o.course.heap if w else o.render.heap
            self._in(heap, lambda: o.call(READY, [OBJ], budget=BUDGET))
            return self._state(), [heap, o.u32(o.u32(RESOURCE_ROOT) + 0x1FA8)], False
        elif kind == 'ygive':
            o.o.write(ROOM, struct.pack('<B3xI', x[0], x[1]))
            o.call(GIVE, [o.u32(PART + 0x138), ROOM])
            return self._state(), [], False
        elif kind == 'yrow':
            o.put(OBJ + 0x40, 0 if w[0] == 'none' else KINDS + KIND_SIZE * x[0])
            if w[0] != 'none':
                o.call(ROW, [KINDS + KIND_SIZE * x[0], x[1]])
        elif kind == 'yflag':
            o.call(FLAG, [OBJ, x[0], x[1], x[2]])
            return (self._sets() + ' ' + self._log()).strip(), [], False
        elif kind == 'yworld':
            if w[:1] == ['none']:
                o.put(WORLD_PTR, 0)
            else:
                self._world(w)
        elif kind == 'yname':
            k = x[0] - 0x100
            o.call(MAKE_KIND, [KINDS + KIND_SIZE * k])
            o.o.write(NAME_TEXT, w[1].encode() + b'\0')
            self._w(NAMES + 8 * k, SAFE_STRING, NAME_TEXT)
        elif kind == 'yrooms':
            rows = []
            for i in range(ROOM_COUNT):
                r = o.o.read(ROOMS + 0x34 * i, 0x34)
                rows.append('%d.%d.%d.%d:' % struct.unpack('<b3xihB', r[:11]) +
                            ','.join('%d' % v for v in struct.unpack('<10H5i', r[0xC:])))
            return ' '.join(rows), [], False
        return '-', [], False
