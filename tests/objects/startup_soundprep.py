"""The sound system's part of the root task's prepare (0x004EC564; src/game/sound/sound_system.h's prepare) on the original's
side of startup_run.py, after main has made the sound system:

  'popen p a i l f0 f1 b0 b1'  the state the sound library leaves once the archive is open, made up the same way on both
                           sides: p sound players (at PLAYERS, each 0x5C bytes, its volume 1.0), the sound heap (SNDHEAP)
                           and two aux buses (BUS0, BUS1, ids 0 and 1, owned by OWNER, a manager whose framework part,
                           +0x14, is the sound system's +0x20); the library's answers: an archive (a 1) or none (0), the id i "GROUP_STATIC" has, the
                           heap's level l, and whether nw::snd takes an effect on each bus (f0, f1); each bus busy (b: 1 an effect
                           being taken off, 2 its flag byte set) or free (0)
  'pprep n'                a heap of n bytes in the first root heap, current meanwhile, and the prepare run in it
  'pvol k v'               the k'th volume ramp set to the float with bits v at once (0x0010C7F8), so its delegate sets
                           the player's volume
  'pbusy b v'              aux bus b made busy (v 1: an effect being taken off; 2: its flag byte) or free (0)
  'pparam h off v'         the word (the byte, for the last member) at `off` in the first music machine's reverb
                           parameters (h 0) or delay parameters (1) set to v (the reverb's filter sizes: 0 or 0x00716150)

and the effect functions the prepare reaches, called alone on the first music machine's holders (h 0: the reverb's,
1: the delay's), each with a heap of n bytes made in the first root heap (n 0: the machine's effects heap as it is):

  'pfx h k pk n'           the factory (0x00493800) for kind k with the machine's reverb parameters (pk 5), its delay
                           parameters (6) or none (0)
  'pattach h'              the work buffer taken (0x0048C7F8)
  'prelease h'             and given back (0x0048C91C)
  'pfree f0 f1 s'          the library's answers from here: aux bus 0 and 1 free (0x0056D50C) and nw::snd's sound system
                           running (the byte 0x00408458 reads)
  'pnod k'                 the k'th volume ramp with no delegate
  'pput h b l'             holder h, taken from the running list the prepare put it in, put at the end of bus b's list l (0 waiting, 1 running, 2 being taken off)
  'pset k v n'             the k'th volume ramp set to the float with bits v over n frames (0x0010C7F8)
  'pcalc w'                a frame: the bus part's calc (w 0, 0x0048CBFC) or the archive player's (1, 0x00320F20), the
                           sound system's two parts with no port (0x004E9A08, 0x0025BF64) answered
  'pappend h b n'          the effect handed to aux bus b (0x0048CD04)
  'phand h b'              the framework part's hand-off to bus b (0x0048F0B0) alone; h 2 for no holder

The library's calls are hooked (their code replaced by a return) and logged in the calls, with their arguments, in
order: 'ar:<data manager>' (0x0057F260), 'id:<archive>,<name>' (0x0056D3E4), 'ld:<data manager>,<id>,<r2>,<r3>,<5th>'
(0x00495BD0), 'hs:<sound heap>' (0x0041E1C4), 'hl:<sound heap>,<level>'
(0x0041E178), 'fx5:<bus>,<effect>,<parameters>' and 'fx6:...' (nw::snd's
AppendEffect for a DSP reverb, 0x004082C8, and a DSP delay, 0x00408254, which the framework part's hand-off, 0x0048F0B0,
calls). nw::snd's other AppendEffect overloads (0x004083B0, 0x00408368, 0x004083F8) stop as not ported, as ours do. 'pprep' prints the blocks the prepare made (bytes it wrote marked) and, whole, the words it may change in
objects that were there before (PIECES); 'pvol' the players' volumes.
"""
import struct

import arm_original
import block_compare
import startup_sound

