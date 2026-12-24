"""What the world tells the sound (docs/sound.md, "The world's part in the sound"), with startup_soundcmd.py's made-up
sounds, machines, entries and rooms; world_sound_ops.h is our side. Every value is a hexadecimal word, a float by its bits.

  'swcall what ...'    one of CALLS; its answer, then the words startup_soundcmd.py shows after a scene change and this
                       module's (state()): those that take a room (ROOMS) with its kind, its number and its +0x08, or with
                       'next' the world's next one; pool, scrolled, place, resume and warp with the frames; keep with the depth; load and
                       named with a name (as 'sid') and the depth; music with 1 when Link walked over
  'swput what ...'     link v Link given a +0x14 with the byte +0xC0 v ('slink' makes Link); rows k g ... kind k's
                       rows of Mapdata, as many as there are sound groups g ('smap1' makes the object); load v whether
                       the library loads what it is asked to; loaded v whether it says that it has; level v the sound heap's next level; mramps n the
                       second machine's ramps' count; mnodes n its nodes'; mramp i v that ramp at v, mnode i v that node; vramps n the players' ramps' count,
                       players n their own; params v
                       the listener's words all v; far v +0x34's +0x98 and +0x9C; player v the first sound player's +0x40 to
                       +0x54; ring a b c its +0x84 to +0x86; bits a b the
                       first machine's words +0x58 and +0x5C; from k its last room's kind; world v the world's word +0x4C (the next room's number); logger 1
                       the second machine given a state logger with nothing to tell; virtual 1 its state 1's handler of the
                       form a virtual member has, noted as 'vh:'
  'swnull what'        a pointer taken away: system, engine, link, map, or one of the sound system's (NULLS)
"""
import struct

import arm_original

OPS = ('swcall', 'swput', 'swnull')
CALLS = {'kindmade': 0x004EA08C, 'kindenter': 0x004E985C, 'kinddrop': 0x004E977C, 'stagemade': 0x004E9C00,
         'stageenter': 0x004E9584, 'frame': 0x004EA15C, 'room': 0x004EAD1C, 'place': 0x004EB254, 'left': 0x004EC784,
         'goeson': 0x00537F50, 'load': 0x0025B57C, 'keep': 0x004EADBC, 'plays': 0x00588268, 'pool': 0x002DEE24,
         'stopplace': 0x00296190, 'kind8': 0x0029669C, 'named': 0x004EA028, 'resume': 0x002972C0, 'clear': 0x0029536C,
         'scrolls': 0x002DEFCC, 'scrolled': 0x002DEFD8, 'allows': 0x004EA118, 'warp': 0x002964B8, 'halt': 0x00296098,
         'music': 0x004EA1E4, 'walked': 0x002976F8}
ROOMS = ('kindmade', 'stagemade', 'room', 'place', 'goeson')
NULLS = {'part24': 0x24, 'part34': 0x34, 'pool38': 0x38, 'pool3c': 0x3C, 'ring': 0x40, 'machine2': 0x4C, 'machine1': 0x50}
DATA_LOADED, LOAD, SOUND_PTR = 0x0056BD28, 0x00495BD0, 0x00711F50
AREA = arm_original.HEAP + 0x94000   # after startup_sound_end's
ROOM, TEXT, STRING, LOGGER, LINK14, ROWS = AREA, AREA + 0x20, AREA + 0x80, AREA + 0xA0, AREA + 0x100, AREA + 0x200
VIRTUAL, SLOT = AREA + 0xC0, 32   # 'swput virtual', its stub's slot
MAX_ROWS = 0x80
SAFE_STRING_VTABLE = 0x006F5988


