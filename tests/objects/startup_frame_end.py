"""The end of the game's frame (the framework's slots +0x78, 0x0032259C, and +0x7C, 0x00322880; docs/native-objects.md, "The
end of a frame") on the original's side of startup_run.py; frame_end_ops.h is our side. Every value is a hexadecimal word.

  'feput what v ...'  a field set. The framework's: frame (+0x124), blk (+0x148), first (+0x14C), last (+0xA0), per (+0x70),
                      late (+0x188), nobottom (+0x189), was (+0x18A), may (+0x18B). The GPU manager's: busy (+0x11), sent
                      (+0x12), limit lo hi (+0x178), mode (+0x164), top and btm (+0x08, +0x0C, the screens' columns), px i
                      and py i (+0x134, +0x140), reg i (+0x14C). The console's sleep (0x00712588): s10, s14 i, s34, event.
                      The game's: save (the Save thread's state), data (SaveData's +0x9C0), keys (GameInput's +0x671), home
                      s n (the sign's state and next one), covered (the render task's +0x210), fader i s (+0x1E9), cap s n f
                      (the capture's state, its node's +0x8C and +0x18), play (a StreetPass manager in play or none), running (the graphics
                      library runs, without which nothing shows the LCDs; ours has a driver, set or not)
  'febuf w i f v'     buffer i of the three of screen w (0 top, 1 right eye, 2 bottom): its field at +f
  'feblk i f v'       the frame's block i: its field at +f; i 2: the current one
  'fesel id'          the block made current: 0 none, else by its id
  'felst i'           the list block: the frame's block i, 2 none
  'fecb'              the time limit's function set: a stand-in, noted as 'limit'
  'fenull what ...'   a pointer taken away: small, engine, thread, data, input, screens, home, lights, render, capnode,
                      capture, display, set (the render task's fader set), fader i, holder, buf w i (a buffer's id)
  'feent n'           n entries in the list of the holder at 0x0070BBD8, each noted as it is told
  'feview'           one entry in that list, a view of the game's own class
  'feask h p s t'     what the console answers: HOME pressed, POWER pressed, sleep asked for the first time and later on
  'fewaits n m ...'   the GPU stays busy for n waits; the coming refreshes count screens m (1 top, 2 bottom, 3 both; f: none
                      ever, the original's endless wait)
  'feshow' 'fewait'   slot +0x78, slot +0x7C
  'fevb code' 'felist' 'festop' 'fereset' 'fepic code'   0x0060188C, 0x006017F0, 0x00601600, 0x005FF760, 0x00601658
  'fesign'            HOME's sign asked for (0x0012E448)
  'feloop n'          n frames (0x00322460) with only the drawing (slot +0x68) answered: it puts a record in the block

The answer: the framework's fields, the manager's, both blocks' with their records' checksum, and what of the game's the end
of a frame can write.
"""
import struct
import zlib

import arm_original

OPS = ('feput', 'febuf', 'feblk', 'fesel', 'felst', 'fecb', 'fenull', 'feent', 'feview', 'feask', 'fewaits', 'feshow', 'fewait', 'fevb',
       'felist', 'festop', 'fereset', 'fepic', 'fesign', 'feloop')
FRAMEWORK, MGR, CURSOR, END = 0x00714FA8, 0x0079CAB8, 0x00715480, 0x00715484
SMALL, ENGINE, SAVE, INPUT, SCREENS, LIGHTS, RENDER, DISPLAY, HOLDER, PLAY = \
    0x00712588, 0x00712468, 0x00711DE8, 0x007124F0, 0x0070B800, 0x0070BB18, 0x00712F70, 0x00715160, 0x0070BBD8, 0x00709F30
SHOW, WAIT, VBLANK, LIST, STOP, RESET, PICTURES, FRAME, DRAW, SELECT = \
    0x0032259C, 0x00322880, 0x0060188C, 0x006017F0, 0x00601600, 0x005FF760, 0x00601658, 0x00322460, 0x00323180, 0x005FF418
APPEND = 0x00601468
AT = arm_original.HEAP + 0x1E0000   # the entries' vtable, then the entries, clear of the other modules' areas
VIEW_VTABLE = 0x006DE858   # FollowingView's (holder_2c3034.h)
BX_LR = 0xE12FFF1E
GX_STATE = 0x00715918   # startup_run.py's
HOME_SIGN = 0x0012E448
SLOT_ENTRY, SLOT_LIMIT = 24, 25     # arm_original's stub slots
FW = {'frame': (0x124, 4), 'blk': (0x148, 4), 'first': (0x14C, 4), 'last': (0xA0, 4), 'per': (0x70, 4), 'late': (0x188, 1),
      'nobottom': (0x189, 1), 'was': (0x18A, 1), 'may': (0x18B, 1)}
