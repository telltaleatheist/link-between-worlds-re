"""The seven events Link's state machine makes (src/game/player/player_events.cpp) and the events they are made of
(src/game/common/camera_event.cpp, talk_event.cpp, src/game/message/talk.cpp), on the original's side of startup_run.py, after
main; tests/objects/link_events_ops.cpp runs ours. They are made in the heap of course_read.py's 'jheap', its free bytes cleared,
so what the original leaves unset reads 0. The camera is play_camera_read.py's. Numbers are hex, floats their bits. An event is
its place in the machine (0 to 6), or 7: the one of 'lebase'.

  'leready'                the events' object with nothing in it, the effects' holder, the message manager, the engine and the covers' list made up
  'leseven [n]'            the machine's constructor from 0x00293454 to 0x00293548, its allocation n (0 to 6) answered null: the
                           machine's seven words, every block it made with what it wrote of it, and the queues and listeners
  'lebase actor rank leaves'   0x00230740 on a block of its own
  'leput i k v ...'        its fields (FIELDS); start, over and check: whether it has the delegates +0x14, +0x18 and +0x1C (v is
                           what check answers, 2 for none)
  'lelist i n ...'         the actors n put on its list
  'lequeue q i|x m10'      the event i, or another with that +0x10, at the end of the queue q
  'leevents none|idle|i'   no events' object; none runs; the event i runs
  'lemay 0|1'              whether events may be asked for (+0x10)
  'leengine n'             the engine's byte +0x25: nothing listens while it is 2
  'lelack effects|camera|text|engine'   it is not there from now on
  'letext i open m18'      what the message manager shows: the talk of the event i, 'x' another, '-' none; and its byte +0x18
  'lestart i', 'lestep i', 'leend i', 'lewithdraw i', 'leforget i', 'legone i', 'lepause i', 'leresume i'   its slots
  'lecheck i n'            its slot +0x2C with the actor of the number n
  'lecommon i n'           0x0058B708, that slot of the class they all are
  'lejoin'                 the listener +0x2F8 of the event 2 among the events' listeners
  'leask i t t t f p y d d s n o o o m', 'leplain i', 'lelook i l l l t t t f ...'   its slots +0x34, +0x38, +0x3C
  'lewaits'                0x00584AA0
  'letalk i'               its slot +0x40, as the machine's words name it
  'leleave i', 'lechange i', 'lecover i'   its talk's slots +0x14 and +0x3C, its talk's cover's +0x10
  'leupto pc op ...'       the operation (a slot's) as far as pc, where ours stops: what it did before that
  'letold i'               every listener told of the event i
  'leenter i s', 'lerun i s', 'leexit i s'   its state s's handler
  'lebranch i k n', 'lecall i k'   what its talk calls it by
  'leall'                  every block of the heap given back
"""
import struct

import arm_original
import block_compare

OPS = ('leready', 'leseven', 'lebase', 'leput', 'lelist', 'lequeue', 'leevents', 'lemay', 'lelack', 'leengine', 'letext', 'lestart', 'lestep', 'leend', 'lewithdraw', 'lecommon', 'lejoin',
       'leforget', 'legone', 'lepause', 'leresume', 'lecheck', 'leask', 'leplain', 'lelook', 'lewaits', 'letalk', 'leleave', 'lechange', 'lecover', 'letold', 'leupto',
       'leenter', 'lerun', 'leexit', 'lebranch', 'lecall', 'leall')
AT = arm_original.HEAP + 0x2F0000   # apart from the other modules' areas
MACHINE, EVENTS, OTHERS, TEXT, SHOWN, EFFECTS, ARGS, TOLD, TOLD_VT, CODE, ENGINE, FADERS, ACTOR = (
    AT + a for a in (0, 0x200, 0x400, 0x1000, 0x1100, 0x1200, 0x1400, 0x1500, 0x1540, 0x1580, 0x1600, 0x1700, 0x1800))
FIRST, LAST, NEW, BASE = 0x00293454, 0x00293548, 0x0010BAB4, 0x00230740
SIZES = (0x108, 0xB0, 0x334, 0x10C, 0x84, 0x28C, 0x2F8, 0xAC)
TALKS = {2: 0x184, 5: 0x108, 6: 0x184}
STATES = {2: 0x108, 5: 0x250, 6: 0x108}
EVENTS_PTR, EFFECTS_PTR, TEXT_PTR, CAMERA_PTR, ENGINE_PTR, FADERS_PTR = (
    0x0070B728, 0x0070A518, 0x0070D7D0, 0x00708998, 0x00712468, 0x00712450)
EVENT_VT = 0x006EE328
SLOTS = {'lestart': 0x10, 'lepause': 0x14, 'leresume': 0x18, 'lestep': 0x1C, 'leend': 0x20, 'lewithdraw': 0x24, 'leforget': 0x28, 'legone': 0,
         'leplain': 0x38, 'letalk': 0x40}
