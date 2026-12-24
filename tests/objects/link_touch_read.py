"""What each face or actor Link meets is to him (src/game/player/link_touch.cpp) on the original's side of startup_run.py;
tests/objects/link_touch_ops.cpp runs ours. The Link is link_made_read.py's. One op, 'lt' and a verb; numbers are hex, a float its bits.

  on                  after 'lk make': the actors' object is one of the test's own, with no actor in it
  contact nx ny nz ax ay az m1c what flags actor   the face or actor met
  put at v ...        the field (FIELDS) at +at of his move part
  him at v ...        the word at +at of the Player (0x4A4: how good his flippers are)
  state n             the state of his machine
  actor i number gone kind type   the actor in place i of the table: its number, whether it is gone, its kind, and its type (0: neither
                      of the sand's, 1: a patch, 2: a piece)
  empty i             no actor in place i
  patch i count n ...   what the patch in place i has
  piece i a b boxes [min max min max]   the piece in place i: its +0x48E, +0x492 and which boxes it has (1: +0x460, 2: +0x464), with both
                      boxes' corners
  guard v             the two type records' guards (ours has none)
  gone x              a pointer null: the part's speed, wall or player, the player's machine, or the actors' object

  tell                0x003427F8, through its delegate (+0x14) and so 0x003427F0
  ask                 0x003417D8 through its delegate (+0x184)
  water               0x00342764 through its delegate (+0x1C4)
  take below          0x0038ADC0 on what he stands on
  add                 0x00340470 on what he touches
  near                0x0052EA80
  under x y z n       0x00145B68
  has i x y z         0x005373A0 on the piece in place i

Each of the last eight answers what it gives back, and compares every byte of his move part and of the flat Link and his speed."""
import struct

OPS = ('lt',)
# Past link_move_read.py's
AT = 0x20000000 + 0x3F4000
CONTACT, PLACE, TABLE, OBJECT, ACTORS, PROFILES, VTABLE = AT, AT + 0x40, AT + 0x80, AT + 0xC0, AT + 0x400, AT + 0x3000, AT + 0x3400
PLACES, ROOM = 8, 0x500
ACTORS_OBJECT, GUARDS = 0x00706E20, (0x00725B24, 0x00726384)
TYPES = (0, 0x00725B28, 0x00726388)
SPEED, MOVES = 0x3DC, 0x604
TELL, ASK, TAKE, ADD, NEAR, UNDER, HAS = 0x00686F70, 0x00685BAC, 0x0038ADC0, 0x00340470, 0x0052EA80, 0x00145B68, 0x005373A0
BUDGET = 2_000_000


def _fields():
    out = {a: 1 for a in (0x164, 0x165, 0x168, 0x16B, 0x1E0, 0x324, 0x325, 0x33C, 0x344, 0x3FC, 0x4B8, 0x4B9, 0x4BA, 0x4BB, 0x4BC, 0x534)}
    out.update({0x3C0 + i: 1 for i in range(10)})
    for at, n in ((0x170, 3), (0x1D4, 3), (0x1F4, 2), (0x200, 0x40), (0x328, 1), (0x32C, 3), (0x338, 1), (0x340, 1), (0x348, 30), (0x3CC, 1),
                  (0x3D0, 10), (0x3F8, 1), (0x4C0, 4), (0x538, 1)):
        out.update({at + 4 * i: 4 for i in range(n)})
    return out


FIELDS = _fields()