class WorldSoundOps:
    def __init__(self, commands):
        self.s, self.o = commands, commands.orig
        self.reset()

    def reset(self):   # the hooks went with the commands' own (close())
        self.ready = False
        self.load, self.loaded = 1, 0

    def _setup(self):
        self.s.frame._setup()
        if self.ready:
            return
        self.ready = True
        o = self.o
        if any(o.o.read(AREA, 0x200 + 0x20 * MAX_ROWS)):
            raise RuntimeError('startup_world_sound: the memory from 0x%x is in use' % AREA)
        self.s._patch(DATA_LOADED, self.on_loaded)
        self.s._patch(LOAD, lambda *a: o.ret(self.load), ret=False)   # the call itself is noted by startup_soundprep's
        o.uc.ctl_flush_tb()

    def on_loaded(self, uc, pc, size, user):   # (the data manager's +0x0C, name, flag)
        o = self.o
        o.calls.append('dl:%x,%s,%x' % (o.reg(0), o.cstr(o.reg(1)), o.reg(2)))
        o.ret(self.loaded)

    def state(self):
        o, u = self.o, self.o.u32
        s = u(SOUND_PTR)
        raw = lambda at, n: o.o.read(at, n).hex()
        words = lambda at, n: ','.join('%x' % u(at + 4 * i) for i in range(n))
        out = ['s' + words(s + 0x58, 5) + ':' + raw(s + 0x78, 12)]
        m1, m2, ring, p24, p34, p38 = [u(s + k) for k in (0x50, 0x4C, 0x40, 0x24, 0x34, 0x38)]
        room = lambda at: '%s.%x.%s' % (raw(at, 1), u(at + 4), raw(at + 8, 3))
        if m1:
            out.append('r%s,%s,%x,%x' % (room(m1 + 0x24), room(m1 + 0x30), u(m1 + 0x3C), u(m1 + 0x40)))
        if ring:
            out.append('g' + raw(ring + 0x84, 3))
        if p38:
            out.append('o' + ''.join(raw(u(u(p38 + 8) + 4 * i) + 0x49, 3) for i in range(u(p38))))
        if p24:
            out.append('v' + ';'.join(words(u(u(p24 + 0x174) + 4 * i) + 4, 4) for i in range(u(p24 + 0x16C))))
        if p34:
            out.append('t' + raw(p34 + 0xA0, 3) + ',' + words(p34 + 0x98, 2))
            if u(p34 + 0x18):
                out.append('a%x,%s' % (u(u(p34 + 0x18) + 0x1C), raw(u(p34 + 0x18) + 0x48, 1)))
            if u(p34 + 0x10):
                out.append('p' + words(u(p34 + 0x10), 24) + ',' + raw(u(p34 + 0x10) + 0x60, 1))
        if m2:
            if u(m2 + 0xBC):
                out.append('y' + words(u(m2 + 0xBC) + 0x40, 6))
            out.append('m' + ';'.join(words(u(u(m2 + 0x180) + 4 * i) + 4, 4) for i in range(u(m2 + 0x178))))
            out.append('q' + ';'.join(words(u(u(m2 + 0x16C) + 4 * i) + 4, 4) for i in range(u(m2 + 0x164))))
        return ' '.join(out)

    def _after(self):
        s = self.o.u32(SOUND_PTR)
        if s and all(self.o.u32(s + k) for k in NULLS.values()):
            self.s.after()
            self.s.scene_after()
        return self.state() if s else '-'

    def _put(self, what, w):
        o, u = self.o, self.o.u32
        s = u(SOUND_PTR)
        m1, m2 = u(s + 0x50), u(s + 0x4C)
        if what == 'link':
            o.o.write(LINK14, bytes(0xC0) + bytes([w[0] & 0xFF]))
            o.put(u(0x0070FB60) + 0x14, LINK14)
        elif what == 'rows':
            kind, groups = u(0x0070C8E0) + 0x44 + 0x16C * w[0], w[1:]
            assert len(groups) <= MAX_ROWS
            o.o.write(ROWS, b''.join(struct.pack('<I', g) + bytes(0x1C) for g in groups))
            for off, v in ((0, len(groups)), (0xE8, len(groups)), (0xEC, ROWS)):
                o.put(kind + off, v)
        elif what == 'load':
            self.load = w[0]
        elif what == 'loaded':
            self.loaded = w[0]
        elif what == 'level':
            o.prep.answers['level'] = w[0]
        elif what == 'mramps':
            o.put(m2 + 0x178, w[0])
        elif what == 'mnodes':
            o.put(m2 + 0x164, w[0])
        elif what == 'mnode':
            o.put(u(u(m2 + 0x16C) + 4 * w[0]) + 4, w[1])
        elif what == 'mramp':
            o.put(u(u(m2 + 0x180) + 4 * w[0]) + 4, w[1])
        elif what == 'vramps':
            o.put(u(s + 0x24) + 0x16C, w[0])
        elif what == 'players':
            o.put(u(s + 0x24) + 0x1C, w[0])
        elif what == 'params':
            for i in range(24):
                o.put(u(u(s + 0x34) + 0x10) + 4 * i, w[0])
            o.o.write(u(u(s + 0x34) + 0x10) + 0x60, bytes([0]))
        elif what == 'far':
            o.put(u(s + 0x34) + 0x98, w[0])
            o.put(u(s + 0x34) + 0x9C, w[0])
        elif what == 'player':
            for i in range(6):
                o.put(u(m2 + 0xBC) + 0x40 + 4 * i, w[0])
        elif what == 'ring':
            o.o.write(u(s + 0x40) + 0x84, bytes(w[:3]))
        elif what == 'bits':
            o.put(m1 + 0x58, w[0])
            o.put(m1 + 0x5C, w[1])
        elif what == 'from':
            o.o.write(m1 + 0x30, bytes([w[0] & 0xFF]))
        elif what == 'world':
            o.put(u(0x00709DF8) + 0x4C, w[0])
        elif what == 'virtual':
            stub = o.o.stub([0xE12FFF1E], slot=SLOT)
            self.s._patch(stub, lambda *a: o.calls.append('vh:'), ret=False)
            o.uc.ctl_flush_tb()
            o.put(VIRTUAL, VIRTUAL + 0x10)
            o.put(VIRTUAL + 0x10 + 4, stub)
            at = u(m2 + 0xC4 + 0x18 + 4) + 8
            o.put(at, 4)
            o.put(at + 4, (2 * (VIRTUAL - m2) + 1) & 0xFFFFFFFF)
        elif what == 'logger':
            o.put(m2 + 0xC4 + 0x10, LOGGER)
        else:
            raise ValueError(what)

    def _room(self, args):
        o = self.o
        if args and args[0] == 'next':
            return o.u32(0x00709DF8) + 0x48
        k, n, m = ([int(a, 16) for a in args] + [0, 0, 0])[:3]
        o.o.write(ROOM, struct.pack('<BxxxIHBx', k & 0xFF, n, m, 1))
        return ROOM

    def op(self, kind, args):
        self._setup()
        o, u = self.o, self.o.u32
        s = u(SOUND_PTR)
        what, args = args[0], args[1:]
        if kind == 'swput':
            self._put(what, [int(a, 16) for a in args])
            return '-', [], False
        if kind == 'swnull':
            o.put({'system': SOUND_PTR, 'engine': 0x00712468, 'link': 0x0070FB60, 'map': 0x0070C8E0}.get(what) or s + NULLS[what], 0)
            return '-', [], False
        f, answer = CALLS[what], '-'
        m2 = u(s + 0x4C) if s else 0
        if what in ROOMS:
            r0 = o.call(f, [u(s + 0x50) if what == 'goeson' else s, self._room(args)])
            if what == 'goeson':
                answer = '%x' % (r0 & 0xFF)
        elif what in ('load', 'named'):
            o.o.write(TEXT, self.s.name(args[0]).encode() + b'\0')
            o.o.write(STRING, struct.pack('<II', SAFE_STRING_VTABLE, TEXT))
            answer = '%x' % (o.call(f, [0 if what == 'load' else s, STRING, int(args[1], 16)]) & 0xFF)
        elif what == 'keep':
            o.call(f, [s, int(args[0], 16)])
        elif what == 'plays':
            answer = '%x' % (o.call(f, [s]) & 0xFF)
        elif what in ('pool', 'scrolled'):
            o.call(f, [u(s + 0x3C), int(args[0], 16)])
        elif what in ('stopplace', 'resume', 'warp'):
            o.call(f, [m2, int(args[0], 16)])
        elif what == 'music':
            o.call(f, [s, int(args[0], 16)])
        elif what in ('kind8', 'clear', 'halt'):
            o.call(f, [m2])
        else:
            o.call(f, [s])
        return answer + ' ' + self._after(), [], False
