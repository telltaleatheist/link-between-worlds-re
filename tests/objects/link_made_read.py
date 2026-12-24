"""Link made and taken out (src/game/player/player.cpp, src/game/actor/actor_shadow.cpp) on the original's side of startup_run.py;
tests/objects/link_made_ops.cpp runs ours. He is made in course_read.py's 'jheap', after life_run.py's 'lvnew' and
link_models_read.py's 'lm make'. One op, 'lk' and a verb; numbers are hex.

  on               a frame of his machine (0x002927A0) answered from here on, for what it calls is not ported; the game's input made up
  gone x           a pointer (GONE) null
  room n           a block taken from the heap so that n bytes are left for one block
  make             0x005182D0
  alone            his kind's maker (0x0060456C) in the heap as it is, for an empty entry of his kind
  effects          his +0x3C (0x001DBEE4)
  leave            0x00518488
  drop [x]         his destructor (0x001DF43C); without x he is first taken out of the list of new actors and their table, as its first
  place name       0x00540AF8 for what his sounds are made for (+0x408): the matrix there
  knows [h]        0x003614CC with no heap, or that one
  button i         0x002D4404 for the button slot i, for no one: the slot's +0x04 and +0x05
  shape n          an actor's shadow (0x0015137C) of the shape n, for an actor of the test's twice as big as it is
  row k i          0x0054D8B0 on the row i of the kind k's profile, for the same
  still            what it draws said to be where it was (its +0xA0 0)
  size             0x00151358 on it
  list n           0x002C3524 on it
  set k i s l x*6  the row i of the kind k's: the shape s, the list l, how big and where
  rows             the four shadow rows of each of the 640 profiles

But for the first three and the last two each compares: its answer; what was answered, in order; whom Object00711010 has; what the object
at 0x0070FB60 knows; whom the sound system has; the shadows' lists; his model's flags; where his sounds are; and every byte of him and
of his parts, but for the models' instances and animations and the tables of his events' states, with the heap."""
import struct

import arm_original
import life_run
import link_body_read
import link_move_read
import stage_read

OPS = ('lk',)
AT = arm_original.HEAP + 0x3B2000   # past hit_run.py's
ENTRY, ACTOR, BUTTON, PAD = AT, AT + 0x400, AT + 0x800, AT + 0x900
PLAYER_KIND, VTABLE, SIZE = 32, 0x006D1A88, 0x728
LINKS, KNOWS, SOUND, EVENTS, SHAPES, INPUT = 0x00711010, 0x0070FB60, 0x00711F50, 0x0070B728, 0x0070BCD0, 0x007124F0
STEP, ERASE, EMPTY_ENTRY, PLACE_OF = 0x002927A0, 0x0010F1F8, 0x002DFF7C, 0x00540AF8
MAKE, MAKER, LEAVE, KNOW, SET_BUTTON, SHADOW, ROW, GIVE_SIZE, SET_KIND = (0x005182D0, 0x0060456C, 0x00518488, 0x003614CC, 0x002D4404,
                                                                         0x0015137C, 0x0054D8B0, 0x00151358, 0x002C3524)
# His parts: where he has each, its size, and what of it is no address of a block: (offset, what it is made)
PARTS = {0x5F4: 0x3DC8, 0x5F8: 0x3C, 0x5FC: 0x38, 0x600: 0x144, 0x604: 0x53C, 0x608: 0x5D4, 0x610: 0x20, 0x614: 0x17C, 0x618: 0x34, 0x61C: 0x3C}
EVENT_SIZES = (0x108, 0xB0, 0x334, 0x10C, 0x84, 0x28C, 0x2F8)
SLOTS = {0x630: 0x2C, 0x644: 0x30, 0x64C: 0x20, 0x650: 0x20, 0x654: 0x20, 0x658: 0x2C, 0x65C: 0x60, 0x664: 0x20, 0x670: 0x20, 0x674: 0x20,
         0x67C: 0x20, 0x678: 0x20, 0x684: 0x2C, 0x688: 0x2C}   # the others 0x1C
