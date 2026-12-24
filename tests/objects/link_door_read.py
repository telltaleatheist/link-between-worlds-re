"""Link put at his door (src/game/player/player_door.cpp) on the original's side of startup_run.py; tests/objects/link_door_ops.cpp runs
ours. One op, 'lz' and a verb; numbers are hex, a float its bits.

  on               before he is made: what his machine asks of what the test has not got is answered (on ours alone: here it is there, or asked below)
  ready            once he is made: the calls below answered from here on; no StreetPass object in play
  library          the sound library's answers are 'popen''s from here on (startup_soundprep.py), not 'lnaudio''s
  set [x v]*       v given to x (FIELDS)
  junk s           every number of his that is only kept (JUNK) given one drawn from s
  was s            he is in state s, with an action of its kind, made as its constructor makes the ones that are ported and else as the base's
  world k n h      the place he is in: its kind, its number and +0x08
  flag i v         the save's flag i
  stage x y z w    the stage's own place and way at the door
  line v           what a line through the collision answers
  street v         the StreetPass object in play: 0 none, 1 with nothing at +0x5B0, 2 with that but no marks, 3 all
  root v           the heap of his items' models: his own, or none
  gone x           a pointer null
  door x y z w     0x001DB8D8
  making           0x001DB8E0 with his items' models read again: how shadows are made (0x0070BB68) while one of his things gets its own
  arrive           0x0028F370
  hearts v         0x001DD48C
  add v            0x00149BD4 on +0x598
  shine            0x0028FE68
  glint            the same while its sound may play: its own numbers alone
  pose             0x0028FE4C, with a place to be held at when his action is of kind 1
  looks            0x0053F758
  camera           0x002D12B4
  under x y z r m  0x0052E454
  rs               0x0052EE58
  level i          0x00537B18
  button b i       0x002D4434 on the button b with the item i
  lost n           0x004C69DC
  mark n           0x002E2074
  long v           0x002D3B28

and what a scene asks of him (src/game/player/player_scene.cpp):

  go s [p]*        the state s asked for with the parameters p, and his machine's change of state (0x002908B8)
  word k w v       thing k's own color w is v
  covers           the covers' list (0x00712450), with nothing on it: his cover looks for itself there as it goes
  hide v           0x001DC844
  lit v            0x001DE2B0
  lit1 i v         0x002D4210 on his thing i
  plain v          0x001DE330
  bare i [n]       the thing i has no model; with n, a model whose n materials are not there
  let n v a x y z m   0x001DC3C4: he holds the number n; the actor there (when v is not 0; of another type when it is 2, gone when it is 3) answers a; the speed, and the mark m
  say name|-       0x004EA104 for the sound of that name, or with no sound system
  allow            0x004EB178
  rate u|l         0x0053EE20 on his upper or lower motion
  rails k          0x00581B9C and, when it is so, 0x00582250, on a map with no stage (0), one with no rails (1), one with 5 (2), or no map (3)

Most compare what was asked, in order, and every byte of him and of his parts: link_made_read.py. Asked are: the kinds of state that are not
ported, as each begins and ends; his place given anew by a state (0x001DE378); his painting's shapes (0x002D3110); a line through the
collision (0x004A8030); and a frame of his machine (0x002927A0). The first three do nothing here but that 'broom' states get a place
to look at. Where he is drawn is compared by 'lh look'."""
import struct

import arm_original

OPS = ('lz',)
AT = arm_original.HEAP + 0x3B5000   # past link_shown_read.py's
PLAY, BATTLE, MARKS, LIGHTS, STAGE, ENTRANCE, OUT = AT, AT + 0x600, AT + 0x700, AT + 0x800, AT + 0x900, AT + 0xA00, AT + 0xA40
LINKS, PLACE, ROOT, EVENTS, HOLDER, SOUND, IN_PLAY, LIGHTS_PTR, STAGE_PTR, SHADOW_MODE = (
    0x00711010, 0x00709DF8, 0x00712538, 0x0070B728, 0x0070BB80, 0x00711F50, 0x00709F30, 0x0070BB18, 0x0070C8E0, 0x0070BB68)
