"""The sound system's own work at the start of each sound frame (0x004E9A08; docs/sound.md, "The start of the sound's
frame"), with startup_soundcmd.py's made-up sounds, entries and rooms; sound_frame_ops.h is our side. Every value is a
hexadecimal word, a float by its bits.

  'sfent n off v ...'  entry n's words from off on (one of ENTRY_BYTES: a byte), one for each v
  'sfgrp n off v'      group n's word at off, halfword (2c, 2e) or byte (a8)
  'sframp n i v'       group n's ramp i at v, with nothing left to do
  'sfact n k'          entry n's actor: the ring (1) or none (0)
  'sfown n o'          entry n's owner: the sound object o, or none (ffffffff)
  'sfjoin n g'         entry n at the end of group g's list, and the group in use (the pool's second list)
  'sfwait n'           entry n at the end of the list of the sounds waiting to start (+0x44)
  'sfsnd n v a b c d w'  the sound entry n holds: its volume, pan, surround pan, send and +0x44 (its +0x30, +0x38 to +0x44)
                       and its volume ramp's value, which 0x0056A138 answers
  'sfview k v'         the play camera (0x00708998): none (0), with no view (1), or with a view whose eye is v high (2)
  'sfroom n a b c'     'smap1's object with a stage whose room is n: ffff for none, or 3e or 3f with +0x4A a, +0x46 b, +0x5C
                       c; 'sfroom ffffffff': no stage
  'sfinfo r c m'       the rest of 'sinfo3's answer: the float +0x04 r, the bytes +0x08 c and +0x09 m (0 until set)
  'sfpos o x y z'      where sound object o is (its part's +0x6C)
  'sfmeet k'           Link's +0x14's +0x70: null (0), the +0x44 of the object at 0x0070B728 (1), or another (2)
  'sfput what v'       83 the system's byte; root the volume tree's first value; ramps the music's ramps' count; tramp i v
                       the i'th of those at v; eramps n c entry n's ramps' count;
                       waiting n the count of the list at +0x44; empty 1 a start that is answered 0 leaves its handle
                       empty; plain 1 the sounds are no sequences; node i n r the i'th of the tree's nodes moving, telling
                       what entry n's ramp r tells; player 1 a sound player of its own for the music (what 'sactors' gives
                       it needs the audio manager); heard 1 the 3D sounds on (+0x34's +0xA2); groups n, sounds g n the
                       counts of the groups in use and of group g's sounds; logger 1 the first machine given a state
                       logger with nothing to tell (0x00352210 returns at once); virtual 1 its state 1's handler of the
                       form a virtual member has, noted as 'vh:'
  'sfnull what [n]'    a pointer taken away (NULLS), of entry n for 'handle'
  'sfrun n'            the frame's start (0x004E9A08) n times; the state, the words and the calls after each;
                       0: as they are
  'sfcall what ...'    one part alone (CALLS); its answer, then the state, the words and the calls
  'sftree m v b p ...' a volume tree of nodes with the value v, the byte b (+0x18) and the parent p (ffffffff: none; the
                       first is the root), one 'v b p' each: 0x0057E558 of each with the mode m, then the whole stepped
                       (0x0048F288) with a move of 1.0 over 2 frames set on each, and each one's ramp
"""
import struct

import arm_original

OPS = ('sfent', 'sfgrp', 'sframp', 'sfact', 'sfown', 'sfjoin', 'sfwait', 'sfsnd', 'sfview', 'sfroom', 'sfmeet', 'sfput',
       'sfnull', 'sfrun', 'sfcall', 'sftree', 'sfinfo', 'sfpos')
FRAME = 0x004E9A08
CURRENT_VOLUME, SET_C8, SET_CC, SEQUENCE, TEMPO, SEQUENCE_END, INLINE_D8, INLINE_CC = \
    0x0056A138, 0x0040DB44, 0x0040E1A8, 0x0040C5C0, 0x00410260, 0x0040C58C, 0x001DFD74, 0x002590FC
