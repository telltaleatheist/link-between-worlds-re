"""Another place asked for (src/game/common/place_request.cpp) on the original's side of startup_run.py, after main;
tests/objects/place_request_ops.cpp runs ours. The world and its map object are camera_read.py's 'cplace', Link and the camera
play_camera_read.py's, the faders startup_fade.py's 'fset 1', a parent for the tasks one of its 'fk'. Numbers are hex, floats
their bits.

  'pqready'                the events' object with nothing in it, the event of a way in, made (0x002FDFE8), and the place where Link's +0x1C is
  'pqparts'                what is not ported here is answered from here on, and told with what it was given
  'pqlink m42 may|none|bare'   Link's machine in that state, and what 0x0053FD30 answers for it; no Link; no machine
  'pqat x y z|none'        where Link's +0x1C says he is
  'pqangle p y'            how far down the view looks and which way (+0x1A4, +0x1A8)
  'pqevents none|idle|run|other|shut [q]'   with none waiting, or the event in the queue q: no events' object; none runs; the event runs; another does; none may be asked for
  'pqtasks p s'            the task of the kind of place made (0x0049D4A8 with 0x006881E4) under the task p of 'fk' (- none), and with
                           s 1 one under it where its stage's goes, with s 2 that one under none
  'pqworld k v ...'        FIELDS of the world
  'pqask k n fade whole'   0x004EF418 for the room {k, n, 0x1234, 0x56}
  'pqto 3c|24|30 fade'     0x004EFA7C, 0x004EFAB0, 0x004EFAE4
  'pqstage fade', 'pqcourse fade'   0x0014AFE8 and 0x0014B00C on that task; 'pqstage null', 'pqcourse null'
  'pqagain'                the tasks and faders as they were before a fade
  'pqbusy i v'             the fader i's +0x1E9
  'pqstep'                 a frame of the task manager's (0x0049D1E8, 0x0049D8E0), and between, of every fader at work: its step
                           counted (slot +0x60), its calc (0x0048DD08); then the thread that makes tasks ready runs
  'pqfollow'               the end, the making ready and the start of a kind of place are answered from here on
  'pqnew'                  the task of the kind of place is the one the world has now
  'pqicon k', 'pqpicture n', 'pqicon none'   0x0043BC3C for the kind k; 0x0043BD0C; the icon is not there
  'pqstates n c c ..'      n rows of what is remembered of stages, and a list of each count c, all filled; 'pqforget': 0x004AB708
  'pqway x y z angle room' the entrance kept at the map object's +0x10
  'pqdoor i'               the same, the stage's own entrance i (in the room 0 when it is in none)
  'pqtold'                 0x004EF2E4
  'pqwalk x y z angle room d d d along'   0x002923B0 with that entrance
  'pqenter x y z room d d d wayin'        0x002FD784; 'pqcrack': 0x002FD59C
  'pqhold'                 0x00292528
  'pqfree none|event|other'   0x00584A38
  'pqlook', 'pqround'      0x00588FD4; 0x001E8C44
  'pqtargets r ...'        the collision's list at +0xBF3C ('lvmgr 1') with a node of none and these rooms' nodes, or none of either ('none')
  'pqkept i'               the half i of the world's memory is the last 'jheap', where the stage is; the map object's +0x3C 5
  'pqdown [nomap]'         the stage's slot +0x00 (0x0027735C), its block left; the map object gone first
  'pqleft'                 the map object's +0x38 (the same or not) and +0x3C, the collision's list, and the last 'jheap'
  'pqput k v'              way_in.py's FIELDS of the event
  'pqlack x'               one of LACK is not there from now on
"""
import struct

import arm_original
import play_camera_read
import startup_fade
import way_in