DOOR, ARRIVE, HEARTS, ADD, SHINE, POSE, LOOKS, CAMERA, UNDER, RS, LEVEL, BUTTON, LOST, MARK, LONG = (
    0x001DB8D8, 0x0028F370, 0x001DD48C, 0x00149BD4, 0x0028FE68, 0x0028FE4C, 0x0053F758, 0x002D12B4, 0x0052E454, 0x0052EE58, 0x00537B18, 0x002D4434, 0x004C69DC,
    0x002E2074, 0x002D3B28)
GO, HIDE, LIT, LIT_ONE, PLAIN, LET, SAY, ALLOW, RATE, HAS_RAILS, RAILS = (
    0x002908B8, 0x001DC844, 0x001DE2B0, 0x002D4210, 0x001DE330, 0x001DC3C4, 0x004EA104, 0x004EB178, 0x0053EE20, 0x00581B9C, 0x00582250)
SCENE, COVERS, ACTORS_OBJECT, HELD_TYPE, COVERS_PTR = AT + 0x1000, AT + 0x2000, 0x00706E20, 0x007260D0, 0x00712450
STATE_NAMES, UP, DEGREE = 0x005C88D4, 0x007A923C, 0x00711D18
LINE, MOVED, PAINTING, BASE, KINDS, STATES, FLAG_BIT = 0x004A8030, 0x001DE378, 0x002D3110, 0x002D5C70, 0x006A33C8, 0x007111A8, 0x00120B44
# The kinds of action that are not ported: how each begins and ends
ENTER = {1: 0x00363A0C, 2: 0x0031E54C, 6: 0x00346B24, 7: 0x00366694, 8: 0x002DCAE4, 9: 0x002D5D40, 11: 0x003773F8, 15: 0x0038E13C, 16: 0x002DBC50, 17: 0x003783F4,
         19: 0x0028E480, 22: 0x002DAE08, 23: 0x0038B670, 24: 0x00255E6C}
LEAVE = {1: 0x00365D2C, 2: 0x003209BC, 6: 0x00347B40, 7: 0x00367148, 8: 0x002DD494, 9: 0x002D710C, 11: 0x00378318, 15: 0x0038F074, 16: 0x002DCAE0, 17: 0x0037909C,
         19: 0x0028F15C, 22: 0x002DBB9C, 23: 0x0038E0EC, 24: 0x002567E4}
# What the camera looks at, of the kinds whose own way of saying it is not ported
LOOKS_AT = (0x00556FA4, 0x0054D130, 0x005538D4, 0x00557208, 0x0053EEEC, 0x005534AC, 0x005573B8, 0x00547020, 0x00546730, 0x0055B768, 0x00559304,
            0x005572E0, 0x00553584, 0x00546F18, 0x0055B848)
VTABLES = (0x006E3098, 0x006E4984, 0x006E0754, 0x006E30C8, 0x006E49B4, 0x006DA434, 0x006E3038, 0x006E4A14, 0x006DD7E0, 0x006DD6F0, 0x006E6D18,
           0x006E58E0, 0x006E49E4, 0x006E3068, 0x006E8964, 0x006E6D78, 0x006DD7B0, 0x006E5910, 0x006DD750, 0x006DA464, 0x006DD720, 0x006DD810,
           0x006DD780, 0x006E6D48, 0x006D6870)
