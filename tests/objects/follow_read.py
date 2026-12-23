"""The parts of the view that follows Link (src/game/common/follow_parts.cpp, angle_leaves.cpp) on the original's side of
startup_run.py; tests/objects/follow_ops.cpp runs ours. The view is the first one of play_camera_read.py's 'pvmake' and
'pvplace', its fields set by 'pvput'. Numbers are hex, floats their bits.

  'pfengine v|none', 'pfpad bits|none', 'pfflags w|none'   an engine singleton of the test's with this at +0x25;
                       an input singleton of the test's whose third controller wrapper has these held; the first word of the flags at the object 0x0070C8E0's +0x76A4; or none of that object
  'pflink p p p m m m a s'   after 'pvlink': Link's place, how he moved, his angle, his state; 'pflink no place|moved|way|state'
  'pftower n b b i i'  the tower's actor: its row, the banks and ids of its two flags. 'pvput m264 1' gives it to the view
  'pfrow'              0x00541190 on it: 0, or its row's words. The row's angles are written by 0x005CA92C, run in 'pftower'
  'pfnumbers r fastest slow'   the row r's +0x18 and +0x2C (0.03 or 0.02, and 0) are these from here on
  'pfwall speed a27 b2c w w w w w w w'   what the camera is told: +0x08, +0x24, +0x2C, and at +0x20 the floats at +0x04, +0x08,
                       +0x10, +0x24, +0x2C, +0x3C and +0x44; 'pfwall none': nothing at +0x20
  'pfturn t t t'       0x0034CE10 with that and a target; 'pfgoal': 0x005549BC
  'pfbox i m m m n n n share rank most'   the view's box at +0xB8 (0) or +0xDC (1) is this
  'pfadd i x y z most rank'   0x002E11AC on it. 'pfdraw i t t t distance ease forget whole': 0x002E15CC. 'pflook i x y z': 0x002E1424
  'pfscreen near far fov aspect'   the top screen's perspective is made anew with these (0x00498564)
  'pfkeep t t t e e e up'     0x002E12C0
  'pfwithin e e e t t t p p p across up give [m m m]'   0x00588CFC
  'pflimits give'      0x00558370, with and without a place for the third number
  'pfcamera e e e t t t u u u'   0x0048C028: all it makes but its vtable
  'pfsize a', 'pfstep a t most', 'pfease a t least most ratio', 'pfbetween a b share'   0x0058E2B8, 0x0051D27C, 0x0051D2F4, 0x0051D0B0
"""
import struct

from play_camera_read import AT, LINK, SET, TOWER

OPS = ('pfscreen', 'pfengine', 'pfpad', 'pfflags', 'pflink', 'pftower', 'pfrow', 'pfnumbers', 'pfwall', 'pfturn', 'pfgoal', 'pfbox', 'pfadd', 'pfdraw', 'pflook',
       'pfkeep', 'pfwithin', 'pflimits', 'pfcamera', 'pfsize', 'pfstep', 'pfease', 'pfbetween')
SUBJECT, WALL, STATE, PLACE, MOVED, WAY, ARGS = (AT + 0x8800 + 0x100 * i for i in range(7))
ENGINE, INPUT = AT + 0x9000, AT + 0x9100   # cleared, but for what is set in them
ENGINE_PTR, INPUT_PTR, MAP_PTR, CAMERA_PTR = 0x00712468, 0x007124F0, 0x0070C8E0, 0x00708998
TURN, GOAL, ADD, DRAW, LOOK, KEEP, WITHIN = 0x0034CE10, 0x005549BC, 0x002E11AC, 0x002E15CC, 0x002E1424, 0x002E12C0, 0x00588CFC
LIMITS, LOOK_AT, ROW, SIZE, STEP, EASE, BETWEEN = 0x00558370, 0x0048C028, 0x00541190, 0x0058E2B8, 0x0051D27C, 0x0051D2F4, 0x0051D0B0
PERSPECTIVE = 0x00498564
TOWER_ANGLES, TOWER_ROWS = 0x005CA92C, 0x00712818
ONES = 0x00725994   # sead's Vector2f of ones: a static initializer writes it (0x005A8D64 to 0x005A8D6C)
LINK_AT = {'place': LINK + 0x1C, 'moved': LINK + 0x20, 'way': LINK + 0x24, 'state': LINK + 0x14}


