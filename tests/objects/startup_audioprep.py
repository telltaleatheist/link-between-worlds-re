"""The AudioTask's prepare (0x004A081C) and the audio manager it makes and starts (src/game/sound/audio_mgr.h), on the
original's side of startup_run.py, after main has made the sound system:

  'aopen a v m ws us pm sb ua s3 ok'   the library's answers, the same on both sides: an open archive (a 1) or none
                           (0), whether it is available (v), nn::snd's output mode (m), the sizes nw::snd asks for: the
                           sound system's work (ws), the user work (us), the archive player's memory (pm), the stream
                           buffer (sb), the user area (ua), the 3D manager's work (s3), and whether the 3D manager
                           starts (ok)
  'aset o off v'           a member of the sound system's objects set before the prepare: o is f (the framework part,
                           +0x20), h (the archive holder, +0x2C), b (the bus part, +0x30), l (the list object, +0x28,
                           whose words are cleared to 0 so the manager makes its own parts) or p (the archive player,
                           +0x24: 'aset p 1c n' gives it n sound players at PLAYERS); bytes for f +0x5C and h +0x04;
                           'aset h 8 1' gives the holder the first root heap, 'aset l 1c 0' empties the list's count
  'aset m 38 v'            the audio manager's started byte
  'aprep n p'              a heap of n bytes in the first root heap, current meanwhile, and the prepare run in it for a
                           task whose word (+0x2C) is the list object (p 1) or null (0)
  'afade f t n i b s'      the fade at 0x007A3AAC set (from and to by their bits, frames, frame), the third part's +0x08
                           and +0x09 set to b and s, and its update (0x00493D8C) run
  'atick s f0 f1'          a frame of the AudioTask (0x004A07E0): nw::snd's sound system running (s 1) or not, aux buses 0
                           and 1 free or not; the sound system's two parts with no port answered
  'aslot b'                the third part's +0x08 set to b and its slot +0x14 (0x0057EE84) asked
  'abus b n'               the bus part's (+0x30) bus b given n effects running (its running list's count, +0x24),
                           as the bus part's stop reads it
  'adel s'                 the manager deleted (0x0049E800), with its started byte (+0x38) set to s first
  'aheap s'                the same, through the heap that holds it destroyed (its disposer, 0x0049E84C)

The library's calls are hooked (their code replaced by a return) and logged in the calls, with their arguments, in
order (see LOG). 'aprep' prints the blocks the prepare made (bytes it wrote marked) and, whole, the words it may change in
objects that were there before (pieces()).
"""
import struct

import arm_original
import block_compare
import startup_sound
import startup_soundprep

PREPARE, CREATE, DELETE = 0x004A081C, 0x0049E74C, 0x0049E800
UPDATE, SLOT14 = 0x00493D8C, 0x0057EE84
HEAP_DESTROY = 0x0049CAF8              # the ExpHeap's destroy (slot +0x10)
SOUND_PTR, PAIR, FADE = 0x00711F50, 0x007165A0, 0x007A3AAC
AT = arm_original.HEAP + 0x64000
TASK = AT                          # the task: only its word at +0x2C is read
ARCHIVE = startup_soundprep.ARCHIVE    # the archive the library says is open
SNDHEAP = startup_soundprep.SNDHEAP    # the sound heap the library makes
PLAYERS = startup_soundprep.PLAYERS    # 'aset p': the sound players (0x5C bytes each)
BX_LR = 0xE12FFF1E
SLOT_HEAP_RELEASE = 13                 # arm_original's stub slot for the sound heap's release


def words(o, at, n):
    return ','.join('%x' % o.u32(at + 4 * i) for i in range(n))


