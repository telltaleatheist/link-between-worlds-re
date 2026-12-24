"""The play camera (src/game/common/play_camera.cpp, follow_view.cpp) on the original's side of startup_run.py, after main;
tests/objects/play_camera_ops.cpp runs ours. The rooms are those of stage_read.py's 'tstage', with camera_read.py's areas and
place, and the camera is made in the heap of course_read.py's 'jheap', its free bytes cleared, so what the original leaves unset
reads 0. Numbers are hex, floats their bits.

  'pvscreen x0 y0 x1 y1'   the render task has a top viewport of these corners; 'pvscreen none|bare': no render task; none in it.
                           It runs the static initializers of the words the camera reads too, which the tests' boot leaves out
  'pvrender [w]'           a render singleton whose top camera set is cleared, w its +0x2C8; 'pvrender none|bare': no singleton; no set
  'pvrow now|own|flat|field v ...'   the ten words of a row of the values at 0x00708A50; 'pvrow none': none there
  'pvlink [k=v ...]'       Link (0x0070FB60), upright but for what is given (LINK_FIELDS); 'pvlink no k': that part of him is not there
  'pvtell'                 0x0052E94C: what he tells the camera
  'pvmake'                 0x004ED408 with none made; 'pvagain' with one there
  'pvdrop [old]'           0x004ED47C on its disposer, or on that of the one before it
  'pvput k v'              the field k (FIELDS) is v
  'pvback'                 0x004ED394
  'pvplace'                0x004ED2F4
  'pvkind'                 0x004ED868
  'pvgo yaw [floor]'       0x0034F5B8 on the first view with what Link tells, or that room's floor
  'pvreset yaw'            0x0034CC9C on it. 'pvflat': 0x0034E344
  'pvhold x y z f f f d [l l l]'   0x003517A4: a place, the one followed, the distance, the last place
  'pvlead held flags|-'    0x005581D4 on its +0x44
  'pveye first d'          0x0034DF14 with the view's pose
  'pvmore moving'          0x005548EC
  'pvshow [proj|look]'     0x0013080C and 0x0012FD38 with the view's, or one of them
  'pvaround x y z p y d', 'pvnear v v v g g g ratio least most', 'pvangle x z'   0x004D7FBC, 0x004D838C, 0x004904CC
  'pvstack count start poses vectors [n ...]'   the ring of views has `count` stand-ins from `start` on, the first of them the last
                           made, then 0x001E89AC: each stand-in left takes the next n (0) off the count itself. What was called
                           on which, and the words after
  'pvfull n'               the ring of views holds n at most
  'pvstep [k v ...]'       those fields given, then 0x004ED740: a frame. Which stand-in was stepped, with what
  'pvplaced i t t t f p y d d s n o o o'   the view of one place in the ring's place i, the current one: its target, field of
                           view, pitch, yaw, distance, 3D and offset. 'pvcurrent i|none': another one is
  'pvstand i'              the view that follows Link there is a stand-in from here on: its step (slot +0x10, not ported) gives
                           the next of the poses 'pvpose e e e t t t f' laid by, or leaves the pose; the one
                           after 'pvpose none' leaves no current view
  'pvshake up|side frames size speed cosine delay'   a shake started, as a fresh one is
  'pvfader none|hole i|i state n'   no fader set; one with no task at i; one whose task i has the state, n entries in its list
  'pvsound none|bare|a0 first [no18|noears]'   no sound system; one with no 3D part; one with, its +0xA0 and its listener's +0x60
  'pvlean m ...'           0x0012FDD0 with a view matrix of these twelve
  'pvhear e e e t t t f'   0x00149D98 with a view at e that looks at t
  'pvtan angle'            0x00115194
  'pvis i placed|follow|base'   the type check of the view there (slot +0x00)
  'pvlook i frames mode l l l t t t f p y d d s n o o o m'   0x00120FBC: a view laid over the others, its number kept as i: the
                           limits, the place, and how it is looked at (the last word its two halves). Its answer and number
  'pvasked ...'     the same as Link's states ask for it (ours: the game's host), and what it answers left out
  'pvlookon i t t t f ...'   0x001E8268 with the number i: the place and how it is looked at
  'pvaway i frames mode [quiet]'   0x001212EC with the number i: its answer, the number, and what stand-ins were told
  'pvresume [alone]'       0x0034F534 on the view that follows Link; alone: with no play camera to be had meanwhile
  'pvall'                  the camera as it is, after a 'quiet' one
  'pvhandle i v'           the number kept as i is v
  'pvwatch'                a stop from here on prints the camera as it is at the stop
"""
import struct

