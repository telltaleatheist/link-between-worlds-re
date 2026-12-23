"""The title's camera (src/game/common/file_select_camera.cpp) and the animations it plays (src/game/sdk/h3d_element.cpp) on the
original's side of startup_run.py, after main; tests/objects/camera_tour_ops.cpp runs ours. Numbers are hex, floats their bits.
Each answer of the camera's is its 0x98 bytes, with its animation as where the record is in the file's contents, plus 1.

  'gcfile <bytes> [at to ...]'   the file is these contents, the word at each `at` a pointer to `to`
  'gccurve off frame ...'  0x005670A0 on the curve there, for each frame
  'gcread 1|3|9 off frame ...'   0x006911F4, 0x00691234 or 0x00690C88 on the element there: nine numbers, which were 1 to 9
  'gcnew'                  a camera as the scene makes it
  'gcword off v ...'       its words; +0x00 is where the record is, plus 1, or 0
  'gctake i [none]'        0x001224C8 with the file, or none
  'gccalc' / 'gcstep' / 'gcleave' / 'gcletgo' / 'gcended' / 'gcagain'   0x00122688, 0x00122C78, 0x00122E08, 0x002E1B70, 0x0051D5CC,
                           0x00122670
  'gcdemo x y z|none'      the demo (0x0070A210) with its +0x23C8, or none
"""
import struct

import arm_original

OPS = ('gcfile', 'gccurve', 'gcread', 'gcnew', 'gcword', 'gctake', 'gccalc', 'gcstep', 'gcleave', 'gcletgo', 'gcended', 'gcagain', 'gcdemo')
AT = arm_original.HEAP + 0x370000   # apart from the other modules' areas
CAMERA, RESOURCE, H3D, OUT, DEMO, FILE, ROOM = AT, AT + 0x100, AT + 0x200, AT + 0x280, AT + 0x300, AT + 0x3000, 0xB000
DEMO_PTR, READERS = 0x0070A210, 0x00714BB0
TAKE, CALC, STEP, LEAVE, LET_GO, ENDED, AGAIN, CURVE = (0x001224C8, 0x00122688, 0x00122C78, 0x00122E08, 0x002E1B70, 0x0051D5CC, 0x00122670,
                                                       0x005670A0)
ELEMENT = {'1': 0x006911F4, '3': 0x00691234, '9': 0x00690C88}
BUDGET = 2_000_000


def words(o, camera, contents):
    """The camera's words, as camera_tour_ops.cpp's tourWords gives them."""
    w = list(struct.unpack('<38I', o.o.read(camera, 0x98)))
    w[0] = 1 + w[0] - contents if w[0] else 0
    w[2] &= 0xFFFF0000
    w[0x25] &= 0xFFFF
    return w


def text(o, camera, contents):
    return ','.join('%x' % v for v in words(o, camera, contents))


class CameraTourOps:
    def __init__(self, orig):
        self.orig = orig

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        write = o.o.write
        x = lambda i: int(w[i], 16)
        told = lambda: (text(o, CAMERA, FILE), [], False)
        if kind == 'gcfile':
            data = bytes.fromhex(w[0])
            assert len(data) <= ROOM
            write(FILE, bytes(ROOM))
            write(FILE, data)
            for i in range(1, len(w), 2):
                o.put(FILE + x(i), FILE + x(i + 1))
            o.put(RESOURCE + 0xC4, H3D)
            o.put(H3D, FILE)
            o.put(H3D + 0x30, FILE)
        elif kind == 'gccurve':
            out = []
            c = FILE + x(0)
            between, form = o.o.read(c + 0xC, 2)
            if between > 2 or form > 7 or not o.u32(READERS + 32 * between + 4 * form):   # what the table has not: ours stops
                return '-', [], False
            for i in range(1, len(w)):
                o.call(CURVE, [c], [x(i)], budget=BUDGET)
                out.append('%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0))
            return ','.join(out), [], False
        elif kind == 'gcread':
            out = []
            for i in range(2, len(w)):
                write(OUT, struct.pack('<9f', *range(1, 10)))
                o.call(ELEMENT[w[0]], [FILE + x(1), OUT], [x(i)], budget=BUDGET)
                out += ['%x' % v for v in struct.unpack('<9I', o.o.read(OUT, 36))]
            return ','.join(out), [], False
        elif kind == 'gcnew':
            write(CAMERA, bytes(0x98))
            write(CAMERA + 0x1C, struct.pack('<2f', 4.0, 0.5))
            write(CAMERA + 0x88, struct.pack('<3fB', 1.0, 0.0, 1.0, 1))
            return told()
        elif kind == 'gcword':
            for i in range(0, len(w), 2):
                at, v = x(i), x(i + 1)
                o.put(CAMERA + at, FILE + v - 1 if at == 0 and v else v)
        elif kind == 'gctake':
            o.call(TAKE, [CAMERA, x(0), 0 if len(w) > 1 else RESOURCE], budget=BUDGET)
            return told()
        elif kind in ('gccalc', 'gcstep', 'gcleave', 'gcagain'):
            o.call({'gccalc': CALC, 'gcstep': STEP, 'gcleave': LEAVE, 'gcagain': AGAIN}[kind], [CAMERA], budget=BUDGET)
            return told()
        elif kind == 'gcletgo':
            return '%x' % (o.call(LET_GO, [CAMERA + 4], budget=BUDGET) & 0xFF), [], False
        elif kind == 'gcended':
            return '%x' % o.call(ENDED, [CAMERA]), [], False
        else:   # 'gcdemo'
            o.put(DEMO_PTR, 0 if w[0] == 'none' else DEMO)
            if w[0] != 'none':
                write(DEMO + 0x23C8, struct.pack('<3I', *[x(i) for i in range(3)]))
        return '-', [], False
