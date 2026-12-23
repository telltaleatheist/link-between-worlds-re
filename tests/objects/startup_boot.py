"""The engine singleton (0x0014A834, src/game/app/engine_singleton.h) and the boot records the resource root makes
(0x001E06D0, src/game/app/resource_root.h) on the original's side of startup_run.py, after main:

  'bsing n [t]'  a heap of n bytes in the first root heap (with t 1 the task manager's first heap), current meanwhile, and the singleton made in it (0x0014A834
                 given 0, as its one caller does), the instance words cleared first; the blocks it made and the words it
                 wrote in the globals (the instance, the list the listeners join) are compared
  'bdel'         the singleton's destructor (0x0014A898) run on the instance
  'bdelold'      the destructor run on the singleton there was before the latest 'bsing': the listed count, and whether
                 its second listener's flag is still set
  'bincl h|n'    0x006916F0 on the two texts ('same|n': one text as both)
  'bfind2 e t|u..'  a second factory registered for the text e (0x0048B8B8), 0x0048B814 asked for each text ('@' that
                 factory's own buffer), answering 1 for the first listed factory and 2 for the second, and it taken out
  'bheap'        the heap 'bsing' made destroyed, so its disposers' destructors run
  'blis k'       the first (k 0, 0x00688A00) or the second (1, 0x00688938) listener's destructor on its own
  'bjoin m'      made up (nothing here connects it): the first listener connected, in a list of the test's own with
                 another node after it (m 0), or in no list (m 1)
  'bjoined'      that list's count, whether its first node is the listener and the other node its only one
  'binv v'       the first listener's delegate called with v (0x0068B380): it sets a word and asks the render task
  'bsave n [t]'  a heap of n bytes in the first root heap (with t 1 as 'bsing'), current meanwhile, and the save data made in it (0x004C3914
                 given 0, as its one caller does); the blocks it made, its two words (0x00711DE8), the CRC table and its
                 flag, and the global random generator's state compared
  'bsagain'      0x004C3914 again
  'bsdel'        the save data's disposer's destructor (0x004C3DC0); its two words compared
  'bcoinset r c s t'  the Play Coin library answering as 'bcoin' from now on, for GameCoin, which the root task's
                 prepare starts (Save's file calls are left to the RomFS's hooks: they are the same SDK calls)
  'bcfgset r l c e p f'  nn::cfg answering as 'bcfg' from now on, for what runs later (the root task's prepare)
  'bcfg r l c e p f'  0x00297AD8 on the singleton's settings (+0x2C), nn::cfg's seven reads hooked and logged: the
                 region r, the language l, the country c, the EULA e and the restriction bit p as answers; the simple
                 address's bytes (f + i) and the user name's (3f + i); the settings' bytes compared
  'bprep a b r l c e p f'  0x0014A6A4 on the singleton with the task 'ktask' made last, the task manager (a not 0) and
                 the framework (b not 0) or null, and nn::cfg answering
                 as 'bcfg' (the input task made first), the task's heap current as for its prepare: the engine's words and settings, the three game threads and
                 their queues and OS objects (not their stacks: the original's runs on its own), the thread manager's
                 list, the list the first thread parks in (0x007125B0) and its lock, the CRC table and the random state
                 compared; the input singleton and the save data by their words only (their own tests compare them)
  'bwake'        the parked threads woken the game's way (0x001E2720 on the list at 0x007125B0)
  'bresume i'    game thread i (0 BackgroundLoad, 1 Save) resumed through its slot +0x44 (0x0025D624)
  'bquit i'      game thread i asked to quit (+0x8D set, as the game's code would)
  'bsend i m'    message m sent to game thread i without blocking (0x0048C0EC): it runs its work once more
                 after each of these four: the threads, their queues and OS objects, and the list at 0x007125B0 and its
                 lock compared
  'bev x...'     nn::os's light event (a word pair of the test's own) put through each step: m or a, made for a manual
                 or an automatic clear (0x00104164); s signaled (0x001080D4); t tried (0x0010A884); c cleared
                 (0x0010A8D4); w waited for (0x0010A7BC, given only when signaled: no other thread signals it). Each
                 step's answer and the two words after it
  'bsleep n'     main sleeps n nanoseconds (0x00106394): the threads below it run
  'bask'         GameCoin's next work reads the count (0x0034B258)
  'bspend n'     GameCoin's next work spends n coins (0x0034B268)
  'bunpark i'    game thread i taken out of the parked list (0x001E26CC)
  'bbusy i a'    game thread i put in (a 1, 0x002DF504) or taken out of (a 0, 0x002DF44C) the busy array at 0x00712588
  'bcoin r c s t'  the Play Coin library's answers from now on (its four calls hooked and logged): the read's result
                 r and count c, the spend's result s and count t (no count given for 0xC8A11465)
  'bsv k'        Save asked for state k (1 format, 2 mount, 3 load, 5 write a slot, 6 write the common file) through its
                 request (0x0025D3D8, 0x0025D328, 0x0025D430, 0x0025D380, 0x0025C464); the answer is the request's. Save's
                 file calls are answered by the tests' archive (tests/objects/save_fs_script.py) from the first thread op
                 on, and nn::err's fatal error (0x0010AC24) stops both sides with its result
  'bsopen n'     the save data opened (0x004C36DC) with Save (n not 0: with no thread); whether it keeps Save (+0x10)
  'bsstep'       the save data's status step (0x004C4110)
                 once 'bsfill' has run, the save data from +0x9B8 to its end and the global random generator's state
                 are compared whole after each of these
  'bdelfile i'   slot i deleted (0x004C3824): its answer; the same compared after it
  'bcopyfile f t'  slot f copied to slot t (0x004C3798): the same
  'btfree'       BackgroundLoad destroyed and given back through slot +0x04 (0x003AEAAC), after it ended
  'btdel i'      game thread i destroyed through its vtable's slot +0x00, as a heap's destruction does
                 after each of these too: the threads (a destroyed one without its queue buffer and OS object, given
                 back), the busy array and its flag, the parked list and its lock compared
  'bsfill'       the save data from +0x9B8 to its end filled with a pattern (byte i is i * 0x3B + 0x11), not compared
  'bsput o b...' the bytes b written in the save data at +o (0x9B8 or more), not compared
  'bfs t c...'   results c queued for the archive's calls of letter t; 'bfinfo f d u' the archive described from now on
                 as made with f files, d directories and duplicate data or not (4, 1, 1 until then); 'bfpoke p o b...' bytes b written in its file p
                 at o; 'bfcrc p o n' the CRC-32 of p's bytes o to o + n written after them; 'bftrunc p n' p cut to n
                 bytes; 'bfdel p' p gone (save_fs_script.py); 'bfsum p o n' the CRC-32 of p's bytes o to o + n logged with
                 the calls (a part written with its CRC after it sums to the same whatever it holds: this leaves the CRC out)
  'brand a b c d'  0x0049BB88 on the global random generator with the four words; its state compared
  'brec i text'  boot record i made (0x001E06D0, on the instance the root keeps at 0x00712538) for the name `text`

A record's archive is read from the player's dump (startup_romfs.py) and unpacked by the SZS decompressor; the root's
words and its table of records are compared (the archive's own tables: startup_archive).
"""
import binascii
import struct

