"""The first scene's ops (docs/render-task.md, "The first scene"), run after startup_render.py's 'rtask' and 'rscene';
tests/objects/first_ops.h has ours.

  'rzinit'           the original's static initializer of the StreetPass texts (0x005FCDF8), which the 3DS runs before main
  'rzframe'          the task manager's part of a frame, beforeCalc (0x0049D1E8) then afterCalc (0x0049D8E0); a first scene's task
                     it makes is the scene from then on, and its address ends the answer
  'rzq op...'        another op, its blocks not compared: the game threads' after the whole start, which made them with
                     no watch on (answered in startup_run.py and startup_cli.cpp)
  'rzput w v'        one word set: e20 to e23 the engine's bytes, e14 its root task (v - 1 of 'rroot'; 0 none), e18 its task
                     manager, e28 its current scene (the one 'rscene' made), s16 and s17 those of the singleton at
                     0x00712588, r10c the first root task's +0x10C, tbc, t30, t60 and t61 the scene's, save the save data
                     made (0x004C3914), 9c0 its status, input the game's input made (0x0019AB64), hold the fourth wrapper's held buttons, i670 the input's +0x670, o60 and
                     o61 the object at 0x00709DF8, made up, with that byte set, and room its room's kind; cec a b: the SDK's two flags
  'rzattach p'       its slot +0x3C, the root task made its parent first when p is 1: its node and the trees'
  'rzslot s'         the scene's slot at vtable offset s, the task's heap current
  'rzexec i'         its machine's per-frame handler of state i; 'rzto i': its machine to state i (0x0066777C)
  'rzto a b [how]'   made up: from state a to state b, b with no enter handler (n) or one of the test's (e), a with an
                     exit handler of the test's (x), a logger set (l); 'rzcap a b [how]': the same on the screen
                     capture's machine (0x0065EDC8, after 'rgui'), its count and states then. Each of the test's
                     handlers notes whether it was called on the machine's owner, the exit handler the state given
  'rzstate'          nothing called
  'rznext'           0x0014ABEC
  'rzask k x f'      0x0014AA1C for the class of kind k and x, with fader f. x: of kind 2 one of SCENES, of kind 3 a text (each
                     a copy of its own), else a number
  'rzfrom f t'       0x0049D884 with the set's fader f - 1 (0 none) and the scene (0 none)
  'rzsame k x k y'   0x004A1688 for two classes; 'rzone k x': one against itself
  'rzkind k x [i]'   the class (+0x64, +0x68) of the scene, or of task i of 'fk', changed; 'rzfind k x': 0x0049E254
  'rzself i'         0x0049E254 by the class task i of 'fk' holds itself
  'rzeff [e p s w]'  what 0x003F7D70 and 0x0014CEA4 clear: with counts given (emitters, particles, sets, slots), those set and
                     all of it filled first
  'rzown'            0x0049F734 on the scene
  'rzroot w n'       the resource root: o 0x001E0C5C, c 0x001E0F00, x 0x001E0EF8, s 0x001E1750, p 0x001339A4 and q 0x00133C7C
                     on its VRAM slots; a n: slot n given resources, a sub heap and an archive heap to forget; v b n: n bytes
                     taken from bank b's current region
  'rzstreet'         0x0029FAB4 with no heap given: the blocks made and its two words
  'rzwin'            the messages' window as the scene makes it (0x002DF790 with no heap given, then 0x004B9930): every block
                     made and the two words; 'rzwin k': a window of kind k by its constructor (0x00488234)
  'rzplace w'        0x00487AFC on that window: where its text's pane hangs then
  'rzwex m k i'      a handler of one of that window's machines (w its own, B its base's, b its first button's): k 0 to 2 the
                     enter, frame and exit handler of state i, from its table; 'rzwto m a b': machine w, B or b, in state a,
                     changed to b (0x0066C748, 0x0066C19C)
  'rzwslot n s'      the slot at vtable offset s of the window (w), its icon (i) or its first button (b)
  'rzwstep i n f [a b x y]'   that button's step while it shows (its slot +0x28): its machine in state i for n frames, the state's
                     handler its own (f 5), none (0) or a virtual member, its slot +0x2C (2) or +0x34 (3); given a logger, its two
                     logs there or not (a, b) and told or not (x, y): the machine then, and each log's two lines' frames
  'rzwhold i'        0x002313DC for animation i of the window's layout (- for no layout), each of its animations at frame 1
                     and more before: its animations' frames
  'rzwchild l p h [n]'   one more icon made and put under the window (0x004B948C), its input's level l first (- for no input), of
                     the part p, from the window's layout (h w), its first button's (b), which has no parts, or
                     with h B under the last 'rzwbase', from its layout; its layout's own name n
                     characters long in the file while it is made; its holder's copy of the name first
  'rzwbase [name]'   the window without its buttons by its own constructor (0x00441330), with no icon: every block made;
                     '# n' for a name of n L's. At a stop, its copy of the name too
  'rzwinput n'       0x002C00D4 on a new input object: with no layout (n 0), a layout with no root (1), the first button's twice
                     (2), and the window's own with its root's children not counted (3): the pane found and the flags
  'rzwpart [n]'      the arrow's holder attached again (0x00168100) with every bit of its flags set, its layout's name n L's when
                     given: its copy of the name, its flags; and the
                     window's pane taken from its parent (0x003FF904), its parent and the old one's count, and put back
  'rzwtext b i'      0x0017A520 with b bytes, i 1 for an inner one: every block made
  'rzwdraw w c l'    the window's slot +0x10 as 'rldraw' draws a layout, its flags (+0x18) w, its children's c, its
                     layout's +0x10 l and, with a fourth word, no layout in its holder (1) or no holder (2)
  'rztext w u...'    a default Shadow Link's name (w 0, 0x003706B0) or comment (1, 0x00370608) set to units u (n in the high half:
                     n of them)
  'rzbox d'          the SDK's message box made (0x003D0ECC), deferred when d is 1
  'rzbye'            the scene is about to go: nothing looks at it from here on
  'rzleft'           what a scene leaves: the StreetPass object's and the messages' words, the open menus and the interface's nodes, the
                     resource root, the trees, and every heap
  'rzdrop l n p'     the window taken out of the open menus (l 0, 0x00166620) or of the interface's list (1, 0x0012ED38), the list made
                     up for it: n entries, the window at place p (- not in it); then the list as it was
  'rzother m'        the StreetPass object (0) or the messages (1) with another disposer than the one the game knows of
  'rzwgone n'        the window's disposer called as its heap does (0x0058EDA0), with the object of the open menus (1) or the
                     interface (2) gone, or both there (0): what is left; at a stop only its name
  'rzcross w'        the StreetPass object's own thread: start, quit, wait, gone (its destructor 0x00297A7C), or its
                     state said to be n (as n): its state then, and the messages in its queue
  'rzboxgone o a f g'   a message box destroyed (0x003D0FA4): open (o), asked for (a), the SDK's two flags (f, g): how often it was
                     closed (0x003CFDB4, answered), then its words
  'rzrel i n'        0x0019AA9C, the third wrapper's held buttons 0xFFF before it

The scene's ops answer with state(); a stop leaves its name and the state it was reached with.
"""
import contextlib
import struct

