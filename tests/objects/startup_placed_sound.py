"""A placed actor's sounds asked for by name (docs/sound.md, "A placed actor's sounds"), with startup_soundcmd.py's
made-up sound library, entries, sound objects and actors; placed_sound_ops.h is our side. Numbers are hexadecimal; a
name is as 'sid' reads it, or '*n' for n letters 'a'.

  'pskind a m n'    actor a (made by 'sactor 1') answers its kind's name (its virtual +0x48 is the original's), with
                    its bytes +0x392 m and +0x393 n
  'psup id u'       the archive's user parameter u for the sound id, over what 'sinfo' gives every other
  'pspoke what i v'  made up: what 'part' takes sound object i's +0x14 away (v 0) or gives it back (1); 'count' sets
                    its list's count to v; 'actor' sets actor i's list of objects' count to v
  'pscall what ...' one of CALLS; its answer, then each actor's object at +0x3F0 and what startup_soundcmd.py shows
                    after a command:
                      play a name r            0x00150A84 on actor a, with the first machine's record when r
                      playf a name r           0x0014E500 on it, the same but always going with the actor
                      at a name x y z r        0x0014DBF4 on it, the place's floats as bits
                      step a name r v s..      0x004EA868 for Shadow Link's steps, actor a in Shadow Link's place (+0x5C, 'n' for none), at the rate v, with the
                                               game's random state s0 to s3; its answer, and the state after
                      pitch v, player v        0x0025B824 with the float of bits v, 0x0025B7D8 with the sound player v, on the
                                               first machine's record
                      ready a name             0x0014F0F8 with the name in a fixed string; its answer, the flag it
                                               sets and the string's first 64 bytes
                      follow a name other w r  0x0014E670, w whether the entry answers to `other` too
                      start o name             0x0019A014 on sound object o
                      startat o name h w       0x0019A020 with the first third machine's handle when h, and an answer
                                               word when w; h 2: pool entry 0's own handle
                      plays o name             0x00527794
                      stop o id n              0x0019A6DC over n frames
                      param name               0x00569834
                      has name mask            0x005881C8
                      begin e name             0x001E02B4 on pool entry e
                      beginat e name           0x001DF624 on it, with the first third machine's handle
"""
import re
import struct
from pathlib import Path

import arm_original

OPS = ('pskind', 'psup', 'pspoke', 'pscall')
CALLS = {'at': 0x0014DBF4, 'play': 0x00150A84, 'playf': 0x0014E500, 'ready': 0x0014F0F8, 'follow': 0x0014E670, 'start': 0x0019A014, 'startat': 0x0019A020,
         'plays': 0x00527794, 'stop': 0x0019A6DC, 'param': 0x00569834, 'has': 0x005881C8, 'begin': 0x001E02B4,
         'beginat': 0x001DF624}
EFFECTS_NAME, SOUND_PTR = 0x00521028, 0x00711F50
SAFE_STRING_VTABLE, FIXED_STRING_VTABLE = 0x006F5988, 0x006F5C98
AREA = arm_original.HEAP + 0x96000   # after startup_world_sound's
VTABLE, FLAG, OUT, STRING, OTHER, OTHER_TEXT = AREA, AREA + 0x60, AREA + 0x64, AREA + 0x70, AREA + 0x80, AREA + 0x90
PROFILES, TEXTS, STATE, AT_PLACE, SIZE = AREA + 0x100, AREA + 0x400, AREA + 0x700, AREA + 0x710, 0x800
INPUT_PTR = 0x007124F0   # the game input, whose random numbers are at +0x660
ROOT = Path(__file__).resolve().parents[2]


def kind_name(code, kind):
    """The name of the actor's kind, from the player's code."""
    text = (ROOT / 'src/game/actor/actor_names_0x005D0FF8.inc').read_text()
    at = {int(a, 0): int(b, 0) for a, b in re.findall(r'ACTOR_NAME\((\d\w*),\s*(\d\w*)\)', text)}[kind]
    start = at - 0x00100000
    return code[start:code.index(0, start)].decode('ascii')


