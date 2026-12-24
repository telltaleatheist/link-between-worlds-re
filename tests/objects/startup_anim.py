"""A model's animations played (docs/animations.md, "How the game plays one"), after startup_resload.py's 'minst': anim_ops.h
is our side. Every value is a hexadecimal word, a float its bits.

  'yanew p i...'     an animator (0x0016A2FC) with room for p plays, its table the last file's animations i... ('n'
                     none), set up for the last instance (0x0016A02C); the matrices of its model's joints numbered
  'yaask c f k (n from rate last share loop)...'   what its next step is to start: how many, the fade's frames and whether
                     what plays goes on meanwhile, then each play asked for
  'yaplay ...'       the same through 0x001696F8 at once
  'yastep [n]'       n steps (0x00169A80)
  'yawrite v'        the animations written into the model (0x00168E9C), v its last argument
  'yap l i off v'    a field of play i of the list l (0 those playing, 1 those fading out)
  'yaa off v'        the animator's +0x00, +0x88, +0x8C, +0xA4 (v 1: effects whose names are noted with the animator), or its slots (+0x94) or table (+0x08) taken away
  'yai off n'        the instance's model (+0x50), its mesh n (+0x5C) or all past the first n (5d), its meshes 0 and n (5e) in each other's places, or its states (+0x20) or skeleton (+0x24) taken away, the skeleton with no joints (n 1), or its weights (+0x34)
                     made n floats of 0
  'yaw i v...'       its joints' weights from the i-th float on
  'yapose j off v...'  words of joint j's pose
  'yatarget s t v'   slot s's target of track t
  'yaword a b'       the pointer at the last file's byte a made the one at its byte b
  'yabytes a hex'    the file's bytes from a on
  'yafind k i name [x]'   its table's place i: the last file's animation of that name, a material's (k 1, 0x00169608) or a skeletal one
                     (k 0, 0x00169688); x 'r' in no file, 'a' with no animator
  'yaname i'         0x005229E8
  'yadoor n [x]'     0x001E4090: a door's animation n; x 'a' without its animator, 'i' without its model
  'yatrack n t f..'  0x00568068: track t of the last file's animation n at each frame in turn, over a pose of numbers of its own
  'yabind i'         0x00133870, the targets of the animation 0x7777 before
  'yaagain ...' 'yawant ...'   'yaask's request through 0x0016898C and 0x001692F8
  'yareq n f k'      0x002C11E8's request
  'yaout name'       0x00584D1C
  'yasetup s j'      0x0016A02C again, with s slots and room for j joints left out
  'yajoint name' 'yamesh name'   0x00564A78 and 0x00584C14 on the instance
  'yarest [x]'       0x003B59C8 on the two; x 'i' with no instance, 'a' with no animator
  'yastates h w [f]'  0x00522E7C on the instance's model: from the current heap, or with h or w 1 the states, or their work arrays, from the task's;
                     f the first material's flags in the file
  'yaarg'            0x002C2C9C with the instance's model
                     A name is itself, '-' for none, or one of the file's own: '@n' animation n's, '#k' joint k's, '%k' mesh k's
  'yaslot k r f u p...'  a slot of this module's own: its key (its place in the file, 0 none), rounds, from, until and four parts
  'yacurve a f...'   the curve at the file's byte a read at each frame in turn (0x005670D8) with that slot: each value and
                     the slot after it

'yanew', 'yastep' and 'yawrite' answer with the animator, its plays and slots and (not 'yastep') the
model: its joints, weights, bits and materials' states. A write anywhere else fails."""
import struct

import arm_original

OPS = ('yabytes', 'yaslot', 'yacurve', 'yatrack', 'yadoor', 'yanew', 'yaask', 'yaplay', 'yastep', 'yawrite', 'yap', 'yaa', 'yai', 'yaw', 'yapose', 'yatarget', 'yaword',
       'yaname', 'yafind', 'yabind', 'yaagain', 'yawant', 'yareq', 'yaout', 'yasetup', 'yajoint', 'yamesh', 'yarest', 'yaarg', 'yastates')
STEP, WRITE, PLAY = 0x00169A80, 0x00168E9C, 0x001696F8
MAKE, SET, SET_UP, NEW, SET_HEAP = 0x0016A2FC, 0x0016A2A4, 0x0016A02C, 0x0010BAB4, 0x0010983C
READ, TRACK = 0x005670D8, 0x00568068
FIND, BIND, AGAIN, WANT, REQUEST, OUT, JOINT, MESH, REST, ARG, STATES = (
    (0x00169688, 0x00169608), 0x00133870, 0x0016898C, 0x001692F8, 0x002C11E8, 0x00584D1C, 0x00564A78, 0x00584C14, 0x003B59C8, 0x002C2C9C, 0x00522E7C)