ANSWERS = ('lestep', 'leplain', 'letalk')
FIELDS = {'m10': (0x10, 'B'), 'm12': (0x12, 'B'), 'actor': (0x30, 'I'), 'id': (0xAC, 'I'), 'back': (0xB2, 'H'), 'x': (0xB4, 'I'), 'y': (0xB8, 'I'), 'z': (0xBC, 'I'),
          'fov': (0xC0, 'I'), 'pitch': (0xC4, 'I'), 'distance': (0xCC, 'I'), 'frames': (0xEC, 'H'), 'movex': (0xF0, 'I'), 'movez': (0xF4, 'I'), 'ending': (0xF8, 'B'),
          'letgo': (0xF9, 'B'), 'tolook': (0xFA, 'B'), 'atstart': (0xFB, 'B'), 'limit0': (0xFC, 'I'), 'left': (0xAC, 'H'), 'needs': (0xAE, 'B'),
          'irene': (0x278, 'I'), 'm2d4': (0x2D4, 'B'), 'm2d5': (0x2D5, 'B'),
          'wait': (0x12C, 'I'), 'm130': (0x130, 'B')}
TALK_FIELDS = {'owns': (0xD9, 'B'), 'until': (0xD7, 'B'), 'm1c': (0x1C, 'I'), 'm20': (0x20, 'I'), 'm24': (0x24, 'I'), 'tid': (0x28, 'I'), 'tback': (0x2E, 'H'),
               'tid2': (0x30, 'I'), 'tback2': (0x36, 'H')}
# where ours stops: the slots, handlers and callbacks not ported
STOPS = (0x0022FF2C, 0x001661DC, 0x001660B4, 0x0022FFA0, 0x0022FA14, 0x0022FFE0, 0x0022FF04, 0x0022FE54, 0x0022FD8C, 0x00230050, 0x0022FD5C, 0x0022FE74,
         0x0022FAE8, 0x00165E20, 0x0022FA4C, 0x00230A08, 0x002309C4, 0x00230D18, 0x00230ADC, 0x00230958, 0x00230AAC, 0x00230D94, 0x002307E0,
         0x002BE97C, 0x002FCF0C, 0x002FCDE0, 0x00502DEC, 0x00502DB0, 0x00502948, 0x005027FC, 0x00502B40, 0x00494194, 0x00556B94)
BUDGET = 4_000_000


