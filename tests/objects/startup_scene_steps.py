"""The steps around the scene's drawing (docs/startup-world.md, "The lists recorded once") on the original's side of
startup_run.py; scene_steps_ops.h is our side. Every value is a hexadecimal word, a float its bits.

  'lyviews p s ...'     views in the list of the holder at 0x0070BBD8, each noted as it is told: to clear itself, and to draw,
                        when it writes p pairs of words and, with s 1, calls a list and writes one pair more
  'lyfog f d r g b k'   the first camera set's fog: on, turned, its color, +0x524; its table filled
  'lywords i n'         n words in the framework's i'th pair (+0x16C)
  'lyput what v ...'    commands (the holder's list taken away), pool (the count at +0x207C), pool1 (at +0x1870), list i n (the
                        count of the i'th list at +0x288C), flag i v (+0x2C18), direct i v (stereo set i's +0x2C8), skip
                        (0x0070B968), rs, holder (0: none), viewport k (the one drawn over: 0 none, 1 the top's, 2 the bottom's),
                        near and far (+0x2C10, +0x2C14), nolist k (the fixed commands or the state's gone), bare (the viewport's own gone), used i v (the i'th plain camera set's +0x2C8), depth (the last screen's), light (0: none)
  'lyeye s e w*12'      the view of eye e of stereo set s
  'lycam i w*12'        the view of the i'th plain set's camera; the direct one's its negative
  'lyproj i e w*16'     stereo set i's projection of eye e, to be made again; with i 3 to 5 the plain set's direct one
  'lyplay k n'          layer k drawn for screen n: 0x001321B8, 0x001326D8, 0x00132784; the block, what was chosen, the frustum
  'lypick n k'          0x0012FC20 for screen n and layer k; what was chosen
  'lyview i'            0x00130C1C with what was chosen, at the i'th recorded list's cursor; the list's object after it
  'lyunder i u f p n'   an eye's picture to be laid under the world, or with u 0 not: flags f, its picture at p, n bytes; u 2: none
  'lydraw n'            0x002C30E8 for screen n: the block, the count at +0x207C, +0x524
  'lylayer k'           a layer recorded: 0x0013066C, 0x00130AA0, 0x0013117C
  'lymeshes k'          0x001309A4 with that kind, at the cursor of the first recorded list
  'lyturn n'            0x0016B6A4 with the light table's +0x48 set: that and what it may write
  'lychoose k'          0x00130334
"""
import struct

import arm_original

OPS = ('lyviews', 'lyfog', 'lywords', 'lyput', 'lyeye', 'lydraw', 'lylayer', 'lychoose', 'lymeshes', 'lyturn', 'lycam', 'lyproj', 'lyplay', 'lypick', 'lyview', 'lyunder')
FRAMEWORK, RENDER, HOLDER, LIGHTS, SKIP = 0x00714FA8, 0x0070B960, 0x0070BBD8, 0x0070BB18, 0x0070B968
AT = arm_original.HEAP + 0x1E1000   # the views' vtable, then the views
SLOT_CLEAR, SLOT_DRAW = 26, 27      # arm_original's stub slots
BX_LR = 0xE12FFF1E
DRAWS = (0x001321B8, 0x001326D8, 0x00132784)
TASK_RENDER, LAST_SCREEN = 0x00712F70, 0x0079DF64
COLORS = 0x005A3A28                 # the static initializer of sead's colors
LAYERS = (0x0013066C, 0x00130AA0, 0x0013117C)
TURNED = (0x18, 0x1C, 0x24, 0x38, 0x3C, 0x44)   # what 0x0016B6A4 may write