# Where each is: in him (p), his machine (m), its action (a), his model (b), his +0x604 (g), or another part, by its place; and its size
FIELDS = {'left': ('p', 0x598, 1), 'most': ('p', 0x599, 1), 'down': ('p', 0x6C8, 1), 'safe': ('p', 0x6C1, 1), 'again': ('p', 0x6BE, 1),
          'm7c': ('m', 0x7C, 1), 'm164': ('m', 0x164, 1), 'm168': ('m', 0x168, 4), 'b0': ('m', 0xB0, 1), 'bc': ('m', 0xBC, 1), 'be': ('m', 0xBE, 1), 'bf': ('m', 0xBF, 1), 'c8': ('m', 0xC8, 1),
          'near': ('m', 0x9C, 4), 'speed': ('m', 0xA0, 4), 'a4': ('m', 0xA4, 4), 'a8': ('m', 0xA8, 4), 'ac': ('m', 0xAC, 4), 'b4': ('m', 0xB4, 4), 'b8': ('m', 0xB8, 4),
          'm89': ('a', 0x89, 1), 'e4': ('a', 0xE4, 1), 'd6': ('a', 0xD6, 1), 'd7': ('a', 0xD7, 1),
          'kind': ('g', 0x33C, 1), 'flags': ('g', 0x328, 4), 'goodx': ('g', 0x68, 4), 'goody': ('g', 0x6C, 4), 'goodz': ('g', 0x70, 4),
          'gauge': (0x5F8, 0x10, 4), 'm38': (0x5F8, 0x38, 1)}


def _row(of, kind, *at):
    return [(of, a, kind) for a in at]


def _run(first, n, by=4):
    return range(first, first + n * by, by)


JUNK = (_row('p', 'f', *_run(0x368, 3), *_run(0x3D0, 3), *_run(0x3DC, 3)) + _row('p', 'w', 0x3E8) + _row('p', 'f', *_run(0x59C, 4)) + _row('p', 'b', *_run(0x5AC, 4, 1)) +
        _row('p', 'f', *_run(0x5B4, 3)) + _row('p', 'w', 0x5C0) + _row('p', 'f', *_run(0x5C4, 12)) + _row('p', 'w', 0x620) +
        _row('p', 'b', 0x6B9, 0x6BA, 0x6BB, 0x6BC, 0x6BD, 0x6BF, 0x6C0, 0x6C2, 0x6C3, 0x6C4, 0x6C5, 0x6C6, 0x6C7) + _row('p', 'f', 0x6CC, 0x6D0) + _row('p', 'w', 0x6D8) +
        _row('p', 'f', *_run(0x70C, 3), 0x718) + _row('p', 'w', 0x71C) + _row('p', 'f', 0x720, 0x724) + _row(0x5F4, 'w', 0x3BA4, 0x3BA8) +
        _row(0x5F8, 'f', 0x10, 0x14) + _row(0x5F8, 'w', 0x18, 0x1C, 0x20) + _row(0x5F8, 'f', 0x24, 0x28, 0x30, 0x34) + _row(0x5F8, 'b', 0x38, 0x39) +
        _row(0x5FC, 'w', 0x18, 0x1C, 0x20) + _row(0x5FC, 'f', 0x24, 0x28) + _row(0x5FC, 'w', 0x2C) + _row(0x5FC, 'f', 0x30, 0x34) +
        _row(0x618, 'f', *_run(0x14, 6)) + _row(0x618, 'b', 0x2C, 0x2D) + _row(0x618, 'w', 0x30) +
        _row('m', 'b', 0x20) + _row('m', 'w', *_run(0x24, 7), 0x44, 0x5C) + _row('m', 'b', 0x7E, 0x7F, 0x80, 0x84) + _row('m', 'w', 0x88) + _row('m', 'f', 0x8C, 0x9C, 0xA0) +
        _row('m', 'w', 0xA4, 0xA8) + _row('m', 'f', 0xAC) + _row('m', 'b', 0xB0) + _row('m', 'f', 0xB4, 0xB8) + _row('m', 'b', *_run(0xBC, 0x15, 1), 0x160, 0x161) + _row('m', 'f', *_run(0x170, 3)) +
        _row('b', 'w', 0xAC) + _row('b', 'b', 0xC8, 0xC9, 0xCA, 0xCB, 0xCD) + _row('b', 'f', *_run(0xD0, 3), *_run(0xE8, 3), 0x11C, 0x120) +
        _row('b', 'b', 0x42) + _row('u', 'f', 0x88, 0x8C) + _row('b', 'b', 0x62) + _row('l', 'f', 0x88, 0x8C))
BUDGET = 2_000_000_000


