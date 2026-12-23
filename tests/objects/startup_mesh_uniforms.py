"""What a material gives the shader for itself (docs/bch.md, "What a material gives the shader") on the original's side of
startup_run.py; mesh_uniforms_ops.h is our side. The meshes are startup_mesh_draw.py's, and so are the list drawn into and
'mdgive', 'mdblock' and 'mdgone'. Every value is a hexadecimal word, a float its bits.

  'mufill i seed'      material state i's words from +0x54 to +0xE0 (its matrices and their moves) made up from a seed
  'muword i off v'     its word at +0x04 to +0x138, or its byte at +0x03 or +0xE4
  'muunit i t h v...'  its texture t's place: the four bytes at the start, then the scale's two, the turn and the move's two
  'muview j h n f v...'  view j of the lights' block: its first two bytes, its near and far, its projection and its view (12 each)
  'mumtx v...'         the lights' buffers' own matrix (12)
  'murow i off b...'   bytes of light row i
  'mumat m off n v'    n bytes of mesh m's material's parameters
  'munames m'          mesh m's shader as if it was not set up: its record's +0x24 made 0
  'muguard a b v'      the words that say the 4x4 and the 3x4 identities are made, and the first one's fifth number
  'mutex i'            0x003FA8AC on material state i: its answer, the state, and the two words and the number of 'muguard'
  'mugive m'           0x00565204 on mesh m: its material's state, its light row, the cursor and what was written since it began
  'murows r n v...'    0x003CBE84 from register r with n rows
  'mulight b...'       0x00562A88 on a light's sixteen bytes
"""
import struct

import arm_original
import startup_mesh_draw

OPS = ('mufill', 'muword', 'muunit', 'muview', 'mumtx', 'murow', 'mumat', 'munames', 'muguard', 'mutex', 'mugive', 'murows', 'mulight')
RENDER, LIGHTS = startup_mesh_draw.RENDER, startup_mesh_draw.LIGHTS
IN, OUT = startup_mesh_draw.AT + 0x5800, startup_mesh_draw.AT + 0x5C00
GUARD44, MATRIX44, GUARD34 = 0x007270F8, 0x007AF2D4, 0x007270F4


class MeshUniformsOps:
    def __init__(self, orig):
        self.o = orig

    def _state_of(self, i):
        s = self.o.mesh_draw._state(i)
        return (self.o.o.read(s, 4) + self.o.o.read(s + 0x54, 0xDC)).hex()

    def op(self, kind, rest):
        o, u, write = self.o, self.o.u32, self.o.o.write
        words = rest.split()
        x = lambda k: int(words[k], 16)
        many = lambda k: struct.pack('<%dI' % (len(words) - k), *[int(w, 16) for w in words[k:]])
        state, mesh, rs = o.mesh_draw._state, o.mesh_draw._mesh, u(RENDER)
        out = '-'
        if kind == 'mufill':
            v, made = x(1), []
            for _ in range(36):
                v = (v * 1103515245 + 12345) & 0xFFFFFFFF
                made.append(v)
            write(state(x(0)) + 0x54, struct.pack('<36I', *made))
        elif kind == 'muword':
            write(state(x(0)) + x(1), x(2).to_bytes(1 if x(1) in (3, 0xE4) else 4, 'little'))
        elif kind == 'muunit':
            write(state(x(0)) + 0xE8 + 0x18 * x(1), many(2))
        elif kind == 'muview':
            at = u(u(LIGHTS) + 0x10 + 0x40) + 0x6C * x(0)
            write(at, struct.pack('<H', x(1)))
            write(at + 4, many(4))
            write(at + 0x64, struct.pack('<2I', x(2), x(3)))
        elif kind == 'mumtx':
            write(u(LIGHTS) + 0x10 + 0x10, many(0))
        elif kind == 'murow':
            write(u(u(LIGHTS) + 0x10) + 0x278 * x(0) + x(1), bytes(int(w, 16) for w in words[2:]))
        elif kind == 'mumat':
            write(u(u(mesh(x(0)) + 0x94)) + x(1), x(3).to_bytes(x(2), 'little'))
        elif kind == 'munames':
            o.put(u(u(u(mesh(x(0)) + 0x94)) + 8) + 0x24, 0)
        elif kind == 'muguard':
            o.put(GUARD44, x(0))
            o.put(GUARD34, x(1))
            o.put(MATRIX44 + 0x14, x(2))
        elif kind == 'mutex':
            s = state(x(0))
            yes = o.call(0x003FA8AC, [s + 0x54, s, u(rs + 0x24)])
            out = '%x;%s;%x,%x,%x' % (yes, self._state_of(x(0)), u(GUARD44), u(GUARD34), u(MATRIX44 + 0x14))
        elif kind == 'mugive':
            m = mesh(x(0))
            i = struct.unpack('<H', o.o.read(u(m + 0x90), 2))[0]
            s = state(i)
            o.call(0x00565204, [u(m + 0x94), u(rs + 0x40) + 0x10, s, u(rs + 0x24)])
            lit, row = struct.unpack('<H', o.o.read(s, 2))[0] & 1, struct.unpack('<H', o.o.read(s + 0x20, 2))[0]
            light = o.o.read(u(u(LIGHTS) + 0x10) + 0x278 * row, 0x238).hex() if lit else ''
            out = '%s;%s;%s' % (self._state_of(i), light, o.mesh_draw._written())
        elif kind == 'murows':
            write(IN, many(2))
            write(OUT, b'\x5A' * 0xC0)
            end = o.call(0x003CBE84, [OUT, x(0), IN, x(1)])
            out = '%x;%s' % (end - OUT, o.o.read(OUT, 0xC0).hex())
        elif kind == 'mulight':
            write(IN, bytes(int(w, 16) for w in words))
            write(OUT, b'\x5A' * 0x20)
            end = o.call(0x00562A88, [IN, OUT])
            out = '%x;%s' % (end - OUT, o.o.read(OUT, 0x20).hex())
        return out, [], False
