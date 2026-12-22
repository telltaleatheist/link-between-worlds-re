"""The render task's calc's ops (docs/render-task.md, "The calc"), run after startup_render.py's 'rstart'; calc_ops.h is
our side. Every value is a hexadecimal word, a float its bits.

  'rcw k off v...'   words of camera set k (0 to 2 the stereo ones, 3 to 5 the others) from its +off on
  'rcb k off v'      its byte at +off
  'rcs a b c'        the render singleton's +0x2C10, +0x2C14 and +0x29F4
  'rcf a b'          its +0x2C1F, and the engine singleton's +0x22
  'rcdev v...'       the console's stereo camera settings as the game keeps them (0x0079D13C, eight floats)
  'rcup c'           the cameras' step (0x001312BC) as far as the lights' call (0x0016AAAC), c the second argument: its
                     +0x2C1D, +0x2969 and +0x29E5, both volumes, and everything of the six sets the step can write (a
                     projection's matrices once made)
  'rcov i v s'       the fader set's task i: +0x1E4 (how much it covers) and +0x1E9 (its state)
  'rcset'            the render task's +0x1BC given the fader set, as its enter does first
  'rcent'            the fader set's list emptied
  'rcent a b c d'    an entry put last in the fader set's list: +0x10, +0x12, +0x17, and whether it is finished
  'rcnt n h (r c)*6' six counters for the first pool of the singleton at 0x0070A500: +0x3C0, +0x3C4, then each one's
                     first byte and its count
  'rcnone i'         what the calc reads through set to null: 0 the render task's fader set (+0x1BC), 1 the singleton at
                     0x0070A500, 2 its first pool, 3 the render singleton, 4 the engine singleton, 5 the fader set's word
  'rcgo w'           the calc whole (the render task's slot +0x58) with +0x214 set to w: its +0x210, the singleton's
                     +0x2C1D, the list's count and entries, and the counters
"""
import struct

import arm_original

OPS = ('rcw', 'rcb', 'rcs', 'rcf', 'rcdev', 'rcup', 'rcov', 'rcset', 'rcent', 'rcnt', 'rcnone', 'rcgo')
SINGLETON, ENGINE, OBJ70A, FADERS, SETTINGS = 0x0070B960, 0x00712468, 0x0070A500, 0x00712450, 0x0079D13C
CAMERAS, LIGHTS, CALC_SLOT = 0x001312BC, 0x0016AAAC, 0x58
AT = arm_original.HEAP + 0x1F0000      # the counters, two vtables, then the entries
VTABLES, ENTRIES = AT + 0x400, AT + 0x500
ANSWERS = (0x0010B3E4, 0x00109494)     # mov r0, #0 or #1, then bx lr


