"""What the render task's calc does after the drawing (docs/render-task.md, "The calc"): the effects' links and step, the shadows,
the views that follow an instance, and the menus' input; calc_input_ops.h is our side. The ops run after the whole start, on
the objects it makes, with menus, buttons, views and effects of the test's own. Every value is hexadecimal, a float its bits.

  'rkion'             from now on 0x003F8250, 0x003524B0 and 0x00352034 are answered on both sides and noted
  'rkinode f m w g'   the only open menu: its flags (+0x18), +0x68, its wrapper, and a cursor when g is 1; no inputs
  'rkiin b s l f st nx p o w h m...'   an input more: its two masks, level, flags, its node's state and the next (p 2: no node), a
                     pane (p 1) with its origin byte, size and the first two rows of its matrix
  'rkicur c cr r rr sc sr x y f'   the cursor's bytes and halfwords
  'rkipad w t r p x y h c'   wrapper w: pressed, repeated, pointer flags, pointer, held, following its controller (1) or none
  'rkistate a b n'    the stack's +0xA4 and +0xA5, and its count
  'rkistep'           0x00166720; 'rkicalc': 0x004AB57C; 'rkifollow i': 0x0019ADE8; 'rkimove': 0x001684B8 with wrapper 0
  'rkiset k a b'      rel: wrapper a's count b; m22: the engine's; game: 0x0070B728 none (0), nothing busy (1), busy (2); link: none (0) or in
                     state b; fader: task a's +0x1E9 is b; flist: the fader list's count
                     menu: none (0) or the test's own on top of the stack; ctl: how many controllers there are
  'rkdraw w l s'     the shadows' first draw: 0x00130B74 (w 1) or 0x001310F4 (0), with the lock or not, its slot left as it is (0), out
                     of every list but naming the first (1), or in it and naming none (2)
  'rkvn n'           0x002C329C with the last view in the list n times
  'rkcalc f'         the start's own render task's calc (its slot +0x58) with its flags f: whether the screen is covered, the menus' stack,
                     the wrappers, the frame counts of the effects, the planes and the draws
  'rkgive a b f'     the shadows of each kind counted, and the last view's flags, for the calc to step; 'rkseen': the view's flags
  'rkwork'           what the frame's other steps left: each button of the system's message window, its machine's frames and state;
                     and both of the culling holder's halves, their four bytes and the calc each was done in
  'rkiwrap w h x y'   wrapper w's held buttons and left stick
  'rksh a b c r'      the shadows of each kind counted, +0x151, ready, then 0x001B9410
  'rkscol n a b'      the third color list's count and first two
  'rkv f t x y z i s r0 r1 r2 r3'   one view in the holder's list, flags, turn, offset, with the first plane as its instance (i), +0x164,
                     its rectangle (none when r0 is '-'), then 0x002C329C; 'rkvm m...': that plane's +0x104
  'rkeset i g r n x y z'   effect set i put first in group g's list: its file, its record, where it is
  'rkerec i v'        record i's +0x0C of the first file; 'rkecap p n': pool p's room; 'rkeuse g v': group g's flag
  'rkestep a b c d h w'   the singleton at 0x00712588's +0x16, the engine's +0x22, the holder's +0xA0 and +0xA1, 0x0070A524 and how many
                     words each set draws, then 0x002E3DF4; 'rkeclear': no sets
  'rkl o l f v...'    +0x298, objects in the list, the ring's first place, each slot's count, then 0x004C8F04
"""
import struct

import arm_original

OPS = ('rkion', 'rkinode', 'rkiin', 'rkicur', 'rkipad', 'rkistate', 'rkistep', 'rkicalc', 'rkifollow', 'rkimove', 'rkiset', 'rkiwrap', 'rksh', 'rkscol',
       'rkv', 'rkvm', 'rkeset', 'rkerec', 'rkecap', 'rkeuse', 'rkestep', 'rkeclear', 'rkl', 'rkdraw', 'rkvn', 'rkcalc', 'rkgive', 'rkseen', 'rkwork')
INPUT, STACK, ENGINE, FADERS, GAME, LINK = 0x007124F0, 0x0070B850, 0x00712468, 0x00712450, 0x0070B728, 0x0070FB60
HOLDER, POOLS, SHADOWS, VIEWS, RENDER, ASSETS, BUSY, HOLD = (0x0070A518, 0x0070A500, 0x0070BCD0, 0x0070BBD8, 0x0070B960, 0x0070BC60,
                                                             0x00712588, 0x0070A524)