GPU = {'busy': (0x11, 1), 'sent': (0x12, 1), 'mode': (0x164, 4), 'top': (8, 4), 'btm': (0xC, 4)}
GPU_AT = {'px': 0x134, 'py': 0x140, 'reg': 0x14C}
SLEEP = {'s10': 0x10, 's34': 0x34, 'event': 0x38}
GLOBALS = {'small': SMALL, 'engine': ENGINE, 'data': SAVE, 'input': INPUT, 'screens': SCREENS, 'lights': LIGHTS,
           'render': RENDER, 'display': DISPLAY, 'holder': HOLDER}
BUFFERS = (0x130, 0x15C, 0x13C)


class FrameEndOps:
    def __init__(self, orig):
        self.o = orig

    def b(self, a):
        return self.o.o.read(a, 1)[0]

    def byte(self, a, v):
        self.o.o.write(a, bytes([v & 0xFF]))

    def find(self, table, link, id_):
        u = self.o.u32
        node = u(MGR + table + 4 * (id_ & 31))
        while node and u(node) != id_:
            node = u(node + link)
        return node

    def block(self, i):
        return self.o.u32(MGR + 0x9C) if i == 2 else self.find(0x1C, 0x40, self.o.u32(self.o.u32(FRAMEWORK) + 0x128 + 4 * i))

    def id_of(self, at):
        node = self.o.u32(at)
        return self.o.u32(node) if node else 0

    def answer(self):
        u, b, fw = self.o.u32, self.b, self.o.u32(FRAMEWORK)
        h = lambda *v: ','.join('%x' % x for x in v)
        out = [h(u(fw + 0x124), u(fw + 0x148), u(fw + 0x14C), u(fw + 0xA0), b(fw + 0x158), *(b(fw + 0x188 + i) for i in range(4))),
               h(b(MGR + 0x11), b(MGR + 0x12), b(MGR + 0x18), self.id_of(MGR + 0xA0), self.id_of(MGR + 0x9C), u(MGR + 0x124),
                 *(self.id_of(MGR + 0x128 + 4 * i) for i in range(3)), u(MGR + 0x14C), u(MGR + 0x150), u(MGR + 0x154),
                 u(MGR + 0x158), u(CURSOR), u(END))]
        for i in range(3):
            n = self.block(i)
            if not n:
                out.append('-')
                continue
            records = self.o.o.read(u(n + 0x18) - 28, 28 * u(n + 0x1C) + 28) if u(n + 4) else b''
            out.append(h(*(u(n + a) for a in (0xC, 0x10, 0x14, 0x20, 0x24, 0x28, 0x30, 0x34)), zlib.crc32(records)))
        ui, render, small = u(SCREENS), u(RENDER), u(SMALL)
        home, node = (u(ui + 0x1844), u(ui + 0x1434)) if ui else (0, 0)
        out.append(h(b(home + 0xD), b(home + 0xE)) if home else '-')
        out.append(h(b(node + 0x8C), u(node + 0x18)) if node else '-')
        out.append(h(*(u(render + a) for a in (0x214, 0x218, 0x21C, 0x220))) if render else '-')
        out.append(h(u(small + 0x10), u(small + 0x34), u(small + 0x38)) if small else '-')
        return ';'.join(out)

    def _put(self, what, v):
        o, u, fw = self.o, self.o.u32, self.o.u32(FRAMEWORK)
        put = lambda at, size, value: self.byte(at, value) if size == 1 else o.put(at, value)
        if what in FW:
            put(fw + FW[what][0], FW[what][1], v[0])
        elif what in GPU:
            put(MGR + GPU[what][0], GPU[what][1], v[0])
        elif what in GPU_AT:
            o.put(MGR + GPU_AT[what] + 4 * v[0], v[1])
        elif what == 'limit':
            o.o.write(MGR + 0x178, struct.pack('<2I', *v))
        elif what in SLEEP:
            o.put(u(SMALL) + SLEEP[what], v[0])
        elif what == 's14':
            self.byte(u(SMALL) + 0x14 + v[0], v[1])
        elif what == 'save':
            o.put(u(u(ENGINE) + 0x112C) + 0xB0, v[0])
        elif what == 'data':
            o.put(u(SAVE) + 0x9C0, v[0])
        elif what == 'keys':
            self.byte(u(INPUT) + 0x671, v[0])
        elif what == 'home':
            o.o.write(u(u(SCREENS) + 0x1844) + 0xD, bytes(v[:2]))
        elif what == 'covered':
            self.byte(u(RENDER) + 0x210, v[0])
        elif what == 'fader':
            self.byte(self.fader(v[0]) + 0x1E9, v[1])
        elif what == 'cap':
            node = u(u(SCREENS) + 0x1434)
            self.byte(u(node + 0x74) + 0x50, v[0])
            self.byte(node + 0x8C, v[1])
            o.put(node + 0x18, v[2])
        elif what == 'running':
            self.byte(GX_STATE, v[0])
        elif what == 'play':
            o.put(PLAY, AT if v[0] else 0)
        else:
            raise ValueError(what)

    def fader(self, i):
        return self.o.u32(self.o.u32(self.o.u32(RENDER) + 0x1BC) + 0x10 + 4 * i)

    def _null(self, what, v):
        u, fw = self.o.u32, self.o.u32(FRAMEWORK)
        if what in GLOBALS:
            return GLOBALS[what]
        return {'thread': lambda: u(ENGINE) + 0x112C, 'home': lambda: u(SCREENS) + 0x1844,
                'capnode': lambda: u(SCREENS) + 0x1434, 'capture': lambda: u(u(SCREENS) + 0x1434) + 0x74,
                'set': lambda: u(RENDER) + 0x1BC, 'fader': lambda: u(u(RENDER) + 0x1BC) + 0x10 + 4 * v[0],
                'buf': lambda: fw + BUFFERS[v[0]] + 4 * v[1]}[what]()

    def _entries(self, n):
        from unicorn import UC_HOOK_CODE
        o = self.o
        stub, head = o.o.stub([BX_LR], slot=SLOT_ENTRY), o.u32(HOLDER) + 0x10
        o.uc.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: o.calls.append(
            'entry:%x,%x' % ((o.reg(0) - AT - 0x40) // 0x40, o.reg(1))), None, stub, stub)
        o.put(AT + 0x10, stub)
        at = [head] + [AT + 0x50 + 0x40 * i for i in range(n)]
        for i in range(n):
            o.put(AT + 0x40 + 0x40 * i, AT)
            o.put(at[i + 1] + 8, AT + 0x40 + 0x40 * i)
        for i, a in enumerate(at):
            o.put(a, at[i - 1])
            o.put(a + 4, at[(i + 1) % len(at)])
        o.put(head + 8, n)

    def _loop(self, frames):
        from unicorn import UC_HOOK_CODE
        o = self.o

        def draw(uc, pc, size, user):   # the drawing answered: a record put in the block, then back to the frame
            o.calls.append('D%x' % o.u32(o.u32(MGR + 0x9C)))
            uc.reg_write(o.A.UC_ARM_REG_PC, APPEND)
        hook = o.uc.hook_add(UC_HOOK_CODE, draw, None, DRAW, DRAW)
        o.uc.ctl_flush_tb()
        try:
            for _ in range(frames):
                o.call(FRAME, [o.u32(FRAMEWORK)])
        finally:
            o.uc.hook_del(hook)
            o.uc.ctl_flush_tb()

    def op(self, kind, rest):
        o, u, words = self.o, self.o.u32, rest.split()
        named = kind in ('feput', 'fenull')
        v = [int(w, 16) for w in (words[1:] if named else words)]
        fw = u(FRAMEWORK)
        if kind == 'feput':
            self._put(words[0], v)
        elif kind == 'fenull':
            o.put(self._null(words[0], v), 0)
        elif kind == 'febuf':
            o.put(self.find(0xA4, 0x18, u(fw + BUFFERS[v[0]] + 4 * v[1])) + v[2], v[3])
        elif kind == 'feblk':
            o.put(self.block(v[0]) + v[1], v[2])
        elif kind == 'felst':
            o.put(MGR + 0xA0, self.block(v[0]) if v[0] < 2 else 0)
        elif kind == 'fesel':
            o.call(SELECT, [v[0]])
        elif kind == 'fecb':
            from unicorn import UC_HOOK_CODE
            stub = o.o.stub([BX_LR], slot=SLOT_LIMIT)
            o.uc.hook_add(UC_HOOK_CODE, lambda uc, pc, size, user: o.calls.append('limit'), None, stub, stub)
            o.put(MGR + 0x170, stub)
        elif kind == 'feent':
            self._entries(v[0])
        elif kind == 'feview':
            self._entries(1)
            o.put(AT + 0x40, VIEW_VTABLE)
        elif kind == 'feask':
            o.console = v
        elif kind == 'fewaits':
            o.busy_waits, o.refreshes = v[0], v[1:]
        elif kind == 'feloop':
            self._loop(v[0])
        else:
            at, args = {'feshow': (SHOW, [fw]), 'fewait': (WAIT, [fw]), 'fevb': (VBLANK, v), 'felist': (LIST, []),
                        'festop': (STOP, []), 'fesign': (HOME_SIGN, [u(SCREENS)]),
                        'fereset': (RESET, []), 'fepic': (PICTURES, v)}[kind]
            o.call(at, args)
        return self.answer(), [], False
