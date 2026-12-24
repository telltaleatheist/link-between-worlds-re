"""A link's sounds started, stepped and stopped (src/game/effect/sound_play.cpp, docs/effects.md, "The sounds that
go") on the original's side of startup_run.py, with startup_soundcmd.py's made-up sound library, entries, sound objects
and actors, over the singleton at 0x0070A500 that is there and a sounds' file it has read; sound_play_ops.h is our
side. Numbers are hexadecimal, floats their bits.

  'lk_new'                 nothing kept of a case before; the next entry's number 1
  'lk_table a'             the world's table of actors, with actor a alone in it
  'lk_owner a'             the links' owner takes its sound objects for actor a (ffffffff: none)
  'lk_place name f*12'     the matrix of that name; any other name has none
  'lk_link n l b [p x y z]'  0x004A72F4 and 0x004A6528 for the user n with l lists and the byte b, at a position or not
  'lk_play k name f h'     0x0010F9AC on the k-th link: the name ('-' for ''), the frame, the list
  'lk_move x y z'          the position the links were made at, moved
  'lk_nolink'              0x0010F9AC with no link
  'lk_named k name'        0x004A6694 on the k-th link: the sound of an effect's name
  'lk_set k a b'           the k-th link's +0x1C and +0x20, the numbers its calls are found by
  'lk_step k'              0x004A6784 on it
  'lk_end k'               0x004A7480 on it; every link forgotten
  'lk_filter v'            the pool's +0x24: a filter that refuses (v 1) or not (0), or none (ffffffff)
  'lk_serial v', 'lk_cursor v', 'lk_count v'   0x00714D08, the pool's +0x1C and +0x18
  'lk_entry i field v'     entry i's state, delay, hold, mode, whether it is taken (the first link's), its handle's
                           sound, its sound object or that object's part gone, or its call record the v-th of the first link's ('call')
  'lk_frame k l f'         the k-th link's list l moved to frame f, as the animation moves it
  'lk_fill a b'            0x00110AEC on a start with a call record (a 1) or none and a slot's record (b 1) or none
  'lk_add k', 'lk_hold k'  0x00110988 and 0x001108B0 on the k-th link with a start that has neither record
  'lk_giveback'            0x002978EC with no object
  'lk_keep', 'lk_back'     about 'lnaudio': ours' library remembered and put back, and what the next 'lk_link' logs
                           dropped

After each, the answer is every link's lists, played calls and entries and the first eight entries' words; what
startup_soundcmd.py compares follows (the sound entries, the objects and their positions, every library call, the
places asked for and the filter's asks in order)."""
import struct

import arm_original

OPS = ('lk_new', 'lk_owner', 'lk_place', 'lk_link', 'lk_play', 'lk_nolink', 'lk_step', 'lk_end', 'lk_filter', 'lk_serial',
       'lk_cursor', 'lk_count', 'lk_entry', 'lk_set', 'lk_table', 'lk_frame', 'lk_fill', 'lk_add', 'lk_hold',
       'lk_giveback', 'lk_keep', 'lk_back', 'lk_named', 'lk_move')
MAKE_ARG, MAKE, SET_UP, PLAY, STEP, LET_GO = 0x004A6848, 0x004A72F4, 0x004A6528, 0x0010F9AC, 0x004A6784, 0x004A7480
FILL, ADD, HOLD_SOUND = 0x00110AEC, 0x00110988, 0x001108B0
NAMED = 0x004A6694
TAKE, GIVE, SINGLETON, SOUND_PTR, SERIAL = 0x0029788C, 0x002978EC, 0x0070A500, 0x00711F50, 0x00714D08
# The inlined writes of a sound's +0xCC and +0xD0 (the library's setSoundCC and setSoundD0 on our side)
INLINE = {0x004A6EEC: 'cc', 0x004A6EFC: 'd0', 0x004A6F74: 'cc', 0x004A6F84: 'd0', 0x004A714C: 'cc', 0x004A715C: 'd0'}
AREA = arm_original.HEAP + 0x97000   # after startup_placed_sound's
ARG, OWNER, VTABLE, FILTER, FILTER_VT = AREA, AREA + 0x40, AREA + 0x80, AREA + 0xA0, AREA + 0xB0
STUBS, POSITION, TABLE, TEXTS, PLACES, SIZE = AREA + 0xD0, AREA + 0x100, AREA + 0x120, AREA + 0x200, AREA + 0x600, 0x1000
RANDOM, WORLD_PTR = 0x0079D770, 0x00706E20
START, CALL_RECORD, SLOT_RECORD, ANSWERED = AREA + 0x130, AREA + 0x150, AREA + 0x1A0, AREA + 0x1E0
BX_LR = 0xE12FFF1E
M = 0xFFFFFFFF


def words(*v):
    return struct.pack('<%dI' % len(v), *(x & M for x in v))