PREPARE = 0x004EC564
RAMP_SET = 0x0010C7F8
SOUND_PTR = 0x00711F50
AT = arm_original.HEAP + 0x60000
PLAYERS = AT                       # up to 0x40 players of 0x5C bytes
SNDHEAP = AT + 0x2000
ARCHIVE = AT + 0x2100
BUSES = AT + 0x2200                # the array of two bus pointers
BUS0, BUS1 = AT + 0x2240, AT + 0x2280
OWNER = AT + 0x22C0
BX_LR = 0xE12FFF1E
NODE_OFFSET = 0x10                 # the holder's node (+0x10), each bus list's offset
STARTED = 0x00714CB5                # the byte 0x00408458 reads
LIBRARY = [0x0057F260, 0x0056D3E4, 0x00495BD0, 0x0041E1C4, 0x0041E178, 0x004082C8, 0x00408254]
APPEND_OTHERS = [0x004083B0, 0x00408368, 0x004083F8]   # nw::snd's AppendEffect for the other kinds
FACTORY, ATTACH, RELEASE, APPEND, HAND_OFF = 0x00493800, 0x0048C7F8, 0x0048C91C, 0x0048CD04, 0x0048F0B0


def bus_pieces(bus):
    return [(bus + 8, 1), (bus + 0xC, 0xC), (bus + 0x1C, 0xC), (bus + 0x2C, 0xC), (bus + 0x3C, 1)]