import arm_original
import stage_read

OPS = ('pvscreen', 'pvrender', 'pvrow', 'pvlink', 'pvtell', 'pvmake', 'pvagain', 'pvdrop', 'pvput', 'pvback', 'pvplace', 'pvkind',
       'pvgo', 'pvreset', 'pvflat', 'pvhold', 'pvlead', 'pveye', 'pvmore', 'pvshow', 'pvaround', 'pvnear', 'pvangle', 'pvstack',
       'pvfull', 'pvwatch', 'pvstep', 'pvplaced', 'pvcurrent', 'pvstand', 'pvpose', 'pvshake', 'pvfader', 'pvsound', 'pvlean', 'pvhear',
       'pvtan', 'pvis', 'pvlook', 'pvasked', 'pvlookon', 'pvaway', 'pvresume', 'pvall', 'pvhandle')
AT = arm_original.HEAP + 0x360000   # apart from the other modules' areas
VALUES, TASK, SCREEN, SUBJECT, ARGS = AT, AT + 0x800, AT + 0xA00, AT + 0xB00, AT + 0xC00
SINGLETON, SET, SET_SIZE = AT + 0x1000, AT + 0x4000, 0x80C
LINK, PLAYER, PART18, PART28 = AT + 0x5000, AT + 0x5100, AT + 0x5800, AT + 0x5E00
PART5FC, PART604, PART614, PART618 = AT + 0x5E80, AT + 0x5F00, AT + 0x6300, AT + 0x6380
STUB_TABLE, STUB_LEAVE, STUB_RESUME, STUB_STEP, STUB_DISTANCE = AT + 0x7000, AT + 0x7100, AT + 0x7110, AT + 0x7118, AT + 0x7120
HANDLES, LOOK = AT + 0x7180, AT + 0x71A0
LOOK_TO, LOOK_ON, LOOK_AWAY, RESUME = 0x00120FBC, 0x001E8268, 0x001212EC, 0x0034F534
SOUND, EARS, LISTENER, ENGINE = AT + 0x7200, AT + 0x7300, AT + 0x7400, AT + 0x7500
FADER_SET, IDLE, NOT_IDLE = AT + 0x7600, AT + 0x7700, AT + 0x7A00
TOWER = AT + 0x8000   # follow_read.py's
SOUND_PTR, FADERS_PTR = 0x00711F50, 0x00712450
STEP, LEAN, HEAR, TANGENT = 0x004ED740, 0x0012FDD0, 0x00149D98, 0x00115194
IS_PLACED, IS_FOLLOW, PLACED_TABLE = 0x00548610, 0x00554DC0, 0x006DDE40
TYPES = {'placed': 0x00726894, 'follow': 0x00726C2C, 'base': 0x00726418}
CAMERA, DISPOSER, VALUES_PTR, TASK_PTR, SINGLETON_PTR, LINK_PTR = 0x00708998, 0x0070899C, 0x00708A50, 0x00712F70, 0x0070B960, 0x0070FB60
CREATE, DROP, BACK, PLACE, KIND, TELL = 0x004ED408, 0x004ED47C, 0x004ED394, 0x004ED2F4, 0x004ED868, 0x0052E94C
GO, RESET, FLAT, HOLD, LEAD, EYE, MORE = 0x0034F5B8, 0x0034CC9C, 0x0034E344, 0x003517A4, 0x005581D4, 0x0034DF14, 0x005548EC
SHOW_PROJECTION, SHOW_LOOK, AROUND, NEAR, ANGLE, LEAVE_ALL = 0x0013080C, 0x0012FD38, 0x004D7FBC, 0x004D838C, 0x004904CC, 0x001E89AC
# the words at 0x00708948, 0x00708920, 0x00710DA8, 0x00709A38 and 0x0070B968: stores only
INITIALIZERS = (0x005A3F14, 0x005EE298, 0x005E32F8, 0x005F3414, 0x005A5A6C)
STOPS = (0x0034F760, 0x003516F4, 0x00670D14, 0x0066FA50)
SIZES = {'camera': 0x100, 'view': 0x1F8, 'shakes': 0x44, 'states': 0xF0C}
STATE_SIZE = 0x2D0
ROWS = {'now': 0x10, 'own': 0x538, 'flat': 0x560, 'field': 0x588}
LINK_FIELDS = {'flat': (PART28 + 4, 'I'), 'fx': (PART28 + 8, 'I'), 'fz': (PART28 + 0x10, 'I'), 'own': (PLAYER + 0x5B0, 'I'),
               'p24': (PART5FC + 0x24, 'I'), 'p2c': (PART5FC + 0x2C, 'I'), 't5c': (PART604 + 0x5C, 'I'), 't324': (PART604 + 0x324, 'B'),
               't328': (PART604 + 0x328, 'H'), 'kind': (PART614 + 0x42, 'H'), 'z2c': (PART618 + 0x2C, 'B'), 'px': (PART618 + 0x14, 'I'),
               'py': (PART618 + 0x18, 'I'), 'pz': (PART618 + 0x1C, 'I'), 'a3dc': (PLAYER + 0x3DC, 'I'), 'a3e4': (PLAYER + 0x3E4, 'I'),
               'way': (PLAYER + 0x3E8, 'I'), 'v0': (PART18 + 0x4E4, 'I'), 'v1': (PART18 + 0x4E8, 'I'), 'v2': (PART18 + 0x4EC, 'I')}