class SoundPlayOps:
    def __init__(self, orig):
        self.o, self.s = orig, None
        self.hooked = False
        self.links, self.places, self.names, self.refusing = [], {}, {}, False

    def _hook(self):
        from unicorn import UC_HOOK_CODE
        o = self.o
        if self.hooked:
            return
        self.hooked = True
        o.o.write(AREA, bytes(SIZE))
        for i in range(4):
            o.put(STUBS + 4 * i, BX_LR)
        o.o.write(VTABLE, words(TAKE, GIVE, STUBS))
        o.o.write(FILTER_VT, words(STUBS + 4, STUBS + 8, STUBS + 12))
        o.put(FILTER, FILTER_VT)
        for at, f in ((STUBS, self._place), (STUBS + 4, self._filter), (STUBS + 8, self._filter), (STUBS + 12, self._filter)):
            o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, f, None, at, at))
        for at in INLINE:
            o.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._inline, None, at, at))
        o.uc.ctl_flush_tb()

    def _place(self, uc, pc, size, user):
        o = self.o
        name = o.cstr(o.reg(1))
        o.calls.append('pl?' + name)
        uc.reg_write(o.A.UC_ARM_REG_R0, self.places.get(name, 0))

    def _pool(self):
        o = self.o
        return o.u32(o.u32(SINGLETON) + 0x30)

    def _index(self, entry):
        o = self.o
        return (entry - o.u32(self._pool() + 0x14)) // 0x48 if entry else M

    def _filter(self, uc, pc, size, user):
        o = self.o
        what = {STUBS + 4: 'fr', STUBS + 8: 'fs', STUBS + 12: 'ft'}[pc]
        at = o.reg(1)
        o.calls.append('%s:%s,%x' % (what, 'h' if o.u32(at + 8) else '-', self._index(o.u32(at + 0xC))))
        if what == 'fr':
            uc.reg_write(o.A.UC_ARM_REG_R0, int(self.refusing))

    def _inline(self, uc, pc, size, user):
        o = self.o
        sound = o.reg(0)
        if sound:
            o.calls.append('%s:%s,%x' % (INLINE[pc], self.s.sound_id(sound), uc.reg_read(o.A.UC_ARM_REG_S0)))

    def _text(self, name):
        o = self.o
        if name not in self.names:
            self.names[name] = TEXTS + 0x20 * len(self.names)
        o.o.write(self.names[name], name.encode() + b'\0')
        return self.names[name]

    def _in_heap(self, call):
        return self.o.course._in_heap(call)

    def _shown(self):
        o, s, u = self.o, self.s, self.o.u32
        out = ''
        files = []
        for k, link in enumerate(self.links):
            file = u(u(link + 0xC) + 0xC)
            header = u(file)
            slots, calls, slot_calls = u(file + 0xC), u(file + 0x10), u(file + 0x14)
            files.append((calls, slot_calls))
            out += ' L%x=' % k
            for i in range(u(link + 0x28)):
                at = u(link + 0x24) + 0xC * i
                out += '%x,%x,%x;' % ((u(at) - slots) // 0xC if u(at) else M, u(at + 4), u(at + 8))
            out += ' p=' + ''.join('%x' % b for b in o.o.read(u(link + 0x34), u(header + 0x18))) if u(header + 0x18) else ' p='
            out += ' g='
            node = u(link + 0x40)
            while node != link + 0x3C:
                out += '%x.' % self._index(node - u(link + 0x48))
                node = u(node + 4)
            out += ' n=%x' % u(link + 0x44)
        for i in range(8):
            e = u(self._pool() + 0x14) + 0x48 * i
            link, serial = u(e + 0x1C), u(e + 0x3C)
            if not link and not serial:
                continue
            a, b = '-', '-'
            for calls, slot_calls in files:
                for at, start, unit, which in ((u(e + 0xC), calls, 0x44, 'a'), (u(e + 0x10), slot_calls, 0x3C, 'b')):
                    if at and start <= at < start + 64 * unit and (at - start) % unit == 0:
                        if which == 'a':
                            a = '%x' % ((at - start) // unit)
                        else:
                            b = '%x' % ((at - start) // unit)
            out += ' e%x=%s,%x,%x,%x,%s,%s' % (i, '%x' % (self.links.index(link) if link in self.links else len(self.links))
                                                if link else '-', o.u8(e + 0x24), o.u8(e + 0x18), u(e + 0x14), a, b)
            if serial:
                out += ',' + ','.join('%x' % u(e + off) for off in (0x28, 0x2C, 0x30, 0x34, 0x38, 0x3C))
            out += ',%s,%s' % (s.slot_text(s.slots(u(u(SOUND_PTR) + 0x38)), u(e + 0x20)), s.sound_id(u(e + 0x44)))
        return out + ' c=%x s=%x' % (u(self._pool() + 0x1C), u(SERIAL))

    def op(self, kind, rest):
        o, u = self.o, self.o.u32
        s = self.s = o.scmd
        w = rest.split()
        x = lambda i: int(w[i], 16)
        s._library_all()
        self._hook()
        if kind == 'lk_new':
            self.links, self.places, self.refusing, self.quiet = [], {}, False, False
            o.put(SERIAL, 1)
            o.o.write(RANDOM, words(1, 2, 3, 4))
            o.put(OWNER, VTABLE)
            o.put(OWNER + 0x18, 0)
            return '-', [], False
        if kind == 'lk_table':
            from startup_soundcmd import ACTORS, ACTOR_SIZE
            o.put(TABLE, ACTORS + ACTOR_SIZE * x(0))
            o.put(u(WORLD_PTR) + 0x3DBC0, TABLE)
            return '-', [], False
        if kind == 'lk_owner':
            from startup_soundcmd import ACTORS, ACTOR_SIZE
            o.put(OWNER + 0x18, 0 if x(0) == M else ACTORS + ACTOR_SIZE * x(0))
            return '-', [], False
        if kind == 'lk_place':
            at = PLACES + 0x40 * len(self.places)
            self.places[w[0]] = at
            o.o.write(at, words(*[x(i) for i in range(1, 13)]))
            return '-', [], False
        if kind == 'lk_move':
            o.o.write(POSITION, words(x(0), x(1), x(2)))
            return '-', [], False
        if kind == 'lk_link':
            before = len(o.calls)
            o.call(MAKE_ARG, [ARG, self._text(w[0]), OWNER])
            o.put(ARG + 0x10, x(1))
            o.o.write(ARG + 0x14, bytes([x(2)]))
            if x(3):
                o.o.write(POSITION, words(x(4), x(5), x(6)))
                o.put(ARG + 0xC, POSITION)
            link = self._in_heap(lambda: o.call(MAKE, [self._pool(), ARG, o.course.heap], budget=50_000_000))
            self._in_heap(lambda: o.call(SET_UP, [link, o.course.heap], budget=50_000_000))
            self.links.append(link)
            if self.quiet:   # the lookups made while the link was are the links' own test's to compare
                del o.calls[before:]
                self.quiet = False
                o.links.archive = None   # and the step's lookups are the made-up sound world's own again
        elif kind == 'lk_play':
            o.call(PLAY, [self.links[x(0)], self._text('' if w[1] == '-' else w[1]), x(2), x(3)], budget=50_000_000)
        elif kind == 'lk_set':
            o.put(self.links[x(0)] + 0x1C, x(1))
            o.put(self.links[x(0)] + 0x20, x(2))
        elif kind == 'lk_frame':
            o.put(u(self.links[x(0)] + 0x24) + 0xC * x(1) + 4, x(2))
        elif kind == 'lk_fill':
            o.o.write(CALL_RECORD, words(*[0] * 17))
            o.o.write(SLOT_RECORD, words(*[0] * 15))
            o.put(CALL_RECORD + 0x1C, 0x111)
            o.put(SLOT_RECORD + 8, 0x222)
            o.o.write(START, words(0, CALL_RECORD if x(0) else 0, SLOT_RECORD if x(1) else 0, 0x333, 0x44))
            o.call(FILL, [START])
            return '%x,%x' % (u(START + 0xC), o.u8(START + 0x10)), [], False
        elif kind in ('lk_add', 'lk_hold'):
            o.o.write(START, words(0, 0, 0, M, 0))
            o.call(ADD if kind == 'lk_add' else HOLD_SOUND, [ANSWERED, self.links[x(0)], START])
        elif kind == 'lk_keep':
            pass
        elif kind == 'lk_back':
            self.quiet = True
        elif kind == 'lk_giveback':
            o.call(GIVE, [OWNER, 0])
        elif kind == 'lk_named':
            o.call(NAMED, [ANSWERED, self.links[x(0)], self._text(w[1])], budget=50_000_000)
        elif kind == 'lk_nolink':
            o.call(PLAY, [0, self._text('Wait'), 0, 0])
        elif kind == 'lk_step':
            o.call(STEP, [self.links[x(0)]], budget=50_000_000)
        elif kind == 'lk_end':
            o.call(LET_GO, [self.links[x(0)]], budget=50_000_000)
            self.links = []
        elif kind == 'lk_filter':
            self.refusing = x(0) == 1
            o.put(self._pool() + 0x24, 0 if x(0) == M else FILTER)
        elif kind == 'lk_serial':
            o.put(SERIAL, x(0))
        elif kind == 'lk_cursor':
            o.put(self._pool() + 0x1C, x(0))
        elif kind == 'lk_count':
            o.put(self._pool() + 0x18, x(0))
        else:
            e = u(self._pool() + 0x14) + 0x48 * x(0)
            field, v = w[1], x(2)
            if field == 'state':
                o.o.write(e + 0x24, bytes([v]))
            elif field == 'delay':
                o.put(e + 0x34, v)
            elif field == 'hold':
                o.put(e + 0x38, v)
            elif field == 'mode':
                o.o.write(e + 0x18, bytes([v]))
            elif field == 'part':
                o.put(u(e + 0x20) + 0x14, 0)
            elif field == 'object':
                o.put(e + 0x20, 0)
            elif field == 'call':
                file = u(u(self.links[0] + 0xC) + 0xC)
                o.put(e + 0xC, u(file + 0x10) + 0x44 * v)
            elif field == 'taken':
                o.put(e + 0x1C, self.links[0] if v else 0)
            else:
                o.put(e + 0x44, 0)
        answer = self._shown()
        s.after()
        return answer, [], False
