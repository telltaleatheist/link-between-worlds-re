"""The faders that show the last picture of a screen on a model of their own (docs/render-task.md, "The capture faders") on the original's side
of startup_run.py; capture_ops.h is our side. Every value is a hexadecimal word, a float its bits. `i` is the fader's place in the set: 4 the
loading fader, b the slit, d the way out of a battle.

  'cfstep i s [h]'   its slot +0x5C, step s of its fade; with h, the test's own heap ('rtask') is the current one
  'cfcount i [n]'    its slot +0x58, n times
  'cfend i'          its slot +0x70, a frame's end
  'cfput i what v'   shot: its capture's state; fade: its +0x1D4; amount (+0x1E4); part (+0x1E9); mode: its three bytes at +0x1F0; machine: the
                     loading fader's state; keep: its capture's +0x82, whether the next one empties the room first
  'cfplay i a at v'  what its animator a (0 +0x1F8, 1 the second) plays first: a word, or at 26 a byte
  'cfstart i s'      its slot +0x80 alone, which step s calls once the model is made
  'cfto s'           the loading fader's state changed to s (0x00668E44)
  'cfside v'         the side the slit parts to (0x007128A8)
  'cfnone i what'    made null: capture, heap (the capture's), model, animator, second, resource (its model's file), plays (the animator's), clip k
                     (its table's), meshes (how many the model has), world (0x00709DF8), task (the render task), render (the render singleton), ui
  'cfdraw s'         startup_frame_draw.py's 'fdopen s 1': our side asks nothing of what the meshes tell our renderer
The answer of the first four is the fader: its steps' lengths, its capture's state and pictures, its model with what it is placed by, its
animators, the commands of its pictures, and what it tells the world, the render task and the render singleton.
"""
import struct

import startup_frame_draw
import startup_render

OPS = ('cfdraw', 'cfstep', 'cfcount', 'cfend', 'cfput', 'cfplay', 'cfside', 'cfnone', 'cfto', 'cfstart')
FADERS, WORLD, TASK_RENDER, RENDER, UI, SIDE = 0x00712450, 0x00709DF8, 0x00712F70, 0x0070B960, 0x0070B800, 0x007128A8
CHANGE = 0x00668E44   # the loading fader's machine
SECOND = {4: 0x31C, 0xD: 0x2F8}
PUT = { 'fade': (0x1D4, '<I'), 'amount': (0x1E4, '<I'), 'part': (0x1E9, '<B'), 'machine': (0x214, '<B')}


class CaptureOps:
    def __init__(self, orig):
        self.o = orig

    def shown(self, i):
        o, u, hexed = self.o, self.o.u32, lambda at, n: self.o.o.read(at, n).hex()
        anim, t = o.resload.anim, u(u(FADERS) + 0x10 + 4 * i)
        capture, model = u(t + 0x1EC), u(t + 0x1F4)
        out = '%s,%s;' % (hexed(t + 0x1D4, 0x14), hexed(t + 0x1E8, 2))
        heap = u(capture + 4) if capture else 0
        out += '%x,%x:%x,%s' % (o.u8(capture + 0x50), heap, u(heap + 0x20) if heap else 0, hexed(capture + 0x70, 0x11)) if capture else '-'
        out += ';%s' % (hexed(model + 0x74, 0x3C) + ',' + hexed(model + 0xB0, 0x30) + ',%x,' % u(model + 0x164) + anim._model(model) if model else '-')
        for at in [0x1F8] + ([SECOND[i]] if i in SECOND and model else []):
            out += ';' + (anim.animator_line(u(t + at)) if u(t + at) else '-')
        out += ';'
        for eye in range(2):
            at, n = struct.unpack('<2I', o.o.read(t + 0x200 + 8 * eye, 8))
            out += '%x:%s,' % (at, hexed(at, 4 * n))
        if i == 4:
            out += '%x,%x,%x' % (o.u8(t + 0x214), u(t + 0x210), u(t + 0x134 + 0x44))
        world, task, render = u(WORLD), u(TASK_RENDER), u(RENDER)
        return out + ';%s,%s,%s' % (hexed(world + 0x65, 2) if world else '-', hexed(task + 0x214, 16) if task else '-',
                                    '%x' % o.u8(render + 0x2C1E) if render else '-')

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        if kind == 'cfside':
            o.o.write(SIDE, bytes([int(words[0], 16)]))
            return '-', [], False
        i = int(words[0], 16)
        if kind == 'cfto':
            t = u(u(FADERS) + 0x10 + 4 * 4)
            o.call(CHANGE, [t + 0x210, i])
            return self.shown(4), [], False
        if kind == 'cfdraw':
            return o.frame_draw.opening('fdopen', [i, 1])
        t = u(u(FADERS) + 0x10 + 4 * i)
        if kind in ('cfstep', 'cfcount', 'cfend', 'cfstart'):
            slot = {'cfstep': 0x5C, 'cfstart': 0x80, 'cfcount': 0x58, 'cfend': 0x70}[kind]
            n = int(words[1], 16) if len(words) > 1 else 1
            if kind in ('cfstep', 'cfstart'):
                o.put(startup_frame_draw.ARG, n)
            into = o.render._in_heap if len(words) > 2 else lambda call: call()
            for _ in range(n if kind == 'cfcount' else 1):
                into(lambda: o.call(u(u(t) + slot), [t] + ([startup_frame_draw.ARG] if kind in ('cfstep', 'cfstart') else []), budget=startup_render.PREPARE_BUDGET))
            return self.shown(i), [], False
        if kind == 'cfplay':
            a, at, v = (int(w, 16) for w in words[1:])
            play = u(u(t + (SECOND[i] if a else 0x1F8)) + 0xC + 8)
            o.o.write(play + at, struct.pack('<B' if at >= 0x24 else '<I', v))
            return self.shown(i), [], False
        what = words[1]
        if kind == 'cfput':
            if what == 'mode':
                o.o.write(t + 0x1F0, bytes(int(w, 16) for w in words[2:5]))
            else:
                at, form = PUT.get(what, (0, '<B'))
                o.o.write(t + at if at else u(t + 0x1EC) + {'shot': 0x50, 'keep': 0x82}[what], struct.pack(form, int(words[2], 16)))
            return '-', [], False
        places = {'capture': lambda: t + 0x1EC, 'heap': lambda: u(t + 0x1EC) + 4, 'model': lambda: t + 0x1F4, 'animator': lambda: t + 0x1F8,
                  'second': lambda: t + SECOND[i], 'plays': lambda: u(t + 0x1F8) + 0xC + 8, 'resource': lambda: u(t + 0x1F4) + 0x50, 'meshes': lambda: u(t + 0x1F4) + 0x5C,
                  'clip': lambda: u(u(t + 0x1F8) + 8) + 4 * int(words[2], 16), 'world': lambda: WORLD, 'task': lambda: TASK_RENDER,
                  'render': lambda: RENDER, 'ui': lambda: UI}
        o.put(places[what](), 0)
        return '-', [], False