class LinkDoorOps:
    def __init__(self, orig, fault):
        self.orig, self.fault, self.log, self.line = orig, fault, None, 0
        from unicorn import UC_HOOK_CODE
        self.named = {a: 'enter' for a in ENTER.values()}
        self.named.update({a: 'leave' for a in LEAVE.values()})
        self.named.update({LINE: 'line', MOVED: 'moved', PAINTING: 'painting'})
        self.named.update({at: 'looks' for at in LOOKS_AT})
        for at in self.named:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._reached, None, at, at))

    def _reached(self, uc, pc, size, user):
        if self.log is None:
            return
        if self.named[pc] == 'looks':
            raise self.fault('notported@%x' % pc)
        o = self.orig
        u, r = o.u32, [o.reg(i) for i in range(4)]
        words = lambda at, n: struct.unpack('<%dI' % n, o.o.read(at, 4 * n))
        what, answer = self.named[pc], None
        if what == 'enter':
            self.log.append('%x,%x,%x,%x,%x' % (pc, *struct.unpack('<2H2B', o.o.read(r[1], 6))))
        elif what == 'mode':
            self.log.append('mode%x' % u(SHADOW_MODE))
        elif what == 'leave':
            self.log.append('%x' % pc)
        elif what == 'moved':
            self.log.append('%x,' % pc + ','.join('%x' % v for v in (*words(r[1], 3), r[2])))
        elif what == 'painting':
            self.log.append('%x,%x,%x' % (pc, r[0] == u(self._at('g') + 0x28), r[1]))
        else:
            q = r[1]
            half, two = struct.unpack('<H', o.o.read(q + 0x10, 2))[0], o.o.read(q + 0x28, 2)
            self.log.append('%x,' % pc + ','.join('%x' % v for v in (*words(q, 4), half, *words(q + 0x14, 2), *words(u(q + 0x1C), 3), *words(u(q + 0x20), 3), *words(q + 0x24, 1), *two, r[2])))
            answer = self.line
        if answer is not None:
            uc.reg_write(o.A.UC_ARM_REG_R0, answer)
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR) & ~1)

    @property
    def him(self):
        return self.orig.link_made.player

    def _at(self, of):
        u, p = self.orig.u32, self.him
        if of == 'p':
            return p
        if of == 'a':
            return u(u(p + 0x614) + 0x48)
        if of in ('u', 'l'):
            return u(u(p + 0x600) + (0x4C if of == 'u' else 0x6C))
        return u(p + ({'m': 0x614, 'b': 0x600, 'g': 0x604}[of] if isinstance(of, str) else of))

    def _run(self, at, *args, floats=()):
        """The call, in his heap; its answer, and what was asked."""
        o = self.orig
        made = o.link_made
        self.log, kept, made.log = [], made.log, []

        def call():
            return o.call(at, list(args), floats=list(floats), budget=BUDGET)
        try:
            answer = o.course._in_heap(call)
        finally:
            o.links.log = []   # the effects and sounds of the state's name: test_link_state_machine.py
            # a frame of his machine, the last thing asked
            log, self.log, stepped, made.log = self.log, None, made.log, kept
        return answer, ' '.join(log + stepped)

    def _whole(self, answer, asked):
        o = self.orig
        u = o.u32
        holder, events = u(HOLDER), u(EVENTS)
        numbers = (o.u8(holder + 0x5C) if holder else 0, u(BATTLE + 0x34), u(MARKS + 0x24), u(MARKS + 0x28), u(SHADOW_MODE), u(events + 0x48) if events else 0)
        return answer + ';' + asked + ';' + ','.join('%x' % v for v in numbers), o.life._state('')[1] + [u(self.him + 0x2C8)], False

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        words = lambda at, n: ','.join('%x' % v for v in struct.unpack('<%dI' % n, o.o.read(at, 4 * n)))
        if verb == 'on':
            return nothing
        if verb == 'ready':
            write(AT, bytes(0xB00))
            put(IN_PLAY, 0)
            self.line = 0
            o.call(STATE_NAMES, [], budget=BUDGET)   # the states' names, as at start-up
            write(UP, struct.pack('<3f', 0, 1, 0))   # sead's Vector3f::ey, and what the stairs turn by, the same
            put(DEGREE, 0x00B60B61)
            for at, there in ((LIGHTS_PTR, LIGHTS), (STAGE_PTR, STAGE)):
                if not u(at):
                    put(at, there)
            return nothing
        if verb == 'library':
            o.links.archive = None
            return nothing
        if verb == 'set':
            for i in range(0, len(w), 2):
                if w[i] == 'd4':
                    put(self._at('m') + 0xD4, self.him if x(i + 1) else 0)
                    continue
                of, off, size = FIELDS[w[i]]
                write(self._at(of) + off, struct.pack('<I', x(i + 1))[:size])
            return nothing
        if verb == 'junk':
            v = x(0)
            for of, off, what in JUNK:
                v = v * 1664525 + 1013904223 & 0xFFFFFFFF
                write(self._at(of) + off, {'b': bytes([v >> 24]), 'w': struct.pack('<I', v), 'f': struct.pack('<f', (v >> 16 & 0x3FFF) / 256 - 32)}[what])
            return nothing
        if verb == 'was':
            m, s = self._at('m'), x(0)
            write(m + 0x42, struct.pack('<H', s))
            k = o.u8(STATES + 16 * s) if s != 0xFFFF else 0
            write(self._at('a'), bytes(0x1CC))
            if k in ENTER:
                o.call(BASE, [self._at('a'), m + 0x4C])
                put(self._at('a'), VTABLES[k])
            else:
                o.course._in_heap(lambda: o.call(u(KINDS + 8 * k), [m]))
            if k == 20:
                write(self._at('a') + 0x100, struct.pack('<3f', 1, 2, 3))
            return nothing
        if verb == 'world':
            write(u(PLACE) + 0x18, struct.pack('<B', x(0)))
            put(u(PLACE) + 0x1C, x(1))
            write(u(PLACE) + 0x20, struct.pack('<H', x(2)))
            return nothing
        if verb == 'flag':
            bit = o.call(FLAG_BIT, [x(0)])
            at = u(EVENTS) + 0x48 + 4 * (bit >> 5)
            put(at, u(at) & ~(1 << (bit & 31)) | x(1) << (bit & 31))
            return nothing
        if verb == 'stage':
            write(u(STAGE_PTR) + 0x10, struct.pack('<3I', x(0), x(1), x(2)))
            put(u(STAGE_PTR) + 0x28, x(3))
            return nothing
        if verb == 'line':
            self.line = x(0)
            return nothing
        if verb == 'street':
            put(IN_PLAY, PLAY if x(0) else 0)
            put(PLAY + 0x5B0, BATTLE if x(0) > 1 else 0)
            put(BATTLE + 0x7C, MARKS if x(0) > 2 else 0)
            return nothing
        if verb == 'root':
            put(u(ROOT) + 0x1950, o.course.heap if x(0) else 0)
            return nothing
        if verb == 'gone':
            p, m = self.him, self._at('m')
            for at in {'links': (LINKS,), 'him': (u(LINKS) + 0x14,), 'place': (PLACE,), 'root': (ROOT,), 'events': (EVENTS,), 'holder': (HOLDER,), 'sound': (SOUND,),
                       'listener': (u(SOUND) + 0x58,), 'contacts': (p + 0x5F4,), 'gauge': (p + 0x5F8,), 'buttons': (p + 0x5FC,), 'model': (p + 0x600, m + 0x18),
                       'instance': (u(p + 0x600) + 0x10,), 'stands': (p + 0x604, m + 0x1C), 'hits': (p + 0x608,), 'machine': (p + 0x614,), 'camera': (p + 0x618,), 'covers': (COVERS_PTR,), 'looker': (u(p + 0x618) + 0x10,),
                       'action': (m + 0x48,), 'slot': (p + 0x630 + 4 * x(1),) if len(w) > 1 else (), 'button': (p + 0x694 + 12 * x(1),) if len(w) > 1 else ()}[w[0]]:
                put(at, 0)
            return nothing
        if verb == 'door':
            write(ENTRANCE, struct.pack('<7I', x(0), x(1), x(2), 0x7F800001, 0x7F800002, 0x7F800003, x(3)))   # the three between are read by nothing
            return self._whole('-', self._run(DOOR, u(LINKS), ENTRANCE)[1])
        if verb == 'making':
            from unicorn import UC_HOOK_CODE
            at = u(u(u(self.him + 0x634)) + 8)
            self.named[at] = 'mode'
            o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._reached, None, at, at))
            o.uc.ctl_flush_tb()
            write(ENTRANCE, o.o.read(self.him + 0x3D0, 12) + bytes(16))
            return self._run(DOOR, u(LINKS), ENTRANCE)[1], [], False
        if verb == 'arrive':
            return self._whole('-', self._run(ARRIVE, self._at('m'))[1])
        if verb == 'hearts':
            answer, asked = self._run(HEARTS, self.him, x(0), 1)
            return self._whole('%x' % answer, asked)
        if verb == 'add':
            self._run(ADD, self.him + 0x598, x(0), 1)
            return '%x' % o.u8(self.him + 0x598), [], False
        if verb == 'shine':
            return self._whole('-', self._run(SHINE, self._at('m') + 0x98)[1])
        if verb == 'glint':
            m = self._at('m')
            asked = self._run(SHINE, m + 0x98)[1]
            return words(m + 0x9C, 5) + ',%x,' % o.u8(m + 0xB0) + words(m + 0xB4, 2) + ';' + asked + ';%x,%x' % (o.u8(u(self.him + 0x5F8) + 0x39), u(self.him + 0x3F4) != 0), [], False
        if verb == 'pose':
            if u(self._at('a')) == VTABLES[1]:
                write(self._at('a') + 0xA4, struct.pack('<12f', *(0.5 * i - 2 + o.u8(self._at('m') + 0x42) for i in range(12))))
            asked = self._run(POSE, self._at('m'))[1]
            body = u(self._at('b') + 0x10)
            return self._whole(words(body + 0x80, 12) + ',' + words(body + 0x74, 3), asked)
        if verb == 'looks':
            write(OUT, bytes(12))
            answer = self._run(LOOKS, self._at('m'), OUT)[0]
            return '%x,' % (answer & 0xFF) + words(OUT, 3), [], False
        if verb == 'camera':
            return self._whole('-', self._run(CAMERA, u(self.him + 0x618))[1])
        if verb == 'under':
            write(OUT, struct.pack('<3I', x(0), x(1), x(2)))
            answer, asked = self._run(UNDER, self.him, OUT, x(4), floats=(x(3),))
            return '%x' % (answer != 0) + ';' + asked, [], False
        if verb == 'rs':
            return '%x' % self._run(RS, self.him)[0], [], False
        if verb == 'level':
            return '%x' % self._run(LEVEL, self.him + 0x40C, struct.unpack('<I', struct.pack('<i', x(0) - 0x100 if x(0) > 0x7F else x(0)))[0])[0], [], False
        if verb == 'button':
            b = self.him + 0x694 + 12 * x(0)
            write(b + 5, bytes([x(1)]))
            return self._whole('-', self._run(BUTTON, b)[1])
        if verb == 'lost':
            return self._whole('-', self._run(LOST, u(IN_PLAY), x(0))[1])
        if verb == 'mark':
            return self._whole('-', self._run(MARK, BATTLE, x(0))[1])
        if verb == 'long':
            return self._whole('-', self._run(LONG, u(self.him + 0x5F8), x(0))[1])
        if verb == 'go':
            a = self._at('a')
            write(a + 4, struct.pack('<H', x(0)))
            for i in range(1, len(w)):
                put(a + 4 + 4 * i, x(i))
            answer, asked = self._run(GO, self._at('m'))
            return self._whole('%x' % answer, asked)
        if verb == 'covers':
            put(COVERS_PTR, COVERS)
            write(COVERS + 0x4C, struct.pack('<4I', COVERS + 0x4C, COVERS + 0x4C, 0, 0x30))
            return nothing
        if verb in ('hide', 'lit', 'plain'):
            return self._whole('-', self._run({'hide': HIDE, 'lit': LIT, 'plain': PLAIN}[verb], self.him, x(0))[1])
        if verb == 'lit1':
            return self._whole('-', self._run(LIT_ONE, u(self.him + 0x630 + 4 * x(0)), x(1))[1])
        if verb == 'bare':
            thing = u(self.him + 0x630 + 4 * x(0))
            if len(w) > 1:
                put(SCENE + 0x204, x(1))
                put(u(thing + 4) + 0x20, SCENE + 0x200)
            else:
                put(thing + 4, 0)
            return nothing
        if verb == 'word':
            put(u(self.him + 0x630 + 4 * x(0)) + 0x0C + 4 * x(1), x(2))
            return nothing
        if verb == 'let':
            actor, table = SCENE + 0x400, SCENE + 0x100
            write(SCENE, bytes(0x1000))
            types = o.o.stub([0xE59024EC, 0xE1520001, 0x03A00001, 0x13A00000, 0xE12FFF1E], slot=20)   # whether the type asked for is the word at +0x4EC
            letting = o.o.stub([0xE58014E0, 0xE58024E4, 0xE59004E8, 0xE12FFF1E], slot=21)            # what it is given kept, and the word at +0x4E8
            put(SCENE, types)
            put(SCENE + 0x5C, letting)
            put(actor, SCENE)
            put(actor + 0x2CC, x(0))
            write(actor + 0x2D7, bytes([x(1) == 3]))
            put(actor + 0x4E8, x(2))
            put(actor + 0x4EC, 0 if x(1) == 2 else HELD_TYPE)
            write(actor + 0x4F1, bytes([x(7)]))
            put(actor + 0x2E0, x(8))
            put(table + 4, table + 0x20)
            put(table + 0x20 + 4 * (x(0) >> 22 & 7), actor if x(1) else 0)
            write(OUT, struct.pack('<3I', *(x(i) for i in (3, 4, 5))))
            put(self.him + 0x620, x(0))
            kept = u(ACTORS_OBJECT)
            put(ACTORS_OBJECT, table - 0x3DBBC)
            try:
                answer = self._run(LET, self.him, OUT, x(6))[0]
            finally:
                put(ACTORS_OBJECT, kept)
            given = u(actor + 0x4E0)
            return '%x,%x,%x,%x,%s' % (answer, u(self.him + 0x620), u(actor + 0x2E0), given, words(u(actor + 0x4E4), 3) if given else '-'), [], False
        if verb == 'say':
            write(SCENE, struct.pack('<2I', 0x006F5988, SCENE + 0x10) + bytes(8) + w[0].encode() + b'\0')
            answer = self._run(SAY, 0 if w[0] == '-' else u(SOUND), SCENE, 0)[0]
            return '%x,%x,%x' % (answer, u(self.him + 0x3F0) != 0, u(self.him + 0x3F4) != 0), [], False
        if verb == 'allow':
            sound = u(SOUND)
            if sound and u(sound + 0x40):
                write(u(sound + 0x40) + 0x84, bytes(3))
            entries = [u(u(u(sound + 0x38) + 8) + 4 * i) for i in range(u(u(sound + 0x38)))] if sound and u(sound + 0x38) else []
            for e in entries:
                write(e + 0x49, bytes((0, 0, 1)))
            self._run(ALLOW, sound)
            return o.o.read(u(sound + 0x40) + 0x84, 3).hex() + ';' + ''.join(o.o.read(e + 0x49, 3).hex() for e in entries), [], False
        if verb == 'rate':
            motion = self._at('b') + (0x3C if w[0] == 'u' else 0x5C)
            o.call(RATE, [motion], budget=BUDGET)
            return '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0), [], False
        if verb == 'rails':
            write(SCENE, bytes(0x100))
            put(SCENE + 0x38, SCENE + 0x80 - 0x15B4C if x(0) else 0)
            if x(0) == 2:
                write(SCENE + 0x80, struct.pack('<3I', 5, 5, SCENE + 0x90))
            answer = self._run(HAS_RAILS, 0 if x(0) == 3 else SCENE)[0]
            return '%x' % answer + (',%x' % u(self._run(RAILS, SCENE)[0]) if answer else ''), [], False
        raise ValueError(verb)
