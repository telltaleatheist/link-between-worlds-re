"""The sound system's own work at the end of each sound frame (0x0025BF64; docs/sound.md, "The end of the sound's
frame"), with startup_soundcmd.py's made-up sounds, machines, entries and objects and startup_sound_frame.py's hooks;
sound_end_ops.h is our side. Every value is a hexadecimal word, a float by its bits.

  'szrun n'            the frame's end (0x0025BF64) n times; the state, the words and the calls after each; 0: as they are
  'szcall what ...'    one part alone (CALLS); its answer, then the same
  'szput what ...'     ring o v the ring's word at o; stop n a b entry n to stop a frames from now over b (+0xF4, +0xF8);
                       aim v n the sound objects' second ramp to v over n frames (0x00297474); ramp n i v t s f entry n's
                       ramp i, its value, target, step and frames; fade k f c machine k's sound's fade to its pause: its
                       frames and how many are done (+0x7C, +0x80); logger k machine k given a state logger with nothing to
                       tell; virtual k its state's handler of the form a virtual member has, noted as 'vz:'; eramps n c
                       entry n's ramps' count; own n o entry n in sound object o's list; rcount v the ring's list's count;
                       ocount v that of the sound objects in use
  'sznull what [n]'    a pointer taken away: pool3c, pool38, or entry n's handle
"""
import struct

import arm_original

OPS = ('szrun', 'szcall', 'szput', 'sznull')
FRAME = 0x0025BF64
CALLS = {'music': 0x00294644, 'entries': 0x002DF220, 'objects': 0x002977C8, 'ring': 0x0025BF90, 'step': 0x001DFA10,
         'dark': 0x004EC178, 'held': 0x00540504, 'wait': 0x0025828C, 'next': 0x00258244, 'calc': 0x00257EA0,
         'object': 0x0019A2EC, 'send128': 0x002974F0, 'send130': 0x002975CC}
SET_RAMP74 = 0x00297474
AREA = arm_original.HEAP + 0x92000   # after startup_sound_frame's
LOGGER, VIRTUAL, AREA_SIZE = AREA, AREA + 0x80, 0x200
SLOT = 31                            # the stub for 'szput virtual' (arm_original's stub slots)
SHOWN = 12                           # the entries shown whole, in use or not
BX_LR = 0xE12FFF1E


