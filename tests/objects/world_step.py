"""The world's step and the events' queue in it (src/game/common/world_step.cpp) on the original's side of startup_run.py, with
made-up events, listeners, rooms and files; tests/objects/world_step_ops.h runs ours. The objects of the world are
world_read.py's 'womake' or 'wostart'. Numbers are hex, floats their bits.

  'woready 0|1'          what the step asks for that is not there made up: the effects' holder, Link, the message manager, the two
                         objects the step calls the parts of, the render task's object; with 1 the actors' object too, with a
                         table of 0x10
  'woev k t|b m11 m12 m13 s'   the event k: one that tells of each of its calls (t) and whose step answers s's bit 0 and whose
                         slot +0x2C answers its bit 1, or one of the base class
                         (b), whose two delegates tell (s's bits 0 and 1: which it has)
  'woact x slot what [j]'   what x (an event, 'b<k>' its delegates, 'l<i>' a listener) does at the call `slot`: 'ask', 'withdraw' or
                         'forget' the event j, 'drop', 'next', or 'none' (no event is said to run)
  'wohear 0|1'           one more listener of the events, with a handler or none
  'woask k', 'wowithdraw k', 'woforget k', 'woleft [j]', 'wonext', 'wolast k', 'woevents'   0x004CDDEC, 0x004CDB2C, 0x004CD668, 0x004CD4D4 (or
                         0x004CE004, which goes there), 0x004CD960, 0x0049F634 on the queue k, 0x004CDBEC. k 'none': null
  'worun k|none', 'womay 0|1'   the event said to run, and +0x10
  'wolink n d7 e0 cc w'  Link's number n, the actor in that place of the table (its +0x2D7, +0x2E0, +0x2CC), and the word his +0x2C
                         points at ('none': he has none)
  'wolack x'             one of LACK is not there from now on
  'wolone k q'           the queue q's last place said to hold the event k, whose place has no neighbors
  'wocamera'             the camera's own step run from now on, and no camera there
  'woset x v'            a byte of the world (60, 65, 66, 67), its +0x68, one of its counts (78 to 84), or one of: 'scene', 'load', 'demo',
                         'links', 'message' (one there or not)
  'wotime n [m04 m0C m10 m18]..'  the timers, n of them running
  'woroom n [k t]..'     a stage of n rooms, the state of each with a handler (p plain, v virtual) or none (n), and a log or none
  'wostep [n]'           0x004EFB10, the first n of what it calls of other parts answered; 'womap' 0x004AD81C alone
  'wofiles i m k heap'   the slot i given files (t told, n nothing to tell, k a collision file, x missing; '-' none) and a heap or none;
                         the root's +0x1FA0 is m. 'wofiles none': no root
  'woempty'              0x001E0AF4
  'wounfile w*4'         0x004331CC on a file whose words were these; 'wounfile none' on none
"""
import struct

import arm_original

OPS = ('woready', 'woev', 'woact', 'wohear', 'woask', 'wowithdraw', 'woforget', 'woleft', 'wonext', 'wolast', 'woevents', 'worun', 'womay', 'wolink',
       'wolack', 'wolone', 'wocamera', 'woset', 'wotime', 'woroom', 'wostep', 'womap', 'wofiles', 'woempty', 'wounfile')
AT = arm_original.HEAP + 0x3D0000   # apart from the other modules' areas
STAGE = AT                          # up to +0x15B74
MORE = AT + 0x16000
(EVENTS, TOLD, LISTENERS, HANDLERS, CODE, EVENT_VT, TOLD_VT, HANDLER_VT, FILE_VT, ROOM_VT, FX, LINK, PLAYER, WORD, MESSAGES, SHOWN, UI, RACE,
 TABLE, ACTOR, STATES, TIMELINES, FILES, BYTES, OPEN, DEMO, LINKS, TASK) = (MORE + a for a in (
     0, 0x400, 0x600, 0x800, 0x1000, 0x1400, 0x1500, 0x1520, 0x1540, 0x1580, 0x1600, 0x1800, 0x1900, 0x1D00, 0x1E00, 0x1F00, 0x2000, 0x2100,
     0x2200, 0x2300, 0x2700, 0x2900, 0x3000, 0x3800, 0x3900, 0x3910, 0x3920, 0x3930))
