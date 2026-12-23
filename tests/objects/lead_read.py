"""How far ahead of Link the camera looks (src/game/common/follow_lead.cpp, camera_tags.cpp, way_math.cpp, stage_lookups.cpp's
roomAt) on the original's side of startup_run.py; tests/objects/lead_ops.cpp runs ours. The lead, what is told of Link, he, the
camera and the actors are of the test's making, each number of them as given; the rooms are those of stage_read.py's 'tstage'.
Numbers are hex, floats their bits.

  'ldnew'                   all as fresh ones: a lead of 0x003704C8's, no actors; the words the lead reads are set as at start-up
  'ldput k v ...'           the fields k (FIELDS) are v
  'ldno k'                  that part (PARTS) is not there
  'ldactor i tag|area|other kind number gone ready arg3 o o o p p p b b b b b b [none]'   the i-th actor, the last of the table: a
                            TagCameraOffset, an AreaCameraOffset or an Actor006F64F4, of the kind, with the number, its +0x2D7,
                            its +0x40C, its "ARG" 3, its offset, its place and the box of its shape (or no shape)
  'ldstep [k v ...]'        those fields given, then 0x0036FA58: the lead after it, and each actor's +0x2D7
  'ldrun n'                 the same n times, each told
  'ldsettle [k v ...]'      0x0036F590
  'ldzoom [k v ...]'        0x0029FA1C
  'ldarea x y z'            0x00589050
  'ldtag i'                 0x0054729C on the actor i
  'ldis i tag|area|between|base'   the type check of the actor i (slot +0x00)
  'ldrooms n', 'ldroom i min min min max max max mid mid mid'   the stage has n rooms; one's box and middle
  'ldat x y z'              0x00581D48. 'ldhere x y z': that is then the room Link is in: it, and 0x00581D60's answer
  'ldway angle length', 'ldangle x y z', 'ldshort x y z most', 'ldaim'   0x004D80A4, 0x0068C690, 0x004D8490, 0x0053F400
  'ldview flags v*12 p*16'  the top cameras' view and projection, the ones the flags name; 'ldview none|bare': no render singleton;
                            no cameras
  'ldsides x y z across [up]'   0x00588F28; with no `up`, 0x00588F20
"""
import struct

import arm_original
import stage_read

OPS = ('ldnew', 'ldput', 'ldno', 'ldactor', 'ldstep', 'ldrun', 'ldsettle', 'ldzoom', 'ldarea', 'ldtag', 'ldis', 'ldrooms', 'ldroom', 'ldat',
       'ldhere', 'ldway', 'ldangle', 'ldshort', 'ldaim', 'ldview', 'ldsides')
AT = arm_original.HEAP + 0x368000   # apart from the other modules' areas
LEAD, ZOOM, SUBJECT, CAMERA, LINK, PART14, PART48 = AT, AT + 0x80, AT + 0x100, AT + 0x200, AT + 0x300, AT + 0x380, AT + 0x400
PLACE, UP, LOOK, FROM, HERE, ARGS, ALONE = AT + 0x480, AT + 0x4A0, AT + 0x4C0, AT + 0x4D0, AT + 0x4E0, AT + 0x500, AT + 0x540
TABLE, ACTORS, ACTOR_SIZE, COUNT, SHAPES, PROFILES = AT + 0x600, AT + 0x800, 0x440, 6, AT + 0x2400, AT + 0x2800
SET, SINGLETON = AT + 0x4000, AT + 0x5000   # of the singleton only +0x28D0
WORLD, SLOTS = stage_read.ACTORS, 0x3DBBC   # its table: how many at most, the first, the first free place, the end
CAMERA_PTR, LINK_PTR, WORLD_PTR, SINGLETON_PTR = 0x00708998, 0x0070FB60, 0x00706E20, 0x0070B960
MAP_PTR = stage_read.OBJECT_PTR
INITIALIZER = 0x005EE298   # the words at 0x00708920: stores only
MAKE, STEP, SETTLE, ZOOM_STEP, AREA, TAG_ROOM = 0x003704C8, 0x0036FA58, 0x0036F590, 0x0029FA1C, 0x00589050, 0x0054729C
ROOM_AT, ROOM_NUMBER, WAY, ANGLE, SHORT, AIM, SIDES, SIDES_BOTH = (0x00581D48, 0x00581D60, 0x004D80A4, 0x0068C690, 0x004D8490,
                                                                 0x0053F400, 0x00588F28, 0x00588F20)