class SoundEndOps:
    def __init__(self, commands):
        self.s, self.o = commands, commands.orig

    def state(self):
        o, u, s = self.o, self.o.u32, self.s.frame.s_ptr()
        byte = lambda at: o.o.read(at, 1)[0]
        out = ['%x' % byte(s + 0x7D)]
        m2, ring, pools = u(s + 0x4C), u(s + 0x40), [u(s + 0x3C), u(s + 0x38)]
        heads = [m2 + 0x14 + 0x10 * i for i in range(5)] if m2 else []
        heads += [ring + 0x58] if ring else []
        heads += [p + k for p in pools if p for k in (0x14, 0x24)]
        out.append('n' + ','.join('%x' % u(h + 8) for h in heads))
        for p in pools:
            if p:
                slots = self.s.slots(p)
                free = [self.s.slot_text(slots, e) for e in self.s.members(p + 0x14)]
                out.append('f' + ','.join(free[:2] + free[-3:]))
        if ring:
            out.append('r' + ','.join('%x' % u(ring + k) for k in (0x68, 0x6C, 0x70, 0x74, 0x78, 0x80)))
        if pools[1]:
            for i in range(4):
                at = self.s.object_at(i)
                out.append('o%x,%x,%x' % (u(at + 0x40), u(at + 0x44), u(at + 0x30)))
        if pools[0]:
            for i in range(SHOWN):
                at = self.s.entry_at(i)
                out.append('e' + ','.join('%x' % u(at + k) for k in (0xE0, 0xE4, 0xE8, 0xF0, 0xF4, 0xF8, 0xFC, 0x100, 0x104)) +
                           ',' + o.o.read(at + 0x108, 10).hex())
        return ' '.join(out)

    def _after(self):
        s = self.s.frame.s_ptr()
        if all(self.o.u32(s + k) for k in (0x34, 0x38, 0x3C, 0x40, 0x44, 0x48, 0x4C, 0x50)):
            self.s.after()
            self.s.scene_after()
        return self.state()

    def _put(self, what, w):
        o, s, u = self.o, self.s, self.o.u32
        sys_ = s.frame.s_ptr()
        ms = s.machines()[0]
        if what == 'ring':
            o.put(u(sys_ + 0x40) + w[0], w[1])
        elif what == 'stop':
            o.put(s.entry_at(w[0]) + 0xF4, w[1])
            o.put(s.entry_at(w[0]) + 0xF8, w[2])
        elif what == 'aim':
            o.call(SET_RAMP74, [sys_, w[1]], [w[0]])
        elif what == 'ramp':
            at = u(u(s.entry_at(w[0]) + 0x84) + 4 * w[1])
            for i, v in enumerate(w[2:6]):
                o.put(at + 4 + 4 * i, v)
        elif what == 'fade':
            sound = u(ms[w[0]] + 0xC)
            o.put(sound + 0x7C, w[1])
            o.put(sound + 0x80, w[2])
        elif what == 'logger':
            o.put(ms[w[0]] + 0x24, LOGGER)
        elif what == 'eramps':
            o.put(s.entry_at(w[0]) + 0x7C, w[1])
        elif what == 'own':
            at = s.object_at(w[1])
            o.put(s.entry_at(w[0]) + 0x28, at)
            s.frame._push(at + 0x28, s.entry_at(w[0]))
        elif what == 'rcount':
            o.put(u(sys_ + 0x40) + 0x60, w[0])
        elif what == 'ocount':
            o.put(u(sys_ + 0x38) + 0x2C, w[0])
        elif what == 'virtual':   # {the slot's offset in the vtable, twice how far the object is from the owner, and 1}
            m = ms[w[0]]
            stub = o.o.stub([BX_LR], slot=SLOT)
            s._patch(stub, lambda *a: o.calls.append('vz:'), ret=False)
            o.uc.ctl_flush_tb()
            o.put(VIRTUAL, VIRTUAL + 0x10)
            o.put(VIRTUAL + 0x10 + 4, stub)
            at = u(m + 0x30) + 8 * o.o.read(m + 0x18, 1)[0]
            o.put(at, 4)
            o.put(at + 4, (2 * (VIRTUAL - m) + 1) & 0xFFFFFFFF)
        else:
            raise ValueError(what)

    def op(self, kind, args):
        self.s.frame._setup()
        o, s, u = self.o, self.s, self.o.u32
        sys_ = s.frame.s_ptr()
        if kind == 'szrun':
            out = []
            for _ in range(int(args[0], 16)):
                o.call(FRAME, [s.frame.s_ptr()])
                out.append(self._after())
            return ' / '.join(out or [self._after()]), [], False
        what, w = args[0], [int(a, 16) for a in args[1:]]
        if kind == 'szput':
            self._put(what, w)
            return '-', [], False
        if kind == 'sznull':
            o.put({'pool3c': sys_ + 0x3C, 'pool38': sys_ + 0x38}[what] if what != 'handle' else s.entry_at(w[0]) + 0x24, 0)
            return '-', [], False
        f, answer = CALLS[what], '-'
        ms, m2 = s.machines() if u(sys_ + 0x4C) else ([], 0)
        if what == 'music':
            o.call(f, [m2])
        elif what in ('entries', 'objects', 'ring'):
            o.call(f, [u(sys_ + {'entries': 0x3C, 'objects': 0x38, 'ring': 0x40}[what])])
        elif what == 'step':
            o.call(f, [s.entry_at(w[0])])
        elif what == 'object':
            o.call(f, [s.object_at(w[0])])
        elif what in ('dark', 'held'):
            answer = '%x' % (o.call(f, [sys_]) & 0xFF)
        elif what == 'wait':
            answer = '%x' % (o.call(f, [ms[w[0]]]) & 0xFF)
        elif what == 'next':
            o.call(f, [ms[w[0]], m2 + 0x64])
        elif what == 'calc':
            o.call(f, [ms[w[0]]])
        else:   # the delegates' calls, on the pointer each keeps to the pool
            o.call(f, [u(sys_ + 0x38) + (0x34 if what == 'send128' else 0x48)], [w[0]])
        return answer + ' ' + self._after(), [], False
