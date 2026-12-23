"""Link walks into the next room (src/game/common/place_request.cpp, stage_object.cpp, holder_2c3034.cpp) on the original's side of
startup_run.py, after main; tests/objects/next_room_ops.cpp runs ours. The event is way_in.py's, the stage stage_read.py's or
startup_light_calc.py's 'rqmap', the actors and instances startup_eye_views.py's. Numbers are hex.

  'nrready [r]'            0x002724E0, the light of the room gone into, is answered from here on, and told with how far the rest is; Link
                           is in the room r then
  'nrviews'                the views of the pictures are made for real, after the whole start: 'eylook' shows them. It runs the static
                           initializers of the words the camera reads, as 'pvscreen' does, which would put another render task there
  'nrask r p'              0x002FD5E4 on the event with an entrance of the room r, and p whether pictures are made
  'nrflat r'               0x002FDB40 the same way
  'nrenter r f'            0x002769DC on the stage: the room, and whether its things are faded in
  'nrwithdraw'             0x004CDB2C: the event out of the queue it waits in; while it is there it can't be asked for again
  'nrevents v'             whether the events' object may be asked at all (+0x10)
  'nrarg i v'              the "ARG" 10 of the room i's entry
  'nrassets'               no asset singleton
  'nrui s n|none'          the interface's screen capture's state and the next; no interface
  'nrwas i v m u'          what the camera area of the room i remembers: its first word, and 1 or 0 for whether it is new
  'nrroom i s n u r..'     the room i of 'rqmap''s stage: its state, its number, its "UNQ", and the rooms whose links name it
  'nractor i r s b m|none'   the record of the actor i: its room, its serial, its +0x2C0, and its profile's +0x21; no profile
  'nrmesh i a b'           the instance i has a meshes, and b in its second list
  'nrlink n'               Link's actor's number
  'nrfull n m'             the array of the pictures' meshes has n in it and room for m
  'nrothers r', 'nrone r'  0x00276D80 on the stage, 0x001303C8 for one room
  'nrput i v'              0x004CE008 on the instance i
  'nrin i r'               0x005478B0 on the record of the actor i
  'nrnone rs|actors|link'  that one is not there
"""
import struct

import camera_read
import play_camera_read
import stage_read
import startup_eye_views
from way_in import EVENT, EVENTS, PACE_FRAMES, PACE_MODES, PACE_WORDS

OPS = ('nrready', 'nrwithdraw', 'nrviews', 'nrevents', 'nrask', 'nrflat', 'nrenter', 'nrarg', 'nrassets', 'nrui', 'nrwas', 'nrroom', 'nractor', 'nrmesh', 'nrlink', 'nrfull', 'nrothers',
       'nrone', 'nrput', 'nrin', 'nrnone')
AT, SIZE = 0x2D0C0000, 0x4000   # this module's own memory
ENTRANCE, PROFILES, LEADS, MESHES, PLAYER, LINK = (AT + a for a in (0, 0x100, 0x400, 0x1000, 0x2000, 0x2800))
ASK, FLAT, ENTER, LIGHT, OTHERS, ONE, PUT, IN = (0x002FD5E4, 0x002FDB40, 0x002769DC, 0x002724E0, 0x00276D80, 0x001303C8, 0x004CE008, 0x005478B0)
WITHDRAW = 0x004CDB2C
MAP_PTR, MGR_PTR, ASSETS_PTR, RENDER_PTR, UI_PTR, ACTORS_PTR, LINK_PTR = (0x0070C8E0, 0x00709D28, 0x0070BC60, 0x0070B960, 0x0070B800, 0x00706E20, 0x0070FB60)
ROOMS, ROOM_SIZE = stage_read.ROOMS, stage_read.ROOM_SIZE
ACTOR, INSTANCE = startup_eye_views.ACTOR, startup_eye_views.INSTANCE
POOL_C, POOL_MOST = 0x207C, 0x200
BUDGET = 40_000_000