class SoundPrep:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (AT, 0x3000)])
        self.hooks, self.patched = [], {}
        self.answers = None
        self.players = 0
        self.free = [0, 0]
        self.ids = {}   # names given their own id (startup_soundcmd.py's 'sid')

    def reset(self):
        self.close()
        self.answers, self.players, self.ids, self.free = None, 0, {}, [0, 0]

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        if self.hooks:
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.patched = [], {}

    def _hook(self, handler):
        def hook(uc, pc, size, user):
            handler()
        return hook

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        handlers = dict(zip(LIBRARY, (self.on_archive, self.on_item_id, self.on_load, self.on_save, self.on_heap_level, self._fx('fx5'),
                                      self._fx('fx6'))))
        handlers[0x0056D50C], handlers[0x0040BE08] = self.on_bus_free, self.on_update
        for a in handlers:
            if a == 0x0056D3E4:   # left to run when there is no archive: it reads through null, as on the 3DS
                continue
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
        for a in APPEND_OTHERS:
            handlers[a] = self._stop(a)
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, self._hook(h), None, a, a) for a, h in handlers.items()]
        o.uc.ctl_flush_tb()

    def _stop(self, at):
        def handler():
            raise self.fault('notported@%x' % at)
        return handler

    # --- the library's answers ---
    def on_archive(self):
        o = self.orig
        o.calls.append('ar:%x' % o.reg(0))
        o.ret(ARCHIVE if self.answers['archive'] else 0)

    def on_item_id(self):
        o = self.orig
        if not o.reg(0):
            return
        name = o.cstr(o.reg(1))
        o.calls.append('id:%x,%s' % (o.reg(0), name))
        o.ret(self.ids.get(name, self.answers['id']))
        o.uc.reg_write(o.A.UC_ARM_REG_PC, o.uc.reg_read(o.A.UC_ARM_REG_LR))

    def on_bus_free(self):   # 0x0056D50C(the sound thread, bus)
        o = self.orig
        o.calls.append('bf:%x' % o.reg(1))
        o.ret(self.free[o.reg(1)])

    def on_update(self):
        self.orig.calls.append('up:%x' % self.orig.reg(0))

    def on_load(self):
        o = self.orig
        o.calls.append('ld:%x,%x,%x,%x,%x' % (o.reg(0), o.reg(1), o.reg(2), o.reg(3), o.stack(0)))
        o.ret(1)

    def on_save(self):
        o = self.orig
        o.calls.append('hs:%x' % o.reg(0))
        o.ret(self.answers['level'])

    def on_heap_level(self):
        o = self.orig
        o.calls.append('hl:%x,%x' % (o.reg(0), o.reg(1)))

    def _fx(self, tag):
        def handler():
            o = self.orig
            bus = o.reg(0)
            o.calls.append('%s:%x,%x,%x' % (tag, bus, o.reg(1), o.reg(2)))
            o.ret(self.answers['fx'][bus] if bus in (0, 1) else 0)
        return handler

    # --- the operations ---
    def op(self, kind, rest):
        o = self.orig
        words = [int(w, 16) for w in rest.split()]
        if kind == 'popen':
            p, archive, item, level, f0, f1, b0, b1 = words
            self.answers = {'archive': archive, 'id': item, 'level': level, 'fx': [f0, f1]}
            self.players = p
            if not self.hooks:
                self._install()
            s = o.u32(SOUND_PTR)
            part24, part30 = o.u32(s + 0x24), o.u32(s + 0x30)
            for i in range(p):
                o.o.write(PLAYERS + 0x5C * i, bytes(0x5C))
                o.o.write(PLAYERS + 0x5C * i + 0x3C, struct.pack('<f', 1.0))
            o.put(part24 + 0x1C, p)
            o.put(part24 + 0x20, PLAYERS)
            o.put(part24 + 0x144, SNDHEAP)
            o.put(part30 + 0x18, BUSES)
            o.o.write(BUSES, struct.pack('<2I', BUS0, BUS1))
            for bus, ident, busy in ((BUS0, 0, b0), (BUS1, 1, b1)):
                o.o.write(bus, bytes(0x40))
                o.put(bus + 4, OWNER)
                o.o.write(bus + 8, bytes([ident]))
                for head in (0xC, 0x1C, 0x2C):
                    o.o.write(bus + head, struct.pack('<4I', bus + head, bus + head, 0, NODE_OFFSET))
                if busy == 1:
                    o.put(bus + 0x34, 1)
                o.o.write(bus + 0x3C, bytes([1 if busy == 2 else 0]))
            o.put(OWNER + 0x14, o.u32(s + 0x20))
            return '-', [], False
        if kind == 'pprep':
            n = words[0]
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                s = o.u32(SOUND_PTR)
                pieces = self.pieces(s)   # where they are now: the prepare does not move them
                heaps_before = set(startup_sound.heaps(o.u32, self.roots))
                before = self._used()
                self.watch.clear()
                self.watch.start()
                try:
                    o.call(PREPARE, [s])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                made = sorted(self._used() - before)
                for h in set(startup_sound.heaps(o.u32, self.roots)) - heaps_before:   # its object is in its block
                    made = [b for b in made if not b[0] <= h < b[0] + b[1]]
                o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made), self.whole(pieces)) if x)
            return answer, [o.root()], False
        if kind == 'pvol':
            k, v = words
            s = o.u32(SOUND_PTR)
            volumes = o.u32(s + 0x24) + 0x16C
            ramp = o.u32(o.u32(volumes + 8) + 4 * k) if k < o.u32(volumes) else 0
            if ramp:
                try:
                    o.o.call(RAMP_SET, [ramp, 0], [v])
                except RuntimeError as e:
                    raise self.fault('fault@%x' % o.uc.reg_read(o.A.UC_ARM_REG_PC)) from e
            o.bl = self.whole([(PLAYERS + 0x5C * i + 0x3C, 4) for i in range(self.players)])
            return '-', [], False
        if kind == 'pbusy':
            b, v = words
            bus = (BUS0, BUS1)[b]
            o.put(bus + 0x34, 1 if v == 1 else 0)
            o.o.write(bus + 0x3C, bytes([1 if v == 2 else 0]))
            return '-', [], False
        if kind == 'pfree':
            self.free = words[:2]
            o.o.write(STARTED, bytes([words[2]]))
            return '-', [], False
        if kind == 'pput':
            h, b, l = words
            head = (BUS0, BUS1)[b] + 0xC + 0x10 * l
            node = o.u32(o.u32(o.u32(SOUND_PTR) + 0x50) + (0x68, 0x70)[h]) + NODE_OFFSET
            if o.u32(node + 4):   # running since the prepare, on the bus of its own number
                o.call(0x0010F1F8, [node])
                was = (BUS0, BUS1)[h] + 0x1C
                o.put(was + 8, o.u32(was + 8) - 1)
            o.call(0x0010F1DC, [head, node])
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'pnod':
            volumes = o.u32(o.u32(SOUND_PTR) + 0x24) + 0x16C
            o.put(o.u32(o.u32(volumes + 8) + 4 * words[0]) + 0x14, 0)
            return '-', [], False
        if kind == 'pset':
            volumes = o.u32(o.u32(SOUND_PTR) + 0x24) + 0x16C
            o.o.call(RAMP_SET, [o.u32(o.u32(volumes + 8) + 4 * words[0]), words[2]], [words[1]])
            return '-', [], False
        if kind == 'pcalc':
            s = o.u32(SOUND_PTR)
            o.sound_parts = True
            try:
                o.call(0x00320F20 if words[0] else 0x0048CBFC, [o.u32(s + (0x24 if words[0] else 0x30))])
            finally:
                o.sound_parts = False
            volumes = o.u32(s + 0x24) + 0x16C
            o.bl = self.whole(self.objects(o.u32(s + 0x50)) +
                              [(o.u32(o.u32(volumes + 8) + 4 * i) + 4, 0x10) for i in range(o.u32(volumes))] +
                              [(PLAYERS + 0x5C * i + 0x3C, 4) for i in range(self.players)])
            return '-', [], False
        if kind == 'pparam':
            h, off, v = words
            obj = o.u32(o.u32(o.u32(SOUND_PTR) + 0x50) + (0x6C, 0x74)[h])
            if off == (0x24, 0x10)[h]:
                o.o.write(obj + off, bytes([v & 0xFF]))
            else:
                o.put(obj + off, v)
            return '-', [], False
        if kind in ('pfx', 'pattach', 'prelease', 'pappend', 'phand'):
            s = o.u32(SOUND_PTR)
            m1 = o.u32(s + 0x50)
            holder = o.u32(m1 + (0x68, 0x70)[words[0]]) if words[0] < 2 else 0
            n = words[-1] if kind in ('pfx', 'pappend') else 0
            heap = 0
            if kind in ('pfx', 'pappend'):
                heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0]) if n else o.u32(m1 + 0x64)
            if kind == 'pfx':
                params = {0: 0, 5: o.u32(m1 + 0x6C), 6: o.u32(m1 + 0x74)}[words[2]]
                r = o.call(FACTORY, [holder, words[1], params, heap])
            elif kind == 'pattach':
                r = o.call(ATTACH, [holder])
            elif kind == 'prelease':
                o.call(RELEASE, [holder])
                r = 0
            elif kind == 'phand':
                r = o.call(HAND_OFF, [o.u32(s + 0x20), words[1], holder])
            else:
                r = o.call(APPEND, [s, words[1], holder, heap])
            o.bl = self.whole(self.objects(m1))
            return '%x' % (r & 0xFF if kind != 'prelease' else 0), [o.root()], False
        return '-', [], False

    def objects(self, m1):
        """After a direct call: each holder's members, its wrapper, effect and buffer record whole, the two buses."""
        o = self.orig
        out = []
        for h in (o.u32(m1 + 0x68), o.u32(m1 + 0x70)):
            if not h:
                continue
            out += [(h + 4, 0x14), (h + 0x18, 1), (h + 0x1C, 4)]
            w, rec = o.u32(h + 4), o.u32(h + 8)
            if w:
                out.append((w, 0xC))
                if o.u32(w + 4):
                    out.append((o.u32(w + 4), 0x14))
            if rec:
                out.append((rec, 0x1C))
        for bus in (BUS0, BUS1):
            out += bus_pieces(bus)
        return out

    def pieces(self, s):
        """The words the prepare may change in objects made before it: the singleton's level and flag, the archive
        player's three arrays, the first music machine's heap and flag, its two holders and two parameter blocks, the
        two buses."""
        o = self.orig
        part24, m1 = o.u32(s + 0x24), o.u32(s + 0x50)
        out = [(s + 0x10, 0x10), (s + 0x78, 1)]
        if part24:
            out.append((part24 + 0x16C, 0x3C))
        if m1:
            out += [(m1 + 0x64, 4), (m1 + 0xD8, 1)]
            reverb, rparams, delay, dparams = (o.u32(m1 + off) for off in (0x68, 0x6C, 0x70, 0x74))
            for h in (reverb, delay):
                if h:
                    out += [(h + 4, 0x14), (h + 0x18, 1), (h + 0x1C, 4)]
            if rparams:
                out.append((rparams + 4, 0x21))
            if dparams:
                out.append((dparams + 4, 0xD))
        for bus in (BUS0, BUS1):
            out += bus_pieces(bus)
        return out

    def whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, size).hex(), '1' * size) for at, size in sorted(pieces))

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}