import arm_original
import block_compare
import startup_fade
import startup_scene

OPS = ('rzinit', 'rzframe', 'rzput', 'rzslot', 'rzexec', 'rzto', 'rzstate', 'rznext', 'rzask', 'rzfrom', 'rzsame', 'rzone', 'rzkind', 'rzself', 'rzeff', 'rzfind',
       'rzcap', 'rzown', 'rzroot', 'rzstreet', 'rztext', 'rzbox', 'rzrel', 'rzwin', 'rzplace', 'rzwex', 'rzwto', 'rzwslot', 'rzwstep', 'rzwhold',
       'rzwchild', 'rzwtext', 'rzwdraw', 'rzwbase', 'rzwinput', 'rzwpart', 'rzattach', 'rzbye', 'rzleft', 'rzdrop', 'rzcross', 'rzboxgone', 'rzother', 'rzwgone')
SCENES = (0x00688340, 0x00688308, 0x00688378, 0x00688254, 0x00688458, 0x0068821C)
AT = arm_original.HEAP + 0x6F800   # the made-up object (0x80 bytes), an argument (0x80), two classes, a box, texts
OBJECT, ARG, CLASS_A, CLASS_B, LINK, TEXT = AT, AT + 0x80, AT + 0x100, AT + 0x110, AT + 0x120, AT + 0x180
BOX = arm_original.HEAP + 0x6E800
ENGINE, SMALL, SAVE, INPUT, FRAMEWORK = 0x00712468, 0x00712588, 0x00711DE8, 0x007124F0, 0x00714FA8
PUSH_BACK_CHILD = 0x0049FBC4
OBJECT_PTR, FADERS, ROOT, ALLOCATOR, STREET = 0x00709DF8, 0x00712450, 0x00712538, 0x0070BB50, 0x00709EC0
AFTER, SCENE_VTABLE, APPLETS = 0x0049D8E0, 0x006E5B40, 0x00102A2C
MAKE_INPUT, TEXTS_INIT = 0x0019AB64, 0x005FCDF8
MAKE_SAVE, CHANGE, NEXT, ASK, FROM = 0x004C3914, 0x0066777C, 0x0014ABEC, 0x0014AA1C, 0x0049D884
SAME, FIND, OWN = 0x004A1688, 0x0049E254, 0x0049F734
MAKE_STREET, SET_NAME, SET_COMMENT, MAKE_BOX, RELEASE = 0x0029FAB4, 0x003706B0, 0x00370608, 0x003D0ECC, 0x0019AA9C
ROOT_OPS = {'o': 0x001E0C5C, 'c': 0x001E0F00, 'x': 0x001E0EF8, 's': 0x001E1750, 'p': 0x001339A4, 'q': 0x00133C7C}
CURRENT, EFFECTS, RENDER = 0x0010983C, 0x0070A518, 0x00712F70
CEC_FLAGS, CEC_OWN = (0x00714928, 0x0071589C), 0x00714933
MESSAGE, MAKE_MESSAGE, MAKE_MESSAGE_WINDOW, MAKE_WINDOW = 0x00714248, 0x002DF790, 0x004B9930, 0x00488234
CHANGE_BUTTON, CHANGE_BASE, HOLD, MAKE_ICON = 0x0066C19C, 0x0066C748, 0x002313DC, 0x00254EFC
CHANGE_WINDOW = 0x0066F3FC
ATTACH, REMOVE_CHILD, APPEND_CHILD = 0x00168100, 0x003FF904, 0x003FF898
STACK, UI, LEAVE_STACK, LEAVE_UI = 0x0070B850, 0x0070B800, 0x00166620, 0x0012ED38
BOX_GONE, BOX_CLOSE, BOX_OPEN, BOX_LOCKS_INIT = 0x003D0FA4, 0x003CFDB4, 0x00714930, 0x005CB510
OTHERS = arm_original.HEAP + 0x6F700   # 0x40 addresses for a list's other entries: nothing reads them
MAKE_BASE, MAKE_INPUT_OBJECT, SET_UP_INPUT = 0x00441330, 0x002C0294, 0x002C00D4
MAKE_TEXT, ADD_CHILD, ANIM_FRAME = 0x0017A520, 0x004B948C, 0x10   # the frame in an animation's transform
PLACE_TEXT, FIND_PANE, NEW, SAFE_STRING, TEXT_BOX = 0x00487AFC, 0x005229AC, 0x0010BAB4, 0x006F5988, 0x00405AE0
BUDGET = 200_000_000
LONG_TEXT = arm_original.HEAP + 0x10000   # up to 0x40002 bytes, put back after
LONG_UNITS = arm_original.HEAP + 0x200000   # 'rztext': units past the cap, up to 0x80004 bytes
LONG_CLASS = arm_original.HEAP + 0x128010   # two classes' long texts, 0x48000 bytes apart
# The made-up handlers: each stores r0 and r1 where its last word says (ldr ip, [pc, #4]; stm ip, {r0, r1}; bx lr).
ENTERED, EXITED, NOTES = arm_original.HEAP + 0x6F600, arm_original.HEAP + 0x6F610, arm_original.HEAP + 0x6F620
STAND_IN = (0xE59FC004, 0xE88C0003, 0xE12FFF1E)
CAPTURE_CHANGE, GAME_UI = 0x0065EDC8, 0x0070B800