VTABLES = {'tag': 0x006DD840, 'area': 0x006DD9D8, 'other': 0x006C7D70}
TYPES = {'tag': 0x00726854, 'area': 0x00726864, 'between': 0x00725B48, 'base': 0x007278DC}
FIELDS = {'ratio': (LEAD + 0xC, 'I'), 'room': (LEAD + 0x18, 'H'), 'm1a': (LEAD + 0x1A, 'H'), 'kind': (SUBJECT, 'B'),
          'speed': (SUBJECT + 8, 'I'), 'way': (SUBJECT + 0xC, 'I'), 'still': (SUBJECT + 0x1C, 'H'), 'up': (UP + 4, 'I'),
          'aim': (PART48 + 0x58, 'I'), 'look': (LOOK, 'I'), 'alone': (ALONE, 'I'), 'lx': (PLACE, 'I'), 'ly': (PLACE + 4, 'I'),
          'lz': (PLACE + 8, 'I'), 'z04': (ZOOM + 4, 'I'), 'z08': (ZOOM + 8, 'I'), 'z0c': (ZOOM + 0xC, 'I'), 'z10': (ZOOM + 0x10, 'I'),
          'z14': (ZOOM + 0x14, 'I'), 'z18': (ZOOM + 0x18, 'I')}
FIELDS.update({'m%x' % i: (LEAD + i, 'B') for i in range(0x10, 0x18)})
FIELDS.update({'n%d' % i: (CAMERA + 0xC0 + 4 * i, 'I') for i in range(8)})
for _name, _at in (('now', LEAD), ('tag', LEAD + 0x1C), ('in', LEAD + 0x28), ('area', LEAD + 0x34), ('lim', LEAD + 0x40),
                   ('push', SUBJECT + 0x10), ('from', FROM), ('at', HERE)):
    FIELDS.update({'%s%d' % (_name, _i): (_at + 4 * _i, 'I') for _i in range(3)})
PARTS = {'link': (LINK_PTR,), 'part14': (LINK + 0x14,), 'part48': (PART14 + 0x48,), 'place': (LINK + 0x1C,), 'look': (LINK + 0x24,),
         'camera': (CAMERA_PTR,), 'actors': (WORLD_PTR,), 'table': (WORLD + SLOTS + 4, WORLD + SLOTS + 12)}


