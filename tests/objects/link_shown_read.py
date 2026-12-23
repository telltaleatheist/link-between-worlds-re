"""What is shown of Link (src/game/player/link_shown.cpp) on the original's side of startup_run.py; tests/objects/link_shown_ops.cpp runs
ours. He is made whole first (link_made_read.py's 'lk make'). One op, 'lh' and a verb; numbers are hex, a float its bits.

  on               each of his things given its models (its slot +0x08), and the parts of his that are not made yet, made up: the four bodies the picture of
                   his painting is taken of, instances of his second model; and the holder of the glasses' filter with its three filters. The save's
                   flags are clear and no event runs
  give [x v]*      v given to x (FIELDS), of him, his model, his machine or his things
  bodies m         which of the painting's four bodies are there, a bit each
  filter i m35 m18 m1c m10 color   one of the three filters
  holder c a b d   the holder's +0x5C; whether its +0x14, +0x18 and +0x1C have a filter
  world k n        the place he is in: its kind and its number
  engine v         the engine's +0x25
  flag v           the save's flag 0xFA
  event v          an event runs, or none
  action k w       his action made one of the kind k, with w at its +0x168
  gone x           a pointer null (GONE), or one of his things ('slot' k) or its instance ('set' k)
  place k j        his thing j in the place of the thing k too
  ready            0x001DC9C8, and all there is of him after
  step             0x001DC9C8, and what is shown after
  seen             all hidden as 0x001DC9C8 does, then 0x001DD530
  each [x a b]*    'seen' with each x from a to b
  second v         0x001DC928
  fade v           0x00270878
  slope x y z      0x0055B350
  flags v          every material of his model given the flags v
  mesh i s n       0x004CEA18 on his model (0) or its second (1)
  shadow v         0x00151148, then 0x00521380
  list n           his shadow put in the list n (0x002C3524)
  is x             one of ASKED
  under            0x0028F968
  joints           the getters of the places of six of his joints

Each of the calls answers with what was asked in order: each instance of his things shown or hidden, or its joints placed; the places of
his joints asked for; his animators stepped; what his action does. With each goes what his models, his painting and his shadow were then."""
import struct

import arm_original
import life_run
from link_made_read import SET_KIND

OPS = ('lh',)
AT = arm_original.HEAP + 0x3B4000   # past link_made_read.py's
HOLDER, FILTER, NORMAL, OUT = AT, AT + 0x80, AT + 0x200, AT + 0x240
READY, SHOW, SECOND, FADE, SLOPE, MESH, SHADOW, IS_SHOWN, UNDER = (0x001DC9C8, 0x001DD530, 0x001DC928, 0x00270878, 0x0055B350, 0x004CEA18,
                                                                 0x00151148, 0x00521380, 0x0028F968)
SET_SHOWN, PLACE, STEP, WRITE, POSE, MODEL_SHOWN, PAINTING_SHOWN, SLOT_SHOWN = (0x004CF478, 0x004CEAF0, 0x00169A80, 0x00168E9C, 0x003647C4,
                                                                              0x0028C02C, 0x002D16D0, 0x002D4188)
JOINTS = (0x0053ECF8, 0x0053ECB4, 0x0053ED3C, 0x0053ED74, 0x0053ED14, 0x0053ED58)
ASKED = {'kind': 0x0053F5E0, 'blinks': 0x0053F418, 'boomerang': 0x0053F768, 'flippers': 0x0053F9C8, 'bell': 0x00540230}
FILL_ARG, MAKE_INSTANCE, FLAG_BIT, NEW = 0x002C2C9C, 0x002C2D00, 0x00120B44, 0x0010BAB4
PLACE_PTR, ENGINE, EVENTS, HOLDER_PTR, VIEWS, SHAPES, RENDER = (0x00709DF8, 0x00712468, 0x0070B728, 0x0070BB80, 0x0070BBD8, 0x0070BCD0,
                                                              0x0070BC28)
VTABLES = (0x006E3098, 0x006E4984, 0x006E0754, 0x006E30C8, 0x006E49B4, 0x006DA434, 0x006E3038, 0x006E4A14, 0x006DD7E0, 0x006DD6F0, 0x006E6D18,
           0x006E58E0, 0x006E49E4, 0x006E3068, 0x006E8964, 0x006E6D78, 0x006DD7B0, 0x006E5910, 0x006DD750, 0x006DA464, 0x006DD720, 0x006DD810,
           0x006DD780, 0x006E6D48, 0x006D6870)