class PlacedSoundOps:
    def __init__(self, commands):
        self.s, self.o = commands, commands.orig
        self.parts = {}

    def _text(self, spec):
        return 'a' * int(spec[1:], 16) if spec.startswith('*') else self.s.name(spec)

    def _string(self, at, pointer, text):
        self.o.o.write(pointer, text.encode() + b'\0')
        self.o.o.write(at, struct.pack('<II', SAFE_STRING_VTABLE, pointer))
        return at

    def _kind(self, a, m, n):
        o = self.o
        from startup_soundcmd import ACTORS, ACTOR_SIZE, ACTOR_VT_YES, INFOS, LONG_NAME
        at, profile, text = ACTORS + ACTOR_SIZE * a, PROFILES + 0x20 * a, TEXTS + 0x40 * a
        o.o.write(VTABLE, bytes(0x50))
        o.put(VTABLE, o.u32(ACTOR_VT_YES))
        o.put(VTABLE + 0x48, EFFECTS_NAME)
        kind = o.u32(INFOS + 0x10 * a + 8)
        o.o.write(profile, bytes(0x20))
        o.put(profile + 8, kind)
        name = kind_name(arm_original.code_bin_path().read_bytes(), kind)
        self._string(profile + 0xC, text, name)
        o.put(at, VTABLE)
        o.put(at + 0x2D0, profile)
        o.o.write(at + 0x392, bytes([m, n]))

    def op(self, kind, args):
        import startup_soundcmd as sc
        o, s = self.o, self.s
        if kind == 'pskind':
            self._kind(*[int(a, 16) for a in args])
            return '-', [], False
        if kind == 'psup':
            s.params[int(args[0], 16)] = int(args[1], 16)
            return '-', [], False
        if kind == 'pspoke':
            what, i, v = args[0], int(args[1], 16), int(args[2], 16)
            if what == 'actor':
                o.put(sc.ACTORS + sc.ACTOR_SIZE * i + 0x400, v)
            elif what == 'count':
                o.put(s.object_at(i) + 0x30, v)
            else:
                at = s.object_at(i) + 0x14
                if not v:
                    self.parts[i] = o.u32(at)
                o.put(at, self.parts[i] if v else 0)
            return '-', [], False
        s._library_all()
        what, args = args[0], args[1:]
        f, sound = CALLS.get(what), o.u32(SOUND_PTR)
        actor = lambda: sc.ACTORS + sc.ACTOR_SIZE * int(args[0], 16)
        record = lambda r: o.u32(sound + 0x50) + 0x78 if int(r, 16) else 0
        holder = lambda h: {0: 0, 1: s.machines()[0][0] + 0xC, 2: s.entry_at(0) + 0x20}[int(h, 16)]
        name = lambda spec: self._string(sc.NAME2, sc.LONG_NAME, self._text(spec))
        run = lambda *a: o.call(f, list(a), budget=50_000_000)
        answer = '-'
        if what in ('play', 'playf'):
            answer = '%x' % (run(actor(), name(args[1]), record(args[2])) & 0xFF)
        elif what == 'at':
            o.o.write(AT_PLACE, struct.pack('<3I', *(int(v, 16) for v in args[2:5])))
            answer = '%x' % (run(actor(), name(args[1]), AT_PLACE, record(args[5])) & 0xFF)
        elif what == 'step':
            state, input_was = STATE, o.u32(INPUT_PTR)
            o.o.write(state, struct.pack('<4I', *(int(v, 16) for v in args[4:8])))
            o.put(INPUT_PTR, state - 0x660)
            o.put(sound + 0x5C, 0 if args[0] == 'n' else actor())
            got = o.call(0x004EA868, [sound, name(args[1]), record(args[2]), 1], [int(args[3], 16)], budget=50_000_000) & 0xFF
            o.put(sound + 0x5C, 0)
            o.put(INPUT_PTR, input_was)
            answer = '%x:%s' % (got, ','.join('%x' % o.u32(state + 4 * i) for i in range(4)))
        elif what == 'pitch':
            s.frame._setup()   # which answers the sound's own pitch (0x0040E1A8)
            o.call(0x0025B824, [record('1')], [int(args[0], 16)])
        elif what == 'player':
            o.call(0x0025B7D8, [record('1'), int(args[0], 16)])
        elif what == 'ready':
            text = self._text(args[1]).encode()
            size = 64 if len(text) < 64 else len(text) + 1
            o.o.write(sc.LONG_NAME, text + b'\0' + b'\xcc' * (size - len(text) - 1))
            o.o.write(STRING, struct.pack('<III', FIXED_STRING_VTABLE, sc.LONG_NAME, size))
            o.o.write(FLAG, b'\0')
            got = run(actor(), STRING, FLAG) & 0xFF
            answer = '%x:%x:%s' % (got, o.o.read(FLAG, 1)[0], o.o.read(sc.LONG_NAME, 64).hex())
        elif what == 'follow':
            other = self._string(OTHER, OTHER_TEXT, self._text(args[2]))
            answer = '%x' % (run(actor(), name(args[1]), other, int(args[3], 16), record(args[4])) & 0xFF)
        elif what == 'start':
            r0 = run(s.object_at(int(args[0], 16)), name(args[1]))
            answer = s.slot_text(s.slots(s.pool3c()), r0)
        elif what == 'startat':
            o.put(OUT, 0xFFFFFFFF)
            r0 = run(s.object_at(int(args[0], 16)), name(args[1]), holder(args[2]), OUT if int(args[3], 16) else 0)
            answer = '%s:%x' % (s.slot_text(s.slots(s.pool3c()), r0), o.u32(OUT))
        elif what == 'plays':
            answer = '%x' % (run(s.object_at(int(args[0], 16)), name(args[1])) & 0xFF)
        elif what == 'stop':
            run(s.object_at(int(args[0], 16)), int(args[1], 16), int(args[2], 16))
        elif what == 'param':
            answer = '%x' % run(sound, name(args[0]))
        elif what == 'has':
            answer = '%x' % (run(sound, name(args[0]), int(args[1], 16)) & 0xFF)
        else:
            e = s.entry_at(int(args[0], 16))
            answer = '%x' % (run(e, o.u32(sound + 0x40), name(args[1]), holder('1')) & 0xFF)
        s.after()
        slots = s.slots(o.u32(sound + 0x38))
        held = ','.join(s.slot_text(slots, o.u32(sc.ACTORS + sc.ACTOR_SIZE * i + 0x3F0))
                        for i in range(s.actors) if i not in s.null_actors)
        return answer + ' H=' + held, [], False
