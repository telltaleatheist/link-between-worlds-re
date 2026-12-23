"""What can hit Link (src/game/player/hit_receiver.cpp) on the original's side of startup_run.py; tests/objects/hit_ops.cpp runs
ours. It is made in course_read.py's 'jheap', beside life_run.py's actors and collision lists, for a Player of the test's: only what
the object reads of him is there. The object is compared whole, with the lists, after each step.

  'htwho n'              the Player's number among the actors
  'htat x y z a'         his place and the way he faces
  'htstate s n f'        his state's number, how many frames it has run and his +0x5B0 (1.0: he is not a painting)
  'htdash p q'           the action's +0x78 and +0x80
  'htwall r'             his +0x604's +0x54
  'hthearts n m'         his +0x598 and +0x599
  'htjoint c|h k x y z'  the number of his center or head joint, and where that joint is
  'htgone x'             x 'model', 'instance', 'skeleton', 'joints', 'machine', 'action', 'feet' (the action's +0x30) or 'wall': null
  'htmake [none]'        0x003623F8 for him, or for null
  'htstep'               0x00361C34
  'htfound'              the delegate at +0x384 called (0x00685E30), as a target `around` touches would
  'htlow'                0x0052EEA4
  'htmove x y z a n'     0x004D8054
  'htdrop'               0x00362808
"""
import struct

import arm_original
import life_run
from life_run import words

OPS = ('htwho', 'htat', 'htstate', 'htdash', 'htwall', 'hthearts', 'htjoint', 'htgone', 'htmake', 'htstep', 'htfound', 'htlow', 'htmove', 'htdrop')
AT = arm_original.HEAP + 0x3B0000   # past life_run.py's collision object
PLAYER, MODEL, INSTANCE, SKELETON, MACHINE, ACTION, WALL, SPACE, JOINTS = (
    AT + a for a in (0, 0x800, 0x900, 0x940, 0x980, 0xA00, 0xB00, 0xC00, 0x1000))
SIZE = 0x5D4
MAKE, STEP, FOUND, LOW, MOVE, DROP = 0x003623F8, 0x00361C34, 0x00685E30, 0x0052EEA4, 0x004D8054, 0x00362808


class HitOps:
    def __init__(self, orig):
        self.orig = orig
        self.made = 0
        orig.life.more.append(lambda pieces: self.made and pieces.append((self.made, bytes(orig.o.read(self.made, SIZE)))))

    def _links(self):
        put = self.orig.put
        for at, value in ((PLAYER + 0x600, MODEL), (PLAYER + 0x604, WALL), (PLAYER + 0x614, MACHINE), (MODEL + 0x10, INSTANCE),
                          (INSTANCE + 0x24, SKELETON), (SKELETON + 0x14, JOINTS), (MACHINE + 0x10, PLAYER), (MACHINE + 0x48, ACTION),
                          (ACTION + 0x30, PLAYER + 0x3D0)):
            put(at, value)

    def op(self, kind, rest):
        o, life = self.orig, self.orig.life
        w = rest.split()
        write, put = o.o.write, o.put
        x = lambda i: int(w[i], 16)
        f = lambda i, n: words(*[x(i + k) for k in range(n)])
        call = lambda at, *args: o.course._in_heap(lambda: o.call(at, list(args), budget=life_run.BUDGET))
        nothing = ('-', [], False)
        if kind == 'htwho':   # the first of every case
            self.made = 0
            write(AT, bytes(0x1C00))
            self._links()
            put(PLAYER + 0x2CC, x(0))
        elif kind == 'htat':
            write(PLAYER + 0x3D0, f(0, 3))
            put(PLAYER + 0x3E8, x(3))
        elif kind == 'htstate':
            write(MACHINE + 0x42, struct.pack('<HI', x(0), x(1)))
            put(PLAYER + 0x5B0, x(2))
        elif kind == 'htdash':
            put(ACTION + 0x78, x(0))
            put(ACTION + 0x80, x(1))
        elif kind == 'htwall':
            put(WALL + 0x54, x(0))
        elif kind == 'hthearts':
            write(PLAYER + 0x598, bytes([x(0), x(1)]))
        elif kind == 'htjoint':
            put(MODEL + (0x80 if w[0] == 'c' else 0x88), x(1))
            for i in range(3):
                put(JOINTS + 0x30 * x(1) + 0xC + 0x10 * i, x(2 + i))
        elif kind == 'htgone':
            put({'model': PLAYER + 0x600, 'instance': MODEL + 0x10, 'skeleton': INSTANCE + 0x24, 'joints': SKELETON + 0x14,
                 'machine': PLAYER + 0x614, 'action': MACHINE + 0x48, 'feet': ACTION + 0x30, 'wall': PLAYER + 0x604}[w[0]], 0)
        elif kind == 'htmake':
            self.made = o.course._in_heap(
                lambda: o.call(MAKE, [o.call(life_run.NEW, [SIZE]), 0 if w else PLAYER], budget=life_run.BUDGET))
            return life._state('%x' % self.made)
        elif kind == 'htstep':
            call(STEP, self.made)
            return life._state('-')
        elif kind == 'htfound':
            return life._state('%x' % call(FOUND, self.made + 0x384, 0))
        elif kind == 'htlow':
            return '%x' % call(LOW, PLAYER), [], False
        elif kind == 'htmove':
            write(SPACE, f(0, 3))
            o.call(MOVE, [SPACE, x(3)], [x(4)])
            return bytes(o.o.read(SPACE, 12)).hex(), [], False
        else:
            assert kind == 'htdrop'
            call(DROP, self.made)
            self.made = 0
            return life._state('-')
        return nothing