# Where each is: in him, his machine (m), his model (b), his +0x604 (g), or his things (s and its place); and its size
FIELDS = {'b0': ('p', 0x699, 1), 'b1': ('p', 0x6A5, 1), 'b2': ('p', 0x6B1, 1), 'wall': ('p', 0x5B0, 4), 'there': ('p', 0x6BC, 1),
          'held': ('p', 0x620, 4), 'size': ('p', 0x6D0, 4), 'high': ('p', 0x724, 4), 'looks': ('p', 0x71C, 4), 'angle': ('p', 0x3E8, 4),
          'x': ('p', 0x3D0, 4), 'y': ('p', 0x3D4, 4), 'z': ('p', 0x3D8, 4),
          'state': ('m', 0x42, 2), 'frames': ('m', 0x44, 4), 'm7f': ('m', 0x7F, 1), 'm80': ('m', 0x80, 1), 'item': ('m', 0x84, 1),
          'glasses': ('m', 0xC0, 1), 'c3': ('m', 0xC3, 1), 'c5': ('m', 0xC5, 1), 'c6': ('m', 0xC6, 1), 'lift': ('m', 0xAC, 4), 'share': ('m', 0xB4, 4),
          'motion': ('b', 0x52, 2), 'c8': ('b', 0xC8, 1), 'c9': ('b', 0xC9, 1),
          'nx': ('g', 0x32C, 4), 'ny': ('g', 0x330, 4), 'nz': ('g', 0x334, 4),
          'eaten0': (0x670, 0x1C, 1), 'eaten1': (0x674, 0x1C, 1), 'lamp': (0x65C, 0x2C, 1),
          'ox': ('h', 0x04, 4), 'oy': ('h', 0x08, 4), 'oz': ('h', 0x0C, 4), 'sx': ('h', 0x10, 4)}
FIELDS.update({'i%x' % i: ('p', 0x434 + 4 * i, 4) for i in range(0x2D)})   # the level of each of his items
ANIMATED = {0x64C: 0x1C, 0x654: 0x1C, 0x65C: 0x28, 0x664: 0x1C}
BEFORE_STATES = 0x00711198   # read as the row of state -1
BUDGET = 2_000_000_000