NODE_MAKE, NODE_ADD, NODE_VALUE, NODE_STEP, RAMP_SET = 0x0010B7D8, 0x0010B7A4, 0x0057E558, 0x0048F288, 0x0010C7F8
VIEW_PTR, MAP_PTR = 0x00708998, 0x0070C8E0
AREA = arm_original.HEAP + 0x90000   # apart from the other modules' areas
VIEW, VIEW18, TREE, OTHER = AREA, AREA + 0x40, AREA + 0x400, AREA + 0x3C0
STAGE = AREA + 0x1000 - 0x15200      # only its last two rooms and what follows them are written and read
AREA_SIZE = 0x2000
ROOM = lambda n: STAGE + 0x183C + 0x50C * n
ENTRY_BYTES = (0x38, 0x70, 0x71)
CALLS = {'share': 0x00321900, 'waiting': 0x00321D9C, 'one': 0x00321A24, 'step': 0x003222C4, 'reset': 0x003221DC,
         'ready': 0x001DFE4C, 'start': 0x001DFB30, 'in': 0x001E0040, 'scale': 0x001DFFA8, 'volume': 0x001DF9E4,
         'span': 0x001DF984, 'ambient': 0x004EA174, 'aim': 0x00489A8C, 'has': 0x00588354, 'engine': 0x00257128}
GROUP_CALLS, ENTRY_CALLS = ('share', 'waiting', 'one', 'step', 'reset'), ('ready', 'start')
SLOT = 30   # the stub for 'sfput virtual' (arm_original's stub slots)
LOGGER, VIRTUAL, PLAYER = AREA + 0x800, AREA + 0x880, AREA + 0x900
OUT = AREA + 0x380   # 'ambient': the AmbientParam (0x28 bytes)


