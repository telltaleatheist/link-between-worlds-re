"""The end of a way in (WayInEvent::arrived), what the other rooms do then and the interface's map of a dungeon
(src/game/common/way_in_event.cpp, stage_object.cpp, dungeon_map.cpp), on the original's side of startup_run.py, after main;
tests/objects/way_in_over_ops.cpp runs ours. The event is way_in.py's, the stage stage_read.py's. Numbers are hex.

  'ovarrive n'             0x002FD11C on the event with the flag n: its answer
  'ovleave f'              0x00276ED4 on the stage, with the flag f
  'ovthere i v'            the byte +0x3FE of the room i ('all': of every room)
  'ovstate i c p n f'      the room i's state c, the one before p, its frames n and its +0x3F8 f
  'ovexit i s p|v|0|n'     the room i then has a handler for leaving the state s: plain, by its table, the table's first (it takes
                           the room out of the collision's list), or none
  'oventer i s p|v|0|n'    the same for entering it
  'ovlog i n'              its changes are logged, with n names
  'ovlast r'               the room Link was in before
  'ovrooms n'              the stage's count of rooms
  'ovfloor i a b'          the numbers 1 and 2 of the room i's entry
  'ovword i k v'           the word k of the stage's entrance i
  'ovkind k v'             the place's kind, and the world's +0x61
  'ovworld k|none'         a world of the test's own with that kind of place, or none
  'ovfloors a b|none'      the current kind of place with these two numbers of floors (+0x04, +0x06), or no kind
  'ovhold m h|none'        Link's number m among the actors, and the number h at his +0x2C ('none': nothing there); a Link of the
                           test's own when there is none. 'ovhold gone': there is no Link
  'ovcrowd a..'            the actors' table, with these: class.kind.serial.room.c0.arg3.number, '-' an empty place, '*' after it:
                           gone already. class: a an actor of the base, m of 0x006F64F4, h of 0x007260D0, g of 0x006F6314
                           with no members, G with one, H with three, N with two and the second missing, D with one and no list
  'ovview i'               0x001E536C on the group at the crowd's place i: whether it is in view
  'ovbusy q f'             the actors' queue then counts q, and their new ones f
  'ovtake r'               0x0027B0A8: the things of the room r told that it goes
  'ovfloorgone n'          0x0027B078: every actor told of the floor n
  'ovfill r'               0x0027A3A8: the room r's things made
  'ovto i s'               0x0065888C on the room i's machine to the state s
  'ovstep'                 0x002771F4: a frame of the stage's rooms
  'ovfind u k'             0x0052FBDC: the actor of the number u, the first k of them passed over
  'ovserial i s'           the stage's i-th kept entry given the serial s
  'ovmap f o'              the interface's map, its floor f, no picture yet, its two covers clear; o 1: it is open, 0: another
                           part is, 'none': there is no map
  'ovpic i f r c s|none|=j'  its picture i: the floor, the room, whether it covers one, and its pixels, drawn from s or the
                           picture j's
  'ovclips a.b ...|none|empty'   the "CLP" of the kind of place, a the floor and b the room of each
  'ovseen w0 .. w3'        the bits of those seen; 'ovseen none': there is no current kind
  'ovput k v ...'          the map's 'last', 'floor', 'file', 'count0', 'count1' (what a cover is made of), 'most0', 'most1',
                           'dirty' (its material's +0x9E); 'pixels0', 'pixels1', 'pane', 'material', 'maps': gone
  'ovchanged'              0x0051B20C on the interface
  'ovcover none|i,j.. f'   0x00468030 with no list, or one of those clips, for the floor f
  'ovlist none|m f'        0x00582178 with a list with room for m, for the floor f: its answer and the list
"""
import struct
import zlib

import arm_original
import actor_make
import stage_read
from way_in import ACTORS, EVENT, PART80, UI_PTR

