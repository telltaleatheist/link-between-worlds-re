"""The frame of the view that follows Link (0x0034F96C; src/game/common/follow_step.cpp) on the original's side of startup_run.py;
tests/objects/follow_step_ops.cpp runs ours. The view is the first one of play_camera_read.py's 'pvmake' and 'pvplace'. Numbers are
hex, floats their bits.

  'fsstart'            what the game's static initializers write for it (0x005EBBFC, 0x005EA7DC), and an actors' table with nothing in it
  'fsput o=v ...'      the view's fields at these offsets
  'fscam o=v ...'      the play camera's
  'fsbox i m m m n n n rank most share'   the view's box at +0xB8 (0) or +0xDC (1)
  'fslink x y z x y z s way on'   where Link is, where he was as he last moved, his +0x28's +0x04, his angle, the number of what he stands on
  'fsno link|player|part|place|way|wall|camera|view|events|subject|world|numbers'   none of it
  'fstold kind x y z m08 way m1c m24 floor m2c up outx outz'   what the camera is told of him (CameraSubject)
  'fstower x y z'      where the tower is (follow_read.py's 'pftower')
  'fsnumbers r o=v ...'   the floats at these offsets of the tower's row r are these from here on
  'fsactor n kind gone'   the actor of the number n; 'fsactor none': an empty table
  'fsevent none|0|other|way'   no object at 0x0070B728; no event that runs; one; that of a way in
  'fsstep seed'        0x0034F96C: every call with what it is given, and the view and the pose at each as a check sum, then all of the
                       camera. With a seed every call is answered with numbers drawn from it; with 0 all run themselves
  'fspitch moving'     0x00553E4C on the view
  'fsgive call v ...'  what the next frame draws for this call's answer begins with these, in place of the seed's
  'fsdo op ; op ...'  these operations, of here, play_camera_read.py and follow_read.py, as one
  'fsall 1|0'          the view and the pose whole in place of the check sums
"""
import struct
import zlib

import arm_original
import stage_read
from play_camera_read import CAMERA, LINK, PART18, PLAYER, TOWER

OPS = ('fsstart', 'fsput', 'fscam', 'fsbox', 'fslink', 'fsno', 'fstold', 'fstower', 'fsnumbers', 'fsactor', 'fsevent', 'fsstep', 'fspitch', 'fsgive', 'fsdo', 'fsall')
AT = arm_original.HEAP + 0x3BE000   # past link_step_read.py's
SUBJECT, PLACE, WALL, EVENTS, EVENT, TABLE, CODE = (AT + 0x80 * i for i in range(7))
WALL28, ACTORS, PROFILES, ACTOR_SIZE, COUNT = AT + 0x400, AT + 0x600, AT + 0x500, 0x300, 4
WORLD, SLOTS, ROOM = stage_read.ACTORS, 0x3DBBC, AT + 0x480
EVENTS_PTR, LINK_PTR, WORLD_PTR, WAY_IN = 0x0070B728, 0x0070FB60, 0x00706E20, 0x00726904
INITIALIZERS, STEP, END, PITCH = (0x005EBBFC, 0x005EA7DC), 0x0034F96C, 0x003516F4, 0x00553E4C
ONES, ROWS = 0x00725994, 0x00712818   # follow_read.py's
# r0: whether r1 is the run-time type at 0x00726904; and no
IS_WAY_IN = struct.pack('<8I', 0xE59F200C, 0xE1510002, 0x13A00000, 0x03A00001, 0xE12FFF1E, WAY_IN, 0xE3A00000, 0xE12FFF1E)
CALLS = {'turned': 0x0034D780, 'wall': 0x00589170, 'eased': 0x0034EFB0, 'leadto': 0x0036F874, 'held': 0x0034E038, 'before': 0x0036F6C8,
         'turn': 0x0034CE10, 'lead': 0x0036FA58, 'reset': 0x0036FA1C, 'offset': 0x005581D4, 'zoom': 0x0029FA1C, 'sides': 0x00588F20,
         'draw': 0x002E15CC, 'look': 0x002E1424, 'keep': 0x002E12C0, 'hold': 0x003517A4, 'eye': 0x0034DF14, 'push': 0x00581DF8}
