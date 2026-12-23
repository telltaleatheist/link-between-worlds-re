"""The frame's drawing (the framework's slot +0x68, 0x00323180; docs/startup-world.md, "The frame's drawing") on the
original's side of startup_run.py, after the run; frame_draw_ops.h is our side. Every value is a hexadecimal word, a float
its bits.

  'fdblock i'            the frame's command block i made current; 2: none
  'fdset w at v'         a field of a screen's setup: w 0 the framework's own (+0xD4), 1 the top target's, 2 the bottom's
  'fdput what v ...'     mask (+0x168), nobottom (+0x189), frame (+0x124), color (the creation argument's four, +0x74),
                         places (its four from +0x60: the top's x and y, the bottom's), tree (0: no method tree manager)
  'fddraw n'             the slot whole. Each tree's draw, unless the tree is paused, writes n pairs of words
  'fdlayer n'            the slot's clear of a draw layer (0x00496358)
  'fdclear f s d r g b a'  the top target's clear (0x003CB588): flags, stencil, depth, color
  'fdfill f s'           0x003CB5F0 on the top target's setup: flags, and the list split first or not
  'fdout w'              a screen's copy out: 0 the top's (0x0049AAC8), 1 the right eye's (0x0049AE58), 2 the bottom's (0x0049AA90)
  'fdcopy x y s f'       0x004964F8 for the framework's setup: place, scale, upside down

The answer of the last six is the current block: its records and commands, byte for byte, and both targets' setups.

What a screen's drawing opens with, after 'primprep' and, for the faders, 'fset':
  'fdui'                 no game UI (0x0070B800)
  'fdnone k'             made null: 0 the renderer, 1 its implementation, 2 the display state, 3 the current target, 4 the
                         fader set, 5 the fader set's last task; 6: its list counted as one entry whatever it has
  'fdfresh'              the block's unwritten memory filled with 0xCD, so what a draw leaves unwritten shows
  'fdconst i r'          mesh i's attribute r made a constant, its commands to be made again
  'fdview x0 y0 x1 y1 p' the test's viewport and its posture
  'fdtint r g b a'       the color of the entry 'rcent' made last
  'fdopen s v'           0x0014A40C for screen s, over the viewport (v 0: none)
  'fdcovers f v'         0x0014B3D8, the flag f, over the viewport (v 0: none)
  'fdbegin', 'fdend'     the renderer's 0x00495090 and 0x00495080
  'fdquad t w*13'        0x00495130: turned or not, then the place, the size and the two colors
  'fdkind k p'           0x004979CC to kind k with picture p (0 none, 1 or 2 made up)
  'fdmesh i'             0x004968B4 for mesh i with its own indices
The answer of the last seven is the block's too, with the commands past the cursor, the renderer's state, its texture unit
and the display state's.
  'fdclean'              the interface's first drawer's rows cleared, which nothing writes when it is made
  'fdnohome'             the interface's node of the HOME button's sign taken away
  'fdcam i', 'fdlist n s' the interface's camera (+0x1438), and the words of the state its drawings of screen s start from
  'fdtask at v'          the render task's +0x210, +0x211, +0x214, +0x218, +0x21C or +0x220; 1bc: given the fader set, or none
  'fdask i at v'         a field of a picture waiting (from 'ranim make'); 10: nowhere to say it was taken; 11: made
                         as the v'th; 12: how many wait
  'fddemo on r g b a'    a demo, with its color laid over the top screen or not
  'fdeyes d s f e w*28'  0x003E23F4: the depth, the strength, moved to the screen or not, the eyes' distance, then a projection
                         and a view; the answer is what it gives, the parameters and both eyes' matrices
  'fdtop'                0x0012DCF4; 'fdone i' 0x0012DB6C for the i'th node listed (ff: none); 'fdicon' 0x0012E6EC; with a
                         1 more, the bottom screen's: 0x0012D9A8, 0x0012E484 and 0x0012E00C
  'fdslot n'             the task's slot +0x64, 0x0014C108; with 1 its +0x68, 0x0014C804, with 2 its +0x60, 0x0014B788: the
                         pictures waiting too
  'fdends a'             0x005FFDC0, or with a 1 0x00601468; 'fdopen34 n b': a packet left open before them, b the block's +0x3D
  'fdlines w*7'          0x005FF064
  'fdkeep i k n'         the render singleton's i'th recorded list: k 0 forgotten, 1 recorded, 2 n pairs of words written, 3 a call,
                         after which a new piece begins, 4 ended, 5 ended with n (the commands closed before), 6 played back,
                         7 the cursor moved by n bytes, 8 the commands written closed, 9 only taken into the block; the answer is
                         the object and its two blocks, then the current block
  'fdscene k e'          the scene's interface: k 0 recorded (0x0012E048), 1 played back for the eye e (0x0012EC04), 2 the bottom
                         screen's (0x0012EA48)
  'fdmenu k'             the pause menu's draw, 0x00330388 or with a 1 0x004AB5F0
                         The answer of both is the interface's, with its cameras' matrices and its two recorded lists
  'fdgone k'             made null: 0 and 1 the interface's recorded lists, 2 its capture's node, 3 that node's capture, 4 the render
                         singleton, 5 its top cameras, 6 the render task, 7 the first node listed, 8 the pause menu's holder, 9 its
                         menu, a the engine singleton, b the camera the world was drawn with
  'fdmset k v'           the pause menu: 0 up or not (+0x1F0), 1 its input's +0x28, 2 no page shown, 3 the default view given a
                         target or none, 4 the target it takes (0x00716698)
  'fdeye e x p'          the scene's camera for the eye e put to one side: the last word of its view's first row, and of its projection's
  'fdnodes n i j'         the interface's list made another of n nodes, each the i'th from its end and the last one the j'th
  'fdtask 1b8 v'         the viewport the render task draws over: the test's as it is, or none
  'fdfade i at v'        the set's i'th fader: its +0x1D4, its capture's state (50) or byte at 90, 91, 92 or 94, its state's number (214);
                         80: its capture given the interface's pictures and their mode; 0: its capture or node made null; c: its color; d: its steps' node
                         given a pause listener
  'fdleft i'             what a cover changed of the fader: its node's state and lengths, or its own state, its steps' node's pause and
                         the byte +0x66 of the object at 0x00709DF8, then what the listener was told: the flag and the one before
  'fdlay l a'            0x00532CC0 on the interface's capture for the left eye or the right one, a its strength; 'fdpic s e' a picture
                         of it made null
  'fdcolor r g b a'      the display state's slot +0x50 (0x0048ADE4), each 0 or 1; the four as it keeps them last
  'fdtex p t w*13 w*4'   0x004951F0 with picture p (0: of another class) on 'fdquad's quad, then where in it and how much
  'fdorigin'             the camera 0x0048B2A8 makes
  'fdsrt w*9'            0x00491D78 alone for a scale, a turn and a place; the answer is the matrix
"""
import struct