SAFE_STRING = 0x006F5988
BUDGET = 40_000_000
AT, SIZE = 0x2F000000, 0x2000   # this module's own memory: the request 'yaplay' hands over, and the weights 'yai' makes
WEIGHTS = AT + 0x100
SLOT = AT + 0x80
TEXT, OUT_AT, DOOR = AT + 0x1000, AT + 0x1800, AT + 0x1900
EFFECTS, PLAY_EFFECT, NAME_OF = AT + 0x1F00, 0x0010F958, 0x005229E8


def effects(orig):
    """An ActorEffects whose link is asked for effects by name: 0x0010F958 is answered, and noted (told())."""
    orig.map(AT, SIZE)
    orig.o.write(EFFECTS + 0x20, struct.pack('<2I', EFFECTS + 0x40, 0))
    orig.o.write(EFFECTS + 0x3B, bytes([1, 1]))
    return EFFECTS


def told(orig):
    """What has been asked for since the last call."""
    anim = orig.resload.anim
    out, anim.told = ''.join('~' + t for t in anim.told), []
    return out


class AnimOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.animator = 0
        self.told = []
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._played, None, PLAY_EFFECT, PLAY_EFFECT))

    def _played(self, uc, pc, size, user):
        o = self.orig
        if o.reg(0) != EFFECTS + 0x40:
            return
        self.told.append('%s,%x,%x' % (o.cstr(o.reg(1)), o.reg(2), o.reg(3)))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _words(self, at, n):
        return ','.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n))) if n else ''

    def _model(self, inst):
        o, w, u, b = self.orig, self._words, self.orig.u32, self.orig.u8
        out, sk = '', u(inst + 0x24)
        if sk:
            out += ''.join(w(u(sk + 0xC) + 0x40 * i, 16) + '|' for i in range(u(sk + 0x10)))
            out += ''.join(w(u(sk + 0x14) + 0x30 * i, 12) + '|' for i in range(u(sk + 0x18)))
        out += '/' + w(u(inst + 0x34), u(inst + 0x38)) + '/'
        out += ''.join('%x,' % b(u(inst + 0x28) + i) for i in range((u(inst + 0x2C) + 7) // 8)) + '%x/' % b(inst + 0x30)
        states = u(inst + 0x20)
        for i in range(u(states + 4) if states else 0):
            s = u(states) + 0x154 * i
            out += '%x,%x,' % (u(s) & 0xFFFF, b(s + 2)) + w(s + 0x24, 12) + ',' + w(s + 0xE8, 18) + ',' + w(s + 0x130, 3) + ',' + w(s + 0x13C, 6) + '|'
        return out

    def animator_line(self, a):
        """The animator as area_ops.h's animator() has it."""
        o, w = self.orig, self._words
        u, b, h = o.u32, o.u8, lambda *v: ','.join('%x' % x for x in v)
        out = h(u(a + 0xC), u(a + 0x18), u(a + 0x24)) + ',' + w(a + 0x88, 2)
        for at in (a + 0xC, a + 0x18):
            for i in range(min(u(at), u(at + 4)) if not u(at) >> 31 else 0):
                p = u(at + 8) + 0x28 * i
                out += '|' + w(p, 7) + ',' + h(b(p + 0x1C)) + ',' + w(p + 0x20, 1) + ',' + h(b(p + 0x24), b(p + 0x25), b(p + 0x26))
        slots = u(a + 0x94)
        for i in range(u(a + 0x90) if slots else 0):
            s = slots + 0x14 * i
            out += '/%x' % b(s + 0x10)
            if b(s + 0x10):
                n = u(s + 4)
                out += ',%x:' % b(s + 0x11) + ''.join('%x,' % v for v in struct.unpack('<%dH' % n, o.o.read(u(s), 2 * n) if n else b''))
                out += ''.join(w(u(s + 8) + 0x20 * k, 4) + ',' for k in range(u(s + 0xC)))
        return out + told(o)

    def _line(self, inst):
        u, a = self.orig.u32, self.animator
        out, slots = self.animator_line(a) + '&', u(a + 0x94)
        for i in range(u(a + 0x90) if slots else 0):
            s = slots + 0x14 * i
            for k in range(u(s + 0xC) if self.orig.u8(s + 0x10) else 0):
                f = u(s + 8) + 0x20 * k
                if u(f) or u(f + 4):   # read since the clip started
                    out += self._words(f + 0x10, 4) + ','
        return out + '&' + (self._model(inst) if inst else '')

    def _places(self, inst):
        """What the two functions may write (place, bytes): all the answered line shows, and the stack."""
        u, a = self.orig.u32, self.animator
        out = [(arm_original.STACK_TOP - arm_original.STACK_SIZE, arm_original.STACK_SIZE), (a, 0xA8)]
        out += [(u(a + at + 8), 0x28 * u(a + at + 4)) for at in (0xC, 0x18)]
        slots = u(a + 0x94)
        for i in range(u(a + 0x90) if slots else 0):
            s = slots + 0x14 * i
            out += [(s + 0x10, 2), (u(s), 2 * u(s + 4)), (u(s + 8), 0x20 * u(s + 0xC))]
        if inst:
            sk, states = u(inst + 0x24), u(inst + 0x20)
            out += [(u(sk + 0xC), 0x40 * u(sk + 0x10)), (u(sk + 0x14), 0x30 * u(sk + 0x18))] if sk else []
            out += [(u(inst + 0x34), 4 * u(inst + 0x38)), (u(inst + 0x28), (u(inst + 0x2C) + 7) // 8), (inst + 0x30, 1)]
            for i in range(u(states + 4) if states else 0):
                s = u(states) + 0x154 * i
                out += [(s, 3), (s + 0x24, 0x30), (s + 0xE8, 0x54), (s + 0x13C, 0x18)]
        return out

    def _call(self, fn, ints, inst):
        from unicorn import UC_HOOK_MEM_WRITE
        o, places, stray = self.orig, self._places(inst), set()

        def written(uc, access, at, size, value, user):
            if not any(p <= at and at + size <= p + n for p, n in places):
                stray.add((uc.reg_read(o.A.UC_ARM_REG_PC), at))
        hook = o.uc.hook_add(UC_HOOK_MEM_WRITE, written)
        try:
            got = o.call(fn, ints, budget=BUDGET)
        finally:
            o.uc.hook_del(hook)
        if stray:
            raise AssertionError('0x%08X writes what is not compared: %s' % (
                fn, ', '.join('%x at %x' % (at, pc) for pc, at in sorted(stray)[:8])))
        return got

    def _request(self, at, x):
        write, plays = self.orig.o.write, x[3:]
        write(at, struct.pack('<III', x[0], 3, at + 0xC) + struct.pack('<%dI' % len(plays), *plays))
        write(at + 0x54, struct.pack('<IB', x[1], x[2] & 0xFF))

    def _make(self, room, table):
        o, r = self.orig, self.orig.resload
        u, inst = o.u32, r.instance
        prev = o.call(SET_HEAP, [0, r.first_heap()])   # the heap in r1
        try:
            a = o.call(MAKE, [o.call(NEW, [0xA8]), len(table), 0, room])
            for i, t in enumerate(table):
                o.call(SET, [a, i, 0 if t == 'n' else u(u(r.last + 0xDC) + 4 * int(t, 16))])
            o.call(SET_UP, [a, 0xFFFFFFFF, 0xFFFFFFFF, inst], budget=BUDGET)
        finally:
            o.call(SET_HEAP, [0, prev])
        sk = u(inst + 0x24)
        for i in range(u(sk + 0x18) if sk else 0):
            o.o.write(u(sk + 0x14) + 0x30 * i, struct.pack('<12f', *[float(16 * i + k) for k in range(12)]))
        self.animator = a

    def whole(self, a):
        """The animator as anim_ops.h's whole() has it."""
        o, u, b, w = self.orig, self.orig.u32, self.orig.u8, self._words
        out = '%x,%x:' % (u(a), u(a + 4)) + ''.join('%x,' % u(u(a + 8) + 4 * i) for i in range(u(a + 4) if u(a + 8) else 0))
        out += ':%x,%x,%x:' % (u(a + 0x98), u(a + 0x9C), u(a + 0x90))
        n = u(a + 0x98)
        out += ''.join('%x,' % v for v in struct.unpack('<%dH' % n, o.o.read(u(a + 0xA0), 2 * n) if n else b''))
        out += ':%x,%x,%x' % (u(a + 0x24), u(a + 0x78), b(a + 0x7C))
        for i in range(min(u(a + 0x24), 3)):
            p = u(a + 0x2C) + 0x18 * i
            out += '|' + w(p, 5) + ',%x' % b(p + 0x14)
        return out

    def _name(self, word):
        """A SafeString with the name `word` stands for."""
        o, u, inst = self.orig, self.orig.u32, self.orig.resload.instance
        o.map(AT, SIZE)
        if word[0] == '@':
            at = u(u(u(u(o.resload.last + 0xDC) + 4 * int(word[1:], 16))))
        elif word[0] in '#%':
            tree = u(u(u(inst + 0x50) + 8) + (0x78 if word[0] == '#' else 0x8C))
            at = u(tree + 12 * (int(word[1:], 16) + 1) + 8)
        else:
            at = TEXT + 0x10
            o.o.write(at, ('' if word == '-' else word).encode() + b'\0')
        o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, at))
        return TEXT

    def _shared(self, kind, words):
        """The functions other actors use too."""
        o, inst, a = self.orig, self.orig.resload.instance, self.animator
        u, b = o.u32, o.u8
        o.map(AT, SIZE)
        if kind == 'yafind':
            gone = words[3] if len(words) > 3 else ''
            o.call(FIND[int(words[0], 16)], [0 if gone == 'a' else a, int(words[1], 16), self._name(words[2]), 0 if gone == 'r' else o.resload.last])
            return self.whole(a)
        if kind == 'yabind':
            i = int(words[0], 16)
            clip = u(u(a + 8) + 4 * (i if i < u(a + 4) else 0))
            n = u(clip + 0xC)
            o.o.write(u(clip + 8), b'\x77\x77' * n)
            got = o.call(BIND, [a, i, inst], budget=BUDGET)
            return '%x' % got + ''.join(',%x' % v for v in struct.unpack('<%dH' % n, o.o.read(u(clip + 8), 2 * n))) + ';' + self._model(inst)
        if kind in ('yaagain', 'yawant'):
            self._request(AT, [int(w, 16) for w in words])
            if kind == 'yaagain':
                self._call(AGAIN, [a, AT], 0)
            else:
                self._call(WANT, [a, AT], 0)
            return self.whole(a) + ' ' + self.animator_line(a)
        if kind == 'yareq':
            o.call(REQUEST, [OUT_AT] + [int(w, 16) for w in words])
            p = u(OUT_AT + 8)
            return '%x,%x,' % (u(OUT_AT), u(OUT_AT + 4)) + self._words(p, 5) + ',%x,%x,%x' % (b(p + 0x14), u(OUT_AT + 0x54), b(OUT_AT + 0x58))
        if kind == 'yaout':
            o.call(OUT, [inst, a, self._name(words[0])], budget=BUDGET)
            return self.whole(a)
        if kind == 'yasetup':
            prev = o.call(SET_HEAP, [0, o.resload.first_heap()])
            try:
                o.call(SET_UP, [a, int(words[0], 16), int(words[1], 16), 0], budget=BUDGET)
            finally:
                o.call(SET_HEAP, [0, prev])
            return self.whole(a)
        if kind in ('yajoint', 'yamesh'):
            return '%x' % o.call(JOINT if kind == 'yajoint' else MESH, [inst, self._name(words[0])])
        if kind == 'yarest':
            gone = words[0] if words else ''
            o.put(OUT_AT + 4, 0 if gone == 'i' else inst), o.put(OUT_AT + 0x28, 0 if gone == 'a' else a)
            o.call(REST, [OUT_AT], budget=BUDGET)
            return self.whole(a) + ';' + self._model(inst)
        if kind == 'yastates':
            first, second = o.resload.first_heap(), o.render.heap
            if len(words) > 2:
                o.o.write(u(u(u(u(inst + 0x50) + 8) + 0x34)) + 4, struct.pack('<H', int(words[2], 16)))
            prev = o.call(SET_HEAP, [0, first])
            try:
                o.o.write(OUT_AT, bytes(12))
                o.call(STATES, [u(inst + 0x50), OUT_AT] + [second if w == '1' else 0 for w in words[:2]], budget=BUDGET)
            finally:
                o.call(SET_HEAP, [0, prev])
            return '%x,%x' % (u(OUT_AT), u(OUT_AT + 4)) + ''.join(',%x' % (u(u(OUT_AT) + 0x154 * i) & 0xFFFF) for i in range(u(OUT_AT + 4)))
        o.call(ARG, [OUT_AT, u(inst + 0x50)])
        none = not any(u(OUT_AT + off) for off in (0x14, 0x20, 0x24, 0x28, 0x2C, 0x30, 0x34)) and not b(u(OUT_AT + 4)) and not b(u(OUT_AT + 0xC))
        return '%x,%x,%x,%x,%x,%x,%x' % (u(OUT_AT + 0x10), none, u(OUT_AT + 0x18), b(OUT_AT + 0x1C), b(OUT_AT + 0x1D), b(OUT_AT + 0x38), b(OUT_AT + 0x39))

    def _read(self, curve, frame):
        A, o = self.orig.A, self.orig
        o.call(READ, [curve, SLOT], (frame,), budget=BUDGET)
        return '%x:%s;' % (o.uc.reg_read(A.UC_ARM_REG_S0), self._words(SLOT, 8))

    def op(self, kind, words):
        o = self.orig
        inst, a = o.resload.instance, self.animator
        if kind == 'yanew':
            self._make(int(words[0], 16), words[1:])
            return self._line(inst)
        if kind == 'yabytes':
            o.o.write(o.resload.bch_file[0] + int(words[0], 16), bytes.fromhex(words[1]))
            return '-'
        if kind in OPS[-12:]:
            return self._shared(kind, words)
        if kind == 'yadoor':
            o.map(AT, SIZE)
            gone = words[1] if len(words) > 1 else ''
            o.put(DOOR + 0x47C, 0 if gone == 'i' else inst)
            o.put(DOOR + 0x48C, 0 if gone == 'a' else a)
            o.call(0x001E4090, [DOOR, int(words[0], 16)], budget=BUDGET)
            return self._line(inst)
        x = [int(w, 16) for w in words]
        u, put, write = o.u32, o.put, o.o.write
        if kind == 'yaask':
            self._request(a + 0x24, x)
        elif kind == 'yaplay':
            o.map(AT, SIZE)
            self._request(AT, x)
            return '%x %s' % (o.call(PLAY, [a, AT]), self.animator_line(a))
        elif kind == 'yastep':
            for _ in range(max(x[0], 1) if x else 1):
                self._call(STEP, [a], 0)
            return self._line(0)
        elif kind == 'yawrite':
            self._call(WRITE, [a, inst, x[0]], inst)
            return self._line(inst)
        elif kind == 'yap':
            at = u(a + (0x20 if x[0] else 0x14)) + 0x28 * x[1] + x[2]
            write(at, struct.pack('<I', x[3])[:1 if x[2] >= 0x24 or x[2] == 0x1C else 4])
        elif kind == 'yaname':
            return o.cstr(o.call(NAME_OF, [a, x[0]])) or '-'
        elif kind == 'yaa':
            put(a + x[0], effects(o) if x[0] == 0xA4 and x[1] else x[1])
        elif kind == 'yai':
            if x[0] == 0x24 and x[1]:
                put(u(inst + 0x24) + 0x10, 0)
            elif x[0] == 0x34:
                o.map(AT, SIZE)
                write(WEIGHTS, bytes(4 * x[1]))
                put(inst + 0x34, WEIGHTS if x[1] else 0)
                put(inst + 0x38, x[1])
            elif x[0] == 0x5C:
                put(u(inst + 0x64) + 4 * x[1], 0)
            elif x[0] == 0x5E:
                first, other = u(inst + 0x64), u(inst + 0x64) + 4 * x[1]
                a, b = u(first), u(other)
                put(first, b), put(other, a)
            elif x[0] == 0x5D:
                put(inst + 0x5C, x[1])
            else:
                put(inst + x[0], 0)
        elif kind == 'yaw':
            write(u(inst + 0x34) + 4 * x[0], struct.pack('<%dI' % (len(x) - 1), *x[1:]))
        elif kind == 'yapose':
            write(u(u(inst + 0x24) + 0xC) + 0x40 * x[0] + x[1], struct.pack('<%dI' % (len(x) - 2), *x[2:]))
        elif kind == 'yaword':
            file = o.resload.bch_file[0]
            put(file + x[0], u(file + x[1]))
        elif kind == 'yaslot':
            o.map(AT, SIZE)
            write(SLOT, struct.pack('<8I', x[0] and o.resload.bch_file[0] + x[0], *x[1:]))
        elif kind == 'yacurve':
            return ''.join(self._read(o.resload.bch_file[0] + x[0], f) for f in x[1:])
        elif kind == 'yatrack':
            o.map(AT, SIZE)
            record, out = u(u(u(o.resload.last + 0xDC) + 4 * x[0])), ''
            for f in x[2:]:
                write(OUT_AT, struct.pack('<16I', 0xFFFFFFFF, *(0x3F800000 + i for i in range(1, 16))))
                o.call(TRACK, [record, OUT_AT, x[1]], (f,), budget=BUDGET)
                out += self._words(OUT_AT, 16) + ';'
            return out
        elif kind == 'yatarget':
            write(u(u(a + 0x94) + 0x14 * x[0]) + 2 * x[1], struct.pack('<H', x[2]))
        return '-'