LINK_PARTS = {'link': LINK_PTR, 'part18': LINK + 0x18, 'part28': LINK + 0x28, 'player': LINK + 0x10, 'part5fc': PLAYER + 0x5FC,
              'part604': PLAYER + 0x604, 'part614': PLAYER + 0x614, 'part618': PLAYER + 0x618}
# a field: (the object, its offset, its width). c the camera, v its view, s its states, f the first of them
FIELDS = {'more': ('c', 0x80, 'I'), 'm84': ('c', 0x84, 'I'), 'free': ('c', 0x95, 'B'), 'e1': ('c', 0xE1, 'B'), 'e2': ('c', 0xE2, 'B'),
          'a3': ('c', 0xAC, 'I'), 'c7': ('c', 0xDC, 'I'), 'view': ('c', 0x18, 'I'), 'row': ('c', 0x10, 'I'),
          'v10c': ('v', 0x10C, 'I'), 'v110': ('v', 0x110, 'I'), 'look': ('v', 0x118, 'I'), 'shakes': ('v', 0x184, 'I'),
          'states': ('v', 0x1C8, 'I'), 'buffer': ('s', 0xE24, 'I'), 'start': ('s', 0xE2C, 'I'), 'id': ('s', 0x10, 'I'), 'poses': ('s', 0xEB4, 'I'), 'vectors': ('s', 0xEF4, 'I'),
          'posesat': ('s', 0xEB0, 'I'), 'vectorsat': ('s', 0xEF0, 'I'), 'count': ('s', 0xE30, 'I'), 'ef8': ('s', 0xEF8, 'B'),
          'm99': ('c', 0x99, 'B'), 'm9c': ('c', 0x9C, 'I'), 'm108': ('f', 0x108, 'I'), 'm1bc': ('f', 0x1BC, 'I'),
          'pitch': ('f', 8, 'I'), 'yaw': ('f', 0xC, 'I'), 'flat': ('f', 0x20, 'B'), 'm22': ('f', 0x22, 'B'), 'height': ('f', 0x24, 'I'),
          'now0': ('f', 0x44, 'I'), 'now1': ('f', 0x48, 'I'), 'now2': ('f', 0x4C, 'I'), 'm58': ('f', 0x58, 'B'), 'room': ('f', 0x5C, 'H'),
          'in0': ('f', 0x6C, 'I'), 'in1': ('f', 0x70, 'I'), 'in2': ('f', 0x74, 'I'), 'too0': ('f', 0x78, 'I'), 'too1': ('f', 0x7C, 'I'),
          'too2': ('f', 0x80, 'I'), 'lim0': ('f', 0x84, 'I'), 'lim1': ('f', 0x88, 'I'), 'lim2': ('f', 0x8C, 'I'), 'm104': ('f', 0x104, 'I'),
          'step': ('f', 0x110, 'I'), 'from': ('f', 0x114, 'I'), 'steps': ('f', 0x120, 'I'), 'too': ('f', 0x133, 'B'), 'm137': ('f', 0x137, 'B'),
          'held0': ('f', 0x198, 'I'), 'held2': ('f', 0x1A0, 'I'), 'above': ('f', 0x24A, 'B'), 'm250': ('f', 0x250, 'B'),
          'm264': ('f', 0x264, 'I'), 'moved0': ('f', 0x290, 'I'), 'm29e': ('f', 0x29E, 'H'), 'm2a0': ('f', 0x2A0, 'B'),
          'm2a1': ('f', 0x2A1, 'B'), 'm2c8': ('f', 0x2C8, 'I'), 'm8c': ('c', 0x8C, 'I'), 'm90': ('c', 0x90, 'I'), 'm96': ('c', 0x96, 'B'),
          'mode': ('v', 0x108, 'I'), 'keep': ('v', 0x188, 'I'), 'started': ('v', 0x1AC, 'B'), 'vrow': ('v', 0x1D8, 'I'),
          'm1dc': ('v', 0x1DC, 'I'), 'm1e0': ('v', 0x1E0, 'I'), 'vflat': ('v', 0x1F4, 'I'), 'vfov': ('v', 0xE8, 'I'),
          'm34': ('f', 0x34, 'I'), 'm38': ('f', 0x38, 'I'), 'm3c': ('f', 0x3C, 'I'), 'm40': ('f', 0x40, 'I'), 'm54': ('f', 0x54, 'B'),
          'm135': ('f', 0x135, 'B'), 'm136': ('f', 0x136, 'B'), 'm148': ('f', 0x148, 'B'), 'm164': ('f', 0x164, 'B'), 'm228': ('f', 0x228, 'H'),
          'm22a': ('f', 0x22A, 'B'), 'm248': ('f', 0x248, 'B'), 'm254': ('f', 0x254, 'I'), 'm25c': ('f', 0x25C, 'I'), 'm29c': ('f', 0x29C, 'B'),
          'm29d': ('f', 0x29D, 'B'), 'm2b0': ('f', 0x2B0, 'I'), 'm2b4': ('f', 0x2B4, 'I'), 'm2b8': ('f', 0x2B8, 'B'),
          'left': ('s', 0xEFC, 'I'), 'running': ('k', 0x10, 'B'), 'frames': ('k', 0x14, 'H')}