import arm_original
import startup_render

OPS = ('fdblock', 'fdset', 'fdput', 'fddraw', 'fdlayer', 'fdclear', 'fdfill', 'fdout', 'fdcopy',
       'fdui', 'fdnone', 'fdview', 'fdtint', 'fdopen', 'fdcovers', 'fdbegin', 'fdend', 'fdquad', 'fdkind', 'fdmesh',
       'fdfresh', 'fdconst', 'fdsrt', 'fdclean', 'fdnohome', 'fdcam', 'fdlist', 'fdtask', 'fdask', 'fddemo', 'fdeyes', 'fdtop', 'fdone',
       'fdicon', 'fdslot', 'fdends', 'fdopen34', 'fdlines', 'fdkeep', 'fdscene', 'fdmenu', 'fdgone', 'fdmset',
       'fdnodes', 'fdeye', 'fdfade', 'fdleft', 'fdlay', 'fdpic', 'fdtex', 'fdorigin', 'fdcolor')
TASK_RENDER, DEMO, RENDER = 0x00712F70, 0x0070A210, 0x0070B960
WORLD = 0x00709DF8
PAUSE, ENGINE, DEFAULT_TARGET, TARGET_GIVEN = 0x0070BD68, 0x00712468, 0x0079DBA0 + 0x118, 0x00716698
PRIM, DISPLAY, TARGET, UI, FADERS = 0x00715190, 0x00715160, 0x00715148, 0x0070B800, 0x00712450
VECTORS = 0x005A8AD0   # the static initializer of sead's colors and four-float vectors
MESHES = [0x32C + 0x7AC * i for i in range(7)] + [0x3920, 0x40CC]
FRAMEWORK, MGR, CURSOR = 0x00714FA8, 0x0079CAB8, 0x00715480
SELECT_BLOCK, SLOT, LAYER, CLEAR, FILL, COPY, CALL_TREE = \
    0x005FF418, 0x00323180, 0x00496358, 0x003CB588, 0x003CB5F0, 0x004964F8, 0x00490B60