class AudioPrep:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (PAIR, 8)])
        self.hooks, self.patched = [], {}
        self.answers = None
        self.heap = 0
        self.free = [0, 0]

    def reset(self):
        self.close()
        self.answers, self.heap = None, 0

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        if self.hooks:
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.patched = [], {}

    # --- the library's answers ---
    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig

        def logged(tag, key=None, args=None):   # the answer looked up at each call ('aopen' may change it)
            def handler():
                o.calls.append(tag + ':' + args())
                if key == 'a':
                    o.ret(ARCHIVE if self.answers['a'] else 0)
                elif key:
                    o.ret(self.answers[key])
            return handler

        r = o.reg
        params = lambda i: words(o, r(i), 9)   # noqa: E731
        handlers = {
            0x0057F260: logged('ar', 'a', lambda: '%x' % r(0)),
            0x003DE268: logged('sn', None, lambda: ''),
            0x00408468: logged('ws', 'ws', lambda: params(0)),
            0x00408030: logged('ss', None, lambda: '%s,%x,%x' % (params(0), r(1), r(2))),
            0x0040854C: logged('us', 'us', lambda: params(0)),
            0x004084F8: logged('uw', None, lambda: '%s,%x,%x' % (params(0), r(1), r(2))),
            0x003DDB5C: logged('mv', None, lambda: '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0)),
            0x003DE2D0: logged('x2d0', None, lambda: '%x' % r(0)),
            0x003DE120: logged('om', 'm', lambda: ''),
            0x004102BC: logged('so', None, lambda: '%x,%x' % (r(0), r(1))),
            0x004959A8: logged('op1', None, lambda: '%x,%x,%x,%x' % (r(0), r(1), r(2), r(3))),
            0x00495834: logged('op3', None, lambda: '%x,%x,%x,%x' % (r(0), r(1), r(2), r(3))),
            0x00495B14: logged('op2', None, lambda: '%x,%x,%x' % (r(0), r(1), r(2))),
            0x0056A0D0: logged('pm', 'pm', lambda: '%x,%x' % (r(0), r(1))),
            0x00569F3C: logged('sb', 'sb', lambda: '%x,%x,%x' % (r(0), r(1), r(2))),
            0x0056A0A0: logged('ua', 'ua', lambda: '%x,%x,%x' % (r(0), r(1), r(2))),
            0x00409DE4: logged('su', None, lambda: '%x,%s' % (r(0), words(o, r(1), 9))),
            0x00495760: self.on_sound_heap,
            0x00407AB8: logged('sa', None, lambda: '%x,%x' % (r(0), r(1))),
            0x00408F50: logged('3w', 's3', lambda: '%x,%x' % (r(0), r(1))),
            0x00408EC4: logged('3s', 'ok', lambda: '%x,%x,%x,%x' % (r(0), r(1), r(2), r(3))),
            # the teardown's ('adel', 'aheap')
            0x00569F1C: self.on_player_available,
            0x0040C0CC: logged('pf', None, lambda: '%x' % r(0)),
            0x0040855C: logged('sf', None, lambda: ''),
            0x003D2F98: logged('nf', None, lambda: ''),
            0x00412E98: logged('ce', None, lambda: '%x,%x' % (r(0), r(1))),
            0x0056D50C: self.on_bus_free,
            0x0040BE08: logged('up', None, lambda: '%x' % r(0)),
            0x00409008: logged('3f', None, lambda: '%x' % r(0)),
        }
        for a in list(o.prep.patched):   # one hook a call: the sound prepare's (popen), when it is in, answers it
            handlers.pop(a, None)
        for a in handlers:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
        handlers[0x00569658] = self.on_available   # left to run on no archive: it reads through null, as on the 3DS
        # The sound heap's slot +0x04 (its deleting destructor, 0x004945B0): a stub, through a vtable the heap points at.
        release = o.o.stub([BX_LR], slot=SLOT_HEAP_RELEASE)
        o.o.write(release + 0x20, struct.pack('<2I', 0, release))
        o.put(SNDHEAP, release + 0x20)
        handlers[release] = logged('rh', None, lambda: '%x' % r(0))
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, self._hook(h), None, a, a) for a, h in handlers.items()]
        o.uc.ctl_flush_tb()

    def _hook(self, handler):
        def hook(uc, pc, size, user):
            handler()
        return hook

    def on_bus_free(self):
        o = self.orig
        o.calls.append('bf:%x' % o.reg(1))
        o.ret(self.free[o.reg(1)])

    def on_sound_heap(self):
        o = self.orig
        o.calls.append('sh:%x,%x,%x' % (o.reg(0), o.reg(1), o.reg(2)))
        o.put(o.reg(0) + 0x144, SNDHEAP)

    def on_player_available(self):   # 0x00569F1C: the archive held by nw::snd's archive player, and available
        o = self.orig
        o.calls.append('pa:%x' % o.reg(0))
        o.ret(1 if self.answers['a'] and self.answers['v'] else 0)

    def on_available(self):
        o = self.orig
        if not o.reg(0):
            return
        o.calls.append('av:%x' % o.reg(0))
        o.ret(self.answers['v'])
        o.uc.reg_write(o.A.UC_ARM_REG_PC, o.uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- the operations ---
    def op(self, kind, rest):
        o = self.orig
        nums = [int(w, 16) for w in rest.split()[1 if kind == 'aset' else 0:]]
        s = o.u32(SOUND_PTR)
        if kind == 'aopen':
            self.answers = dict(zip(('a', 'v', 'm', 'ws', 'us', 'pm', 'sb', 'ua', 's3', 'ok'), nums))
            if not self.hooks:
                self._install()
            return '-', [], False
        if kind == 'abus':
            b, n = nums
            bus = o.u32(o.u32(o.u32(s + 0x30) + 0x18) + 4 * b)
            o.put(bus + 0x24, n)   # the running list's count
            return '-', [], False
        if kind == 'aset':
            which = rest.split()[0]
            off, v = nums
            if which == 'm':   # the audio manager's started byte (+0x38)
                o.o.write(o.u32(PAIR) + off, bytes([v]))
                return '-', [], False
            obj = o.u32(s + {'f': 0x20, 'h': 0x2C, 'b': 0x30, 'l': 0x28, 'p': 0x24}[which])
            if which == 'p':
                o.put(obj + 0x20, PLAYERS)
            if (which, off) == ('h', 8):   # the holder's heap: the first root heap (v 1) or none
                v = o.root() if v else 0
            if (which, off) in (('f', 0x5C), ('h', 4), ('p', 0x168)):
                o.o.write(obj + off, bytes([v & 0xFF]))
            else:
                o.put(obj + off, v)
            return '-', [], False
        if kind == 'aprep':
            n, p = nums
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                self.heap = heap
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                o.put(TASK + 0x2C, o.u32(s + 0x28) if p else 0)
                heaps_before = set(startup_sound.heaps(o.u32, self.roots))
                before = self._used()
                self.watch.clear()
                self.watch.start()
                try:
                    o.call(PREPARE, [TASK])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                made = sorted(self._used() - before)
                for h in set(startup_sound.heaps(o.u32, self.roots)) - heaps_before:
                    made = [b for b in made if not b[0] <= h < b[0] + b[1]]
                o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                            self.whole(self.pieces(s))) if x)
            return answer, [o.root()], False
        m = o.u32(PAIR)
        third = o.u32(m + 0x18) if m else 0
        if kind == 'afade':
            f, t, n, i, b, st = nums
            o.o.write(FADE, struct.pack('<4I', f, t, n, i))
            o.o.write(third + 8, bytes([b, st]))
            o.call(UPDATE, [third])
            o.bl = self.whole([(third + 8, 2)])
            return '-', [], False
        if kind == 'atick':
            o.o.write(startup_soundprep.STARTED, bytes([nums[0]]))
            self.free = nums[1:]
            o.sound_parts = True
            try:
                o.call(0x004A07E0, [TASK])
            finally:
                o.sound_parts = False
            return '-', [], False
        if kind == 'aslot':
            o.o.write(third + 8, bytes([nums[0]]))
            return '%x' % (o.call(SLOT14, [third]) & 0xFF), [], False
        if kind in ('adel', 'aheap'):
            if m:
                o.o.write(m + 0x38, bytes([nums[0]]))
            o.call(DELETE if kind == 'adel' else HEAP_DESTROY, [] if kind == 'adel' else [self.heap])
            o.bl = self.whole([(PAIR, 8)])
            return '-', [o.root()], False
        return '-', [], False

    def pieces(self, s):
        """The words the prepare may change in objects made before it: the pair, the list object's parts and list, the
        framework part's work and parameters, the archive player's buffers and sound heap, the holder's manager, the bus
        part, the 3D part's node and work, the 3D manager's listeners and the listener's link."""
        o = self.orig
        out = [(PAIR, 8)]
        links, fw, player, holder, bus, td = (o.u32(s + off) for off in (0x28, 0x20, 0x24, 0x2C, 0x30, 0x34))
        if links:
            out.append((links + 4, 0x20))
        if fw:   # in runs of whole members, the padding left out
            out += [(fw + 0x1C, 0xB), (fw + 0x28, 5), (fw + 0x30, 0x1F), (fw + 0x50, 4), (fw + 0x54, 1), (fw + 0x58, 4), (fw + 0x5C, 2)]
        if player:
            out += [(player + 0x120, 0x20), (player + 0x144, 4)]
        if holder:
            out.append((holder + 0x2C, 4))
        if bus:
            out += [(bus + 4, 0x11), (bus + 0x18, 4)]
        if td:
            out += [(td + 4, 8), (td + 0x14, 4)]
            m3d, listener = o.u32(td + 0xC), o.u32(td + 0x10)
            if m3d:
                out.append((m3d + 0xC, 0xC))
            if listener:
                out.append((listener + 0x64, 8))
        return out

    def whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, size).hex(), '1' * size) for at, size in sorted(pieces))

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}
