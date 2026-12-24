"""What plays Link's drawn model (src/game/player/link_motion.cpp, and the turning of his joints in player_model.cpp) on the original's
side of startup_run.py, after link_body_read.py's 'lb make'; tests/objects/link_motion_ops.cpp runs ours. The Player, his state
machine and his effects are the test's own: only what these functions read of them is there. One op, 'lo' and a verb; numbers are
hex, a float its bits. `m` is upper or lower, one of the two motions.

  him [x v]*       v given to x of him or his state machine (HIM's names); the first time, both motions are given that machine too
  world k b        the kind of place he is in, and whether an event runs; '-' for either: the object that has it is not there
  gone x           'player', 'stands' (his +0x604), 'machine' (his +0x614) or 'owner' (the motions' machine) null
  effects e p s q  both motions given effects: with a link to effects (e) that is played (p), and to sounds (s) that are (q)
  put o v          the word v at the model's +o (a byte or halfword where that is what is there)
  play m f r l g   the frame, the rate, the last frame and whether it goes round of what m plays
  rate m r         its rate alone
  name n [t]       the motion n called t, or nothing
  ask m n a f t    0x0028D580
  step m w h       0x0028D820
  endfade m        0x0028D7B4
  frame m a r      0x0028D700: at the frame a, with the rate r
  ended m          0x0053EDBC
  standing         0x0053F7CC
  is x [s]         0x0054000C (shield), 0x0053F164 (item24), 0x0052E8B4 (lamp), 0x0053F958 (follows), 0x0052E920 for the state s (carries), 0x0053FF0C (gets)
  joint j w*12     0x003790A0 for the chest (0), the head, the left hand, the left shoulder or the neck (4), its place those words
  face n           0x0028C8EC
  show             0x0028C76C
  flash            0x0028C1B0
  light            0x0028C5D0
  glow k           0x0028C4F8
  lit k            0x0028C788
  plain w          0x0028C8A0
  bare n           the first model's materials' list has no materials, and says it has n
  spring v*6 g*3 p d r   0x0014D7F4, and then 0x0014D8A4 with r
  stand p y v*3    0x004D7EB0
  whole s*3 y p*3 w      0x0028C068

A motion's answers are its own words, its animator whole and the model; 'whole' compares what link_body_read.py's 'make' does. What is
played of the effects and sounds is in the answer: the name, the frame and how."""
import struct

import arm_original
import links_read

OPS = ('lo',)
AT = arm_original.HEAP + 0x3F0000
PLAYER, MACHINE, STANDS, OTHER, EFFECTS, LINK, SOUNDS, LISTS, EVENTS, PLACE, SCRATCH = (
    AT + a for a in (0, 0x800, 0x980, 0xA80, 0xB00, 0xB40, 0xBA0, 0xC00, 0xC40, 0xD40, 0xE00))
EVENTS_AT, PLACE_AT = 0x0070B728, 0x00709DF8
ASK, STEP, ENDFADE, ENDED, STANDING, NAMES, PLACED, FACE, SHOW, GLOW, LIT, PLAIN, WHOLE, FLASH, LIGHT = (
    0x0028D580, 0x0028D820, 0x0028D7B4, 0x0053EDBC, 0x0053F7CC, 0x0070FC30, 0x003790A0, 0x0028C8EC, 0x0028C76C, 0x0028C4F8, 0x0028C788, 0x0028C8A0, 0x0028C068, 0x0028C1B0, 0x0028C5D0)
IS = {'shield': 0x0054000C, 'item24': 0x0053F164, 'lamp': 0x0052E8B4, 'carries': 0x0052E920, 'gets': 0x0053FF0C, 'follows': 0x0053F958}
FRAME = 0x0028D700
STATE_NAMES, BEFORE_STATES = 0x005C88D4, 0x00711198   # the static initializer that writes what is before the state table
SPRING, SPRING_REST, STAND = 0x0014D7F4, 0x0014D8A4, 0x004D7EB0
# name: where, and its size
HIM = {'sword': (PLAYER + 0x434, 4), 'shield': (PLAYER + 0x438, 4), 'item24': (PLAYER + 0x4C4, 4), 'wall': (PLAYER + 0x5B0, 4),
       'held': (PLAYER + 0x620, 4), 'b0': (PLAYER + 0x699, 1), 'b1': (PLAYER + 0x6A5, 1), 'b2': (PLAYER + 0x6B1, 1), 'ready': (PLAYER + 0x6BD, 1),
       'hearts': (PLAYER + 0x598, 1), 'most': (PLAYER + 0x599, 1), 'water': (STANDS + 0x328, 4), 'deep': (STANDS + 0x33C, 1),
       'state': (MACHINE + 0x42, 2), 'now': (OTHER + 0x42, 2), 'item': (MACHINE + 0x84, 1), 'c3': (MACHINE + 0xC3, 1), 'c4': (MACHINE + 0xC4, 1), 'c5': (MACHINE + 0xC5, 1), 'c9': (MACHINE + 0xC9, 1)}
