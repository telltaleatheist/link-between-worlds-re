"""The event of a way in (src/game/common/way_in_event.cpp) and what it calls, on the original's side of startup_run.py, after
main; tests/objects/way_in_ops.cpp runs ours. The camera and Link are play_camera_read.py's, the stage stage_read.py's, the
place camera_read.py's 'cplace', the input startup_inputprep.py's 'iprep' and 'ymake'. Numbers are hex, floats their bits.

  'wiready'                the events' object, with nothing in it, and the interface's (0x007142C8), whose +0x80 has its part
  'wimake'                 the event, by 0x002FDFE8, in memory that is all 0xAA
  'wiput k v ...'          its fields (FIELDS); start and over: whether it has the delegates +0x14 and +0x18
  'wiact start|over k'     that delegate gives the event the kind k
  'wipace i|none'          the three words at 0x0074F50C: the row i of the table, or null
  'wievents none|idle|run|wait|ask|other'  no events' object; none runs; the event runs; it waits in the first queue; 0x004CDDEC on it;
                           another runs
  'wiother q m11'          another event in the queue q, with its +0x11
  'wilink x y z|none'      where Link's +0x1C says he is; he has none
  'wiui cc f0 a b'         the two machines' states and the two parts' +0x3C; 'wiui none|bare': no +0x80; one with no +0x158
  'wiworld v'              the world's +0x6A, with +0x67 and +0x80 not 0
  'wiheap i n k'           the half i of the stage's memory is a heap of n bytes with k blocks in it, and a disposer
  'wiactors [d4 d7 c0]..'  the actors' table, with one of these each ('-' an empty place)
  'wipool n'               the sound system's +0x38 with n entries
  'wiplayer v'             the byte +0x598 of Link's +0x10
  'wicontrollers n'        the input task has n controllers
  'wieyes'                 0x0012F62C is answered and told from here on
  'wilack x'               one of LACK is not there from now on
  'wistart', 'wistep', 'wiend', 'wiwithdraw', 'wiforget', 'wigone'   the event's slots +0x10, +0x1C, +0x20, +0x24, +0x28, +0x00
  'wiaim'                  0x002FD2CC
  'wipart v|none'          its slot +0x2C with an actor whose +0x2E0 is v
  'wifind x y z|none', 'winamed n r', 'wiagain i', 'wicrack', 'wiclear', 'widrop', 'witurn', 'wiask'
                           0x0053B3E8, 0x00276664, 0x0019AD50, 0x0051AA0C, 0x001E8B20, 0x004EF004, 0x001E8A70, 0x002FDB08
"""
import struct

import arm_original
import play_camera_read

OPS = ('wiready', 'wimake', 'wiput', 'wiact', 'wipace', 'wievents', 'wiother', 'wilink', 'wiui', 'wiworld', 'wiheap', 'wiactors', 'wipool',
       'wiplayer', 'wicontrollers', 'wieyes', 'wilack', 'wistart', 'wistep', 'wiend', 'wiwithdraw', 'wiforget', 'wigone', 'wiaim', 'wipart', 'wifind', 'winamed', 'wiagain',
       'wicrack', 'wiclear', 'widrop', 'witurn', 'wiask')
AT = arm_original.HEAP + 0x3F0000   # apart from the other modules' areas
(EVENT, OTHERS, EVENTS, UI, PART80, PART158, STATE_A, STATE_B, PLACE, FOUND, TOLD, TOLD_VT, CODE, TABLES, ACTORS, TABLE, SLOTS, POOL, ENTRIES,
 NOW) = (AT + a for a in (0, 0x100, 0x300, 0x400, 0x800, 0xA00, 0xC00, 0xC40, 0xC80, 0xCA0, 0xCC0, 0xCE0, 0xD00, 0xE00, 0x1000, 0x5000, 0x5100, 0x5200,
                           0x5300, 0x5030))
