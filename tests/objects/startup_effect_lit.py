"""Effects and the light (0x0020029C, 0x001FFE2C, 0x00352034 and what they call; docs/effects.md, "An effect and the light") on the
original's side of startup_run.py, with startup_effect_entry.py's effects and startup_light_calc.py's made-up lights. effect_lit_ops.h is our
side. Every value is hexadecimal; e is an entry, whose set is meant.

  'flreal'             from now on 0x0020029C and 0x001FFE2C run and are no longer noted
  'flword e v'         the word its file has for the set (+0x0C of its record)
  'flset e off v'      a word of the set: +0x04, +0x08, +0x198, +0x1A8, +0x1B8, +0x1C8, +0x22C to +0x238
  'flemit e i off v'   a word of its i-th emitter: +0x20, +0x90, +0x194 to +0x1A0; or +0xD4 or +0xDC with 'n'
  'flpart e i off v'   a word of that emitter's newest particle: +0x2C to +0x34, +0x5C, +0x64, +0x68, +0xA8, +0xB0 to +0xB8
  'flcolor e i'        0x003EEF88 with that particle
  'flalive e n'        0x003E6D64
  'fllit e'            0x00351FC0; 'flagain e r g b': 0x00352034
  'flring first count' the sets lit anew each frame: so many, each of them entry 0's; 'flstep': 0x004C8F04, which lights them
  'flview w*12'        how the first stereo set's camera looks
  'flglobal a b c'     the lights' +0xF7C, +0xF80 and +0xF88
  'fldark n x y z'     the area shown is dark, with n color sets put at places and the light that shines at (x, y, z)
  'flnumber i v'       the color set i's number
  'flnone l|r|0|1'     no lights' singleton, no 0x0070A500, and then 0x004A2828 with entry 0, or no first or second effect light

After each: those lit anew, then startup_effect_entry.py's state.
"""
import struct

import startup_effect_entry

OPS = ('flreal', 'flword', 'flset', 'flemit', 'flpart', 'flcolor', 'flalive', 'fllit', 'flagain', 'flring', 'flstep', 'flview', 'flglobal', 'fldark', 'flnumber', 'flnone')
LIGHTS, SINGLETON = 0x0070BB18, startup_effect_entry.SINGLETON
SCENE, CAMERA = 0x0070B960, 0x0051E6AC
COLOR_OF, ALIVE, LIT, AGAIN, STEP_LINKS = 0x003EEF88, 0x003E6D64, 0x00351FC0, 0x00352034, 0x004C8F04
SLOTS = 0x18
COLORS = 0x005AB038   # the static initializer of the dark's colors (0x0074F668), and of words beside the lights' that are in use by now


class EffectLitOps:
    def __init__(self, render, start, entry):
        self.render, self.start, self.entry, self.ring = render, start, entry, None

    def _set(self, e):
        return self.render.orig.u32(self.entry._entry(e) + 0x20)

    def _state(self):
        o, u = self.render.orig, self.render.orig.u32
        at = self.ring
        first, count = u(at + 0x50), u(at + 0x54)
        out = ['%x,%x' % (first, count)]
        for i in range(count):
            slot = u(at + 0x48) + 0x18 * ((first + i) % SLOTS)
            whose = u(slot)
            out.append('%s,%s,%s' % ('o' if whose == self.entry._area() + startup_effect_entry.OWNER else '?', self.start.name('S', u(slot + 4)),
                                     self.start.floats(o.o.read(slot + 8, 16))))
        return ' '.join(out) + ' | ' + self.entry._state()

    def op(self, kind, w):
        o = self.render.orig
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        at = self.entry._area()
        self.ring = self.ring or u(SINGLETON)
        out = '-'
        if kind == 'flreal':
            o.links.told = None
            before = o.o.read(LIGHTS + 8, 0x18)
            o.call(COLORS, [])
            write(LIGHTS + 8, bytes(before))
        elif kind == 'flword':
            s = self._set(x(0))
            put(self.start._record(u(s + 0x194)) + 0xC, x(1))
            return '-'
        elif kind == 'flset':
            put(self._set(x(0)) + x(1), x(2))
            return '-'
        elif kind in ('flemit', 'flpart', 'flcolor'):
            e = u(self._set(x(0)) + 0x10 + 4 * x(1))
            if kind == 'flemit':
                put(e + x(2), 0 if w[3] == 'n' else x(3))
            elif kind == 'flpart':
                put(u(e + 0xDC) + x(2), x(3))
            else:
                write(at + startup_effect_entry.OUT, bytes(16))
                o.call(COLOR_OF, [u(e + 0xDC), at + startup_effect_entry.OUT])
                out = self.start.floats(o.o.read(at + startup_effect_entry.OUT, 16))
        elif kind == 'flalive':
            return self.start.name('E', o.call(ALIVE, [self._set(x(0)), x(1)]))
        elif kind == 'fllit':
            o.call(LIT, [at + startup_effect_entry.OWNER, self._set(x(0))])
            out = self.start.floats(o.o.read(self._set(x(0)) + 0x22C, 16))
        elif kind == 'flagain':
            write(at + startup_effect_entry.OUT, struct.pack('<3I', x(1), x(2), x(3)))
            o.call(AGAIN, [at + startup_effect_entry.OWNER, self._set(x(0)), at + startup_effect_entry.OUT])
            out = self.start.floats(o.o.read(self._set(x(0)) + 0x22C, 16))
        elif kind == 'flring':
            put(self.ring + 0x50, x(0))
            put(self.ring + 0x54, x(1))
            for i in range(x(1)):
                write(u(self.ring + 0x48) + 0x18 * ((x(0) + i) % SLOTS), struct.pack('<2I4f', at + startup_effect_entry.OWNER, self._set(0), 1, 0.5, i / 8, 0.25))
        elif kind == 'flstep':
            write(self.ring + 0x298, b'\1')
            o.call(STEP_LINKS, [self.ring], budget=60_000_000)
        elif kind == 'flview':
            write(o.call(CAMERA, [u(SCENE)]), struct.pack('<12I', *(x(i) for i in range(12))))
        elif kind == 'flglobal':
            for off, v in zip((0xF7C, 0xF80, 0xF88), range(3)):
                put(u(LIGHTS) + off, x(v))
        elif kind == 'fldark':
            dark = u(u(u(LIGHTS) + 0xF74) + 0x20)
            put(dark + 4, x(0))
            write(dark + 0x58, struct.pack('<3I', x(1), x(2), x(3)))
        elif kind == 'flnumber':
            put(u(LIGHTS) + 0x284 + 0x38 * x(0) + 4, x(1))
        elif kind == 'flnone':
            if w[0] == 'r':
                entry = self.entry._entry(0)
                put(SINGLETON, 0)
                o.call(startup_effect_entry.COLOR, [entry])
            else:
                put(LIGHTS if w[0] == 'l' else u(LIGHTS) + 0xF9C + 4 * x(0), 0)
            return '-'
        return out + ';' + self._state()
