"""The sound commands (0x0032178C and the seventeen it runs; src/game/sound/sound_commands.cpp) on the original's side
of startup_run.py, after main has made the sound system:

  'scmd i a'     command i run with the argument a through the dispatcher (0x0032178C), on the sound system; then the
                 words the commands may change, whole: the singleton's +0x74, +0x76 and +0x80, and each third music
                 machine's +0x38 and +0x6C, in the second machine's array order
  'smove k l'    third machine k moved to the end of the second machine's list l (0 to 4)
  'sm3 k off v'  third machine k's word +0x38 (off 38) or byte +0x6A (off 6a) set to v
  'sring v'      the ring's (+0x40) byte +0x84 set to v

The static initializer 0x005E3428 (the names of rows 1 to 7 at 0x007120E4 and the name at 0x00711FB0) runs before
the first command, as it runs before main on the 3DS. The functions the commands reach that are not ported stop the
original as they stop ours. The library's item lookup is answered as 'popen' sets it (startup_soundprep.py).
"""
import struct

SOUND_PTR = 0x00711F50
DISPATCH = 0x0032178C
STATIC_INIT = 0x005E3428
STOPS = [0x00539000, 0x00540A70, 0x00297138, 0x004EBB28, 0x004EC4FC, 0x004EB4A4, 0x00296784, 0x002973C4,
         0x002944C4, 0x004EA120, 0x0025BCAC, 0x005883B0, 0x00588174, 0x00258CA8, 0x00537D70, 0x00537E04]
OPS = ('scmd', 'smove', 'sm3', 'sring')


class SoundCommands:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.hooks = []

    def reset(self):
        self.close()

    def close(self):
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        self.hooks = []

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.call(STATIC_INIT, [])
        for a in STOPS:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._stop(a), None, a, a))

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
            o.o.write(o.u32(s + 0x40) + 0x84, bytes([words[0] & 0xFF]))
            return '-', [], False
        return '-', [], False