def change_made_up(o, stopping, call, machine, words):
    """The machine at `machine` taken from state words[0] to words[1] by `call` (given words[1]), made up by words[2]: b
    with no enter handler (n) or one of the test's (e), a with an exit handler of the test's (x), a logger set (l). What
    the test's handlers noted."""
    u = o.u32
    a, b = int(words[0], 16), int(words[1], 16)
    how = words[2] if len(words) > 2 else ''
    enter, leave = u(machine + 0x18) + 8 * b, u(machine + 0x20) + 8 * a
    had_enter, had_exit = o.o.read(enter, 8), o.o.read(leave, 8)
    for at, note in ((ENTERED, NOTES), (EXITED, NOTES + 8)):
        o.o.write(at, struct.pack('<4I', *STAND_IN, note))
    o.o.write(NOTES, bytes(0x10))
    o.o.write(machine + 4, bytes([a]))
    o.o.write(CLASS_A, bytes(0x40))
    o.put(machine + 0x10, CLASS_A if 'l' in how else 0)
    if 'n' in how:
        o.o.write(enter, bytes(8))
    if 'e' in how:
        o.o.write(enter, struct.pack('<2I', ENTERED, 0))
    if 'x' in how:
        o.o.write(leave, struct.pack('<2I', EXITED, 0))
    stopping(lambda: call(b))
    if 'n' in how or 'e' in how:
        o.o.write(enter, had_enter)
    if 'x' in how:
        o.o.write(leave, had_exit)
    owner, notes = u(machine + 0x14), ''
    entered, exited, given = u(NOTES), u(NOTES + 8), u(NOTES + 12)
    if exited:   # before the enter handler
        notes += ';x%d,%d' % (exited == owner, given)
    if entered:
        notes += ';e%d' % (entered == owner)
    return notes


class FirstOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.window = self.base = 0   # the last 'rzwin' and 'rzwbase'

    def install(self):
        """0x00102A2C (the console told whether the program can be suspended) answered at once: ours has no applets
        (FIX (A), main_singletons.h), and the SDK's own waits for an answer no one gives here."""
        from unicorn import UC_HOOK_CODE
        return self.o.uc.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: self.o.ret(0), None, APPLETS, APPLETS)

    def b(self, a):
        return self.o.o.read(a, 1)[0]

    def h(self, a):
        return struct.unpack('<H', self.o.o.read(a, 2))[0]

    def state(self):
        o, u, b = self.o, self.o.u32, self.b
        fw, e, s, save, faders = u(FRAMEWORK), u(ENGINE), u(SMALL), u(SAVE), u(FADERS)
        out = ''
        if e:
            out += ','.join('%x' % v for v in (b(e + 0x20), b(e + 0x21), b(e + 0x22), b(e + 0x23), u(e + 0x28),
                                               b(fw + 0x70), b(fw + 0x18B)))
        if s:
            out += ';%x,%x' % (b(s + 0x16), b(s + 0x17))
        if save:
            out += ';%x,%x,%x' % (u(save + 0x10) != 0, b(save + 0x9B8), u(save + 0x9C0))
        t = getattr(self.r, 'scene', 0)
        if t:
            out += ';' + ','.join('%x' % v for v in (u(t + 0xC0), b(t + 0xC4), b(t + 0xC5), self.h(t + 0xBC), self.h(t + 0xBE),
                                                     u(t + 0x30), b(t + 0x60)))
        for r in self.r.root_tasks:
            out += ';%x' % b(r + 0x10C)
        for i in range(15 if faders else 0):
            f = u(faders + 0x10 + 4 * i)
            out += ';' + ','.join('%x' % v for v in (b(f + 0x1E9), b(f + 0x1E8), b(f + 0x6C), u(f + 0x1D4), u(f + 0x1E4),
                                                     u(f + 0x70)))
            if b(f + 0x1E9):
                a = f + 0x74
                factory = u(a + 4)
                out += ',' + ','.join('%x' % v for v in (
                    b(a), factory if factory in SCENES or not factory else 1, u(a + 0x64), u(a + 0x68),
                    bool(e) and u(a + 0x70) == e + 0x10B0))
        return out

    def _class(self, at, kind, what):
        o = self.o
        if kind == 3:
            text = at + 0x300   # a copy of its own for each of the two
            if len(what) >= 0x100:   # too long for the room there
                text = LONG_CLASS + (0 if at == CLASS_A else 0x48000)
            o.o.write(text, what.encode() + b'\0')
            value = text
        else:
            value = SCENES[int(what, 16)] if kind == 2 else int(what, 16)
        o.put(at, kind)
        o.put(at + 4, value)
        return at

    def _region(self, r):
        u = self.o.u32
        return '-' if not r else ':'.join('%x' % v for v in (r, u(r), u(r + 4), u(r + 8), u(r + 0xC), self.b(r + 0x10)))

    def root_state(self):
        u = self.o.u32
        r = u(ROOT)
        out = '%x,%x' % (u(r + 0x1FA4), u(r + 0x1FA8))
        for i in range(10):
            s = r + 0x10 + 0x328 * i
            out += ';%x,%x,%x,%x,%x' % (u(s), u(s + 4), u(s + 8), u(s + 0xC), u(r + 0x1FAC) == s + 0xC)
        v = u(r + 0x1FB0)
        out += ';%x' % u(v + 0x70)
        for i in range(7):
            out += ';' + self._region(u(v + 0x10 * i)) + ',' + self._region(u(v + 0x10 * i + 4))
        g = u(ALLOCATOR)
        return out + ';%x,%x' % (u(g + 0x20), u(g + 0x24))

    def left(self):
        u, b = self.o.u32, self.b
        out = '%x,%x,%x,%x' % (u(STREET), u(STREET + 4) != 0, u(MESSAGE), u(MESSAGE + 4) != 0)
        nodes = lambda a: ';%x' % u(a) + ''.join(',%x' % u(u(a + 8) + 4 * i) for i in range(u(a)))
        out += nodes(u(STACK) + 0x18) + ',%x' % b(u(STACK) + 0xA5) + nodes(u(UI) + 0xE10)
        return out + ';' + self.root_state() + ';' + self.r._trees()

    def _window_made(self, make):
        """`make` in the task's heap, the blocks it made; and past each text box's empty text zeros, as ours has: the
        original's buffer has the code after 0x001680F8 there for a box filled later (FIX (A), app_text_searcher.cpp)."""
        from unicorn import UC_HOOK_CODE
        o, u, boxes = self.o, self.o.u32, []
        hook = o.uc.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: boxes.append(o.reg(0)), None, TEXT_BOX, TEXT_BOX)
        try:
            got, made = self.r._in_heap(make)
        finally:
            o.uc.hook_del(hook)
        for box in boxes:
            if self.b(box + 0x99) == 0x40 and u(box + 0xA4):
                o.o.write(u(box + 0xA4) + 2, bytes(2 * self.h(box + 0xCC) - 2))
        return got, made

    def _text(self, string):
        """A FixedSafeString's text."""
        return self.o.o.read(self.o.u32(string + 4), 0x40).split(b'\0')[0].decode()

    @contextlib.contextmanager
    def _long(self, at, n):
        """The pointer at `at` to a text of n L's, for as long as this lasts; nothing with n 0."""
        o = self.o
        if not n:
            yield
            return
        pointer, kept = o.u32(at), o.o.read(LONG_TEXT, n + 1)
        o.o.write(LONG_TEXT, b'L' * n + b'\0')
        o.put(at, LONG_TEXT)
        try:
            yield
        finally:
            o.put(at, pointer)
            o.o.write(LONG_TEXT, kept)

    def _window_op(self, what, words):
        o, u, b, w = self.o, self.o.u32, self.b, self.window
        x = lambda i: int(words[i], 16)
        if what in ('ex', 'to'):
            m, owner = {'w': (w + 0xE4, w), 'B': (w + 0x8C, w), 'b': (u(w + 0x13C) + 0x38, u(w + 0x13C))}[words[0]]
            if what == 'ex':
                call = lambda: o.call(u(u(m + 0x18 + 4 * x(1)) + 8 * x(2)), [owner, 0], budget=BUDGET)
            else:
                o.o.write(m + 4, bytes([x(1)]))
                call = lambda: o.call({'w': CHANGE_WINDOW, 'B': CHANGE_BASE, 'b': CHANGE_BUTTON}[words[0]], [m, x(2)], budget=BUDGET)
                o.put(m + 0x10, m if words[3:] == ['l'] else 0)
                if words[3:] == ['n']:
                    enter = u(m + 0x18) + 8 * x(2)
                    kept = o.o.read(enter, 8)
                    o.o.write(enter, bytes(8))
                    self._stopping(call)
                    o.o.write(enter, kept)
                    return '%x,%x,%x' % (u(m), b(m + 4), b(m + 5)), [], False
            self._stopping(call)
            return '%x,%x,%x' % (u(m), b(m + 4), b(m + 5)), [], False
        if what == 'slot':
            node = self.base if words[0] == 'B' else {'w': w, 'i': u(w + 0xDC), 'b': u(w + 0x13C)}[words[0]]
            self._stopping(lambda: o.call(u(u(node) + x(1)), [node], budget=BUDGET))
            return '-', [], False
        if what == 'step':
            button, log = u(w + 0x13C), AT + 0x200
            m, lines = button + 0x38, log + 0x100
            o.o.write(log, bytes(0x140))
            o.o.write(m + 4, bytes([x(0)]))
            o.put(m, x(1))
            row = u(m + 0x1C) + 8 * x(0)
            own = o.o.read(row, 8)
            if x(2) != 5:
                o.o.write(row, struct.pack('<2I', *{0: (0, 0), 2: (0x2C, 1), 3: (0x34, 1)}[x(2)]))
            if len(words) > 3:
                o.o.write(log + 0x20, struct.pack('<2I', log + 0x40 if x(3) else 0, log + 0x80 if x(4) else 0))
                o.o.write(log + 0x3B, bytes([x(5), x(6)]))
                o.put(log + 0x40 + 0x38, lines)
                o.put(log + 0x80 + 0x24, lines + 0x18)
                o.put(m + 0x10, log)
            try:
                self._stopping(lambda: o.call(u(u(button) + 0x28), [button], budget=BUDGET))
            except Exception as e:
                if str(e) == 'fault@0':   # a call through null: named by the call, in the line kept for the stop too
                    at = 'fault@%x' % (o.uc.reg_read(o.A.UC_ARM_REG_LR) - 4)
                    o.stop_line = (at + o.stop_line[0][len('fault@0'):],) + tuple(o.stop_line[1:])
                    raise type(e)(at) from e
                raise
            o.o.write(row, own)
            o.put(m + 0x10, 0)
            return ','.join('%x' % v for v in [u(m), b(m + 4), b(m + 5)] + [u(lines + 12 * k + 4) for k in range(4)]), [], False
        if what == 'hold':
            holder = u(w + 0x1C)
            count, anims = u(holder + 8), u(holder + 0xC)
            for i in range(count):
                a = anims + 0x38 * i
                o.o.write(a + 0x14, struct.pack('<f', i + 1))
                o.o.write(u(a + 0x10) + ANIM_FRAME, struct.pack('<f', i + 1))
            index = 0 if words[0] == '-' else x(0)
            o.o.write(ARG, struct.pack('<HHfI', 0, index & 0xFFFF, 0.0, 0 if words[0] == '-' else holder))
            o.call(HOLD, [ARG])
            return ','.join('%x:%x' % (u(anims + 0x38 * i + 0x14), u(u(anims + 0x38 * i + 0x10) + ANIM_FRAME))
                            for i in range(count)), [], False
        if what == 'child':
            w = self.base if words[2] == 'B' else w
            def child():
                o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + words[1].encode() + b'\0')
                icon = o.call(NEW, [0x44])
                o.call(MAKE_ICON, [icon, u((u(w + 0x13C) if words[2] == 'b' else w) + 0x1C), TEXT], budget=BUDGET)
                if words[0] == '-':
                    o.put(icon + 0x14, 0)
                else:
                    o.o.write(u(icon + 0x14) + 0x14, bytes([x(0)]))
                o.call(ADD_CHILD, [w, icon])
                return icon
            long = int(words[3], 16) if len(words) > 3 else 0
            at = u(u(u(u(w + 0xDC) + 0x1C)) + 0x20) if long else 0
            kept = o.o.read(at, long + 1) if long else b''
            if long:
                o.o.write(at, b'L' * long + b'\0')
            icon, _ = self.r._in_heap(child)
            if long:
                o.o.write(at, kept)
            out = [o.o.read(u(u(icon + 0x1C) + 0x28), 0x40).split(b'\0')[0].decode()]
            for head, off, level in ((w + 0x48, 4, 0xF), (w + 0x58, 0x18, 0x14)):
                n, one = u(head + 4), []
                while n != head:
                    one.append('%x:%x' % (n - off, b(n - off + level)))
                    n = u(n + 4)
                out.append('%x,' % u(head + 8) + ','.join(one))
            return '%x;' % icon + ';'.join(out), [], False
        if what == 'base':
            self.r.run_inits()
            n = int(words[1], 16) if words[:1] == ['#'] else 0
            texts = ('' if n else words[0] if words else 'Cm_MessageWindowSystemT', 'T_3lines_00', '')
            for i, t in enumerate(texts):
                o.o.write(TEXT + 8 * i, struct.pack('<2I', SAFE_STRING, TEXT + 0x20 + 0x60 * i))
                o.o.write(TEXT + 0x20 + 0x60 * i, t.encode() + b'\0')
            blocks = []

            def base():
                blocks.append(o.call(NEW, [0xE4]))
                return o.call(MAKE_BASE, [blocks[0], TEXT, TEXT + 8, TEXT + 0x10], budget=BUDGET)
            with self._long(TEXT + 4, n):
                try:
                    got, made = self._window_made(base)
                except Exception as e:
                    if type(e).__name__ == 'Fault':
                        o.stop_line = ('%s;%s;%s' % (e, self.state(), self._text(blocks[0] + 0xB0)), '')
                        o.call(CURRENT, [u(self.r.hm), self.r.heap])   # as ours is at its stop
                    raise
            o.bl = self.r._line(made, [])
            self.base = got
            return '%x' % got, [], False
        if what == 'input':
            holder = u((w if x(0) == 3 else u(w + 0x13C)) + 0x1C)

            def setup():
                i = o.call(MAKE_INPUT_OBJECT, [o.call(NEW, [0x20])])
                root = u(u(holder) + 0x10)
                children = u(root + 0x10)
                if x(0) == 1:
                    o.put(u(holder) + 0x10, 0)
                if x(0) == 3:
                    o.put(root + 0x10, 0)
                for _ in range(1 + (x(0) == 2)):
                    o.call(SET_UP_INPUT, [i, w, holder if x(0) else 0])
                o.put(u(holder) + 0x10, root)
                o.put(root + 0x10, children)
                return i
            i, _ = self.r._in_heap(setup)
            return '%x,%x,%x' % (u(i), u(i + 4), self.h(i + 0x16)), [], False
        if what == 'part':
            holder = u(u(w + 0xDC) + 0x1C)
            o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + b'L_ArrowIcon_00\0')
            before = b(holder + 0x70)
            o.o.write(holder + 0x70, b'\xff')
            with self._long(u(holder) + 0x20, x(0) if words else 0):
                o.call(ATTACH, [holder, u(w + 0x1C), TEXT])
            name, flags = self._text(holder + 0x24), b(holder + 0x70)
            o.o.write(holder + 0x70, bytes([before]))
            o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + b'N_Window_00\0')
            pane = o.call(FIND_PANE, [u(w + 0x1C), TEXT])
            above = u(pane + 0xC)
            o.call(REMOVE_CHILD, [above, pane])
            got = u(pane + 0xC), u(above + 0x10)
            o.call(APPEND_CHILD, [above, pane])
            return name + ',%x,%x,%x' % ((flags,) + got), [], False
        if what == 'text':
            def text():
                t = o.call(NEW, [0x78])
                return o.call(MAKE_TEXT, [t, x(0), 0, x(1)])
            got, made = self.r._in_heap(text)
            o.bl = self.r._line(made, [])
            return '%x' % got, [], False
        assert what == 'draw'
        return self.r.draw_window(w, [int(v, 16) for v in words])

    def _window_pane(self):
        o, u = self.o, self.o.u32
        holder = u(self.window + 0x1C)

        def pane(name):
            o.o.write(TEXT, struct.pack('<2I', SAFE_STRING, TEXT + 8) + name + b'\0')
            return o.call(FIND_PANE, [holder, TEXT])
        name = lambda p: o.o.read(p + 0x80, 0x19).split(b'\0')[0].decode()
        p = pane(b'N_Window_00')
        out = name(u(p + 0xC)) if p and u(p + 0xC) else '-'
        for n in (b'N_PosB_00', b'N_PosC_00', b'N_PosT_00'):
            under = pane(n)
            out += ',%x' % u(under + 0x10) if under else ',-'
        return out + ';%x,%x,%x' % (self.b(self.window + 0x88), self.b(holder + 0x70), self.b(p + 0x44) if p else 0)

    def _put(self, words):
        o, u = self.o, self.o.u32
        what, v = words[0], int(words[1], 16)
        e, t = u(ENGINE), getattr(self.r, 'scene', 0)
        byte = lambda at: o.o.write(at, bytes([v & 0xFF]))
        if what in ('e20', 'e21', 'e22', 'e23'):
            byte(e + int(what[1:], 16))
        elif what == 'e14':
            o.put(e + 0x14, self.r.root_tasks[v - 1] if v else 0)
        elif what == 'e18':
            o.put(e + 0x18, self.r._tm() if v else 0)
        elif what == 'e28':
            o.put(e + 0x28, t if v else 0)
        elif what in ('s16', 's17'):
            byte(u(SMALL) + int(what[1:], 16))
        elif what == 'r10c':
            byte(self.r.root_tasks[0] + 0x10C)
        elif what == 'tbc':
            o.o.write(t + 0xBC, struct.pack('<H', v & 0xFFFF))
        elif what == 'td0':   # a state logger with nothing to tell (0x00352210 returns at once)
            o.o.write(CLASS_A, bytes(0x40))
            o.put(t + 0xD0, CLASS_A if v else 0)
        elif what == 't30':
            o.put(t + 0x30, v)
        elif what in ('t60', 't61'):
            byte(t + int(what[1:], 16))
        elif what == 'save':
            o.call(MAKE_SAVE, [self.r.heap], budget=BUDGET)
        elif what == 'input':
            o.call(MAKE_INPUT, [self.r.heap], budget=BUDGET)
        elif what == '9c0':
            o.put(u(SAVE) + 0x9C0, v)
        elif what == 'hold':
            o.put(u(INPUT) + 0x5DC, v)
        elif what == 'i670':
            byte(u(INPUT) + 0x670)
        elif what == 'room':
            o.o.write(OBJECT, bytes(0x80))
            byte(OBJECT + 0x18)
            o.put(OBJECT_PTR, OBJECT)
        elif what in ('o60', 'o61'):
            o.o.write(OBJECT, bytes(0x80))
            byte(OBJECT + int(what[1:], 16))
            o.put(OBJECT_PTR, OBJECT)
        elif what == 'cec':
            byte(CEC_FLAGS[0])
            o.o.write(CEC_FLAGS[1], bytes([int(words[2], 16)]))
        else:
            raise ValueError(what)
        return '-'

    def _change_made_up(self, change, machine, words):
        """change_made_up with `change` (0x0066777C's copy for `machine`)."""
        o = self.o
        return change_made_up(o, self._stopping, lambda b: o.call(change, [machine, b], budget=BUDGET), machine, words)

    def _effects(self, counts):
        o, u = self.o, self.o.u32
        s, r = u(u(EFFECTS) + 0x10), u(RENDER)
        flags = [u(s + 0x320) + 0x2B0 * i + 0xD4 for i in range(4)], [u(s + 0x32C) + 0x158 * i + 0x138 for i in range(4)], \
            [u(s + 0x33C) + 0x5880 * i + 0x5814 for i in range(4)]
        slots = [u(s + 0x14) + 0x288 * i + 4 for i in range(2)]
        if counts:
            for at, n in zip((0x448, 0x44C, 0x450, 0x18), counts):
                o.put(s + at, n)
            for at in (0x20, 0x120, 0x220, 0x340):
                o.o.write(s + at, b'\x5A' * 0x100)
            for a in sum(flags, slots):
                o.put(a, 8)
            for at in (0x474, 0x328, 0x330):
                o.put(s + at, 0x77)
            for at in (0x214, 0x218, 0x21C, 0x220) if r else ():
                o.put(r + at, 0x77)
        lists = [sum(u(s + at + 4 * i) != 0 for i in range(64)) for at in (0x20, 0x340)]
        blocks = [sum(v != 0 for v in o.o.read(s + at, 0x100)) for at in (0x120, 0x220)]
        out = ','.join('%x' % v for v in lists + blocks) + ',' + ''.join('%d' % (u(f[i]) != 0) for i in range(4) for f in flags)
        rest = slots + [s + 0x474, s + 0x328, s + 0x330] + ([r + at for at in (0x214, 0x218, 0x21C, 0x220)] if r else [])
        return out + ''.join(',%x' % u(a) for a in rest)

    def _stopping(self, call):
        """`call`, the task's heap current; at a stop, that heap as it is then and the line ours prints from its hook."""
        o = self.o
        mgr = o.u32(self.r.hm)
        prev = o.call(CURRENT, [mgr, self.r.heap])
        try:
            got = call()
        except Exception as e:
            if type(e).__name__ == 'Fault':
                o.stop_line = ('%s;%s' % (e, self.state()), '')
            raise
        o.call(CURRENT, [mgr, prev])
        return got

    def op(self, kind, words):
        o, u = self.o, self.o.u32
        x = lambda i: int(words[i], 16)
        t = getattr(self.r, 'scene', 0)
        none = ([], False)
        if kind == 'rzinit':
            o.call(TEXTS_INIT, [])
            o.call(BOX_LOCKS_INIT, [])   # the locks the message box is destroyed under
            return ('-',) + none
        if kind == 'rzframe':
            tm = self.r._tm()

            def frame():
                o.call(startup_fade.BEFORE, [tm], budget=BUDGET)
                pool = u(tm + 0x8C)
                if u(pool + 8):
                    made = u(u(pool + 4) - 0x94)
                    if made and u(made) == SCENE_VTABLE:
                        self.r.scene = made
                o.call(AFTER, [tm], budget=BUDGET)
            try:
                frame()
            except Exception as e:
                if type(e).__name__ == 'Fault':
                    o.stop_line = ('%s;%s' % (e, self.state()), '')
                raise
            return ('%s;%x' % (self.state(), self.r.scene),) + none
        if kind == 'rzbye':
            self.r.scene = 0
            return ('-',) + none
        if kind == 'rzleft':
            return self.left(), [o.root()], False
        if kind == 'rzdrop':
            node = u(u(MESSAGE) + 0x14)
            stack, n = u(STACK), x(1)
            a = u(UI) + 0xE10 if x(0) else stack + 0x18
            kept = o.o.read(a, 4), o.o.read(u(a + 8), 4 * u(a + 4))
            o.put(a, n)
            for i in range(n):
                o.put(u(a + 8) + 4 * i, node if words[2] != '-' and i == x(2) else OTHERS + i)
            o.o.write(stack + 0xA5, b'\0')
            o.call(LEAVE_UI if x(0) else LEAVE_STACK, [u(UI) if x(0) else stack, node])
            entries = [u(u(a + 8) + 4 * i) for i in range(u(a))]
            out = '%x,%x' % (u(a), self.b(stack + 0xA5)) + ''.join(',n' if e == node else ',%x' % (e - OTHERS) for e in entries)
            o.o.write(a, kept[0])
            o.o.write(u(a + 8), kept[1])
            return (out,) + none
        if kind == 'rzother':
            o.put((MESSAGE if x(0) else STREET) + 4, 0)
            return ('-',) + none
        if kind == 'rzwgone':
            disposer = u(u(MESSAGE) + 0x14) + 0x38
            if x(0):
                o.put(STACK if x(0) == 1 else UI, 0)
            o.call(u(u(disposer)), [disposer])
            return (self.left(),) + none
        if kind == 'rzcross':
            t = u(u(u(STREET) + 0x514) + 0xDF4)
            if words[0] == 'as':
                o.put(t + 0x78, x(1))
                return ('%x,%x' % (u(t + 0x78), u(t + 0x48)),) + none
            at, a = {'start': (0x14, []), 'quit': (0x18, [0]), 'wait': (0x1C, []), 'gone': (0, [])}[words[0]]
            o.call(u(u(t) + at), [t] + a, budget=BUDGET)
            return ('%x,%x' % (u(t + 0x78), u(t + 0x48)),) + none
        if kind == 'rzboxgone':
            from unicorn import UC_HOOK_CODE
            o.o.write(BOX, bytes(0x8C0))
            o.call(MAKE_BOX, [BOX, 1])
            o.put(BOX + 4, 0xEC300 if x(0) else 0)
            o.o.write(BOX + 8, bytes([x(1)]))
            o.o.write(BOX_OPEN, bytes([x(0), x(0)]))
            o.o.write(CEC_OWN, bytes([x(2), x(3)]))
            closes = []

            def close(uc, pc, size, user):
                closes.append(o.reg(1))
                o.uc.reg_write(o.A.UC_ARM_REG_PC, o.uc.reg_read(o.A.UC_ARM_REG_LR))
            h = o.uc.hook_add(UC_HOOK_CODE, close, None, BOX_CLOSE, BOX_CLOSE)
            o.call(BOX_GONE, [BOX], budget=BUDGET)
            o.uc.hook_del(h)
            out = '%x,%x,%x,%x,%x' % (len(closes), u(BOX + 4), self.b(BOX + 8), self.b(CEC_OWN), self.b(CEC_OWN + 1))
            o.o.write(BOX_OPEN, bytes(2))
            return (out,) + none
        if kind == 'rzattach':
            if x(0):
                o.call(PUSH_BACK_CHILD, [self.r.root_tasks[0] + 0x10, t + 0x10])
            o.call(u(u(t) + 0x3C), [t])
            return (self.r._node(t + 0x6C) + ';' + self.r._trees(),) + none
        if kind == 'rzput':
            return (self._put(words),) + none
        if kind == 'rzslot':
            self._stopping(lambda: o.call(u(u(t) + x(0)), [t], budget=BUDGET))
            return (self.state(),) + none
        if kind == 'rzexec':
            self._stopping(lambda: o.call(u(u(t + 0xDC) + 8 * x(0)), [t], budget=BUDGET))
            return (self.state(),) + none
        if kind == 'rzto':
            if len(words) > 1:
                notes = self._change_made_up(CHANGE, t + 0xC0, words)
                return (self.state() + notes,) + none
            self._stopping(lambda: o.call(CHANGE, [t + 0xC0, x(0)], budget=BUDGET))
            return (self.state(),) + none
        if kind == 'rzcap':
            machine = u(u(u(GAME_UI) + 0x1434) + 0x74) + 0x4C
            notes = self._change_made_up(CAPTURE_CHANGE, machine, words)
            return ('%x,%x,%x' % (u(machine), self.b(machine + 4), self.b(machine + 5)) + notes,) + none
        if kind == 'rzstate':
            return (self.state(),) + none
        if kind == 'rznext':
            self._stopping(lambda: o.call(NEXT, [u(ENGINE)], budget=BUDGET))
            return (self.state(),) + none
        if kind == 'rzask':
            c = self._class(CLASS_A, x(0), words[1])
            got = self._stopping(lambda: o.call(ASK, [u(ENGINE), c, x(2)], budget=BUDGET))
            return ('%x;%s' % (got & 0xFF, self.state()),) + none
        if kind == 'rzfrom':
            tm = self.r._tm()
            o.call(startup_fade.SET_ARG, [ARG])
            o.o.write(ARG, bytes([2]))
            o.put(ARG + 4, SCENES[0])
            o.put(ARG + 0x64, u(u(FADERS) + 0x10 + 4 * (x(0) - 1)) if x(0) else 0)
            o.put(ARG + 0x68, t if x(1) else 0)
            got = self._stopping(lambda: o.call(FROM, [tm, ARG], budget=BUDGET))
            null = u(tm + 0x28)
            return ('%x;%x,%x;%s' % (got & 0xFF, self.b(null + 0x1E9), u(null + 0x70), self.state()),) + none
        if kind in ('rzsame', 'rzone'):
            a = self._class(CLASS_A, x(0), words[1])
            c = a if kind == 'rzone' else self._class(CLASS_B, x(2), words[3])
            return ('%x' % (o.call(SAME, [a, c], budget=BUDGET) & 0xFF),) + none
        if kind == 'rzkind':
            c = self._class(CLASS_B, x(0), words[1])
            o.o.write((self.r.fade.made[x(2)] if len(words) > 2 else t) + 0x64, o.o.read(c, 8))
            return ('-',) + none
        if kind == 'rzfind':
            c = self._class(CLASS_A, x(0), words[1])
            return ('%x' % o.call(FIND, [self.r._tm(), c], budget=BUDGET),) + none
        if kind == 'rzself':
            of = self.r.fade.made[x(0)]
            o.o.write(CLASS_A, o.o.read(of + 0x64, 8))
            return ('%x' % o.call(FIND, [self.r._tm(), CLASS_A]),) + none
        if kind == 'rzeff':
            return (self._effects([x(i) for i in range(4)] if words else None),) + none
        if kind == 'rzown':
            o.call(OWN, [t, u(t + 0x58)])
            return '%x' % self.b(t + 0x54), [self.r.heap], False
        if kind == 'rzroot':
            r, what, n = u(ROOT), words[0], x(1)
            if what == 'a':
                s = r + 0x10 + 0x328 * n
                o.put(s + 0xC, 3)
                o.put(s + 4, u(s))
                o.put(s + 8, u(s))
            elif what == 'v':
                region = u(u(ALLOCATOR) + (0x24 if n else 0x20))
                o.put(region + 8, u(region + 8) + x(2))
            else:
                self._stopping(lambda: o.call(ROOT_OPS[what], [u(r + 0x1FB0) if what in 'pq' else r, n], budget=BUDGET))
            return self.root_state(), [u(r + 0x10)] if (what, n) != ('c', 7) and u(r + 0x10) else [], False
        if kind == 'rzstreet':
            had = u(STREET)
            got, made = self.r._in_heap(lambda: o.call(MAKE_STREET, [0], budget=BUDGET))
            r = u(got + 0x514) if got else 0
            if r:   # its two heaps' blocks and the thread's stack are not listed; the heaps' trees are
                out = {u(r + 0x1C), u(r + 0xDF0)} | ({u(u(r + 0xDF4) + 0x80)} if u(r + 0xDF4) else set())
                made = [(a, n) for a, n in made if a not in out]
            o.bl = self.r._line([] if had else made, [(STREET, 8)])
            return '%x' % got, [self.r.heap], False
        if kind == 'rzwin':
            self.r.run_inits()

            def window():
                if words:
                    self.window = o.call(NEW, [0x154])
                    o.call(MAKE_WINDOW, [self.window, x(0)], budget=BUDGET)
                    return self.window
                got = o.call(MAKE_MESSAGE, [0], budget=BUDGET)
                o.call(MAKE_MESSAGE_WINDOW, [got], budget=BUDGET)
                self.window = u(got + 0x14)
                return got
            got, made = self._window_made(window)
            o.bl = self.r._line(made, [] if words else [(MESSAGE, 8)])
            return '%x' % got + ('' if words else ',%x' % self.window), [self.r.heap], False
        if kind == 'rzplace':
            o.call(PLACE_TEXT, [self.window, x(0)])
            return (self._window_pane(),) + none
        if kind[:3] == 'rzw':
            return self._window_op(kind[3:], words)
        if kind == 'rztext':
            text = b''.join(struct.pack('<H', int(w, 16) & 0xFFFF) * max(int(w, 16) >> 16, 1) for w in words[1:])
            o.o.write(LINK, b'\x5A' * 0x40)
            at = TEXT if len(text) < 0x100 else LONG_UNITS   # one too long for the room there apart
            o.o.write(at, text + b'\0\0')
            o.call(SET_COMMENT if x(0) else SET_NAME, [LINK, at], budget=BUDGET)
            return (''.join('%x,' % v for v in o.o.read(LINK, 0x40)),) + none
        if kind == 'rzbox':
            o.o.write(BOX, bytes(0x8C0))
            o.call(MAKE_BOX, [BOX, x(0)], budget=BUDGET)
            v = [u(BOX + 4)] + [self.b(BOX + a) for a in (8, 9, 0xA, 0xB)] + [self.h(BOX + a) for a in (0x1FC, 0x3AC, 0x55C)]
            v += [self.b(BOX + 0x8BC)] + [u(BOX + 0x87C + 4 * i) for i in range(16)]
            return (','.join('%x' % w for w in v + [self.b(CEC_OWN), self.b(CEC_OWN + 1)]),) + none
        if kind == 'rzrel':
            g = u(INPUT)
            at = lambda i: g + 0x10 + 0x190 * i
            c = u(at(x(0)) + 0x140)
            o.put(at(2) + 0x11C, 0xFFF)
            o.call(RELEASE, [g, x(0), x(1)])
            out = ''.join('%x,%x,%x;' % (u(g + 0x650 + 4 * i), u(at(i) + 0x140) != 0, u(at(i) + 0x11C)) for i in range(4))
            return (out + '%x' % (u(c + 0x14C + 8) if c else 0),) + none
        raise ValueError(kind)
