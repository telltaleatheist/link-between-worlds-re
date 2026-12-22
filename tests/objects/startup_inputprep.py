"""The input task (src/game/sead/controller_mgr.h) on the original's side of startup_run.py, after main, made as the root
task's request makes it (0x0048E718: the factory 0x006887A8 with a null word, then the callback 0x0048D1EC) and
prepared (0x0048D288):

  'ihook'                  nn::hid's calls hooked as below from now on (the static initializer run first, as for
                           'iprep'), for what runs later: the root task's prepare makes the input task itself
  'iprep n'                a heap of n bytes in the first root heap, current meanwhile: the factory run in it, the
                           callback, and the prepare; every block made is printed (bytes it wrote marked) with the
                           instance word (0x00714EE8)
  'idel'                   the last task destroyed through its first vtable slot (0x0048D484; its block not freed): the
                           instance word
  'icalc n v0..v16'        n frames of the task's method (0x0048D210), the reads answering v (below); then the blocks
                           'iprep' made, every byte written since it marked
  'istick lx ly rx ry prev hold release'
                           the controller's sticks, thresholds and stick direction bits (20 and 24, as its base's
                           constructor 0x00489C30 gives them before 0x0048D77C turns them off) set, and its derived bits
                           (0x0048F7D4) worked out from `prev`, the pointer off before: the blocks as for 'icalc'
  'ibound x0 y0 x1 y1 f'   the controller's pointer bound set and `f` put in its pointer flags (both as sead's
                           setPointerBound and invalidatePointer leave them): the blocks
  'itkey b'                made up (every maker gives bit 15): the touch key's pad bit (+0x104) set to b: the blocks
  'irep d p'               every pad bit's repeat delay and pulse set, as sead's setPadRepeat leaves them: the blocks
  'iclamp m0 m1 m2 M0 M1 M2 mode range scale radius speed last change'
                           the pad reader's clamp (+0x0C of the reader at +0x14 of the device) set: the three minimums
                           and maximums, the mode, the stick's travel and its five floats (as bits), as a game that
                           changed them would leave them: the blocks
  'iatan t'                sead's atan (0x004905E0) of the float with bits t: its answer
  'ymake n'                a heap of n bytes in the first root heap, current meanwhile: the game's input singleton
                           made (0x0019AB64 with no heap); the blocks 'iprep' made and the singleton's, with its two
                           words (0x007124F0); from then on 'icalc' compares the singleton's blocks too
  'ybuf n'                 a heap of n bytes, and the singleton's buffer made in it (0x0019ACC8): the blocks
  'yen i v'                the singleton's wrapper i enabled (v 1) or not (its byte at +0x144, as sead's setEnable
                           leaves it): the blocks
  'yreg i c'               wrapper i registered again with the first controller (0x004981A4), copying its repeat
                           settings when c is not 0: the blocks
  'ysize f10 f1c f20 f22 a b'
                           the settings' words at +0x10 and +0x1C and halfwords at +0x20 and +0x22 set, then their
                           buffer's size worked out (0x003E41D0) with `a` and `b`: its answer, and the blocks
  'ydel'                   the singleton's disposer destroyed through its first vtable slot (0x0019ABC8; its block not
                           freed): the blocks 'iprep' made and the two words

nn::hid's calls are hooked (their code replaced by a return) and logged in the calls, in order: its start (0x00101434,
'hi'), the touch panel's device (0x003D37F4, 'td', which answers the 3DS's 0x0079D0A0) and the accelerometer reader's
constructor (0x003D52C4, 'ac', which answers the reader it was given, as on the 3DS). The pad reader's constructor
(0x003D5684) and its device's word (0x003D55A8) run as they are. Each frame's reads are hooked the same way, answering
what 'icalc' gives, in this order: the pad's entries from the HID layer under nn::hid's own pad read (0x003E5F2C, 'rp'
with the count asked for: v0 how many there are, written to the word its r3 names, v1 the buttons held, v2 and v3 the
Circle Pad's raw numbers, written when v0 is above 0), the touch panel (0x003D48F4, 'rt': v6 the answer, v7 x, v8 y,
v9 touched), the accelerometer (0x003D4D38, 'ra': v10 the answer, v11 to v13) and its
conversion (0x003D4DFC, 'cv' with the count and the raw numbers: v14 to v16, float bits); the debug pad's read
(0x003D3904, 'rd') answers 0, though the device's constructor makes no debug pad reader. The system's bytes the pad read
looks at are written for 'icalc''s frames and put back after: v4 at 0x007258EB, v5's low byte at 0x0071483A and its
next at 0x00714859. The first 'iprep' runs the static initializer 0x005EDD90 first, as the 3DS's start-up
does before main (the emulator's start does not run it): it sets the pointer that is not on the panel (0x00714EC8,
0x00714ED0) that the controller's constructor copies.
"""
import struct