for _name, _which, _at, _n in (('pose', 'v', 0xC8, 7), ('last', 'v', 0xEC, 7), ('lastlook', 'v', 0x18C, 3), ('used', 'v', 0x198, 3),
                               ('eye', 'v', 0x1B0, 3), ('target', 'v', 0x1BC, 3), ('wanted', 'v', 0x1CC, 3), ('back', 's', 0xF00, 3),
                               ('from', 'f', 0x14C, 3), ('seen', 'f', 0x158, 3), ('tower', 'f', 0x23C, 3), ('heldfrom', 'f', 0x2A4, 3)):
    FIELDS.update({'%s%d' % (_name, _i): (_which, _at + 4 * _i, 'I') for _i in range(_n)})
BUDGET = 40_000_000


class PlayCameraOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.made, self.log, self.taken, self.poses, self.last, self.watching = [], [], [], [], False, False
        for a in STOPS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, orig._not_ported, None, a, a))
        for a in (STUB_LEAVE, STUB_RESUME, STUB_STEP):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stub, None, a, a))

    def _stub(self, uc, pc, size, user):
        o = self.orig
        states = self._object('s')
        slot = (o.reg(0) - states - 0x14) // STATE_SIZE
        if pc == STUB_STEP:
            self.log.append('step%x:%x,%x' % (slot, o.u32(o.reg(2) + 0xC), o.u32(o.reg(0) + 0x1C)))
            if self.last:
                o.put(states + 0xE34, 0)
            elif self.poses:
                o.o.write(o.reg(1), struct.pack('<7I', *self.poses.pop(0)))
            self.last = False
            return
        self.log.append(('leave' if pc == STUB_LEAVE else 'resume') + '%x' % slot)
        if pc == STUB_LEAVE and self.taken:
            o.put(states + 0xE30, o.u32(states + 0xE30) - self.taken.pop(0))

    def _object(self, which):
        u = self.orig.u32
        at = u(CAMERA)
        if which == 'c':
            return at
        at = u(at + 0x18)
        if which == 'v':
            return at
        if which == 'k':
            return u(at + 0x184)
        at = u(at + 0x1C8)
        return at if which == 's' else at + 0x14

    def pieces(self):
        """The camera and what it made, and what the top camera set was given."""
        o = self.orig
        u, read = o.u32, o.o.read
        pieces = [(SET + 0x10, read(SET + 0x10, 0x58)), (SET + 0x68, bytes(4) + read(SET + 0x6C, 0xB4)), (SET + 0x2C8, read(SET + 0x2C8, 4)),
                  (SET + 0x7F8, read(SET + 0x7F8, 0x14)), (SINGLETON + 0x2B68, read(SINGLETON + 0x2B68, 0x40)),
                  (SINGLETON + 0x2C10, read(SINGLETON + 0x2C10, 0x10))]
        if u(SOUND_PTR) == SOUND:
            pieces += [(EARS + 0x2C, read(EARS + 0x2C, 0x78)), (LISTENER, read(LISTENER, 0x64)), (ENGINE + 0x20, read(ENGINE + 0x20, 8))]
        camera = u(CAMERA)
        view = u(camera + 0x18) if camera else 0
        for name, at in (('camera', camera), ('view', view), ('shakes', view and u(view + 0x184)), ('states', view and u(view + 0x1C8))):
            if at:
                pieces.append((at, read(at, SIZES[name])))
        return pieces

    def _all(self):
        return self.orig.course._whole(self.pieces())

    def op(self, kind, rest):
        o = self.orig
        try:
            return self._op(kind, rest)
        except Exception as e:
            if self.watching and type(e).__name__ == 'Fault':
                o.stop_line = ('-', self._all())
            raise

    def _op(self, kind, rest):
        o = self.orig
        w = rest.split()
        heaps = [o.course.heap] if o.course.heap else []
        words = [int(e, 16) if all(c in '0123456789abcdef' for c in e) else 0 for e in w]
        got = lambda a, n: ','.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(a, 4 * n)))

        def shown(answer='-'):
            o.bl = self._all()
            return answer, heaps, False

        if kind == 'pvscreen':
            for a in INITIALIZERS:
                o.call(a, [])
            o.o.write(TASK, bytes(0x300))
            o.put(TASK_PTR, 0 if w[0] == 'none' else TASK)
            if w[0] not in ('none', 'bare'):
                o.put(TASK + 0x1B0, SCREEN)
                o.o.write(SCREEN + 4, struct.pack('<4I', *words))
            return '-', [], False
        if kind == 'pvrender':
            o.o.write(SET, bytes(SET_SIZE))
            o.o.write(SINGLETON + 0x2B68, bytes(0xB8))
            o.put(SINGLETON + 0x28D0, 0 if w == ['bare'] else SET)
            o.put(SINGLETON_PTR, 0 if w == ['none'] else SINGLETON)
            if w and w[0] not in ('none', 'bare'):
                o.put(SET + 0x2C8, words[0])
            return '-', [], False
        if kind == 'pvrow':
            o.put(VALUES_PTR, 0 if w[0] == 'none' else VALUES)
            if w[0] != 'none':
                o.o.write(VALUES + ROWS[w[0]], struct.pack('<10I', *words[1:]))
            return '-', [], False
        if kind == 'pvlink':
            if w and w[0] == 'no':
                o.put(LINK_PARTS[w[1]], 0)
                return '-', [], False
            o.o.write(LINK, bytes(0x1400))
            for name, to in (('link', LINK), ('part18', PART18), ('part28', PART28), ('player', PLAYER), ('part5fc', PART5FC),
                             ('part604', PART604), ('part614', PART614), ('part618', PART618)):
                o.put(LINK_PARTS[name], to)
            for field in ['flat=3f800000', 'own=3f800000'] + w:
                name, _, v = field.partition('=')
                at, width = LINK_FIELDS[name]
                o.o.write(at, struct.pack('<' + width, int(v, 16)))
            return '-', [], False
        if kind == 'pvtell':
            o.o.write(SUBJECT, bytes(0x34))
            o.call(TELL, [o.u32(LINK_PTR), SUBJECT])
            s = o.o.read(SUBJECT, 0x34)
            return ','.join('%x' % v for v in struct.unpack('<B3x6I2H3IB', s[:0x2D])), [], False
        if kind in ('pvmake', 'pvagain'):
            if kind == 'pvmake':
                o.o.write(CAMERA, bytes(8))
            r = o.course._in_heap(lambda: o.call(CREATE, [o.course.heap], budget=BUDGET))
            if r:
                self.made.append(r)
            return shown('%x,%x,%x' % (r, o.u32(CAMERA), o.u32(DISPOSER)))
        if kind == 'pvdrop':
            o.call(DROP, [self.made[-2] if w else o.u32(DISPOSER)])
            return '%x,%x' % (o.u32(CAMERA), 1 if o.u32(DISPOSER) else 0), heaps, False
        if kind == 'pvput':
            which, off, width = FIELDS[w[0]]
            v = words[1] and TOWER if w[0] == 'm264' else words[1]   # not a number: the tower it goes round
            o.o.write(self._object(which) + off, struct.pack('<' + width, v))
            return '-', [], False
        if kind == 'pvback':
            o.call(BACK, [o.u32(CAMERA)])
            return shown()
        if kind == 'pvplace':
            o.call(PLACE, [o.u32(CAMERA)], budget=BUDGET)
            return shown()
        if kind == 'pvkind':
            return '%x' % o.call(KIND, []), [], False
        view, first = self._object('v') if o.u32(CAMERA) else 0, 0
        if view and o.u32(view + 0x1C8):
            first = self._object('f')
        if kind in ('pvstep', 'pvplaced', 'pvcurrent', 'pvstand', 'pvpose', 'pvshake', 'pvfader', 'pvsound', 'pvlean', 'pvhear', 'pvtan', 'pvis',
                    'pvlook', 'pvasked', 'pvlookon', 'pvaway', 'pvresume', 'pvall', 'pvhandle'):
            return self._frame_op(kind, w, words, view, shown)
        if kind == 'pvgo':
            o.o.write(SUBJECT, bytes(0x34))
            o.call(TELL, [o.u32(LINK_PTR), SUBJECT])
            if len(w) > 1:
                o.put(SUBJECT + 0x28, words[1])
            o.call(GO, [first, view + 0xC8, words[0], SUBJECT], budget=BUDGET)
            return shown()
        if kind == 'pvreset':
            o.call(RESET, [first, words[0]])
            return shown()
        if kind == 'pvflat':
            o.call(FLAT, [first])
            return shown()
        if kind == 'pvhold':
            o.o.write(ARGS, struct.pack('<9I', *(words[:6] + (words[7:] or [0, 0, 0]))))
            o.call(HOLD, [first, ARGS, ARGS + 0xC, ARGS + 0x18 if len(w) > 7 else 0], [words[6]], budget=BUDGET)
            return shown(got(ARGS, 9))
        if kind == 'pvlead':
            o.o.write(ARGS, bytes(12) + struct.pack('<I', words[1]))
            o.call(LEAD, [first + 0x44, ARGS, words[0], 0 if w[1] == '-' else ARGS + 12])
            return got(ARGS, 4), [], False
        if kind == 'pveye':
            o.call(EYE, [first, view + 0xC8, 0, words[0], 1], [words[1]])
            return shown()
        if kind == 'pvmore':
            o.call(MORE, [first, words[0]])
            return '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0), [], False
        if kind == 'pvshow':
            for name, call, off in (('proj', SHOW_PROJECTION, 0x10), ('look', SHOW_LOOK, 0x114)):
                if not w or w[0] == name:
                    o.call(call, [o.u32(SINGLETON_PTR), view + off])
            return shown()
        if kind == 'pvaround':
            o.o.write(ARGS, bytes(12) + struct.pack('<3I', *words[:3]))
            o.call(AROUND, [ARGS, ARGS + 12, words[3], words[4]], [words[5]])
            return got(ARGS, 3), [], False
        if kind == 'pvnear':
            o.o.write(ARGS, struct.pack('<6I', *words[:6]))
            r = o.call(NEAR, [ARGS, ARGS + 12], words[6:9])
            return '%x,' % r + got(ARGS, 3), [], False
        if kind == 'pvangle':
            return '%x' % o.call(ANGLE, [], words), [], False
        states = self._object('s')
        if kind == 'pvfull':
            o.put(states + 0xE28, words[0])
            return '-', [], False
        if kind == 'pvwatch':
            self.watching = True
            return '-', [], False
        # 'pvstack'
        self._stubs()
        for i in range(5):
            o.put(states + 0x14 + STATE_SIZE * i, STUB_TABLE)
        count, start = words[0], words[1]
        o.put(states + 0xE2C, start)
        o.put(states + 0xE30, count)
        o.put(states + 0xE34, states + 0x14 + STATE_SIZE * ((start + count - 1) % 5) if count else 0)
        o.put(states + 0xEB4, words[2])
        o.put(states + 0xEF4, words[3])
        if w[4:5] == ['none']:
            o.put(states + 0xE34, 0)
        self.log.clear()
        self.taken[:] = [] if w[4:5] == ['none'] else words[4:]
        o.call(LEAVE_ALL, [states])
        now = o.u32(states + 0xE34)
        return '%s;%x,%s,%x,%x' % (' '.join(self.log), o.u32(states + 0xE30), '%x' % ((now - states - 0x14) // STATE_SIZE) if now else '-',
                                   o.u32(states + 0xEB4), o.u32(states + 0xEF4)), [], False

    def _stubs(self):
        o = self.orig
        o.o.write(STUB_TABLE, struct.pack('<10I', IS_FOLLOW, 0, STUB_LEAVE, 0, STUB_STEP, STUB_RESUME, 0, 0, 0, STUB_DISTANCE))
        o.o.write(STUB_LEAVE, struct.pack('<8I', *[0xE12FFF1E] * 8))   # bx lr
        o.o.write(STUB_DISTANCE, struct.pack('<2I', 0xED900A6F, 0xE12FFF1E))   # vldr s0, [r0, #0x1bc]; bx lr
        o.uc.ctl_flush_tb()

    def _frame_op(self, kind, w, words, view, shown):
        """The operations of a frame."""
        o = self.orig
        if kind == 'pvstep':
            for name, v in zip(w[::2], words[1::2]):
                which, off, width = FIELDS[name]
                o.o.write(self._object(which) + off, struct.pack('<' + width, v))
            self.log.clear()
            o.call(STEP, [o.u32(CAMERA)], budget=BUDGET)
            return shown(' '.join(self.log) or '-')
        if kind in ('pvlook', 'pvasked', 'pvlookon'):
            at = 1 if kind == 'pvlookon' else 6
            o.o.write(ARGS, struct.pack('<3I', *words[at:at + 3]))
            o.o.write(LOOK, struct.pack('<11I', *words[at + 3:at + 14]))
            handle = HANDLES + 4 * words[0]
            if kind != 'pvlookon':
                o.o.write(ARGS + 0xC, struct.pack('<3I', *words[3:6]))
                r = o.call(LOOK_TO, [view, handle, ARGS, LOOK, words[1], words[2], ARGS + 0xC], budget=BUDGET)
            else:
                r = o.call(LOOK_ON, [view, handle, ARGS, LOOK], budget=BUDGET)
            return shown('%x,%x' % (0 if kind == 'pvasked' else r, o.u32(handle)))
        if kind == 'pvaway':
            handle = HANDLES + 4 * words[0]
            self.log.clear()
            r = o.call(LOOK_AWAY, [view, handle, words[1], words[2]], budget=BUDGET)
            answer = '%x,%x;%s' % (r, o.u32(handle), ' '.join(self.log))
            return (answer, [], False) if len(w) > 3 else shown(answer)
        if kind == 'pvresume':
            at, made = self._object('f'), o.u32(CAMERA)
            o.put(CAMERA, 0 if w else made)
            o.call(RESUME, [at])
            o.put(CAMERA, made)
            return shown()
        if kind == 'pvall':
            return shown()
        if kind == 'pvhandle':
            o.put(HANDLES + 4 * words[0], words[1])
            return '-', [], False
        if kind == 'pvpose':
            self.last = w[0] == 'none'
            if not self.last:
                self.poses.append(words)
        elif kind == 'pvshake':
            side = w[0] == 'side'
            shakes = o.u32(view + 0x184)
            o.o.write(shakes + (0x2C if side else 0x14),
                      struct.pack('<2H2I2B2x2HI', words[1], words[5], words[2], words[3], 0, words[4], words[1], words[5], 0))
            o.o.write(shakes + 0x10, bytes([o.o.read(shakes + 0x10, 1)[0] | (2 if side else 1)]))
        elif kind == 'pvfader':
            o.put(FADERS_PTR, 0 if w[0] == 'none' else FADER_SET)
            if w[0] == 'none':
                return '-', [], False
            o.o.write(FADER_SET, bytes(0x60))
            o.o.write(IDLE, bytes(0x600))
            for i in range(15):
                o.put(FADER_SET + 0x10 + 4 * i, IDLE)
            if w[0] == 'hole':
                o.put(FADER_SET + 0x10 + 4 * words[1], 0)
            else:
                o.put(FADER_SET + 0x10 + 4 * words[0], NOT_IDLE)
                o.o.write(NOT_IDLE + 0x1E9, bytes([words[1]]))
                o.put(FADER_SET + 0x54, words[2])
        elif kind == 'pvsound':
            o.put(SOUND_PTR, 0 if w[0] == 'none' else SOUND)
            if w[0] == 'none':
                return '-', [], False
            o.o.write(SOUND, bytes(0x400))
            if w[0] != 'bare':
                o.put(SOUND + 0x34, EARS)
                o.put(EARS + 0x10, 0 if 'noears' in w else LISTENER)
                o.put(EARS + 0x18, 0 if 'no18' in w else ENGINE)
                o.put(EARS + 0x28, 0x006F5108)
                o.o.write(EARS + 0xA0, bytes([words[0]]))
                o.o.write(LISTENER + 0x60, bytes([words[1]]))
        elif kind == 'pvlean':
            o.o.write(view + 0x118, struct.pack('<12I', *words))
            o.call(LEAN, [o.u32(SINGLETON_PTR), view + 0x114])
            return shown()
        elif kind == 'pvhear':
            o.o.write(view + 0x1B0, struct.pack('<6I', *words[:6]))
            o.put(view + 0xE8, words[6])
            o.call(HEAR, [o.u32(o.u32(SOUND_PTR) + 0x34), view])
            return shown()
        elif kind == 'pvtan':
            o.call(TANGENT, [words[0]])
            return '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0), [], False
        else:
            states = self._object('s')
            at = 0 if w[0] == 'none' else states + 0x14 + STATE_SIZE * words[0]
            if kind == 'pvis':
                return '%x' % o.call(o.u32(o.u32(at)), [at, TYPES[w[1]]]), [], False
            if kind == 'pvcurrent':
                o.put(states + 0xE34, at)
            elif kind == 'pvstand':
                self._stubs()
                self.poses.clear()
                o.put(at, STUB_TABLE)
            else:   # 'pvplaced'
                o.o.write(at, bytes(STATE_SIZE))
                o.put(at, PLACED_TABLE)
                o.put(at + 4, words[0])
                o.o.write(at + 8, struct.pack('<2I', *words[5:7]))
                o.o.write(at + 0x20, struct.pack('<6I', *words[1:7]))
                o.o.write(at + 0x38, struct.pack('<7I', *words[7:14]))
                o.put(states + 0xE34, at)
        return '-', [], False
