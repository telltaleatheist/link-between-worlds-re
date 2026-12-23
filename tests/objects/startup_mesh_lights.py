"""A material's lights written for the GPU (mesh_lights.cpp; docs/lighting-setup.md, "A material's lights, step by step") on the
original's side of startup_run.py; mesh_lights_ops.h is our side. Material i is the last instance's (startup_resload.py's 'minst'),
its state the instance's own; the lights are the light singleton's (0x0070BB18). Numbers are hexadecimal, a float its bits, and
<bytes> a string of hexadecimal bytes. What is written for the GPU goes to the first recorded list, as startup_mesh_draw.py's.

  'mlfresh'            the states' lists filled with 0xEE, so that what is left unwritten shows
  'mlrow r off <bytes>'   in row r of the lights
  'mlbuf off v'        a word of the lights' buffers object: +0 (0 only) no lights, +50, +58 or +5C
  'mlpar i off <bytes>'   in material i's parameters in the file
  'mlst i off <bytes>'    in its state
  'mlcut i w'          no list (or no parameters) there: w p the parameters' (+0xC8), o the material's own (+0x10), 0 to 2 texture w's,
                       P no parameters at all, w no room for the state's lists
  'mllight r n i on x y z'   the last file's light i given to row r as its light n (0x002FEB78), at a place, after 'rqview'

What calls the original:
  'mlcolor i'          0x00564DA0: the row
  'mlhead r h'         0x005626C0 for row r; 'mlall r' 0x00562930; 'mlone r n' 0x00562978: the words written
  'mldepth v'          0x0056497C: the words
  'mlgive i', 'mlkept i'   0x005655D0 and 0x00564C14: what was written for the GPU, the state, its row, and the states' lists
  'mlspill i k'        the same (k 1 0x00564C14) for a list too long for the states' block: the GPU's commands alone, with the list where
                       the original calls it, as `plain` has them. The original writes over what follows the block; that is put back.
"""
import struct

import arm_original
import startup_light_calc
from startup_mesh_draw import call_giving_tables

OPS = ('mlfresh', 'mlrow', 'mlbuf', 'mlpar', 'mlst', 'mlcut', 'mllight', 'mlcolor', 'mlhead', 'mlall', 'mlone', 'mldepth',
       'mlgive', 'mlkept', 'mlspill')
RENDER, LIGHTS = 0x0070B960, 0x0070BB18
COLORS, HEAD, ALL, ONE, DEPTH = 0x00564DA0, 0x005626C0, 0x00562930, 0x00562978, 0x0056497C
GIVE, KEPT, GIVE_LIGHT = 0x005655D0, 0x00564C14, 0x002FEB78
AT = arm_original.HEAP + 0x1EC000   # the words written, then a light and its place
LIGHT_AT, PLACE_AT = AT + 0x800, AT + 0x880
STATE, LIST = 0x154, 0x2C


def plain(words, own):
    """A stream without what depends on where its calls stand: the words between them, without the zeros before a call, then each call's
    target and length; a target in `own` is its list's words instead."""
    out, part, i = [], [], 0
    while i < len(words):
        if i + 6 <= len(words) and words[i + 1] == 0x804F0238:
            while part and not part[-1]:
                part.pop()
            if words[i + 3] in own:
                part += own[words[i + 3]]
            else:
                out += part + ['call', words[i + 3], words[i]]
                part = []
            i += 6
        else:
            part.append(words[i])
            i += 1
    return ','.join(w if w == 'call' else '%x' % w for w in out + part)


