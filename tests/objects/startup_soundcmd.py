"""The sound commands (0x0032178C and the seventeen it runs; src/game/sound/sound_commands.cpp) on the original's side
of startup_run.py, after main has made the sound system:

  'scmd i a'       command i run with the argument a through the dispatcher (0x0032178C), on the sound system; then
                   the words the commands may change, whole: the singleton's +0x74, +0x76, +0x7F and +0x80, each third
                   music machine's +0x10, +0x38, +0x40 to +0x4B, +0x60, +0x64 and +0x6C, in the second machine's
                   array order, each ring entry's +0xF4, +0xF8 and +0x109, and the second machine's second node's
                   ramp (+0x04 to +0x13); and, in the calls, 'sc:' with each
                   machine's handle (its sound's id, or -), each of the second machine's lists (its machines' places
                   in the array) and the ring's list (its entries' numbers, each with its handle's sound)
  'smove k l'      third machine k moved to the end of the second machine's list l (0 to 4)
  'sm3 k off v'    third machine k's word +0x38 (off 38) or +0x40 (40), or its byte at off (64 to 6c), set to v
  'sm3h k id'      third machine k's handle given a new sound with the id
  'sring v [w]'    the ring's (+0x40) byte +0x84 set to v (and +0x85 to w)
  'sringl [h id e0 e4 b]'
                   a ring entry put at the end of the ring's list at +0x58 (offset +0x64), with a handle (+0x24) that
                   holds a new sound with the id when h is 1 and none when 0, +0xE0 e0, +0xE4 e4 and +0x109 b (all 0
                   when not given)
  'sinfo p u'      the archive's answers for any sound: its player id p (0x00569710; ffffffff: no such sound) and its
                   user parameter u (0x00569884), logged as 'pi:<archive>,<id>' and 'up:<archive>,<id>'
  'sid name i'     the archive's item `name` given the id i (the rest keep the one 'popen' sets)
  'slab name'      the archive's label for any item (0x0056CAD4), '-' for none
                   (in both names, '@n' stands for the n'th (hex) music name of the table at 0x00711EB0, read from the
                   player's code.bin)
  'ssys off v'     the sound system's byte at off set to v
  'sm3s k id f'    the third machine's start (0x00258F5C) called on machine k with the second machine's actor
                   (+0x64), the id and the frames f; its answer, then the words and the calls as 'scmd' gives them
  'ssnd r v s'     the sound library's answers: a start's result r (0: started), what a sound's virtual +0x14
                   answers (v), and whether sounds are streams (s)
  'sscene k'       the object at 0x00709DF8 made with +0x18 the byte k, or none (ffffffff)
  'seng v'         the engine singleton's (0x00712468) byte +0x25 set to v ('bsing' makes the singleton)
  'sm2p'           the second machine's play by name (0x00297140) called with the name at 0x00711FB0 (as command 14
                   gives it); the index of the machine it answers in the second machine's array ('-' for none), then
                   the words and the calls as 'scmd' gives them
  'snode v'        the second machine's second node's value set to the float with bits v

The static initializer 0x005E3428 (the names of rows 1 to 7 at 0x007120E4 and the name at 0x00711FB0) runs before
the first command, as it runs before main on the 3DS. The functions the commands reach that are not ported stop the
original as they stop ours. The library's item lookup is answered as 'popen' sets it (startup_soundprep.py) and
'sid' changes it, the sound's player and user parameter as 'sinfo' sets them.

nw::snd's sounds are the library's (src/game/sound/sound_library.h): the functions the game calls on them are hooked
(their code replaced by a return) and answered with made-up sounds (SOUNDS, each 0xB0 bytes: a vtable at +0 whose
+0x14 is a stub, the id at +0xAC), logged in the calls with the sounds by their ids: 'st:<actor>,<handle>,<id>,<info>'
(0x004090E0, the start info's words or 0; a sound that starts goes in the handle, else none), 'sp:<id>,<frames>'
(0x001110BC), 'v14:<id>' (the virtual +0x14), 'as:<id>' (0x00409BC8, - when the handle holds none), 'tv:<id>,<mask>,
<volume>,<frames>' (0x0040ECC8), 'sd:<id>' (0x00409B8C) and 'lb:<archive>,<id>' (0x0056CAD4).
"""
import struct

import arm_original

SOUND_PTR = 0x00711F50
SCENE_PTR = 0x00709DF8
MUSIC_NAMES = 0x00711EB0
MACHINE_START = 0x00258F5C
ENGINE_PTR = 0x00712468
DISPATCH = 0x0032178C
STATIC_INIT = 0x005E3428
STOPS = [0x00539000, 0x00540A70, 0x00297138, 0x00294404, 0x0053900C, 0x00296784, 0x002973C4, 0x002944C4,
         0x002DEB34, 0x00547224, 0x002DF174, 0x00258CA8, 0x00537D70]