OPS = ('pqready', 'pqparts', 'pqlink', 'pqat', 'pqangle', 'pqevents', 'pqtasks', 'pqworld', 'pqask', 'pqto', 'pqstage', 'pqcourse', 'pqagain', 'pqbusy', 'pqstep', 'pqfollow', 'pqnew',
       'pqicon', 'pqpicture', 'pqstates', 'pqforget', 'pqway', 'pqdoor', 'pqtold', 'pqwalk', 'pqenter', 'pqcrack', 'pqhold', 'pqfree', 'pqlook', 'pqround',
       'pqput', 'pqlack', 'pqtargets', 'pqkept', 'pqdown', 'pqleft')
AT = arm_original.HEAP + 0x3F8000   # after way_in.py's
STAGE_ENTRANCES = 0xE3C
STAGE_DOWN, ROOMS, ROOM_SIZE, NODE, TARGET_LIST = 0x0027735C, 0x183C, 0x50C, 0x504, 0xBF3C
EVENT, EVENTS, OTHER, MACHINE, PLACE, ROOM, ENTRANCE, DIR, LOOK, SPOT, ROWS, LISTS, LIST_AT, FLAGS, NO_ROOM = (
    AT + a for a in (0, 0x100, 0x200, 0x300, 0x500, 0x520, 0x540, 0x580, 0x5A0, 0x5E0, 0x800, 0x1000, 0x1100, 0x1200, 0x2F00))
COLLISION_PTR = 0x00709D28
(ENGINE_PTR, WORLD_PTR, EVENTS_PTR, MAP_PTR, CAMERA_PTR, LINK_PTR, SOUND_PTR, FADERS_PTR, FRAMEWORK_PTR) = (
    0x00712468, 0x00709DF8, 0x0070B728, 0x0070C8E0, 0x00708998, 0x0070FB60, 0x00711F50, 0x00712450, 0x00714FA8)
LACK = {'world': WORLD_PTR, 'events': EVENTS_PTR, 'map': MAP_PTR, 'camera': CAMERA_PTR, 'link': LINK_PTR, 'faders': FADERS_PTR, 'engine': ENGINE_PTR}
ASK, TO, STAGE, COURSE, FORGET, TOLD, WALK, ENTER, CRACK, HOLD, FREE, TELL_LOOK, ROUND, ICON, PICTURE = (
    0x004EF418, {'3c': 0x004EFA7C, '24': 0x004EFAB0, '30': 0x004EFAE4}, 0x0014AFE8, 0x0014B00C, 0x004AB708, 0x004EF2E4, 0x002923B0, 0x002FD784,
    0x002FD59C, 0x00292528, 0x00584A38, 0x00588FD4, 0x001E8C44, 0x0043BC3C, 0x0043BD0C)
MAY, SOUND_STAGE, SOUND_PLACE, READY_ROOM, FLAT_LOOK = 0x0053FD30, 0x004EAD1C, 0x004EB254, 0x002769DC, 0x0034F08C
STOPS = (SOUND_STAGE, SOUND_PLACE, READY_ROOM, FLAT_LOOK)
PACE_WORDS, PACE_MODES, PACE_FRAMES = 0x0074F50C, 0x0069C444, 0x0069C448
CREATE, CREATE_COURSE, CREATE_STAGE, CALC, BEFORE, AFTER, REST = 0x0049D4A8, 0x006881E4, startup_fade.FACTORY_NONE, 0x0048DD08, 0x0049D1E8, 0x0049D8E0, 0x00106394
FIELDS = {'kind': (0x18, 'B'), 'number': (0x1C, 'I'), 'next': (0x48, 'B'), 'kind24': (0x24, 'B'), 'number24': (0x28, 'I'), 'kind30': (0x30, 'B'),
          'number30': (0x34, 'I'), 'kind3c': (0x3C, 'B'), 'number3c': (0x40, 'I'), 'kind54': (0x54, 'B'), 'number54': (0x58, 'I'),
          'm63': (0x63, 'B'), 'm64': (0x64, 'B')}
