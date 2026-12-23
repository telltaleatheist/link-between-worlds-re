"""Link's drawn model (src/game/player/player_model.cpp) on the original's side of startup_run.py; tests/objects/link_body_ops.cpp runs
ours. It is made in the task's heap ('rtask') after link_models_read.py's 'lm on' and 'lm make'. One op, 'lb' and a verb; numbers
are hex, a float its bits.

  make             0x0028C954 on 0x144 bytes of that heap
  row l r f e      the first motion's row at 0x0070FC30: whether it loops, its rate, its first frame and its last
  version p f      the version animation p (0 to 5) put at frame f, stepped (0x00169A80) and written into the first instance (0x00168E9C)
  call j m a h     0x003790A0 for the chest (0), the head, the left hand, the left shoulder or the neck (4), its place made up of numbers
                   that are none: the upper body's motion m, a at +0x128 and h at +0xCB
  gone x           a pointer null: links (0x00711010), models, model, second, file (his motions' file) or motionn
  drop             0x0028D570

'make' compares the object, the picture of him and what that is made of by every byte written; the instances, with each joint, bit
and material's state; the eight animators whole; and the heap."""
import struct

import block_compare

OPS = ('lb',)
MAKE, CALL, DROP, NEW, STEP, WRITE, PROFILE = 0x0028C954, 0x003790A0, 0x0028D570, 0x0010BAB4, 0x00169A80, 0x00168E9C, 0x0019B04C
# The static initializers of his joints' names with the picture's size and what it looks at, of the names whose joints the motions'
# animators leave out, and of what a view begins with
STATICS = 0x005C6F74, 0x005C723C, 0x005E0A84
LINKS, ROW, NAMES = 0x00711010, 0x0070FC30, 0x0070FBA0
SIZE = 0x144
BUDGET = 2_000_000_000


class LinkBodyOps:
    def __init__(self, orig, device, device_size):
        self.orig, self.link = orig, 0
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size)])

    @property
    def anim(self):
        return self.orig.resload.anim

    def _instance(self, i):
        if not i:
            return '-'
        u, b = self.orig.u32, self.orig.u8
        out = [u(i + 0x50), u(i + 0x24), u(i + 0x134), u(i + 0x138), u(i + 0x13C), u(i + 0x160), u(i + 0x164), b(i + 0x16A), b(i + 0x16B), u(i + 0x16C), u(i + 0x5C)]
        text = ','.join('%x' % v for v in out)
        for k in range(u(i + 0x5C)):
            d = u(u(i + 0x64) + 4 * k)
            text += ',%x:%x' % (b(d + 0x87), u(d + 0x7C))
        return text + '/' + self.anim._model(i)

    def _animator(self, a):
        return self.anim.whole(a) + '&' + self.anim.animator_line(a) if a else '-'

    def _view_pieces(self, v):
        u, out = self.orig.u32, [(v, 0x18C)]
        for at, size in ((0x28, 4 * 0x32), (0x34, 4 * 0x18), (0x38, 0x64), (0x98, 0x4C), (0x180, 0)):
            if u(v + at):
                out.append((u(v + at), size))
        if u(v + 0x98) and u(u(v + 0x98) + 0x18):
            out.append((u(u(v + 0x98) + 0x18), 4 * u(u(v + 0x98) + 0x1C)))
        return out

    def _state(self):
        o, m = self.orig, self.link
        u = o.u32
        o.bl = block_compare.blocks_line(o.o, self.watch, [(m, SIZE)] + (self._view_pieces(u(m + 0x30)) if u(m + 0x30) else []))
        lines = [self._instance(u(m + 0x10)), self._instance(u(m + 0x14))]
        lines += [self._animator(u(m + at)) for at in (*range(0x18, 0x30, 4), 0x4C, 0x6C)]
        return ';'.join(lines), [o.render.heap], False

    def _make(self):
        o = self.orig
        if not o.u32(NAMES):
            for at in STATICS:
                o.call(at, [], budget=BUDGET)
        mgr = o.u32(o.render.hm)
        prev = o.call(0x0010983C, [mgr, o.render.heap])
        self.watch.clear()
        self.watch.start()
        try:
            self.link = o.call(NEW, [SIZE])
            o.call(MAKE, [self.link], budget=BUDGET)
        finally:
            self.watch.stop()
            o.call(0x0010983C, [mgr, prev])
        return self._state()

    def op(self, kind, rest):
        o, m = self.orig, self.link
        u, write = o.u32, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        if verb == 'make':
            return self._make()
        if verb == 'gone':
            links = u(LINKS)
            models = u(links + 0x10)
            at = models + 0x110 + 4 * int(w[0][6:], 16) if w[0].startswith('motion') else {
                'links': LINKS, 'models': links + 0x10, 'model': models + 0x10, 'second': models + 0x90,
                'file': o.call(PROFILE, [0x20]) + 0x1CC}[w[0]]
            o.put(at, 0)
        elif verb == 'row':
            write(ROW + 8, bytes([x(0)]))
            write(ROW + 0xC, struct.pack('<3I', x(1), x(2), x(3)))
        elif verb == 'version':
            a, i = u(m + 0x18 + 4 * x(0)), u(m + 0x10)
            play = u(a + 0x14)
            o.put(play + 8, x(1))
            write(play + 0x26, b'\1')
            o.call(STEP, [a], budget=BUDGET)
            o.call(WRITE, [a, i, 0], budget=BUDGET)
            return self._animator(a) + ';' + self.anim._model(i), [], False
        elif verb == 'call':
            joint = u(m + (0x84, 0x88, 0x90, 0x98, 0x8C)[x(0)])
            write(m + 0x52, struct.pack('<H', x(1) & 0xFFFF))
            o.put(m + 0x128, x(2))
            write(m + 0xCA, bytes([1, x(3)]))
            skeleton = u(u(m + 0x10) + 0x24)
            write(u(skeleton + 0x14) + 0x30 * joint, struct.pack('<12I', *[0x7F800001 + 0x10 * i for i in range(12)]))
            for at in (0xDC, 0x12C, 0x138):
                write(m + at, bytes(12))
            got = o.call(CALL, [m + 0x34, skeleton, joint], budget=BUDGET)
            return '%x' % got + ''.join(',' + self.anim._words(m + at, 3) for at in (0xDC, 0x12C, 0x138)) + ',%x' % o.u8(m + 0xCA), [], False
        elif verb == 'drop':
            o.call(DROP, [m])
            return '-', [o.render.heap], False
        else:
            raise ValueError(verb)
        return '-', [], False