BIG_LOAD = 200_000_000   # instructions for a record's load: unpacking takes some 13 a byte (RegionBoot.szs: 7.5 MB)

import arm_original
import block_compare
import save_fs_script
import startup_sound

ENGINE, LISTENERS, ROOT_PTR = 0x00712468, 0x0079DB94, 0x00712538
FRAMEWORK = 0x00714FA8   # the framework (its task manager at +0x1C)
SAVE, CRC_TABLE, CRC_READY, RANDOM = 0x00711DE8, 0x0079D790, 0x00714E80, 0x00715388
SAVE_MAKE, RANDOM_INIT = 0x004C3914, 0x0049BB88
SAVE_OPEN, SAVE_STEP = 0x004C36DC, 0x004C4110
DELETE_FILE = 0x004C3824
COPY_FILE = 0x004C3798
READ_SETTINGS, PREPARE, WAKE_ALL = 0x00297AD8, 0x0014A6A4, 0x001E2720
THREAD_SIZES = (0x110, 0xB4, 0xB8)
THREAD_OPS = ('bwake', 'bresume', 'bquit', 'bsend', 'bsleep', 'bask', 'bspend', 'bunpark', 'bbusy', 'bcoin', 'btdel', 'btfree',
              'bsv', 'bsopen', 'bsstep', 'bdelfile', 'bcopyfile')
STREET = 0x00709EC0   # the file select's StreetPass object
SAVE_OPS = ('bsfill', 'bsput', 'bfs', 'bfinfo', 'bfpoke', 'bfcrc', 'bftrunc', 'bfdel', 'bfsum')
# Save's requests by the state they ask for
SAVE_ASK = {1: 0x0025D3D8, 2: 0x0025D328, 3: 0x0025D430, 5: 0x0025D380, 6: 0x0025C464}
SAVE_FROM, SAVE_SIZE = 0x9B8, 0x4DEC
BUSY, SLEEP, UNPARK, ADD_BUSY, REMOVE_BUSY = 0x00712588, 0x00106394, 0x001E26CC, 0x002DF504, 0x002DF44C
ASK_COUNT, ASK_SPEND = 0x0034B258, 0x0034B268
# The Play Coin library's four calls GameCoin's work makes, with their tags in the call log
# (src/game/sdk/game_coin_library.h)
COIN = {0x003CDEA4: 'go', 0x003CDDC8: 'gr', 0x003CDC80: 'gs', 0x003CDDA0: 'gc'}
NOT_ENOUGH = 0xC8A11465
SEND_MESSAGE = 0x0048C0EC
EVENT = arm_original.HEAP + 0x600   # past the arguments of 'task' (startup_run.TASK_ARG)
EVENT_STEPS = {'m': 0x00104164, 'a': 0x00104164, 's': 0x001080D4, 't': 0x0010A884, 'c': 0x0010A8D4,
               'w': 0x0010A7BC}