SIZE, MAKE = 0x84, 0x002FDFE8
START, STEP, END, WITHDRAWN, FORGOTTEN, GONE, PART = 0x10, 0x1C, 0x20, 0x24, 0x28, 0, 0x2C
AIM, FIND, NAMED, AGAIN, CRACK, CLEAR, DROP, ASK = (0x002FD2CC, 0x0053B3E8, 0x00276664, 0x0019AD50, 0x0051AA0C, 0x001E8B20, 0x004EF004, 0x004CDDEC)
EYES, TURN = 0x0012F62C, 0x001E8A70
(WORLD_PTR, EVENTS_PTR, MAP_PTR, CAMERA_PTR, LINK_PTR, UI_PTR, INPUT_PTR, SOUND_PTR, ACTORS_PTR, RENDER_PTR, LIGHTS_PTR, CONTROLLERS_PTR) = (
    0x00709DF8, 0x0070B728, 0x0070C8E0, 0x00708998, 0x0070FB60, 0x007142C8, 0x007124F0, 0x00711F50, 0x00706E20, 0x0070B960, 0x0070BB18, 0x00714EE8)
LACK = {'world': WORLD_PTR, 'events': EVENTS_PTR, 'map': MAP_PTR, 'camera': CAMERA_PTR, 'link': LINK_PTR, 'ui': UI_PTR, 'input': INPUT_PTR,
        'sound': SOUND_PTR, 'actors': ACTORS_PTR, 'render': RENDER_PTR, 'lights': LIGHTS_PTR, 'controllers': CONTROLLERS_PTR}
LIGHTS = AT + 0x7000   # up to +0xFAC
PACE_WORDS, PACE_MODES, PACE_FRAMES = 0x0074F50C, 0x0069C444, 0x0069C448
NEW, DISPOSER = 0x0010BAB4, 0x0010DA7C
ACTOR_VT, EVENT_VT = 0x006ED844, 0x006EE328
TABLE_AT, MACHINES = 0x3DBBC, (0xCC, 0xF0)
FIELDS = {'m12': (0x12, 'B'), 'id': (0x30, 'I'), 'back': (0x36, 'H'), 'x': (0x38, 'I'), 'y': (0x3C, 'I'), 'z': (0x40, 'I'), 'fov': (0x44, 'I'),
          'pitch': (0x48, 'I'), 'yaw': (0x4C, 'I'), 'distance': (0x50, 'I'), 'depth': (0x54, 'I'), 'strength': (0x58, 'I'), 'm08': (0x5C, 'I'),
          'offset0': (0x60, 'I'), 'offset1': (0x64, 'I'), 'offset2': (0x68, 'I'), 'more': (0x6C, 'I'), 'room': (0x70, 'I'), 'before': (0x74, 'I'),
          'frames': (0x78, 'I'), 'kind': (0x7C, 'B'), 'ending': (0x7D, 'B'), 'letgo': (0x7E, 'B'), 'eyes': (0x7F, 'B'), 'flat': (0x80, 'B')}
BUDGET = 4_000_000


class WayInOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.log, self.acts, self.eyes, self.made, self.heaps, self.actors, self.pool = [], {}, False, False, [], 0, 0
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._eyes, None, EYES, EYES))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._told, None, CODE, CODE + 0x3F))

    def _eyes(self, uc, pc, size, user):
        o = self.orig
        if not self.eyes:
            return   # the game's own
        self.log.append('eyes,%x' % (o.reg(0) == o.u32(RENDER_PTR)))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _told(self, uc, pc, size, user):
        """The made-up calls: the event's two delegates, and the machines' handlers."""
        o = self.orig
        which = ('start', 'over', 'incc', 'outcc', 'inf0', 'outf0')[(pc - CODE) // 8]
        if which in ('start', 'over'):
            self.log.append('%s:%x' % (which, o.o.read(EVENT + 0x7C, 1)[0]))
            if which in self.acts:
                o.o.write(EVENT + 0x7C, bytes([self.acts[which]]))
        else:
            self.log.append(which + (',%x' % o.reg(1) if which[0] == 'o' else ''))

    # --- what is compared ---
    def _name(self, node, q):
        """A place in a queue: e the event's, o another's, - the list's own."""
        at = node - 0x20 - 8 * q
        if node in (0, EVENTS + 0x14 + 0x10 * q):
            return '-' if node else '0'
        return 'e' if at == EVENT else 'o%x' % ((at - OTHERS) // 0x40) if OTHERS <= at < EVENTS else '?'

    def _state(self):
        o = self.orig
        u, b = o.u32, lambda a: o.o.read(a, 1)[0]
        out = [' '.join(self.log)]
        ev = u(EVENTS_PTR)
        if ev == EVENTS:
            running = u(ev + 0x44)
            q = []
            for i in (0, 1):
                head = ev + 0x14 + 0x10 * i
                q.append('%x,%s,%s' % (u(head + 8), self._name(u(head + 4), i), self._name(u(head), i)))
            out.append('/'.join(q) + '/' + ('e' if running == EVENT else 'o' if running else '-'))
        world = u(WORLD_PTR)
        out.append('%x,%x' % (b(world + 0x67), u(world + 0x80)) if world else '-')
        link = u(LINK_PTR)
        out.append('%x' % u(u(link + 0x10) + 0x2E0) if link and u(link + 0x10) else '-')
        out.append(','.join('%x' % v for v in [struct.unpack('<H', o.o.read(UI + 0x33E, 2))[0]] +
                            [v for m in MACHINES for v in (u(PART158 + m), b(PART158 + m + 4), b(PART158 + m + 5))]))
        s = u(INPUT_PTR)
        if s:
            for i in range(4):
                p = s + 0x10 + 0x190 * i
                out.append('%x,%x,%x,' % (o.u32(p + 0x140) != 0, b(p + 0x144), u(p + 0x118)) +
                           ','.join('%x' % v for v in struct.unpack('<4I', o.o.read(p + 0x10, 16)) + struct.unpack('<5I', o.o.read(p + 0x11C, 20))))
        out.append(''.join('%x' % b(ACTORS + 0x300 * i + 0x2D7) for i in range(self.actors)) + ',%x' % u(NOW))
        out.append(' '.join(o.o.read(ENTRIES + 0x80 * i + 0x48, 4).hex() for i in range(self.pool)))
        return ';'.join(out)

    def _pieces(self):
        o = self.orig
        whole = bytearray(o.o.read(EVENT, SIZE))
        whole[0x20:0x30] = bytes(16)   # its places in the queues: _state
        return ([(EVENT, bytes(whole))] if self.made else []) + o.play_camera.pieces()

    def _shown(self, answer):
        o = self.orig
        o.bl = o.course._whole(self._pieces())
        return answer + ';' + self._state(), ([o.course.heap] if o.course.heap else []) + self.heaps, False

    def _run(self, at, *args, answer=False, budget=BUDGET):
        self.log = []
        got = self.orig.course._in_heap(lambda: self.orig.call(at, list(args), budget=budget))
        return self._shown('%x' % got if answer else '-')

    def _slot(self, slot, *args, answer=False):
        return self._run(self.orig.u32(self.orig.u32(EVENT) + slot), EVENT, *args, answer=answer)

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        put, write, u = o.put, o.o.write, o.u32
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if kind == 'wiready':
            write(AT, bytes(0x8000))
            write(CODE, struct.pack('<2I', 0xE12FFF1E, 0xE12FFF1E) * 6)   # bx lr
            put(TOLD_VT, CODE)
            put(TOLD_VT + 8, CODE + 8)
            put(TOLD, TOLD_VT)
            put(TOLD + 8, TOLD_VT + 8)
            for i in (0, 1):
                head = EVENTS + 0x14 + 0x10 * i
                write(head, struct.pack('<4I', head, head, 0, 0x20 + 8 * i))
            put(EVENTS_PTR, EVENTS)
            put(UI_PTR, UI)
            put(UI + 0x80, PART80)
            put(PART80 + 0x158, PART158)
            for k, m in enumerate(MACHINES):
                table = TABLES + 0x100 * k
                write(table, struct.pack('<2I', CODE + 0x10 + 0x10 * k, 0) * 12)
                write(table + 0x80, struct.pack('<2I', CODE + 0x18 + 0x10 * k, 0) * 12)
                put(PART158 + m + 0x14, PART158)
                put(PART158 + m + 0x18, table)
                put(PART158 + m + 0x20, table + 0x80)
            put(LIGHTS_PTR, LIGHTS)
            put(PART158 + 0x1F4, STATE_A)
            put(PART158 + 0x1F8, STATE_B)
            return nothing
        if kind == 'wimake':
            write(EVENT, b'\xAA' * SIZE)
            self.made = True
            self.orig.course._in_heap(lambda: o.call(MAKE, [EVENT]))
            for at in range(EVENT + 0x38, EVENT + 0x44, 4):   # the place, which it leaves as it was; ours is 0
                if u(at) == 0xAAAAAAAA:
                    put(at, 0)
            self.log = []
            return self._shown('-')
        if kind == 'wiput':
            for k, v in zip(w[::2], w[1::2]):
                if k in ('start', 'over'):
                    put(EVENT + (0x14 if k == 'start' else 0x18), (TOLD if k == 'start' else TOLD + 8) if int(v, 16) else 0)
                else:
                    at, width = FIELDS[k]
                    write(EVENT + at, struct.pack('<' + width, int(v, 16)))
            return nothing
        if kind == 'wiact':
            self.acts[w[0]] = x(1)
            return nothing
        if kind == 'wipace':
            write(PACE_WORDS, bytes(12) if w[0] == 'none' else struct.pack('<3I', PACE_MODES + x(0), PACE_FRAMES + 4 * x(0), PACE_FRAMES + 4 * x(0) + 2))
            return nothing
        if kind == 'wievents':
            put(EVENTS_PTR, 0 if w[0] == 'none' else EVENTS)
            put(EVENTS + 0x44, {'run': EVENT, 'other': OTHERS}.get(w[0], 0))
            if w[0] in ('wait', 'ask'):
                write(EVENTS + 0x10, b'\1')
                return self._run(ASK, EVENTS, EVENT, answer=True)
            return nothing
        if kind == 'wiother':
            q = x(0)
            at, head = OTHERS + 0x40 * q, EVENTS + 0x14 + 0x10 * q
            write(at, bytes(0x40))
            put(at, EVENT_VT)
            write(at + 0x11, bytes([x(1)]))
            node, last = at + 0x20 + 8 * q, u(head)
            write(node, struct.pack('<2I', last, head))
            put(last + 4, node)
            put(head, node)
            put(head + 8, u(head + 8) + 1)
            return nothing
        if kind == 'wilink':
            put(u(LINK_PTR) + 0x1C, 0 if w[0] == 'none' else PLACE)
            if w[0] != 'none':
                write(PLACE, struct.pack('<3I', *(x(i) for i in range(3))))
            return nothing
        if kind == 'wiui':
            if w[0] == 'none':
                put(UI + 0x80, 0)
            elif w[0] == 'bare':
                put(PART80 + 0x158, 0)
            elif w[0] == 'half':
                put(PART158 + (0x1F4 if w[1] == 'a' else 0x1F8), 0)
            else:
                put(UI + 0x80, PART80)
                put(PART80 + 0x158, PART158)
                for k, m in enumerate(MACHINES):
                    write(PART158 + m, struct.pack('<I2B', 5 + k, x(k), 0x77))
                write(STATE_A + 0x3C, bytes([x(2)]))
                write(STATE_B + 0x3C, bytes([x(3)]))
            return nothing
        if kind == 'wiworld':
            world = u(WORLD_PTR)
            write(world + 0x6A, struct.pack('<H', x(0)))
            put(world + 0x80, 0x1234)
            write(world + 0x67, b'\0')
            return nothing
        if kind == 'wiheap':
            if w[1] == 'none':
                put(u(WORLD_PTR) + 0x6C + 4 * x(0), 0)
                return nothing
            course = o.course
            heap = o.call(0x0010B954, [x(1), course.name, course.heap, 1, 0])
            mgr = u(course.hm)
            prev = o.call(0x0010983C, [mgr, heap])
            blocks = [o.call(NEW, [0x10 + 0x10 * i, 0]) for i in range(x(2))]
            o.call(DISPOSER, [blocks[0], 0, 3])
            o.call(0x0010983C, [mgr, prev])
            put(u(WORLD_PTR) + 0x6C + 4 * x(0), heap)
            self.heaps.append(heap)
            return '%x,%x' % (heap, blocks[-1]), self.heaps, False
        if kind == 'wiactors':
            put(ACTORS_PTR, TABLE - TABLE_AT)
            self.actors = len(w)
            write(TABLE, struct.pack('<4I', len(w), SLOTS, 0, SLOTS + 4 * len(w)) + bytes(0x20) + struct.pack('<I', 0))
            for i, e in enumerate(w):
                at = ACTORS + 0x300 * i
                write(at, bytes(0x300))
                put(SLOTS + 4 * i, 0 if e == '-' else at)
                if e != '-':
                    d4, d7, c0 = (int(v, 16) for v in e.split(','))
                    put(at, ACTOR_VT)
                    put(at + 4 + 0x2C0, c0)
                    write(at + 0x2D4, bytes([d4, 0, 1, d7]))
            return nothing
        if kind == 'wipool':
            sound = u(SOUND_PTR)
            if w[0] == 'none':
                put(sound + 0x38, 0)
                return nothing
            self.pool = x(0)
            put(sound + 0x38, POOL)
            put(POOL, self.pool)
            put(POOL + 8, POOL + 0x20)
            for i in range(self.pool):
                put(POOL + 0x20 + 4 * i, ENTRIES + 0x80 * i)
                write(ENTRIES + 0x80 * i + 0x48, b'\x55' * 4)
            return nothing
        if kind == 'wiplayer':
            write(u(u(LINK_PTR) + 0x10) + 0x598, bytes([x(0)]))
            return nothing
        if kind == 'wicontrollers':
            put(u(CONTROLLERS_PTR) + 0xD0, x(0))
            return nothing
        if kind == 'wieyes':
            self.eyes = True
            return nothing
        if kind == 'wilack':
            if w[0] == 'player':
                put(u(LINK_PTR) + 0x10, 0)
            elif w[0] == 'stage':
                put(u(MAP_PTR) + 0x38, 0)
            else:
                put(LACK[w[0]], 0)
            return nothing
        slots = {'wistart': START, 'wistep': STEP, 'wiend': END, 'wiwithdraw': WITHDRAWN, 'wiforget': FORGOTTEN, 'wigone': GONE}
        if kind == 'wigone':
            self.made = False
        if kind in slots:
            return self._slot(slots[kind], answer=kind == 'wistep')
        if kind == 'wiaim':
            return self._run(AIM, EVENT)
        if kind == 'wipart':
            if w[0] != 'none':
                put(FOUND + 0x2000 + 0x2E0, x(0))
            return self._slot(PART, 0 if w[0] == 'none' else FOUND + 0x2000, answer=True)
        stage = u(u(MAP_PTR) + 0x38) if u(MAP_PTR) else 0
        if kind == 'wifind':
            if w[0] != 'none':
                write(FOUND + 8, struct.pack('<3I', *(x(i) for i in range(3))))
            put(FOUND, 0x7777)
            got = o.call(FIND, [stage, FOUND, 0 if w[0] == 'none' else FOUND + 8], budget=BUDGET)
            return '%x,%x' % (got, u(FOUND)), [], False
        if kind == 'winamed':
            return '%x' % o.call(NAMED, [stage, x(0), x(1)]), [], False
        if kind == 'wiagain':
            return self._run(AGAIN, u(INPUT_PTR), x(0))
        if kind == 'wicrack':
            return self._run(CRACK, u(UI_PTR))
        if kind == 'wiask':
            write(EVENTS + 0x10, b'\1')
            return self._run(0x002FDB08, EVENT, answer=True)
        if kind == 'witurn':
            return self._run(TURN, u(u(CAMERA_PTR) + 0x18))
        if kind == 'wiclear':
            return self._run(CLEAR, u(u(CAMERA_PTR) + 0x18))
        # 'widrop'
        return self._run(DROP, u(WORLD_PTR))
