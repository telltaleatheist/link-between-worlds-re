"""The object at 0x00706E20 made by the game's own code, and actors of the ported classes made from records, set up, run for
frames and deleted (src/game/common/actors_start.cpp, src/game/actor/, src/game/collision/) on the original's side of
startup_run.py, after main; tests/objects/life_ops.cpp runs ours. All of it is in course_read.py's 'jheap', its free bytes
cleared, so every byte of an object is compared (what the original leaves unset reads 0).

  'lvnew n'              0x004C4808 twice: with n 0 in the current heap, else in one of n bytes made for it. Its address, and its
                         disposer's place in it; then the object whole and its table
  'lvnames'              each actor's profile given its second name, as the 3DS has it before main: 'lvnew' does it too
  'lvprofs'              each of the 640 profiles from +0x20 to +0x1C8, apart from the models
  'lvfile a hex'         0x00324AC4 with a file of these bytes on the profile of the actor a: that profile
  'lvcalled k i'         the name of the number i by the function k of NAMERS
  'lvfound k i name'     the number the function k of FINDERS gives for the i-th name of its own list, where the list has it (ffffffff: the
                         weapons' "None"); ours is asked for `name`
  'lvheaps g|c'          0x004C58F0 with the heap 'lvnew' made, or null
  'lvkind 0|1'           0x004C4708
  'lvunits n'            the small actors' heaps (+0x20) made of n units (0x004A0038)
  'lvlists n'            the object at 0x0070C8E0's lists of place flags (+0x76AC): an empty array of n at most
  'lvdel'                the heap 'lvnew' made destroyed
  'lvgone x'             x 'actors', 'disposer', 'map' or 'root': the pointer 0x00706E20, 0x00706E24, 0x0070C8E0 or 0x00712538 null
  'lvmgr 0|1'            the object at 0x00709D28: none, or 0x004AB348 as far as 0x004AB3EC on the test's memory
  'lvroom k n'           the object at 0x00709DF8's +0x18 (the kind of room) and +0x6A
  'lvview none|bare|x*12'   the object at 0x00708998: none, without its +0x18, or with these floats at that one's +0x118
  'lvfx none|bare|empty|lost|n [i f]'   the object at 0x0070A500: none, without its +0x30, with that one's +0x20 null, with a list
                         of 2 with no memory, or with one of n places, in the i-th a file of the bytes f
  'lvlink none|bare|x y z'  the object at 0x0070FB60: none, without its +0x1C, or with this there
  'lvgo none|0|1'        its +0x14: none, or one the test makes, whose 0x0053FD30 gives this answer (with no world it runs)
  'lvprof a m23 m34 r s*4'  the profile of the actor a: its bytes and floats, its first reaction's +0x34, and four shapes, each
                         'type,x,y,z' or '-' for none
  'lvstage n r'          the stage's count of rooms and the room Link is in
  'lvbox r n a s x*6'    the stage's room r: its number, its "ARG" 1, its state, its box
  'lvent i u x y z'      the stage's entrance i: its "UNQ" and place
  'lvrec a t r f u n w*4 p*3 s*3 g*3 [l..]'   the record the next are made from: the actor a, its "TYP", room, +0x2C0, "UNQ", serial, "ARG"
                         4 to 7, place, scale and angles, and the first number of each of its links
  'lvexit a0 a10 a11'    the record's "ARG" 0, 10 and 11, the place a way out leads to
  'lvmake a|s|k|c|m|l'   one made from it in the current heap: 0x004ED00C, 0x00150E40 (k: then made a kind of the test's, whose slot
                         +0x38 answers 1), 0x001515F8, or the makers 0x00605758 and 0x0060A600
  'lvspawn h'            0x004C4AF4 with the record
  'lvobjs'               0x0027AE98 with stage_read.py's 'tfile'; then what is queued of the kinds that are ported, alone
  'lvframe n'            0x004C5100 n times
  'lvset i off n v'      the actor i's n bytes at off
  'lvdo i f ..'          a function of the actor i's: a slot by its offset ('s14'), one of the base's own by its address, or
                         'touches', 'held', 'drop' (its destructor), 'place' (moved to these floats)
  'lvsound i n'          n sound objects (0x00109994) made and put in the actor i's list; 'lvsnd k off v': the k-th's byte, its
                         count of sounds (30) or its part taken away (14); 'lvsndat i 3f0|3f4 k': the actor's +0x3F0 or +0x3F4
  'lvtarget k l r n on a s x*6'   the k-th of what answers in the collision list l of the room r (below 0: every room's): its actor's
                         number, its +0x61, its answer, whether it ends the asking, and what it adds to the push
  'lvstand k x*3'        from now on that one answers by whether this place is in the box of the shape that is tried: the test's stand-in
                         for Link's own, which is not ported
  'lvquery n mask p s f'    0x004A8F40 for the actor number n: with a place (three floats, or 'none'), the shape i or none, its +0x10
  'lvshape k'            0x0054D964 on the record's profile and the record
  'lvloose t'            0x00435714
  'lvupdate i n'         0x004356B4 n times on the shape i
  'lvput i x*3 y*3 z*9'     the shape i's place, and as much of the rest, from +0x58 on, as it has
  'lvcol o i n r l w'    a collider (0x004EDC9C) with the shape i (or none), another in its +0x10 (o 1), the actor number n, the room r:
                         0x004EDAD0, then into the list l by 0x004A879C (w 0), 0x004A7F00 (1) or not at all (2)
  'lvcolout i'           0x004A8304 on it
  'lvcoldrop i'          its destructor
  'lvcoladd i l w'       the collider i put in the list l as 'lvcol' does it, in one already or not
  'lvtold i 0|1'         the actor i's listener (+0x2E4) said to be connected: to nothing, or to a list of the test's
  'lvhalf k way'         0x0054DE54 on the record's profile and the record
  'lvagain k'            0x004AD590 with the k-th list of the group 'lvkind' made
  'lvreact k'            0x0054DE00 on the record's profile
  'lvfind u 0|1'         0x00581F54 for the entrance of the "UNQ" u: with nowhere to copy it, or somewhere
  'lvask -|r i n'        0x004A9ADC, or 0x004A99FC with the lists of the room r, for the list i and the actor number n: what is added
  'lvtable n'            0x001E5A50: the object's table made anew, of n places
"""
import bisect
import struct

