"""What Link's states ask the game (src/game/player/player_host.h's GameHost) on the original's side of startup_run.py; tests/objects/
link_asks_ops.cpp runs ours. He is made by link_made_read.py's 'lk make', after 'lf on' and 'lst on'. One op, 'la' and a verb; numbers are hex,
floats their bits.

  host          before he is made: what ours asks is asked of the game's host, but for ANSWERED
  on            from here on his frame runs whole, on both sides, with his machine's, his state's and his step's; only what isn't ported that he
                meets (ANSWERED) is answered, and said. The search for a wall finds none: the original's runs up to where it looks, ours is the
                game's stand-in.
  pad h t       the buttons held, and those pressed just now
  frames n      his frame, n times, as the world runs an actor's: 0x0014DDEC, which keeps his last place, then 0x001DE420
  ask what ..   one of the game's answers by itself, with what its callers give it: `_asked` says which function each is

'frames' and 'ask' compare what link_made_read.py does, with what was answered, in order; his state, his place and his speed."""
import struct

import arm_original
import link_step_read
from link_made_read import EVENTS, PAD, SOUND
from link_motion_read import MOTIONS
from links_read import SAFE_STRING

OPS = ('la',)
TRIG, HOLD = 0x340, 0x44C   # in the input: the third controller's buttons
FRAME, MAY, SEARCH = 0x001DE420, 0x0014DDEC, 0x001EA96C
FIRE, VARIABLE = 0x0018B874, 0x004102BC
ANSWERED = (FIRE, VARIABLE)
# Not ported and not answered: both sides stop there. What his states ask, and what makes each kind of action that isn't
STOPS = (
    0x00147DBC, 0x00148354, 0x00148724, 0x001DD3A0, 0x001E5FC4, 0x001E6778, 0x0029218C, 0x002C1658, 0x004D80EC, 0x004E2880,
    0x00510288, 0x00510388, 0x0052E2B8, 0x0052E7D8, 0x0053F2D4, 0x005416A0, 0x00556068, 0x00361FA4, 0x00361B04, 0x00361BEC, 0x00362198)
KINDS = (
    0x0032079C, 0x00347950, 0x00366FC8, 0x002DD468, 0x002D6F2C, 0x003782D4, 0x0038EFE8, 0x002DCA80, 0x00379068, 0x0028F108, 0x002DBAF4,
    0x0038DF24, 0x002567B0, 0x00365C84)
BUDGET = 100_000_000
AT = arm_original.HEAP + 0x3BF000   # past link_step_read.py's
NAME, TEXT, THING = AT, AT + 8, AT + 0x100   # a sead::SafeString and its text, and what else is asked about
KNOWS, ACTORS, MAP, BITS_PTR, WORLD, ROWS, ROWS_MADE, SIDE = 0x0070FB60, 0x00706E20, 0x0070C8E0, 0x007142C8, 0x00709DF8, 0x00708AA0, 0x005DD848, 0x007128A8
# How a class says whether it is of a type (its vtable's +0x00; its events' is at +0x08): of each class he asks about one, Link's own,
# then a clip and the class of the stairs, which ours makes whole, and what a scene asks about: only what they answer is compared
CLASSES = (0x00588CA0, 0x005212CC, 0x0051F700, 0x0052F6A0, 0x0054A644, 0x0052F8EC, 0x005298E0, 0x00520884, 0x0058CFF8, 0x0052ED54, 0x005213D4, 0x00541984,
           0x0054850C, 0x0052B8FC, 0x00527CFC)
TYPES = (0x00725B48, 0x00726A64, 0x007260C8, 0x00726954, 0x007260D0, 0x0072665C, 0x00725F18, 0x00725B28, 0x007279C4, 0x0072688C, 0x00725FB8, 0x00725E88)
TALK, ITEM_GOT = 0x007261E8, 0x00725EF8


class LinkAsksOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on, self.asking = orig, False, False
        for at in ANSWERED + STOPS + KINDS + (SEARCH,):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._reached, None, at, at))

    def _reached(self, uc, pc, size, user):
        if not self.on:
            return
        o, u = self.orig, self.orig.u32
        if pc in STOPS + KINDS:
            from startup_run import Fault
            raise Fault('notported@%x' % pc)
        r = [o.reg(i) for i in range(4)]
        three = lambda at: ','.join('%x' % u(at + 4 * i) for i in range(3))
        text = lambda at: o.cstr(u(at + 4))   # a sead::SafeString's
        if pc == SEARCH:
            step = o.link_step
            step.says, step.begun = {}, [(k, uc.reg_read(k)) for k in step.kept]   # it runs itself, up to where it looks
            return
        said = '%x' % pc
        if pc == FIRE:
            said += ':%s,%s,%x,%x,%x' % (three(r[0]), three(r[1]), r[2], r[3], u(uc.reg_read(o.A.UC_ARM_REG_SP)))
        elif pc == VARIABLE:
            if r[0] == 1 or self.asking:   # by itself; and the ground's own sound (0x004EAA74), which asks the library itself
                said = ''
                o.calls.append('so:%x,%x' % (r[0], r[1]))
            else:
                said += ':%x,%x' % (r[0], r[1])
        if said:
            o.links.log.append(said)
        uc.reg_write(o.A.UC_ARM_REG_R0, 0)
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    def _asked(self, him, what, *w):
        o, u, put = self.orig, self.orig.u32, self.orig.put
        x = lambda i: int(w[i], 16)
        run = lambda at, *args, floats=(): o.course._in_heap(lambda: o.call(at, list(args), floats, budget=BUDGET))
        reals = lambda first: [x(i) for i in range(first, len(w))]
        words = lambda at, n: ','.join('%x' % u(at + 4 * i) for i in range(n))

        def named(text):
            o.o.write(NAME, struct.pack('<2I', SAFE_STRING, TEXT) + text.encode() + b'\0')
            return NAME

        def thing(data):
            o.o.write(THING, data)
            return THING
        numbers = lambda first=0, n=3: struct.pack('<%dI' % n, *(x(first + i) for i in range(n)))
        machine, model, moves, sound = u(him + 0x614), u(him + 0x600), u(him + 0x604), u(SOUND)
        if what == 'size':
            return '%x' % run(0x0058E2B8, thing(numbers(0, 1)))
        if what == 'way':
            return '%x' % run(0x0068C690, thing(numbers()))
        if what == 'chase':
            thing(numbers(0, 1))
            run(0x0068C794, THING, floats=reals(1))
            return '%x' % u(THING)
        if what == 'row':
            run(ROWS_MADE)
            return words(ROWS + 0x2C * x(0), 11) + ','
        if what == 'side':
            o.o.write(SIDE, bytes([x(0)]))
            was = o.u8(SIDE)
            o.o.write(SIDE, bytes([x(1)]))
            return '%x,%x' % (was, x(1))
        if what == 'bits':
            return '%x' % (x(0) | 4)
        if what == 'place':
            return words(u(u(KNOWS) + 0x1C), 3)
        if what == 'wall':
            at = him + 0x5AC
            o.o.write(at + 1, bytes([x(0) & 0xFF]))
            for a in (4, 0x14) + tuple(b + 4 * i for b in (8, 0x18, 0x24, 0x30, 0x3C) for i in range(3)):
                put(at + a, x(0))
            run(0x001E45E0, at)
            run(0x001FE4C0, u(him + 0x5F4))
        elif what == 'hand':
            return words(run(0x0053ED3C, model), 12) + ','
        elif what == 'last':
            return '%x' % o.o.call(0x0053EDAC, [model + MOTIONS['lower' if x(0) else 'upper']])[2]
        elif what == 'hearts':
            o.o.write(him + 0x598, bytes([x(0)]))
            return '%x' % run(0x001DD48C, him, x(1), 1)
        elif what == 'flat':
            put(him + 0x5A8, x(2))   # how far out of the wall he is
            return '%x' % run(0x001DCE44, him, x(0), x(1))
        elif what == 'leave':   # +0x5A8, how free of the wall he is asked to be; +0x5AD; +0x5B0, how free he is
            put(him + 0x5A8, x(0))
            o.o.write(him + 0x5AD, bytes([x(1)]))
            put(him + 0x5B0, x(2))
            return '%x' % run(0x0052E83C, him)
        elif what == 'stands':   # what he stands on, now and the step before, and the three bytes at +0x168
            put(moves + 0x324, x(0))
            put(moves + 0x300, x(1))
            o.o.write(moves + 0x168, bytes(x(i) for i in (2, 3, 4)))
            return '%x' % run(0x00552FC0, moves)
        elif what == 'stick':   # how far the stick is, its way on the screen, and that in the world
            for i in range(3):
                put(u(him + 0x5FC) + 0x24 + 4 * i, x(i))
            return '%x' % run(0x0054C998, u(him + 0x5FC), x(3))
        elif what == 'bottles':   # each of what may be in one (the numbers 0x12 to 0x16), with a level and a word of its own
            for i in range(0x11, 0x18):
                put(him + 0x40C + 0x28 + 4 * i, 0 if i == x(0) else 0x100 + i)
                if 0x12 <= i <= 0x16:
                    put(him + 0x40C + 0x94 + 4 * i, 0x200 + i)
            return ','.join('%x' % run(0x00537C14, him + 0x40C, i) for i in range(0x11, 0x18))
        elif what == 'let':   # the number of what he holds, that nobody has
            put(him + 0x620, x(0))
            run(0x001DC3C4, him, thing(numbers(2)), x(1))
            return '%x' % u(him + 0x620)
        elif what == 'gone':
            put(machine + 0x5C, x(0))
            return '%x' % run(0x005591A0, machine + 0x54)
        elif what == 'ended':
            put(machine + 0x84, x(0))
            run(0x002919DC, machine)
        elif what == 'look':
            thing(numbers(1))
            run(0x0028C920, model, x(0), THING, floats=reals(4))
        elif what == 'sort':
            hits = u(him + 0x608)
            node = lambda i: hits + 0x3A8 + 0xC * i
            put(hits + 0x394, len(w))
            for i in range(len(w)):
                put(node(i) + 4, x(i))
                put(hits + 0x528 + 4 * i, node(i))
            run(0x0048C258, hits + 0x394, 0x00437950)
            out = ''.join('%x,' % ((u(hits + 0x528 + 4 * i) - node(0)) // 0xC) for i in range(len(w)))
            for i in range(len(w)):
                put(node(i) + 4, 0)
            put(hits + 0x394, 0)
            return out
        elif what == 'named':
            run(0x00688F58, THING, named(w[1]))
            out = o.cstr(u(THING + 4))
            o.o.write(moves + 0x33C, bytes([x(0)]))
            run(0x004EBC10, sound, THING)
            return out + ',' + o.cstr(u(THING + 4))
        elif what == 'room':
            return '%x' % (run(0x00581D60, u(MAP)) & 0xFFFFFFFF)
        elif what == 'kind':
            had = o.o.read(him + 0x34, 6)
            o.o.write(him + 0x34, struct.pack('<2B2H', x(0), x(1), x(2), x(3)))
            out = ','.join('%x' % v for v in (run(0x00588BE4, him), run(0x00588BF0, him, 0), run(0x00588BF0, him, 1)))
            o.o.write(him + 0x34, had)
            return out
        elif what == 'class':
            return ''.join('%d' % run(CLASSES[x(0)], THING, t) for t in TYPES)
        elif what == 'sand':
            o.o.write(THING, bytes(0x500))
            o.o.write(THING + 0x440, bytes([x(0)]))
            run(0x00147DA0, THING)
            return '%x' % o.u8(THING + 0x2D7)
        elif what == 'light':
            thing(bytes(0xB0))
            put(THING + 0x7C, x(3))
            put(THING + 0x98, 0x3F800000)
            o.o.write(NAME, numbers())
            run(0x003879AC, THING, NAME)
            return words(THING + 0x58, 3)
        elif what == 'events':
            of = lambda e, t: run(u(u(e) + 8), e, t)
            return ''.join('%d%d,' % (of(e, TALK), of(e, ITEM_GOT)) for e in (u(machine + 0x60 + 4 * i) for i in range(7)))
        elif what == 'flag':
            is_set = lambda: run(0x00584B94, u(EVENTS), x(0))
            was = is_set()
            run(0x004CDF40, u(EVENTS), x(0), x(1))
            return '%x,%x' % (was, is_set())
        elif what == 'effect':
            thing(w[0].encode() + b'\0')
            run(0x004A1B9C, NAME, u(him + 0x344), THING)
        elif what == 'start':
            run(0x004E9BEC, sound, named(w[0]), 0)
        elif what == 'step':
            return '%x' % run(0x004EA868, sound, named(w[0]), 0, 0, floats=[x(1)])
        elif what == 'speak':   # at himself, by the record 0x00688F58 makes of the name or by the name
            if x(0):
                run(0x00688F58, THING, named(w[1]))
            run(0x00150A84, him, THING if x(0) else named(w[1]), 0)
        elif what == 'stop':
            run(0x002DF0B0, sound, named(w[0]), x(1))
        elif what == 'hold':
            run(0x00587B50, sound, named(w[0]), 0)
        elif what == 'music':
            return '%x' % run(0x00540304, sound)
        elif what in ('meets', 'leap', 'ball'):   # a leap's ball: told of one thing, sent as an action sends it, or from a place to another
            o.o.write(THING, bytes(0x100))
            answer, action, places = THING + 0x40, THING + 0x80, THING + 0xC0
            met = lambda did: '%x,%x' % (did != 0, u(THING + 0x1C) >> 16) + (
                '' if u(THING + 0x1C) >> 16 == 0x1F else ',%x,%s' % (o.u8(THING + 0x1C), words(THING + 0x20, 3)))
            if what == 'meets':
                run(0x00377220, THING, u(him + 0x2CC), x(4), x(5), floats=[0x3E4CCCCD])
                o.o.write(THING + 0x32, bytes([x(6)]))
                put(THING + 0x2C, x(7))
                o.o.write(answer + 4, numbers(1))
                o.o.write(answer + 0x20, struct.pack('<H', x(0)))
                return met(run(0x0037709C, THING, answer))
            if what == 'leap':
                run(0x00377220, THING, u(him + 0x2CC), 1, 1, floats=[0x3E4CCCCD])
                put(action + 0x28, him)
                put(action + 0x30, him + 0x3D0)
                put(places, x(0))
                return met(run(0x005465D0, action, THING, places, floats=reals(1))) + ',%x' % u(places)
            run(0x00377220, THING, u(him + 0x2CC), x(7), x(8), floats=[x(6)])
            o.o.write(places, numbers(0, 6))
            return met(run(0x00376DF8, THING, places, places + 0xC))
        elif what == 'listed':   # his painting: its flags, and whether each of its meshes may be drawn
            run(0x002D3110, u(moves + 0x28), x(0))
            painting = u(u(moves + 0x28) + 8)
            return '%x:' % u(painting + 0x164) + ''.join('%x,' % o.u8(u(u(painting + 0x64) + 4 * i) + 0x89) for i in range(u(painting + 0x5C)))
        elif what == 'lands':   # on a kind of ground; and with a number more, with no Link for the sound system
            o.o.write(moves + 0x33C, bytes([x(0)]))
            if len(w) > 1:
                put(sound + 0x58, 0)
            run(0x004EB5E8, sound)
            put(sound + 0x58, him)
        elif what == 'variable':
            run(0x004102BC, x(0), x(1))
        else:
            raise ValueError(what)
        return '-'

    def op(self, kind, rest):
        o, u = self.orig, self.orig.u32
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        him = o.link_made.player
        if verb == 'host':
            return '-', [], False
        if verb == 'on':
            self.on, o.link_frame.on, o.link_step.on = True, False, False
            return '-', [], False
        if verb == 'pad':
            o.put(PAD + HOLD, x(0))
            o.put(PAD + TRIG, x(1))
            return '-', [], False
        if verb == 'ask':
            o.links.log, o.link_made.log, self.asking = [], None, True
            answer = self._asked(him, *w)
            self.asking, o.link_made.log = False, o.links.log
            answer = (answer, [], False) if w[0] == 'class' else o.link_made._after(answer)
            o.links.log = []
            return answer
        if verb == 'frames':
            o.links.log, o.link_made.log = [], None   # his machine's frame runs itself
            for _ in range(x(0)):
                if o.course._in_heap(lambda: o.call(MAY, [him], budget=BUDGET)):
                    o.course._in_heap(lambda: o.call(FRAME, [him], budget=BUDGET))
            for a, b in link_step_read.REST:   # what the search writes before it looks, and ours has nothing of
                o.o.write(u(him + 0x5F4) + a, bytes(b - a))
            o.link_made.log = o.links.log
            three = lambda at: ','.join('%x' % u(at + 4 * i) for i in range(3))
            answer = o.link_made._after('%x;%s;%s' % (struct.unpack('<h', o.o.read(u(him + 0x614) + 0x42, 2))[0] & 0xFFFFFFFF, three(him + 0x3D0), three(him + 0x3DC)))
            o.links.log = []
            return answer
        raise ValueError(verb)
