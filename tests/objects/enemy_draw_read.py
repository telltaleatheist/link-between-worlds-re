"""An enemy drawn, and its frame ended (src/game/enemies/enemy_draw.cpp), on the original's side of startup_run.py; tests/objects/enemy_draw_ops.cpp
runs ours. The enemy is enemy_made_read.py's ('en make'). One op, 'ep' and a verb; numbers are hex, a float its bits.

  on                its own from here on: none of what the verbs below make is there yet
  set o.n.v ...     its n bytes at o; 'react o.n.v ...' the same of its reactions
  own m             which of the nine things a kind may have called in place of the class's (+0x800 to +0x820) are there, a bit each
  model i h [none]  another instance of its model at the place i of its list, h what is done with it; or none there
  bare i [none]     the materials of the model i are none that are there; or it has no list of them; 'dull i' it has no colors, 'limp i' no skeleton
  lit i a b         which of its first and its second colors the model i has
  under x z|none    how big its shadow is each way, times what it is given; or there is none for it to show
  blind, calm       it has no sight; it has no reactions; 'harmless' no targets, 'modelless' no model, while something is called
  odd t             the shape others touch is of the type t, while something is called
  anim k a          an animation a of its file's played on what k says: 0 its model as its motion, 1 the same as its materials'; 2 + 2i and
                    3 + 2i the extra model i
  size v            how big the model of its kind is; 'sizes' that of all 640 kinds
  engine n|none     how many frames the game has counted; 'event 0|1|none' whether an event runs; 'pitch' the camera's object is gone
  link none|nobody|nowhere|there    the object that knows Link: none, one with no Link, one that doesn't know where he is, or with both
  him x y z a l m s f b x y z p     his place, angle, life and the most he can have, state and its frames, whether and at what he looks, and the pull
  mindless          he has no machine
  extra i j m b x   the extra model i: the joint it is held by, whether it moves by itself, whether as big as the enemy, whether it has a model
  list n            the first n of them in the enemy's list while something is called
  lost i            the extra model i has no enemy; 'strip i' no model any more
  pose y|- n        0x004F5BD8 with the angle y or none
  after n           0x004F68AC
  color n           0x004F95A0
  first n           0x0058ADE0
  put i x y z|- p y 0x0026171C for the extra model i: at a place or none, with p and y or none (-)
  look x y z k f    0x001DDDF0

Each compares what was called in the kind's place, in order, with how its model, shapes and shadow stood then; its models, the extra ones and their
animations whole; Link's look; and every byte of the enemy and its parts."""
import struct

import arm_original
import stage_read
from enemy_made_read import BUDGET, BX_LR

OPS = ('ep',)
AT = arm_original.HEAP + 0x3FD000   # apart from the other modules' areas
OWN, CODE, YAW, SIZE_AT, EXTRAS, LINK, EVENTS, PLACE, REQUEST, HIM, MACHINE = (
    AT + a for a in (0, 0x100, 0x180, 0x190, 0x200, 0x400, 0x500, 0x580, 0x600, 0x800, 0x1000))
EXTRA_SIZE, SPAN = 0x40, 0x1100
POSE, AFTER, COLOR, FIRST, PUT, LOOK = 0x004F5BD8, 0x004F68AC, 0x004F95A0, 0x0058ADE0, 0x0026171C, 0x001DDDF0
MAKE_MODEL, INSERT, NEW, ANIMATOR, SET, SET_UP, ASK, PLAY = (0x0014E428, 0x0010F1DC, 0x0010BAB4, 0x0016A2FC, 0x0016A2A4, 0x0016A02C, 0x002C11E8, 0x0016898C)
ENGINE, EVENT, LINK_PTR, PITCH = 0x00712468, 0x0070B728, 0x0070FB60, 0x0070ADB0
CALLED = 0x800, 0x804, 0x808, 0x80C, 0x810, 0x814, 0x818, 0x81C, 0x820


class EnemyDrawOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig, self.on = orig, False
        self._new()
        orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._called, None, CODE, CODE + 4 * len(CALLED) - 1))

    def _new(self):
        self.log, self.others, self.animators, self.extras = [], {}, {}, {}
        self.listed, self.gone = 0, {}

    @property
    def me(self):
        return self.orig.enemy_made.enemy

    def _words(self, at, n):
        return ','.join('%x' % v for v in struct.unpack('<%dI' % n, self.orig.o.read(at, 4 * n)))

    # --- what is called in the class's place ---
    def _called(self, uc, pc, size, user):
        if not self.on:
            return
        o, w, u, me = self.orig, self._words, self.orig.u32, self.me
        i = (pc - CODE) // 4
        m, s = u(me + 0x40C), u(me + 0x41C)
        out = 'c%d' % i + (':' + w(o.reg(1), 3) if CALLED[i] == 0x808 else '')
        out += '@%x,%x@' % (u(me + 0x414), u(me + 0x59C))
        if m:
            out += '%x,%s,%s' % (u(m + 0x164), w(m + 0x74, 15), w(u(u(m + 0x24) + 0x14), 12) if u(m + 0x24) else '-')
        for at in (0x424, 0x42C, 0x430, 0x434):
            shape = u(me + at)
            out += '@' + ('%s,%s' % (w(shape + 4, 9), w(shape + 0x34, 6)) if shape else '-')
        out += '@' + ('%s,%s' % (w(u(s + 0x1C) + 0x64, 15), o.u8(u(s + 0x1C) + 0xA0)) if s else '-')
        self.log.append(out)
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def _model(self, m):
        u, b = self.orig.u32, self.orig.u8
        if not m:
            return '-'
        colors = u(m + 0x150)
        lit = '.'.join('%x' % b(colors + at) for at in (0, 1, 0x14, 0x15)) if colors else '-'
        return '%x,%s,%s,' % (u(m + 0x164), lit, self._words(m + 0x74, 15)) + self.orig.resload.anim._model(m)

    def _state(self, answer):
        o = self.orig
        log, self.log = self.log, []
        out = [answer, ' '.join(log), self._model(o.u32(self.me + 0x40C))]
        out += [self._model(self.others[i]) for i in sorted(self.others)]
        out += [self._model(o.u32(EXTRAS + EXTRA_SIZE * i + 0x18)) for i in sorted(self.extras)]
        out += [o.resload.anim.animator_line(self.animators[k]) for k in sorted(self.animators)]
        out.append(self._words(HIM + 0x70C, 4) + ',%x' % o.u8(HIM + 0x6BF))
        return o.life._state(';'.join(out))

    # --- the operation ---
    def _call(self, at, *args, floats=()):
        """A call with the objects it asks as the verbs above say, and the extra models in the enemy's list."""
        o, u, put = self.orig, self.orig.u32, self.orig.put
        kept = {p: u(p) for p in self.gone}
        for p, v in self.gone.items():
            put(p, v)
        head = self.me + 0x884
        for i in range(self.listed):
            o.call(INSERT, [head, EXTRAS + EXTRA_SIZE * i + 0x28])
            put(head + 8, u(head + 8) + 1)
        got = o.course._in_heap(lambda: o.call(at, list(args), floats, budget=BUDGET))
        if self.listed:
            put(head, head)
            put(head + 4, head)
            put(head + 8, 0)
        for p, v in kept.items():
            put(p, v)
        return got

    def _instance(self):
        o = self.orig
        return o.course._in_heap(lambda: o.call(MAKE_MODEL, [self.me, 1, 0, 0, 0, 0, 0], budget=BUDGET))

    def _animator(self, k, number):
        o, u = self.orig, self.orig.u32
        extra = EXTRAS + EXTRA_SIZE * ((k - 2) // 2)
        holder = self.me + (0x410, 0x418)[k] if k < 2 else extra + (0x1C, 0x20)[k % 2]
        model = u(self.me + 0x40C) if k < 2 else u(extra + 0x18)

        def make():
            a = o.call(ANIMATOR, [o.call(NEW, [0xA8]), 1, 0, 1], budget=BUDGET)
            o.call(SET, [a, 0, u(u(u(self.me + 0x4E0) + 0xDC) + 4 * number)], budget=BUDGET)
            o.call(SET_UP, [a, 0xFFFFFFFF, 0xFFFFFFFF, model], budget=BUDGET)
            o.call(ASK, [REQUEST, 0, 0, 0], budget=BUDGET)
            o.call(PLAY, [a, REQUEST], budget=BUDGET)
            return a
        self.animators[k] = a = o.course._in_heap(make)
        o.put(holder, a)

    def op(self, kind, rest):
        o = self.orig
        u, put, write, me = o.u32, o.put, o.o.write, self.me
        verb, *w = rest.split()
        x = lambda i: int(w[i], 16)
        nothing = ('-', [], False)
        if verb == 'on':
            self.on = True
            self._new()
            write(AT, bytes(SPAN))
            for i in range(len(CALLED)):
                write(OWN + 8 * i, struct.pack('<2I', OWN + 8 * i + 4, CODE + 4 * i))
                put(CODE + 4 * i, BX_LR)
            o.uc.ctl_flush_tb()
            put(LINK + 0x10, HIM)
            put(LINK + 0x1C, HIM + 0x3D0)
            put(HIM + 0x614, MACHINE)
        elif verb in ('set', 'react'):
            base = me if verb == 'set' else u(me + 0x510)
            for item in w:
                at, n, v = (int(k, 16) for k in item.split('.'))
                write(base + at, struct.pack('<I', v)[:n])
        elif verb == 'own':
            for i, at in enumerate(CALLED):
                put(me + at, OWN + 8 * i if x(0) >> i & 1 else 0)
        elif verb == 'model':
            at = me + 0x5A8 + 0xC * x(0)
            if len(w) == 2:
                self.others[x(0)] = self._instance()
            put(at, 0 if len(w) > 2 else self.others[x(0)])
            write(at + 4, bytes([x(1)]))
            write(me + 0x650, bytes([max(o.u8(me + 0x650), x(0) + 1)]))
        elif verb == 'bare':
            states = u(me + 0x5A8 + 0xC * x(0)) + 0x20
            put(states if len(w) > 1 else u(states), 0)
        elif verb == 'dull':
            put(u(me + 0x5A8 + 0xC * x(0)) + 0x150, 0)
        elif verb == 'limp':
            put(u(me + 0x5A8 + 0xC * x(0)) + 0x24, 0)
        elif verb == 'lit':
            colors = u(u(me + 0x5A8 + 0xC * x(0)) + 0x150)
            write(colors, bytes([x(1)]))
            write(colors + 0x14, bytes([x(2)]))
        elif verb == 'under':
            shadow = u(me + 0x41C)
            if w[0] == 'none':
                put(shadow + 0x1C, 0)
            else:
                put(shadow + 0x10, x(0))
                put(shadow + 0x18, x(1))
        elif verb == 'blind':
            put(me + 0x438, 0)
        elif verb == 'harmless':
            self.gone[me + 0x420] = self.gone[me + 0x428] = 0
        elif verb == 'modelless':
            self.gone[me + 0x40C] = 0
        elif verb == 'odd':
            at = u(me + 0x424) + 0x54
            self.gone[at] = (u(at) & 0xFFFF0000) | x(0)
        elif verb == 'calm':
            put(me + 0x510, 0)
        elif verb == 'anim':
            self._animator(x(0), x(1))
        elif verb == 'size':
            put(SIZE_AT, x(0))
            put(u(me + 0x2D0) + 0x14, SIZE_AT)
        elif verb == 'sizes':
            return ','.join('%x' % u(u(u(stage_read.PROFILES + 4 * i) + 0x14)) for i in range(stage_read.ACTOR_COUNT)), [], False
        elif verb == 'engine':
            if w[0] == 'none':
                self.gone[ENGINE] = 0
            else:
                put(u(ENGINE) + 0x10, x(0))
        elif verb == 'event':
            self.gone[EVENT] = 0 if w[0] == 'none' else EVENTS
            put(EVENTS + 0x44, x(0) if w[0] != 'none' else 0)
        elif verb == 'pitch':
            self.gone[PITCH] = 0
        elif verb == 'link':
            self.gone[LINK_PTR] = 0 if w[0] == 'none' else LINK
            put(LINK + 0x10, 0 if w[0] == 'nobody' else HIM)
            put(LINK + 0x1C, 0 if w[0] == 'nowhere' else HIM + 0x3D0)
        elif verb == 'him':
            write(HIM + 0x3D0, struct.pack('<3I', x(0), x(1), x(2)))
            put(HIM + 0x3E8, x(3))
            write(HIM + 0x598, bytes([x(4), x(5)]))
            write(MACHINE + 0x42, struct.pack('<HI', x(6), x(7)))
            write(HIM + 0x6BF, bytes([x(8)]))
            write(HIM + 0x70C, struct.pack('<4I', *(x(i) for i in range(9, 13))))
        elif verb == 'mindless':
            put(HIM + 0x614, 0)
        elif verb == 'extra':
            at = EXTRAS + EXTRA_SIZE * x(0)
            write(at, bytes(EXTRA_SIZE))
            put(at + 0x10, me)
            put(at + 0x18, self._instance() if x(4) else 0)
            write(at + 0x24, bytes([x(3), x(2)]))
            put(at + 0x30, x(1))
            self.extras[x(0)] = True
        elif verb == 'lost':
            put(EXTRAS + EXTRA_SIZE * x(0) + 0x10, 0)
        elif verb == 'strip':
            put(EXTRAS + EXTRA_SIZE * x(0) + 0x18, 0)
        elif verb == 'list':
            self.listed = x(0)
        elif verb == 'pose':
            if w[0] != '-':
                put(YAW, x(0))
            self._call(POSE, me, 0 if w[0] == '-' else YAW, x(1))
            return self._state('-')
        elif verb == 'after':
            self._call(AFTER, me, x(0))
            return self._state('-')
        elif verb == 'color':
            self._call(COLOR, me, x(0))
            return self._state('-')
        elif verb == 'first':
            return self._state(bytes(o.o.read(self._call(FIRST, me + 0x5A8, x(0)), 4)).hex())
        elif verb == 'put':
            if w[1] != '-':
                write(PLACE, struct.pack('<3I', x(1), x(2), x(3)))
            pitch, yaw = w[-2:]
            put(YAW, 0 if yaw == '-' else int(yaw, 16))
            put(YAW + 4, 0 if pitch == '-' else int(pitch, 16))
            self._call(PUT, EXTRAS + EXTRA_SIZE * x(0), 0 if w[1] == '-' else PLACE, 0 if yaw == '-' else YAW, 0 if pitch == '-' else YAW + 4)
            return self._state('-')
        elif verb == 'look':
            write(PLACE, struct.pack('<3I', x(0), x(1), x(2)))
            return self._state('%x' % (self._call(LOOK, HIM, PLACE, x(3), floats=(x(4),)) & 0xFF))
        else:
            raise ValueError(verb)
        return nothing