class LinkEventsOps:
    def __init__(self, orig):
        self.orig, self.hooked = orig, False
        self.log, self.live, self.fail, self.asked, self.answer, self.upto = [], {}, None, 0, 0, 0

    def _hook(self):
        """The first operation's: a run without one has none of these hooks."""
        from unicorn import UC_HOOK_CODE
        orig, self.hooked = self.orig, True
        for a in STOPS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, orig._not_ported, None, a, a))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._told, None, CODE, CODE + 0x17))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._new, None, NEW, NEW))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._piece, None, FIRST, FIRST))

    def _told(self, uc, pc, size, user):
        o = self.orig
        which = (pc - CODE) // 8
        self.log.append(('start', 'over', 'check')[which] + (':%x' % o.u32(o.reg(1) + 0x2CC) if which == 2 else ''))
        if which == 2:
            uc.reg_write(o.A.UC_ARM_REG_R0, self.answer)

    def _piece(self, uc, pc, size, user):
        """The registers the piece finds, when 'leseven' runs it by itself: the machine, and a 0."""
        if self.fail is None:
            return
        uc.reg_write(self.orig.A.UC_ARM_REG_R4, MACHINE)
        uc.reg_write(self.orig.A.UC_ARM_REG_R6, 0)

    def _new(self, uc, pc, size, user):
        """The constructor's own allocations, counted; the one to fail answered null."""
        o = self.orig
        if self.fail is None or not FIRST <= uc.reg_read(o.A.UC_ARM_REG_LR) < LAST:
            return
        self.asked += 1
        if self.asked - 1 == self.fail:
            uc.reg_write(o.A.UC_ARM_REG_R0, 0)
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def _state(self):
        o = self.orig
        u, b = o.u32, lambda a: o.o.read(a, 1)[0]
        out = [' '.join(self.log)]
        ev = u(EVENTS_PTR)
        if ev:
            for head in (ev + 0x14, ev + 0x24, ev + 0x38):
                line, node = ['%x' % u(head + 8)], u(head + 4)
                while node != head and len(line) < 20:
                    line.append('%x' % node)
                    node = u(node + 4)
                out.append(','.join(line + ['%x' % u(head)]))
            out.append('%x,%x' % (u(ev + 0x44), b(ev + 0x10)))
        fx = u(EFFECTS_PTR)
        out.append(''.join('%x' % b(fx + 0x34 + 8 * i + 4) for i in range(12)) if fx else '-')
        shown = u(TEXT_PTR) and u(u(TEXT_PTR) + 0x64)
        out.append('%x' % u(shown + 0x14) if shown else '-')
        return ';'.join(out)

    def _blocks(self):
        return set(block_compare.used_blocks(self.orig.u32, self.orig.course.heap))

    def _shown(self, answer):
        """After a slot: every byte of every event there is, and of the camera's."""
        o = self.orig
        o.bl = o.course._whole([(at, o.o.read(at, SIZES[i])) for i, at in self.live.items()] + o.play_camera.pieces())
        return answer + ';' + self._state(), [o.course.heap], False

    def _run(self, at, *args, answer=False):
        self.log = []
        if self.upto:
            stop, self.upto = self.upto, 0
            if not self.orig.course._in_heap(lambda: self.orig.call_until(at, stop, list(args)))[0]:
                raise RuntimeError('0x%08X never came to 0x%08X' % (at, stop))
            return self._shown('-')
        got = self.orig.course._in_heap(lambda: self.orig.call(at, list(args), budget=BUDGET))
        return self._shown('%x' % got if answer else '-')

    def _made(self, call):
        """The blocks `call` made, with the bytes it wrote; the heap in one of them is the heaps' own line."""
        o = self.orig
        before = self._blocks()
        self.log = []
        o.course._in_heap(call)
        new = self._blocks() - before
        words = [o.u32(MACHINE + 0x60 + 4 * i) for i in range(8)]
        self.live = {i: at for i, at in enumerate(words) if at}
        heap = o.u32(words[3] + 0x108) if words[3] else 0
        o.bl = block_compare.blocks_line(o.o, o.course.watch, [(at, n) for at, n in new if at != heap])
        return ','.join('%x' % v for v in words) + ';' + self._state(), [o.course.heap], False

    def op(self, kind, rest):
        if not self.hooked:
            self._hook()
        o = self.orig
        w = rest.split()
        put, write, u = o.put, o.o.write, o.u32
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        self.log = []
        if kind == 'leready':
            write(AT, bytes(0x2000))
            write(CODE, struct.pack('<2I', 0xE12FFF1E, 0xE12FFF1E) * 3)   # bx lr
            for i in range(3):
                put(TOLD_VT + 8 * i, CODE + 8 * i)
                put(TOLD + 8 * i, TOLD_VT + 8 * i)
            for head, offset in ((EVENTS + 0x14, 0x20), (EVENTS + 0x24, 0x28)):
                write(head, struct.pack('<4I', head, head, 0, offset))
            write(EVENTS + 0x38, struct.pack('<3I', EVENTS + 0x38, EVENTS + 0x38, 0))
            put(EVENTS_PTR, EVENTS)
            put(EFFECTS_PTR, EFFECTS)
            for i in range(12):
                write(EFFECTS + 0x34 + 8 * i + 4, b'\7')
            put(TEXT_PTR, TEXT)
            put(ENGINE_PTR, ENGINE)
            if not u(FADERS_PTR):
                put(FADERS_PTR, FADERS)
            covers = u(FADERS_PTR) + 0x4C
            write(covers, struct.pack('<4I', covers, covers, 0, 0x30))
            return nothing
        if kind == 'leseven':
            self.fail, self.asked = (x(0) if w else -1), 0
            write(MACHINE, bytes(0x200))

            def piece():
                if not o.call_until(FIRST, LAST, [])[0]:
                    raise RuntimeError('the constructor never came to 0x%08X' % LAST)
            try:
                return self._made(piece)
            finally:
                self.fail = None
        if kind == 'lebase':
            def base():
                at = o.call(NEW, [SIZES[7]])
                put(MACHINE + 0x7C, o.call(BASE, [at, 0, x(0), x(1), x(2)]) if at else 0)
            return self._made(base)
        if kind == 'leput':
            at = self.live[x(0)]
            for k, v in zip(w[1::2], w[2::2]):
                if k in ('start', 'over', 'check'):
                    i = ('start', 'over', 'check').index(k)
                    gone = 2 if k == 'check' else 0
                    put(at + 0x14 + 4 * i, 0 if int(v, 16) == gone else TOLD + 8 * i)
                    if k == 'check':
                        self.answer = int(v, 16)
                else:
                    off, width = FIELDS[k] if k in FIELDS else (TALKS[x(0)] + TALK_FIELDS[k][0], TALK_FIELDS[k][1])
                    write(at + off, struct.pack('<' + width, int(v, 16)))
            return nothing
        if kind == 'lelist':
            at = self.live[x(0)]
            for n in w[1:]:
                place = u(at + 0x40)
                put(at + 0x40, u(place))
                put(place, int(n, 16))
                o.call(0x0010F1DC, [at + 0x34, place + 4])
                put(at + 0x3C, u(at + 0x3C) + 1)
            return self._shown('-')
        if kind == 'lequeue':
            q = x(0)
            if w[1] == 'x':
                at = OTHERS + 0x40 * len([1 for a in range(OTHERS, OTHERS + 0x400, 0x40) if u(a)])
                put(at, EVENT_VT)
                write(at + 0x10, bytes([x(2)]))
            else:
                at = self.live[x(1)]
            head = EVENTS + 0x14 + 0x10 * q
            o.call(0x0010F1DC, [head, at + 0x20 + 8 * q])
            put(head + 8, u(head + 8) + 1)
            return nothing
        if kind == 'leevents':
            put(EVENTS_PTR, 0 if w[0] == 'none' else EVENTS)
            put(EVENTS + 0x44, 0 if w[0] in ('none', 'idle') else self.live[x(0)])
            return nothing
        if kind == 'lemay':
            write(EVENTS + 0x10, bytes([x(0)]))
            return nothing
        if kind == 'leengine':
            write(ENGINE + 0x25, bytes([x(0)]))
            return nothing
        if kind == 'lelack':
            put({'effects': EFFECTS_PTR, 'camera': CAMERA_PTR, 'text': TEXT_PTR, 'engine': ENGINE_PTR}[w[0]], 0)
            return nothing
        if kind == 'letext':
            put(TEXT + 0x64, SHOWN)
            put(SHOWN + 0x14, 0 if w[0] == '-' else OTHERS if w[0] == 'x' else self.live[x(0)] + TALKS[x(0)])
            write(SHOWN + 0x18, bytes([x(1)]))
            return nothing
        if kind == 'leupto':
            self.upto = x(0)
            return self.op(w[1], ' '.join(w[2:]))
        if kind == 'lewaits':
            return self._run(0x00584AA0, u(EVENTS_PTR), answer=True)
        if kind == 'letold':
            for node in self._listeners():
                target = u(node + 0x10)
                o.call(u(u(target)), [target, self.live[x(0)]])
            return self._shown('-')
        if kind == 'leall':
            self.live = {}
            heap = o.course.heap
            self.log = []
            o.call(u(u(heap) + 0x28), [heap], budget=BUDGET)
            return '-;' + self._state(), [heap], False
        if kind == 'lejoin':
            return self._run(0x004CD7C8, u(EVENTS_PTR), self.live[2] + 0x2F8)
        i = x(0)
        at = self.live[i]
        vt = u(at)
        talk = at + TALKS.get(i, 0)
        if kind in SLOTS:
            if kind == 'legone':
                del self.live[i]
            return self._run(u(vt + SLOTS[kind]), at, answer=kind in ANSWERS)
        if kind in ('lecheck', 'lecommon'):
            put(ACTOR + 0x2CC, x(1))
            return self._run(u(vt + 0x2C) if kind == 'lecheck' else 0x0058B708, at, ACTOR, answer=True)
        if kind in ('leask', 'lelook'):
            words = [int(v, 16) for v in w[1:]]
            if kind == 'lelook':
                write(ARGS, struct.pack('<3I', *words[:3]))
                words = words[3:]
            write(ARGS + 0x10, struct.pack('<3I', *words[:3]))
            write(ARGS + 0x20, struct.pack('<11I', *words[3:]))
            if kind == 'leask':
                return self._run(u(vt + 0x34), at, ARGS + 0x10, ARGS + 0x20, 0, answer=True)
            return self._run(u(vt + 0x3C), at, ARGS + 0x10, ARGS + 0x20, ARGS)
        if kind == 'leleave':
            return self._run(u(u(talk) + 0x14), talk)
        if kind == 'lechange':
            return self._run(u(u(talk) + 0x3C), talk, at)
        if kind == 'lecover':
            return self._run(u(u(talk + 0x94) + 0x10), talk + 0x94)
        states = at + STATES.get(i, 0)
        if kind in ('leenter', 'lerun', 'leexit'):
            return self._run(u(u(states + {'leenter': 0x18, 'lerun': 0x1C, 'leexit': 0x20}[kind]) + 8 * x(1)), at, 0)
        target = u(talk + (0x130 if kind == 'lebranch' else 0x134))   # 'lebranch', 'lecall'
        return self._run(u(u(target)), target, *(int(v, 16) for v in w[1:]), answer=True)

    def _listeners(self):
        u, out = self.orig.u32, []
        node = u(EVENTS + 0x3C)
        while node != EVENTS + 0x38:
            out.append(node)
            node = u(node + 4)
        return out
