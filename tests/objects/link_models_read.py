"""Link's models and motions (src/game/player/link_models.cpp) on the original's side of startup_run.py; tests/objects/link_models_ops.cpp
runs ours. Everything is made in the task's heap ('rtask'), from the files the resource root reads of the player's copy, or those put
in their place ('jfile'). The world, Link's object, his player and what hangs on it are the test's own, clear. One op, 'lm' and a verb;
numbers are hex.

  on              the test's own objects put where the game's would be
  names           the static initializer of the motions' names alone, for a scene that makes the models itself
  scene           0x001E1750: the heaps "Res:PlayerItem" and "Res:LinkAnm2" made anew
  make [n]        0x005183CC with the task's heap current, twice; with n, given that heap
  items           0x00345F20: answers what it did; the items' files with the rest when they were read
  stage           0x003459C8
  level i v       the level of Link's item i
  room k n        the room the world is in
  of [k n]        0x00345C54 for every number from 0x95 to 0xB1 and -1, for the room given or for none
  name n          0x0028E064: the name it gives for n
  hold a b c      Link's player with values of its own, his three places at +0x694 holding a, b and c, and the holder given him
  kind            0x005183A4: Link's player after it, and the word at 0x0070BB68 (docs/link-models.md)
  part v          0x002557A0 alone, given v
  file path       a file read by 0x00504D48 in the task's heap, for the next ones
  give n          that file as Link's profile's file n; 'give m k' or 'give s k', its model k as his own or his second
  find k [name] [x]   0x00533304 in it for the kind k; with x, in no file; the name '@', its first animation's own
  bind a m        0x00133790: its animation a (its targets made 0x7777, its textures 0 and the
                  model's states' flags cleared first) bound to its model m; '-' for none
  record a n v    byte n of its animation a's record made v (+5 the kind, +0x10 how many tracks)
  rows hex        0x003A56A8 alone, given these bytes: its table whole
  gone x          a pointer null; 'filen', Link's profile's file n; 'recordn', the resource root's boot record n
  drop [n]        0x00518454; with n, for an object that is not the one at 0x00711010
  away            0x00346B20

'make', 'items' and 'stage' compare the object at 0x00711010, the models' and motions', the rows of GetItem.byaml and every motion's
object whole, and the heaps; what 'items' reads of files, by every byte written."""
import struct

import block_compare
import link_body_read

OPS = ('lm',)
AT = 0x2D0A0000   # this module's own memory
WORLD_AT, LINK, PLAYER, PART608, PART614, PART344, ACTOR, ROOM, PATH, TEXT, ARG = (
    AT + a for a in (0, 0x400, 0x800, 0x1000, 0x2000, 0x2200, 0x2400, 0x2800, 0x2900, 0x2B00, 0x2D00))
MAKE, SCENE, ITEMS, STAGE, OF_STAGE, KIND, FIND, BIND, DROP, AWAY, PROFILE = (
    0x005183CC, 0x001E1750, 0x00345F20, 0x003459C8, 0x00345C54, 0x005183A4, 0x00533304, 0x00133790, 0x00518454, 0x00346B20, 0x0019B04C)
PART, LOAD, ROWS, NEW, NAME = 0x002557A0, 0x00504D48, 0x003A56A8, 0x0010BAB4, 0x0028E064
FILE, RECORDS = AT + 0x3000, 0x1FD4
LINKS, WORLD, ROOT, LINK_PTR, SHADOW_MODE, FALLBACK, RESOURCES, RENDER = (
    0x00711010, 0x00709DF8, 0x00712538, 0x0070FB60, 0x0070BB68, 0x0070BC24, 0x007153D0, 0x0070BC28)
NAMES, NAMES_INIT = 0x0070FC30, 0x005C7318   # the motions'
SAFE_STRING, NO_TEXT, WORLD_TEXT = 0x006F5988, 0x006C57E0, 0x006A3338
HOLDER, MODELS, TABLE, ANIMATION, STATE = 0x18, 0x434, 0x596C, 0x18, 0x154
ITEM_HEAP, MOTION_HEAP = 0x1950, 0x1C78   # the resource root's
P40C = PLAYER + 0x40C
WHO = 0x20   # Link's actor kind
BUDGET = 2_000_000_000