RENDER = MORE + 0x4000              # up to +0x2C34
LOAD = MORE + 0x7000
WORLD_PTR, EVENTS_PTR, MAP_PTR = 0x00709DF8, 0x0070B728, 0x0070C8E0
ENGINE, FX_PTR, LINK_PTR, ACTORS_PTR, MSG_PTR, RENDER_PTR, UI_PTR, RACE_PTR, DEMO_PTR, LINKS_PTR, ROOT_PTR = (
    0x00712468, 0x0070A518, 0x0070FB60, 0x00706E20, 0x0070D7D0, 0x0070B960, 0x007142C8, 0x0070D858, 0x0070A210, 0x00709F30, 0x00712538)
WAITS_PTR, PITCH_PTR = 0x00706CC8, 0x0070ADB0
STEP, EVENTS_STEP, NEXT, ASK, WITHDRAW, FORGET, DROP, DROP2, POP, MAP_STEP, EMPTY = (
    0x004EFB10, 0x004CDBEC, 0x004CD960, 0x004CDDEC, 0x004CDB2C, 0x004CD668, 0x004CD4D4, 0x004CE004, 0x0049F634, 0x004AD81C, 0x001E0AF4)
CALLS = {'ask': ASK, 'withdraw': WITHDRAW, 'forget': FORGET, 'drop': DROP, 'next': NEXT}
STOPS = (0x0030C78C, 0x004B77C4, 0x004ED740, 0x004EA15C, 0x004C6DD0, 0x0051C3C8, 0x001725D0, 0x004EF7EC)   # answered, or stopped at
CAMERA_STEP, CAMERA_PTR = 0x004ED740, 0x00708998
SLOTS = {'start': 0x10, 'interrupted': 0x14, 'resumed': 0x18, 'step': 0x1C, 'end': 0x20, 'withdrawn': 0x24, 'forgotten': 0x28, 'actor': 0x2C}
ORDER = tuple(SLOTS) + ('told', 'heard', 'file', 'room')
KINDS = {'t': None, 'b': 0x006EE328}
FILE_KINDS = {'t': FILE_VT, 'n': 0x006C7C18, 'k': 0x006F0EF4}
TABLE_AT, TABLE_ROOM = 0x3DBBC, 0x10
SLOT_SIZE, ROOM_SIZE, ROOMS, ROOM_COUNT = 0x328, 0x50C, 0x183C, 0x15B3C
LEFT = 0x55   # what is there before each call where a flag may be written
LACK = {'fx': FX_PTR, 'link': LINK_PTR, 'actors': ACTORS_PTR, 'messages': MSG_PTR, 'render': RENDER_PTR, 'engine': ENGINE, 'events': EVENTS_PTR,
        'map': MAP_PTR, 'pitch': PITCH_PTR, 'waits': WAITS_PTR, 'world': WORLD_PTR}


def words(*v):
    return struct.pack('<%dI' % len(v), *(a & 0xFFFFFFFF for a in v))