import block_compare
import startup_sound

FACTORY, CALLBACK, PREPARE = 0x006887A8, 0x0048D1EC, 0x0048D288
INITIALIZER = 0x005EDD90
INSTANCE = 0x00714EE8
GAME_INPUT = 0x007124F0   # the game's input singleton, its disposer
GAME_INPUT_MAKE, GAME_INPUT_BUFFER, WRAPPER_REGISTER, SETTINGS_SIZE = 0x0019AB64, 0x0019ACC8, 0x004981A4, 0x003E41D0
TOUCH_DEVICE = 0x0079D0A0
SYSTEM_BYTES = (0x007258EB, 0x0071483A, 0x00714859)   # what the pad read looks at (src/game/sdk/input_library.h)
BX_LR = 0xE12FFF1E


class InputPrep:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, ctx, make):
        self.orig, self.name, self.hm, self.roots = orig, name, heap_mgr_ptr, roots
        self.ctx, self.make = ctx, make
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (INSTANCE, 4), (GAME_INPUT, 8)])
        self.hooks, self.patched = [], {}
        self.task = 0
        self.frame = [0] * 17
        self.made = []
        self.made_game_input = []
        self.game_input = False

    def reset(self):
        self.close()
        self.task = 0
        self.frame[:] = [0] * 17
        self.made = []
        self.made_game_input = []
        self.game_input = False

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        if self.hooks:
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.patched = [], {}

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig

        def logged(tag, answer):
            def hook(uc, pc, size, user):
                o.calls.append(tag + ':')
                if answer is not None:
                    o.ret(answer())
            return hook

        v = self.frame

        def pad(uc, pc, size, user):   # the HID layer's entries: how many in the word at r3, the newest at r1
            o.calls.append('rp:%x' % o.reg(2))
            if 0 < v[0] < 0x80000000:
                o.o.write(o.reg(1), struct.pack('<IIIHH', v[1], 0, 0, v[2] & 0xFFFF, v[3] & 0xFFFF))
            o.o.write(o.reg(3), struct.pack('<I', v[0]))

        def touch(uc, pc, size, user):
            o.calls.append('rt:')
            o.o.write(o.reg(1), struct.pack('<HHB', v[7] & 0xFFFF, v[8] & 0xFFFF, v[9] & 0xFF))
            o.ret(v[6])

        def accel(uc, pc, size, user):
            o.calls.append('ra:')
            o.o.write(o.reg(1), struct.pack('<HHH', v[11] & 0xFFFF, v[12] & 0xFFFF, v[13] & 0xFFFF))
            o.ret(v[10])

        def convert(uc, pc, size, user):
            raw = struct.unpack('<HHH', o.o.read(o.reg(3), 6))
            o.calls.append('cv:%x,%x,%x,%x' % ((o.reg(2),) + raw))
            o.o.write(o.reg(1), struct.pack('<3I', v[14], v[15], v[16]))

        def debug(uc, pc, size, user):
            o.calls.append('rd:')
            o.ret(0)

        handlers = {
            0x003E5F2C: pad, 0x003D48F4: touch, 0x003D4D38: accel, 0x003D4DFC: convert, 0x003D3904: debug,
            0x00101434: logged('hi', None),
            0x003D37F4: logged('td', lambda: TOUCH_DEVICE),
            0x003D52C4: logged('ac', lambda: o.reg(0)),
        }
        for a in handlers:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
        self.hooks = [o.uc.hook_add(UC_HOOK_CODE, h, None, a, a) for a, h in handlers.items()]
        o.uc.ctl_flush_tb()

    def op(self, kind, rest):
        o = self.orig
        if kind == 'ihook':   # nn::hid's calls hooked from now on, for what runs later (the root task's prepare)
            if not self.hooks:
                self._install()
                o.call(INITIALIZER, [])
            return '-', [], False
        if kind == 'iprep':
            if not self.hooks:
                self._install()
                o.call(INITIALIZER, [])
            n = int(rest, 16)
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                o.o.write(self.make, struct.pack('<6I', heap, 0, 0, 0, 0, 0))
                o.o.write(self.ctx, struct.pack('<3I', self.make, 0, 0))
                heaps_before = set(startup_sound.heaps(o.u32, self.roots))
                before = self._used()
                self.watch.clear()
                self.watch.start()
                try:
                    task = o.call(FACTORY, [self.ctx])
                    answer += ',%x' % task
                    if task:
                        o.call(CALLBACK, [task])
                        o.call(PREPARE, [task])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                self.task = task
                if task:
                    made = sorted(self._used() - before)
                    for h in set(startup_sound.heaps(o.u32, self.roots)) - heaps_before:
                        made = [b for b in made if not b[0] <= h < b[0] + b[1]]
                    self.made = made
                    o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                                self.whole([(INSTANCE, 4)])) if x)
            return answer, [o.root()], False
        if kind in ('icalc', 'istick', 'ibound', 'itkey', 'irep'):
            x = [int(w, 16) for w in rest.split()] + [0] * 18
            if not self.task:
                return '-', [], False
            ctrl = o.u32(o.u32(self.task + 0xD8))
            base = ctrl + 4
            self.watch.start()
            try:
                if kind == 'icalc':
                    self.frame[:] = x[1:18]
                    was = {a: o.o.read(a, 1) for a in SYSTEM_BYTES}
                    for a, b in zip(SYSTEM_BYTES, (x[5], x[6], x[6] >> 8)):
                        o.o.write(a, bytes([b & 0xFF]))
                    try:
                        for _ in range(x[0]):
                            o.call(0x0048D210, [self.task])
                    finally:
                        for a, b in was.items():
                            o.o.write(a, b)
                elif kind == 'istick':
                    o.o.write(base + 0xE8, struct.pack('<4I', x[5], x[5], x[6], x[6]))
                    o.o.write(base + 0xFC, struct.pack('<2I', 0x14, 0x18))
                    o.o.write(base + 0x118, struct.pack('<4I', *x[:4]))
                    o.call(0x0048F7D4, [base, x[4], 0])
                elif kind == 'itkey':
                    o.put(base + 0x104, x[0])
                elif kind == 'irep':
                    o.o.write(base + 0xA8, bytes([x[0] & 0xFF] * 32 + [x[1] & 0xFF] * 32))
                else:
                    o.o.write(base + 0x18, struct.pack('<4I', *x[:4]))
                    o.o.write(base + 0xC, struct.pack('<I', o.u32(base + 0xC) | x[4]))
            finally:
                self.watch.stop()
            o.bl = self._line()
            return '-', [], False
        if kind in ('ymake', 'ybuf'):
            n = int(rest, 16)
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                before = self._used()
                heaps_before = set(startup_sound.heaps(o.u32, self.roots))
                self.watch.start()
                try:
                    if kind == 'ymake':
                        prev = o.call(0x0010983C, [mgr, heap])
                        try:
                            answer += ',%x' % o.call(GAME_INPUT_MAKE, [0])
                        finally:
                            o.call(0x0010983C, [mgr, prev])
                        self.game_input = True
                    elif o.u32(GAME_INPUT):
                        o.call(GAME_INPUT_BUFFER, [o.u32(GAME_INPUT), heap])
                finally:
                    self.watch.stop()
                if self.task:
                    made = self._used() - before
                    for h in set(startup_sound.heaps(o.u32, self.roots)) - heaps_before:
                        made = {b for b in made if not b[0] <= h < b[0] + b[1]}
                    self.made_game_input = sorted(set(self.made_game_input) | made)
                    o.bl = self._line()
            return answer, [o.root()], False
        if kind in ('yen', 'yreg'):
            i, v = (int(w, 16) for w in rest.split())
            single = o.u32(GAME_INPUT)
            if single and self.task and i < 4:
                w = single + 0x10 + 0x190 * i
                self.watch.start()
                try:
                    if kind == 'yen':
                        o.o.write(w + 0x144, bytes([v & 0xFF]))
                    else:
                        o.call(WRAPPER_REGISTER, [w, o.u32(o.u32(self.task + 0xD8)), v])
                finally:
                    self.watch.stop()
                o.bl = self._line()
            return '-', [], False
        if kind == 'ysize':
            x = [int(w, 16) for w in rest.split()]
            single = o.u32(GAME_INPUT)
            if not single:
                return '-', [], False
            s = single + 0x674
            self.watch.start()
            try:
                o.o.write(s + 0x10, struct.pack('<I', x[0]))
                o.o.write(s + 0x1C, struct.pack('<I', x[1]))
                o.o.write(s + 0x20, struct.pack('<HH', x[2] & 0xFFFF, x[3] & 0xFFFF))
                answer = '%x' % o.call(SETTINGS_SIZE, [s, x[4], x[5]])
            finally:
                self.watch.stop()
            if self.task:
                o.bl = self._line()
            return answer, [], False
        if kind == 'ydel':
            disposer = o.u32(GAME_INPUT + 4)
            self.watch.start()
            try:
                if disposer:
                    o.call(o.u32(o.u32(disposer)), [disposer])
            finally:
                self.watch.stop()
            self.made_game_input = []   # the singleton's block is the heap's again: what is left there is not compared
            o.bl = ' '.join(y for y in (block_compare.blocks_line(o.o, self.watch, self.made) if self.task else '',
                                        self.whole([(INSTANCE, 4)]) if self.task else '',
                                        self.whole([(GAME_INPUT, 8)])) if y)
            return '-', [], False
        if kind == 'iclamp':
            x = [int(w, 16) for w in rest.split()] + [0] * 13
            if not self.task:
                return '-', [], False
            clamp = o.u32(self.task + 0xC4) - 4 + 0x20   # the first device (its node at +4), its reader's clamp
            self.watch.start()
            try:
                o.o.write(clamp, struct.pack('<6HBxH5I', *[w & 0xFFFF for w in x[:6]], x[6] & 0xFF, x[7] & 0xFFFF,
                                             *x[8:13]))
            finally:
                self.watch.stop()
            o.bl = self._line()
            return '-', [], False
        if kind == 'iatan':
            return '%x' % o.o.call(0x004905E0, [], [int(rest, 16)])[0], [], False
        if kind == 'idel':
            if self.task:
                o.call(o.u32(o.u32(self.task)), [self.task])
            self.task = 0
            o.bl = self.whole([(INSTANCE, 4)])
            return '-', [], False
        return '-', [], False

    def _line(self):
        """The blocks 'iprep' and 'ymake' made, the instance word, and the singleton's two words once it is made."""
        words = [(INSTANCE, 4)] + ([(GAME_INPUT, 8)] if self.game_input else [])
        line = block_compare.blocks_line(self.orig.o, self.watch, self.made + self.made_game_input)
        return ' '.join(y for y in (line, self.whole(words)) if y)

    def whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, size).hex(), '1' * size) for at, size in sorted(pieces))

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}