class FollowOps:
    def __init__(self, orig):
        self.orig = orig

    def _view(self):
        return self.orig.play_camera._object('f')

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        x = [int(e, 16) if all(c in '0123456789abcdef' for c in e) else 0 for e in w]
        write = lambda at, form, *v: o.o.write(at, struct.pack('<' + form, *v))
        words = lambda at, n: ','.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(at, 4 * n)))
        box = lambda: self._view() + (0xDC if x[0] else 0xB8)
        s = lambda i: o.uc.reg_read(o.A.UC_ARM_REG_S0 + i)
        said = lambda answer='-': (answer, [], False)

        if kind in ('pfengine', 'pfpad', 'pfflags'):
            at, off, form = {'pfengine': (ENGINE_PTR, 0x25, 'B'), 'pfpad': (INPUT_PTR, 0x44C, 'I'), 'pfflags': (MAP_PTR, 0x76A4, 'I')}[kind]
            if w[0] == 'none':
                o.put(at, 0)
            else:
                if kind != 'pfflags':
                    o.put(at, ENGINE if kind == 'pfengine' else INPUT)
                write(o.u32(at) + off, form, x[0])
            return said()
        if kind == 'pfscreen':
            o.call(PERSPECTIVE, [SET + 0x68], x)
            return said()
        if kind == 'pflink':
            if w[0] == 'no':
                o.put(LINK_AT[w[1]], 0)
                return said()
            write(PLACE, '3I', *x[:3])
            write(MOVED, '3I', *x[3:6])
            write(WAY, 'I', x[6])
            write(STATE, '66xH', x[7])
            for name, to in (('place', PLACE), ('moved', MOVED), ('way', WAY), ('state', STATE)):
                o.put(LINK_AT[name], to)
            return said()
        if kind == 'pftower':
            o.call(TOWER_ANGLES, [])
            write(TOWER, '1040x')
            write(TOWER + 0x34, '2B2H', *x[1:5])
            write(TOWER + 0x40C, 'H', x[0])
            return said()
        if kind == 'pfrow':
            at = o.call(ROW, [TOWER])
            return said(words(at, 16) if at else '0')
        if kind == 'pfnumbers':
            write(TOWER_ROWS + 0x40 * x[0] + 0x18, 'I', x[1])
            write(TOWER_ROWS + 0x40 * x[0] + 0x2C, 'I', x[2])
            return said()
        if kind == 'pfwall':
            write(SUBJECT, '52x')
            write(WALL, '72x')
            if w[0] != 'none':
                write(SUBJECT + 8, 'I', x[0])
                write(SUBJECT + 0x24, 'I', x[1])
                write(SUBJECT + 0x2C, 'B', x[2])
                write(SUBJECT + 0x20, 'I', WALL)
                for off, v in zip((4, 8, 0x10, 0x24, 0x2C, 0x3C, 0x44), x[3:]):
                    write(WALL + off, 'I', v)
            return said()
        if kind == 'pfturn':
            write(ARGS, '3I', *x[:3])
            o.call(TURN, [self._view(), SUBJECT, ARGS])
            o.bl = o.play_camera._all()
            return '-', [o.course.heap] if o.course.heap else [], False
        if kind == 'pfgoal':
            return said('%x' % o.call(GOAL, [self._view(), SUBJECT]))
        if kind == 'pfbox':
            write(box(), '9I', *x[1:10])
            return said()
        if kind == 'pfadd':
            write(ARGS, '3I', *x[1:4])
            o.call(ADD, [box(), ARGS, x[5]], [x[4]])
            return said(words(box(), 9))
        if kind == 'pfdraw':
            write(ARGS, '4I', *x[1:5])
            o.call(DRAW, [box(), ARGS, ARGS + 12, x[5], x[6], x[7]])
            return said(words(ARGS, 4) + ',' + words(box(), 9))
        if kind == 'pflook':
            write(ARGS, '3I', *x[1:4])
            r = o.call(LOOK, [box(), ARGS])
            return said('%x,' % r + words(box(), 9))
        if kind == 'pfkeep':
            write(ONES, '2f', 1.0, 1.0)
            write(ARGS, '9I', 0, 0, 0, *x[:6])
            r = o.call(KEEP, [self._view() + 0xDC, ARGS, ARGS + 12, ARGS + 24, self._view() + 0x44], [x[6]])
            return said('%x,' % r + words(ARGS, 3))
        if kind == 'pfwithin':
            write(ONES, '2f', 1.0, 1.0)
            write(ARGS, '9I', *x[:9])
            write(ARGS + 0x40, '5I', *(x[12:] or [0, 0, 0]), 0, 0)
            r = o.call(WITHIN, [o.u32(CAMERA_PTR), ARGS + 0x4C, ARGS + 12, ARGS, ARGS + 24, ARGS + 0x40 if x[12:] else 0], x[9:12])
            return said('%x,' % r + words(ARGS + 0x4C, 2))
        if kind == 'pflimits':
            write(ARGS, 'I', 0)
            o.call(LIMITS, [self._view() + 0x44, ARGS if x[0] else 0])
            return said('%x,%x,' % (s(0), s(1)) + words(ARGS, 1))
        if kind == 'pfcamera':
            write(ARGS, '9I', *x)
            o.call(LOOK_AT, [ARGS + 0x40, ARGS, ARGS + 12, ARGS + 24])
            return said(words(ARGS + 0x44, 21))
        if kind == 'pfsize':
            write(ARGS, 'I', x[0])
            return said('%x' % o.call(SIZE, [ARGS]))
        write(ARGS, 'I', x[0])
        if kind == 'pfbetween':
            o.call(BETWEEN, [ARGS, x[0], x[1]], [x[2]])
            return said(words(ARGS, 1))
        r = o.call(STEP, [ARGS, x[1], x[2]]) if kind == 'pfstep' else o.call(EASE, [ARGS, x[1], x[2], x[3]], [x[4]])
        return said('%x,' % r + words(ARGS, 1))