WINDOW, CULLING = 0x00714248, 0x0070B928   # the system's message window's holder, the culling holder
AT = arm_original.HEAP + 0x1FA000
NODE, CURSOR, INPUTS, NODES, PANES, OTHER, VIEW, LINKS = AT, AT + 0x100, AT + 0x200, AT + 0x600, AT + 0x1000, AT + 0x2000, AT + 0x2400, AT + 0x3000
DRAW, LINK_STEP, LINK_PLACE = 0x003F8250, 0x003524B0, 0x00352034


def hx(*v):
    return ','.join('%x' % (x & 0xFFFFFFFF) for x in v)


class InputOps:
    def __init__(self, render):
        self.render = render
        self.log, self.inputs, self.each = [], 0, 1

    def _stand_in(self, uc, pc, size, user):
        from unicorn import arm_const as A
        o, w = self.render.orig, self.render._words
        r = [uc.reg_read(getattr(A, 'UC_ARM_REG_R%d' % i)) for i in range(4)]
        answer = 0
        if pc == DRAW:
            block = o.u32(o.u32(HOLDER) + 0x94 + 4 * o.u32(o.u32(HOLDER) + 0x9C))
            number = (r[2] - o.u32(self._system() + 0x14)) // 0x288
            self.log.append('D' + hx((r[1] - block) // 4, number, r[3]))
            answer = r[1] + 4 * self.each
            if self.each < 0x100:
                o.o.write(r[1], struct.pack('<%dI' % self.each, *[number + 1] * self.each))
        elif pc == LINK_STEP:
            self.log.append('s' + hx((r[0] - LINKS) // 0x10))
        else:
            self.log.append('p' + hx(r[0], (r[1] - LINKS - 0x400) // 8) + ',' + w(r[2], 4))
        uc.reg_write(A.UC_ARM_REG_R0, answer)
        uc.reg_write(A.UC_ARM_REG_PC, uc.reg_read(A.UC_ARM_REG_LR))

    def _system(self):
        return self.render.orig.u32(self.render.orig.u32(HOLDER) + 0x10)

    def _place(self, at):
        """A command pointer as its word in the block it is in, the second block's from 0x100000: what an old one was left at."""
        u = self.render.orig.u32
        for k in range(2):
            word = (at - u(u(HOLDER) + 0x94 + 4 * k)) // 4
            if at and 0 <= word < 0x20000:
                return k << 20 | word
        return 0xFFFFFFFF

    def _took(self):
        out, self.log = ''.join(';' + e for e in self.log), []
        return out

    def _drawn(self):
        o, u = self.render.orig, self.render.orig.u32
        head, draws = u(RENDER) + 0x288C, [u(u(SHADOWS) + 0x140 + 4 * k) for k in range(4)]
        out = '/' + hx(u(head + 8)) + ',' + hx(*[o.u8(d + 0x95) for d in draws])
        node = u(head + 4)
        while node != head:
            out += ',' + hx(draws.index(node - 4) if node - 4 in draws else 9)
            node = u(node + 4)
        for at in (0x138, 0x13C):   # the two planes
            plane = u(u(SHADOWS) + at)
            out += '/' + o.resload.pose.placed(plane)
        return out

    def _views(self, count):
        o, u, w = self.render.orig, self.render.orig.u32, self.render._words
        head = u(VIEWS) + 0x10
        nodes = [VIEW + 0x1A0 + 0x10 * k for k in range(count)]
        ring = [head] + nodes + [head]
        for k in range(count + 1):
            o.put(ring[k] + 4, ring[k + 1])
            o.put(ring[k + 1], ring[k])
        for n in nodes:
            o.put(n + 8, VIEW)
        o.put(head + 8, count)
        o.call(0x002C329C, [u(VIEWS)])
        return hx(u(VIEW + 0x188)) + ',' + w(VIEW + 0x9C, 12) + ',' + w(VIEW + 0xD0, 21) + ',' + w(VIEW + 0x124, 16)

    def _menu(self):
        o, w, s = self.render.orig, self.render._words, self.render.orig.u32(STACK)
        out = w(s + 0x10, 2) + ',' + hx(o.u8(s + 0xA4), o.u8(s + 0xA5), o.u32(CURSOR + 8))
        for i in range(self.inputs):
            p = INPUTS + 0x20 * i
            out += '/' + hx(o.u32(p + 0x14) >> 16, o.u32(p + 8))
        return out

    def _wrappers(self):
        o, w, s = self.render.orig, self.render._words, self.render.orig.u32(INPUT)
        out = hx(o.u8(s + 0x670))
        for i in range(4):
            p = s + 0x10 + 0x190 * i
            out += '/' + hx(o.u32(s + 0x650 + 4 * i), o.u32(p + 0x140) != 0, o.u32(p + 0x11C), o.u32(p + 0x1C)) + ',' + w(p + 0x128, 4)
        return out

    def op(self, kind, words):
        o, w = self.render.orig, self.render._words
        put, u, write = o.put, o.u32, o.o.write
        x = [0 if v == '-' else int(v, 16) for v in words] if kind != 'rkiset' else []
        half = lambda v: v & 0xFFFF
        if kind == 'rkion':
            from unicorn import UC_HOOK_CODE
            for a in (DRAW, LINK_STEP, LINK_PLACE):
                o.until.add(a)
                o.uc.hook_add(UC_HOOK_CODE, self._stand_in, None, a, a)
        elif kind == 'rkinode':
            self.inputs = 0
            write(NODE, bytes(0x80))
            put(NODE, 0x006EB32C)
            put(NODE + 0x18, x[0])
            for i, v in enumerate((NODE + 0x58, NODE + 0x58, 0, 0x18, x[1], CURSOR if x[3] else 0, x[2])):
                put(NODE + 0x58 + 4 * i, v)
            put(u(u(STACK) + 0x20), NODE)
            put(u(STACK) + 0x18, 1)
        elif kind == 'rkiin':
            i = self.inputs
            self.inputs += 1
            p, n, q, head = INPUTS + 0x20 * i, NODES + 0x20 * i, PANES + 0x80 * i, NODE + 0x58
            write(n, bytes(0xD) + bytes([x[4], x[5]]))
            last = u(head)
            write(p, struct.pack('<5IbxHII', 0 if x[6] == 2 else n, q if x[6] == 1 else 0, 0, x[0], x[1],
                                 x[2] - 256 if x[2] > 127 else x[2], x[3], last, head))
            put(last + 4, p + 0x18)
            put(head, p + 0x18)
            put(head + 8, i + 1)
            write(q, bytes(0x3C) + struct.pack('<II3xB', x[8], x[9], x[7]) + struct.pack('<12I', *x[10:18], 0, 0, 0x3F800000, 0))
        elif kind == 'rkicur':
            write(CURSOR, bytes(x[:4]) + struct.pack('<4HB', half(x[4]), half(x[5]), half(x[6]), half(x[7]), x[8]))
        elif kind == 'rkipad':
            b = u(INPUT) + 0x20 + 0x190 * x[0]
            put(b, x[1])
            put(b + 8, x[2])
            put(b + 0xC, x[3])
            write(b + 0x110, struct.pack('<2I', x[4], x[5]))
            put(b + 0x10C, x[6])
            put(b + 0x130, self._controller() if x[7] else 0)
        elif kind == 'rkistate':
            write(u(STACK) + 0xA4, bytes(x[:2]))
            put(u(STACK) + 0x18, x[2])
        elif kind == 'rkistep':
            o.call(0x00166720, [u(STACK)])
            return self._menu()
        elif kind == 'rkicalc':
            o.call(0x004AB57C, [OTHER])
            return self._menu() + '|' + self._wrappers()
        elif kind == 'rkifollow':
            o.call(0x0019ADE8, [u(INPUT), x[0]])
            return self._wrappers() + '|' + hx(o.u8(u(STACK) + 0xA5))
        elif kind == 'rkimove':
            return hx(o.call(0x001684B8, [CURSOR, u(INPUT) + 0x20]), u(CURSOR + 8))
        elif kind == 'rkiset':
            a, b = [int(v, 16) for v in words[1:3]]
            if words[0] == 'rel':
                put(u(INPUT) + 0x650 + 4 * a, b)
            elif words[0] == 'm22':
                write(u(ENGINE) + 0x22, bytes([a]))
            elif words[0] == 'game':
                put(OTHER + 0x44, NODE if a == 2 else 0)
                put(GAME, OTHER if a else 0)
            elif words[0] == 'link':
                put(OTHER + 0x114, OTHER + 0x180)
                write(OTHER + 0x1C2, struct.pack('<H', b & 0xFFFF))
                put(LINK, OTHER + 0x100 if a else 0)
            elif words[0] == 'menu':
                put(u(u(STACK) + 0x20), NODE if a else 0)
            elif words[0] == 'ctl':
                put(u(0x00714EE8) + 0xD0, a)
            elif words[0] == 'fader':
                write(u(u(FADERS) + 0x10 + 4 * a) + 0x1E9, bytes([b]))
            else:
                put(u(FADERS) + 0x54, a)
        elif kind == 'rkiwrap':
            b = u(INPUT) + 0x20 + 0x190 * x[0]
            put(b + 0x10C, x[1])
            write(b + 0x118, struct.pack('<2I', x[2], x[3]))
        elif kind == 'rksh':
            s = u(SHADOWS)
            put(s + 0x120, x[0])
            put(s + 0x130, x[1])
            write(s + 0x150, bytes([x[3], x[2]]))
            o.call(0x001B9410, [s])
            out = self._took()
            for k in range(2):
                m = u(s + 0x138 + 4 * k)
                out += '/' + hx(u(m + 0x164), o.u8(m + 0x30), u(u(u(m + 0x20)) + 0x50)) + ',' + w(m + 0x80, 12)
            return out + self._drawn()
        elif kind == 'rkdraw':
            draw, first, lock = u(u(SHADOWS) + 0x140), u(RENDER) + 0x288C, u(RENDER) + 0x2BBC
            if x[2]:
                put(draw + 0x10, first if x[2] == 1 else 0)
            put(lock + 4, 0x77)
            o.call(0x00130B74 if x[0] else 0x001310F4, [u(RENDER), draw, x[1]])
            out = hx(u(lock + 4) != 0x77, u(draw + 0x10) == first, u(draw + 0x10) == 0) + self._drawn()
            put(lock + 4, 0)
            if x[2] == 2:
                put(draw + 0x10, first)
            return out
        elif kind == 'rkscol':
            c = u(ASSETS) + 0x7AC0
            put(c + 0x10, x[0])
            put(u(c + 0x14), x[1])
            put(u(c + 0x14) + 4, x[2])
        elif kind == 'rkvm':
            write(u(u(SHADOWS) + 0x138) + 0x104, struct.pack('<12I', *x))
        elif kind == 'rkv':
            rect = VIEW + 0x1E0
            write(VIEW, bytes(0x18C))
            put(VIEW + 0x98, 0 if words[7] == '-' else rect)
            write(rect + 4, struct.pack('<4I', *(x[7:11] + [0] * 4)[:4]))
            put(VIEW + 0xCC, 0x006F5108)
            put(VIEW + 0x164, x[6])
            put(VIEW + 0x168, x[1])
            write(VIEW + 0x16C, struct.pack('<3I', *x[2:5]))
            put(VIEW + 0x184, u(u(SHADOWS) + 0x138) if x[5] else 0)
            put(VIEW + 0x188, x[0])
            return self._views(1)
        elif kind == 'rkcalc':
            t, s, k = u(0x00712F70), u(STACK), u(SHADOWS)
            put(t + 0x214, x[0])
            o.call(u(u(t) + 0x58), [t])
            return (hx(o.u8(t + 0x210), u(s + 0x18), o.u8(s + 0xA4), o.u8(s + 0xA5), u(u(HOLDER) + 0x18), u(u(HOLDER) + 0x9C),
                       *[o.u8(u(k + 0x138 + 4 * i) + 0x30) for i in range(2)]) + ',' + w(s + 0x10, 2) + '|' + self._wrappers() + self._drawn())
        elif kind == 'rkgive':
            put(u(SHADOWS) + 0x120, x[0])
            put(u(SHADOWS) + 0x130, x[1])
            put(VIEW + 0x188, x[2])
        elif kind == 'rkseen':
            return hx(u(VIEW + 0x188)) + self._took()
        elif kind == 'rkwork':
            window, holder, b = u(u(WINDOW) + 0x14), u(CULLING), lambda a: o.o.read(a, 1)[0]
            buttons = [u(window + 0x13C + 4 * i) for i in range(4)]
            out = ''.join(('%x,%x' % (u(n + 0x38), b(n + 0x3C)) if n else '-') + ';' for n in buttons)
            for half in (holder + 0x10, holder + 0x10 + 0x5C1C):
                out += ''.join('%x,' % v for v in [b(half + at) for at in (0x7C, 0x7D, 0x1608, 0x1609)] + [u(half + 0x5C18)])
            return out
        elif kind == 'rkvn':
            return self._views(x[0])
        elif kind == 'rkeset':
            p = u(self._system() + 0x14) + 0x288 * x[0]
            head = self._system() + 0x120 + 4 * x[1]
            put(p + 0x190, x[2])
            put(p + 0x194, x[3])
            put(p + 0x198, (x[7] if len(x) > 7 else x[1]) | 0xAB00)
            for k in range(3):
                put(p + 0x1A8 + 0x10 * k, x[4 + k])
            put(p + 0x278, u(head))
            put(head, p)
        elif kind == 'rkeclear':
            write(self._system() + 0x120, bytes(0x100))
        elif kind == 'rkerec':
            put(u(u(u(self._system() + 0xC)) + 0x18) + 0x3C * x[0] + 0xC, x[1])
        elif kind == 'rkecap':
            put(u(HOLDER) + 0xA4 + 0x14 * x[0] + 4, x[1])
        elif kind == 'rkeuse':
            write(u(HOLDER) + 0x34 + 8 * x[0] + 4, bytes([x[1]]))
        elif kind == 'rkestep':
            h, s = u(HOLDER), self._system()
            write(u(BUSY) + 0x16, bytes([x[0]]))
            write(u(ENGINE) + 0x22, bytes([x[1]]))
            write(h + 0xA0, bytes(x[2:4]))
            put(HOLD, x[4])
            self.each = x[5]
            counters = (0x460, 0x464, 0x468, 0x46C, 0x470, 0x478, 0x47C, 0x480, 0x488, 0x48C, 0x4E0)
            for a in counters:
                put(s + a, 0x55)
            for k in range(2):
                write(u(h + 0x94 + 4 * k), bytes(0x400))
            o.call(0x002E3DF4, [h])
            write(u(ENGINE) + 0x22, b'\0')
            block = u(h + 0x94 + 4 * u(h + 0x9C))
            out = self._took() + '/' + hx(u(h + 0x18), u(h + 0x9C), *[u(s + a) for a in counters])
            for k in range(4):
                p = h + 0xA4 + 0x14 * k
                out += '/' + hx(u(p), self._place(u(p + 0xC)), u(p + 0x10))
            return out + '/' + w(block, 0x80)
        elif kind == 'rkl':
            s = u(POOLS)
            head = s + 0x3C
            nodes = [LINKS + 0x200 + 0x10 * k for k in range(x[1])]
            ring = [head] + nodes + [head]
            for k in range(1, len(ring) - 1):
                put(ring[k], ring[k - 1])
                put(ring[k] + 4, ring[k + 1])
                put(ring[k] + 8, LINKS + 0x10 * (k - 1))
            put(head, ring[-2])
            put(head + 4, ring[1])
            put(head + 8, x[1])
            count = len(x) - 3
            for k in range(0x18):
                put(s + 0x58 + 0x18 * k, 0)   # left as the heap had it by the maker, and every one is printed
            for k, v in enumerate(x[3:]):
                place = (x[2] + k) % 0x18
                write(s + 0x58 + 0x18 * place, struct.pack('<6I', 0x70 + k, LINKS + 0x400 + 8 * k, 0x3F800000 + k, 0x40000000, 0, 0x3F800000))
                put(LINKS + 0x404 + 8 * k, v)
            put(s + 0x50, x[2])
            put(s + 0x54, count)
            write(s + 0x298, bytes([x[0]]))
            o.call(0x004C8F04, [s])
            out = self._took() + '/' + hx(u(s + 0x50), u(s + 0x54)) + ',' + hx(*[u(s + 0x58 + 0x18 * k) for k in range(0x18) if k < 0x18 and u(s + 0x54)])
            put(head, head)
            put(head + 4, head)
            put(head + 8, 0)
            put(s + 0x54, 0)
            write(s + 0x298, b'\0')
            write(s + 0x58, bytes(0x240))
            return out
        return '-'

    def _controller(self):
        o = self.render.orig
        return o.u32(o.u32(o.u32(0x00714EE8) + 0xD8))