OPS = ('scmd', 'smove', 'sm3', 'sm3h', 'sm3s', 'sring', 'sringl', 'sinfo', 'sid', 'slab', 'ssnd', 'sscene', 'seng',
       'ssys', 'sm2p', 'snode')
INFO, USER_PARAM = 0x00569710, 0x00569884   # the archive's sound info and user parameter (startup_soundprep's ARCHIVE)
START, STOP, ATTACH, TRACKS, DETACH, LABEL = 0x004090E0, 0x001110BC, 0x00409BC8, 0x0040ECC8, 0x00409B8C, 0x0056CAD4
AT = arm_original.HEAP + 0x6C000        # apart from the other modules' areas (their AT)
ENTRIES, ENTRY_SIZE, MAX_ENTRIES = AT, 0x110, 4
ENTRY_HANDLES = AT + 0x480
VTABLE = AT + 0x4C0
LABEL_TEXT = AT + 0x500
SCENE = AT + 0x580
SOUNDS, SOUND_SIZE, MAX_SOUNDS = AT + 0x600, 0xB0, 32
NAME_STRING = AT + 0x5C0                  # a sead::SafeString for 'sm2p': its vtable and the name
PLAY_BY_NAME, SAFE_STRING_VTABLE, NAME_00711FB0 = 0x00297140, 0x006F5988, 0x00711FB0
SLOT_V14 = 9                            # the stub for the sounds' virtual +0x14 (arm_original's stub slots)
BX_LR = 0xE12FFF1E