FLAT = (0x3F800000, 0x40000000, 0xC0400000, 0x12345678)   # what 0x0034F08C is answered with: a place, and how far round
BUDGET = 40_000_000


class PlaceRequestOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.parts, self.may, self.log, self.course, self.stage = orig, False, 0, [], 0, 0
        self.made = self.walking = False
        for at in STOPS + (MAY,):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._answer, None, at, at))

    def _answer(self, uc, pc, size, user):
        o = self.orig
        if pc == MAY:
            if not self.made or not o.reg(0):
                return
            self.log.append('may%x,%x' % (o.reg(0) == MACHINE, o.reg(1)))
            uc.reg_write(o.A.UC_ARM_REG_R0, self.may)
        elif not self.parts:
            if self.made and pc not in (SOUND_STAGE, SOUND_PLACE):
                o._not_ported(uc, pc, size, user)
            return
        elif pc in (SOUND_STAGE, SOUND_PLACE):
            self.log.append('%s%x,%s' % ('stage' if pc == SOUND_STAGE else 'place', o.reg(0) == o.u32(SOUND_PTR), self._room(o.reg(1))))
        elif pc == READY_ROOM:
            self.log.append('ready%x,%x,%x' % (o.reg(0) == o.u32(o.u32(MAP_PTR) + 0x38), o.reg(1), o.reg(2)))
        else:
            self.log.append('flat%x,%x' % (o.reg(0) == o.play_camera._object('f'), o.u32(o.reg(2))))
            o.o.write(o.reg(1), struct.pack('<3I', *FLAT[:3]))
            o.put(o.reg(2), FLAT[3])
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def _room(self, at):
        kind, number, m08, m0a = struct.unpack('<B3xIHB', self.orig.o.read(at, 11))
        return '%x,%x,%x,%x' % (kind, number, m08, m0a)

    def _task(self, at):
        o = self.orig
        return {self.course: 'c', self.stage: 's', self.parent: 'p', o.u32(self.tm + 0x28): 'n', 0: '-'}.get(at, '?')

    @property
    def tm(self):
        return self.orig.u32(self.orig.u32(FRAMEWORK_PTR) + 0x1C)

    @property
    def parent(self):
        made = self.orig.render.fade.made
        return made[0] if made else -1

    def _fader(self, t):
        o = self.orig
        u, b = o.u32, lambda a: o.o.read(a, 1)[0]
        out = '%x,%x,%x,%x,%x,%s' % (b(t + 0x1E9), b(t + 0x1E8), b(t + 0x6C), u(t + 0x1D4), u(t + 0x1E4), self._task(u(t + 0x70)))
        if b(t + 0x1E9):
            a = t + 0x74
            result = u(a + 0x6C)
            to = {0: '-', u(WORLD_PTR) + 0x10: 'world', self.course + 0xBC: 'course'}.get(result, '?')
            entries = ''.join('%x' % v for i in range(4) for v in struct.unpack('<4I3Bx', o.o.read(a + 8 + 0x14 * i, 0x14)))
            out += ',%x,%x,%s,%x,%s,%x,%s,%s,%x,%x,%x,%x' % (b(a), u(a + 4), entries, u(a + 0x58), self._task(u(a + 0x5C)), u(a + 0x60),
                                                        '-' if not u(a + 0x64) else '%x' % (u(a + 0x64) == t), self._task(u(a + 0x68)) if u(t + 0x70) else 'gone', u(a + 0x70),
                                                        u(a + 0x74), b(a + 0x78), u(a + 0x7C)) + ',' + to
        return out

    def state(self):
        o = self.orig
        u, b = o.u32, lambda a: o.o.read(a, 1)[0]
        out = [' '.join(self.log)]
        self.log = []
        world, map_, link = u(WORLD_PTR), u(MAP_PTR), u(LINK_PTR)
        out.append('%s/%x,%x' % (self._room(world + 0x48), b(world + 0x63), b(world + 0x64)) if world else '-')
        out.append('%x' % b(map_ + 0x7ABE) if map_ else '-')
        out.append('%x,%x' % (u(MACHINE + 0x88), u(MACHINE + 0x8C)))
        if u(EVENTS_PTR) == EVENTS:
            running = u(EVENTS + 0x44)
            out.append('%s,%x,%x' % ({0: '-', EVENT: 'e', OTHER: 'o'}[running], u(EVENTS + 0x1C), u(EVENTS + 0x2C)))
        if self.course:
            out.append(' '.join('%x,%x' % (b(t + 0x60), u(t + 0x30)) if t else '-' for t in (self.course, self.stage)))
            out.append('%s,%s' % (self._task(u(world + 0x10)), self._task(u(self.course + 0xBC))) if world else '-')
            if u(FADERS_PTR):
                out += [self._fader(u(u(FADERS_PTR) + 0x10 + 4 * i)) for i in range(15)] + [self._fader(u(self.tm + 0x28)), self._icon()]
        return ';'.join(out)

    def _icon(self):
        u = self.orig.u32
        node = u(u(u(FADERS_PTR) + 0x10) + 0x1EC)
        if not node:
            return '-'
        return ''.join('%x' % self.orig.o.read(u(node + at) + 0x44, 1)[0] for at in (0x80, 0x84, 0x88)) + ',%x' % self.orig.o.read(u(node + 0x1C) + 0x70, 1)[0]

    def _pieces(self):
        o = self.orig
        whole = bytearray(o.o.read(EVENT, way_in.SIZE))
        whole[0x20:0x30] = bytes(16)   # its places in the queues: the state's counts
        return [(EVENT, bytes(whole))] + (o.play_camera.pieces() if o.u32(CAMERA_PTR) else [])

    def _shown(self, answer='-'):
        o = self.orig
        if self.walking:
            o.bl = o.course._whole(self._pieces())
        pace = o.u32(PACE_WORDS)
        rows = [(p - PACE_MODES, (a - PACE_FRAMES) // 4, (b - PACE_FRAMES - 2) // 4) for p, a, b in [struct.unpack('<3I', o.o.read(PACE_WORDS, 12))]]
        return '%s;%s;%s' % (answer, self.state(), '%x' % rows[0][0] if pace and rows[0][0] == rows[0][1] == rows[0][2] else '-' if not pace else '?'), [], False

    def _run(self, at, *args, answer=False, floats=()):
        o = self.orig
        got = o.call(at, list(args), list(floats), budget=BUDGET)
        return self._shown('%x' % got if answer else '-')

    def _entrance(self, at, w):
        """Its place, the same again, its angle, then what it is numbered with."""
        x = [int(v, 16) for v in w]
        self.orig.o.write(at, struct.pack('<7IH3H', *x[:3], *x[:3], x[3], 0x11, x[4] & 0xFFFF, 0x22, 0x33) + bytes(4))

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        put, write, u = o.put, o.o.write, o.u32
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if kind == 'pqready':
            self.made, self.walking = True, u(CAMERA_PTR) != 0
            write(AT, bytes(0x3000))
            write(u(WORLD_PTR) + 0x40, bytes(0xC0))
            for i in (0, 1):
                head = EVENTS + 0x14 + 0x10 * i
                write(head, struct.pack('<4I', head, head, 0, 0x20 + 8 * i))
            put(EVENTS_PTR, EVENTS)
            write(EVENTS + 0x10, b'\1')
            put(OTHER, way_in.EVENT_VT)
            write(EVENT, b'\xAA' * way_in.SIZE)
            o.course._in_heap(lambda: o.call(way_in.MAKE, [EVENT]))
            for at in range(EVENT + 0x38, EVENT + 0x44, 4):   # the place, which it leaves as it was; ours is 0
                if u(at) == 0xAAAAAAAA:
                    put(at, 0)
            put(PACE_WORDS, 0)
            states = u(u(u(CAMERA_PTR) + 0x18) + 0x1C8) if self.walking and u(u(CAMERA_PTR) + 0x18) else 0
            if states and u(u(states + 0xE34)) == play_camera_read.STUB_TABLE:
                put(play_camera_read.STUB_TABLE + 0x20, FLAT_LOOK)
            return nothing
        if kind == 'pqparts':
            self.parts = True
            return nothing
        if kind == 'pqlink':
            if w[0] == 'none':
                put(LINK_PTR, 0)
            else:
                put(u(LINK_PTR) + 0x14, 0 if w[0] == 'bare' else MACHINE)
                put(u(LINK_PTR) + 0x1C, PLACE)
                put(MACHINE + 0x70, EVENT)
                if w[0] != 'bare':
                    write(MACHINE + 0x42, struct.pack('<H', x(0)))
                    self.may = x(1)
            return nothing
        if kind == 'pqat':
            put(u(LINK_PTR) + 0x1C, 0 if w[0] == 'none' else PLACE)
            if w[0] != 'none':
                write(PLACE, struct.pack('<3I', *(x(i) for i in range(3))))
            return nothing
        if kind == 'pqangle':
            write(u(u(CAMERA_PTR) + 0x18) + 0x1A4, struct.pack('<2I', x(0), x(1)))
            return nothing
        if kind == 'pqevents':
            put(EVENTS_PTR, 0 if w[0] == 'none' else EVENTS)
            for i in (0, 1):
                head = EVENTS + 0x14 + 0x10 * i
                write(head, struct.pack('<3I', head, head, 0))
            for event in (EVENT, OTHER):
                write(event + 0x20, bytes(16))
            put(EVENTS + 0x44, {'run': EVENT, 'other': OTHER}.get(w[0], 0))
            write(EVENTS + 0x10, bytes([w[0] != 'shut']))
            if len(w) > 1:
                head, node = EVENTS + 0x14 + 0x10 * x(1), EVENT + 0x20 + 8 * x(1)
                write(head, struct.pack('<3I', node, node, 1))
                write(node, struct.pack('<2I', head, head))
            return nothing
        if kind == 'pqtasks':
            fade = o.render.fade
            arg = fade._arg(fade.at(w[0]), 0, 0)
            put(arg + 4, CREATE_COURSE)
            put(arg + 0x6C, u(WORLD_PTR) + 0x10)
            o.world.left = 1 << 30   # its prepare and enter are answered
            self.course = o.call(CREATE, [self.tm, arg], budget=BUDGET)
            o.world.left, o.world.log = None, []
            put(self.course + 0xBC, 0)
            if x(1):
                arg = fade._arg(self.course if x(1) == 1 else 0, 0, 0)
                put(arg + 4, CREATE_STAGE)
                put(arg + 0x6C, self.course + 0xBC)
                self.stage = o.call(CREATE, [self.tm, arg], budget=BUDGET)
            return self._shown('%x,%x' % (self.course, self.stage))
        if kind == 'pqworld':
            for k, v in zip(w[::2], w[1::2]):
                at, width = FIELDS[k]
                write(u(WORLD_PTR) + at, struct.pack('<' + width, int(v, 16)))
            if u(MAP_PTR):
                write(u(MAP_PTR) + 0x7ABE, b'\1')
            return nothing
        if kind == 'pqask':
            write(ROOM, struct.pack('<B3xIHB', x(0), x(1), 0x1234, 0x56))
            return self._run(ASK, u(WORLD_PTR), ROOM, x(2), x(3), answer=True)
        if kind == 'pqto':
            return self._run(TO[w[0]], u(WORLD_PTR), x(1), answer=True)
        if kind == 'pqstage':
            return self._run(STAGE, 0 if w[0] == 'null' else self.course, 0 if w[0] == 'null' else x(0), answer=True)
        if kind == 'pqcourse':
            return self._run(COURSE, 0 if w[0] == 'null' else self.course, u(WORLD_PTR) + 0x10, 0 if w[0] == 'null' else x(0), answer=True)
        if kind == 'pqagain':
            for t in (self.course, self.stage):
                if t:
                    write(t + 0x60, b'\4')
                    put(t + 0x30, u(t + 0x30) & ~1)
            for t in [u(u(FADERS_PTR) + 0x10 + 4 * i) for i in range(15)] + [u(self.tm + 0x28)]:
                write(t + 0x1E9, b'\0')
                write(t + 0x6C, b'\0')
                put(t + 0x70, 0)
            return nothing
        if kind == 'pqbusy':
            write(u(u(FADERS_PTR) + 0x10 + 4 * x(0)) + 0x1E9, bytes([x(1)]))
            return nothing
        if kind == 'pqicon':
            fader = u(u(FADERS_PTR) + 0x10)
            if w[0] == 'none':
                put(fader + 0x1EC, 0)
                return nothing
            return self._run(ICON, fader, struct.unpack('<i', struct.pack('<I', x(0)))[0] & 0xFFFFFFFF, 0x77)
        if kind == 'pqpicture':
            return self._run(PICTURE, u(u(u(FADERS_PTR) + 0x10) + 0x1EC), x(0))
        if kind == 'pqstates':
            map_ = u(MAP_PTR)
            write(ROWS, b'\xAA' * (0x38 * 8))
            write(FLAGS, b'\xBB' * 0x800)
            put(map_ + 0x769C, x(0))
            put(map_ + 0x76A0, ROWS)
            self.lists = [int(v, 16) for v in w[1:]]
            write(map_ + 0x76AC, struct.pack('<3I', len(self.lists), 0x10, LIST_AT))
            for i, n in enumerate(self.lists):
                write(LISTS + 0xC * i, struct.pack('<3I', 0, n, FLAGS + 0x100 * i))
                put(LIST_AT + 4 * i, LISTS + 0xC * i)
            return nothing
        if kind == 'pqforget':
            o.call(FORGET, [u(MAP_PTR)])
            return '%s;%s' % (o.o.read(ROWS, 0x38 * 8).hex(), ','.join(o.o.read(FLAGS + 0x100 * i, 0x60).hex() for i in range(len(self.lists)))), [], False
        if kind == 'pqway':
            self._entrance(u(MAP_PTR) + 0x10, w)
            return nothing
        if kind == 'pqdoor':
            data = bytearray(o.o.read(u(u(MAP_PTR) + 0x38) + STAGE_ENTRANCES + 0x28 * x(0), 0x24))
            data[0x1E:0x20] = data[0x1E:0x20] if data[0x1F] < 0x80 else bytes(2)
            write(u(MAP_PTR) + 0x10, bytes(data))
            return data.hex(), [], False
        if kind == 'pqtold':
            return self._run(TOLD, u(WORLD_PTR), 0)
        if kind == 'pqwalk':
            self._entrance(ENTRANCE, w[:5])
            write(DIR, struct.pack('<3I', *(x(i) for i in range(5, 8))))
            return self._run(WALK, u(LINK_PTR), ENTRANCE, DIR, answer=True, floats=[x(8)])
        if kind == 'pqenter':
            self._entrance(ENTRANCE, w[:3] + ['0', w[3]])
            write(DIR, struct.pack('<3I', *(x(i) for i in range(4, 7))))
            return self._run(ENTER, EVENT, ENTRANCE, DIR, x(7), answer=True)
        if kind == 'pqcrack':
            return self._run(CRACK, EVENT, answer=True)
        if kind == 'pqhold':
            return self._run(HOLD, u(LINK_PTR))
        if kind == 'pqfree':
            return self._run(FREE, EVENTS, {'none': 0, 'event': EVENT, 'other': OTHER}[w[0]], answer=True)
        if kind == 'pqlook':
            write(LOOK, b'\xAA' * 0x2C)
            o.call(TELL_LOOK, [u(CAMERA_PTR), LOOK])
            return o.o.read(LOOK, 0x2C).hex(), [], False
        if kind == 'pqround':
            write(SPOT, struct.pack('<4I', 1, 2, 3, 4))
            o.call(ROUND, [u(u(CAMERA_PTR) + 0x18), SPOT, SPOT + 12])
            log, self.log = self.log, []
            return '%s;%s' % (o.o.read(SPOT, 16).hex(), ' '.join(log)), [], False
        if kind == 'pqput':
            for k, v in zip(w[::2], w[1::2]):
                at, width = way_in.FIELDS[k]
                write(EVENT + at, struct.pack('<' + width, int(v, 16)))
            return nothing
        if kind == 'pqfollow':
            o.world.left = 1 << 30
            return nothing
        if kind == 'pqnew':
            self.course = u(u(WORLD_PTR) + 0x10)
            return self._shown('%x' % self.course)
        if kind == 'pqstep':
            o.call(BEFORE, [self.tm], budget=BUDGET)
            for t in [u(u(FADERS_PTR) + 0x10 + 4 * i) for i in range(15)] + [u(self.tm + 0x28)]:
                if o.o.read(t + 0x1E9, 1)[0]:
                    old = u(t + 0x70)
                    o.call(u(u(t) + 0x60), [t], budget=BUDGET)
                    o.call(CALC, [t], budget=BUDGET)
                    if old and not u(t + 0x70):   # it went: its memory is let go of
                        self.stage = 0
                        self.course = 0 if old == self.course else self.course
            o.call(AFTER, [self.tm], budget=BUDGET)
            o.call(REST, [1, 0], budget=BUDGET)   # the other threads run
            return self._shown()
        if kind == 'pqtargets':
            stage, head = u(u(MAP_PTR) + 0x38), u(COLLISION_PTR) + TARGET_LIST
            self.nodes = [] if w[0] == 'none' else [NO_ROOM] + [stage + ROOMS + ROOM_SIZE * int(v, 16) + NODE for v in w]
            ring = [head] + self.nodes
            for i, at in enumerate(ring):
                write(at, struct.pack('<2I', ring[i - 1], ring[(i + 1) % len(ring)]))
            put(head + 8, len(self.nodes))
            return nothing
        if kind == 'pqkept':
            put(u(WORLD_PTR) + 0x6C + 4 * x(0), o.course.heap)
            put(u(MAP_PTR) + 0x3C, 5)
            self.taken = u(u(MAP_PTR) + 0x38)
            return nothing
        if kind == 'pqdown':
            at = u(u(MAP_PTR) + 0x38)
            if u(u(at)) != STAGE_DOWN:
                raise ValueError('the stage has another table')
            if w:
                put(MAP_PTR, 0)
            o.call(STAGE_DOWN, [at], budget=BUDGET)
            return nothing
        if kind == 'pqleft':
            map_, heap, seen = u(MAP_PTR), o.course.heap, []
            out = '%x,%x' % (u(map_ + 0x38) == self.taken, u(map_ + 0x3C)) if map_ else '-'
            if u(COLLISION_PTR):
                head = at = u(COLLISION_PTR) + TARGET_LIST
                for link in (4, 0):   # forward, then back
                    at = u(head + link)
                    while at != head and len(seen) < 0x100:
                        seen.append('%x' % self.nodes.index(at) if at in self.nodes else '?')
                        at = u(at + link)
                out += ';%x:%s' % (u(head + 8), ','.join(seen))
            return '%s;%x' % (out, u(heap + 0x48)), [heap], False
        # 'pqlack'
        if w[0] == 'stage':
            put(u(MAP_PTR) + 0x38, 0)
        elif w[0] == 'scene':
            put(u(ENGINE_PTR) + 0x28, 0)
        elif w[0] == 'event':
            put(MACHINE + 0x70, 0)
        else:
            put(LACK[w[0]], 0)
        return nothing