class MeshLightsOps:
    def __init__(self, orig):
        self.o, self.spilled = orig, b''   # the last list 'mlspill' had written, whole

    def _states(self):
        u = self.o.u32
        return u(u(self.o.resload.instance + 0x20))

    def _materials(self):
        u = self.o.u32
        record = u(u(self.o.resload.instance + 0x50) + 8)
        return u(record + 0x34), struct.unpack('<H', self.o.o.read(record + 0x38, 2))[0]

    def _row(self, r):
        return self.o.u32(self.o.u32(LIGHTS) + 0x10) + 0x278 * r

    def _lists(self):
        """Where the states' lists start, and their bytes."""
        u, first = self.o.u32, self._states()
        count = u(u(self.o.resload.instance + 0x20) + 4)
        last = first + STATE * (count - 1)
        return u(first + 0x14), u(last + 0x18) + 4 * u(last + 4) - u(first + 0x14)

    def _answer(self, i):
        o, u = self.o, self.o.u32
        c = struct.unpack('<5I', o.o.read(u(u(RENDER) + 0x40) + 0x10, 0x14))
        s = self._states() + STATE * i
        at, n = self._lists()
        row = self._row(struct.unpack('<H', o.o.read(s + 0x20, 2))[0])
        return ';'.join((','.join('%x' % w for w in c), o.o.read(c[1], c[0] - c[1]).hex(), o.o.read(s, 2).hex(), o.o.read(s + 0xC, 8).hex(),
                         o.o.read(row, 0x278).hex(), o.o.read(at, n).hex()))

    def _spill(self, i, k):
        o, u, read, write = self.o, self.o.u32, self.o.o.read, self.o.o.write
        s, cursor = self._states() + STATE * i, u(u(RENDER) + 0x40) + 0x10
        at, n = self._lists()
        after = read(at + n, 0x400)
        start, made = u(cursor), not k and not read(s, 1)[0] & 0x80
        call_giving_tables(o, KEPT if k else GIVE, [self._materials()[0] + LIST * i, cursor, s, u(LIGHTS) + 0x10])
        where, words = u(s + 0xC), u(s + 0x10)
        if made:
            self.spilled = read(where, 4 * words)
            write(at + n, after)
        assert where + 4 * words > at + n, 'the list fits its block'
        text, target = struct.unpack('<%dI' % ((u(cursor) - start) // 4), read(start, u(cursor) - start)), (where + 0x0C000000) >> 3
        return '%s;%s' % (read(s, 2).hex(), plain(text, {target: struct.unpack('<%dI' % (len(self.spilled) // 4), self.spilled)[:-2]}))

    def op(self, kind, rest):
        o, u, write = self.o, self.o.u32, self.o.o.write
        words = rest.split()
        x = lambda k: int(words[k], 16)
        g = u(LIGHTS)
        cursor = u(u(RENDER) + 0x40) + 0x10
        out = '-'
        if kind == 'mlfresh':
            at, n = self._lists()
            write(at, b'\xEE' * n)
        elif kind == 'mlrow':
            write(self._row(x(0)) + x(1), bytes.fromhex(words[2]))
        elif kind == 'mlbuf':
            o.put(g + 0x10 + x(0), x(1))
        elif kind == 'mlpar':
            write(u(self._materials()[0] + LIST * x(0)) + x(1), bytes.fromhex(words[2]))
        elif kind == 'mlst':
            write(self._states() + STATE * x(0) + x(1), bytes.fromhex(words[2]))
        elif kind == 'mlcut':
            m, s, w = self._materials()[0] + LIST * x(0), self._states() + STATE * x(0), words[1]
            if w == 'p':
                o.put(u(m) + 0xC8, 0)
            elif w == 'w':
                write(s + 0x14, bytes(8))
            elif w in 'oP':
                o.put(m + (0x10 if w == 'o' else 0), 0)
            else:
                write(s + 0x13C + 8 * int(w), bytes(8))
        elif kind == 'mllight':
            record = u(u(u(u(o.resload.last + 0xC4)) + 0x3C) + 4 * x(2))
            write(LIGHT_AT, bytes(o.o.read(record, 0x6C)) + struct.pack('<I', record))
            write(PLACE_AT, struct.pack('<3I', x(4), x(5), x(6)))
            views = startup_light_calc.VIEWS
            o.call(GIVE_LIGHT, [LIGHT_AT, x(0), g + 0x10, x(1), PLACE_AT, views, views + 0x30, x(3)])
        elif kind == 'mlcolor':
            s = self._states() + STATE * x(0)
            o.call(COLORS, [self._materials()[0] + LIST * x(0), g + 0x10, s])
            out = o.o.read(self._row(struct.unpack('<H', o.o.read(s + 0x20, 2))[0]), 0x278).hex()
        elif kind in ('mlhead', 'mlall', 'mlone', 'mldepth'):
            if kind == 'mlhead':
                end = o.call(HEAD, [self._row(x(0)) + 4, AT, x(1)])
            elif kind == 'mlall':
                end = o.call(ALL, [self._row(x(0)) + 4, AT])
            elif kind == 'mlone':
                end = o.call(ONE, [self._row(x(0)) + 8 + 0x2C * x(1), AT])
            else:
                end = o.call(DEPTH, [g + 0x60, AT], floats=[x(0)])
            out = o.o.read(AT, end - AT).hex()
        elif kind in ('mlgive', 'mlkept'):
            call_giving_tables(o, GIVE if kind == 'mlgive' else KEPT, [self._materials()[0] + LIST * x(0), cursor, self._states() + STATE * x(0), g + 0x10])
            out = self._answer(x(0))
        elif kind == 'mlspill':
            out = self._spill(x(0), x(1))
        return out, [], False
