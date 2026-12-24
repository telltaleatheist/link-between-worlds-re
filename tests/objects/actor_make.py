"""The actors made, set up, run and deleted (src/game/common/actor_queue.cpp) on the original's side of startup_run.py,
after main; tests/objects/actor_ops.cpp runs ours. The object at 0x00706E20 and its queue are those of stage_read.py's
'tactors', what else it holds is set here; the heaps are made in course_read.py's 'jheap'. No actor's own code is run: each
is a stand-in, the same on both sides (0x004C4884 stops at one with none), whose maker and slots log how they were called and then do what 'qplan' says. Numbers
are hex.

  'qnew n f s w [m]'      after 'tactors': the three lists empty; a table of n places ('none': no memory for it), the first free
                          f, all empty, the next serial s, w 1: they have started again; +0x3DBEC m
  'qheap k n [d]'         one of its parents of heaps, of n bytes from the start or (d -1) the end of 'jheap's: k p (+0x14),
                          u (+0x18), m (+0x1C), s (+0x20), a (+0x24); n 0: none
  'qrec q|s i a s t n u'  the record i of the queue's ring (q) or of the test's own (s), cleared, for the actor a ('none': no
                          profile), with the serial s, the "TYP" t, n links and the "UNQ" u
  'qlink i k v'           the link k of the queue's record i then holds v
  'qprof a kb'            the actor a's profile's +0x28
  'qmaker a|all'          the actor a's maker (every actor's) is then a stand-in's
  'qplan a e=c,c... ...'  what the stand-ins of the actor a do at each event e: m (its maker, once it is made), s (+0x14), e
                          (+0x08), c (+0x18), d (+0x1C), a (+0x20), x (+0x0C). Each c is done once, or at each call with a *
                          after it: n (m only) none is made, as when its heap has no room for it; b (m only) its heap is left as large as it was made; h its heap
                          is null; k<a> its profile is the actor a's; u, U its +0x2D6 is 1, 0; G it is gone; D<p> the one in
                          the place p is; F (c only) answers false; N (e only) +0x2D6 is not set; q<i> the test's record i is
                          queued; s<i>.<how> made at once; c<v> the queue then counts v
  'qset f s w'            the table's first free place, the next serial and whether they have started again; 'qset none': no
                          memory for it
  'qmode s'               the object at 0x0070B728: none; n one with no +0x44; o a +0x44 of another type; <v> of the type
                          0x004C5100 asks for, its +0x7C v
  'qframe n'              0x004C5100 n times
  'qspawn i how'          0x004C4AF4 on the test's record i
  'qmake i how'           0x004C4884 on it
  'qstate'                nothing: what the others answer

What each of the last answers: the log, the object's words, its three lists from both ends, the table, the queue's records
whole, and 'jheap' with the heaps in it.
"""
import struct

import arm_original
import stage_read
from life_run import PORTED_MAKERS

OPS = ('qnew', 'qheap', 'qrec', 'qlink', 'qprof', 'qmaker', 'qplan', 'qmode', 'qframe', 'qspawn', 'qmake', 'qset', 'qstate')
WORLD, QUEUE, RECORD_SIZE = stage_read.ACTORS, stage_read.QUEUE, stage_read.RECORD_SIZE
TAIL = WORLD + 0x3DB8C     # 0x64 bytes of it
AT = arm_original.HEAP + 0x346000   # the table with a word before it, then the stand-ins' code; apart from the others' areas
TABLE = AT + 4
VTABLE, OTHER_VTABLE, PART_VTABLE, CODE = AT + 0x1000, AT + 0x1040, AT + 0x1060, AT + 0x1080
LIVE, PART, SIDE = AT + 0x1400, AT + 0x1500, AT + 0x1600
LIVE_PTR = 0x0070B728
ACTOR_SIZE, NODE, SIDE_RECORDS = 0x2E4, 0x2D8, 8
MAKER_CALL = 0x004C4A70   # an actor's own maker: not ported
ANSWERED = {CODE}   # the makers a test answers with code of its own
MAKE_EXP_HEAP, CURRENT_HEAP, ADJUST = 0x0010B954, 0x0010DB90, 0x004A0C3C
NEW = stage_read.NEW
MAKE, SPAWN, FRAME, QUEUE_RECORD = 0x004C4884, 0x004C4AF4, 0x004C5100, stage_read.QUEUE_RECORD
PARENTS = {'p': 0x14, 'u': 0x18, 'm': 0x1C, 's': 0x20, 'a': 0x24}
SLOTS = {'e': 0x08, 'x': 0x0C, 's': 0x14, 'c': 0x18, 'd': 0x1C, 'a': 0x20}
# A stand-in: it asks the test what to call next until there is nothing more, then gives back r4.
#   push {r4-r6, lr}; next: nop; blx ip; cmp r5, #0; bne next; mov r0, r4; pop {r4-r6, pc}
STAND_IN = (0xE92D4070, 0xE1A00000, 0xE12FFF3C, 0xE3550000, 0x1AFFFFFB, 0xE1A00004, 0xE8BD8070)
BX_LR = 0xE12FFF1E
BUDGET = 400_000_000


class ActorOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.plans, self.log, self.events = {}, [], []   # (actor, event): what it is to do
        self.entries = {CODE + 0x20 * i: e for i, e in enumerate('m' + ''.join(SLOTS))}
        end = CODE + 0x20 * len(self.entries)
        self.nothing = end
        for a, hook in [(a, self._enter) for a in self.entries] + [(a + 4, self._next) for a in self.entries]:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, hook, None, a, a))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._own_maker, None, MAKER_CALL, MAKER_CALL))

    def _own_maker(self, uc, pc, size, user):
        maker = uc.reg_read(self.orig.A.UC_ARM_REG_R1)
        if maker not in ANSWERED and maker not in PORTED_MAKERS:
            self.orig._not_ported(uc, pc, size, user)

    def _w(self, at, *words):
        self.orig.o.write(at, struct.pack('<%dI' % len(words), *words))

    def _code(self):
        """The stand-ins' code, their vtable, and that of another type than the one asked for."""
        o = self.orig
        for a, e in self.entries.items():
            self._w(a, *STAND_IN)
            if e != 'm':
                self._w(VTABLE + SLOTS[e], a)
        self._w(self.nothing, BX_LR)
        self._w(self.nothing + 4, 0xE5911000, 0xE59F200C, 0xE1510002, 0x03A00001, 0x13A00000, BX_LR,   # as kind_ready.py's
                0x006F650C)
        self._w(self.nothing + 0x24, 0xE3A00000, BX_LR)   # mov r0, #0
        self._w(OTHER_VTABLE + 8, self.nothing + 0x24)
        self._w(PART_VTABLE + 8, self.nothing + 4)
        o.uc.ctl_flush_tb()

    # --- a stand-in's events: each a generator of the calls it makes, that ends with what it answers ---
    def _enter(self, uc, pc, size, user):
        self.events.append(self._event(self.entries[pc], self.orig.reg(0), self.orig.reg(1)))
        next(self.events[-1])

    def _next(self, uc, pc, size, user):
        A = self.orig.A
        try:
            at, *args = self.events[-1].send(self.orig.reg(0))
            more = 1
        except StopIteration as e:
            self.events.pop()
            uc.reg_write(A.UC_ARM_REG_R4, e.value)
            at, args, more = self.nothing, (), 0
        for i, v in enumerate(args):
            uc.reg_write(A.UC_ARM_REG_R0 + i, v & 0xFFFFFFFF)
        uc.reg_write(A.UC_ARM_REG_R5, more)
        uc.reg_write(A.UC_ARM_REG_R12, at)

    def _take(self, actor, event):
        """What the plan has the actor do at this event now; what is done once is taken off it."""
        plan = self.plans.get((actor, event), [])
        self.plans[(actor, event)] = [c for c in plan if c.endswith('*')]
        return [c.rstrip('*') for c in plan]

    def _start(self, heap):
        return self.orig.u32(heap + 0x1C) if heap else 0

    def _event(self, event, who, how):
        o = self.orig
        u, read = o.u32, o.o.read
        yield None
        heap = yield (CURRENT_HEAP,)
        kind = u(u(who if event == 'm' else who + 4) + 8)
        profile, number = u(WORLD + 0x3DBDC), u(WORLD + 0x3DBE0)
        what = '%s%s@%x,%x.%x' % (event, '%x' % how if event == 'a' else '', self._start(heap), u(profile + 8) + 1 if profile else 0,
                                  number)
        todo = self._take(kind, event)
        if event == 'm':
            serial, = struct.unpack('<h', read(who + 0x56, 2))
            self.log.append('%s:%x.%d.%x:%x.%x' % (what, kind, serial, struct.unpack('<H', read(who + 0x54, 2))[0],
                                                   u(WORLD + 0x3DBD4), read(WORLD + 0x3DBD8, 1)[0]))
            actor = 0 if 'n' in todo else (yield (NEW, ACTOR_SIZE))
            if actor:   # as 0x004ED00C sets what is read here
                o.o.write(actor, struct.pack('<I', VTABLE) + bytes(read(who, RECORD_SIZE)) + bytes(ACTOR_SIZE - 4 - RECORD_SIZE))
                self._w(actor + 0x2C8, heap, u(WORLD + 0x3DBD4), u(who))
                if 'b' not in todo:
                    yield (ADJUST, heap)
            answer = who = actor
            todo = [c for c in todo if actor or c[0] in 'cqs']   # none made: only what is not done to it
        else:
            self.log.append('%x%s' % (u(who + 0x2CC), what))
            answer = 0 if 'F' in todo else 1
            if event == 'e' and 'N' not in todo:
                self._byte(who + 0x2D6, 1)
        for c in todo:
            if c[0] in 'nbFN':
                continue
            if c[0] == 'h':
                o.put(who + 0x2C8, 0)
            elif c[0] == 'k':
                o.put(who + 0x2D0, u(stage_read.PROFILES + 4 * int(c[1:], 16)))
            elif c[0] in 'uU':
                self._byte(who + 0x2D6, c[0] == 'u')
            elif c[0] == 'G':
                self._byte(who + 0x2D7, 1)
            elif c[0] == 'D':
                self._byte(u(TABLE + 4 * int(c[1:], 16)) + 0x2D7, 1)
            elif c[0] == 'c':
                o.put(WORLD + 0x34, int(c[1:], 16))
            elif c[0] == 'q':
                yield (QUEUE_RECORD, WORLD, self._side(c[1:]))
            elif c[0] == 's':
                i, at_once = c[1:].split('.')
                yield (SPAWN, WORLD, self._side(i), int(at_once, 16))
            else:
                raise ValueError(c)
        return answer

    def _byte(self, at, v):
        self.orig.o.write(at, bytes([int(v)]))

    def _side(self, i):
        return SIDE + RECORD_SIZE * int(i, 16)

    # --- what is compared ---
    def _list(self, at):
        """The list's count, and its actors' numbers from the front, then from the back."""
        u = self.orig.u32
        out = ['%d' % u(at + 8)]
        for step in (4, 0):
            node, way = u(at + step), []
            while node != at and len(way) < 0x400:
                way.append('%x' % u(node - NODE + 0x2CC))
                node = u(node + step)
            out.append(','.join(way))
        assert u(at + 0xC) == NODE
        return ':'.join(out)

    def _state(self, answer):
        o = self.orig
        u, read = o.u32, o.o.read
        log, self.log = self.log, []
        out = [answer, ' '.join(log)]
        if u(stage_read.ACTORS_PTR):
            out += [self._list(WORLD + a) for a in (0x3DB8C, 0x3DB9C, 0x3DBAC)]
            table = u(WORLD + 0x3DBC0)
            profile = u(WORLD + 0x3DBDC)
            out.append('%x,%x,%x,%x,%x,%x,%x.%x' % (
                u(WORLD + 0x3DBC4), (u(WORLD + 0x3DBC8) - table) // 4 if table else 0, u(WORLD + 0x3DBCC), read(WORLD + 0x3DBD0, 1)[0],
                u(WORLD + 0x3DBD4), read(WORLD + 0x3DBD8, 1)[0], u(profile + 8) + 1 if profile else 0, u(WORLD + 0x3DBE0)))
            places = max(u(WORLD + 0x3DBBC), 1)   # of none, the first is written all the same
            for i in range(places if table else 0):
                a = u(table + 4 * i)
                if a:
                    out.append('%x=%x:%x.%d%d:%x' % (i, u(a + 0x2CC), u(u(a + 0x2D0) + 8), *read(a + 0x2D6, 2), self._start(u(a + 0x2C8))))
            assert not table or (u(table - 4), u(table + 4 * places)) == (0, 0)   # nothing written beside it
            pieces = []
            o.stage.queue(pieces)
            o.bl = o.course._whole(pieces)
        return ';'.join(out), [o.course.heap] if o.course.heap else [], False

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        self.events = []
        x = lambda i: int(w[i], 16)
        profile = lambda a: o.u32(stage_read.PROFILES + 4 * int(a, 16))
        in_heap = lambda f, *args: o.course._in_heap(lambda: o.call(f, list(args), budget=BUDGET))

        if kind == 'qframe':
            for _ in range(x(0)):
                in_heap(FRAME, o.u32(stage_read.ACTORS_PTR))
            return self._state('-')
        if kind in ('qspawn', 'qmake'):
            got = in_heap(SPAWN if kind == 'qspawn' else MAKE, o.u32(stage_read.ACTORS_PTR), self._side(w[0]), x(1))
            return self._state('%x' % o.u32(got + 0x2CC) if got else '-')
        if kind == 'qstate':
            return self._state('-')
        if kind == 'qnew':
            self._code()
            self.plans, self.log = {}, []
            o.o.write(WORLD + 0x14, bytes(0x14))
            o.o.write(TAIL, bytes(0x64))
            o.o.write(AT, bytes(0x1000))
            o.o.write(SIDE, bytes(RECORD_SIZE * SIDE_RECORDS))
            for a in (0x3DB8C, 0x3DB9C, 0x3DBAC):
                self._w(WORLD + a, WORLD + a, WORLD + a, 0, NODE)
            places, table = (0, 0) if w[0] == 'none' else (x(0), TABLE)
            self._w(WORLD + 0x3DBBC, places, table, x(1), table, x(2), x(3))
            o.put(WORLD + 0x3DBEC, x(4) if len(w) > 4 else 0)
        elif kind == 'qheap':
            heap = 0
            if x(1):
                way = -1 if len(w) > 2 else 1
                heap = o.call(MAKE_EXP_HEAP, [x(1), o.course.name, o.course.heap, way & 0xFFFFFFFF, 0])
            o.put(WORLD + PARENTS[w[0]], heap)
            return '%x' % self._start(heap), [], False
        elif kind == 'qrec':
            at = QUEUE + RECORD_SIZE * x(1) if w[0] == 'q' else self._side(w[1])
            r = bytearray(RECORD_SIZE)
            struct.pack_into('<I', r, 0, 0 if w[2] == 'none' else profile(w[2]))
            struct.pack_into('<I', r, 0x48, x(4))
            struct.pack_into('<HHB', r, 0x54, x(6), x(3), x(5))
            o.o.write(at, r)
        elif kind == 'qlink':
            o.o.write(QUEUE + RECORD_SIZE * x(0) + 0x5A + 6 * x(1), struct.pack('<H', x(2)))
        elif kind == 'qprof':
            o.put(profile(w[0]) + 0x28, x(1))
        elif kind == 'qmaker':
            for a in range(stage_read.ACTOR_COUNT) if w[0] == 'all' else (x(0),):
                o.put(profile('%x' % a) + 4, CODE)
        elif kind == 'qset':
            if w[0] == 'none':
                self._w(WORLD + 0x3DBC0, 0)
            else:
                o.put(WORLD + 0x3DBC4, x(0))
                self._w(WORLD + 0x3DBCC, x(1), x(2))
        elif kind == 'qplan':
            for word in w[1:]:
                event, _, what = word.partition('=')
                self.plans[(x(0), event)] = what.split(',')
        elif kind == 'qmode':
            o.o.write(LIVE, bytes(0x200))
            o.put(LIVE_PTR, 0 if w[0] == 'none' else LIVE)
            if w[0] not in ('none', 'n'):
                self._code()
                o.put(LIVE + 0x44, PART)
                self._w(PART, OTHER_VTABLE if w[0] == 'o' else PART_VTABLE)
                o.o.write(PART + 0x7C, bytes([3 if w[0] == 'o' else x(0)]))
        return '-', [], False
