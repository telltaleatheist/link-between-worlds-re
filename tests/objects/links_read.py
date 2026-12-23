"""The links to effects and sounds (src/game/effect/effect_links.cpp) on the original's side of startup_run.py, after main;
tests/objects/links_ops.cpp runs ours. Everything is made in course_read.py's 'jheap', its free bytes cleared, over the singleton
at 0x0070A500 that is there ('r70a', or a scene's own). After each operation all there is of the links is compared: the
singleton's words, its pools', their files' places, the CommonEffects, each test's ActorEffects, every user with its part of the
file as the original has written over it, and every link. Numbers are hex, floats their bits.

  'lnread [x]'      0x004C8C3C; x what is not there: 'none' the singleton, 'pool1', 'pool2' a pool, 'room1', 'room2' its files'
  'lnwhole'         nothing done; for a scene's own
  'lnsys k'         the first pool has no effect system (0); or the one 'esys' made (1), that one with no records of its second
                    resource's sets (2), or with no resources at all by its number of them (3)
  'lnlist m|o|l|g [n]'   the names of the ground's materials, the options, the lights or the groups are not there, or are n of them
  'lnput e|s f'     the file of the bytes f, in that heap, kept with the effects' or the sounds' (0x004A2658, 0x004A6CD4): its place
  'lnfiles e|s n'   that one's number of places said to be n
  'lnset2 n i'      0x005648EC: the set n in the system's resource i
  'lnlink n h'      0x004A3968 for the user n, in that heap by itself (1) or as the current one (0): the link
  'lnagain k'       the k-th's link forgotten, as it still is in the list
  'lncount'         the first pool has counters, so what would be written in its log stops
  'lnworld k|none'  the world there is, its room of the kind k
  'lnplaces [n i]*' the places the test's things have: the name n (- none) is the i-th
  'lnanswer'        from here on what is not ported is answered, and what was asked is in the answer
  'lnmake k'        0x003529C0: an ActorEffects, the k-th
  'lngive k s'      its sounds' link there, both its words 5. 'lngive k c n i f': clips, n of them, the first the place i's name, at
                    the frame f. 'lngive k t n c name*': states, the n-th now, of c
  'lnset k b v'     its byte b
  'lnstart k n s [w v]*'   0x003525AC for the user n ('#i': the i-th of the first file), with sounds or not; w one of m, p, s (the
                    matrix, position, scale: the place v), 18 or 1c (that word)
  'lnplay k n f h'  0x0010DBBC
  'lnfind e|s n'    0x005810A4 or 0x00581850: the file's place and the user's in it
  'lnback'          0x003529A0's nine words for a name and a thing
"""
import struct

import arm_original

OPS = ('lnread', 'lnwhole', 'lnsys', 'lnlist', 'lncount', 'lnworld', 'lnplaces', 'lnanswer', 'lnmake', 'lngive', 'lnset', 'lnstart', 'lnplay', 'lnfind',
       'lnback', 'lnput', 'lnfiles', 'lnset2', 'lnlink', 'lnagain')
AT = arm_original.HEAP + 0x3E0000   # apart from the other modules' areas
THING, VTABLE, CODE, FREE, ARG, PLACES, STRING, WORLD, SOUND, CLIPS, STATES = (
    AT + a for a in (0, 0x40, 0x100, 0x200, 0x300, 0x400, 0x800, 0x900, 0xA00, 0x1000, 0x2000))
TEXTS, TEXT_SIZE = AT + 0x3000, 0x20   # each name's own
EACH = 0x100   # of SOUND, and 0x200 of CLIPS and STATES, a thing's own
SINGLETON, WORLD_PTR, NONE = 0x0070A500, 0x00709DF8, 0x007161D8
READ, ARGUMENT, START, PLAY, MAKE, NEW = 0x004C8C3C, 0x003529A0, 0x003525AC, 0x0010DBBC, 0x003529C0, 0x0010BAB4
FIND_EFFECTS, FIND_SOUNDS = 0x005810A4, 0x00581850
KEEP_EFFECTS, KEEP_SOUNDS, SET_NUMBER, LINK = 0x004A2658, 0x004A6CD4, 0x005648EC, 0x004A3968
SAFE_STRING = 0x006F5988
SOUNDS_HALF, PAST_IT = 0x00352600, 0x00352690
OPEN, PLAY_EFFECTS, PLAY_SOUNDS, CLIP_NAME = 0x004A19EC, 0x0010F958, 0x0010F9AC, 0x005229E8
LOGS = (0x0011130C, 0x004A3954)   # nothing without counters
STOPS = (0x004A6848, OPEN, PLAY_EFFECTS, PLAY_SOUNDS, CLIP_NAME)
LISTS = {'m': 0x18, 'o': 0x1C, 'l': 0x20, 'g': 0x14}
BUDGET = 400_000_000


def words(*v):
    return struct.pack('<%dI' % len(v), *(a & 0xFFFFFFFF for a in v))


class LinksOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.things, self.log, self.places, self.names, self.commons, self.answering = {}, [], {}, {}, [], False
        for at in STOPS + LOGS + (CODE, SOUNDS_HALF):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._reached, None, at, at))

    def _reached(self, uc, pc, size, user):
        o = self.orig
        if pc == CODE:
            name = o.cstr(o.reg(1))
            self.log.append('?' + name)
            uc.reg_write(o.A.UC_ARM_REG_R0, PLACES + 0x40 * self.places[name] if name in self.places else 0)
            return
        if pc in LOGS:
            if o.u32(o.reg(0) + 0x24):
                if pc == 0x004A3954:
                    pc = 0x004A3C5C
                o._not_ported(uc, pc, size, user)
            return
        if not self.answering:
            return o._not_ported(uc, pc, size, user) if pc != SOUNDS_HALF else None
        r = [o.reg(i) for i in range(4)]
        if pc == SOUNDS_HALF:
            self.log.append('sounds')
            uc.reg_write(o.A.UC_ARM_REG_PC, PAST_IT)
            return
        if pc in (PLAY_EFFECTS, PLAY_SOUNDS):
            self.log.append('%x,%x,%s,%x,%x' % (pc, r[0], o.cstr(r[1]), r[2], r[3]))
        elif pc == OPEN:
            self.log.append('%x,%x,%x' % (pc, r[0], r[1]))
        else:   # a clip is its own name here
            self.log.append('%x' % pc)
            uc.reg_write(o.A.UC_ARM_REG_R0, r[1])
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def _user(self, at):
        u, read = self.orig.u32, self.orig.o.read
        pieces = [(at, bytes(read(at, 0x34)))]
        file = u(at + 0xC)
        if file:
            pieces.append((file, bytes(read(file, 0x28))))
            if u(file) != NONE:
                pieces.append((u(file), bytes(read(u(file), u(u(file) + 0x14)))))
        calls, values = (u(u(file) + 4), u(u(file) + 8)) if file else (0, 0)
        node = u(at + 0x14)
        while node != at + 0x10:
            pieces.append((node, bytes(read(node, 0x5C))))
            for off, size in ((0x38, 0xC * u(node + 0x3C)), (0x54, 8 * calls), (0x58, 0x10 * values)):
                if u(node + off) and size:
                    pieces.append((u(node + off), bytes(read(u(node + off), size))))
            node = u(node + 4)
        return pieces

    def _pieces(self):
        u, read = self.orig.u32, self.orig.o.read
        s = u(SINGLETON)
        if not s:
            return []
        pieces = [(s + 0x10, bytes(read(s + 0x10, 0x38)))]
        first, second = u(s + 0x10), u(s + 0x30)
        for pool, size, files in ((first, 0x40, 0x2C), (second, 0x28, 0x20)):
            if pool:
                pieces.append((pool, bytes(read(pool, size))))
                if u(pool + files):
                    pieces.append((u(u(pool + files) + 8), bytes(read(u(u(pool + files) + 8), 0x40))))
        if not u(s + 0x2C):   # let go of, with the world
            self.commons = []
        elif u(s + 0x2C) not in self.commons:   # each one there has been
            self.commons.append(u(s + 0x2C))
        for at in self.commons:
            pieces.append((at, bytes(read(at, 0x5C))))
        for k, at in sorted(self.things.items()):
            pieces += [(at, bytes(read(at, 0x40))), (SOUND + EACH * k + 0x1C, bytes(read(SOUND + EACH * k + 0x1C, 8))),
                       (CLIPS + 0x200 * k + 0xA4, bytes(read(CLIPS + 0x200 * k + 0xA4, 4))),
                       (STATES + 0x200 * k + 0x10, bytes(read(STATES + 0x200 * k + 0x10, 4)))]
        node = u(first + 8) if first else 0
        while node and node != first + 4:
            pieces += self._user(node)
            node = u(node + 4)
        return pieces

    def _shown(self, answer='-'):
        o = self.orig
        o.bl = o.course._whole(dict(self._pieces()).items())
        log, self.log = self.log, []
        return '%s;%s' % (answer, ' '.join(log)), [o.course.heap], False

    def _text(self, name):
        """The name's address: a user's own in the first file for '#i'."""
        o = self.orig
        if name.startswith('#'):
            file = o.u32(o.u32(o.u32(o.u32(SINGLETON) + 0x10) + 0x2C) + 8)
            file = o.u32(file)
            return file + o.u32(file + 0xC) + o.u32(file + 0x14 + 8 * int(name[1:], 16))
        at = self.names.setdefault(name, TEXTS + TEXT_SIZE * len(self.names))
        o.o.write(at, name.encode() + b'\0')
        return at

    def _arg(self, name):
        o = self.orig
        o.o.write(ARG, b'\x77' * 0x24)
        o.o.write(THING, words(VTABLE))
        o.o.write(VTABLE, words(CODE))
        o.put(CODE, 0xE12FFF1E)
        o.call(ARGUMENT, [ARG, name, THING])

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        in_heap = lambda at, *args: o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        nothing = ('-', [], False)
        self.log = []
        s = u(SINGLETON)
        first = u(s + 0x10) if s else 0
        if kind == 'lnread':
            how = w[0] if w else ''
            if how in ('pool1', 'pool2'):
                put(s + (0x10 if how == 'pool1' else 0x30), 0)
            elif how in ('room1', 'room2'):
                put(first + 0x2C if how == 'room1' else u(s + 0x30) + 0x20, 0)
            in_heap(READ, 0 if how == 'none' else s)
            return self._shown()
        if kind == 'lnwhole':
            return self._shown()[0], [], False
        if kind == 'lnsys':
            put(first + 0x20, o.effect.system if x(0) else 0)
            if x(0) == 2:
                put(u(u(o.effect.system + 0xC) + 4) + 0x18, 0)
            if x(0) == 3:
                put(o.effect.system + 0x10, -8)
            return nothing
        if kind == 'lnlist':
            if len(w) > 1:
                put(u(s + LISTS[w[0]]) + 4, x(1))
                return nothing
            put(s + LISTS[w[0]], 0)
            if w[0] == 'g':
                put(first + 0x28, 0)
            return nothing
        if kind == 'lncount':
            put(first + 0x24, AT + 0x700)
            return nothing
        if kind == 'lnworld':
            write(WORLD, bytes(0x80))
            put(WORLD_PTR, 0 if w[0] == 'none' else WORLD)
            if w[0] != 'none':
                write(WORLD + 0x18, bytes([x(0)]))
            return nothing
        if kind == 'lnplaces':
            self.places = {w[i]: x(i + 1) for i in range(0, len(w), 2)}
            return nothing
        if kind == 'lnanswer':
            self.answering = True
            return nothing
        if kind == 'lnback':
            self._arg(self._text('Name'))
            return bytes(o.o.read(ARG, 0x24)).hex(), [], False
        files = (u(first + 0x2C) if w[0] == 'e' else u(u(s + 0x30) + 0x20)) if kind in ('lnfind', 'lnput', 'lnfiles') else 0
        if kind == 'lnput':
            data = bytes.fromhex(w[1])
            at = in_heap(NEW, len(data))
            write(at, data)
            return self._shown('%x' % o.call(KEEP_EFFECTS if w[0] == 'e' else KEEP_SOUNDS, [files, at]))
        if kind == 'lnfiles':
            put(files + 4, x(1))
            return nothing
        if kind == 'lnset2':
            return '%x' % o.call(SET_NUMBER, [o.effect.system, self._text(' '.join(w[:-1])), x(-1)], budget=BUDGET), [], False
        if kind == 'lnlink':
            self._arg(self._text(w[0]))
            return self._shown('%x' % in_heap(LINK, first, ARG, o.course.heap if x(1) else 0))
        if kind == 'lnfind':
            at = o.call(FIND_EFFECTS if w[0] == 'e' else FIND_SOUNDS, [files, self._text(w[1])], budget=BUDGET)
            return '%x' % at, [], False
        k = x(0)
        if kind == 'lnmake':
            at = in_heap(NEW, 0x40)
            in_heap(MAKE, at)
            self.things[k] = at
            for area, size in ((SOUND + EACH * k, EACH), (CLIPS + 0x200 * k, 0x200), (STATES + 0x200 * k, 0x200)):
                write(area, bytes(size))
            return self._shown('%x' % at)
        at = self.things[k]
        if kind == 'lngive':
            if w[1] == 's':
                put(at + 0x24, SOUND + EACH * k)
                write(SOUND + EACH * k + 0x1C, words(5, 5))
            elif w[1] == 'c':
                c = CLIPS + 0x200 * k
                put(at + 0x2C, c)
                write(c + 0xC, words(x(2), 0, c + 0x100))
                write(c + 0x100, words(c + 0x120, 0, x(4)))
                write(c + 0x120, w[3].encode() + b'\0')
            else:
                t = STATES + 0x200 * k
                put(at + 0x30, t)
                write(t + 4, bytes([x(2)]))
                write(t + 8, words(x(3), t + 0x40))
                for i, name in enumerate(w[4:]):
                    text = t + 0x40 + 0x24 * i
                    write(text, words(SAFE_STRING, text + 0xC) + words(0x18) + name.encode() + b'\0')
            return self._shown()
        if kind == 'lnagain':
            put(at + 0x20, 0)
            return nothing
        if kind == 'lnset':
            write(at + x(1), bytes([x(2)]))
            return nothing
        if kind == 'lnplay':
            write(STRING, words(SAFE_STRING, STRING + 0x10, 0, 0) + (b'' if w[1] == '-' else w[1].encode()) + b'\0')
            o.call(PLAY, [at, STRING, x(3)], [x(2)])
            return self._shown()
        self._arg(self._text(w[1]))   # 'lnstart'
        for i in range(3, len(w), 2):
            if w[i] in 'mps':
                put(ARG + {'m': 8, 'p': 0xC, 's': 0x10}[w[i]], PLACES + 0x40 * x(i + 1))
            else:
                put(ARG + int(w[i], 16), x(i + 1))
        in_heap(START, at, ARG, x(2))
        return self._shown()