class NextRoomOps:
    def __init__(self, orig):
        self.orig = orig
        self.ready, self.lit, self.scene, self.views, self.moves = False, False, False, False, None

    def _begin(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        self.ready = True
        o.map(AT, SIZE)
        o.o.write(AT, bytes(SIZE))
        o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._light, None, LIGHT, LIGHT))

    def _light(self, uc, pc, size, user):
        o = self.orig
        if not self.lit:
            return   # the game's own
        o.way_in.log.append('light,%x,%x,%s' % (o.reg(1), o.reg(2), self._where()))
        if self.moves is not None:
            o.o.write(self._stage() + 0x15B40, struct.pack('<H', self.moves))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def _stage(self):
        o = self.orig
        return o.u32(o.u32(MAP_PTR) + 0x38) if o.u32(MAP_PTR) else 0

    def _where(self):
        """The room Link is in and the one before, and the collision's list."""
        o, stage = self.orig, self._stage()
        if not stage:
            return '-'
        if self.scene:   # 'rqmap''s stage gives none before
            return '%x' % struct.unpack('<H', o.o.read(stage + 0x15B40, 2))
        out = '%x,%x' % struct.unpack('<2H', o.o.read(stage + 0x15B40, 4))
        mgr = o.u32(MGR_PTR)
        if mgr:
            head = mgr + 0xBF3C
            node, near = o.u32(head + 4), []
            while node != head and len(near) < 0x50:
                i = (node - stage - ROOMS - 0x504) // ROOM_SIZE
                near.append('%x' % i if 0 <= i < 0x40 else '-')
                node = o.u32(node + 4)
            out += ',%x[%s]' % (o.u32(head + 8), '.'.join(near))
        return out

    def _state(self):
        o, stage = self.orig, self._stage()
        u, read = o.u32, o.o.read
        out = [self._where()]
        words = struct.unpack('<3I', read(PACE_WORDS, 12))
        row = words[0] - PACE_MODES
        out.append(('%x' % row if words == (PACE_MODES + row, PACE_FRAMES + 4 * row, PACE_FRAMES + 4 * row + 2) else '?') if words[0] else '-')
        if stage:
            for i in range(min(struct.unpack('<i', read(stage + 0x15B3C, 4))[0], 0x40)):
                r = stage + ROOMS + ROOM_SIZE * i
                c, p = read(r + 0x2E4, 2)
                line = '%x,%x,%x,%x' % (u(r + 0x2E0), c, p, u(r + 0x3F8))
                a = u(r + 0x3D0) if not self.scene else 0
                if a and u(a) == camera_read.RING:
                    line += ',%x,%x' % (u(a + 0x1C), read(a + 0x28, 1)[0])
                elif a and u(a) == camera_read.PATH:
                    line += ',%x,%x,%x' % (u(a + 0x1C) != 0, u(a + 0x24), u(a + 0x34))
                out.append(line)
        kind = u(u(MAP_PTR) + 0x40) if u(MAP_PTR) else 0
        out.append(','.join('%x' % v for v in struct.unpack('<4I', read(kind + 0x15C, 16))) if kind else '-')
        if self.scene and u(RENDER_PTR):
            pool = u(RENDER_PTR) + POOL_C
            n = u(pool)
            out.append('%x:' % n + '.'.join(self._mesh(v) for v in struct.unpack('<%dI' % min(n, POOL_MOST), read(u(pool + 8), 4 * min(n, POOL_MOST)))))
            out.append(','.join('%x' % u(INSTANCE + 0x180 * i + 0x164) for i in range(8)))
        return ';'.join(out)

    @staticmethod
    def _mesh(at):
        return '%x' % (at - MESHES) if MESHES <= at < MESHES + 0x1000 else '0' if not at else '?'

    def _run(self, at, *args, answer=False):
        got, heaps, more = self.orig.way_in._run(at, *args, answer=answer, budget=BUDGET)
        return got + '#' + self._state(), heaps, more

    def _plain(self, at, *args, answer=False):
        got = self.orig.call(at, list(args), budget=BUDGET)
        return ('%x' % got if answer else '-') + '#' + self._state(), [], False

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        put, write, u = o.put, o.o.write, o.u32
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if not self.ready:
            self._begin()
        stage = self._stage()
        room = lambda i: stage + ROOMS + ROOM_SIZE * i
        if kind == 'nrready':
            self.lit, self.moves = True, x(0) if w else None
            return nothing
        if kind in ('nrask', 'nrflat'):
            write(ENTRANCE, b'\x11' * 0x28)
            write(ENTRANCE + 0x1E, struct.pack('<H', x(0)))
            if kind == 'nrflat':
                return self._run(FLAT, EVENT, ENTRANCE, answer=True)
            if self.views:   # what it makes is seen by startup_eye_views.py's
                o.eye_views.watch.clear()
                o.eye_views.watch.start()
            try:
                return self._run(ASK, EVENT, ENTRANCE, x(1), answer=True)
            finally:
                if self.views:
                    o.eye_views.watch.stop()
        if kind == 'nrenter':
            return self._run(ENTER, stage, x(0), x(1))
        if kind == 'nrviews':
            self.views = True
            for a in play_camera_read.INITIALIZERS:
                o.call(a, [])
            return nothing
        if kind == 'nrwithdraw':
            return self._run(WITHDRAW, EVENTS, EVENT, answer=True)
        if kind == 'nrevents':
            write(EVENTS + 0x10, bytes([x(0)]))
            return nothing
        if kind == 'nrarg':
            write(room(x(0)) + 0x5A, struct.pack('<H', x(1)))
            return nothing
        if kind == 'nrassets':
            put(ASSETS_PTR, 0)
            return nothing
        if kind == 'nrui':
            if w[0] == 'none':
                put(UI_PTR, 0)
            else:
                write(u(u(UI_PTR) + 0x1434) + 0xD, bytes([x(0), x(1)]))
            return nothing
        if kind == 'nrwas':
            a = u(room(x(0)) + 0x3D0)
            if a and u(a) == camera_read.RING:
                put(a + 0x1C, x(1))
                write(a + 0x28, bytes([x(2)]))
            return nothing
        if kind == 'nrroom':
            i = x(0)
            write(room(i) + 0x2E4, bytes([x(1)]))
            put(room(i) + 0x3C0, x(2))
            write(room(i) + 0x70, struct.pack('<H', x(3)))
            put(room(i) + 0x2E0, 0)
            write(room(i) + 0x2E5, b'\xFF')
            put(room(i) + 0x3F8, 0)
            named = [room(int(v, 16)) for v in w[4:]]
            write(room(i) + 0x304, struct.pack('<3I', len(named), 4, LEADS + 0x10 * i))
            write(LEADS + 0x10 * i, struct.pack('<%dI' % len(named), *named))
            self.scene = True
            put(u(MAP_PTR) + 0x40, 0)
            return nothing
        if kind == 'nractor':
            i = x(0)
            a = ACTOR + 0x300 * i + 4
            put(a, 0 if w[4] == 'none' else PROFILES + 0x24 * i)
            write(a + 0x50, struct.pack('<h', struct.unpack('<h', struct.pack('<H', x(1)))[0]))
            write(a + 0x56, struct.pack('<H', x(2)))
            put(a + 0x2C0, x(3))
            if w[4] != 'none':
                write(PROFILES + 0x24 * i + 0x21, bytes([x(4)]))
            return nothing
        if kind == 'nrmesh':
            i = x(0)
            for k in (0, 1):
                n, at = x(1 + k), MESHES + 0x200 * i + 0x100 * k
                write(at, b''.join(struct.pack('<I', at + 4 * j) for j in range(n)))
                write(INSTANCE + 0x180 * i + 0x5C + 0xC * k, struct.pack('<3I', n, n, at))
            self.scene = True
            return nothing
        if kind == 'nrlink':
            put(LINK_PTR, LINK)
            put(LINK + 0x10, PLAYER)
            put(PLAYER + 0x2CC, x(0))
            return nothing
        if kind == 'nrfull':
            write(u(RENDER_PTR) + POOL_C, struct.pack('<2I', x(0), x(1)))
            return nothing
        if kind == 'nrnone':
            put({'rs': RENDER_PTR, 'actors': ACTORS_PTR, 'link': LINK_PTR}[w[0]], 0)
            return nothing
        if kind == 'nrothers':
            return self._plain(OTHERS, stage, x(0), answer=True)
        if kind == 'nrone':
            return self._plain(ONE, u(RENDER_PTR), x(0))
        if kind == 'nrput':
            return self._plain(PUT, INSTANCE + 0x180 * x(0), x(1))
        # 'nrin'
        return '%x' % o.call(IN, [ACTOR + 0x300 * x(0) + 4, x(1)], budget=BUDGET), [], False