class LeadOps:
    def __init__(self, orig):
        self.orig = orig

    def _words(self, at, n):
        return ','.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    def _lead(self):
        read = self.orig.o.read
        actors = ''.join('%x' % read(ACTORS + ACTOR_SIZE * i + 0x2D7, 1)[0] if self.orig.u32(ACTORS + ACTOR_SIZE * i) else '-'
                         for i in range(COUNT))
        return ','.join([self._words(LEAD, 4)] + ['%x' % v for v in struct.unpack('<8B2H', read(LEAD + 0x10, 12))] +
                        [self._words(LEAD + 0x1C, 12), actors])

    def _put(self, w):
        for name, v in zip(w[::2], w[1::2]):
            at, width = FIELDS[name]
            self.orig.o.write(at, struct.pack('<' + width, int(v, 16)))

    def _step(self):
        o = self.orig
        o.call(STEP, [LEAD, SUBJECT, FROM, o.u32(ALONE)])
        return self._lead()

    def op(self, kind, rest):
        w = rest.split()
        return self._op(kind, w, [int(e, 16) if all(c in '0123456789abcdef' for c in e) else 0 for e in w]), [], False

    def _op(self, kind, w, words):
        o = self.orig
        write = o.o.write
        if kind == 'ldnew':
            write(AT, bytes(0x4000))
            write(WORLD + SLOTS, struct.pack('<4I', COUNT, TABLE, 0, TABLE))
            o.call(INITIALIZER, [])
            o.call(MAKE, [LEAD])
            for at, v in ((CAMERA_PTR, CAMERA), (LINK_PTR, LINK), (WORLD_PTR, WORLD), (LINK + 0x14, PART14), (PART14 + 0x48, PART48),
                          (LINK + 0x1C, PLACE), (LINK + 0x24, LOOK), (SUBJECT + 4, HERE), (SUBJECT + 0x20, UP), (UP + 4, 0x3F800000)):
                o.put(at, v)
            return '-'
        if kind == 'ldput':
            self._put(w)
            return '-'
        if kind == 'ldno':
            for at in PARTS[w[0]]:
                o.put(at, 0)
            return '-'
        if kind == 'ldactor':
            i, v = words[0], words[7:19]
            at, shape, profile = ACTORS + ACTOR_SIZE * i, SHAPES + 0x60 * i, PROFILES + 0x10 * i
            write(at, bytes(ACTOR_SIZE))
            o.put(at, VTABLES[w[1]])
            o.put(at + 0x2D0, profile)
            o.put(profile + 8, words[2])
            o.put(at + 0x2CC, words[3])
            write(at + 0x2D7, bytes([words[4]]))
            write(at + 0x32, struct.pack('<H', words[6]))
            write(at + 0x3D0, struct.pack('<3I', *v[3:6]))
            if w[1] != 'other':
                write(at + 0x40C, bytes([words[5]]))
                write(at + (0x414 if w[1] == 'area' else 0x410), struct.pack('<3I', *v[:3]))
            if w[1] == 'area':
                o.put(at + 0x410, 0 if len(w) > 19 else shape)
                write(shape + 0x34, struct.pack('<6I', *v[6:12]))
            o.put(TABLE + 4 * i, at)
            o.put(WORLD + SLOTS + 12, TABLE + 4 * (i + 1))
            return '-'
        if kind == 'ldstep':
            self._put(w)
            return self._step()
        if kind == 'ldrun':
            return ';'.join(self._step() for _ in range(words[0]))
        if kind == 'ldsettle':
            self._put(w)
            o.call(SETTLE, [LEAD])
            return self._lead()
        if kind == 'ldzoom':
            self._put(w)
            o.call(ZOOM_STEP, [ZOOM])
            return self._words(ZOOM + 4, 6)
        if kind == 'ldtag':
            return '%x' % o.call(TAG_ROOM, [ACTORS + ACTOR_SIZE * words[0]])
        if kind == 'ldis':
            at = ACTORS + ACTOR_SIZE * words[0]
            return '%x' % o.call(o.u32(o.u32(at)), [at, TYPES[w[1]]])
        if kind == 'ldaim':
            return '%x' % o.call(AIM, [o.u32(LINK_PTR)])
        stage = o.u32(stage_read.OBJECT + 0x38)
        if kind == 'ldrooms':
            o.put(stage + 0x15B3C, words[0])
            return '-'
        if kind == 'ldroom':
            room = stage + 0x183C + 0x50C * words[0]
            write(room + 4, struct.pack('<6I', *words[1:7]))
            write(room + 0x3C4, struct.pack('<3I', *words[7:10]))
            return '-'
        if kind == 'ldview':
            write(SET, bytes(0x80C))
            o.put(SINGLETON_PTR, 0 if w[0] == 'none' else SINGLETON)
            o.put(SINGLETON + 0x28D0, 0 if w[0] == 'bare' else SET)
            if w[0] not in ('none', 'bare'):
                o.put(SET + 0x2C8, words[0])
                write(SET + (0x194 if words[0] & 1 else 0x14), struct.pack('<12I', *words[1:13]))
                write(SET + (0x1FC if words[0] & 2 else 0x70), struct.pack('<16I', *words[13:29]))
            return '-'
        # the rest take a vector
        write(ARGS, struct.pack('<3I', *([0x41100000] * 3 if kind in ('ldway', 'ldarea') else words[:3])))
        if kind == 'ldarea':
            write(ARGS + 0x10, struct.pack('<3I', *words[:3]))
            return '%x,' % o.call(AREA, [o.u32(CAMERA_PTR), ARGS, ARGS + 0x10]) + self._words(ARGS, 3)
        if kind == 'ldat':
            return '%x' % o.call(ROOM_AT, [o.u32(MAP_PTR), ARGS])
        if kind == 'ldhere':
            room = o.call(ROOM_AT, [o.u32(MAP_PTR), ARGS])
            write(stage + 0x15B40, struct.pack('<H', room & 0xFFFF))
            return '%x,%x' % (room, o.call(ROOM_NUMBER, [o.u32(MAP_PTR)]))
        if kind == 'ldway':
            o.call(WAY, [ARGS, words[0]], [words[1]])
            return self._words(ARGS, 3)
        if kind == 'ldangle':
            return '%x' % o.call(ANGLE, [ARGS])
        if kind == 'ldshort':
            return '%x,' % o.call(SHORT, [ARGS], [words[3]]) + self._words(ARGS, 3)
        # 'ldsides'
        return '%x' % (o.call(SIDES, [0, ARGS], words[3:5]) if len(w) > 4 else o.call(SIDES_BOTH, [0, ARGS], [words[3]]))