class CalcOps:
    def __init__(self, render):
        self.render = render
        self.entries = 0

    def _set(self, k):
        o = self.render.orig
        return o.u32(o.u32(SINGLETON) + 0x28D0 + 4 * k)

    def _projection(self, p, direct):
        o, words = self.render.orig, self.render._words
        dirty, again = o.u8(p + 4), o.u8(p + 5)
        out = '%x,%x,%x' % (dirty, again, o.u8(p + 0x88))
        if not dirty:
            out += '|' + words(p + 8, 16)
        if not dirty and not again:
            out += '|' + words(p + 0x48, 16)
        return out + ('|' + words(p + 0x94, 16) if direct else '')

    def _set_line(self, k):
        o, words, c = self.render.orig, self.render._words, self._set(k)
        out = [words(c + 0x14, 12), words(c + 0x44, 9), self._projection(c + 0x68, False), words(c + 0xF4, 11),
               words(c + 0x120, 12), words(c + 0x150, 16), words(c + 0x194, 12), words(c + 0x1C4, 12),
               self._projection(c + 0x1F4, True), '%x' % o.u32(c + 0x2C8)]
        if k < 3:
            for i in range(2):
                e = c + 0x6D0 + 0x64 * i
                out += [self._projection(c + 0x528 + 0xD4 * i, True), words(e + 4, 12), words(e + 0x34, 12)]
            out += [words(c + 0x798, 24), words(c + 0x7F8, 2) + ',' + words(c + 0x804, 2) + ',%x' % o.u8(c + 0x800)]
        return '|'.join(out)

    def _cameras_line(self):
        o, words, s = self.render.orig, self.render._words, self.render.orig.u32(SINGLETON)
        out = ['%x,%x,%x' % (o.u8(s + 0x2C1D), o.u8(s + 0x2969), o.u8(s + 0x29E5))]
        out += [words(v, 6) + '|' + words(v + 0x18, 24) for v in (s + 0x28F0, s + 0x296C)]
        return ';'.join(out + [self._set_line(k) for k in range(6)])

    def op(self, kind, words):
        o = self.render.orig
        x = [int(w, 16) for w in words]
        s, f = o.u32(SINGLETON), o.u32(FADERS)
        if kind == 'rcw':
            o.o.write(self._set(x[0]) + x[1], struct.pack('<%dI' % (len(x) - 2), *x[2:]))
        elif kind == 'rcb':
            o.o.write(self._set(x[0]) + x[1], bytes([x[2]]))
        elif kind == 'rcs':
            o.o.write(s + 0x2C10, struct.pack('<2I', x[0], x[1]))
            o.put(s + 0x29F4, x[2])
        elif kind == 'rcf':
            o.o.write(s + 0x2C1F, bytes([x[0]]))
            o.o.write(o.u32(ENGINE) + 0x22, bytes([x[1]]))
        elif kind == 'rcdev':
            o.o.write(SETTINGS, struct.pack('<8I', *x))
        elif kind == 'rcup':
            o.call_until(CAMERAS, LIGHTS, [s, x[0]])
            return self._cameras_line()
        elif kind == 'rcov':
            t = o.u32(f + 0x10 + 4 * x[0])
            o.put(t + 0x1E4, x[1])
            o.o.write(t + 0x1E9, bytes([x[2]]))
        elif kind == 'rcset':
            o.put(self.render.task + 0x1BC, f)
        elif kind == 'rcent' and not x:
            o.o.write(f + 0x4C, struct.pack('<3I', f + 0x4C, f + 0x4C, 0))
        elif kind == 'rcent':
            for i, a in enumerate(ANSWERS):
                o.o.write(VTABLES + 0x10 * i, struct.pack('<4I', 0, 0, a, 0))
            e, head = ENTRIES + 0x40 * self.entries, f + 0x4C
            self.entries += 1
            o.o.write(e, bytes(0x40))
            o.put(e, VTABLES + 0x10 * bool(x[3]))
            o.o.write(e + 0x10, struct.pack('<2H', x[0], x[1]))
            o.o.write(e + 0x17, bytes([x[2]]))
            last = o.u32(head)
            o.o.write(e + 0x30, struct.pack('<2I', last, head))
            o.put(last + 4, e + 0x30)
            o.put(head, e + 0x30)
            o.put(head + 8, o.u32(head + 8) + 1)
        elif kind == 'rcnt':
            o.o.write(AT, bytes(0x3C8))
            o.o.write(AT + 0x3C0, struct.pack('<2I', x[0], x[1]))
            for i in range(6):
                o.o.write(AT + 0xA0 * i, bytes([x[2 + 2 * i]]))
                o.put(AT + 0xA0 * i + 0x9C, x[3 + 2 * i])
            o.put(o.u32(o.u32(OBJ70A) + 0x10) + 0x24, AT)
        elif kind == 'rcnone':
            o.put((self.render.task + 0x1BC, OBJ70A, o.u32(OBJ70A) + 0x10, SINGLETON, ENGINE, FADERS)[x[0]], 0)
        elif kind == 'rcgo':
            t = self.render.task
            o.put(t + 0x214, x[0])
            o.call(o.u32(o.u32(t) + CALC_SLOT), [t])
            out = ['%x' % o.u8(t + 0x210), '%x' % (o.u8(s + 0x2C1D) if s else 0)]
            entries, n = ['%x' % o.u32(f + 0x54)], o.u32(f + 0x50)
            while n != f + 0x4C:
                entries.append('%x' % ((n - 0x30 - ENTRIES) // 0x40))
                n = o.u32(n + 4)
            out.append(','.join(entries))
            c = o.u32(o.u32(o.u32(OBJ70A) + 0x10) + 0x24)
            if c:
                out += ['%x,%x' % (o.u8(c + 0xA0 * i), o.u32(c + 0xA0 * i + 0x9C)) for i in range(6)]
            return ';'.join(out)
        return '-'