SHADOW_SIZES = {0x006DBB28: 0xA8, 0x006E6310: 0xAC}
# What an action has of its own, by its table: kind 0's, kind 14's, kind 20's (but +0xFE, which its constructor leaves), kind 8's, kind 2's (but the
# numbers of its effects and how large it cuts, which are there once there is an effect and once it has cut: `_action`)
ACTION_OWN = {0x006E3098: ((0x70, 0x72), (0x74, 0x75), (0x78, 0x8C)),
              0x006E8964: ((0x70, 0x8D), (0x90, 0x98), (0xA0, 0xB5), (0xB8, 0xE3), (0xE4, 0xE5), (0xE8, 0xED), (0xEE, 0xF4), (0xF6, 0xF8)),
              0x006DD720: ((0x70, 0x79), (0x7C, 0xFE), (0x100, 0x126), (0x128, 0x12D)),
              0x006DD7E0: ((0x70, 0x79),),
              0x006E0754: ((0x70, 0x75), (0x78, 0xA2), (0xA4, 0xA9), (0xAC, 0xCE), (0xD0, 0xFE), (0x100, 0x146), (0x148, 0x159), (0x15C, 0x190), (0x194, 0x198),
                           (0x19C, 0x1A0), (0x1A4, 0x1A8), (0x1AC, 0x1CC))}
SWORD = 0x006E0754
BUDGET = 2_000_000_000