import arm_original
import stage_read

OPS = ('lvnew', 'lvnames', 'lvprofs', 'lvfile', 'lvcalled', 'lvfound', 'lvheaps', 'lvkind', 'lvunits', 'lvlists', 'lvdel', 'lvgone', 'lvmgr', 'lvroom', 'lvview', 'lvfx', 'lvlink', 'lvgo', 'lvexit', 'lvprof', 'lvstage',
       'lvbox', 'lvent', 'lvrec', 'lvmake', 'lvspawn', 'lvobjs', 'lvframe', 'lvset', 'lvdo', 'lvsound', 'lvsnd', 'lvsndat', 'lvtarget', 'lvstand',
       'lvquery', 'lvshape', 'lvloose', 'lvupdate', 'lvput', 'lvcol', 'lvcolout', 'lvcoldrop', 'lvcoladd',
       'lvtold', 'lvhalf', 'lvagain', 'lvreact', 'lvfind', 'lvask', 'lvtable')
AT = arm_original.HEAP + 0x3A0000   # apart from the other modules' areas
RECORD, VIEW, CAMERA, FX, FX_POOL, FX_LIST, LINK, LINK_PLACE = (AT + a for a in (0, 0x300, 0x400, 0x600, 0x900, 0xA00, 0xB00, 0xC00))
LISTS, TARGETS, QUERY, SPACE, PLACE, CODE, VTABLE, FX_WORDS = (AT + a for a in (0xD00, 0xE00, 0x1400, 0x1500, 0x1580, 0x1600, 0x1700, 0x1800))
LINK_STATE = LINK + 0x80   # its +0x14
KIND_TABLE, KIND_SLOT38 = VTABLE + 0x40, CODE + 8   # the table of the test's own kind ('lvmake k'), and its slot +0x38
SHARED_TABLE = 0x006C7D70
MGR = AT + 0x2000
MGR_SIZE, MGR_LISTS, MGR_TAIL = 0xBFA8, (0x10, 21), 0x10C
CELLS, CELL_LISTS = 0x11C, 26 * 26 * 6
ACTORS_PTR, MGR_PTR, VIEW_PTR, FX_PTR, LINK_PTR, ROOM_PTR = 0x00706E20, 0x00709D28, 0x00708998, 0x0070A500, 0x0070FB60, 0x00709DF8
ROOT_PTR, NAMES, NO_SHAPE = 0x00712538, 0x00729028, 0x0072AA58
WORLD_SIZE, WORLD_TAIL = 0x3DBF0, 0x3DB8C
MAKE_WORLD, MAKE_HEAPS, MAKE_KIND_HEAPS, SPAWN, FRAME = 0x004C4808, 0x004C58F0, 0x004C4708, 0x004C4AF4, 0x004C5100
MAKE_HEAP, MAKE_MGR, MGR_MADE = 0x0010B954, 0x004AB348, 0x004AB3EC
CLASSES = {'a': (0x004ED00C, 0x320), 's': (0x00150E40, 0x40C), 'c': (0x001515F8, 0x424)}
CLIP_MAKER, LOAD_MAKER, LINK_MAKER = 0x00605758, 0x0060A600, 0x0060456C
# The makers that are ported: a line a kind, by its number, the least first, as src/game/actor/actor_profile.cpp has them.
PORTED_MAKERS = (
    LINK_MAKER,   # 32, PlayerObject
    LOAD_MAKER,   # 358, AreaLoad
    CLIP_MAKER,   # 360, AreaChangeClip
)
LINK_TABLE = 0x006D1A88   # Link's: his size is link_made_read.py's
SIZES = {0x006ED844: 0x320, SHARED_TABLE: 0x40C, KIND_TABLE: 0x40C, 0x006C7E28: 0x424, 0x006D6DA8: 0x424, 0x006EBAC4: 0x430}   # by the vtable
OWN_PARTS = {}   # by the vtable, what a module of its own adds of a kind it makes: (where, its bytes to be made what ours can say, the pieces)
SHAPES = {0x006F0E90: 0x58, 0x006F0E74: 0x68, 0x006F0EAC: 0x5C, 0x006F0F20: 0x6C, 0x006F0F90: 0x88, 0x006F0ECC: 0x74}
TOUCHES, HELD, QUERY_ALL, ACTOR_SHAPE, MAKE_SHAPE, UPDATE_SHAPE = 0x0014E2A0, 0x001514C8, 0x004A8F40, 0x0054D978, 0x00435714, 0x004356B4
MAKE_COLLIDER, DROP_COLLIDER, SET_ACTOR, UPDATE_COLLIDER, ADD, ADD_TO_ROOM = (0x004EDC9C, 0x004EDD04, 0x004EDAD0, 0x004ED9C8, 0x004A879C,
                                                                              0x004A7F00)