OPS = ('ovarrive', 'ovleave', 'ovthere', 'ovstate', 'ovexit', 'oventer', 'ovlog', 'ovlast', 'ovrooms', 'ovfloor', 'ovword', 'ovkind', 'ovmap',
       'ovpic', 'ovclips', 'ovseen', 'ovput', 'ovchanged', 'ovcover', 'ovlist', 'ovworld', 'ovfloors', 'ovhold', 'ovcrowd', 'ovbusy', 'ovtake',
       'ovfloorgone', 'ovfill', 'ovto', 'ovstep', 'ovfind', 'ovserial', 'ovview')
AT = arm_original.HEAP + 0x3EE000   # after world_step.py's
CODE, TABLE, MAP, PICTURES, CLIPS, LIST, PANE, MATERIAL, MAPS = (AT + a for a in (0, 0x40, 0x100, 0x600, 0xE00, 0x1400, 0x1600, 0x1700, 0x1800))
ARRIVED, LEAVE, CHANGED, COVER, SEEN = 0x002FD11C, 0x00276ED4, 0x0051B20C, 0x00468030, 0x00582178
TEXMAP, PICTURE_VT = 0x00404FBC, 0x006F00EC
# The crowd's actors, their table, a world, a Link and his Player, the word at his +0x2C: in an area of their own.
CROWD_AT, CROWD_SIZE = 0x2B800000, 0x6000
CROWD, CROWD_TABLE, CROWD_WORLD, CROWD_LINK, CROWD_PLAYER, HELD = (CROWD_AT + a for a in (0, 0x5000, 0x5100, 0x5400, 0x5500, 0x5B00))
CROWD_ACTOR, CROWD_MOST = 0x800, 8
# The groups' lists of members and the members, in the same area: their vtable's slot +0x58 is what they are told by
MEMBER_LIST, MEMBER, MEMBER_VTABLE, TOLD = (CROWD_AT + a for a in (0x5C00, 0x5D00, 0x5F00, 0x5F80))
# The vtables of one class of each: the actor's, and that of its part at +0x320 (none for the base).
CLASSES = {'a': (0x006ED844, 0), 'm': (0x006C7D70, 0x006C7DC4), 'h': (0x006C73C0, 0x006C7438), 'g': (0x006C8A1C, 0x006C8A90),
           'G': (0x006C8A1C, 0x006C8A90),
           'H': (0x006C8A1C, 0x006C8A90), 'N': (0x006C8A1C, 0x006C8A90), 'D': (0x006C8A1C, 0x006C8A90)}
# A group's members, by class: how many, and which of them are there
MEMBERS = {'G': (1,), 'H': (1, 1, 1), 'N': (1, 0), 'D': (1,)}
TAKE, FLOOR_GONE, FILL, CHANGE_STATE, STEP_ROOMS = 0x0027B0A8, 0x0027B078, 0x0027A3A8, 0x0065888C, 0x002771F4
HELD_GONE, IN_VIEW = 0x001E48F4, 0x001E536C
ACTORS_PTR, LINK_PTR = 0x00706E20, 0x0070FB60
WORLD_PTR, MAP_PTR = 0x00709DF8, 0x0070C8E0
OBJECT, ROOMS, ROOM_SIZE = stage_read.OBJECT, stage_read.ROOMS, stage_read.ROOM_SIZE
KIND = OBJECT + 0x44
COVER_BYTES, COVERS, SLOT = 0x8000, 0x21C, 0x110
BUDGET = 40_000_000
M = 0xFFFFFFFF