class SceneStepsOps:
    def __init__(self, orig):
        self.o = orig

    def _views(self, each):
        from unicorn import UC_HOOK_CODE
        o = self.o
        head = o.u32(HOLDER) + 0x10
        number = lambda: (o.reg(0) - AT - 0x40) // 0x40

        def draw(uc, pc, size, user):
            i, c = number(), o.reg(1)
            pairs, call = each[i]
            u = o.u32
            o.calls.append('draw:%x' % i)

            def put(n):
                at = u(c)
                o.o.write(at, b''.join(struct.pack('<2I', 0x100 * i + j, 0x000F0000 | j) for j in range(n)))
                o.put(c, at + 8 * n)
            put(pairs)
            if call:   # as 0x002C30E8 does itself: zeros to a multiple of 16 bytes, the call, the piece's length
                while (u(c) - u(c + 8) + 0x18) & 0xF:
                    o.put(u(c), 0)
                    o.put(c, u(c) + 4)
                at = u(c)
                o.o.write(at, struct.pack('<6I', 0x40 >> 3, 0x804F0238, 0, (0x20000000 + 0x1000 * i) >> 3, self._physical(at + 0x18) >> 3, 1))
                if u(c + 0xC):
                    o.put(u(c + 0xC), (at + 0x18 - u(c + 8)) >> 3)
                o.put(c + 0xC, at + 8), o.put(c, at + 0x18), o.put(c + 8, at + 0x18)
                if not u(c + 0x10):
                    o.put(c + 0x10, at + 0x18 - u(c + 4))
                put(1)
        for slot, at, note in ((SLOT_CLEAR, 0x10, lambda uc, pc, size, user: o.calls.append('clear:%x,%x' % (number(), o.reg(1)))),
                               (SLOT_DRAW, 0x14, draw)):
            stub = o.o.stub([BX_LR], slot=slot)
            o.uc.hook_add(UC_HOOK_CODE, note, None, stub, stub)
            o.put(AT + at, stub)
        at = [head] + [AT + 0x50 + 0x40 * i for i in range(len(each))]
        for i in range(len(each)):
            o.put(AT + 0x40 + 0x40 * i, AT)
            o.put(at[i + 1] + 8, AT + 0x40 + 0x40 * i)
        for i, a in enumerate(at):
            o.put(a, at[i - 1])
            o.put(a + 4, at[(i + 1) % len(at)])
        o.put(head + 8, len(each))

    def _physical(self, at):
        """0x00601918's answer for an address in the FCRAM the test's blocks are in."""
        return at + 0x0C000000 if 0x14000000 <= at < 0x1C000000 else at

    def _put(self, what, v):
        o, u = self.o, self.o.u32
        rs = u(RENDER)
        if what == 'flag':
            o.o.write(rs + 0x2C18 + v[0], bytes([v[1]]))
        elif what == 'list':
            o.put(rs + 0x288C + 0xC * v[0] + 8, v[1])
        elif what == 'viewport':
            task = u(TASK_RENDER)
            o.put(task + 0x1B8, u(task + 0x1AC + 4 * v[0]) if v[0] else 0)
        elif what == 'nolist':
            o.put(rs + 0x2BFC + 8 * v[0], 0)
        elif what == 'bare':
            o.put(u(u(TASK_RENDER) + 0x1B8) + 0x18, 0)
        elif what == 'used':
            o.put(u(rs + 0x28DC + 4 * v[0]) + 0x2C8, v[1])
        elif what == 'direct':
            o.put(u(rs + 0x28D0 + 4 * v[0]) + 0x2C8, v[1])
        else:
            o.put({'commands': u(HOLDER) + 0x20, 'pool': rs + 0x207C, 'pool1': rs + 0x1870, 'skip': SKIP, 'rs': RENDER,
                   'near': rs + 0x2C10, 'far': rs + 0x2C14, 'depth': LAST_SCREEN + 0x34, 'light': LIGHTS, 'task': TASK_RENDER,
                   'holder': HOLDER}[what], v[0])

    def _chosen(self):
        """What the singleton keeps of the layer worked on, and the lights' answer."""
        o, u = self.o, self.o.u32
        rs = u(RENDER)
        view = [(i, u(rs + 0x20) - u(rs + 0x28D0 + 4 * i)) for i in range(3)]
        out = '%x,%s,%s' % (u(rs + 0x14), o.o.read(rs + 0x18, 4).hex(), '-' if u(rs + 0x1C) == 0 else 'last')
        out += ',' + (':'.join('%x' % x for x in next(((i, d) for i, d in view if 0 <= d < 0x80C), ())) or '-')
        out += ',%x,%s' % (u(rs + 0x24) - u(LIGHTS) if u(rs + 0x24) else 0, o.o.read(rs + 0x28, 8).hex())
        for at in (0x2888, 0x28C8):
            out += ',%x' % (u(rs + at) - rs if u(rs + at) else 0)
        held = [i for i in range(3) if u(rs + 0x40 + 4 * i) == u(rs + 0x4C)]
        return out + ',%s,%x' % (held, o.u8(u(LIGHTS) + 0xFAB) if u(LIGHTS) else 0)

    def _drawn(self):
        """What the last draw drew with: its camera set, the camera and projection in it, and the frustum."""
        o, u = self.o, self.o.u32
        rs = u(RENDER)
        sets = [u(rs + 0x28D0 + 4 * i) for i in range(6)]
        s = u(rs + 0x28E8)
        inside = lambda p: '-' if not p else 'f' if p == rs + 0x2A00 else '%x' % (p - s)
        view = u(rs + 0x20)
        plain = [(i, view - sets[i]) for i in (3, 4, 5) if 0 <= view - sets[i] < 0x528]
        # The matrix a projection is finished from holds the plain NaN in ours, whatever sign the original's got (projection_math.cpp's
        # store_matrix); the finished one, which the shaders get, is compared as it is.
        words = struct.unpack('<38I', o.o.read(rs + 0x2A08, 0x80) + o.o.read(rs + 0x2A94, 0x18))
        words = [0x7FC00000 if i < 16 and w & 0x7FFFFFFF > 0x7F800000 else w for i, w in enumerate(words)]
        return '%s,%s,%s,%s,%s,%s;%s' % (
            sets.index(s) if s else '-', inside(u(rs + 0x29F8)), inside(u(rs + 0x29FC)), o.o.read(rs + 0x2A04, 2).hex(),
            ':'.join('%x' % x for x in plain[0]) if plain else '-', '%x' % u(LAST_SCREEN + 0x34),
            ','.join('%x' % w for w in words))

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        named = kind == 'lyput'
        v = [int(w, 16) for w in (words[1:] if named else words)]
        rs, draws = u(RENDER), o.frame_draw
        first = u(rs + 0x28D0) if rs else 0
        out = '-'
        if kind == 'lyviews':
            self._views(list(zip(v[::2], v[1::2])))
        elif kind == 'lyfog':
            o.o.write(first + 0x2CC, bytes(v[:5]))
            o.o.write(first + 0x2D4, bytes((7 * i + 3) & 0xFF for i in range(0x210)))
            o.o.write(first + 0x524, bytes(v[5:6]))
        elif kind == 'lywords':
            pair = u(FRAMEWORK) + 0x16C + 12 * v[0]
            o.put(pair, v[1])
            for j in range(v[1]):
                o.put(u(pair + 8) + 4 * j, 0x1000 * (v[0] + 1) + j)
        elif named:
            self._put(words[0], v)
        elif kind == 'lyeye':
            o.o.write(u(rs + 0x28D0 + 4 * v[0]) + 0x6D0 + 0x64 * v[1] + 4, struct.pack('<12I', *v[2:14]))
        elif kind == 'lycam':
            s = u(rs + 0x28DC + 4 * v[0])
            o.o.write(s + 0x14, struct.pack('<12I', *v[1:13]))
            o.o.write(s + 0x194, struct.pack('<12I', *[w ^ 0x80000000 for w in v[1:13]]))
        elif kind == 'lyproj':
            p = u(rs + 0x28D0 + 4 * v[0]) + (0x528 + 0xD4 * v[1] if v[0] < 3 else 0x1F4)
            o.o.write(p + 0x94, struct.pack('<16I', *v[2:18]))
            o.o.write(p + 4, b'\1')
        elif kind == 'lyplay':
            o.call(DRAWS[v[0]], [rs, v[1]], budget=20_000_000)
            out = self._chosen() + ';' + self._drawn() + ';' + draws.answer()
        elif kind == 'lyunder':
            o.call(COLORS, [])   # the black it clears with
            at = AT + 0x800 + 0x190 * v[0]
            o.o.write(at, bytes(0x190))
            o.put(at + 0x3C, v[3]), o.put(at + 0x84, v[4]), o.put(at + 0x188, v[2])
            o.o.write(at + 0x18D, bytes([v[1]]))
            o.put(rs + 0x2C20 + 4 * v[0], at if v[1] != 2 else 0)
        elif kind == 'lypick':
            o.call(0x0012FC20, [rs] + v)
            out = self._drawn()
        elif kind == 'lyview':
            matrix = o.call(0x0057D5C4, [u(rs + 0x29FC)])
            g = u(rs + 0x40 + 4 * v[0])
            o.call(0x00130C1C, [rs, u(rs + 0x29F8) + 4, matrix, g + 0x10])
            out = o.o.read(g + 0x10, 0x14).hex()
        elif kind == 'lydraw':
            o.call(0x002C30E8, [u(HOLDER), v[0]])
            out = draws.answer() + ';%x,%x' % (u(rs + 0x207C), o.u8(first + 0x524))
        elif kind == 'lylayer':
            o.call(LAYERS[v[0]], [rs])
            out = self._chosen() + ';' + draws.kept(v[0])
        elif kind == 'lychoose':
            o.call(0x00130334, [rs, v[0]])
            out = self._chosen()
        elif kind == 'lymeshes':
            o.call(0x001309A4, [rs, u(rs + 0x40) + 0x10, first, v[0]])
            out = self._chosen()
        elif kind == 'lyturn':
            t = u(u(LIGHTS) + 0x74)
            for i, at in enumerate(TURNED):
                if at == 0x24 or at == 0x44:
                    o.o.write(t + at, bytes([0x5A]))
                else:
                    o.put(t + at, 0x100 + i)
            o.put(t + 0x48, v[0])
            o.call(0x0016B6A4, [u(LIGHTS)])
            out = ','.join('%x' % (o.u8(t + at) if at in (0x24, 0x44) else u(t + at)) for at in TURNED + (0x48,))
        return out, [], False