class LinkTouchOps:
    def __init__(self, orig):
        self.orig = orig

    @property
    def him(self):
        return self.orig.link_made.player

    def _part(self):
        return self.orig.u32(self.him + MOVES)

    def _state(self, part, answer):
        o = self.orig
        pieces = [(part, 0x53C)] + ([(o.u32(part + 0x28), 0x104)] if o.u32(part + 0x28) else [])
        o.bl = ' '.join('B%x:%s:%s' % (at, bytes(o.o.read(at, n)).hex(), '1' * n) for at, n in sorted(pieces))
        speed = ','.join('%x' % o.u32(self.him + SPEED + 4 * i) for i in range(3))
        return '%s;%s' % (answer, speed), [], False

    def op(self, kind, rest):
        o = self.orig
        put, write = o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        if verb == 'on':
            write(AT, bytes(0x3500))
            # a type check: whether the record asked for is the word at the actor's +0x4F0
            stub = o.o.stub([0xE59024F0, 0xE1520001, 0x03A00001, 0x13A00000, 0xE12FFF1E], slot=8)
            put(VTABLE, stub)
            for at, v in ((0, PLACES), (4, TABLE), (8, TABLE + 4 * PLACES), (12, TABLE + 4 * PLACES)):
                put(OBJECT + at, v)
            put(ACTORS_OBJECT, OBJECT - 0x3DBBC)
            self.actors = OBJECT - 0x3DBBC
        elif verb == 'contact':
            write(CONTACT, bytes(0x2C))
            write(CONTACT + 4, struct.pack('<3I', x(0), x(1), x(2)))
            write(CONTACT + 0x10, struct.pack('<4I', x(3), x(4), x(5), x(6)))
            write(CONTACT + 0x20, struct.pack('<H', x(7)))
            write(CONTACT + 0x24, struct.pack('<2I', x(8), x(9)))
        elif verb == 'put':
            for i in range(0, len(w), 2):
                write(self._part() + x(i), struct.pack('<I', x(i + 1))[:FIELDS[x(i)]])
        elif verb == 'him':
            for i in range(0, len(w), 2):
                put(self.him + x(i), x(i + 1))
        elif verb == 'state':
            write(o.u32(self.him + 0x614) + 0x42, struct.pack('<H', x(0)))
        elif verb == 'actor':
            a = ACTORS + ROOM * x(0)
            write(a, bytes(ROOM))
            put(a, VTABLE)
            put(a + 0x2CC, x(1))
            write(a + 0x2D7, bytes([x(2)]))
            put(a + 0x2D0, PROFILES + 0x10 * x(0))
            put(PROFILES + 0x10 * x(0) + 8, x(3))
            put(a + 0x4F0, TYPES[x(4)])
            put(TABLE + 4 * x(0), a)
        elif verb == 'empty':
            put(TABLE + 4 * x(0), 0)
        elif verb == 'patch':
            a = ACTORS + ROOM * x(0)
            write(a + 0x49C, struct.pack('<H', x(1)))
            for i in range(16):
                put(a + 0x4AC + 4 * i, x(2 + i) if 2 + i < len(w) else 0)
        elif verb == 'piece':
            a = ACTORS + ROOM * x(0)
            write(a + 0x48E, bytes([x(1)]))
            write(a + 0x492, bytes([x(2)]))
            for k, at in enumerate((0x460, 0x464)):
                box = AT + 0x3440 + 0x80 * x(0) + 0x40 * k
                put(a + at, box if x(3) >> k & 1 else 0)
                write(box + 0x34, struct.pack('<6I', *(x(4 + 6 * k + i) for i in range(6))))
        elif verb == 'guard':
            for at in GUARDS:
                put(at, x(0))
        elif verb == 'gone':
            part = self._part()
            put({'speed': part + 0x44, 'wall': part + 0x4C, 'player': part + 0x24, 'machine': self.him + 0x614, 'actors': ACTORS_OBJECT}[w[0]], 0)
        else:
            part = self._part()
            if verb == 'tell':
                answer = o.call(TELL, [part + 0x14, CONTACT], budget=BUDGET)
            elif verb in ('ask', 'water'):
                answer = o.call(ASK, [part + (0x184 if verb == 'ask' else 0x1C4), CONTACT], budget=BUDGET)
            elif verb == 'take':
                o.call(TAKE, [part + 0x324, CONTACT, x(0)], budget=BUDGET)
                answer = 0
            elif verb == 'add':
                o.call(ADD, [part + 0x348, CONTACT], budget=BUDGET)
                answer = 0
            elif verb == 'near':
                answer = o.call(NEAR, [self.him], budget=BUDGET) & 0xFF
            elif verb == 'under':
                write(PLACE, struct.pack('<3I', x(0), x(1), x(2)))
                answer = o.call(UNDER, [PLACE, x(3)], budget=BUDGET) & 0xFF
            elif verb == 'has':
                write(PLACE, struct.pack('<3I', x(1), x(2), x(3)))
                answer = o.call(HAS, [ACTORS + ROOM * x(0), PLACE], budget=BUDGET) & 0xFF
            else:
                raise ValueError(verb)
            return self._state(part, '%x' % answer)
        return '-', [], False