class LinkModelsOps:
    def __init__(self, orig):
        self.orig, self.file = orig, 0

    def _profile(self):
        return self.orig.call(PROFILE, [WHO])

    def _made(self):
        u = self.orig.u32
        holder = u(LINKS)
        return holder, u(holder + 0x10) if holder else 0

    def _animation_pieces(self, a):
        u = self.orig.u32
        out = [(a, ANIMATION)]
        if u(a + 8):
            out.append((u(a + 8), 2 * u(a + 0xC)))
        if u(a + 0x10):
            out.append((u(a + 0x10), 4 * u(a + 0x14)))
        return out

    def _whole(self, pieces):
        read = self.orig.o.read
        return [(at, bytes(read(at, n))) for at, n in sorted(set(pieces))]

    def _heaps(self):
        o = self.orig
        root = o.u32(ROOT)
        return [o.render.heap] + [h for h in ((o.u32(root + at) for at in (ITEM_HEAP, MOTION_HEAP)) if root else ()) if h]

    def _state(self, answer, items=False):
        o = self.orig
        u = o.u32
        holder, models = self._made()
        pieces = self._whole([(LINKS, 8)])
        if holder:
            data = bytearray(o.o.read(holder, HOLDER))
            data[0x14:0x18] = struct.pack('<I', u(holder + 0x14) != 0)
            pieces.append((holder, bytes(data)))
        if models:
            data = bytearray(o.o.read(models, MODELS))
            data[0x3D0:0x3D4] = struct.pack('<I', u(models + 0x3D0) != 0)
            data[0x431:0x434] = bytes(3)
            pieces.append((models, bytes(data)))
            if u(models + 0x3D4):
                pieces += self._whole([(u(models + 0x3D4), TABLE)])
            for a in {u(models + 0x110 + 4 * n) for n in range(0xB0)} - {0}:
                pieces += self._whole(self._animation_pieces(a))
        lines = [o.course._whole(pieces)]
        if items:   # what is in "Res:PlayerItem", by the bytes the reading wrote
            lines.append(block_compare.blocks_line(o.o, o.render.watch, sorted(block_compare.used_blocks(u, u(u(ROOT) + ITEM_HEAP)))))
        o.bl = ' '.join(x for x in lines if x)
        return '%s,%x,%x' % (answer, u(FALLBACK), u(SHADOW_MODE)), self._heaps(), False

    def _names(self):
        o = self.orig
        if not o.u32(NAMES):   # their static initializer, as the 3DS runs it before main
            o.call(NAMES_INIT, [], budget=BUDGET)

    def _on(self):
        o = self.orig
        o.map(AT, 0x10000)
        self._names()
        o.o.write(AT, bytes(0x3000))
        for at, value in ((WORLD, WORLD_AT), (LINK_PTR, LINK), (LINK + 0x10, PLAYER), (PLAYER + 0x608, PART608), (PLAYER + 0x614, PART614),
                          (PLAYER + 0x344, PART344), (P40C, PLAYER), (PART608 + 0x10, ACTOR), (ACTOR + 0x2D0, self._profile())):
            o.put(at, value)
        o.o.write(P40C + 0x1C, b'\xff')   # none of the three

    def _gone(self, name):
        o = self.orig
        u = o.u32
        holder, models = self._made()
        if name.startswith('record'):
            return o.put(u(ROOT) + RECORDS + 4 * int(name[6:], 16), 0)
        if name.startswith('file'):
            return o.put(self._profile() + 0x1C8 + 4 * int(name[4:], 16), 0)
        o.put({'world': WORLD, 'root': ROOT, 'resources': RESOURCES, 'render': RENDER, 'links': LINKS, 'link': LINK_PTR, 'player': LINK + 0x10,
               'own': holder + 0x14, 'p608': PLAYER + 0x608, 'p614': PLAYER + 0x614, 'p344': PLAYER + 0x344, 'actor': PART608 + 0x10,
               'profile': ACTOR + 0x2D0, 'owner': P40C, 'model': models + 0x10, 'second': models + 0x90}[name], 0)

    def _player_line(self):
        o = self.orig
        u, b, first = o.u32, o.u8, self._profile() + 0xE8
        out = [u(P40C + 4 + 4 * i) for i in range(5)] + [u(P40C + 0x18), b(P40C + 0x1C), b(P40C + 0x20), b(P40C + 0x24), b(P40C + 0x25), u(P40C + 0x6C)]
        out += [(r - first) // 0x38 if r else 0xFF for r in (u(PART608 + 0x5C8), u(PART608 + 0x5CC))]
        return ''.join(',%x' % v for v in out + [b(PART614 + 0xC0), u(PART344 + 0x2C)])

    def _text(self, at, text):
        o = self.orig
        o.o.write(at + 8, text.encode() + b'\0')
        o.o.write(at, struct.pack('<2I', SAFE_STRING, at + 8))
        return at

    def op(self, kind, rest):
        o = self.orig
        u, b, write, put = o.u32, o.u8, o.o.write, o.put
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        _, models = self._made()
        in_heap = lambda at, args: o.render._in_heap(lambda: o.call(at, args, budget=BUDGET))[0]
        nothing = '-', [], False
        if verb == 'names':   # and those of his body's parts
            self._names()
            for at in () if o.u32(link_body_read.NAMES) else link_body_read.STATICS:
                o.call(at, [], budget=BUDGET)
        elif verb == 'on':
            self._on()
        elif verb == 'scene':
            o.call(SCENE, [u(ROOT)], budget=BUDGET)
        elif verb == 'make':
            for _ in range(2):   # the second time there is one already
                in_heap(MAKE, [o.render.heap if w else 0])
            return self._state('')
        elif verb == 'items':
            o.rom.watch = o.render.watch
            try:
                any_read = in_heap(ITEMS, [models]) & 0xFF
            finally:
                o.rom.watch = None
            return self._state('%x' % any_read, any_read != 0)
        elif verb == 'stage':
            return self._state('%x' % (o.call(STAGE, [models], budget=BUDGET) & 0xFF))
        elif verb == 'level':
            put(P40C + 0x28 + 4 * x(0), x(1))
        elif verb == 'room':
            write(WORLD_AT + 0x18, bytes([x(0)]))
            put(WORLD_AT + 0x1C, x(1))
        elif verb == 'of':
            if w:
                write(ROOM, struct.pack('<Bxxx2I', x(0), x(1), 0))
            out = ''.join('%d' % (o.call(OF_STAGE, [models, n & 0xFFFFFFFF, ROOM if w else 0]) & 0xFF) for n in [*range(0x95, 0xB2), -1])
            return out, [], False
        elif verb == 'name':
            at = o.call(NAME, [x(0)])
            if u(at) != SAFE_STRING:
                raise ValueError('no SafeString at %x' % at)
            return o.cstr(u(at + 4)), [], False
        elif verb == 'hold':
            write(P40C + 0xDC, struct.pack('<5I', *range(0x201, 0x206)))
            put(P40C + 0x6C, 0x206)
            write(P40C + 0x10C, bytes(range(1, 0x41)))
            write(P40C + 0x14C, bytes(range(0x80, 0xC0)))
            for i in range(3):
                write(PLAYER + 0x694 + 12 * i + 5, bytes([x(i)]))
            write(PART614 + 0xC0, b'\x55')
            put(PART344 + 0x2C, 0x66)
            put(u(LINKS) + 0x14, PLAYER)
        elif verb == 'kind':
            o.call(KIND, [u(LINKS)])
            return self._player_line() + ',%x' % u(SHADOW_MODE), [], False
        elif verb == 'part':
            o.call(PART, [P40C, x(0)])
            return self._player_line(), [], False
        elif verb == 'file':
            write(PATH, w[0].encode() + b'\0')
            words = [SAFE_STRING, NO_TEXT, 0, 0, 0x20, 0, 0, 0, 0, 0, 0, SAFE_STRING, WORLD_TEXT, 0x0000FF07, 0, SAFE_STRING, PATH, o.render.heap, 0, 0]
            write(ARG, struct.pack('<20I', *words))
            self.file = in_heap(LOAD, [u(RENDER), ARG])
            return '%x' % self.file, [o.render.heap], False
        elif verb == 'give':
            if w[0] in 'ms':
                put(models + (0x10 if w[0] == 'm' else 0x90), u(u(self.file + 0xD0) + 4 * x(1)))
            else:
                put(self._profile() + 0x1C8 + 4 * x(0), self.file)
        elif verb == 'find':
            name = self._text(TEXT, w[1] if len(w) > 1 else '')
            if w[1:2] == ['@']:   # its first animation's own name
                put(name + 4, u(u(u(u(self.file + 0xDC)))))
            return '%x' % o.call(FIND, [0 if len(w) > 2 else self.file, name, x(0)]), [], False
        elif verb == 'bind':
            a, m = (0 if w[i] == '-' else u(u(self.file + at) + 4 * x(i)) for i, at in ((0, 0xDC), (1, 0xD0)))
            if a:
                write(u(a + 8), b'\x77\x77' * u(a + 0xC))
                write(u(a + 0x10), bytes(4 * u(a + 0x14)))
            states, count = (u(m + 0xC), u(m + 0x10)) if m else (0, 0)
            for i in range(count):   # what marks them shows
                write(states + STATE * i, bytes(2))
            got = o.call(BIND, [a, m])
            o.bl = o.course._whole(self._whole(self._animation_pieces(a)))
            return '%x' % got + ''.join(',%x' % (u(states + STATE * i) & 0xFFFF) for i in range(count)), [], False
        elif verb == 'record':
            write(u(u(u(self.file + 0xDC) + 4 * x(0))) + x(1), bytes([x(2)]))
        elif verb == 'rows':
            data = bytes.fromhex(w[0])
            write(FILE, data)
            at = in_heap(NEW, [TABLE])
            in_heap(ROWS, [at, 0, FILE])
            o.bl = o.course._whole(self._whole([(at, TABLE)]))
            return '-', [o.render.heap], False
        elif verb == 'gone':
            self._gone(w[0])
        elif verb == 'drop':
            holder = u(LINKS)
            if w:
                put(LINKS + 4, 0x55)
            o.call(DROP, [holder])
            return '%x,%x' % (u(LINKS), u(LINKS + 4)), [o.render.heap], False
        elif verb == 'away':
            o.call(AWAY, [models])
            return '-', [o.render.heap], False
        else:
            raise ValueError(verb)
        return nothing