COLOR = arm_original.HEAP + 0x1D0000
VIEW, ARG, TASK, STUBS, PICTURES = COLOR + 0x100, COLOR + 0x140, COLOR + 0x200, COLOR + 0x600, COLOR + 0x700
LISTENER = PICTURES + 0x90
NODES = COLOR + 0xD00   # past 'fdeyes', up to 0x60 of them
PICTURE = ((0x40, 0x20, 0x18001000, 3, 0), (0x100, 0x80, 0x18012340, 0xC, 4))   # width, height, address, format, last level
TREES = (0x110, 0x394, 0x250)
PUT = {'mask': (0x168, '<I'), 'nobottom': (0x189, '<B'), 'frame': (0x124, '<I'), 'color': (0x74, '<I'),
       'places': (0x60, '<I'), 'tree': (0x20, '<I')}
BYTES = (4, 5, 0x28, 0x38)   # the setup's fields of one byte


class FrameDrawOps:
    def __init__(self, orig):
        self.o = orig

    def setups(self):
        u = self.o.u32
        fw = u(FRAMEWORK)
        return [fw + 0xD4, u(fw + 0x11C) + 0x1C, u(fw + 0x120) + 0x1C]

    def answer(self):
        o, u = self.o, self.o.u32
        block = u(MGR + 0x9C)
        if not block:
            return '-'
        base, count = u(block + 4), u(block + 0x20)
        return '%x,%x,%x:%s:%s;%s' % (
            count, u(block + 0xC), u(block + 0x14), o.o.read(base, u(CURSOR) - base).hex(),
            o.o.read(u(block + 0x18), 28 * count).hex(), ';'.join(o.screens(s) for s in self.setups()[1:]))

    def drawn(self):
        o, u = self.o, self.o.u32
        r, d = u(PRIM), u(DISPLAY)
        p = u(r + 0x20) if r else 0
        out = self.answer()
        if p:
            at, last = u(CURSOR), u(p + 0x4878)
            over = u(p + 0x487C) - at
            out += ';%s;%x,%s,%s,%x,%x,%s,%s' % (
                o.o.read(at, over).hex() if 0 < over < 0x4000 else '-', o.u8(p + 0x324),
                {0: '0', PICTURES: '1', PICTURES + 0x40: '2'}.get(u(p + 0x328), 'x'),
                '%x' % MESHES.index(last - p) if last else '-', u(p + 0x487C), u(p + 0x4880),
                o.o.read(p + 0x4884, 0x70).hex(), o.o.read(r + 0x24, 0x30).hex())
            out += ',' + o.o.read(p + 0x154, 0xD).hex() + o.o.read(p + 0x164, 0xA).hex()
        return out + ';' + '%x,%x,%x,' % (o.u8(d + 0x54), o.u8(d + 0xA8), o.u8(d + 0xA9)) + o.o.read(d + 0xD4, 0x10).hex() + \
            o.o.read(d + 0xE8, 0x18).hex()

    def keep(self, i, k, n=0):
        """One step of a list recorded once; its object and blocks after it."""
        o, u = self.o, self.o.u32
        g = u(u(RENDER) + 0x40 + 4 * i)
        at = u(g + 0x10)
        if k in (0, 1, 4, 6):
            o.call({0: 0x002FE9A8, 1: 0x002FE9CC, 4: 0x002FE86C, 6: 0x002FE918}[k], [g])
        elif k == 5:
            o.call(0x002FEA3C, [g, n])
        elif k == 2:
            o.o.write(at, b''.join(struct.pack('<2I', 0x100 * n + j, 0x000F0000 | j) for j in range(n)))
            o.put(g + 0x10, at + 8 * n)
        elif k == 3:   # as what draws in pieces does
            o.o.write(at, struct.pack('<6I', n, 0x804F0238, 0, 0, 0, 1))
            if u(g + 0x1C):
                o.put(u(g + 0x1C), (at + 0x18 - u(g + 0x18)) >> 3)
            o.put(g + 0x1C, at + 8), o.put(g + 0x10, at + 0x18), o.put(g + 0x18, at + 0x18)
            if not u(g + 0x20):
                o.put(g + 0x20, at + 0x18 - u(g + 0x14))
        elif k == 7:
            o.put(g + 0x10, at + n)
        else:
            o.call(0x00601378, [at - u(g + 0x14)])
            if k == 8:
                o.call(0x005FFF7C if n else 0x005FFDC0, [n])
        return self.kept(i)

    def kept(self, i):
        """The i'th recorded list's object, its two blocks and the current one."""
        o, u = self.o, self.o.u32
        g = u(u(RENDER) + 0x40 + 4 * i)
        out = o.o.read(g + 0x10, 0x38).hex()
        for j in range(2):
            b = u(MGR + 0x1C + 4 * (u(g + 0x28 + 4 * j) & 31))
            while b and u(b) != u(g + 0x28 + 4 * j):
                b = u(b + 0x40)
            out += ';%x,%x,%x,%s' % (u(b + 0x20), u(b + 0xC), u(b + 0x14), o.o.read(u(b + 4), 0x400).hex() + o.o.read(u(b + 0x18), 28 * 3).hex())
        return out + ';' + self.answer()

    def recorded_list(self, g):
        o, u = self.o, self.o.u32
        if not g:
            return '-'
        out = o.o.read(g + 0x10, 0x38).hex()
        for j in range(2):
            b = u(MGR + 0x1C + 4 * (u(g + 0x28 + 4 * j) & 31))
            while u(b) != u(g + 0x28 + 4 * j):
                b = u(b + 0x40)
            end, start = u(g + 0x30 + 4 * j), u(g + 0x38 + 4 * j)
            out += ';%x,%x,%x,%s,%s' % (u(b + 0x20), u(b + 0xC), u(b + 0x14), o.o.read(start, end - start).hex() if end else '',
                                        o.o.read(u(b + 0x18), 28 * u(b + 0x20)).hex())
        return out

    def scene_ui(self, kind, v):
        """The scene's interface and the pause menu; None for an op that is none of these."""
        o, u = self.o, self.o.u32
        ui, menu = u(UI), u(u(PAUSE) + 0x10) if u(PAUSE) else 0
        if kind == 'fdgone':
            places = {0: lambda: ui + 0x1824, 1: lambda: ui + 0x1828, 2: lambda: ui + 0x1434, 3: lambda: u(ui + 0x1434) + 0x74,
                      4: lambda: RENDER, 5: lambda: u(RENDER) + 0x28D0, 6: lambda: TASK_RENDER, 7: lambda: u(ui + 0xE18), 8: lambda: PAUSE,
                      9: lambda: u(PAUSE) + 0x10, 0xA: lambda: ENGINE, 0xB: lambda: u(RENDER) + 0x29F8}
            o.put(places[v[0]](), 0)
            return '-'
        if kind == 'fdmset':
            if v[0] < 2:
                o.o.write(menu + (0x1F0, 0x38)[v[0]], bytes([v[1]]))
            elif v[0] == 2:
                o.put(menu + 0x34, 0)
            else:
                o.put(DEFAULT_TARGET if v[0] == 3 else TARGET_GIVEN, COLOR if v[1] else 0)
            return '-'
        if kind == 'fdeye':
            eyes = u(u(RENDER) + 0x28D0)
            projection = eyes + 0x528 + 0xD4 * v[0]
            o.put(eyes + 0x6D0 + 0x64 * v[0] + 0x10, v[1]), o.put(projection + 0xA0, v[2])
            o.o.write(projection + 4, b'\1')
            return '-'
        if kind == 'fdnodes':
            node, last = (u(u(ui + 0xE18) + 4 * (u(ui + 0xE10) - 1 - i)) for i in v[1:])
            o.o.write(NODES, struct.pack('<I', node) * (v[0] - 1) + struct.pack('<I', last))
            o.put(ui + 0xE10, v[0]), o.put(ui + 0xE18, NODES)
            return '-'
        if kind not in ('fdscene', 'fdmenu'):
            return None
        o.call(VECTORS, [])
        o.gfx.direct = True
        if kind == 'fdscene':
            o.call((0x0012E048, 0x0012EC04, 0x0012EA48)[v[0]], [ui] + v[1:], budget=startup_render.PREPARE_BUDGET)
        else:
            o.call((0x00330388, 0x004AB5F0)[v[0]], [u(PAUSE)])
        o.gfx.direct = False
        return self.ui_drawn() + ';%x;%s;%s;%s' % (u(DEFAULT_TARGET) != 0, o.o.read(ui + 0x169C, 0x80).hex(),
                                                  self.recorded_list(u(ui + 0x1824)), self.recorded_list(u(ui + 0x1828)))

    def ui_drawn(self):
        o, ui = self.o, self.o.u32(UI)
        out = self.drawn()
        if ui:
            out += ';%x,%s' % (o.u32(ui + 0x184C), o.o.read(ui + 0x155C, 0x60 + 0xE0).hex() + o.o.read(ui + 0x171C, 0x80).hex())
            out += o.render.drawer_state(ui)
        return out

    def top(self, kind, v):
        """The top screen's draw and the interface's part of it; None for an op that is none of these."""
        o, u = self.o, self.o.u32
        ui, task = u(UI), u(TASK_RENDER)
        call = lambda at, args: o.call(at, args, budget=startup_render.PREPARE_BUDGET)
        waiting = lambda i: task + 0x1D4 + 0x14 * i
        if kind == 'fdclean':
            o.o.write(ui + 0x20 + 0x88, bytes(0x570))
            o.o.write(ui + 0x20 + 0x62C, bytes(8))
        elif kind == 'fdnohome':
            o.put(ui + 0x1844, 0)
        elif kind == 'fdcam':
            o.o.write(ui + 0x1438, bytes([v[0]]))
        elif kind == 'fdlist':
            o.put(ui + 0x182C + 8 * (v[1] if len(v) > 1 else 1) + 4, v[0])
        elif kind == 'fdtask':
            if v[0] in (0x210, 0x211):
                o.o.write(task + v[0], bytes([v[1]]))
            else:
                o.put(task + v[0], (u(FADERS) if v[1] else 0) if v[0] == 0x1BC else v[1])
        elif kind == 'fdask' and v[1] == 0x11:
            o.o.write(waiting(v[0]), o.o.read(waiting(v[2]), 0x14))
        elif kind == 'fdask' and v[1] == 0x12:
            o.put(task + 0x1D0, v[2])
        elif kind == 'fdask':
            o.o.write(waiting(v[0]) + v[1], struct.pack('<B' if 0xC <= v[1] < 0x10 else '<I' if v[1] == 0x10 else '<H', v[2]))
        elif kind == 'fddemo':
            o.put(DEMO, COLOR + 0x800 - 0x2414)
            o.o.write(COLOR + 0x800, struct.pack('<5I', *v))
        elif kind == 'fdeyes':
            p, view, projection, given = (COLOR + 0x900 + 0x100 * i for i in range(4))
            call(0x003E2E74, [p])
            o.put(p + 0x48, v[3])
            o.o.write(given, struct.pack('<28I', *v[4:]))
            o.o.write(view, bytes(0x60)), o.o.write(projection, bytes(0x80))
            o.call(0x003E23F4, [p, projection, view, projection + 0x40, view + 0x30, given, given + 0x40, v[2]], v[:2])
            return '%s,%s,%s,%s' % (struct.pack('<I', o.uc.reg_read(o.A.UC_ARM_REG_S0)).hex(), o.o.read(p, 0x60).hex(), o.o.read(view, 0x60).hex(),
                                    o.o.read(projection, 0x80).hex())
        elif kind in ('fdtop', 'fdone', 'fdicon', 'fdslot'):
            o.call(VECTORS, [])
            o.gfx.direct = True
            if kind == 'fdtop':
                call(0x0012D9A8 if v else 0x0012DCF4, [ui])
            elif kind == 'fdone':
                call(0x0012E484 if len(v) > 1 else 0x0012DB6C, [ui, 0 if v[0] == 0xFF else u(u(ui + 0xE18) + 4 * v[0])])
            elif kind == 'fdicon':
                call(0x0012E00C if v else 0x0012E6EC, [ui])
            else:
                call((0x0014C108, 0x0014C804, 0x0014B788)[v[0] if v else 0], [task])
            o.gfx.direct = False
            out = self.ui_drawn()
            if kind == 'fdslot':
                out += ';%x,%x,%x' % (u(task + 0x1CC), u(task + 0x1D0), u(task + 0x1B8) != 0)
                for i in range(3):
                    a, b, size, bits, taken = struct.unpack('<5I', o.o.read(waiting(i), 0x14))
                    out += ',%x.%x.%x.%x.%x%x%x%x' % (a, b, size & 0xFFFF, size >> 16, bits & 0xFF, bits >> 8 & 0xFF, bits >> 16 & 0xFF,
                                                     o.u8(taken) + 1 if taken else 0)
            return out
        elif kind == 'fdends':
            o.call(0x00601468 if v[0] else 0x005FFDC0, [])
            return self.answer()
        elif kind == 'fdopen34':
            block, at = u(MGR + 0x9C), u(CURSOR)
            o.put(block + 0x34, at), o.put(block + 0x30, v[0])
            o.o.write(block + 0x3D, bytes([v[1]]))
            o.o.write(at, bytes(16))
            o.put(CURSOR, at + 16)
        elif kind == 'fdkeep':
            return self.keep(*v)
        elif kind == 'fdlines':
            o.call(0x005FF064, v)
            return self.answer()
        else:
            return self.scene_ui(kind, v)
        return '-'

    def pictures(self):
        o = self.o
        stubs = b''.join(struct.pack('<2I', 0xE5900004 + 4 * i, 0xE12FFF1E) for i in range(5))   # ldr r0, [r0, ..]; bx lr
        ours = STUBS + 0x40 + 8 * 5   # mov r0, #1; bx lr: of this GPU's class
        o.o.write(STUBS, struct.pack('<4I', ours, 0, 0, 0) + struct.pack('<5I', *(STUBS + 0x40 + 8 * i for i in range(5))))
        o.o.write(STUBS + 0x40, stubs + struct.pack('<4I', 0xE3A00001, 0xE12FFF1E, 0xE3A00000, 0xE12FFF1E))   # then 0: of another
        for i, p in enumerate(PICTURE):
            o.o.write(PICTURES + 0x40 * i, struct.pack('<6I', STUBS, *p))

    def covers(self, kind, v):
        """The faders' covers and the captured picture; None for an op that is none of these."""
        o, u = self.o, self.o.u32
        if kind == 'fdtask' and v[0] == 0x1B8:
            o.put(u(TASK_RENDER) + 0x1B8, VIEW if v[1] else 0)
            return '-'
        if kind == 'fdorigin':
            o.call(0x0048B2A8, [ARG])
            return o.o.read(ARG + 4, 0x54).hex()
        capture = lambda: u(u(u(UI) + 0x1434) + 0x74)
        if kind == 'fdpic':
            o.put(capture() + 0x70 + 8 * v[0] + 4 * v[1], 0)
            return '-'
        if kind in ('fdlay', 'fdtex', 'fdcolor'):
            o.call(VECTORS, [])
            o.gfx.direct = True
            if kind == 'fdcolor':
                o.call(0x0048ADE4, [u(DISPLAY)] + v)
            elif kind == 'fdlay':
                o.call(0x00532CC0, [capture(), v[0]], v[1:])
            else:
                self.pictures()
                o.put(PICTURES - 0x20, PICTURES - 0x18), o.put(PICTURES - 0x18, STUBS + 0x40 + 8 * 6)
                o.o.write(ARG, struct.pack('<14I', *v[2:15], v[1]) + bytes(8) + struct.pack('<4I', *v[15:]))
                o.call(0x004951F0, [u(PRIM), PICTURES + 0x40 * (v[0] - 1) if v[0] else PICTURES - 0x20, ARG, ARG + 0x40])
            o.gfx.direct = False
            return self.drawn() + (';%x' % o.u8(u(DISPLAY) + 0x54 + 0x50) if kind == 'fdcolor' else '')
        if kind not in ('fdfade', 'fdleft'):
            return None
        task = u(u(FADERS) + 0x10 + 4 * v[0])
        part = u(task + 0x1EC)
        if kind == 'fdleft':
            if v[0] == 4:
                world = u(WORLD)
                told = u(task + 0x134 + 0x48)
                return '%x,%x,%x,%s,%x,%x' % (o.u8(task + 0x214), u(task + 0x210), u(task + 0x134 + 0x44), '%x' % o.u8(world + 0x66) if world else '-',
                                              *((u(told + 4), u(told + 8)) if told else (0xFF, 0xFF)))
            if v[0] not in (2, 3) or not part:
                return '-'
            return '%x,%x' % (o.u8(part + 0xD), o.u8(part + 0xE)) + (',' + o.o.read(part + 0x84, 12).hex() if v[0] == 2 else '')
        at, w = v[1], v[2:]
        if at == 0:
            o.put(task + 0x1EC, 0)
        elif at == 0xC:
            o.o.write(task + 0x1EC, struct.pack('<4I', *w))
        elif at == 0xD:   # str r2, [r0, #4]; ldr r3, [r1, #0x44]; str r3, [r0, #8]; bx lr
            o.o.write(LISTENER, struct.pack('<9I', LISTENER + 12, 0xFF, 0xFF, LISTENER + 0x14, 0, 0xE5802004, 0xE5913044, 0xE5803008, 0xE12FFF1E))
            o.put(task + 0x134 + 0x48, LISTENER)
        elif at == 0x1D4:
            o.put(task + at, w[0])
        elif at == 0x214:
            o.o.write(task + at, bytes(w))
        elif at == 0x80:
            o.o.write(part + 0x70, o.o.read(capture() + 0x70, 0x11))
        else:
            o.o.write(part + at, bytes(w))
        return '-'

    def opening(self, kind, v):
        o, u = self.o, self.o.u32
        r = u(PRIM)
        got = self.covers(kind, v)
        if got is None:
            got = self.top(kind, v)
        if got is not None:
            return got, [], False
        if kind == 'fdsrt':
            o.o.write(ARG, struct.pack('<9I', *v))
            o.call(0x00491D78, [ARG + 0x40, ARG, ARG + 12, ARG + 24])
            return o.o.read(ARG + 0x40, 0x30).hex(), [], False
        if kind == 'fdui':
            o.put(UI, 0)
        elif kind == 'fdnone':
            faders = u(FADERS)
            if v[0] == 6:
                o.put(faders + 0x54, 1)
                return '-', [], False
            o.put((PRIM, r + 0x20, DISPLAY, TARGET, FADERS, faders + 0x10 + 4 * 14)[v[0]], 0)
        elif kind == 'fdfresh':
            o.o.write(u(CURSOR), b'\xCD' * (u(CURSOR + 4) - u(CURSOR)))
        elif kind == 'fdconst':
            m = u(r + 0x20) + MESHES[v[0]]
            o.put(m, 0)
            o.o.write(m + 0x6A0 + 0x14 * v[1], b'\x01')
        elif kind == 'fdview':
            o.o.write(VIEW, struct.pack('<6I', 0, *v[:5]))
        elif kind == 'fdtint':
            o.o.write(u(u(FADERS) + 0x4C) - 0x10, struct.pack('<4I', *v))
        else:
            o.call(VECTORS, [])
            o.gfx.direct = True
            if kind == 'fdopen':
                o.o.write(ARG, struct.pack('<2I', v[0], VIEW if v[1] else 0))
                o.call(0x0014A40C, [u(FADERS), ARG])
            elif kind == 'fdcovers':
                o.put(TASK + 0x1B8, VIEW if v[1] else 0)
                o.call(0x0014B3D8, [TASK, v[0]])
            elif kind == 'fdbegin':
                o.call(0x00495090, [r])
            elif kind == 'fdend':
                o.call(0x00495080, [r])
            elif kind == 'fdquad':
                o.o.write(ARG, struct.pack('<14I', *v[1:14], v[0]))
                o.call(0x00495130, [r, ARG])
            elif kind == 'fdkind':
                self.pictures()
                o.call(0x004979CC, [u(r + 0x20), v[0], PICTURES + 0x40 * (v[1] - 1) if v[1] else 0])
            else:
                m = u(r + 0x20) + MESHES[v[0]]
                o.call(0x004968B4, [u(r + 0x20), m, m + 0x794])
            o.gfx.direct = False
            return self.drawn(), [], False
        return '-', [], False

    def op(self, kind, rest):
        from unicorn import UC_HOOK_CODE
        o, u = self.o, self.o.u32
        words = rest.split()
        fw = u(FRAMEWORK)
        if kind == 'fdput':
            at, form = PUT[words[0]]
            for i, w in enumerate(words[1:]):
                o.o.write(fw + at + 4 * i, struct.pack(form, int(w, 16)))
            return '-', [], False
        v = [int(w, 16) for w in words]
        if kind in OPS[9:]:
            return self.opening(kind, v)
        if kind == 'fdblock':
            o.call(SELECT_BLOCK, [u(fw + 0x128 + 4 * v[0]) if v[0] < 2 else 0])
            return '-', [], False
        if kind == 'fdset':
            o.o.write(self.setups()[v[0]] + v[1], struct.pack('<B' if v[1] in BYTES else '<I', v[2]))
            return '-', [], False
        if kind == 'fddraw':
            trees = u(fw + 0x20)

            def draw(uc, pc, size, user):
                tree = o.reg(0) - trees
                if not trees or tree not in TREES or u(trees + tree + 0x44) & 1:
                    return
                at = u(CURSOR)
                o.o.write(at, b''.join(struct.pack('<2I', tree + i, 0x000F0000 | i) for i in range(v[0])))
                o.put(CURSOR, at + 8 * v[0])
                o.calls.append('D%x' % tree)
            hook = o.uc.hook_add(UC_HOOK_CODE, draw, None, CALL_TREE, CALL_TREE)
            o.uc.ctl_flush_tb()
            try:
                o.call(SLOT, [fw])
            finally:
                o.uc.hook_del(hook)
                o.uc.ctl_flush_tb()
        elif kind == 'fdlayer':
            o.call(LAYER, [fw, v[0]])
        elif kind == 'fdclear':
            o.o.write(COLOR, struct.pack('<4I', *v[3:7]))
            o.call(CLEAR, [u(fw + 0x11C), v[0], COLOR, v[1]], [v[2]])
        elif kind == 'fdout':
            o.call((0x0049AAC8, 0x0049AE58, 0x0049AA90)[v[0]], [fw])
        elif kind == 'fdfill':
            o.call(FILL, [self.setups()[1], v[0], v[1]])
        else:
            o.call(COPY, [u(fw + 0x130), fw + 0xD4] + v)
        return self.answer(), [], False