class LinkMadeOps:
    def __init__(self, orig):
        self.orig, self.log = orig, None
        self.player = self.shadow = 0
        life_run.SIZES[VTABLE] = SIZE
        orig.hooks.append(orig.uc.hook_add(self._code(), self._answer, None, STEP, STEP))
        orig.life.more.append(self._pieces)

    @staticmethod
    def _code():
        from unicorn import UC_HOOK_CODE
        return UC_HOOK_CODE

    def _answer(self, uc, pc, size, user):
        o = self.orig
        if self.log is None:
            return
        r = [o.reg(i) for i in range(3)]
        slot = o.u32(r[0] + 0x48)
        self.log.append('%x,%x,%x,%x,%x' % (pc, *r, struct.unpack('<H', o.o.read(slot + 4, 2))[0]))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def parts(self, at, data, pieces):
        """His parts, by life_run.py for each Link it compares: `data`, his own bytes, is made what ours can say."""
        o = self.orig
        u, read = o.u32, o.o.read
        w = lambda buf, off, v: struct.pack_into('<I', buf, off, v)
        w(data, 0x34C, u(at + 0x34C) != 0)
        for off in (0x6D4, 0x6DC):   # the number of an effect that isn't there is what the stack had
            if not u(at + off):
                w(data, off + 4, 0)
        for off, size in PARTS.items():
            part = u(at + off)
            if not part:
                continue
            b = bytearray(read(part, size))
            if off == 0x5FC:
                w(b, 0x14, u(INPUT) != 0 and u(part + 0x14) == u(INPUT) + 0x340)
            pieces.append((part, bytes(b)))
        if u(at + 0x604) and u(u(at + 0x604) + 0x28):
            flat = u(u(at + 0x604) + 0x28)
            pieces.append((flat, bytes(read(flat, link_move_read.FLAT_SIZE))))
        machine = u(at + 0x614)
        if machine:
            if u(machine + 0x48):
                pieces.append((u(machine + 0x48), self._action(bytes(read(u(machine + 0x48), 0x1CC)))))
            pieces += [(u(machine + 0x60 + 4 * i), bytes(read(u(machine + 0x60 + 4 * i), n))) for i, n in enumerate(EVENT_SIZES)
                       if u(machine + 0x60 + 4 * i)]
        for off in range(0x630, 0x694, 4):
            if u(at + off):
                pieces.append((u(at + off), bytes(read(u(at + off), SLOTS.get(off, 0x1C)))))
        if u(at + 0x60C):
            self._shadow(u(at + 0x60C), pieces)

    @staticmethod
    def _action(b):
        """His action's bytes, but for those nothing of ours stands for: the ones between its fields, which its room keeps from the
        action before it, and what a kind that is not ported has of its own."""
        out = bytearray(len(b))
        for at, end in ((0, 6), (8, 0x64)) + ACTION_OWN.get(struct.unpack_from('<I', b)[0], ()):
            out[at:end] = b[at:end]
        if struct.unpack_from('<I', b)[0] == SWORD:
            for at in (0x18C, 0x194, 0x19C, 0x1A4):
                out[at + 4:at + 8] = b[at + 4:at + 8] if any(b[at:at + 4]) else bytes(4)
            if not b[0xA8]:   # its shape has not been placed: its size is what the room had
                out[0xD0:0xDC] = bytes(12)
        return bytes(out)

    def _shadow(self, at, pieces):
        o = self.orig
        b = bytearray(o.o.read(at, 0x20))
        if o.u32(at) == ACTOR:
            struct.pack_into('<I', b, 0, 1)
        pieces.append((at, bytes(b)))
        s = o.u32(at + 0x1C)
        if s:
            b = bytearray(o.o.read(s, SHADOW_SIZES[o.u32(s)]))
            struct.pack_into('<2I', b, 0x10, 0, 0)   # its place in its list: _shadow_place
            pieces.append((s, bytes(b)))

    def _pieces(self, pieces):
        if self.shadow:
            self._shadow(self.shadow, pieces)

    def _shadow_place(self):
        o = self.orig
        u, out, shapes = o.u32, '', o.u32(SHAPES)
        holder = self.shadow or (self.player and u(self.player + 0x60C))
        mine = u(holder + 0x1C) + 0x10 if holder and u(holder + 0x1C) else 0
        for k in range(2):
            head = shapes + 0x118 + 0x10 * k
            out += '/%x' % u(head + 8)
            n, i = u(head + 4), 0
            while n != head:
                if n == mine:
                    out += ':%x' % i
                n, i = u(n + 4), i + 1
        return out

    def _in(self, at):
        """The address, when it is in the test's heap: ours has none for what the test made itself."""
        heap = self.orig.course.heap
        return at if heap <= at < heap + 0xC00000 else 0

    def _after(self, answer):
        o = self.orig
        u = o.u32
        knows = u(KNOWS)
        out = [answer, ' '.join(self.log), '%x' % u(u(LINKS) + 0x14) if u(LINKS) else '0',
               ','.join('%x' % v for v in (self._in(knows), *(u(knows + a) for a in range(0x10, 0x30, 4)))) if knows else '-',
               '%x,%x' % (u(u(SOUND) + 0x58), u(u(u(SOUND) + 0x34) + 0x8C)) if u(SOUND) else '0', '%d' % (u(KNOWS + 4) != 0)]
        if u(SHAPES):
            out.append(self._shadow_place())
        model = u(self.player + 0x600) if self.player else 0
        if model and u(model + 0x10):
            out.append('%x' % u(u(model + 0x10) + 0x164))
        sounds = u(self.player + 0x348) if self.player else 0
        if sounds:
            at, n = u(sounds + 0x2C), u(sounds + 0x30)
            out.append(','.join(['%x' % n] + ['%x:%x' % (u(at + 8 * i), u(at + 8 * i + 4)) for i in range(n)]))
        self.log = []
        state = o.life._state('')
        own = u(self.player + 0x2C8) if self.player else 0
        return ';'.join(out), state[1] + ([own] if own not in (0, o.course.heap) else []), False

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        in_heap = lambda run: o.course._in_heap(run)
        call = lambda at, *args: in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        nothing, answer = ('-', [], False), '-'
        if verb == 'on':
            self.log, self.player, self.shadow = [], 0, 0
            if not u(link_body_read.NAMES):
                for at in link_body_read.STATICS:
                    o.call(at, [], budget=BUDGET)
            write(PAD, bytes(0xA80))   # the input as far as his parts read it: its generator
            write(PAD + 0x660, struct.pack('<4I', 0x12345678, 0x9ABCDEF0, 0x0FEDCBA9, 0x87654321))
            put(INPUT, PAD)
            put(KNOWS, 0)
            o.links.real_joint = True
            o.world._clear_free(o.course.heap)   # what reading the profiles left in it
            return nothing
        if verb == 'gone':
            him = u(u(LINKS) + 0x14) if u(LINKS) else 0
            put({'links': lambda: LINKS, 'models': lambda: u(LINKS) + 0x10, 'sound': lambda: SOUND, 'events': lambda: EVENTS,
                 'knows': lambda: KNOWS, 'shapes': lambda: SHAPES, 'him': lambda: u(LINKS) + 0x14, 'machine': lambda: him + 0x614,
                 'action': lambda: u(him + 0x614) + 0x48, 'model': lambda: him + 0x600, 'instance': lambda: u(him + 0x600) + 0x10,
                 'shadow': lambda: self.shadow + 0x1C}[w[0]](), 0)
            return nothing
        if verb == 'room':
            room = o.call(0x0058035C, [o.course.heap, 4])
            if room > x(0):
                o.call(0x0010CEE0, [room - x(0), o.course.heap, 4])
            return '%x' % o.call(0x0058035C, [o.course.heap, 4]), [], False
        if verb == 'place':
            o.o.write(BUTTON, w[0].encode() + b'\0')
            at = o.call(PLACE_OF, [u(self.player + 0x408), BUTTON])
            return '-' + (''.join(',%x' % v for v in struct.unpack('<12I', o.o.read(at, 48))) if at else ''), [], False
        if verb == 'set':
            write(u(stage_read.PROFILES + 4 * x(0)) + 0x78 + 0x1C * x(1), struct.pack('<HBB6I', x(2), 0, x(3), *(x(4 + i) for i in range(6))))
            return nothing
        if verb == 'rows':
            out = []
            for k in range(stage_read.ACTOR_COUNT):
                p = u(stage_read.PROFILES + 4 * k)
                out.append(o.o.read(p + 0x78, 4 * 0x1C).hex())
            return '/'.join(out), [], False
        if verb == 'make':
            call(MAKE, u(LINKS))
            self.player = u(u(LINKS) + 0x14)
        elif verb == 'alone':
            write(ENTRY, bytes(stage_read.RECORD_SIZE))
            o.call(EMPTY_ENTRY, [ENTRY])
            put(ENTRY, u(stage_read.PROFILES + 4 * PLAYER_KIND))
            self.player = call(MAKER, ENTRY)
            if self.player:
                o.life.made.append(self.player)
            answer = '%x' % self.player
        elif verb == 'effects':
            call(u(u(self.player) + 0x3C), self.player)
        elif verb == 'leave':
            call(LEAVE, u(LINKS))
        elif verb == 'drop':
            if w:
                o.life.made.remove(self.player)
            else:
                node, fresh = self.player + 0x2D8, o.life.world + life_run.WORLD_TAIL
                call(ERASE, node)
                put(fresh + 8, u(fresh + 8) - 1)
                put(u(o.life.world + 0x3DBC0), 0)
            call(0x001DF43C, self.player)
            self.player = 0
        elif verb == 'knows':
            call(KNOW, o.course.heap if w else 0)
        elif verb == 'button':
            write(BUTTON, bytes([0] * 4 + [0xFF, 0xFF, 0xFE, 0, 0, 0, 0, 0]))
            call(SET_BUTTON, BUTTON, 0, x(0))
            answer = '%x,%x' % tuple(o.o.read(BUTTON + 4, 2))
        elif verb in ('shape', 'row'):
            write(ACTOR, bytes(0x330))
            write(ACTOR + 0x14, struct.pack('<3f', 2, 2, 2))
            if verb == 'shape':
                at = call(life_run.NEW, 0x20)
                self.shadow = call(SHADOW, at, ACTOR, x(0))
            else:
                self.shadow = call(ROW, u(stage_read.PROFILES + 4 * x(0)) + 0x18, ACTOR, x(1))
        elif verb == 'still':
            write(u(self.shadow + 0x1C) + 0xA0, bytes(1))
        elif verb == 'size':
            call(GIVE_SIZE, self.shadow)
        elif verb == 'list':
            call(SET_KIND, self.shadow, x(0))
        else:
            raise ValueError(verb)
        return self._after(answer)
