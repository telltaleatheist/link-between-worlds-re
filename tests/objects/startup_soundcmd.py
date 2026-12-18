"""The sound commands (0x0032178C and the seventeen it runs; src/game/sound/sound_commands.cpp) on the original's side
of startup_run.py, after main has made the sound system:

  'scmd i a'     command i run with the argument a through the dispatcher (0x0032178C), on the sound system; then the
                 words the commands may change, whole: the singleton's +0x74, +0x76 and +0x80, and each third music
                 machine's +0x38 and +0x6C, in the second machine's array order
  'smove k l'    third machine k moved to the end of the second machine's list l (0 to 4)
  'sm3 k off v'  third machine k's word +0x38 (off 38) or byte +0x6A (off 6a) set to v
  'sring v [w]'  the ring's (+0x40) byte +0x84 set to v (and +0x85 to w)
  'sringl'       a node put at the end of the ring's list at +0x58 (offset +0x64), so the list is not empty
  'sinfo p u'    the archive's answers for any sound: its player id p (0x00569710; ffffffff: no such sound) and its
                 user parameter u (0x00569884), logged as 'pi:<archive>,<id>' and 'up:<archive>,<id>'

The static initializer 0x005E3428 (the names of rows 1 to 7 at 0x007120E4 and the name at 0x00711FB0) runs before
the first command, as it runs before main on the 3DS. The functions the commands reach that are not ported stop the
original as they stop ours. The library's item lookup is answered as 'popen' sets it (startup_soundprep.py), the
sound's player and user parameter as 'sinfo' sets them.
"""
import struct

import arm_original

SOUND_PTR = 0x00711F50
DISPATCH = 0x0032178C
STATIC_INIT = 0x005E3428
STOPS = [0x00539000, 0x00540A70, 0x00297138, 0x004EBB28, 0x004EC4FC, 0x004EB4A4, 0x00296784, 0x002973C4,
         0x002944C4, 0x004EA120, 0x0025BCAC, 0x002DEB34, 0x00547224, 0x0052EF04, 0x002DF174, 0x0025BCE8, 0x00258CA8, 0x00537D70,
         0x00537E04]
OPS = ('scmd', 'smove', 'sm3', 'sring', 'sringl', 'sinfo')
INFO, USER_PARAM = 0x00569710, 0x00569884   # the archive's sound info and user parameter (startup_soundprep's ARCHIVE)
RING_NODE = arm_original.HEAP + 0x6C000      # 'sringl''s node, apart from the other modules' (their AT)
BX_LR = 0xE12FFF1E


class SoundCommands:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.hooks = []
        self.info = (0xFFFFFFFF, 0)
        self.info_hooks = []

    def reset(self):
        self.close()

    def close(self):
        for h in self.hooks + self.info_hooks:
            self.orig.uc.hook_del(h)
        self.hooks, self.info_hooks = [], []

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.call(STATIC_INIT, [])
        for a in STOPS:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._stop(a), None, a, a))

    def _install_info(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        for a, h in ((INFO, self.on_info), (USER_PARAM, self.on_user_param)):
            o.o.write(a, struct.pack('<I', BX_LR))
            self.info_hooks.append(o.uc.hook_add(UC_HOOK_CODE, h, None, a, a))
        o.uc.ctl_flush_tb()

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

    def _stop(self, at):
        def hook(uc, pc, size, user):
            raise self.fault('notported@%x' % at)
        return hook

    def machines(self):
        o = self.orig
        m2 = o.u32(o.u32(SOUND_PTR) + 0x4C)
        return [o.u32(o.u32(m2 + 8) + 4 * i) for i in range(o.u32(m2))], m2

    def op(self, kind, rest):
        o = self.orig
        words = [int(w, 16) for w in rest.split()]
        s = o.u32(SOUND_PTR)
        if kind == 'scmd':
            if not self.hooks:
                self._install()
            o.call(DISPATCH, [s, words[0], words[1]])
            pieces = [(s + 0x74, 4), (s + 0x80, 1)]
            for m in self.machines()[0]:
                pieces += [(m + 0x38, 4), (m + 0x6C, 1)]
            o.bl = ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))
            return '-', [], False
        if kind == 'smove':
            k, l = words
            ms, m2 = self.machines()
            node = ms[k]
            # its list: the one whose count drops, found by walking each (the node's own list is not kept)
            for i in range(5):
                head = m2 + 0x14 + 0x10 * i
                n = o.u32(head + 4)
                while n != head:
                    if n == node:
                        o.call(0x0010F1F8, [node])   # erase_
                        o.put(head + 8, o.u32(head + 8) - 1)
                        break
                    n = o.u32(n + 4)
            head = m2 + 0x14 + 0x10 * l
            o.call(0x0010F1DC, [head, node])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sm3':
            k, off, v = words
            m = self.machines()[0][k]
            if off == 0x38:
                o.put(m + 0x38, v)
            else:
                o.o.write(m + off, bytes([v & 0xFF]))
            return '-', [], False
        if kind == 'sring':
            o.o.write(o.u32(s + 0x40) + 0x84, bytes(w & 0xFF for w in words[:2]))
            return '-', [], False
        if kind == 'sringl':
            head = o.u32(s + 0x40) + 0x58
            o.o.write(RING_NODE, bytes(8))
            o.call(0x0010F1DC, [head, RING_NODE])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sinfo':
            self.info = (words[0], words[1])
            if not self.info_hooks:
                self._install_info()
            return '-', [], False
        return '-', [], False