def pixels(seed):
    out = []
    for k in range(COVER_BYTES // 4):
        v = (seed * 0x9E3779B1 + k * 0x85EBCA6B) & M
        v ^= v >> 15
        v = v * 0x85EBCA77 & M
        v ^= v >> 13
        out.append(v & (v >> 7))
    return struct.pack('<%dI' % len(out), *out)


class WayInOverOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.pictures, self.there, self.crowd = [], False, []
        for at, call in ((CODE, self._handler), (CODE + 4, self._handler), (HELD_GONE, self._held_gone), (TOLD, self._member)):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, call, None, at, at))

    # --- what is told ---
    def _room_of(self, at):
        return (at - self.orig.u32(OBJECT + 0x38) - ROOMS) // ROOM_SIZE

    def _handler(self, uc, pc, size, user):
        o = self.orig
        state = o.o.read(o.reg(0) + 0x2E4, 2)
        self._tell(('leave,%x,%x,%x' % (self._room_of(o.reg(0)), state[0], o.reg(1) & 0xFF)) if pc == CODE else
                   'enter,%x,%x,%x' % (self._room_of(o.reg(0)), state[0], state[1]))

    def _tell(self, line):
        self.orig.way_in.log.append(line)

    def _held_gone(self, uc, pc, size, user):
        at = self.orig.reg(0) - CROWD
        if 0 <= at < CROWD_ACTOR * CROWD_MOST:   # the slot is empty, and others' too
            self._tell('held,%x' % (at // CROWD_ACTOR))

    def _member(self, uc, pc, size, user):
        at = (self.orig.reg(0) - MEMBER) // 0x10
        self._tell('told,%x,%x,%x' % (at // 3, at % 3, self.orig.reg(1) & 0xFF))

    # --- what is compared ---
    def _state(self):
        o = self.orig
        u, read = o.u32, o.o.read
        out = []
        stage = u(OBJECT + 0x38)
        if u(MAP_PTR) and stage:
            for i in range(u(stage + 0x15B3C)):
                r = stage + ROOMS + ROOM_SIZE * i
                c, p = read(r + 0x2E4, 2)
                out.append('%x,%x,%x,%x,%x' % (u(r + 0x2E0), c, p, u(r + 0x3F8), read(r + 0x3FE, 1)[0]))
            ring = struct.unpack('<4I', read(OBJECT + 0x7684, 16))
            out.append('v' + ','.join('%x' % v for v in ring[1:] + (struct.unpack('<4I', read(ring[0], 16)) if ring[0] else ())))
        if self.there:
            out.append('m%x,%x' % (u(MAP + 0x43C), read(MAP + 0x12B, 1)[0]))
            for i in (0, 1):
                c = MAP + COVERS + SLOT * i
                n = u(c + 4)
                made = [self._name(v) for v in struct.unpack('<%dI' % min(n, 0x40), read(c + 0x10, 4 * min(n, 0x40)))]
                out.append('%x,%s,%x' % (n, '.'.join(made), zlib.crc32(read(u(c), COVER_BYTES)) if u(c) else 0))
            out.append(read(MAPS, 0x20).hex() + ',%x' % read(MATERIAL + 0x9E, 1)[0])
        read8 = lambda at: read(at, 1)[0]
        for i, c in enumerate(self.crowd):
            at = CROWD + CROWD_ACTOR * i
            if c:
                out.append('%x:%x,%s' % (i, read8(at + 0x2D7), '%x' % read8(at + 0x35E) if c in 'mhgGHND' else '-'))
        return ';'.join(out)

    def _name(self, at):
        return next(('%x' % i for i, p in enumerate(self.pictures) if p == at), '?') if at else '0'

    def _run(self, at, *args, answer=False):
        got, heaps, more = self.orig.way_in._run(at, *args, answer=answer, budget=BUDGET)
        return got + '#' + self._state(), heaps, more

    def _block(self, data):
        o = self.orig
        at = o.course._in_heap(lambda: o.call(stage_read.NEW, [COVER_BYTES]))
        o.o.write(at, data)
        return at

    def _list(self, most):
        o = self.orig
        o.o.write(LIST, struct.pack('<3I', 0x55, most, LIST + 0x10) + b'\x77' * 0x110)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        put, write, u = o.put, o.o.write, o.u32
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        stage = u(OBJECT + 0x38)
        room = lambda i: stage + ROOMS + ROOM_SIZE * i
        if kind == 'ovarrive':
            return self._run(ARRIVED, EVENT, x(0), answer=True)
        if kind == 'ovleave':
            return self._run(LEAVE, stage, x(0))
        if kind == 'ovthere':
            for i in range(0x40) if w[0] == 'all' else [x(0)]:
                write(room(i) + 0x3FE, bytes([x(1)]))
            return nothing
        if kind == 'ovstate':
            write(room(x(0)) + 0x2E0, struct.pack('<I2B', x(3), x(1), x(2)))
            put(room(x(0)) + 0x3F8, x(4))
            return nothing
        if kind in ('ovexit', 'oventer'):
            k = 0 if kind == 'ovexit' else 1
            write(CODE, struct.pack('<2I', 0xE12FFF1E, 0xE12FFF1E))   # bx lr
            write(TABLE, struct.pack('<2I', CODE, CODE + 4))
            entry = {'p': (CODE + 4 * k, 0), 'v': ((TABLE + 4 * k - stage_read.ROOM_VTABLE) & M, 1), '0': (0, 1), 'n': (0, 0)}[w[2]]
            write(u(room(x(0)) + (0x300 if k == 0 else 0x2F8)) + 8 * x(1), struct.pack('<2I', *entry))
            return nothing
        if kind == 'ovlog':
            put(room(x(0)) + 0x2E8, x(1))
            put(room(x(0)) + 0x2F0, OBJECT)
            return nothing
        if kind == 'ovlast':
            write(stage + 0x15B42, struct.pack('<H', x(0)))
            return nothing
        if kind == 'ovrooms':
            put(stage + 0x15B3C, x(0))
            return nothing
        if kind == 'ovfloor':
            write(room(x(0)) + 0x46, struct.pack('<2H', x(1), x(2)))
            return nothing
        if kind == 'ovword':
            put(stage + stage_read.ENTRANCES + stage_read.ENTRANCE_SIZE * x(0) + 4 * x(1), x(2))
            return nothing
        if kind == 'ovkind':
            write(u(WORLD_PTR) + 0x18, bytes([x(0)]))
            write(u(WORLD_PTR) + 0x61, bytes([x(1)]))
            return nothing
        if kind == 'ovserial':
            record = u(u(u(OBJECT + 0x38) + 0x18) + 4 * x(0))
            write(record + 0x56, struct.pack('<H', x(1)))
            return nothing
        if kind == 'ovfind':
            found = o.call(0x0052FBDC, [u(ACTORS_PTR) + 0x3DBBC, x(0), x(1)], budget=BUDGET)
            return '%x' % u(found + 0x2CC) if found else '-', [], False
        if kind in ('ovworld', 'ovhold', 'ovcrowd'):
            o.map(CROWD_AT, CROWD_SIZE)
        if kind == 'ovworld':
            write(CROWD_WORLD, bytes(0x200))
            if w[0] != 'none':
                write(CROWD_WORLD + 0x18, bytes([x(0)]))
            put(WORLD_PTR, 0 if w[0] == 'none' else CROWD_WORLD)
            return nothing
        if kind == 'ovfloors':
            put(OBJECT + 0x40, 0 if w[0] == 'none' else KIND)
            if w[0] != 'none':
                write(KIND + 4, struct.pack('<2H', x(0), x(1)))
            return nothing
        if kind == 'ovhold':
            if w[0] == 'gone':
                put(LINK_PTR, 0)
                return nothing
            if not u(LINK_PTR) or not u(u(LINK_PTR) + 0x10):   # none, or one with no Player: the test's own
                write(CROWD_LINK, bytes(0x100))
                write(CROWD_PLAYER, bytes(0x600))
                put(CROWD_LINK + 0x10, CROWD_PLAYER)
                put(LINK_PTR, CROWD_LINK)
            put(u(u(LINK_PTR) + 0x10) + 0x2CC, x(0))
            put(u(LINK_PTR) + 0x2C, 0 if w[1] == 'none' else HELD)
            if w[1] != 'none':
                put(HELD, x(1))
            return nothing
        if kind == 'ovcrowd':
            write(CROWD, bytes(CROWD_ACTOR * CROWD_MOST))
            write(CROWD_TABLE, bytes(4 * (CROWD_MOST + 1)))
            self.crowd = []
            for i, e in enumerate(w):
                if e == '-':
                    self.crowd.append(None)
                    continue
                cls, *nums = e.rstrip('*').split('.')
                kind_, serial, room_, c0, arg3, number = (int(v, 16) for v in nums)
                at = CROWD + CROWD_ACTOR * i
                vt, part = CLASSES[cls]
                put(at, vt)
                put(at + 4, 0 if kind_ == 0xFFFFFFFF else u(stage_read.PROFILES + 4 * kind_))
                write(at + 4 + 0x50, struct.pack('<H', room_))
                write(at + 4 + 0x56, struct.pack('<H', serial))
                write(at + 4 + 0x2E, struct.pack('<H', arg3))
                put(at + 4 + 0x2C0, c0)
                put(at + 0x2CC, number)
                write(at + 0x2D7, bytes([e.endswith('*')]))
                if part:
                    put(at + 0x320, part)
                    write(at + 0x35E, b'\x5A')
                if cls in MEMBERS:
                    there = MEMBERS[cls]
                    put(at + 0x610, len(there))
                    put(at + 0x618, 0 if cls == 'D' else MEMBER_LIST + 12 * i)
                    write(TOLD, struct.pack('<I', 0xE12FFF1E))   # bx lr
                    put(MEMBER_VTABLE + 0x58, TOLD)
                    for k, one in enumerate(there):
                        member = MEMBER + 0x10 * (3 * i + k)
                        put(member, MEMBER_VTABLE)
                        put(MEMBER_LIST + 12 * i + 4 * k, member if one else 0)
                put(CROWD_TABLE + 4 * i, at)
                self.crowd.append(cls)
            if not u(ACTORS_PTR):
                write(stage_read.ACTORS, bytes(0x38))
                put(ACTORS_PTR, stage_read.ACTORS)
            base = u(ACTORS_PTR)
            write(base + 0x3DBBC, struct.pack('<4I', len(w), CROWD_TABLE, 0, CROWD_TABLE + 4 * len(w)))
            return nothing
        if kind == 'ovview':
            return '%x' % o.call(IN_VIEW, [CROWD + CROWD_ACTOR * x(0)]), [], False
        if kind == 'ovbusy':
            put(u(ACTORS_PTR) + 0x34, x(0))
            put(u(ACTORS_PTR) + 0x3DB94, x(1))
            return nothing
        if kind in ('ovtake', 'ovfloorgone', 'ovfill', 'ovto', 'ovstep'):
            call, args = ((TAKE, [x(0)]) if kind == 'ovtake' else (FLOOR_GONE, [x(0)]) if kind == 'ovfloorgone' else
                          (FILL, [x(0)]) if kind == 'ovfill' else (CHANGE_STATE, [room(x(0)) + 0x2E0, x(1)]) if kind == 'ovto' else
                          (STEP_ROOMS, [stage]))
            # actor_make.py's stand-ins are of no class that is asked for: their slot 0, the asking, answers no
            put(actor_make.VTABLE, o.actors.nothing + 0x24)
            got, heaps, more = o.way_in._run(call, *args, budget=BUDGET)
            got += '#' + self._state()
            if kind in ('ovtake', 'ovfloorgone') or self.crowd:   # a crowd has no table of the actors' own to tell of
                return got, heaps, more
            actors, also, _ = o.actors._state('-')
            return got + '#' + actors, also, more
        if kind == 'ovmap':
            if w[1] == 'none':
                put(PART80 + 0x150, 0)
                put(PART80 + 0x148, 0)
                return nothing
            write(MAP, bytes(0x450))
            write(PANE, bytes(0x100))
            put(PANE, PICTURE_VT)
            put(PANE + 0xA4, MATERIAL)
            write(MATERIAL, bytes(0xA0))
            put(MATERIAL + 0x7C, MAPS)
            write(MATERIAL + 0x9E, b'\xFF')
            write(MAPS, bytes(0x20))
            o.call(TEXMAP, [MAPS])
            write(MAP + 0x12B, bytes([x(0)]))
            put(MAP + 0x210, MAP)
            put(MAP + 0x218, PANE)
            put(MAP + 0x448, PICTURES)
            for i in (0, 1):
                c = MAP + COVERS + SLOT * i
                write(c, struct.pack('<4I', self._block(bytes(COVER_BYTES)), 0, 0x40, c + 0x10))
            put(PART80 + 0x150, MAP)
            put(PART80 + 0x148, MAP if x(1) else PANE)
            self.pictures, self.there = [], True
            return nothing
        if kind == 'ovpic':
            i = x(0)
            at = 0 if w[4] == 'none' else self.pictures[int(w[4][1:], 16)] if w[4][0] == '=' else self._block(pixels(x(4)))
            self.pictures += [0] * (i + 1 - len(self.pictures))
            self.pictures[i] = at
            write(PICTURES + 0x18 * i, struct.pack('<4I', 0, 0, at, x(1) | x(2) << 8 | x(3) << 24))
            put(MAP + 0x440, len(self.pictures))
            return nothing
        if kind == 'ovclips':
            put(OBJECT + 0x40, KIND)
            put(KIND + 0x114, len(w) if '.' in w[0] else 0)
            put(KIND + 0x118, 0 if w[0] == 'none' else CLIPS)
            if '.' in w[0]:
                for i, e in enumerate(w):
                    write(CLIPS + 4 * i, struct.pack('<2H', *(int(v, 16) for v in e.split('.'))))
            return nothing
        if kind == 'ovseen':
            put(OBJECT + 0x40, 0 if w[0] == 'none' else KIND)
            if w[0] != 'none':
                write(KIND + 0x15C, struct.pack('<4I', *(x(i) for i in range(4))))
            return nothing
        if kind == 'ovput':
            for k, v in zip(w[::2], w[1::2]):
                v = int(v, 16)
                if k == 'floor':
                    write(MAP + 0x12B, bytes([v]))
                elif k == 'dirty':
                    write(MATERIAL + 0x9E, bytes([v]))
                else:
                    at = {'last': MAP + 0x43C, 'file': MAP + 0x210, 'pane': MAP + 0x218, 'material': PANE + 0xA4, 'maps': MATERIAL + 0x7C}
                    for i in (0, 1):
                        at.update({n + str(i): MAP + COVERS + SLOT * i + a for n, a in (('pixels', 0), ('count', 4), ('most', 8))})
                    put(at[k], v)
            return nothing
        if kind == 'ovchanged':
            return self._run(CHANGED, u(UI_PTR))
        if kind == 'ovcover':
            if w[0] == 'none':
                return self._run(COVER, MAP, 0, x(1))
            self._list(0x40)
            of = [] if w[0] == '-' else [int(v, 16) for v in w[0].split(',')]
            put(LIST, len(of))
            for i, v in enumerate(of):
                put(LIST + 0x10 + 4 * i, CLIPS + 4 * v)
            return self._run(COVER, MAP, LIST, x(1))
        # 'ovlist'
        if w[0] == 'none':
            return '%x' % o.call(SEEN, [u(MAP_PTR), 0, x(1)]), [], False
        self._list(x(0))
        got = o.call(SEEN, [u(MAP_PTR), LIST, x(1)])
        n = u(LIST)
        return '%x,%x,%s' % (got, n, '.'.join('%x' % ((u(LIST + 0x10 + 4 * i) - CLIPS) // 4) for i in range(min(n, 0x40) if n != 0x55 else 0))), [], False