class SoundCommands:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.hooks, self.info_hooks, self.lib_hooks = [], [], []
        self.patched = {}
        self.reset()

    def reset(self):
        self.close()
        self.info = (0xFFFFFFFF, 0)
        self.label = None
        self.answers = (0, 0, 0)   # the start's result, the virtual +0x14's answer, streams
        self.sounds = 0
        self.entries = 0

    def close(self):
        for h in self.hooks + self.info_hooks + self.lib_hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        if self.patched:
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.info_hooks, self.lib_hooks, self.patched = [], [], [], {}

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.call(STATIC_INIT, [])
        for a in STOPS:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._stop(a), None, a, a))
        self._library()
        if not self.info_hooks:
            self._install_info()

    def _patch(self, a, handler, ret=True):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        if ret:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
        self.lib_hooks.append(o.uc.hook_add(UC_HOOK_CODE, handler, None, a, a))

    def _install_info(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        for a, h in ((INFO, self.on_info), (USER_PARAM, self.on_user_param)):
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.info_hooks.append(o.uc.hook_add(UC_HOOK_CODE, h, None, a, a))
        o.uc.ctl_flush_tb()

    def _install_library(self):
        o = self.orig
        for a, h in ((START, self.on_start), (STOP, self.on_stop), (ATTACH, self.on_attach), (TRACKS, self.on_tracks),
                     (DETACH, self.on_detach)):
            self._patch(a, h)
        self._patch(LABEL, self.on_label, ret=False)   # left to run when there is no archive: it reads through null
        stub = o.o.stub([BX_LR], slot=SLOT_V14)
        self._patch(stub, self.on_v14, ret=False)
        o.o.write(VTABLE, bytes(0x20))
        o.put(VTABLE + 0x14, stub)
        o.uc.ctl_flush_tb()

    def _library(self):
        if not self.lib_hooks:
            self._install_library()

    # --- the made-up sounds ---
    def new_sound(self, ident):
        o = self.orig
        if self.sounds >= MAX_SOUNDS:
            raise RuntimeError('startup_soundcmd: more than %d sounds' % MAX_SOUNDS)
        at = SOUNDS + SOUND_SIZE * self.sounds
        self.sounds += 1
        o.o.write(at, bytes(SOUND_SIZE))
        o.put(at, VTABLE)
        o.put(at + 0xAC, ident)
        return at

    def sound_id(self, sound):
        return '%x' % self.orig.u32(sound + 0xAC) if sound else '-'

    def on_info(self, uc, pc, size, user):   # 0x00569710(archive, id, info): +4 of the info is the player
        o = self.orig
        o.calls.append('pi:%x,%x' % (o.reg(0), o.reg(1)))
        if self.info[0] == 0xFFFFFFFF:
            return o.ret(0)
        o.put(o.reg(2) + 4, self.info[0])
        o.ret(1)

    def on_user_param(self, uc, pc, size, user):
        o = self.orig
        o.calls.append('up:%x,%x' % (o.reg(0), o.reg(1)))
        o.ret(self.info[1])

    def on_start(self, uc, pc, size, user):   # (actor, handle, id, info)
        o = self.orig
        info = o.reg(3)
        text = '0'
        if info:
            u, b = o.u32, lambda at: o.o.read(at, 1)[0]
            words = [u(info), b(info + 4), u(info + 8)] + [u(info + k) for k in range(0x18, 0x3C, 4)] + \
                [b(info + 0x3C), b(info + 0x3D), u(info + 0x44)]
            text = '.'.join('%x' % w for w in words)
        o.calls.append('st:%x,%x,%x,%s' % (o.reg(0), o.reg(1), o.reg(2), text))
        result = self.answers[0]
        o.put(o.reg(1), self.new_sound(o.reg(2)) if result == 0 else 0)
        o.ret(result)

    def on_stop(self, uc, pc, size, user):   # (sound, frames)
        o = self.orig
        o.calls.append('sp:%s,%x' % (self.sound_id(o.reg(0)), o.reg(1)))

    def on_v14(self, uc, pc, size, user):
        o = self.orig
        o.calls.append('v14:%s' % self.sound_id(o.reg(0)))
        o.ret(self.answers[1])

    def on_attach(self, uc, pc, size, user):   # (stream handle, handle): the handle's sound when it is a stream
        o = self.orig
        h, sound = o.reg(0), o.u32(o.reg(1)) if o.reg(1) else 0
        o.calls.append('as:%s' % self.sound_id(sound))
        o.put(h, sound if sound and self.answers[2] else 0)
        o.ret(h)

    def on_tracks(self, uc, pc, size, user):   # (stream, mask, frames), the volume in s0
        o = self.orig
        volume = o.uc.reg_read(o.A.UC_ARM_REG_S0)
        o.calls.append('tv:%s,%x,%x,%x' % (self.sound_id(o.reg(0)), o.reg(1), volume, o.reg(2)))

    def on_detach(self, uc, pc, size, user):
        o = self.orig
        o.calls.append('sd:%s' % self.sound_id(o.u32(o.reg(0))))
        o.put(o.reg(0), 0)

    def on_label(self, uc, pc, size, user):   # (archive, id)
        o = self.orig
        if not o.reg(0):
            return
        o.calls.append('lb:%x,%x' % (o.reg(0), o.reg(1)))
        o.ret(LABEL_TEXT if self.label is not None else 0)
        o.uc.reg_write(o.A.UC_ARM_REG_PC, o.uc.reg_read(o.A.UC_ARM_REG_LR))

    def _stop(self, at):
        def hook(uc, pc, size, user):
            raise self.fault('notported@%x' % at)
        return hook

    def machines(self):
        o = self.orig
        m2 = o.u32(o.u32(SOUND_PTR) + 0x4C)
        return [o.u32(o.u32(m2 + 8) + 4 * i) for i in range(o.u32(m2))], m2

    def walk(self, head):
        o = self.orig
        out, n = [], o.u32(head + 4)
        while n != head:
            out.append(n)
            n = o.u32(n + 4)
        return out

    def summary(self):
        o = self.orig
        ms, m2 = self.machines()
        parts = ['h' + ','.join(self.sound_id(o.u32(m + 0xC)) for m in ms)]
        for i in range(5):
            parts.append('L%d=%s' % (i, ','.join('%x' % ms.index(n) for n in self.walk(m2 + 0x14 + 0x10 * i))))
        ring = o.u32(o.u32(SOUND_PTR) + 0x40) + 0x58
        parts.append('R=' + ','.join('%x:%s' % ((n - ENTRIES) // ENTRY_SIZE, self.sound_id(o.u32(o.u32(n + 0x24))))
                                     for n in self.walk(ring)))
        return 'sc:' + ' '.join(parts)

    def name(self, spec):
        """`spec` with each '@n' replaced by the n'th music name of the table at 0x00711EB0."""
        o = self.orig
        out, i = '', 0
        while i < len(spec):
            if spec[i] == '@':
                out += o.cstr(o.u32(MUSIC_NAMES + 4 * int(spec[i + 1], 16)))
                i += 2
            else:
                out += spec[i]
                i += 1
        return out

    def after(self):
        """The words a command may change, as blocks, and the handles and lists in the calls."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        pieces = [(s + 0x74, 4), (s + 0x7F, 2)]
        for m in self.machines()[0]:
            pieces += [(m + 0x10, 1), (m + 0x38, 4), (m + 0x40, 0xC), (m + 0x60, 2), (m + 0x64, 1), (m + 0x6C, 1)]
        for e in range(self.entries):
            at = ENTRIES + ENTRY_SIZE * e
            pieces += [(at + 0xF4, 8), (at + 0x109, 1)]
        pieces.append((o.u32(o.u32(self.machines()[1] + 0x16C) + 4) + 4, 0x10))   # the second node's ramp
        o.bl = ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))
        o.calls.append(self.summary())

    def op(self, kind, rest):
        o = self.orig
        args = rest.split()
        s = o.u32(SOUND_PTR)
        if kind == 'sid':
            o.prep.ids[self.name(args[0])] = int(args[1], 16)
            return '-', [], False
        if kind == 'slab':
            self.label = None if args[0] == '-' else self.name(args[0])
            if self.label is not None:
                o.o.write(LABEL_TEXT, self.label.encode() + b'\0')
            self._library()
            return '-', [], False
        words = [int(w, 16) for w in args]
        if kind == 'scmd':
            if not self.hooks:
                self._install()
            o.call(DISPATCH, [s, words[0], words[1]])
            self.after()
            return '-', [], False
        if kind == 'sm3s':
            if not self.hooks:
                self._install()
            k, ident, frames = words
            ms, m2 = self.machines()
            r0 = o.call(MACHINE_START, [ms[k], m2 + 0x64, ident, frames])
            self.after()
            return '%x' % (r0 & 0xFF), [], False
        if kind == 'sm2p':
            if not self.hooks:
                self._install()
            ms, m2 = self.machines()
            o.o.write(NAME_STRING, struct.pack('<II', SAFE_STRING_VTABLE, o.u32(NAME_00711FB0)))
            r0 = o.call(PLAY_BY_NAME, [m2, NAME_STRING])
            self.after()
            return ('%x' % ms.index(r0)) if r0 in ms else ('-' if r0 == 0 else 'bad:%x' % r0), [], False
        if kind == 'snode':
            ms, m2 = self.machines()
            o.put(o.u32(o.u32(m2 + 0x16C) + 4) + 4, words[0])
            return '-', [], False
        if kind == 'ssys':
            o.o.write(s + words[0], bytes([words[1] & 0xFF]))
            return '-', [], False
        if kind == 'smove':
            k, l = words
            ms, m2 = self.machines()
            node = ms[k]
            # its list: the one whose count drops, found by walking each (the node's own list is not kept)
            for i in range(5):
                head = m2 + 0x14 + 0x10 * i
                if node in self.walk(head):
                    o.call(0x0010F1F8, [node])   # erase_
                    o.put(head + 8, o.u32(head + 8) - 1)
                    break
            head = m2 + 0x14 + 0x10 * l
            o.call(0x0010F1DC, [head, node])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sm3':
            k, off, v = words
            m = self.machines()[0][k]
            if off in (0x38, 0x40):
                o.put(m + off, v)
            else:
                o.o.write(m + off, bytes([v & 0xFF]))
            return '-', [], False
        if kind == 'sm3h':
            k, ident = words
            self._library()
            o.put(self.machines()[0][k] + 0xC, self.new_sound(ident))
            return '-', [], False
        if kind == 'sring':
            o.o.write(o.u32(s + 0x40) + 0x84, bytes(w & 0xFF for w in words[:2]))
            return '-', [], False
        if kind == 'sringl':
            h, ident, e0, e4, b = (words + [0] * 5)[:5]
            if self.entries >= MAX_ENTRIES:
                raise RuntimeError('startup_soundcmd: more than %d ring entries' % MAX_ENTRIES)
            at, handle = ENTRIES + ENTRY_SIZE * self.entries, ENTRY_HANDLES + 4 * self.entries
            self.entries += 1
            o.o.write(at, bytes(ENTRY_SIZE))
            o.put(at + 0x24, handle)
            o.put(at + 0xE0, e0)
            o.put(at + 0xE4, e4)
            o.o.write(at + 0x109, bytes([b & 0xFF]))
            if h:
                self._library()
            o.put(handle, self.new_sound(ident) if h else 0)
            head = o.u32(s + 0x40) + 0x58
            o.call(0x0010F1DC, [head, at])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sinfo':
            self.info = (words[0], words[1])
            if not self.info_hooks:
                self._install_info()
            return '-', [], False
        if kind == 'ssnd':
            self.answers = tuple(words[:3])
            self._library()
            return '-', [], False
        if kind == 'sscene':
            if words[0] == 0xFFFFFFFF:
                o.put(SCENE_PTR, 0)
            else:
                o.o.write(SCENE, bytes(0x20))
                o.o.write(SCENE + 0x18, bytes([words[0] & 0xFF]))
                o.put(SCENE_PTR, SCENE)
            return '-', [], False
        if kind == 'seng':
            o.o.write(o.u32(ENGINE_PTR) + 0x25, bytes([words[0] & 0xFF]))
            return '-', [], False
        return '-', [], False