NAMES = {at: name for name, at in CALLS.items()}
NOT_PORTED = ('turned', 'wall', 'eased', 'leadto', 'held', 'before')
ODD = (0, 0x80000000, 0x7FC00000, 1, 0x3F800000, 0x7F800000)
B, H, I = 'B', 'H', 'I'
FIELDS = {**{a: B for a in (0x20, 0x21, 0x22, 0x131, 0x132, 0x133, 0x134, 0x135, 0x136, 0x137, 0x138, 0x139, 0x148, 0x164, 0x165, 0x166, 0x167, 0x178, 0x179,
                            0x17A, 0x17B, 0x17C, 0x22A, 0x22B, 0x22C, 0x22D, 0x22E, 0x248, 0x249, 0x24A, 0x250, 0x29C, 0x29D, 0x2A0, 0x2A1, 0x2B8, 0x54, 0x58, 0x98)},
          0x228: H, 0x29E: H,
          **{a: I for r in ((8, 0x20), (0x24, 0x54), (0x84, 0x90), (0x9C, 0xB4), (0x100, 0x130), (0x13C, 0x140), (0x14C, 0x164), (0x174, 0x178),
                            (0x180, 0x1B0), (0x1BC, 0x1CC), (0x230, 0x248), (0x24C, 0x250), (0x254, 0x260), (0x290, 0x29C), (0x2A4, 0x2B8), (0x2BC, 0x2D0))
             for a in range(*r, 4)}}
CAM_FIELDS = {0x80: I, 0x88: B, 0x8C: I, 0x94: B, 0x95: B, 0x98: B}
BUDGET = 40_000_000


class FollowStepOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on, self.seed, self.whole, self.log, self.lost = orig, False, 0, False, [], None
        self.given, self.calling = {}, ''
        for at in CALLS.values():
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._call, None, at, at))

    def _view(self):
        return self.lost[0] if self.lost else self.orig.play_camera._object('f')

    def _pose(self):
        return self.lost[1] if self.lost else self.orig.play_camera._object('v') + 0xC8

    # --- what it calls ---
    def _next(self):
        if self.given.get(self.calling):
            return self.given[self.calling].pop(0)
        s = self.seed
        s ^= s << 13 & 0xFFFFFFFF
        s ^= s >> 17
        s ^= s << 5 & 0xFFFFFFFF
        self.seed = s
        return s

    def _number(self):
        if self.given.get(self.calling):   # the float's own bits
            return self._next()
        r = self._next()
        return ODD[(r >> 8) % 6] if r % 24 == 0 else struct.unpack('<I', struct.pack('<f', (r >> 8 & 0xFFFF) / 4096 - 8))[0]

    def _numbers(self, at, n=3):
        self.orig.o.write(at, struct.pack('<%dI' % n, *(self._number() for _ in range(n))))

    def _call(self, uc, pc, size, user):
        o = self.orig
        lr = uc.reg_read(o.A.UC_ARM_REG_LR)
        if not self.on or not STEP < lr < END:
            return
        u, read = o.u32, o.o.read
        r = [o.reg(i) for i in range(4)]
        s = [uc.reg_read(o.A.UC_ARM_REG_S0 + i) for i in range(4)]
        w = lambda at, n=3: ','.join('%x' % v for v in struct.unpack('<%dI' % n, read(at, 4 * n)))
        name, view, pose = NAMES[pc], self._view(), self._pose()
        if name == 'sides' and not r[1]:   # a Link with no place: it faults by itself
            return
        box = lambda at: at == view + 0xDC
        lead = view + 0x44
        if name == 'turned':
            assert r[:3] == [view, pose, SUBJECT]
            said = ''
        elif name == 'wall':
            assert r[0] == u(CAMERA)
            said = '%s,%x,%s,%x,%x' % (w(r[1]), r[2], w(r[3], 1) if r[3] else '-', o.stack(0), s[0])
        elif name == 'eased':
            said = ''
        elif name == 'leadto':
            assert r[0] == lead
            said = '%s,%s,%x' % (w(r[1]), w(r[2]), s[0])
        elif name == 'held':
            assert r[:3] == [view, pose, SUBJECT]
            said = '%x,%x,%x,%x,%x,%x' % (r[3], o.stack(0), *s)
        elif name == 'before':
            assert r[:2] == [lead, pose + 0xC]
            said = w(r[2])
        elif name == 'turn':
            assert r[1:3] == [SUBJECT, pose + 0xC]
            said = ''
        elif name == 'lead':
            assert r[:2] == [lead, SUBJECT]
            said = '%s,%x' % (w(r[2]), r[3])
        elif name == 'reset':
            assert r[0] == lead
            said = '%x' % r[1]
        elif name == 'offset':
            assert r[0] == lead and r[3] == 0
            said = '%x' % r[2]
        elif name == 'zoom':
            assert r[0] == view + 0x98
            said = ''
        elif name == 'sides':
            said = '%s,%x' % (w(r[1]), s[0])
        elif name == 'draw':
            said = '%x,%s,%s,%x,%x,%x' % (box(r[0]), w(r[1]), w(r[2], 1), r[3], o.stack(0), o.stack(1))
        elif name == 'look':
            said = '%x,%s' % (box(r[0]), w(r[1]))
        elif name == 'keep':
            assert box(r[0]) and o.stack(0) == lead
            said = '%s,%s,%x' % (w(r[2]), w(r[3]), s[0])
        elif name == 'hold':
            said = '%s,%s,%s,%x' % (w(r[1]), w(r[2]), w(r[3]) if r[3] else '-', s[0])
        elif name == 'eye':
            assert r[:3] == [view, pose, SUBJECT]
            said = '%x,%x' % (r[3] != 0, s[0])
        else:   # 'push'
            said = '%s,%s,%s' % (w(r[1]), w(r[2]), w(r[3]))
        now = read(view, 0x2D0) + read(pose, 0x1C)
        self.log.append('%s:%s:%s' % (name, said, now.hex() if self.whole else '%x' % zlib.crc32(now)))
        if not self.seed:
            if name in NOT_PORTED:
                o._not_ported(uc, pc, size, user)
            return
        self._answer(name, r, view, pose)
        uc.reg_write(o.A.UC_ARM_REG_PC, lr)

    def _answer(self, name, r, view, pose):
        self.calling = name
        o, write = self.orig, self.orig.o.write
        lead, back = view + 0x44, 0
        if name == 'turned':
            write(view + 0x21, bytes([0]))
            if self._next() & 0x300 == 0:
                write(view + 0x20, bytes([o.u8(view + 0x20) ^ 1]))
        elif name == 'wall':
            back = self._next() >> 8 & 3
        elif name == 'eased':
            back = self._next()
        elif name == 'leadto':
            back = self._next() >> 8 & 1
            self._numbers(lead, 1)
        elif name == 'held':
            self._numbers(pose, 6)
        elif name == 'before':
            self._numbers(lead, 1)
            self._numbers(lead + 8, 1)
        elif name == 'turn':
            v = self._next()
            o.put(view + 0xC, v)
            o.put(view + 0x34, v)
            o.put(view + 0x38, self._next())
        elif name == 'lead':
            self._numbers(lead)
        elif name == 'reset':
            write(lead, bytes(12))
        elif name == 'offset':
            self._numbers(r[1])
        elif name == 'zoom':
            self._numbers(view + 0xA0, 1)
            self._numbers(view + 0xA8, 1)
        elif name == 'sides':
            back = self._next() >> 8 & 15
        elif name == 'draw':
            self._numbers(r[1])
            self._numbers(r[2], 1)
        elif name == 'look':
            back = self._next() >> 8 & 1
            if back:
                write(r[0], struct.pack('<6f', *[-1.0] * 3, *[1.0] * 3))
        elif name in ('keep', 'push'):
            self._numbers(r[1])
            back = self._next() >> 8 & 1
            if back and name == 'push' and self._next() >> 8 & 1:
                write(r[1], bytes(12))
        elif name == 'hold':
            self._numbers(r[1])
            if r[3]:
                self._numbers(view + 0x290)
                if self._next() >> 8 & 3 == 0:
                    write(view + 0x290, bytes(12))
        elif name == 'eye':
            self._numbers(pose)
        o.ret(back)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        x = [int(e, 16) if all(c in '0123456789abcdef' for c in e) else 0 for e in w]
        write = lambda at, form, *v: o.o.write(at, struct.pack('<' + form, *v))
        pairs = lambda: [(int(a, 16), int(v, 16)) for a, v in (e.split('=') for e in w)]
        nothing = ('-', [], False)
        if kind == 'fsstart':
            self.lost = None
            for a in INITIALIZERS:
                o.call(a, [])
            write(ONES, '2f', 1.0, 1.0)
            o.o.write(AT, bytes(0x1200))
            o.o.write(CODE, IS_WAY_IN)
            o.uc.ctl_flush_tb()
            self._empty()
            o.put(EVENTS_PTR, EVENTS)
        elif kind == 'fsput':
            for off, v in pairs():
                write(self._view() + off, FIELDS[off], v)
        elif kind == 'fscam':
            for off, v in pairs():
                write(o.u32(CAMERA) + off, CAM_FIELDS[off], v)
        elif kind == 'fsbox':
            write(self._view() + (0xDC if x[0] else 0xB8), '9I', *x[1:7], x[9], x[7], x[8])
        elif kind == 'fslink':
            write(PLAYER + 0x3D0, '3I', *x[:3])
            write(PLAYER + 0x368, '3I', *x[3:6])
            write(WALL28 + 4, 'I', x[6])
            write(PLAYER + 0x3E8, 'I', x[7])
            write(PART18 + 0x338, 'I', x[8])
            for off, v in ((0x10, PLAYER), (0x18, PART18), (0x1C, PLAYER + 0x3D0), (0x20, PLAYER + 0x3DC), (0x24, PLAYER + 0x3E8), (0x28, WALL28)):
                o.put(LINK + off, v)
            o.put(LINK_PTR, LINK)
        elif kind == 'fsno':
            at = {'link': LINK_PTR, 'player': LINK + 0x10, 'part': LINK + 0x18, 'place': LINK + 0x1C, 'way': LINK + 0x24, 'wall': LINK + 0x28, 'camera': CAMERA,
                  'view': o.u32(CAMERA) + 0x18, 'events': EVENTS_PTR, 'subject': SUBJECT + 0x20, 'world': WORLD_PTR, 'numbers': self._view() + 0x90}[w[0]]
            if w[0] in ('view', 'camera'):   # the step is still given it
                self.lost = (self._view(), self._pose())
            o.put(at, 0)
        elif kind == 'fstold':
            write(SUBJECT, 'B3xIII12xHHIIIB', x[0], PLACE, x[4], x[5], x[6], 0, WALL, x[7], x[8], x[9])
            write(PLACE, '3I', *x[1:4])
            write(WALL + 4, 'I', x[10])
            write(WALL + 8, 'I4xI', *x[11:13])
        elif kind == 'fstower':
            write(TOWER + 0x3D0, '3I', *x[:3])
        elif kind == 'fsnumbers':
            for off, v in ((int(a, 16), int(v, 16)) for a, v in (e.split('=') for e in w[1:])):
                o.put(ROWS + 0x40 * x[0] + off, v)
        elif kind == 'fsactor':
            if w[0] == 'none':
                self._empty()
            else:
                i = x[0] >> 22
                at = ACTORS + ACTOR_SIZE * i
                o.put(at + 0x2D0, PROFILES + 0x10 * i)
                o.put(PROFILES + 0x10 * i + 8, x[1])
                o.put(at + 0x2CC, x[0])
                write(at + 0x2D7, 'B', x[2])
                o.put(ROOM + 4 * i, at)
        elif kind == 'fsevent':
            o.put(EVENTS_PTR, 0 if w[0] == 'none' else EVENTS)
            o.put(EVENTS + 0x44, EVENT if w[0] in ('other', 'way') else 0)
            o.put(EVENT, TABLE)
            o.put(TABLE + 8, CODE if w[0] == 'way' else CODE + 0x18)
        elif kind == 'fsdo':
            for one in rest.split(' ; '):
                o.op(one)
        elif kind == 'fspitch':
            return '%x' % o.call(PITCH, [self._view(), x[0]]), [], False
        elif kind == 'fsgive':
            self.given.setdefault(w[0], []).extend(x[1:])
        elif kind == 'fsall':
            self.whole = x[0] != 0
        else:
            self.seed, self.log = x[0], []
            view, pose = self._view(), self._pose()
            self.on = True
            try:
                o.call(STEP, [view, pose, SUBJECT], budget=BUDGET)
            except Exception as e:
                if type(e).__name__ == 'Fault':
                    whole = o.u32(CAMERA) and o.u32(o.u32(CAMERA) + 0x18)
                    o.stop_line = (' '.join(self.log) or '-', o.play_camera._all() if whole else '')
                raise
            finally:
                self.on, self.given = False, {}
            o.bl = o.play_camera._all()
            return ' '.join(self.log) or '-', [o.course.heap], False
        return nothing

    def _empty(self):
        o = self.orig
        o.o.write(ROOM, bytes(4 * COUNT))
        o.o.write(WORLD + SLOTS, struct.pack('<4I', COUNT, ROOM, 0, ROOM + 4 * COUNT))
        o.put(WORLD_PTR, WORLD)