GAME_INPUT, THREAD_MGR, PARKED = 0x007124F0, 0x00715430, 0x007125B0
BX_LR = 0xE12FFF1E
# nn::cfg's reads 0x00297AD8 makes, with their tags in the call log (src/game/sdk/system_settings.h)
CFG = {0x003D25A0: 'cr', 0x003D239C: 'cl', 0x003D2360: 'cc', 0x003D2490: 'ca', 0x003D2410: 'ce', 0x003D252C: 'cp',
       0x003D23D8: 'cu'}
CREATE, DISPOSE, MAKE_RECORD, INVOKE = 0x0014A834, 0x0014A898, 0x001E06D0, 0x0068B380
HEAP_DESTROY, ALLOC, DISPOSER_INIT = 0x0049CAF8, 0x0010CF28, 0x0010DA7C
RESOURCE_MGR = 0x007153D0
SAFE_STRING = 0x006F5988
MAKE_RECORD_ROOT = 0x001E1228
AT = arm_original.HEAP + 0x68000
NAME_ARG, TABLE, ARG = AT, AT + 0x400, AT + 0x500
TEXT, NEEDLE = AT + 0x10010, AT + 0x70010     # up to 0x50000 bytes each
FORMAT, WORLD = AT + 0x200, AT + 0x240
JOIN_LIST, JOIN_OTHER = AT + 0x300, AT + 0x310   # 'bjoin': a list and a node