class LinkShownOps:
    def __init__(self, orig):
        self.orig, self.log = orig, None
        from unicorn import UC_HOOK_CODE
        for at in (SET_SHOWN, PLACE, STEP, WRITE, POSE) + JOINTS:
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._reached, None, at, at))

    # --- the calls in order ---
    def _reached(self, uc, pc, size, user):
        if self.log is None:
            return
        o = self.orig
        r0, r1 = o.reg(0), o.reg(1)
        if pc == SET_SHOWN:
            if r0 in self.sets:
                self.log.append('s%x=%x%s' % (r0, r1, self._now()))
        elif pc == PLACE:
            if r0 in self.sets:
                self.log.append('p%x' % r0)
        elif pc in (STEP, WRITE):
            if r0 in self.animators:
                self.log.append('%s%x' % ('n' if pc == STEP else 'w', r0))
        elif pc == POSE:
            self.log.append('a%s' % self._now())
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))
        else:
            self.log.append('j%x' % pc)

    @property
    def him(self):
        return self.orig.link_made.player

    def _at(self, of):
        u, p = self.orig.u32, self.him
        if of == 'p':
            return p
        if of == 'h':
            return u(p + 0x60C)
        return u(p + ({'m': 0x614, 'b': 0x600, 'g': 0x604}[of] if isinstance(of, str) else of))

    def _flat(self):
        u, stands = self.orig.u32, self.orig.u32(self.him + 0x604)
        return u(stands + 0x28) if stands else 0

    def _bodies(self):
        """His painting and the four bodies its picture is taken of."""
        u, flat = self.orig.u32, self._flat()
        return [u(flat + 8)] + [u(flat + 0x28 + 0x28 * i) for i in range(4)] if flat else [0] * 5

    def _shown(self, i):
        return '%x' % self.orig.u8(i + 0x30) if i else '-'

    def _now(self):
        """Of his models, his painting and his shadow, which are shown, whether his motions are held, and whether his pose is to be placed."""
        u, b, p = self.orig.u32, self.orig.u8, self.him
        m = u(p + 0x600)
        s = u(p + 0x60C) and u(u(p + 0x60C) + 0x1C)
        return '@' + ''.join(self._shown(i) for i in (u(m + 0x10), u(m + 0x14), self._bodies()[0])) + '%s%x%x' % (
            '%x' % b(s + 0xA1) if s else '-', b(m + 0xC8), u(u(m + 0x10) + 0x164) >> 30 & 1 if u(m + 0x10) else 0)

    def _slots(self):
        return [self.orig.u32(self.him + a) for a in range(0x630, 0x694, 4)]

    def _seen(self):
        o, p = self.orig, self.him
        u, b = o.u32, o.u8
        m = u(p + 0x600)
        out = ''.join(self._shown(i) for i in [u(m + 0x10), u(m + 0x14)] + self._bodies()) + ' '
        out += ''.join(self._shown(u(s + 4)) if s else '-' for s in self._slots())
        view, views, i = u(m + 0x30), u(VIEWS), u(m + 0x10)
        out += ' ' + ''.join('%x,' % b(u(i + 0x28) + k) for k in range((u(i + 0x2C) + 7) // 8)) if i else ''
        out += ' %x' % (u(view + 0x1C) != 0 if view else 0)
        if views:
            out += ',%x' % u(views + 0x18)
        out += ' ' + ','.join('%x' % v for v in (b(m + 0xC9), b(self._at('m') + 0xC0) if self._at('m') else 0))
        s = u(p + 0x60C) and u(u(p + 0x60C) + 0x1C)
        if s:
            out += ' %x,%x,' % (b(s + 0xA1), b(s + 0xA0)) + ','.join('%x' % v for v in struct.unpack('<6I', o.o.read(s + 0x88, 24)))
        lamp = u(p + 0x65C)
        if lamp:
            out += ' %x' % b(lamp + 0x2C)
        for i in range(3):
            f = FILTER + 0x40 * i
            out += ' ' + ','.join('%x' % v for v in (u(f + 0x10), u(f + 0x18), u(f + 0x1C), u(f + 0x20), b(f + 0x34), b(f + 0x35)))
        return out

    def _run(self, at, *args):
        """The call, in his heap, and what was asked."""
        o = self.orig
        u = o.u32
        self.sets, self.animators = set(), set()
        for off, s in zip(range(0x630, 0x694, 4), self._slots()):
            if s:
                self.sets |= {u(s + 4)} | {u(s + a) for a in range(0x1C, 0x2C, 4) if off in (0x630, 0x658)}
                if off in ANIMATED:
                    self.animators.add(u(s + ANIMATED[off]))
        self.sets.discard(0)
        self.log = []
        try:
            o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        finally:
            log, self.log = self.log, None
        return ' '.join(log)

    def _hide(self):
        o, u = self.orig, self.orig.u32
        o.call(MODEL_SHOWN, [u(self.him + 0x600), 0])
        o.call(PAINTING_SHOWN, [u(self.him + 0x604), 0])
        for s in self._slots():
            if s:
                o.call(SLOT_SHOWN, [s, 0])

    def _give(self, name, v):
        of, off, size = FIELDS[name]
        self.orig.o.write(self._at(of) + off, struct.pack('<I', v)[:size])

    def op(self, kind, rest):
        o = self.orig
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if verb == 'on':
            write(AT, bytes(0x400))
            write(BEFORE_STATES, b'\xFF' * 8)   # as the static initializer leaves them, which is not run here
            model = u(u(self._at('b') + 0x14) + 0x50)
            for at in [self._flat() + 0x28 + 0x28 * i for i in range(4)]:
                arg = OUT
                write(arg, bytes(0x40))
                o.call(FILL_ARG, [arg, model])
                put(at, o.course._in_heap(lambda: o.call(MAKE_INSTANCE, [arg], budget=BUDGET)))
            put(HOLDER_PTR, HOLDER)
            for i in range(3):
                put(HOLDER + 0x10 + 4 * i, FILTER + 0x40 * i)
            for s in self._slots():
                o.course._in_heap(lambda: o.call(u(u(s) + 8), [s], budget=BUDGET))
            o.links.log = []
            return nothing
        if verb == 'give':
            for i in range(0, len(w), 2):
                self._give(w[i], x(i + 1))
            return nothing
        if verb == 'bodies':
            for i in range(4):
                at = self._flat() + 0x28 + 0x28 * i
                if not x(0) >> i & 1:
                    put(at, 0)
            return nothing
        if verb == 'filter':
            f = FILTER + 0x40 * x(0)
            write(f + 0x34, bytes([0, x(1)]))
            for off, i in ((0x18, 2), (0x1C, 3), (0x10, 4), (0x14, 5)):
                put(f + off, x(i))
            return nothing
        if verb == 'holder':
            write(HOLDER + 0x5C, bytes([x(0)]))
            for off, i, k in ((0x14, 1, 1), (0x18, 2, 2), (0x1C, 3, 1)):
                put(HOLDER + off, FILTER + 0x40 * k if x(i) else 0)
            return nothing
        if verb == 'world':
            write(u(PLACE_PTR) + 0x18, bytes([x(0)]))
            put(u(PLACE_PTR) + 0x1C, x(1))
            return nothing
        if verb == 'engine':
            write(u(ENGINE) + 0x25, bytes([x(0)]))
            return nothing
        if verb == 'flag':
            bit = o.call(FLAG_BIT, [0xFA])
            at = u(EVENTS) + 0x48 + 4 * (bit >> 5)
            put(at, u(at) & ~(1 << (bit & 31)) | x(0) << (bit & 31))
            return nothing
        if verb == 'event':
            put(u(EVENTS) + 0x44, x(0))
            return nothing
        if verb == 'action':
            action = u(self._at('m') + 0x48)
            put(action, VTABLES[x(0)])
            put(action + 0x168, x(1))
            return nothing
        if verb == 'place':
            put(self.him + 0x630 + 4 * x(0), u(self.him + 0x630 + 4 * x(1)))
            return nothing
        if verb == 'gone':
            p = self.him
            things = {'place': PLACE_PTR, 'engine': ENGINE, 'events': EVENTS, 'holder': HOLDER_PTR, 'views': VIEWS, 'shapes': SHAPES,
                      'filter': HOLDER + 0x10, 'model': p + 0x600, 'stands': p + 0x604, 'shadow': p + 0x60C, 'machine': p + 0x614}
            if w[0] == 'flat':
                at = self._at('g') + 0x28
            elif w[0] == 'painting':
                at = self._flat() + 8
            elif w[0] in ('instance', 'second', 'view'):
                at = self._at('b') + {'instance': 0x10, 'second': 0x14, 'view': 0x30}[w[0]]
            elif w[0] == 'shape':
                at = u(p + 0x60C) + 0x1C
            elif w[0] == 'action':
                at = self._at('m') + 0x48
            elif w[0] == 'owner':
                at = self._at('m') + 0x10
            elif w[0] == 'slot':
                at = p + 0x630 + 4 * x(1)
            elif w[0] == 'set':
                at = u(p + 0x630 + 4 * x(1)) + 4
            elif w[0] == 'skeleton':
                at = u(self._at('b') + 0x10) + 0x24
            else:
                at = things[w[0]]
            put(at, 0)
            return nothing
        if verb in ('ready', 'step'):
            log = self._run(READY, self.him)
            answer = log + ';' + self._seen()
            o.links.log = []   # what his motions play: test_link_motion.py compares it
            if verb == 'step':
                return answer, [], False
            m = self._at('b')
            body = o.link_body
            lines = [body._instance(u(m + a)) for a in (0x10, 0x14)]
            lines += [body._animator(u(m + a)) for a in (*range(0x18, 0x30, 4), 0x4C, 0x6C)]
            lines += [body._instance(i) for i in sorted(self.sets)] + [body._animator(a) for a in sorted(self.animators)]
            lines += [body._instance(i) for i in self._bodies()]
            return ';'.join([answer] + lines), o.life._state('')[1] + [u(self.him + 0x2C8)], False
        if verb == 'seen':
            self._hide()
            answer = self._run(SHOW, self.him) + ';' + self._seen()
            lamp = u(self.him + 0x65C)
            return answer + (';' + o.link_body._instance(u(lamp + 4)) + ';' + o.link_body._animator(u(lamp + 0x28)) if lamp else ''), [], False
        if verb == 'each':
            out = []

            def go(i):
                if i == len(w):
                    self._hide()
                    self._run(SHOW, self.him)
                    out.append(self._seen())
                    return
                for v in range(x(i + 1), x(i + 2) + 1):
                    self._give(w[i], v)
                    go(i + 3)
            go(0)
            return '/'.join(out), [], False
        if verb == 'second':
            self._run(SECOND, self.him, x(0))
            return self._seen(), [], False
        if verb == 'fade':
            self._run(FADE, u(HOLDER_PTR), x(0))
            return self._seen(), [], False
        if verb == 'slope':
            write(NORMAL + 8, struct.pack('<3I', x(0), x(1), x(2)))
            return '%x' % o.call(SLOPE, [NORMAL]), [], False
        if verb == 'flags':
            states = u(u(self._at('b') + 0x10) + 0x20)
            for i in range(u(states + 4)):
                write(u(states) + 0x154 * i, struct.pack('<H', x(0)))
            return nothing
        if verb == 'mesh':
            i = u(self._at('b') + 0x10 + 4 * x(0))
            o.call(MESH, [i, x(1), x(2)])
            return o.link_body.anim._model(i), [], False
        if verb == 'shadow':
            o.call(SHADOW, [u(self.him + 0x60C), x(0)])
            shown = o.call(IS_SHOWN, [u(self.him + 0x60C)])
            return '%x' % shown + o.link_made._shadow_place(), [], False
        if verb == 'list':
            o.call(SET_KIND, [u(self.him + 0x60C), x(0)])
            return nothing
        if verb == 'is':
            return '%x' % o.call(ASKED[w[0]], [self._at('m')]), [], False
        if verb == 'under':
            self._run(UNDER, self._at('m'), OUT)
            return ','.join('%x' % v for v in struct.unpack('<3I', o.o.read(OUT, 12))), [], False
        if verb == 'joints':
            return ';'.join(','.join('%x' % v for v in struct.unpack('<12I', o.o.read(o.call(at, [self._at('b')]), 48))) for at in JOINTS), [], False
        raise ValueError(verb)