class StepOps:
    def __init__(self, world):
        from unicorn import UC_HOOK_CODE
        self.world, self.orig = world, world.orig
        self.on, self.left, self.log, self.acts, self.back = False, 0, [], {}, []
        self.events, self.answers, self.listeners, self.rooms, self.camera = [], {}, 0, 0, False
        orig = self.orig
        for at in STOPS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stop, None, at, at))
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._stub, None, CODE, CODE + 0x20 * len(ORDER) - 1))

    # --- the calls answered ---
    def _stop(self, uc, pc, size, user):
        o = self.orig
        if not self.on or pc == CAMERA_STEP and self.camera:
            return
        if not self.left:
            o._not_ported(uc, pc, size, user)
            return
        self.left -= 1
        self.log.append('%x,%x' % (pc, o.reg(0)))
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _name(self, at):
        return '-' if not at else '%x' % ((at - EVENTS) // 0x40)

    def _stub(self, uc, pc, size, user):
        """The code of every made-up call: +4 tells of it and picks what it calls, +0xC gives its answer."""
        o, A = self.orig, self.orig.A
        slot, at = ORDER[(pc - CODE) // 0x20], (pc - CODE) % 0x20
        if at == 0xC:
            show, answer = self.back.pop()
            if show:
                self.log.append('>%x' % (o.reg(0) & 0xFF))
            uc.reg_write(A.UC_ARM_REG_R0, answer)
        if at != 4:
            return
        me, arg, answer = o.reg(0), o.reg(1), 0
        o4 = CODE + 0x20 * len(ORDER)   # a lone return
        if slot in SLOTS:
            who = self._name(me)
            answer = self.answers.get(who, 0) >> (slot == 'actor') & 1 if slot in ('step', 'actor') else 0
            more = ',%x' % arg if slot == 'actor' else ''
        elif slot == 'told':
            who, slot, more = 'b%x' % ((me - TOLD) // 0x10), 'end' if (me - TOLD) % 0x10 else 'start', ''
        elif slot == 'heard':
            who, more = 'l%x' % ((me - HANDLERS) // 0x10), ',' + self._name(arg)
        elif slot == 'file':
            who, more = 'f%x' % ((me - FILES) // 0x100), ''
        else:
            who, more = 'r%x' % ((me - STAGE - ROOMS) // ROOM_SIZE), ''
        ev = o.u32(EVENTS_PTR)
        self.log.append('%s.%s%s:%x%s' % (who, slot, more, o.o.read(ev + 0x10, 1)[0] if ev else 0, self._name(o.u32(ev + 0x44) if ev else 0)))
        call, args, show = o4, (me, arg), False
        what = self.acts.get((who, slot))
        if what and what[0] == 'none':
            o.put(ev + 0x44, 0)
        elif what:
            call, args, show = CALLS[what[0]], (ev, EVENTS + 0x40 * what[1]), what[0] in ('ask', 'withdraw', 'next')
        self.back.append((show, answer))
        uc.reg_write(A.UC_ARM_REG_R0, args[0])
        uc.reg_write(A.UC_ARM_REG_R1, args[1])
        uc.reg_write(A.UC_ARM_REG_R4, call)

    def _code(self):
        write = self.orig.o.write
        stub = words(0xE92D4010, 0xE320F000, 0xE12FFF34, 0xE320F000, 0xE8BD8010, 0, 0, 0)   # push; -; blx r4; -; pop
        write(CODE, stub * len(ORDER) + words(0xE12FFF1E))
        at = lambda name: CODE + 0x20 * ORDER.index(name)
        for name, off in SLOTS.items():
            self.orig.put(EVENT_VT + off, at(name))
        self.orig.put(TOLD_VT, at('told'))
        self.orig.put(HANDLER_VT, at('heard'))
        self.orig.put(FILE_VT + 0x20, at('file'))
        self.orig.put(ROOM_VT + 8, at('room'))

    # --- what is compared ---
    def _events(self):
        read, ev = self.orig.o.read, self.orig.u32(EVENTS_PTR)
        pieces = [(ev, bytes(read(ev, 0xCC)))] if ev else []
        world = self.orig.u32(WORLD_PTR)
        if world and read(world + 0xD0, 1)[0]:   # it is in the events' list
            pieces.append((world, bytes(read(world, 0x200))))
        pieces += [(EVENTS + 0x40 * k, bytes(read(EVENTS + 0x40 * k, 0x30))) for k in self.events]
        return pieces + [(LISTENERS + 0x40 * i, bytes(read(LISTENERS + 0x40 * i, 0x3C))) for i in range(self.listeners)]

    def _run(self, at, *args, left=1 << 30, pieces=None, answer=True):
        o = self.orig
        fx, render = o.u32(FX_PTR), o.u32(RENDER_PTR)
        for i in range(12):
            if fx:
                o.o.write(fx + 0x38 + 8 * i, bytes([LEFT]))
        if render:
            o.o.write(render + 0x2C1B, bytes([LEFT]))
        self.on, self.left, self.log, self.back = True, left, [], []
        o.until |= {STEP}   # no stop here, as it is for the scene that calls it (startup_title.py)
        try:
            got = o.call(at, list(args), budget=4_000_000)
        except Exception as e:
            if str(e) == 'fault@0':   # a call through null: named by the call
                raise type(e)('fault@%x' % (o.uc.reg_read(o.A.UC_ARM_REG_LR) - 4)) from e
            raise
        o.until -= {STEP}
        self.on = False
        flags = bytes(o.o.read(fx + 0x38 + 8 * i, 1)[0] for i in range(12)).hex() if fx else '-'
        o.bl = o.course._whole(self._events() if pieces is None else pieces)
        return '%s;%s;%s;%x' % ('%x' % got if answer else '-', ' '.join(self.log), flags,
                                o.o.read(render + 0x2C1B, 1)[0] if render else 0), [o.course.heap], False

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        event = lambda s: 0 if s == 'none' else EVENTS + 0x40 * int(s, 16)
        ev = u(EVENTS_PTR)
        nothing = ('-', [], False)
        if kind == 'woready':
            self._code()
            for at, size in ((FX, 0xF4), (LINK, 0x40), (PLAYER, 0x300), (MESSAGES, 0x68), (SHOWN, 0x20), (RENDER, 0x2C34)):
                write(at, bytes(size))
            for ptr, at in ((FX_PTR, FX), (MSG_PTR, MESSAGES), (RENDER_PTR, RENDER)):
                if not u(ptr):
                    put(ptr, at)
            if u(ENGINE) and not u(u(ENGINE) + 0x1128):
                write(LOAD, bytes(0x110))
                put(u(ENGINE) + 0x1128, LOAD)
            put(LINK_PTR, LINK)
            put(LINK + 0x10, PLAYER)
            put(LINK + 0x2C, WORD)
            put(WORD, 0)
            put(u(MSG_PTR) + 0x64, SHOWN)
            put(UI_PTR, UI)
            if not u(RACE_PTR):   # the world's own, once it is made
                put(RACE_PTR, RACE)
            if x(0):
                put(ACTORS_PTR, TABLE - TABLE_AT)
                write(TABLE, words(TABLE_ROOM, TABLE + 0x10) + bytes(4 * TABLE_ROOM + 8))
            return nothing
        if kind == 'woev':
            k, at = x(0), EVENTS + 0x40 * x(0)
            put(at, KINDS[w[1]] or EVENT_VT)
            write(at + 4, bytes(0xC) + bytes([0, x(2), x(3), x(4)]) + bytes(0x1C))
            if w[1] == 'b':
                write(TOLD + 0x10 * k, words(TOLD_VT, 0, TOLD_VT, 0))
                if x(5) & 1:
                    put(at + 0x14, TOLD + 0x10 * k)
                if x(5) & 2:
                    put(at + 0x18, TOLD + 0x10 * k + 8)
            self.answers['%x' % k] = x(5)
            self.events = sorted(set(self.events) | {k})
            return nothing
        if kind == 'woact':
            self.acts[w[0], w[1]] = (w[2], x(3) if len(w) > 3 else 0)
            return nothing
        if kind == 'wohear':
            i, last = self.listeners, u(ev + 0x38)
            at = LISTENERS + 0x40 * i
            write(HANDLERS + 0x10 * i, words(HANDLER_VT))
            write(at, bytes(0x10) + words(last, ev + 0x38, at, ev + 0x38, HANDLERS + 0x10 * i if x(0) else 0) + bytes(0x14) + b'\1\0\0\0')
            put(last + 4, at + 0x10)
            put(ev + 0x38, at + 0x10)
            put(ev + 0x40, u(ev + 0x40) + 1)
            self.listeners += 1
            return nothing
        if kind in ('woask', 'wowithdraw', 'woforget'):
            at = {'woask': ASK, 'wowithdraw': WITHDRAW, 'woforget': FORGET}[kind]
            return self._run(at, ev, event(w[0]), answer=kind != 'woforget')
        if kind == 'woleft':
            return self._run(DROP2 if w else DROP, ev, answer=False)
        if kind == 'wonext':
            return self._run(NEXT, ev)
        if kind == 'wolast':
            got = self._run(POP, ev + 0x14 + 0x10 * x(0))
            node, _, more = got[0].partition(';')
            return self._name(int(node, 16)) + ';' + more, got[1], got[2]
        if kind == 'woevents':
            return self._run(EVENTS_STEP, ev, answer=False)
        if kind == 'worun':
            put(ev + 0x44, event(w[0]))
            return nothing
        if kind == 'wocamera':
            self.camera = True
            put(CAMERA_PTR, 0)
            return nothing
        if kind == 'wolone':
            q, node = ev + 0x14 + 0x10 * x(1), event(w[0]) + 0x20 + 8 * x(1)
            put(q, node)
            put(q + 8, 1)
            write(node, bytes(8))
            return nothing
        if kind == 'womay':
            write(ev + 0x10, bytes([x(0)]))
            return nothing
        if kind == 'wolink':
            put(PLAYER + 0x2CC, x(0))
            write(TABLE + 0x10, bytes(4 * TABLE_ROOM))
            put(TABLE + 0x10 + 4 * (x(0) >> 22), ACTOR)
            write(ACTOR, bytes(0x300))
            write(ACTOR + 0x2D7, bytes([x(1)]))
            put(ACTOR + 0x2E0, x(2))
            put(ACTOR + 0x2CC, x(3))
            put(LINK + 0x2C, 0 if w[4] == 'none' else WORD)
            put(WORD, 0 if w[4] == 'none' else x(4))
            return nothing
        if kind == 'wolack':
            if w[0] == 'player':
                put(LINK + 0x10, 0)
            elif w[0] == 'load':
                put(u(ENGINE) + 0x1128, 0)
            elif w[0] == 'shown':
                put(u(MSG_PTR) + 0x64, 0)
            else:
                put(LACK[w[0]], 0)
            return nothing
        if kind == 'woset':
            world, v = u(WORLD_PTR), x(1)
            there = {'scene': (u(ENGINE) + 0x28, TASK), 'demo': (DEMO_PTR, DEMO), 'links': (LINKS_PTR, LINKS), 'message': (SHOWN + 0x14, OPEN)}
            if w[0] in there:
                put(there[w[0]][0], there[w[0]][1] if v else 0)
            elif w[0] == 'load':
                write(u(u(ENGINE) + 0x1128) + 0x10C, bytes([v]))
            elif w[0] == '68':
                write(world + 0x68, struct.pack('<H', v))
            elif int(w[0], 16) >= 0x74:
                put(world + int(w[0], 16), v)
            else:
                write(world + int(w[0], 16), bytes([v]))
            return nothing
        if kind == 'wotime':
            at = u(MAP_PTR)
            put(at + 0x7730, x(0))
            for i in range((len(w) - 1) // 4):
                e = at + 0x773C + 0x1C * i
                put(e + 4, x(4 * i + 1))
                put(e + 0xC, x(4 * i + 2))
                put(e + 0x10, x(4 * i + 3))
                write(e + 0x18, bytes([x(4 * i + 4)]))
            return nothing
        if kind == 'woroom':
            write(STAGE, bytes(0x15B74))
            self.rooms = (len(w) - 1) // 2
            put(STAGE + ROOM_COUNT, x(0))
            for i in range(self.rooms):
                room, table = STAGE + ROOMS + ROOM_SIZE * i, STATES + 0x20 * i
                handler, log = w[1 + 2 * i], w[2 + 2 * i] == '1'
                line = TIMELINES + 0x80 * i
                put(room, ROOM_VT)
                write(table, words(0, 0, *{'p': (CODE + 0x20 * ORDER.index('room'), 0), 'v': (8, 1), 'n': (0, 0)}[handler]))
                write(line, bytes(0x80))
                put(line + 0x20, line + 0x40)
                put(line + 0x78, line + 0x60)
                write(line + 0x3B, b'\1')
                write(room + 0x2E0, words(5 + i) + bytes([1, 0, 2, 0]) + words(0, 0, line if log else 0, room, 0, table, 0))
            return nothing
        if kind in ('wostep', 'womap'):
            at = u(MAP_PTR)
            if self.rooms and at:
                put(at + 0x38, STAGE)
            if kind == 'womap':
                line, heaps, _ = self._run(MAP_STEP, at, answer=False, pieces=[])
            else:
                line, heaps, _ = self._run(STEP, u(WORLD_PTR), left=x(0) if w else 1 << 30, answer=False, pieces=[])
            if self.rooms and at:
                put(at + 0x38, 0)
            for i in range(self.rooms):
                line += ' %x,%s' % (u(STAGE + ROOMS + ROOM_SIZE * i + 0x2E0), bytes(o.o.read(TIMELINES + 0x80 * i + 0x60, 0x18)).hex())
            whole = dict(self.world._pieces())
            whole.pop(RACE, None)   # ours, which only its address is asked of
            whole.update(self._events())
            o.bl = o.course._whole(whole.items())
            return line, heaps, False
        if kind == 'wofiles':
            if w[0] == 'none':
                put(ROOT_PTR, 0)
                return nothing
            root = u(ROOT_PTR)
            slot = root + 0x10 + SLOT_SIZE * x(0)
            files = '' if w[2] == '-' else w[2]
            for i, k in enumerate(files):
                at = FILES + 0x100 * i
                write(at, bytes(0x100))
                if k != 'x':
                    put(at, FILE_KINDS[k])
                put(at + 0xB4, BYTES + 0x10 * i)
                write(at + 0xB8, words(*(0x01020304 + 0x10101010 * j + i for j in range(4))))
                write(BYTES + 0x10 * i, b'\x77' * 0x10)
                put(u(slot + 0x14) + 4 * i, at if k != 'x' else 0)
            put(slot + 0xC, len(files))
            put(slot + 4, o.course.heap if w[3] == '1' else 0)
            put(root + 0x1FA0, x(1))
            self.files = len(files)
            return nothing
        if kind == 'woempty':
            root = u(ROOT_PTR)
            line = self._run(EMPTY, root, answer=False, pieces=[])[0]
            counts = ','.join('%x' % u(root + 0x10 + SLOT_SIZE * i + 0xC) for i in range(7))
            where = self.world._pointers().replace('%x,' % RACE, '0,')   # ours is in no heap
            return '%s;%s;%s;%s' % (line, counts, bytes(o.o.read(BYTES, 0x10 * self.files)).hex(), where), [o.course.heap], False
        # 'wounfile'
        write(FILES, bytes(0x100))
        write(BYTES, b'\x77' * 0x14)
        put(FILES, FILE_KINDS['k'])
        put(FILES + 0xB4, 0 if w[0] == 'none' else BYTES)
        if w[0] != 'none':
            write(FILES + 0xB8, words(*(int(v, 16) for v in w)))
        o.call(u(FILE_KINDS['k'] + 0x20), [FILES])
        return bytes(o.o.read(BYTES, 0x14)).hex(), [], False