class Boot:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (ENGINE, 8), (LISTENERS, 12), (SAVE, 8),
                                                        (CRC_TABLE, 0x400), (CRC_READY, 1), (GAME_INPUT, 8)])
        self.reset()

    def reset(self):
        self.close()
        self.heap = 0
        self.cfg = [0] * 6
        self.coin = [0] * 4
        self.destroyed = set()
        self.freed = set()
        self.fs = save_fs_script.ScriptFs()
        self.save_filled = False
        self.fs_hooked = False

    def close(self):
        o = self.orig
        for h in getattr(self, 'hooks', []):
            o.uc.hook_del(h)
        for a, v in getattr(self, 'patched', {}).items():
            o.o.write(a, v)
        if getattr(self, 'hooks', []):
            o.uc.ctl_flush_tb()
        self.hooks, self.patched = [], {}
        self.fs_hooked = False
        self.coin_hooked = False
        self.coin_only = False   # 'bcoinset': the coin library hooked without the save archive

    def thread_pieces(self):
        """The three game threads after 'bprep', with the list of the parked and the array of the busy: [(address, size)]."""
        o = self.orig
        threads = [o.u32(o.u32(ENGINE) + 0x1128 + 4 * i) for i in range(3)]
        b0, busy = o.u32(PARKED), o.u32(BUSY)
        # the busy array was made before 'bprep': its words are compared whole, written or not
        self.watch.written.update(range(busy + 0x14, busy + 0x38))
        pieces = [(b0 + 0x10, 0xC), (b0 + 0x40, 0xC), (busy + 0x14, 0x24)]
        for t, size in zip(threads, THREAD_SIZES):
            if t in self.freed:   # given back: only the heap's tree shows it
                continue
            pieces.append((t, size))
            if t not in self.destroyed:   # a destroyed thread's queue buffer and OS object were given back
                pieces += [(o.u32(t + 0x1C), 8), (o.u32(t + 0x7C), 8)]
        return pieces

    def _cfg_hooks(self):
        """nn::cfg's reads answered from self.cfg and logged, each returning at once."""
        from unicorn import UC_HOOK_CODE
        o = self.orig
        v = self.cfg

        def hook(uc, pc, size, user):
            tag = CFG[pc]
            o.calls.append(tag + ':')
            if tag in ('ca', 'cu'):   # the library's writes, marked as the game's would be
                n, first = (0x1008, v[5]) if tag == 'ca' else (0x18, 3 * v[5])
                o.o.write(o.reg(0), bytes((first + i) & 0xFF for i in range(n)))
                self.watch.written.update(range(o.reg(0), o.reg(0) + n))
            else:
                o.ret({'cr': v[0], 'cl': v[1], 'cc': v[2], 'ce': v[3], 'cp': v[4]}[tag] & 0xFF)
        for a in CFG:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, hook, None, a, a))
        o.uc.ctl_flush_tb()

    def _coin_hooks(self):
        """The Play Coin library's four calls answered from self.coin and logged, each returning at once."""
        from unicorn import UC_HOOK_CODE
        o = self.orig
        v = self.coin

        def hook(uc, pc, size, user):
            tag = COIN[pc]
            if tag == 'gs':
                o.calls.append('gs:%x' % (o.reg(1) & 0xFFFF))
            else:
                o.calls.append(tag + ':')
            out = None
            if tag == 'gr':
                out, result = v[1], v[0]
            elif tag == 'gs':
                out, result = (None if v[2] == NOT_ENOUGH else v[3]), v[2]
            else:
                result = 0
            if out is not None:   # the library's write, marked as the game's would be
                o.o.write(o.reg(0), struct.pack('<H', out & 0xFFFF))
                self.watch.written.update(range(o.reg(0), o.reg(0) + 2))
            o.ret(result)
        for a in COIN:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, hook, None, a, a))
        o.uc.ctl_flush_tb()

    def _fs_hooks(self):
        """Save's file calls answered by the tests' archive and logged; the fatal error stops the original's side."""
        from unicorn import UC_HOOK_CODE
        if self.fs_hooked:
            return
        self.fs_hooked = True
        o = self.orig
        o.rom.active = False   # the same SDK addresses: the save data's, not the RomFS's, but where an operation sets it
        answer = self.fs.hooks(o, self.watch.written)

        def hook(*given):
            if not o.rom.mine():
                answer(*given)

        def fatal(uc, pc, size, user):
            raise self.fault('fatal %x' % o.reg(0))
        for a in list(save_fs_script.FS) + list(save_fs_script.CEC) + [save_fs_script.FATAL]:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, fatal if a == save_fs_script.FATAL else hook, None, a, a))
        convert = save_fs_script.ScriptFs.conversion_hook(o)
        for a in (save_fs_script.MBRLEN, save_fs_script.MBRTOWC):
            self.patched[a] = o.o.read(a, 2)
            o.o.write(a, save_fs_script.THUMB_BX_LR)
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, convert, None, a, a))
        o.uc.ctl_flush_tb()

    def _cec(self, words):
        """'bcec <what>' on the StreetPass object's receiver (made by 'rzstreet'): its box's calls, and its state after."""
        o = self.orig
        self._fs_hooks()
        street = o.u32(STREET)
        receiver = o.u32(street + 0x514)
        box = receiver + 0x20
        what, n = words[0], int(words[1], 16) if len(words) > 1 else 0
        answer = 0
        if what == 'f':   # the player's own link made up, to see what forgets it
            o.o.write(receiver + 0x8E0, b'\0')
            o.o.write(receiver + 0x8E4, struct.pack('<15I', *[0x11110000 + i for i in range(15)]))
            o.o.write(receiver + 0xDEC, b'\x77')
        elif what == 'n':   # an object that got no receiver
            o.put(street + 0x514, 0)
        elif what == 'e':
            o.call(0x00152218, [street])
        elif what == 'd':
            o.call(0x001520C4, [street, n])
        elif what == 's':
            o.call(0x004C5D80, [box, receiver + 0x18])
        elif what == 'o':
            answer = o.call(0x004C63C4, [box, 0xEC3, 0x1B95A30C, n])
        elif what == 'x':
            answer = o.call(0x004C6584, [box]) & 0xFF
        elif what == 'c':
            o.call(0x004C6454, [box])
        elif what == 'z':
            o.call(0x004C6478, [box])
        state = [answer, o.o.read(receiver + 0xDEC, 1)[0], o.o.read(receiver + 0x8E0, 1)[0],
                 *struct.unpack('<15I', o.o.read(receiver + 0x8E4, 60)), o.u32(box + 4), o.u32(box + 0x3C0),
                 o.o.read(box + 0x8BC, 1)[0]]
        return ','.join('%x' % v for v in state), [o.root()], False

    def op(self, kind, rest):
        o = self.orig
        words = rest.split()
        pieces = []
        if kind in SAVE_OPS:
            save = o.u32(SAVE)
            if kind == 'bsfill' and save:
                o.o.write(save + SAVE_FROM, bytes((i * 0x3B + 0x11) & 0xFF for i in range(SAVE_SIZE - SAVE_FROM)))
                self.save_filled = True
            elif kind == 'bsput' and save:
                o.o.write(save + int(words[0], 16), bytes(int(w, 16) & 0xFF for w in words[1:]))
            elif kind == 'bfsum':
                at, n = int(words[1], 16), int(words[2], 16)
                o.calls.append('fz:%s:%x,%x,%x' % (words[0], at, n, binascii.crc32(bytes(self.fs.files.get(words[0], b'')[at:at + n]))))
            elif kind not in ('bsfill', 'bsput'):
                self.fs.op([kind] + words)
            return '-', [o.root()], False
        if kind == 'bcec':
            return self._cec(words)
        if kind == 'bsing':
            n = int(words[0], 16)
            parent = self._parent(words)
            if not o.u32(LISTENERS):   # the list's head as its static initializer leaves it (0x005E4AB0)
                o.o.write(LISTENERS, struct.pack('<3I', LISTENERS, LISTENERS, 0))
            heap = o.call(0x0010B954, [n, self.name, parent, 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                self.heap = heap
                self.old = o.u32(ENGINE)
                o.o.write(ENGINE, bytes(8))
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                before = self._used()
                last = o.u32(LISTENERS)   # the head's previous word: the last node, or the head
                self.watch.clear()
                self.watch.start()
                try:
                    got = o.call(CREATE, [0])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                answer += ',%x' % got
                pieces = sorted(self._used() - before) + [(ENGINE, 8), (LISTENERS, 12)]
                if last != LISTENERS:
                    pieces.append((last + 4, 4))
                o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return answer, [o.root()], False
        if kind in ('bdel', 'bheap'):
            self.watch.clear()
            self.watch.start()
            try:
                if kind == 'bdel':
                    if o.u32(ENGINE):
                        o.call(DISPOSE, [o.u32(ENGINE)])
                elif self.heap:
                    o.call(HEAP_DESTROY, [self.heap])
                    self.heap = 0
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(ENGINE, 8), (LISTENERS, 12)])
            return '-', [o.root()], False
        if kind == 'bsave':
            n = int(words[0], 16)
            heap = o.call(0x0010B954, [n, self.name, self._parent(words), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, heap])
                before = self._used()
                had = o.u32(SAVE)
                self.watch.clear()
                self.watch.start()
                try:
                    got = o.call(SAVE_MAKE, [0])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                answer += ',%x' % got
                pieces = sorted(self._used() - before) + [(SAVE, 8)]
                if got and not had:
                    pieces += [(CRC_TABLE, 0x400), (CRC_READY, 1), (o.u32(RANDOM), 0x10)]
                o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return answer, [o.root()], False
        if kind == 'bsagain':
            return '%x' % o.call(SAVE_MAKE, [0]), [o.root()], False
        if kind == 'bsdel':
            disposer = o.u32(SAVE + 4)
            self.watch.clear()
            self.watch.start()
            try:
                if disposer:
                    o.call(o.u32(o.u32(disposer)), [disposer])
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(SAVE, 8)])
            return '-', [o.root()], False
        if kind == 'bcoinset':   # the Play Coin library's answers from now on, for what runs later (GameCoin, which
            # the root task's prepare starts): nothing run now. The save archive is left alone: its SDK calls are the
            # RomFS's, which the prepare reads
            self.coin[:] = [int(w, 16) for w in words[:4]]
            if not self.coin_only:
                self._coin_hooks()
                self.coin_only = True
            return '-', [], False
        if kind == 'bcfgset':   # nn::cfg's answers for what runs later (the root task's prepare): nothing run now
            self.cfg[:] = [int(w, 16) for w in words[:6]]
            if not self.hooks:
                self._cfg_hooks()
            return '-', [], False
        if kind == 'bcfg':
            self.cfg[:] = [int(w, 16) for w in words[:6]]
            e = o.u32(ENGINE)
            if e:
                if not self.hooks:
                    self._cfg_hooks()
                self.watch.clear()
                self.watch.start()
                try:
                    o.call(READ_SETTINGS, [e + 0x2C])
                finally:
                    self.watch.stop()
                o.bl = block_compare.blocks_line(o.o, self.watch, [(e + 0x2C, 0x1084)])
            return '-', [o.root()], False
        if kind == 'bprep':
            x = [int(w, 16) for w in words[:8]]
            self.cfg[:] = x[2:8]
            e, task = o.u32(ENGINE), o.scene.task
            if e and task:
                if not self.hooks:
                    self._cfg_hooks()
                tm = o.u32(THREAD_MGR)
                old_last = o.u32(tm + 0x14)   # the head's previous word
                before = self._used()
                mgr = o.u32(self.hm)
                prev = o.call(0x0010983C, [mgr, o.u32(task + 0x44)])   # the task's heap current, as for its prepare
                self.watch.clear()
                self.watch.start()
                try:
                    fw = o.u32(FRAMEWORK)
                    o.call(PREPARE, [e, task, o.u32(fw + 0x1C) if x[0] and fw else 0, fw if x[1] else 0])
                finally:
                    self.watch.stop()
                    o.call(0x0010983C, [mgr, prev])
                threads = [o.u32(e + 0x1128 + 4 * i) for i in range(3)]
                gi = o.u32(GAME_INPUT)
                own_tests = {gi, o.u32(gi + 0xA78), o.u32(SAVE)} | {o.u32(t + 0x80) for t in threads}
                b0 = o.u32(PARKED)
                pieces = [b for b in sorted(self._used() - before) if b[0] not in own_tests]
                pieces += [(e + 0x14, 0xC), (e + 0x2C, 0x1084), (e + 0x1128, 0xC), (GAME_INPUT, 8), (SAVE, 8),
                           (CRC_TABLE, 0x400), (CRC_READY, 1), (o.u32(RANDOM), 0x10), (tm + 0x14, 0xC),
                           (b0 + 0x10, 0xC), (b0 + 0x40, 0xC)]
                if old_last != tm + 0x14:
                    pieces.append((old_last + 4, 4))
                o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '-', [o.root()], False
        if kind in THREAD_OPS:
            e = o.u32(ENGINE)
            threads = [o.u32(e + 0x1128 + 4 * i) for i in range(3)] if e else [0, 0, 0]
            if not threads[0]:
                return '-', [], False
            if not self.coin_hooked:
                if not self.coin_only:
                    self._coin_hooks()
                self._fs_hooks()
                self.coin_hooked = True
            b0, busy = o.u32(PARKED), o.u32(BUSY)
            n = int(words[0], 16) if words else 0
            answer = '-'
            self.watch.start()   # not cleared: every byte written since 'bprep' is compared
            try:
                if kind == 'bwake':
                    o.call(WAKE_ALL, [b0])
                elif kind == 'bsend':
                    o.call(SEND_MESSAGE, [threads[n], int(words[1], 16), 1])
                elif kind == 'bresume':
                    o.call(o.u32(o.u32(threads[n]) + 0x44), [threads[n]])
                elif kind == 'bquit':
                    o.o.write(threads[n] + 0x8D, b'\1')
                    self.watch.written.add(threads[n] + 0x8D)
                elif kind == 'bsleep':
                    o.call(SLEEP, [n & 0xFFFFFFFF, n >> 32], budget=BIG_LOAD)   # a scene's prepare can run in it
                elif kind == 'bask':
                    o.call(ASK_COUNT, [threads[2]])
                elif kind == 'bspend':
                    o.call(ASK_SPEND, [threads[2], n])
                elif kind == 'bunpark':
                    o.call(UNPARK, [b0, threads[n]])
                elif kind == 'bbusy':
                    o.call(ADD_BUSY if int(words[1], 16) else REMOVE_BUSY, [busy, threads[n]])
                elif kind == 'bcoin':
                    self.coin[:] = [int(w, 16) for w in words[:4]]
                elif kind == 'bsv':
                    answer = '%x' % (o.call(SAVE_ASK[n], [threads[1]]) & 0xFF)
                elif kind == 'bsopen':
                    o.call(SAVE_OPEN, [o.u32(SAVE), 0 if n else threads[1]])
                    answer = '%x' % (o.u32(o.u32(SAVE) + 0x10) == threads[1])
                elif kind == 'bsstep':
                    o.call(SAVE_STEP, [o.u32(SAVE)])
                elif kind == 'bdelfile':   # a file deleted: 0x004C3824's answer
                    answer = '%x' % (o.call(DELETE_FILE, [o.u32(SAVE), n]) & 0xFF)
                elif kind == 'bcopyfile':   # a file copied: 0x004C3798's answer
                    answer = '%x' % (o.call(COPY_FILE, [o.u32(SAVE), int(words[1], 16), n]) & 0xFF)
                elif kind == 'btfree':   # BackgroundLoad through slot +0x04, its deleting destructor (0x003AEAAC)
                    self.freed.add(threads[0])
                    o.call(o.u32(o.u32(threads[0]) + 4), [threads[0]])
                elif kind == 'btdel':
                    self.destroyed.add(threads[n])
                    o.call(o.u32(o.u32(threads[n])), [threads[n]])   # slot +0x00, as a heap's destruction does
            finally:
                self.watch.stop()
            pieces = self.thread_pieces()
            save = o.u32(SAVE)
            if self.save_filled and save:   # filled on both sides: compared whole, written or not
                self.watch.written.update(range(save + SAVE_FROM, save + SAVE_SIZE))
                self.watch.written.update(range(o.u32(RANDOM), o.u32(RANDOM) + 0x10))
                pieces += [(save + SAVE_FROM, SAVE_SIZE - SAVE_FROM), (o.u32(RANDOM), 0x10)]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return answer, [o.root()], False
        if kind == 'bev':
            out = []
            for step in words:
                got = o.call(EVENT_STEPS[step], [EVENT] + ([1 if step == 'm' else 0] if step in 'ma' else []))
                state, lock = struct.unpack('<ii', o.o.read(EVENT, 8))
                out.append('%s%x:%d,%d' % (step, got & 1 if step == 't' else 0, state, lock))
            return ' '.join(out), [o.root()], False
        if kind == 'brand':
            x = [int(w, 16) & 0xFFFFFFFF for w in words[:4]]
            r = o.u32(RANDOM)
            if r:
                kept = self.watch.written   # what the threads' ops compare stays recorded
                self.watch.clear()
                self.watch.start()
                try:
                    o.call(RANDOM_INIT, [r] + x)
                finally:
                    self.watch.stop()
                o.bl = block_compare.blocks_line(o.o, self.watch, [(r, 0x10)])
                self.watch.written |= kept
            return '-', [o.root()], False
        if kind == 'bagain':
            return '%x' % o.call(CREATE, [0]), [o.root()], False
        if kind == 'bcur':
            n = int(words[0], 16)
            heap = o.call(0x0010B954, [n, self.name, o.root(), 1, 0]) if n else 0
            o.put(o.u32(ROOT_PTR) + 0x1FA8, heap)
            return '%x' % (o.u32(heap + 0x1C) if heap else 0), [o.root()], False
        if kind == 'bnomgr':
            o.put(RESOURCE_MGR, 0)
            return '-', [o.root()], False
        if kind == 'bslot':
            o.o.write(o.u32(ROOT_PTR) + 0x1FA4, struct.pack('<I', int(words[0], 16) & 0xFFFFFFFF))
            return '-', [o.root()], False
        if kind == 'bperm0':
            o.o.write(o.u32(o.u32(ROOT_PTR) + 0x1FD0) + 0x4C, b'\0')
            return '-', [o.root()], False
        if kind == 'brfind':
            hay, _, needle = rest.strip().partition('|')
            o.o.write(TEXT, hay.encode() + b'\0')
            o.o.write(NEEDLE, needle.encode() + b'\0')
            same = hay == 'same'
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            o.o.write(AT + 0x300, struct.pack('<II', SAFE_STRING, TEXT if same else NEEDLE))
            return '%x' % (o.call(0x00691568, [NAME_ARG, AT + 0x300]) & 0xFFFFFFFF), [o.root()], False
        if kind == 'bincl':
            hay, _, needle = rest.strip().partition('|')
            o.o.write(TEXT, hay.encode() + b'\0')
            o.o.write(NEEDLE, needle.encode() + b'\0')
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            o.o.write(AT + 0x300, struct.pack('<II', SAFE_STRING, TEXT if hay == 'same' else NEEDLE))
            return '%x' % (o.call(0x006916F0, [NAME_ARG, AT + 0x300]) & 0xFF), [o.root()], False
        if kind == 'bfind2':
            mgr, fac = o.u32(RESOURCE_MGR), AT + 0x2000   # the second factory: unlisted, an empty 32-byte text
            first = o.u32(mgr + 0x14) - 0x10
            o.o.write(fac, bytes(0x4C))
            o.put(fac + 0x18, fac)   # its list node's object
            o.o.write(fac + 0x20, struct.pack('<3I', 0x006F5BF8, fac + 0x2C, 0x20))
            o.o.write(TEXT, words[0].encode() + b'\0')
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            o.call(0x0048B8B8, [mgr, fac, NAME_ARG])
            got = ''
            for key in words[1].split('|'):
                o.o.write(TEXT, key.encode() + b'\0')
                o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
                found = o.call(0x0048B814, [mgr, fac + 0x20 if key == '@' else NAME_ARG])
                got += '1' if found == first else '2' if found == fac else '?'
            o.call(0x0048B994, [mgr, fac])
            return got, [o.root()], False
        if kind == 'bdelold':
            o.call(DISPOSE, [self.old])
            return '%x,%x' % (o.u32(LISTENERS + 8), o.u8(self.old + 0x10EC + 0x38)), [o.root()], False
        if kind in ('bsplit', 'bfind'):
            text = rest.strip()
            o.o.write(TEXT, text.encode() + b'\0')
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            if kind == 'bfind':
                return '%x' % o.call(0x0048B814, [o.u32(RESOURCE_MGR), NAME_ARG]), [o.root()], False
            out = AT + 0x1000   # a FixedSafeString<32> as 0x0048BB48 makes it on its stack
            o.o.write(out, struct.pack('<4I', 0x006F5BF8, out + 0xC, 0x20, 0) + bytes(0x1C) + b'\0')
            got = o.call(0x0049B570, [out, NAME_ARG]) & 0xFF
            return '%x,%s' % (got, o.cstr(out + 0xC)), [o.root()], False
        if kind == 'bunreg':
            z = int(words[0], 16)
            mgr = o.u32(RESOURCE_MGR)
            if z == 2:
                o.call(0x0048BAB8, [mgr, 0])
            else:
                first = 0 if z else o.u32(mgr + 0x14) - 0x10
                o.call(0x0048B994, [mgr, first])
            return '-', [o.root()], False
        if kind == 'blis':
            k = int(words[0], 16)
            engine = o.u32(ENGINE)
            self.watch.clear()
            self.watch.start()
            try:
                o.call(0x00688938 if k else 0x00688A00, [engine + (0x10EC if k else 0x10B0)])
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(LISTENERS, 12)])
            return '-', [o.root()], False
        if kind == 'bjoin':
            listener = o.u32(ENGINE) + 0x10B0
            node = listener + 0x10
            o.o.write(JOIN_LIST, struct.pack('<3I', JOIN_OTHER, node, 2))
            o.o.write(JOIN_OTHER, struct.pack('<4I', node, JOIN_LIST, 0, JOIN_LIST))
            if int(words[0], 16):
                o.put(node + 0xC, 0)
            else:
                o.o.write(node, struct.pack('<2I', JOIN_LIST, JOIN_OTHER))
                o.put(node + 0xC, JOIN_LIST)
            o.o.write(listener + 0x38, b'\1')
            return '-', [o.root()], False
        if kind == 'bjoined':
            only = (o.u32(JOIN_LIST), o.u32(JOIN_LIST + 4), o.u32(JOIN_OTHER), o.u32(JOIN_OTHER + 4)) == (
                JOIN_OTHER, JOIN_OTHER, JOIN_LIST, JOIN_LIST)
            return '%d,%d' % (o.u32(JOIN_LIST + 8), only), [o.root()], False
        if kind == 'brecf':
            index, base = int(words[0], 16), rest[len(words[0]) + 1:] if len(words) > 1 else ''
            o.o.write(TEXT, base.encode() + b'\0')
            o.o.write(FORMAT, b'%s.szs\0')
            fmt = AT + 0x800   # the formatted name, as 0x004EEAC8 makes it
            o.call(0x00689650, [fmt, FORMAT, TEXT])
            self.watch.clear()
            self.watch.start()
            try:
                o.call(MAKE_RECORD, [o.u32(ROOT_PTR), index, fmt])
            finally:
                self.watch.stop()
            return '-', [o.root()], False
        if kind == 'bany0':
            o.put(o.u32(ROOT_PTR) + 0x1FD0, 0)
            return '-', [o.root()], False
        if kind == 'bmake':
            root = o.u32(ROOT_PTR)
            heap = o.u32(root + 0x1FA8)
            text = rest.strip()
            o.o.write(TEXT, text.encode() + b'\0')
            o.o.write(WORLD, b'World\0')
            o.o.write(ARG, struct.pack('<13I', SAFE_STRING, TEXT, heap, heap, 0x20, 0, 0, 0, 0, 0, 0, SAFE_STRING,
                                       WORLD) + bytes([7, 4, 0, 0, 0]))
            return '%x' % o.call(MAKE_RECORD_ROOT, [root, ARG, heap]), [o.root()], False
        if kind == 'binv':
            engine = o.u32(ENGINE)
            if engine:
                o.call(INVOKE, [engine + 0x10B0 + 0x24, int(words[0], 16)])
            return '-', [o.root()], False
        if kind == 'brec':
            index = int(words[0], 16)
            text = rest[len(words[0]) + 1:] if len(words) > 1 else ''
            o.o.write(TEXT, text.encode() + b'\0')
            o.o.write(NAME_ARG, struct.pack('<II', SAFE_STRING, TEXT))
            self.watch.clear()
            self.watch.start()
            try:
                o.call(MAKE_RECORD, [o.u32(ROOT_PTR), index, NAME_ARG], budget=BIG_LOAD)
            finally:
                self.watch.stop()
            return '-', [o.root()], False
        return '-', [], False

    def _parent(self, words):
        """The heap a test's own is made in: with a second word of 1 the task manager's first (the first root heap is full
        after the run), else the first root heap."""
        o = self.orig
        in_tasks = len(words) > 1 and int(words[1], 16) and o.u32(FRAMEWORK)
        return o.u32(o.u32(o.u32(FRAMEWORK) + 0x1C) + 0x74) if in_tasks else o.root()

    def _used(self):
        return {b for h in startup_sound.heaps(self.orig.u32, self.roots)
                for b in block_compare.used_blocks(self.orig.u32, h)}