class SoundFrameOps:
    def __init__(self, commands):
        self.s, self.o = commands, commands.orig
        self.reset()

    def reset(self):   # the hooks went with the commands' own (close())
        self.ready = False
        self.volumes = {}
        self.info = (0, 0, 0)
        self.empty = self.plain = 0

    def _setup(self):
        s, o = self.s, self.o
        s._library_all()
        if self.ready:
            return
        self.ready = True
        if any(o.o.read(AREA, AREA_SIZE)):
            raise RuntimeError('startup_sound_frame: its area is in use')
        for a, h in ((CURRENT_VOLUME, self.on_current), (SET_C8, self._float('c8')), (SET_CC, self._float('cc')),
                     (SEQUENCE, self.on_sequence), (TEMPO, self._float('tm')), (SEQUENCE_END, lambda *a: None)):
            s._patch(a, h)
        s._patch(INLINE_D8, self.on_inline('d8'), ret=False)
        s._patch(INLINE_CC, self.on_inline('cc'), ret=False)
        o.uc.ctl_flush_tb()

    # --- the library's calls ---
    def _float(self, tag):   # (sound), the value in s0
        def hook(uc, pc, size, user):
            o = self.o
            o.calls.append('%s:%s,%x' % (tag, self.s.sound_id(o.reg(0)), uc.reg_read(o.A.UC_ARM_REG_S0)))
        return hook

    def on_current(self, uc, pc, size, user):
        o = self.o
        o.calls.append('cu:%s' % self.s.sound_id(o.reg(0)))
        uc.reg_write(o.A.UC_ARM_REG_S0, self.volumes.get(o.reg(0), 0))

    def on_sequence(self, uc, pc, size, user):   # (the sequence's handle, the handle): every sound is one until 'sfput plain'
        o = self.o
        o.put(o.reg(0), 0 if self.plain else o.u32(o.reg(1)))

    def on_inline(self, tag):   # vstrne s0, [r0, #0xd8], or #0xcc: written there with no call
        note = self._float(tag)
        return lambda *a: note(*a) if self.o.reg(0) else None

    def info_text(self, info):
        """The three words of a start's info that no other start fills (+0x0C to +0x14)."""
        return '.'.join('%x' % self.o.u32(info + k) for k in (0xC, 0x10, 0x14))

    # --- the objects ---
    def group(self, i):
        o = self.o
        return o.u32(o.u32(o.u32(self.s_ptr() + 0x48) + 8) + 4 * i)

    def s_ptr(self):
        return self.o.u32(0x00711F50)

    def _push(self, head, node):
        """A node at the end of a list, as the game's code links one."""
        o = self.o
        last = o.u32(head)
        o.put(node, last)
        o.put(node + 4, head)
        o.put(head, node)
        o.put(last + 4, node)
        o.put(head + 8, o.u32(head + 8) + 1)

    def _erase(self, head, node):
        o = self.o
        a, b = o.u32(node), o.u32(node + 4)
        o.put(a + 4, b)
        o.put(b, a)
        o.put(node, 0)
        o.put(node + 4, 0)
        o.put(head + 8, o.u32(head + 8) - 1)

    def ramp(self, at):
        return '.'.join('%x' % self.o.u32(at + k) for k in (4, 8, 0xC, 0x10))

    def state(self):
        o, u, s = self.o, self.o.u32, self.s_ptr()
        byte = lambda at: o.o.read(at, 1)[0]
        half = lambda at: struct.unpack('<H', o.o.read(at, 2))[0]
        m2 = u(s + 0x4C)
        out = ['%x' % byte(s + 0x83)]
        if m2:
            out.append('t' + self.ramp(m2 + 0x12C))
            nodes = u(m2 + 0x16C)
            out += [self.ramp(u(nodes + 4 * i)) for i in range(u(m2 + 0x164))]
            out.append('r' + ','.join(self.ramp(u(u(m2 + 0x180) + 4 * i)) for i in range(min(u(m2 + 0x178), 8))))
            if u(m2 + 0xBC):
                out.append('v%x' % u(u(m2 + 0xBC) + 0x3C))
        if u(s + 0x48):
            for i in range(4):
                g = self.group(i)
                out.append('g%x:' % i + ','.join('%x' % u(g + k) for k in (0x18, 0x1C, 0x20, 0x24, 0x28)) +
                           ',%x,%x,%x:' % (half(g + 0x2C), half(g + 0x2E), byte(g + 0xA8)) +
                           ','.join(self.ramp(g + 0x30 + 0x18 * k) for k in range(5)))
        if u(s + 0x34) and u(u(s + 0x34) + 0x18):
            out.append('e%x' % u(u(u(s + 0x34) + 0x18) + 0x1C))
        return ' '.join(out)

    def _after(self):
        s, o = self.s, self.o
        whole = all(o.u32(self.s_ptr() + k) for k in (0x34, 0x44, 0x48, 0x4C, 0x50))
        if whole:
            s.after()
            s.scene_after()
        return self.state()

    def _null(self, what, w):
        o, u, s = self.o, self.o.u32, self.s_ptr()
        if what == 'handle':
            return self.s.entry_at(w[0]) + 0x24
        if what == 'sound':
            return 0x00711F50
        if what == 'map':
            return MAP_PTR
        if what == 'save':
            return 0x0070B728
        if what == 'link14':
            return u(0x0070FB60) + 0x14
        if what == 'player0':
            return u(s + 0x4C) + 0xBC
        if what == 'engine':
            return u(s + 0x34) + 0x18
        if what == 'list34':
            return u(s + 0x48) + 0x34
        if what == 'data':
            return u(s + 0x24) + 0x140
        if what == 'part':   # sound object w[0]'s
            return self.s.object_at(w[0]) + 0x14
        return s + {'player': 0x24, 'part34': 0x34, 'ring': 0x40, 'list44': 0x44, 'pool48': 0x48, 'machine2': 0x4C,
                    'machine1': 0x50}[what]

    def op(self, kind, args):
        self._setup()
        o, s, u = self.o, self.s, self.o.u32
        none = ('-', [], False)
        if kind in ('sfput', 'sfnull', 'sfcall'):
            what, w = args[0], [int(a, 16) for a in args[1:]] if args[0] != 'has' else []
        else:
            what, w = '', [int(a, 16) for a in args]
        byte = lambda at, v: o.o.write(at, bytes([v & 0xFF]))
        sys_ = self.s_ptr()
        if kind == 'sfent':
            for i, v in enumerate(w[2:]):
                at = s.entry_at(w[0]) + w[1] + (4 * i)
                byte(at, v) if w[1] in ENTRY_BYTES else o.put(at, v)
            return none
        if kind == 'sfgrp':
            at = self.group(w[0]) + w[1]
            if w[1] in (0x2C, 0x2E):
                o.o.write(at, struct.pack('<H', w[2]))
            elif w[1] == 0xA8:
                byte(at, w[2])
            else:
                o.put(at, w[2])
            return none
        if kind == 'sframp':
            at = self.group(w[0]) + 0x30 + 0x18 * w[1]
            o.put(at + 4, w[2])
            o.put(at + 0x10, 0)
            return none
        if kind == 'sfact':
            o.put(s.entry_at(w[0]) + 0x114, u(sys_ + 0x40) if w[1] else 0)
            return none
        if kind == 'sfown':
            o.put(s.entry_at(w[0]) + 0x28, 0 if w[1] == 0xFFFFFFFF else s.object_at(w[1]))
            return none
        if kind == 'sfjoin':
            g, pool = self.group(w[1]), u(sys_ + 0x48)
            self._push(g + 8, s.entry_at(w[0]) + 0x10)
            if g not in s.walk(pool + 0x24):
                self._erase(pool + 0x14, g)
                self._push(pool + 0x24, g)
            return none
        if kind == 'sfwait':
            self._push(u(sys_ + 0x44), s.entry_at(w[0]) + 0x18)
            return none
        if kind == 'sfsnd':
            sound = u(u(s.entry_at(w[0]) + 0x24))
            for k, v in zip((0x30, 0x38, 0x3C, 0x40, 0x44), w[1:6]):
                o.put(sound + k, v)
            self.volumes[sound] = w[6]
            return none
        if kind == 'sfview':
            o.put(VIEW_PTR, VIEW if w[0] else 0)
            o.put(VIEW + 0x18, VIEW18 if w[0] == 2 else 0)
            o.put(VIEW18 + 0x1B4, w[1] if len(w) > 1 else 0)
            return none
        if kind == 'sfroom':
            at = u(MAP_PTR)
            o.put(at + 0x38, 0 if w[0] == 0xFFFFFFFF else STAGE)
            o.o.write(STAGE + 0x15B40, struct.pack('<H', w[0] & 0xFFFF))
            if w[0] in (0x3E, 0x3F):
                for k, v in zip((0x4A, 0x46, 0x5C), w[1:4]):
                    o.o.write(ROOM(w[0]) + k, struct.pack('<H', v))
            return none
        if kind == 'sfpos':
            for i in range(3):
                o.put(u(s.object_at(w[0]) + 0x14) + 0x6C + 4 * i, w[1 + i])
            return none
        if kind == 'sfinfo':
            self.info = tuple(w)
            return none
        if kind == 'sfmeet':
            o.put(u(u(0x0070FB60) + 0x14) + 0x70, (0, u(u(0x0070B728) + 0x44), OTHER)[w[0]])
            return none
        if kind == 'sfput':
            m2 = u(sys_ + 0x4C)
            if what == '83':
                byte(sys_ + 0x83, w[0])
            elif what == 'root':
                o.put(m2 + 0x130, w[0])
            elif what == 'ramps':
                o.put(m2 + 0x178, w[0])
            elif what == 'tramp':
                o.put(u(u(m2 + 0x180) + 4 * w[0]) + 4, w[1])
            elif what == 'eramps':
                o.put(s.entry_at(w[0]) + 0x7C, w[1])
            elif what == 'waiting':
                o.put(u(sys_ + 0x44) + 8, w[0])
            elif what == 'empty':
                self.empty = w[0]
            elif what == 'node':
                at = u(u(m2 + 0x16C) + 4 * w[0])
                o.put(at + 0xC, 0x3D800000)
                o.put(at + 0x10, 2)
                o.put(at + 0x14, u(u(u(s.entry_at(w[1]) + 0x84) + 4 * w[2]) + 0x14))
            elif what == 'plain':
                self.plain = w[0]
            elif what == 'player':
                o.put(PLAYER + 0x3C, 0x3F800000)
                o.put(m2 + 0xBC, PLAYER)
            elif what == 'heard':
                byte(u(sys_ + 0x34) + 0xA2, w[0])
            elif what == 'groups':
                o.put(u(sys_ + 0x48) + 0x2C, w[0])
            elif what == 'sounds':
                o.put(self.group(w[0]) + 0x10, w[1])
            elif what == 'logger':
                o.put(u(sys_ + 0x50) + 0x10, LOGGER)
            elif what == 'virtual':   # {the slot's offset in the vtable, twice how far the object is from the owner, and 1}
                m1 = u(sys_ + 0x50)
                stub = o.o.stub([0xE12FFF1E], slot=SLOT)
                s._patch(stub, lambda *a: o.calls.append('vh:'), ret=False)
                o.uc.ctl_flush_tb()
                o.put(VIRTUAL, VIRTUAL + 0x10)
                o.put(VIRTUAL + 0x10 + 4, stub)
                at = u(m1 + 0x1C) + 8
                o.put(at, 4)
                o.put(at + 4, (2 * (VIRTUAL - m1) + 1) & 0xFFFFFFFF)
            else:
                raise ValueError(what)
            return none
        if kind == 'sfnull':
            o.put(self._null(what, w), 0)
            return none
        if kind == 'sfrun':
            out = []
            for _ in range(w[0]):
                o.call(FRAME, [self.s_ptr()])
                out.append(self._after())
            return ' / '.join(out or [self._after()]), [], False
        if kind == 'sftree':
            return self.tree(w[0], [w[i:i + 3] for i in range(1, len(w), 3)]), [], False
        f, answer = CALLS[what], '-'
        if what in GROUP_CALLS:
            o.call(f, [self.group(w[0])])
        elif what in ENTRY_CALLS:
            answer = '%x' % (o.call(f, [s.entry_at(w[0])]) & 0xFF)
        elif what == 'in':
            o.call(f, [s.entry_at(w[0]), w[1]])
        elif what in ('scale', 'volume'):
            o.call(f, [s.entry_at(w[0])], [w[1]])
        elif what == 'span':
            o.call(f, [s.entry_at(w[0]), w[2]], [w[1]])
        elif what == 'aim':   # group w[0]'s first ramp
            o.call(f, [self.group(w[0]) + 0x30], [w[1], w[2]])
        elif what == 'engine':
            o.call(f, [u(sys_ + 0x34)])
        elif what == 'has':
            o.o.write(self.s_name(), s.name(args[1]).encode() + b'\0')
            o.o.write(AREA + 0x30, struct.pack('<II', 0x006F5988, self.s_name()))
            answer = '%x' % (o.call(f, [sys_, AREA + 0x30]) & 0xFF)
        else:   # 'ambient': the id and the sound object
            o.o.write(OUT, bytes(0x28))
            o.call(f, [self.s_ptr(), w[0], s.object_at(w[1]), OUT])
            answer = o.o.read(OUT, 0x28).hex()
        return answer + ' ' + self._after(), [], False

    @staticmethod
    def s_name():
        return AREA + 0x340

    def tree(self, mode, nodes):
        o = self.o
        at = lambda i: TREE + 0x38 * i
        o.o.write(TREE, bytes(0x38 * 16))
        for i, (v, b, p) in enumerate(nodes):
            o.call(NODE_MAKE, [at(i), b], [v])
            if p != 0xFFFFFFFF:
                o.call(NODE_ADD, [at(p), at(i)])
        out = []
        for i in range(len(nodes)):
            o.call(NODE_VALUE, [at(i), mode])
            out.append('%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0))
        for i in range(len(nodes)):
            o.call(RAMP_SET, [at(i), 2], [0x3F800000])
        for _ in range(3):
            o.call(NODE_STEP, [at(0)])
            out.append(','.join(self.ramp(at(i)) for i in range(len(nodes))))
        return ' '.join(out)