COLLIDER_SIZE = 0x48
MAY_LEAVE, TAKE_OUT = 0x0053FD30, 0x004A8304
MAKE_UNITS, HALF_SIZE, MAKE_TABLE = 0x004A0038, 0x0054DE54, 0x001E5A50
ADD_FLAGS, REACTION, FIND_ENTRANCE, ASK_EVERYWHERE, ASK_ROOM = 0x004AD590, 0x0054DE00, 0x00581F54, 0x004A9ADC, 0x004A99FC
FX_FILE = AT + 0x1C00   # a made-up file of sounds' links
MODEL, COLORS = AT + 0x1A00, AT + 0x1B80   # an actor's model, as far as its two colors
TOLD = AT + 0x1900   # a list for an actor's listener
MAKE_SOUND, SOUND_SIZE = 0x00109994, 0x50
# Where what an actor does goes on into a part that is not ported: effects, an effects' file, models, the
# delegate at +0x3BC, Link sent to an entrance
NOT_PORTED = (0x00544088, 0x0014D9D8, 0x00291CF0)
NEW = stage_read.NEW
READ_PROFILE, PROFILE_PART = 0x00324AC4, (0x20, 0x1C8)
PROFILE_FILE, PROFILE_ROOM = AT + 0xE000, 0x1F00   # an actor's file, between the collision object and hit_run.py's part
NAMERS = (0x0011FBD4, 0x00433B08, 0x00434C3C, 0x00436824)
FINDERS = ((0x0011F890, 0x0072AB94), (0x00433944, 0x00734F8C), (0x004349EC, 0x0073075C), (0x0043377C, 0x007306DC), (0x00434AB8, 0x00730734),
           (0x00436758, 0x0076EDC8))   # each with its list
NO_WEAPON, SAFE_STRING = 0x00433AB0, 0x006F5988
BX_LR = 0xE12FFF1E
BUDGET = 400_000_000
ROOMS, ROOM_SIZE = stage_read.ROOMS, stage_read.ROOM_SIZE


def words(*v):
    return struct.pack('<%dI' % len(v), *(a & 0xFFFFFFFF for a in v))


def s16(text):
    return (int(text, 16) + 0x8000 & 0xFFFF) - 0x8000


class LifeOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.own = self.world = 0
        self.profiles = []   # (where, its actor's number and one)
        self.made, self.sounds, self.shapes, self.colliders, self.targets, self.log = [], [], [], [], {}, []
        self.more = []   # what else is compared: each adds its pieces
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._touched, None, CODE, CODE))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._predicate, None, CODE + 4, CODE + 4))
        self.go, self.stands = None, {}
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._may_leave, None, MAY_LEAVE, MAY_LEAVE))
        for at in NOT_PORTED:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, orig._not_ported, None, at, at))

    # --- the test's own answers ---
    def _touched(self, uc, pc, size, user):
        """The virtual +0x10 of what is asked: (itself, the push, the query)."""
        o = self.orig
        k = (o.reg(0) - TARGETS) // 0x80
        push, query = o.reg(1), o.reg(2)
        q = struct.unpack('<9I', o.o.read(query, 0x24))
        self.log.append('t%x:%d,%x.%x.%x.%x.%x.%x' % (k, push != 0, q[2], q[3], q[4] & 0xFFFF, q[5], q[7] != 0, q[8] & 0xFF))
        answer, stop, add = self.targets[k]
        if push:
            for i, v in enumerate(add):
                at = push + 4 * i
                o.o.write(at, struct.pack('<f', struct.unpack('<f', o.o.read(at, 4))[0] + v))
        if stop:
            o.o.write(o.u32(MGR_PTR) + 0xBF4C, b'\1')
        if k in self.stands:
            low, high = (struct.unpack('<3f', o.o.read(q[7] + at, 12)) for at in (0x34, 0x40))
            answer = all(a <= v <= z for a, v, z in zip(low, self.stands[k], high))
        o.ret(int(answer))

    def _may_leave(self, uc, pc, size, user):
        """Whether Link may leave (his state machine, which is not made here), once 'lvgo' has given him one."""
        o = self.orig
        if self.go is not None and o.reg(0):
            assert o.reg(0) == LINK_STATE
            if not o.u32(ROOM_PTR):   # it runs, as far as it reads the world: with an action that asks for nothing
                o.o.write(LINK_STATE + 0x48, struct.pack('<I', LINK_STATE + 0x60))
                return
            self.log.append('g%x' % o.reg(1))
            o.ret(self.go)
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _predicate(self, uc, pc, size, user):
        o = self.orig
        self.log.append('p%x' % o.u32(o.reg(1) + 0x2CC))
        o.ret(o.u32(o.reg(0) + 4))

    # --- what is compared ---
    def _profile(self, at):
        """A pointer to a profile, or into one, as its actor's number and one, and how far in."""
        o = self.orig
        if not at:
            return 0
        if not self.profiles:
            table = struct.unpack('<%dI' % stage_read.ACTOR_COUNT, o.o.read(stage_read.PROFILES, 4 * stage_read.ACTOR_COUNT))
            self.profiles = sorted((p, i + 1) for i, p in enumerate(table))
        p, i = self.profiles[bisect.bisect_right(self.profiles, (at, 0x10000)) - 1]
        assert p <= at < p + 0x248, '%x is in no profile' % at
        return (at - p) << 16 | i

    def _actor(self, at, pieces):
        o = self.orig
        size = SIZES[o.u32(at)]
        data = bytearray(o.o.read(at, size))
        for off in (4, 0x2D0) + ((0x3A0, 0x3A4) if size > 0x320 else ()):
            struct.pack_into('<I', data, off, self._profile(struct.unpack_from('<I', data, off)[0]))
        if o.u32(at) == KIND_TABLE:
            struct.pack_into('<I', data, 0, SHARED_TABLE)
        if size > 0x320 and struct.unpack_from('<I', data, 0x34C)[0] == MODEL:
            struct.pack_into('<I', data, 0x34C, 1)
        link = o.u32(at) == LINK_TABLE
        if link:
            o.link_made.parts(at, data, pieces)
        own = OWN_PARTS.get(o.u32(at))
        if own:
            own(at, data, pieces)
        pieces.append((at, bytes(data)))
        if size > 0x320 and o.u32(at + 0x408):   # what its sounds are made for
            pieces.append((o.u32(at + 0x408), bytes(o.o.read(o.u32(at + 0x408), 0x1C))))
        if size >= 0x424 and not link and not own:
            self._shape(o.u32(at + 0x414), pieces)
            for off in (0x40C, 0x410):
                self._collider(o.u32(at + off), pieces)

    def _shape(self, at, pieces):
        if at:
            pieces.append((at, bytes(self.orig.o.read(at, SHAPES[self.orig.u32(at)]))))

    def _collider(self, at, pieces):
        if at:
            pieces.append((at, bytes(self.orig.o.read(at, COLLIDER_SIZE))))
            self._shape(self.orig.u32(at + 0x18), pieces)

    def _lists(self, pieces):
        """The collision object's words that are no list, and each list, there or in a room, with something in it."""
        o = self.orig
        blocks = []   # where, its bytes, and the places of its lists
        if o.u32(MGR_PTR):
            data = bytes(o.o.read(MGR, MGR_SIZE))
            pieces += [(MGR + off, data[off:off + n]) for off, n in ((MGR_TAIL, 0x10), (0xBF4C, 2))]
            blocks.append((MGR, data, [MGR_LISTS[0] + 12 * i for i in range(MGR_LISTS[1])] + [CELLS + 12 * i for i in range(CELL_LISTS + 1)]))
        if o.u32(stage_read.OBJECT_PTR) and o.u32(stage_read.OBJECT + 0x38):
            at = o.u32(stage_read.OBJECT + 0x38) + ROOMS
            blocks.append((at, bytes(o.o.read(at, ROOM_SIZE * stage_read.COUNT)),
                           [ROOM_SIZE * r + 0x400 + 12 * i for r in range(stage_read.COUNT) for i in range(21)]))
        blocks.append((TOLD, bytes(o.o.read(TOLD, 12)), [0]))
        for at, data, lists in blocks:
            for off in lists:
                if data[off:off + 12] != words(at + off, at + off, 0):
                    pieces.append((at + off, data[off:off + 12]))

    def _profile_bytes(self, actor):
        first, past = PROFILE_PART
        return bytes(self.orig.o.read(self.orig.u32(stage_read.PROFILES + 4 * actor) + first, past - first)).hex()

    def name_profiles(self):
        """Each profile's second name, which the harness leaves out; and the shape past a profile's four: a ball of no size, for the
        (1, 1, 1) its initializer 0x005E4CE8 copies is itself made after it (0x005A8AD0)."""
        o = self.orig
        o.o.write(NO_SHAPE, struct.pack('<2H3f', 6, 0, 0, 0, 0))
        for i in range(stage_read.ACTOR_COUNT):
            o.put(o.u32(stage_read.PROFILES + 4 * i) + 0x1C, o.u32(NAMES + 8 * i + 4))

    def world_pieces(self, world, whole):
        """The object at 0x00706E20, its table and the actors there, and its lists of place flags."""
        o = self.orig
        u, pieces = o.u32, []
        for a, n in ((0, WORLD_SIZE),) if whole else ((0, 0x38), (WORLD_TAIL, 0x64)):
            data = bytearray(o.o.read(world + a, n))
            off = 0x3DBDC - a
            if off < n:
                struct.pack_into('<I', data, off, self._profile(struct.unpack_from('<I', data, off)[0]))
            pieces.append((world + a, bytes(data)))
        table, n = u(world + 0x3DBC0), u(world + 0x3DBBC)
        if table:
            pieces.append((table, bytes(o.o.read(table, 4 * n))))
            for i in range(n):
                if u(table + 4 * i):
                    self._actor(u(table + 4 * i), pieces)
        if u(world + 0x3DBE4):
            pieces.append((u(world + 0x3DBE4), bytes(o.o.read(u(world + 0x3DBE4), 0x34))))
        if u(world + 0x3DBE8):
            pieces.append((u(world + 0x3DBE8), bytes(o.o.read(u(world + 0x3DBE8), 0x18))))
        return pieces

    def _state(self, answer, whole=False):
        o = self.orig
        u = o.u32
        log, self.log = self.log, []
        pieces = []
        if self.world:
            pieces += self.world_pieces(self.world, whole)
        for a in self.made:
            if a:
                self._actor(a, pieces)
        for s in self.sounds:
            pieces.append((s, bytes(o.o.read(s, SOUND_SIZE))))
            if u(s + 0x14):
                pieces.append((u(s + 0x14), bytes(o.o.read(u(s + 0x14), 0x87))))
        for s in self.shapes:
            self._shape(s, pieces)
        for c in self.colliders:
            self._collider(c, pieces)
        for add in self.more:
            add(pieces)
        self._lists(pieces)
        o.bl = o.course._whole(dict(pieces).items())
        return ('%s;%s' % (answer, ' '.join(log)), [o.course.heap], False)

    def _made(self, at):
        """An actor just made: by the lists it is told apart."""
        self.made.append(at)
        return self._state('%x' % at)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        f = lambda i, n: words(*[x(i + k) for k in range(n)])
        in_heap = lambda run: o.course._in_heap(run)
        call = lambda at, *args: in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        nothing = ('-', [], False)
        self.log = []

        if kind == 'lvnew':
            self.own_size = x(0)
            self.own = o.call(MAKE_HEAP, [x(0), o.course.name, o.course.heap, 1, 0]) if x(0) else 0
            self.made, self.sounds, self.shapes, self.colliders = [], [], [], []
            self.name_profiles()
            put(ACTORS_PTR, 0)
            put(ACTORS_PTR + 4, 0x55)   # cleared when there is no room
            for _ in range(2):   # the second time there is one already
                call(MAKE_WORLD, self.own)
            self.world = u(ACTORS_PTR)
            return self._state('%x,%x' % (self.world, u(ACTORS_PTR + 4)), whole=True)
        if kind == 'lvnames':
            self.name_profiles()
            return nothing
        if kind == 'lvprofs':
            return ' '.join(self._profile_bytes(i) for i in range(stage_read.ACTOR_COUNT)), [], False
        if kind == 'lvfile':
            data = bytes.fromhex(w[1])
            assert len(data) <= PROFILE_ROOM
            write(PROFILE_FILE, data + bytes(PROFILE_ROOM - len(data)))
            o.call(stage_read.MAKE_ITER, [SPACE, PROFILE_FILE])
            # the original's own argument is the profile from its second name on (0x0032507C)
            o.call(READ_PROFILE, [u(stage_read.PROFILES + 4 * x(0)) + 0x18, SPACE], budget=BUDGET)
            return self._profile_bytes(x(0)), [], False
        if kind == 'lvcalled':
            o.call(NAMERS[x(0)], [SPACE, x(1)])
            return o.cstr(u(SPACE + 4)), [], False
        if kind == 'lvfound':
            find, names = FINDERS[x(0)]
            write(SPACE, words(SAFE_STRING, PLACE))
            write(PLACE, b'\0')
            o.call(find, [SPACE])   # its list is filled by the first to ask
            put(SPACE + 4, NO_WEAPON if x(1) == 0xFFFFFFFF else u(names + 8 * x(1) + 4))
            assert o.cstr(u(SPACE + 4)) == w[2]
            return '%x' % o.call(find, [SPACE]), [], False
        if kind == 'lvheaps':
            call(MAKE_HEAPS, self.world, self.own if w[0] == 'g' else 0)
            return self._state('-')
        if kind == 'lvunits':
            put(self.world + 0x20, call(MAKE_UNITS, 0x1800, x(0), o.course.name, 4, 0, 0))
            return self._state('-')
        if kind == 'lvkind':
            call(MAKE_KIND_HEAPS, self.world, x(0))
            lists = stage_read.OBJECT + 0x76AC
            return self._state(','.join('%x' % u(u(lists + 8) + 4 * i) for i in range(u(lists))))
        if kind == 'lvlists':
            write(LISTS, bytes(4 * 16))
            write(stage_read.OBJECT + 0x76AC, words(0, x(0), LISTS))
            return nothing
        if kind == 'lvdel':
            o.call(u(u(self.own) + 0x10), [self.own], budget=BUDGET)
            write(self.own, bytes(self.own_size))   # as 'jheap' leaves the memory it gives out
            left = '%x,%x' % (u(ACTORS_PTR), u(ACTORS_PTR + 4))
            put(ACTORS_PTR, 0)   # with its disposer's place cleared it stays
            self.world, self.made = 0, []
            return self._state(left)
        if kind == 'lvgone':
            put({'actors': ACTORS_PTR, 'disposer': ACTORS_PTR + 4, 'map': stage_read.OBJECT_PTR, 'root': ROOT_PTR}[w[0]], 0)
            return nothing
        if kind == 'lvmgr':
            write(CODE, words(BX_LR, BX_LR))
            o.uc.ctl_flush_tb()
            write(VTABLE, words(0, 0, 0, 0, CODE, CODE + 4))
            write(TARGETS, bytes(0x600))
            write(TOLD, words(TOLD, TOLD, 0))
            write(MGR, bytes(MGR_SIZE))
            self.targets = {}
            put(MGR_PTR, 0)
            if x(0):
                assert o.call_until(MAKE_MGR, MGR_MADE, [MGR])[0]
                put(MGR + 0xBF48, 0x104)   # what the rest of it does to the bytes compared here
                put(MGR_PTR, MGR)
            return nothing
        if kind == 'lvroom':
            write(u(ROOM_PTR) + 0x18, words(x(0)))
            write(u(ROOM_PTR) + 0x6A, struct.pack('<H', x(1)))
            return nothing
        if kind == 'lvview':
            put(VIEW_PTR, 0 if w[0] == 'none' else VIEW)
            put(VIEW + 0x18, 0 if w[0] == 'bare' else CAMERA)
            if len(w) > 1:
                write(CAMERA + 0x118, f(0, 12))
            return nothing
        if kind == 'lvfx':
            write(FX, bytes(0x300))
            write(FX_WORDS, bytes(0x40))
            put(FX_PTR, 0 if w[0] == 'none' else FX)
            put(FX + 0x30, 0 if w[0] == 'bare' else FX_POOL)
            put(FX_POOL + 0x20, 0 if w[0] == 'empty' else FX_LIST)
            write(FX_LIST, words(0, 2, 0, 0) if w[0] == 'lost' else words(0, x(0) if w[0][0] in '0123456789' else 0, FX_WORDS, 0))
            if len(w) > 1:
                write(FX_FILE, bytes.fromhex(w[2]))
                put(FX_WORDS + 4 * x(1), FX_FILE)
            return nothing
        if kind == 'lvlink':
            put(LINK_PTR, 0 if w[0] == 'none' else LINK)
            put(LINK + 0x1C, 0 if w[0] == 'bare' else LINK_PLACE)
            if len(w) > 1:
                write(LINK_PLACE, f(0, 3))
            return nothing
        if kind == 'lvgo':
            put(LINK + 0x14, 0 if w[0] == 'none' else LINK_STATE)
            self.go = 0 if w[0] == 'none' else x(0)
            return nothing
        if kind == 'lvstand':
            self.stands[x(0)] = struct.unpack('<3f', f(1, 3))
            return nothing
        if kind == 'lvexit':
            write(RECORD + 0x28, struct.pack('<H', x(0)))
            write(RECORD + 0x3E, struct.pack('<2H', x(1), x(2)))
            return nothing
        if kind == 'lvprof':
            p = u(stage_read.PROFILES + 4 * x(0))
            write(p + 0x23, bytes([x(1)]))
            put(p + 0x34, x(2))
            put(p + 0xE8 + 0x34, x(3))
            for i in range(4):
                s = [0, 0x3F800000, 0x3F800000, 0x3F800000] if w[4 + i] == '-' else [int(v, 16) for v in w[4 + i].split(',')]
                write(p + 0x38 + 0x10 * i, struct.pack('<HH3I', s[0] & 0xFFFF, 1, *s[1:]))
            return nothing
        stage = u(stage_read.OBJECT + 0x38)
        if kind == 'lvstage':
            if w[0] != '-':
                put(stage + 0x15B3C, x(0))
            write(stage + 0x15B40, struct.pack('<h', s16(w[1])))
            return nothing
        if kind == 'lvbox':
            r = stage + ROOMS + ROOM_SIZE * x(0)
            put(r + 0x3C0, x(1))
            write(r + 0x1C + 0x2A, struct.pack('<H', x(2)))
            write(r + 0x2E4, bytes([x(3) & 0xFF]))
            write(r + 4, f(4, 6))
            return nothing
        if kind == 'lvent':
            e = stage + stage_read.ENTRANCES + stage_read.ENTRANCE_SIZE * x(0)
            write(e + 0x20, struct.pack('<H', x(1)))
            write(e, f(2, 3))
            return nothing
        if kind == 'lvrec':
            r = bytearray(stage_read.RECORD_SIZE)
            struct.pack_into('<I', r, 0, u(stage_read.PROFILES + 4 * x(0)) if w[0] != 'none' else 0)
            r[4:0x28] = f(10, 9)
            struct.pack_into('<2B2H', r, 0x30, x(6), x(7), x(8), x(9))
            struct.pack_into('<I', r, 0x48, x(1))
            struct.pack_into('<hhHh', r, 0x50, s16(w[2]), 0, x(4), s16(w[5]))
            struct.pack_into('<I', r, 0x2C0, x(3))
            r[0x58] = len(w) - 19
            for i, v in enumerate(w[19:]):
                struct.pack_into('<h', r, 0x5A + 6 * i, s16(v))
            write(RECORD, r)
            return nothing
        if kind == 'lvmake':
            if w[0] in 'ml':
                return self._made(call(CLIP_MAKER if w[0] == 'm' else LOAD_MAKER, RECORD))
            at, size = CLASSES['s' if w[0] == 'k' else w[0]]
            actor = in_heap(lambda: o.call(at, [o.call(NEW, [size]), RECORD], budget=BUDGET))
            if w[0] == 'k':
                write(KIND_TABLE, bytes(o.o.read(SHARED_TABLE, 0x50)))
                put(KIND_TABLE + 0x38, KIND_SLOT38)
                write(KIND_SLOT38, words(0xE3A00001, BX_LR))   # mov r0, #1; bx lr
                o.uc.ctl_flush_tb()
                put(actor, KIND_TABLE)
            return self._made(actor)
        if kind == 'lvspawn':
            got = call(SPAWN, u(ACTORS_PTR), RECORD, x(0))
            return self._state('%x' % (u(got + 0x2CC) if got else 0))
        if kind == 'lvobjs':
            write(stage_read.ORIGIN, bytes(12))
            call(stage_read.LOAD, o.stage.file, stage_read.ORIGIN)
            queue, n = u(self.world + 0x28), u(self.world + 0x34)
            assert u(self.world + 0x30) == 0
            kept = [bytes(o.o.read(queue + stage_read.RECORD_SIZE * i, stage_read.RECORD_SIZE)) for i in range(n)]
            kept = [r for r in kept if u(struct.unpack_from('<I', r)[0] + 4) in PORTED_MAKERS]
            write(queue, b''.join(kept))
            put(self.world + 0x34, len(kept))
            return self._state('%x,%x' % (n, len(kept)))
        if kind == 'lvframe':
            for _ in range(x(0)):
                call(FRAME, u(ACTORS_PTR))
            self.made = []
            return self._state('-')
        if kind == 'lvshape':
            got = call(ACTOR_SHAPE, u(RECORD) + 0x18, RECORD, x(0))
            self.shapes += [got] if got else []
            return self._state('%x' % got)
        if kind == 'lvloose':
            write(SPACE, words(x(0)))
            got = call(MAKE_SHAPE, SPACE)
            self.shapes += [got] if got else []
            return self._state('%x' % got)
        if kind == 'lvupdate':
            for _ in range(x(1)):
                call(UPDATE_SHAPE, self.shapes[x(0)])
            return self._state('-')
        if kind == 'lvput':
            s = self.shapes[x(0)]
            write(s + 4, f(1, 3))
            write(s + 0x58, f(4, 12)[:SHAPES[u(s)] - 0x58])
            return nothing
        if kind == 'lvcol':
            c = in_heap(lambda: o.call(MAKE_COLLIDER, [o.call(NEW, [COLLIDER_SIZE])]))
            self.colliders.append(c)
            shape = 0 if w[1] == 'none' else self.shapes[x(1)]
            if x(0):   # an owned shape: a made-up box, 0x68 its number (the matrix's second)
                put(c + 0x10, shape)
            else:
                put(c + 0x18, shape)
            write(SPACE, words(x(2)))
            call(SET_ACTOR, c, SPACE)
            if w[3] != '-':
                write(c + 0x2C, struct.pack('<h', s16(w[3])))
            call(UPDATE_COLLIDER, c)
            if x(5) != 2:
                call(ADD_TO_ROOM if x(5) else ADD, u(MGR_PTR), c, x(4))
            return self._state('-')
        if kind == 'lvcolout':
            call(TAKE_OUT, u(MGR_PTR), self.colliders[x(0)])
            return self._state('-')
        if kind == 'lvcoldrop':
            call(DROP_COLLIDER, self.colliders.pop(x(0)))
            return self._state('-')
        if kind == 'lvcoladd':
            call(ADD_TO_ROOM if x(2) else ADD, u(MGR_PTR), self.colliders[x(0)], x(1))
            return self._state('-')
        if kind == 'lvhalf':
            o.call(HALF_SIZE, [u(RECORD) + 0x18, RECORD, x(0), x(1)])   # its answer is in s0
            return self._state('%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0))
        if kind == 'lvagain':
            call(ADD_FLAGS, u(stage_read.OBJECT_PTR), u(self.world + 0x3DBE4) + 0xC * x(0))
            return self._state('%x' % u(stage_read.OBJECT + 0x76AC))
        if kind == 'lvreact':
            return self._state('%x' % self._profile(call(REACTION, u(RECORD) + 0x18, x(0))))
        if kind == 'lvfind':
            return self._state('%x' % (call(FIND_ENTRANCE, u(stage_read.OBJECT_PTR), SPACE if x(1) else 0, x(0)) & 0xFF))
        if kind == 'lvask':
            write(SPACE, bytes(24))
            write(PLACE, bytes(12))
            write(QUERY, words(PLACE, 0, 0, x(2)) + struct.pack('<hH', -1, 0) + words(0xFF, 0, 0, 0))
            if w[0] == '-':
                got = call(ASK_EVERYWHERE, MGR, SPACE, x(1), QUERY)
            else:
                got = call(ASK_ROOM, MGR, stage + ROOMS + ROOM_SIZE * x(0) + 0x400, SPACE, x(1), QUERY)
            return self._state('%x,%s' % (got & 0xFF, ','.join('%x' % v for v in struct.unpack('<6I', o.o.read(SPACE, 24)))))
        if kind == 'lvtable':
            call(MAKE_TABLE, self.world + 0x3DBBC, 0, x(0))
            return self._state('-')
        if kind == 'lvtarget':
            at = TARGETS + 0x80 * x(0)
            head = (MGR + 0x10 if x(2) & 0x80000000 else stage + ROOMS + ROOM_SIZE * x(2) + 0x400) + 12 * x(1)
            write(at, words(VTABLE, 0, 0, at) + bytes(4) + words(x(3)))
            write(at + 0x61, bytes([x(4)]))
            self.stands.pop(x(0), None)
            self.targets[x(0)] = (x(5), x(6), struct.unpack('<6f', f(7, 6)))
            last = u(head)
            write(at + 4, words(last, head))
            put(last + 4, at + 4)
            put(head, at + 4)
            put(head + 8, u(head + 8) + 1)
            return nothing
        if kind == 'lvquery':
            place = w[2] != 'none'
            if place:
                write(PLACE, words(*[int(v, 16) for v in w[2].split(',')]))
            shape = 0 if w[3] == 'none' else self.shapes[x(3)]
            write(QUERY, words(PLACE if place else 0, 0, x(5), x(0)) + struct.pack('<hH', s16(w[4]), 0) + words(0xFF, 0, shape, 0))
            got = call(QUERY_ALL, u(MGR_PTR), QUERY, x(1))
            return self._state('%x,%s' % (got & 0xFF, bytes(o.o.read(PLACE, 12)).hex() if place else '-'))

        if kind == 'lvsnd':
            s = self.sounds[x(0)]
            if x(1) in (0x14, 0x30):
                put(s + x(1), x(2))
            else:
                write(s + x(1), bytes([x(2)]))
            return nothing

        # the rest are of the actor i: of those made alone, or in the table
        actor = self.made[x(0)] if self.made else u(u(self.world + 0x3DBC0) + 4 * x(0))
        if kind == 'lvset':
            write(actor + x(1), struct.pack('<I', MODEL if x(1) == 0x34C and x(3) else x(3))[:x(2)])
            put(MODEL + 0x150, COLORS)
            write(COLORS, b'\xFF' * 0x28)
            return nothing
        if kind == 'lvsound':
            for _ in range(x(1)):
                s = in_heap(lambda: o.call(MAKE_SOUND, [o.call(NEW, [SOUND_SIZE])]))
                self.sounds.append(s)
                head = actor + 0x3F8
                last = u(head)
                write(s + 0x20, words(last, head))
                put(last + 4, s + 0x20)
                put(head, s + 0x20)
                put(head + 8, u(head + 8) + 1)
            return self._state('-')
        if kind == 'lvtold':
            node = actor + 0x2F4
            if x(1):
                write(node, words(TOLD, TOLD))
                put(node + 0xC, TOLD)
                write(TOLD, words(node, node, 1))
            write(actor + 0x31C, b'\1')
            return self._state('-')
        if kind == 'lvsndat':
            put(actor + x(1), 0 if w[2] == 'none' else self.sounds[x(2)])
            return nothing
        assert kind == 'lvdo'
        args = [int(v, 16) for v in w[2:]]
        table = u(actor)
        if w[1] == 'touches':
            got = call(TOUCHES, actor, self.shapes[args[0]] if self.shapes else u(actor + 0x414), 0, args[1], 0)
        elif w[1] == 'held':
            write(SPACE, words(VTABLE + 0x14, args[0]))
            put(actor + 0x41C, SPACE)
            got = call(u(table + 0x4C) if len(args) > 1 else HELD, actor)
            put(actor + 0x41C, 0)
            if len(args) > 1:   # what it does with Link inside
                got = 0
        elif w[1] == 'drop':
            call(u(table + 0xC), actor)
            self.made.remove(actor)
            got = 0
        elif w[1] == 'place':
            write(actor + 0x3D0, words(*args))
            return nothing
        elif w[1] == 's48':
            text = lambda at, who: o.cstr(u(call(u(at), who) + 4))
            return self._state(text(table + 0x48, actor) + '|' + text(u(actor + 0x320) + 0x24, actor + 0x320))
        else:
            at = u(table + int(w[1][1:], 16)) if w[1][0] == 's' else int(w[1], 16)
            got = call(at, actor, *args)
            if w[1] not in ('s18', 's34', 's38', '4eceb0'):   # what gives an answer
                got = 0
            if w[1] == 's44' and u(actor + 0x34C):
                return self._state('0:%x,%x' % (o.u8(COLORS + 1), o.u8(COLORS + 0x15)))
        return self._state('%x' % (got & 0xFF))