MOTIONS = {'upper': 0x3C, 'lower': 0x5C}
SMALL = {0x50: 2, 0x52: 2, 0x70: 2, 0x72: 2, 0x41: 1, 0x42: 1, 0x61: 1, 0x62: 1, 0xC8: 1, 0xCA: 1, 0xCB: 1, 0xCC: 1, 0xCD: 1}
BUDGET = 400_000_000


def pack(*v):
    return struct.pack('<%dI' % len(v), *(a & 0xFFFFFFFF for a in v))


class LinkMotionOps:
    def __init__(self, orig):
        self.orig, self.ready, self.kind, self.busy = orig, 0, 0, 0

    @property
    def link(self):
        return self.orig.link_body.link

    def _him(self):
        o, m = self.orig, self.link
        if self.ready != m:
            o.o.write(AT, bytes(0xF00))
            for at, v in ((PLAYER + 0x604, STANDS), (PLAYER + 0x614, OTHER), (MACHINE + 0x10, PLAYER), (MACHINE + 0x18, m), (m + 0x3C, MACHINE), (m + 0x5C, MACHINE)):
                o.put(at, v)
            self.ready = m
            if not o.u32(BEFORE_STATES):
                o.call(STATE_NAMES, [], budget=BUDGET)

    def _call(self, at, *args):
        """The function, with the effects' and sounds' playing answered: what was played."""
        o = self.orig
        links = o.links
        links.answering, links.log = True, []
        try:
            got = o.call(at, list(args), budget=BUDGET)
        finally:
            links.answering = False
        out = ''
        for line in links.log:
            pc, _, name, frame, how = line.split(',')
            out += ' %s,%s,%s,%s' % ('e' if int(pc, 16) == links_read.PLAY_EFFECTS else 's', name, frame, how)
        links.log = []
        return got, out + ' ' + ','.join('%x' % o.u32(LISTS + 4 * i) for i in range(12))

    def _motion(self, which):
        o, m = self.orig, self.link
        at = m + MOTIONS[which]
        u = o.u32
        return ','.join('%x' % u(at + i) for i in (4, 8, 0x14, 0x18)) + ';' + o.link_body._animator(u(at + 0x10)) + ';' + o.link_body.anim._model(u(m + 0x10))

    def op(self, kind, rest):
        o, m = self.orig, self.link
        u, put, write = o.u32, o.put, o.o.write
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        words = lambda at, n: ','.join('%x' % u(at + 4 * i) for i in range(n))
        answer = '-'
        if verb == 'him':
            self._him()
            for name, v in zip(w[::2], w[1::2]):
                at, size = HIM[name]
                write(at, (int(v, 16) & (1 << 8 * size) - 1).to_bytes(size, 'little'))
        elif verb == 'world':
            self.kind, self.busy = (None if v == '-' else int(v, 16) for v in w)
        elif verb == 'gone':
            for at in {'player': (MACHINE + 0x10,), 'stands': (PLAYER + 0x604,), 'machine': (PLAYER + 0x614,), 'owner': (m + 0x3C, m + 0x5C)}[w[0]]:
                put(at, 0)
        elif verb == 'effects':
            write(EFFECTS, bytes(0x40))
            put(EFFECTS + 0x20, LINK if x(0) else 0)
            put(EFFECTS + 0x24, SOUNDS if x(2) else 0)
            write(EFFECTS + 0x3B, bytes([x(1), x(3)]))
            put(LINK + 0x38, LISTS)
            put(SOUNDS + 0x24, LISTS + 0x18)
            for at in (m + 0x58, m + 0x78):
                put(at, EFFECTS)
        elif verb == 'put':
            write(m + x(0), x(1).to_bytes(SMALL.get(x(0), 4), 'little'))
        elif verb == 'play':
            play = u(u(m + MOTIONS[w[0]] + 0x10) + 0x14)
            put(play + 8, x(1))
            put(play + 0x10, x(2))
            put(play + 0x14, x(3))
            write(play + 0x1C, bytes([x(4)]))
        elif verb == 'rate':
            put(u(u(m + MOTIONS[w[0]] + 0x10) + 0x14) + 0x10, x(1))
        elif verb == 'name':
            write(SCRATCH + 0x80, (w[1] if len(w) > 1 else '').encode() + b'\0')
            put(NAMES + 0x18 * x(0) + 4, SCRATCH + 0x80)
        elif verb == 'ask':
            _, log = self._call(ASK, m + MOTIONS[w[0]], x(1), x(2), x(3), x(4))
            answer = ','.join('%x' % u(m + MOTIONS[w[0]] + i) for i in (4, 8, 0x14, 0x18))
        elif verb == 'step':
            put(SCRATCH, 0)
            put(SCRATCH + 4, x(1))
            _, log = self._call(STEP, m + MOTIONS[w[0]], SCRATCH, x(2), 0)
            answer = self._motion(w[0]) + log
        elif verb == 'endfade':
            o.call(ENDFADE, [m + MOTIONS[w[0]]])
            answer = self._motion(w[0])
        elif verb == 'frame':
            o.call(FRAME, [m + MOTIONS[w[0]]], [x(1), x(2)])
            answer = self._motion(w[0])
        elif verb == 'ended':
            answer = '%x' % o.call(ENDED, [m + MOTIONS[w[0]]])
        elif verb == 'standing':
            kept = u(EVENTS_AT), u(PLACE_AT)
            put(EVENTS_AT, 0 if self.busy is None else EVENTS)
            put(PLACE_AT, 0 if self.kind is None else PLACE)
            put(EVENTS + 0x44, self.busy or 0)
            write(PLACE + 0x18, bytes([self.kind or 0]))
            answer = '%x' % o.call(STANDING, [MACHINE])
            put(EVENTS_AT, kept[0])
            put(PLACE_AT, kept[1])
        elif verb == 'is':
            answer = '%x' % o.call(IS[w[0]], [PLAYER if w[0] == 'carries' else MACHINE] + ([x(1)] if len(w) > 1 else []))
        elif verb == 'joint':
            joint = u(m + (0x84, 0x88, 0x90, 0x98, 0x8C)[x(0)])
            skeleton = u(u(m + 0x10) + 0x24)
            place = u(skeleton + 0x14) + 0x30 * joint
            if len(w) > 1:
                write(place, pack(*(x(1 + i) for i in range(12))))
            got = o.call(PLACED, [m + 0x34, skeleton, joint], budget=BUDGET)
            answer = '%x;' % got + ';'.join((words(place, 12), words(m + 0xDC, 6), words(m + 0x12C, 6), words(m + 0xC8, 2)))
        elif verb in ('face', 'show', 'glow', 'lit', 'plain', 'flash', 'light'):
            o.call({'face': FACE, 'show': SHOW, 'glow': GLOW, 'lit': LIT, 'plain': PLAIN, 'flash': FLASH, 'light': LIGHT}[verb], [m] + ([x(0)] if w else []), budget=BUDGET)
            if not u(u(u(m + 0x10) + 0x20)):   # 'bare'
                return '%x,%x' % (u(u(m + 0x10) + 0x164), u(m + 0xF4)), [], False
            return o.link_body._state()
        elif verb == 'bare':
            put(u(u(m + 0x10) + 0x20), 0)
            put(u(u(m + 0x10) + 0x20) + 4, x(0))
        elif verb == 'spring':
            put_all = lambda: write(SCRATCH, pack(*(x(i) for i in range(9))))
            put_all()
            o.call(SPRING, [SCRATCH, SCRATCH + 0x18], [x(9), x(10)])
            answer = words(SCRATCH, 6)
            put_all()
            got = o.call(SPRING_REST, [SCRATCH, SCRATCH + 0x18], floats=[x(9), x(10), x(11)])
            answer += ';%x;' % got + words(SCRATCH, 6)
        elif verb == 'stand':
            write(SCRATCH, pack(x(2), x(3), x(4)))
            o.call(STAND, [SCRATCH + 0x20, x(0), x(1), SCRATCH])
            answer = words(SCRATCH + 0x20, 12)
        elif verb == 'whole':
            write(SCRATCH, pack(x(0), x(1), x(2), x(4), x(5), x(6), 0, x(7)))
            _, log = self._call(WHOLE, m, SCRATCH, x(3), SCRATCH + 0xC, SCRATCH + 0x18)
            answer, heaps, fw = o.link_body._state()
            return answer + log, heaps, fw
        else:
            raise ValueError(verb)
        return answer, [], False
