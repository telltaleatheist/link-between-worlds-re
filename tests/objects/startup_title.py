"""The title and file select's own scene (docs/title-scene.md, "The scene itself"), with the functions it calls that have no port
answered on both sides; title_ops.h is our side. One op, 'rtitle' and a verb; numbers are hex.

  clear              the save data's 32 entries cleared
  on                 from now on those functions (file_select.h's FileSelectParts) are answered: each call is noted with its
                     arguments. Link's object and his Player are the test's, clear. The one of the file select's
                     screens they make is a node of the interface's with nothing of its own, whose
                     animations are the first two of the first holder 'ranim hold' made, and whose
                     holder is the second; the 3D logo's two slots are noted too. The world is
                     the real one: world_read.py answers what its making calls
  pass v             a StreetPass manager that notes what it is given (1), or none (0); 2: the game's own does, for the rest
                     of the case
  make               the task by its factory (0x00688340) in the task's heap: its block, tables, names and camera
  take               the scene is the one the task manager made: its address, its state as the manager keeps it, its own
  slot s [v]         its slot at vtable offset s, with the argument v; after 10 and 18 its node's pause flag; 28 and 6c: the
                     holder of the screens too
  middle             the enter and the empty +0x6C of the class it is made from (0x001E3134, 0x001E3168)
  to i / exec i      its machine to state i (0x00661C18); its state i's frame handler
  change a b how     the same from state a to b on a machine made up: with an n, b has no enter handler; with an x, a has an
                     exit handler, noted with its argument; with an l, a logger is set
  rto s / rchange a b how   the same of the room behind's machine (0x0066BD18)
  rexec s n          the room behind's state s's frame handler, n frames in
  place k n          0x0029C430 with the room n of kind k
  cover i h o c s a  0x0036720C on the room's cover: frames in, held and out, color, screens, and whether it joins the list
  coverframe n       n frames of it (0x00367328), each one's answer
  covergone          it destroyed (0x0036746C): the set's list's count after
  grab v / fadeaway  0x0012E708 with v; 0x0012E794
  putlink x y z a    0x001DBE44: Link at that place (floats' bits), turned by a
  again              0x00122670 on the camera
  listen             0x004CDA94 with the task's listener
  event              its listener put in an event that is then told, and taken out
  gone v             the task destroyed (0x0029D990), its listener in an event (1), only said to be in one (2) or not: the event's count before and after
  give / set i       the save data's 0x004C3DF4; 0x004C38B0 with i
  hand               0x004C3A70 alone
  screens            the seven screens made again in the holder (0x002DFDA8)
  screen i           the title's screen i (0 Mn_TitleT, 1 Mn_TitleLogoT, 2 Mn_TitleB) made by itself: every block of it
  screen 3           the file select's list made by itself: every block of it
  rename l p q       in the loaded layout l the pane p, of any kind, named q; names in hex
  walk m             the list's machine m (0, or the headline's 1) from every state to every state, its handlers stood in for
  lchange m a b l    its machine m from its state a to b with its own handlers; with l, a logger set
  lslot 34           the list hidden, which has no port
  screen 4 / 5 i     the frame made by itself, and file i's button: every block of it
  screen 6           the file select's top screen made by itself: every block of it
  (the verbs of the file buttons and the frame at work: startup_file_button.py; of the other buttons:
   startup_file_choice.py; of the list coming in: startup_file_way.py; of the top screen: startup_file_info.py)
  patch l p how      in the loaded layout l the pane p hidden (0) or renamed (1); names in hex
  drop v             0x0012E60C with v
  finish n s x       0x001B6B38 on screen n, its state s and next x
  end m i h          0x00231340 on a play of mode m and index i in holder h - 1 (0: none)
  order              0x0051C84C with the current slot's +0x360
  frames n           the interface's nodes stepped n times (0x0012E878)
  attach             nodes of the method tree put under others (0x00490A18; ATTACHED), the last a tree of them under one
                     with another lock: each one's links, lock and flag
  real               from now on the camera's three functions (TOUR) are the game's own, not answered
  entrance x y z     the stage's first entrance is there: a made-up stage with nothing else (none: no stage)
  fields h v x y z ...   the actors are these alone: h 1 a map of the field, 2 one that is gone, 3 another kind, 4 one of the
                     map's number and another class, 0 none in its place; its +0x564 and its place. With nothing: the scene's own
  start              0x0029B9CC on the task
  wide part          0x004ACBFC
  camera             nothing: the camera's 0x98 bytes, as camera_tour.py tells them
  left n             n frames of the scene (its slot +0x64): after each, the checksum of the camera's bytes, and the state and
                     count of the scene's machine and the room's; then the camera's bytes
  put what v...      a word of the game's or of a stand-in: see _put

Each answers with the calls noted, then the state of the engine, the task, its camera, logo and room, the render singleton's
bytes, the save data and what a save is handed out to, the screens and their holders' animations; at a stop, the same.
"""
import pathlib
import re
import struct
import zlib

import arm_original
import block_compare
import camera_tour
import play_camera_read
import startup_file_button
import startup_file_choice
import startup_file_info
import startup_file_way
import startup_scene

OPS = ('rtitle',)
AT = arm_original.HEAP + 0x1E8000   # clear of the other modules' areas
SIZE = 0x3000
CODE, LOGO_VT, PATH, PASS, PASS_VT, EVENT, PLAY = (
    AT + 0x100, AT + 0x200, AT + 0x280, AT + 0x300, AT + 0x320, AT + 0x340, AT + 0x380)
PART, ORDER, OTHER, PLAYING = AT + 0x500, AT + 0x600, AT + 0xA00, AT + 0xE00
KINDS, KIND = arm_original.HEAP + 0x1D8000, 0x16C   # the object at 0x0070C8E0: 0x40 kinds from +0x44
LOGO_SETUP, LOGO_STEP, MADE_NODE, EXITED = (CODE + 0x10 * i for i in range(4))
LOGGER = AT + 0x3C0   # 0x40 bytes: a logger with nothing to tell
LIST_ENTER, LIST_EXIT = (CODE + 0x10 * i for i in range(6, 8))
FACTORY, CHANGE, GONE, GIVE, SET, HAND, DROP = (0x00688340, 0x00661C18, 0x0029D990, 0x004C3DF4, 0x004C38B0, 0x004C3A70,
                                                0x0012E60C)
FINISH, END, MAKE_NODE, MIDDLE_ENTER, MIDDLE_SCENE = (0x001B6B38, 0x00231340, 0x004B9A10, 0x001E3134,
                                                               0x001E3168)
MAKE_SCREENS = 0x002DFDA8
# The title's three screens: their constructors and sizes, and their nodes' vtables.
TITLE_SCREENS = ((0x00487038, 0x8C), (0x00489264, 0x88), (0x00486EE8, 0x8C))
TITLE_NODES = (0x006F4070, 0x006F4328, 0x006F400C, 0x006F1CE0)
GET_RESOURCE, RING = 0x626C7974, 0x0070B898
NAME = AT + 0x2000   # a file's name, for the ring
LINK, PLAYER, PLACE, AREAS, AREA_PTRS, AREA_OBJECTS = (AT + 0x2100, AT + 0x2140, AT + 0x2600, AT + 0x2640, AT + 0x2700, AT + 0x2740)
(CHANGE_ROOM, GIVE_EVENTS, COVER, COVER_FRAME, COVER_GONE, GRAB, FADE_AWAY, PUT_LINK, LISTEN, ROOM_LISTS) = (
    0x0066BD18, 0x0029C430, 0x0036720C, 0x00367328, 0x0036746C, 0x0012E708, 0x0012E794, 0x001DBE44, 0x004CDA94, 0x005CAAD4)
MAKE_ROOM, FLAG_BIT, RESTART, LET_GO = 0x0029C760, 0x00120B44, 0x00122670, 0x0010F1F8
LINK_PTR, LIGHTS, RANDOM = 0x0070FB60, 0x0070BB18, 0x00715388
TAKE_ORDER, FRAME, NEW, MAKE_LOCK, MAKE_TREE_NODE, ATTACH_CHILD = (0x0051C84C, 0x0012E878, 0x0010BAB4, 0x0010B830, 0x001096AC,
                                                                  0x00490A18)
# 'attach': each node's lock (0, 1, or 2 none) and the node it is put under, in order: a tree of six put under another
# lock's node; then two with no lock.
ATTACHED = ((0, None), (0, 0), (0, 0), (0, 0), (0, 1), (0, 1), (0, 2), (1, None), (1, 7), (2, None), (2, 9))
ENGINE, SMALL, RENDER, SAVE, INPUT, UI, FADERS, HOLDER = (0x00712468, 0x00712588, 0x0070B960, 0x00711DE8, 0x007124F0,
                                                          0x0070B800, 0x00712450, 0x007142B0)
WORLD_PTR, A500, STREET, EFFECTS = 0x00709DF8, 0x0070A500, 0x00709EC0, 0x0070A518
LIVE_PTR, PART_PTR, ORDER_PTR, OTHER_PTR, PLAYING_PTR, KINDS_PTR = (0x0070B728, 0x00711010, 0x007142C8, 0x0070D858,
                                                                    0x00709F30, 0x0070C8E0)
BUDGET = 400_000_000
# The file select's screen with no port: its constructor makes a plain node.
PLAIN = 0x006EB32C
SCREENS = (0x00475CC4,)
LIST, LIST_SIZE, LOAD_LAYOUT = 0x0045BB5C, 0x238, 0x0016739C
LIST_HIDE = 0x0045B640
CALLS = (0x004EFB10, 0x004EF418, 0x0025FCB4, 0x0025F9FC,
         0x006600C4, 0x0029B9CC, 0x00122C78, 0x00122E08, 0x0029CC88, 0x00320DB0)
LEAVES_UNSET = (0x004C8C3C, 0x004EEFA0)   # the links read, then the world made, in the task's heap
MAKE_RACE = 0x00172828
TOUR = (0x0029B9CC, 0x00122C78, 0x00122E08)   # the camera's, which have a port: answered until 'real'
# What ours stops at when nothing answers (notPorted): the original is stopped there too (startup_run.NOT_PORTED).
LIST_H = pathlib.Path(__file__).resolve().parents[2] / 'src/game/common/file_select_list.h'
HANDLERS = [int(a, 16) for pair in re.findall(r'X\(\w+, +(0x\w+), +(0x\w+)\)', LIST_H.read_text()) for a in pair]
NOT_PORTED = [a for a in CALLS if a not in TOUR + (startup_file_way.FILE_SELECT,)] + list(SCREENS) + [LIST_HIDE] + [
    a for a in HANDLERS if a not in startup_file_way.PORTED] + startup_file_button.NOT_PORTED + startup_file_way.NOT_PORTED + [
    0x002DFC88, 0x001DBCBC, 0x004C6A78]
CHANGE_LIST = 0x0066D544
ANSWERED = startup_file_button.PARTS + (startup_file_way.PRESS,)   # by the files' own modules
EMPTY_TEXT = 0x001680F8   # the text of a box filled later, which its constructor copies by the box's room
LIST_NAMES = 0x0058FC28   # the static initializer that makes the list's names (0x00713968, 0x0079C3E4 and 0x0079C414)
SHADOWS = 0x0019CDBC
# The made-up stage and actors of 'entrance' and 'fields'.
STAGE, ENTRANCE, FIELD_AT = arm_original.HEAP + 0x37E000, 0xE3C, arm_original.HEAP + 0x37E040   # after camera_tour.py's
FIELD_VT, OTHER_VT, NEVER, FIELD_PROFILE, OTHER_PROFILE, FIELD_TABLE = (FIELD_AT + 0x40 * i for i in range(6))
FIELDS, FIELD_SIZE, FIELD_KIND, IS_FIELD, ACTORS_PTR = STAGE + 0x200, 0x568, 0x15B, 0x00584FD0, 0x00706E20


class TitleOps:
    def __init__(self, render):
        self.r, self.o = render, render.orig
        self.title, self.making, self.log, self.plays, self.nodes = 0, 0, '', 0, []
        self.reached, self.stops, self.own_pass, self.areas = False, False, False, False
        self.world, self.live = 0, 0   # the scene's, once it is made, and its events
        self.buttons = startup_file_button.FileButtonOps(self)
        self.choices = startup_file_choice.FileChoiceOps(self)
        self.infos = startup_file_info.FileInfoOps(self)
        self.way = startup_file_way.FileWayOps(self)
        self.logger, self.left = LOGGER, EXITED
        self.real, self.table = False, None

    def b(self, a):
        return self.o.o.read(a, 1)[0]

    def h(self, a):
        return struct.unpack('<H', self.o.o.read(a, 2))[0]

    def byte(self, a, v):
        self.o.o.write(a, bytes([v & 0xFF]))

    def note(self, at, *args):
        self.log += ';%x' % at + ''.join(',%x' % (int(a) & 0xFFFFFFFF) for a in args)

    def crc(self, a, n):
        return zlib.crc32(self.o.o.read(a, n))

    # --- the functions with no port ---
    def _past_empty(self, made):
        """A box filled later: past its empty text the original's buffer has the code after it, ours zeros (FIX (A))."""
        o = self.o
        code = bytes(o.o.read(EMPTY_TEXT, 0x202))
        for at, size in made:
            got = bytes(o.o.read(at, min(size, len(code))))
            if len(got) >= 16 and got[:16] == code[:16]:
                n = next((i for i in range(16, len(got)) if got[i] != code[i]), len(got))
                o.o.write(at + 2, bytes(n - 2))

    def _answer(self, uc, pc, size, user):
        from unicorn import arm_const as A
        if self.real and pc in TOUR:
            return
        o, u, t = self.o, self.o.u32, self.title or self.making
        r = [uc.reg_read(getattr(A, 'UC_ARM_REG_R%d' % i)) for i in range(4)]
        to, answer = uc.reg_read(A.UC_ARM_REG_LR), 0
        world = u(WORLD_PTR)
        if pc in ANSWERED and pc not in o.until or pc == startup_file_way.FILE_SELECT and self.way.real:   # a stop again; the game's own
            return
        if pc in LEAVES_UNSET:   # not answered: what an object leaves unset reads 0, as ours prints it
            return o.world._clear_free(u(t + 0x44))
        if self.way.answers(pc, r):
            pass
        elif pc == 0x004EFB10:
            self.note(pc, r[0] == world)
        elif pc == 0x004EF418:
            self.note(pc, r[0] == world, r[1] == t + 0xE0, r[2], r[3])
            answer = self.reached
        elif pc == 0x0025FCB4:
            self.note(pc, r[0])
            o.o.write(r[0], bytes(0x198))
            o.put(r[0], LOGO_VT)
            answer = r[0]
        elif pc == 0x0025F9FC:
            self.note(pc, r[0] == u(t + 0xEC), r[1])
        elif pc == 0x006600C4:
            self.note(pc, r[0] == u(t + 0xEC) + 0x48, r[1] & 0xFF)
            self.byte(r[0] + 4, r[1])
        elif pc == 0x0029B9CC:
            self.note(pc, r[0] == t)
        elif pc == 0x00122C78:
            self.note(pc, r[0] == u(t + 0xF4), u(r[0] + 0x90))
        elif pc == 0x00122E08:
            self.note(pc, r[0] == u(t + 0xF4))
        elif pc == 0x0029CC88:
            self.note(pc, r[0] == t)
        elif pc == 0x00320DB0:
            self.note(pc, r[0] - u(u(SAVE) + 0x14))
        elif pc in startup_file_button.PARTS:
            self.buttons.answer(pc, r)
        elif pc in (LIST_ENTER, LIST_EXIT):
            m, head = self._machine(0), self._machine(1)
            if pc == LIST_ENTER:
                self.note(5, self.b(m + 4), self.b(m + 5), u(m), self.b(head + 4), self.b(head + 5), u(head))
            else:
                self.note(6, self.b(m + 4), r[1])
        elif pc == SHADOWS:
            if r[0] != PASS and not self.own_pass:   # another manager's: ours stops there
                return
            self.note(pc, r[1] - u(u(SAVE) + 0x14))
        elif pc == LOGO_SETUP:
            self.note(1, r[1] != 0)
        elif pc == LOGO_STEP:
            self.note(2, self.b(r[0] + 0x4C))
        elif pc == EXITED:
            whose = [] if u(r[0]) in startup_file_choice.NODES + (startup_file_button.BUTTON_NODE,) else [r[0] in (t, u(t + 0x138))]
            self.note(4, *whose, r[1] & 0xFF)
        elif pc in SCREENS:   # the node's own constructor, then what makes it the screen's (MADE_NODE)
            self.note(pc, r[0])
            self.back = to, pc
            uc.reg_write(A.UC_ARM_REG_R1, 0)
            uc.reg_write(A.UC_ARM_REG_LR, MADE_NODE)
            uc.reg_write(A.UC_ARM_REG_PC, MAKE_NODE)
            return
        elif pc == MADE_NODE:
            to, screen = self.back
            holders = self.r.anim.holders
            n = answer = r[0]
            o.put(n, PLAIN)
            if len(holders) > 1:
                o.put(n + 0x1C, holders[1])
            for at in (0x20, 0x2C):
                o.o.write(n + at, struct.pack('<HHfI', 0, self.plays, 0.0, holders[0] if holders else 0))
                self.plays += 1
        uc.reg_write(A.UC_ARM_REG_R0, int(answer) & 0xFFFFFFFF)
        uc.reg_write(A.UC_ARM_REG_PC, to)

    def _made_for(self, uc, pc, size, user):
        """The task the room behind is being made for: the task manager's own, when that is who makes it."""
        from unicorn import arm_const as A
        self.making = uc.reg_read(A.UC_ARM_REG_R1)

    def _on(self):
        from unicorn import UC_HOOK_CODE
        o = self.o
        o.o.write(AT, bytes(SIZE))
        o.rom.prepares = self.r._tm()
        o.call(LIST_NAMES, [])
        o.call(startup_file_button.FRAME_NAMES, [])
        o.call(startup_file_info.NAMES, [])
        if not self.b(0x0079B878 + 0xA):
            o.call(ROOM_LISTS, [])   # the rooms picked from, as the 3DS writes them before main
        o.put(LINK + 0x10, PLAYER)
        o.put(LINK_PTR, LINK)
        for a in (LOGO_SETUP, LOGO_STEP, MADE_NODE, EXITED, LIST_ENTER, LIST_EXIT):
            o.put(a, 0xE12FFF1E)
        o.put(LOGO_VT + 0x5C, LOGO_SETUP)
        o.put(LOGO_VT + 0x60, LOGO_STEP)
        o.call(MAKE_RACE, [OTHER])
        o.world.answer(PART, ORDER)
        o.life.name_profiles()
        for a in play_camera_read.INITIALIZERS:   # the words the play camera reads
            o.call(a, [])
        o.uc.hook_add(UC_HOOK_CODE, self._made_for, None, MAKE_ROOM, MAKE_ROOM)
        for a in CALLS + SCREENS + ANSWERED + (LOGO_SETUP, LOGO_STEP, MADE_NODE, EXITED,
                                              LIST_ENTER, LIST_EXIT, SHADOWS):
            if a != SHADOWS:
                o.until.add(a)   # answered below, not a stop
            o.uc.hook_add(UC_HOOK_CODE, self._answer, None, a, a)
        for a in LEAVES_UNSET:
            o.uc.hook_add(UC_HOOK_CODE, self._answer, None, a, a)

    def _list(self):
        return self.o.u32(self.o.u32(HOLDER) + 0x24)

    def _machine(self, which):
        return self._list() + (0x1A0 if which else 0x17C)

    def _walk(self, which):
        """Every change from every state to every state of the list's machine, its handlers there taken by stubs."""
        o, u = self.o, self.o.u32
        m = self._machine(which)
        n = self.b(m + 6)
        tables = ((u(m + 0x18), LIST_ENTER), (u(m + 0x20), LIST_EXIT))
        was = [o.o.read(t, 8 * n) for t, _ in tables]
        for (t, stub), old in zip(tables, was):
            for i in range(n):
                if any(old[8 * i:8 * i + 8]):
                    o.o.write(t + 8 * i, struct.pack('<2I', stub, 0))
        for src in range(-1, n):
            for to in range(n):
                self.byte(m + 4, src)
                o.put(m, src + 7)
                self._run(lambda: o.call(CHANGE_LIST, [m, to], budget=BUDGET))
                self.note(7, self.b(m + 4), self.b(m + 5), u(m))
        for (t, _), old in zip(tables, was):
            o.o.write(t, old)
    def _frame(self, cover):
        got = self.o.call(COVER_FRAME, [cover], budget=BUDGET)
        self.log += ';%x' % (got & 0xFF)

    def _unheard(self, listener):
        """The listener out of the event it is in."""
        o = self.o
        event = o.u32(listener + 0x1C)
        if self.b(listener + 0x38) and event:
            o.call(LET_GO, [listener + 0x10])
            o.put(event + 8, o.u32(event + 8) - 1)
            o.put(listener + 0x1C, 0)
        self.byte(listener + 0x38, 0)

    def _place_in(self, head, node):
        """The place of a node in a list, from the front; -1 (as 32 bits) when it is not there."""
        n, i = self.o.u32(head + 4), 0
        while n != head:
            if n == node:
                return i
            n, i = self.o.u32(n + 4), i + 1
        return 0xFFFFFFFF

    # --- the state ---
    def _play(self, at):
        o = self.o
        return '/%x,%x,%x,%x' % (self.h(at), self.h(at + 2), o.u32(at + 4), o.u32(at + 8))

    def _node(self, n):
        u = self.o.u32
        if not n:
            return '-'
        out = '%x,%x,%x,%x,%x' % (n, self.b(n + 0xC), self.b(n + 0xD), self.b(n + 0xE), u(n + 0x68))
        out += self._play(n + 0x20) + self._play(n + 0x2C)
        kind = u(n)
        if kind in (0x006F400C, 0x006F4070):
            out += self._play(n + 0x74) + self._play(n + 0x80)
        if kind == 0x006F4328:
            out += self._play(n + 0x74) + '/%x,%x' % (u(n + 0x80), self.b(n + 0x84))
        if kind == 0x006F1CE0:
            out += self._play(n + 0x74)
        return out

    def _link_files(self):
        """The files of the first pool of the object at 0x0070A500."""
        u = self.o.u32
        return u(u(u(A500) + 0x10) + 0x2C) if u(A500) and u(u(A500) + 0x10) else 0

    def _screens(self):
        f = self.o.u32(HOLDER)
        return [self.o.u32(f + a) for a in (0x14, 0x18, 0x1C, 0x20, 0x24, 0x28, 0x2C)] if f else []

    def line(self):
        u, b, h = self.o.u32, self.b, self.h
        out, self.log = self.log, ''
        if self.o.world.log:
            out, self.o.world.log = out + '|w' + ' '.join(self.o.world.log), []
        add = lambda *v: ''.join(',%x' % w for w in v)
        e, t = u(ENGINE), self.title
        out += '|e' + add(b(e + 0x20), b(e + 0x25), b(u(SMALL) + 0x16))
        if t:
            out += '|t' + add(u(t + 0xBC), b(t + 0xC0), b(t + 0xC1), b(t + 0xE0), u(t + 0xE4), h(t + 0xE8), b(t + 0xEA), u(t + 0x13C),
                              b(t + 0xF0), b(t + 0x140), b(t + 0x141), h(t + 0x142), b(t + 0x144), b(t + 0x145), b(t + 0x150),
                              u(t + 0xF8) != 0)
            c, l, r = u(t + 0xF4), u(t + 0xEC), u(t + 0x138)
            if c:
                out += add(u(c + 0x90), b(c + 0x94), b(c + 0x95))
            if l:
                out += add(b(l + 0x4C), b(l + 0x194), b(l + 0x195))
            if r:
                size, first, count = (u(r + a) for a in (0x2C, 0x30, 0x34))
                out += '|r' + add(u(r + 4), b(r + 8), b(r + 9), b(r + 0xE8), b(r + 0xE9), size, first, count, h(r + 0xC0), h(r + 0xC2),
                                  h(r + 0xC4), b(r + 0xC6), b(r + 0xC7), u(r + 0xC8), u(r + 0xCC), *(u(r + 0xD0 + 4 * i) for i in range(4)))
                for i in range(min(count, 10)):
                    a = u(r + 0x28) + 12 * ((first + i) - (size if first + i >= size else 0))
                    out += add(b(a), u(a + 4), h(a + 8), b(a + 0xA))
                if u(FADERS):
                    out += add(u(u(FADERS) + 0x54), self._place_in(u(FADERS) + 0x4C, r + 0xE0))
                    black = u(u(FADERS) + 0x24)   # the black fader: its last steps, and the times it is made ready with
                    if black:
                        out += add(*(u(black + a) for a in (0x1D8, 0x1DC, 0x1E0, 0x1FC, 0x200, 0x204)))
            if c:
                out += add(u(c) != 0, u(c + 0x8C))
            out += add(b(t + 0x134), u(EVENT + 8) if u(EVENT) else 0)
        if u(LINK_PTR) and u(LINK + 0x10):
            out += '|l' + add(*(u(PLAYER + a) for a in (0x368, 0x36C, 0x370, 0x3D0, 0x3D4, 0x3D8, 0x3E8)))
            if self.areas:
                out += add(*(u(AREA_OBJECTS + 0xA4 * i + 0x58 + 4 * k) for i in range(6) for k in range(3)))
        out += add(b(e + 0x1138), u(e + 0x113C), h(e + 0x1140), b(e + 0x1142))
        r = u(RENDER)
        if r:
            out += '|r' + add(b(r + 0x2C1B), b(r + 0x2C1F), u(r + 0x1870))
        s = u(SAVE)
        if s:
            out += '|s' + add(u(s + 0x9BC), *(b(s + 0x9B8 + i) for i in range(4)), u(s + 0x9C8), self.crc(s + 0x18, 0x800))
            if u(s + 0x14):
                out += add(self.crc(u(s + 0x14), 0x40))
        o = u(EFFECTS)
        if o:
            table = u(u(o + 0x10) + 0xC) if u(o + 0x2C) else 0
            out += '|h' + ''.join(add(u(u(o + 0x30) + 8 * i + 4) != 0, u(table + 4 * i) != 0) for i in range(u(o + 0x2C)))
        files = self._link_files()
        if files:
            out += '|b' + add(*(u(u(files + 8) + 4 * i) != 0 for i in range(u(files + 4))))
        o = u(LIVE_PTR)
        if o:
            out += '|f' + add(self.crc(o + 0x48, 0x80), u(o + 0x40))
        o = u(ORDER_PTR)
        if o:
            out += '|o' + add(self.crc(o + 0x136, 0x200))
        o = u(OTHER_PTR)
        if o:
            out += '|d' + add(self.crc(o + 0x10, 0x60), u(o + 0x2B4))
        o = u(KINDS_PTR)
        if o:
            out += '|k'
            kind = b(self.world + 0x18) if self.world else 0xFF
            if kind < 0x40:
                k = o + 0x44 + KIND * kind
                out += add(u(k), self.crc(k + 0x11C, 0x50))
            if u(o + 0x40):
                out += add(self.crc(u(o + 0x40) + 0x11C, 0x50))
        out += ''.join('|n' + self._node(n) for n in self._screens())
        ui = u(UI)
        if ui and u(ui + 0x1434):
            c = u(ui + 0x1434)
            out += '|c%x,%x,%x' % (b(c + 0xD), b(c + 0xE), b(c + 0x8E))
        return out + self._holders()

    def _holders(self):
        """The animations' holders, then those of the title's three screens and the frame."""
        u, anim = self.o.u32, self.r.anim
        made = anim.holders
        anim.holders = made + [u(n + 0x1C) for n in self._screens() if n and u(n) in TITLE_NODES and u(n + 0x1C)]
        order = anim._state()[0]
        anim.holders = made
        return order

    def _put(self, w):
        o, u, t = self.o, self.o.u32, self.title
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        what, v = w[0], x(1)
        if what in ('trig', 'touch'):   # the fourth wrapper's buttons just pressed; its touch flags
            o.put(u(INPUT) + (0x4D0 if what == 'trig' else 0x4DC), v)
        elif what == 'm25':
            self.byte(u(ENGINE) + 0x25, v)
        elif what == 'm22':   # the next scene asked for pauses the current one
            self.byte(u(ENGINE) + 0x22, v)
        elif what == 'cur':   # the engine's current scene: this one, or none
            o.put(u(ENGINE) + 0x28, t if v else 0)
        elif what == 'logo':   # its state, +0x194 and +0x195
            l = u(t + 0xEC)
            for a, i in ((0x4C, 1), (0x194, 2), (0x195, 3)):
                self.byte(l + a, x(i))
        elif what == 'quiet':   # a logger with nothing to tell (0x00352210 returns at once): the scene's (1), the room's (2)
            o.put(t + 0xCC, LOGGER if v & 1 else 0)
            o.put(u(t + 0x138) + 0x14, LOGGER if v & 2 else 0)
        elif what == 'fast':   # the room's +0xE8
            self.byte(u(t + 0x138) + 0xE8, v)
        elif what == 'path':   # the camera's path: how long (none: ffffffff), and how far along it is
            o.put(PATH + 8, v)
            o.put(u(t + 0xF4), 0 if v == 0xFFFFFFFF else PATH)
            o.put(u(t + 0xF4) + 0x8C, x(2))
        elif what == 'seed':
            s, state = v, []
            for i in range(4):   # as 0x0049BB30 makes the four words of a seed
                s = (0x6C078965 * (s ^ s >> 30) + i + 1) & 0xFFFFFFFF
                state.append(s)
            o.o.write(u(RANDOM), struct.pack('<4I', *state))
        elif what == 'busy':   # the world on its way to another room (+0x60), and what turns a scene down with it (+0x61)
            self.byte(self.world + 0x60, v)
            self.byte(self.world + 0x61, x(2))
        elif what == 'kind':   # the map's current kind, as the world's loader leaves it
            o.put(u(KINDS_PTR) + 0x40, u(KINDS_PTR) + 0x44 + KIND * v)
        elif what == 'at':   # the room shown
            self.byte(t + 0xE0, v)
            o.put(t + 0xE4, x(2))
        elif what == 'slot':
            o.put(t + 0x13C, v)
        elif what == 'story':   # the event flag v of the chosen save: x(2)
            bit = o.call(FLAG_BIT, [v], budget=BUDGET)
            at = u(SAVE) + 0x9CC + 0x1604 * u(t + 0x13C) + 0x40 + (bit >> 3)
            self.byte(at, self.b(at) & ~(1 << (bit & 7)) | (1 << (bit & 7) if x(2) else 0))
        elif what == 'shown':   # the ring: its first and count, then each room
            r = u(t + 0x138)
            size = u(r + 0x2C)
            o.o.write(r + 0x30, struct.pack('<2I', v, x(2)))
            for i in range(x(2)):
                a = u(r + 0x28) + 12 * ((v + i) - (size if v + i >= size else 0))
                self.byte(a, x(3 + 2 * i))
                o.put(a + 4, x(4 + 2 * i))
        elif what == 'coverat':   # its frames left of coming in, holding and going, and whether it is held
            r = u(t + 0x138)
            o.o.write(r + 0xC0, struct.pack('<3HB', v, x(2), x(3), x(4)))
        elif what == 'link':   # 0 no object, 1 it and the Player, 2 it alone
            o.put(LINK + 0x10, PLAYER if v == 1 else 0)
            o.put(LINK_PTR, LINK if v else 0)
        elif what == 'areas':   # n areas: the first with both its places' objects, then the second's, then the first's alone
            self.areas = True
            o.o.write(AREAS, bytes(3 * 0x38))
            for i in range(3):
                o.put(AREA_PTRS + 4 * i, AREAS + 0x38 * i)
                for k in range(2):
                    at = AREA_OBJECTS + 0xA4 * (2 * i + k)
                    if (i, k) not in ((1, 0), (2, 1)):
                        o.put(AREAS + 0x38 * i + 0x20 + 4 * k, at)
                    single = lambda f: struct.unpack('<f', struct.pack('<f', f))[0]
                    o.o.write(at + 0x7C, struct.pack('<f', single(4.8) + i))
                    o.o.write(at + 0x94, struct.pack('<3f', 0.25 * (i + 1), -0.7, single(single(0.1) + k)))
            o.put(u(LIGHTS) + 0x98, AREA_PTRS)
            o.put(u(LIGHTS) + 0x90, v)
        elif what == 'heard':   # the listener said to be in a list (v), and in the event (v2)
            l = t + 0xFC
            self._unheard(l)
            o.o.write(EVENT, struct.pack('<3I', EVENT, EVENT, 0))
            if x(2):
                o.o.write(EVENT, struct.pack('<3I', l + 0x10, l + 0x10, 1))
                o.o.write(l + 0x10, struct.pack('<4I', EVENT, EVENT, l, EVENT))
            self.byte(l + 0x38, v)
        elif what == 'reach':
            self.reached = bool(v)
        elif what == 'here':    # the world there or not, its room's kind
            self.byte(self.world + 0x18, x(2))
            o.put(WORLD_PTR, self.world if v else 0)
        elif what == 'm144':
            self.byte(t + 0x144, v)
        elif what == 'step':
            self.byte(t + 0xF0, v)
        elif what == 'stage':
            o.put(self._screens()[1] + 0x80, v)
        elif what == 'state':
            n = self._screens()[v]
            self.byte(n + 0xD, x(2))
            self.byte(n + 0xE, x(3))
        elif what == 'capture':
            c = u(u(UI) + 0x1434)
            self.byte(c + 0xD, v)
            self.byte(c + 0xE, x(2))
            o.put(c + 0x18, u(c + 0x18) & ~1 | (not x(3)))
        elif what == 'flags':
            r = u(RENDER)
            self.byte(r + 0x2C1B, v)
            self.byte(r + 0x2C1F, x(2))
            o.put(r + 0x1870, x(3))
        elif what == 'objects':
            for i, (p, at) in enumerate(((LIVE_PTR, self.live), (PART_PTR, PART), (ORDER_PTR, ORDER), (OTHER_PTR, OTHER),
                                         (PLAYING_PTR, PLAYING))):
                o.put(p, at if v >> i & 1 else 0)
        elif what == 'maps':
            if v != 0xFFFFFFFF:
                o.o.write(KINDS, bytes(0x44 + 0x40 * KIND))
                for i in range(0x40):
                    o.put(KINDS + 0x44 + KIND * i, v)
                o.put(KINDS + 0x40, KINDS + 0x44)
            o.put(KINDS_PTR, 0 if v == 0xFFFFFFFF else KINDS)
        elif what == 'lose':
            o.put((FADERS, INPUT, RENDER, HOLDER, t + 0xF4, t + 0x138, u(UI) + 0x1434, UI, t + 0xEC, SAVE, u(FADERS) + 0x18, WORLD_PTR,
                   LIVE_PTR, LIGHTS, RANDOM, u(t + 0x138) if v == 0xF else 0)[v], 0)
        else:
            raise ValueError(what)

    def _camera(self):
        """The camera's words, its animation as where it is in its file."""
        u, t = self.o.u32, self.title
        return camera_tour.words(self.o, u(t + 0xF4), u(u(u(t + 0xF8) + 0xC4) + 0x30))

    def _fields(self, w):
        o, u = self.o, self.o.u32
        actors = u(ACTORS_PTR)
        if self.table is None:
            self.table = u(actors + 0x3DBC0), u(actors + 0x3DBC8)
        if not w:
            o.put(actors + 0x3DBC0, self.table[0])
            o.put(actors + 0x3DBC8, self.table[1])
            return
        o.put(FIELD_VT, IS_FIELD)
        o.put(OTHER_VT, NEVER)
        o.o.write(NEVER, struct.pack('<2I', 0xE3A00000, 0xE12FFF1E))   # mov r0, #0; bx lr
        o.put(FIELD_PROFILE + 8, FIELD_KIND)
        o.put(OTHER_PROFILE + 8, FIELD_KIND + 1)
        o.uc.ctl_flush_tb()
        n = len(w) // 5
        for i in range(n):
            how, first, *place = (int(v, 16) for v in w[5 * i:5 * i + 5])
            a = FIELDS + FIELD_SIZE * i
            o.o.write(a, bytes(FIELD_SIZE))
            o.put(a, OTHER_VT if how == 4 else FIELD_VT)
            o.put(a + 0x2D0, OTHER_PROFILE if how == 3 else FIELD_PROFILE)
            self.byte(a + 0x2D7, how == 2)
            self.byte(a + 0x564, first)
            o.o.write(a + 0x3D0, struct.pack('<3I', *place))
            o.put(FIELD_TABLE + 4 * i, a if how else 0)
        o.put(actors + 0x3DBC0, FIELD_TABLE)
        o.put(actors + 0x3DBC8, FIELD_TABLE + 4 * n)

    def op(self, words):
        o, u, t = self.o, self.o.u32, self.title
        verb, w = words[0], words[1:]
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        none = ([], False)
        if verb == 'on':
            self._on()
            return (self.line(),) + none
        if verb == 'clear':
            o.o.write(u(SAVE) + 0x18, bytes(0x800))   # left as the heap had them until a save is handed out
            return (self.line(),) + none
        if verb == 'pass':
            o.put(PASS, PASS_VT)
            o.put(PASS_VT, SHADOWS)
            if x(0) == 2:
                self.own_pass = True
            else:
                o.put(STREET, PASS if x(0) else 0)
            (o.until.add if x(0) else o.until.discard)(SHADOWS)   # answered, or the stop it is
            return (self.line(),) + none
        if verb in ('real', 'entrance', 'fields'):
            if verb == 'real':
                self.real = True
            elif verb == 'fields':
                self._fields(w)
            else:
                o.put(u(KINDS_PTR) + 0x38, 0 if w[0] == 'none' else STAGE - ENTRANCE)
                if w[0] != 'none':
                    o.o.write(STAGE, struct.pack('<3I', x(0), x(1), x(2)))
            return ('-',) + none
        if verb == 'wide':
            return ('%x' % o.call(0x004ACBFC, [x(0)]),) + none
        if verb == 'camera':
            return (','.join('%x' % v for v in self._camera()),) + none
        if verb == 'put':
            self._put(w)
            return ('-',) + none
        if verb == 'make':
            def call():
                self.making = 0
                o.o.write(startup_scene.MAKE, struct.pack('<6I', self.r.heap, 0, 0, 0, 0, 0))
                o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, self.r._tm(), 0x1234))
                return o.call(FACTORY, [startup_scene.CTX], budget=BUDGET)
            got, made = self._run(call)
            self.title = got
            if got and u(got + 0x138):   # the bytes between the members of the room copied into the ring: whatever lay there
                shown = u(got + 0x138) + 0x38
                self.r.watch.written.difference_update((shown + 1, shown + 2, shown + 3, shown + 0xB))
            o.bl = block_compare.blocks_line(o.o, self.r.watch, made)
            return ('%x' % got + self.line(),) + none
        if verb == 'take':
            self.title = t = self.making
            self.world, self.live = u(WORLD_PTR), u(LIVE_PTR)
            return ('%x,%x,%x' % (t, self.b(t + 0x60), self.b(t + 0xC0)) + self.line(),) + none
        if verb == 'slot':
            at = x(0)
            had = u(HOLDER)
            run = self._reading if at in (0x28, 0x6C) else self._run
            got, made = run(lambda: o.call(u(u(t) + at), [t, x(1)], budget=BUDGET))
            if at == 0x28:
                self.world, self.live = u(WORLD_PTR), u(LIVE_PTR)
            if at in (0x10, 0x18):
                self.log += ';%x' % u(t + 0x6C + 0x44)
            if at == 0x50:
                self.log += ';%x' % (got == t + 0x6C)
            if at in (0x28, 0x6C) and not had:   # the holder of the screens, the list and the frame, and all they made
                first, after = u(u(HOLDER) + 0x24), u(u(HOLDER) + 0x2C)
                self._past_empty(made)
                o.bl = self.r._line([p for p in made if p[0] == u(HOLDER) or first <= p[0] < after], [(HOLDER, 8)])
        elif verb == 'start':
            self._run(lambda: o.call(TOUR[0], [t], budget=BUDGET))
        elif verb == 'left':
            r = u(t + 0x138)
            for _ in range(x(0)):
                self._run(lambda: o.call(u(u(t) + 0x64), [t], budget=BUDGET))
                self.log += ';%x,%x,%x,%x,%x' % (zlib.crc32(struct.pack('<38I', *self._camera())), self.b(t + 0xC0), u(t + 0xBC),
                                                 self.b(r + 8), u(r + 4))
            self.log += '|a' + ','.join('%x' % v for v in self._camera())
        elif verb == 'middle':
            self._run(lambda: (o.call(MIDDLE_ENTER, [t]), o.call(MIDDLE_SCENE, [t])))
        elif verb == 'to':
            self._run(lambda: o.call(CHANGE, [t + 0xBC, x(0)], budget=BUDGET))
        elif verb in ('change', 'rchange'):
            how = w[2] if len(w) > 2 else ''
            machine, change = (t + 0xBC, CHANGE) if verb == 'change' else (u(t + 0x138) + 4, CHANGE_ROOM)
            enter, leave = u(machine + 0x18) + 8 * x(1), u(machine + 0x20) + 8 * x(0)
            was = o.o.read(enter, 8)
            self.byte(machine + 4, x(0))
            o.put(machine + 0x10, LOGGER if 'l' in how else 0)
            if 'n' in how:
                o.o.write(enter, bytes(8))
            if 'x' in how:
                o.o.write(leave, struct.pack('<2I', EXITED, 0))
            self._run(lambda: o.call(change, [machine, x(1)], budget=BUDGET))
            o.o.write(enter, was)
            if 'x' in how:
                o.o.write(leave, bytes(8))
        elif verb == 'rto':
            self._run(lambda: o.call(CHANGE_ROOM, [u(t + 0x138) + 4, x(0)], budget=BUDGET))
        elif verb == 'rexec':
            r = u(t + 0x138)
            o.put(r + 4, x(1))
            self._run(lambda: o.call(u(u(r + 0x20) + 8 * x(0)), [r], budget=BUDGET))
        elif verb == 'place':
            o.o.write(PLACE, struct.pack('<4I', x(0) & 0xFF, x(1), 0, 0))
            self._run(lambda: o.call(GIVE_EVENTS, [u(t + 0x138), PLACE], budget=BUDGET))
        elif verb == 'cover':
            self._run(lambda: o.call(COVER, [u(t + 0x138) + 0xB0, x(0), x(1), x(2), x(3), x(4), x(5)], budget=BUDGET))
        elif verb == 'coverframe':
            self._run(lambda: [self._frame(u(t + 0x138) + 0xB0) for _ in range(x(0))])
        elif verb == 'covergone':
            self._run(lambda: o.call(COVER_GONE, [u(t + 0x138) + 0xB0], budget=BUDGET))
            self.log += ';%x' % u(u(FADERS) + 0x54)
            o.put(t + 0x138, 0)
        elif verb in ('grab', 'fadeaway'):
            self._run(lambda: o.call(GRAB if verb == 'grab' else FADE_AWAY, [u(UI), x(0)], budget=BUDGET))
        elif verb == 'putlink':
            o.o.write(PLACE, struct.pack('<3I', x(0), x(1), x(2)))
            self._run(lambda: o.call(PUT_LINK, [u(LINK_PTR), PLACE, x(3)], budget=BUDGET))
        elif verb == 'again':
            self._run(lambda: o.call(RESTART, [u(t + 0xF4)], budget=BUDGET))
        elif verb == 'listen':
            self._run(lambda: o.call(LISTEN, [u(LIVE_PTR), t + 0xFC], budget=BUDGET))
        elif verb == 'exec':
            self._run(lambda: o.call(u(u(t + 0xD8) + 8 * x(0)), [t], budget=BUDGET))
        elif verb == 'event':
            d = t + 0xFC + 0x24
            self._run(lambda: o.call(u(u(d)), [d, 0], budget=BUDGET))
        elif verb == 'gone':
            l = t + 0xFC
            if x(0) != 3:
                self._unheard(l)
            o.o.write(EVENT, struct.pack('<3I', EVENT, EVENT, 0))
            if x(0) in (1, 2):
                o.o.write(EVENT, struct.pack('<3I', l + 0x10, l + 0x10, 1))
                o.o.write(l + 0x10, struct.pack('<4I', EVENT, EVENT, l, EVENT))
                self.byte(l + 0x38, 1)
            if x(0) == 2:   # said to be in one, with none
                o.o.write(EVENT, struct.pack('<3I', EVENT, EVENT, 0))
                o.put(l + 0x1C, 0)
            self.log += ';%x' % u(EVENT + 8)
            self._run(lambda: o.call(GONE, [t], budget=BUDGET))
            self.log += ';%x' % u(EVENT + 8)
            self.title = 0
        elif verb in ('give', 'hand'):
            got, _ = self._run(lambda: o.call(GIVE if verb == 'give' else HAND, [u(SAVE)], budget=BUDGET))
            self.log += ';%x' % (got & 0xFF)
        elif verb == 'set':
            self._run(lambda: o.call(SET, [u(SAVE), x(0)], budget=BUDGET))
        elif verb == 'screens':
            self._reading(lambda: o.call(MAKE_SCREENS, [u(HOLDER)], budget=BUDGET))
        elif verb == 'screen':
            ctor, size = (TITLE_SCREENS + ((LIST, LIST_SIZE), (startup_file_button.FRAME, 0x80), (startup_file_button.BUTTON, 0x104),
                                           (startup_file_info.MAKER, startup_file_info.SIZE)))[x(0)]
            got, made = self._reading(lambda: o.call(ctor, [o.call(NEW, [size]), x(1)], budget=BUDGET))
            self._past_empty(made)
            o.bl = block_compare.blocks_line(o.o, self.r.watch, made)
            return ('%x' % got + self.line(),) + none
        elif verb == 'rename':
            self._run(lambda: self._rename(*(bytes.fromhex(v).decode() for v in w)))
        elif verb == 'walk':
            self._walk(x(0))
        elif verb == 'lchange':
            m = self._machine(x(0))
            self.byte(m + 4, x(1))
            o.put(m + 0x10, LOGGER if x(3) else 0)
            self._run(lambda: o.call(CHANGE_LIST, [m, x(2)], budget=BUDGET))
        elif verb == 'lslot':
            n = self._list()
            self._run(lambda: o.call(u(u(n) + x(0)), [n, 0, 0], budget=BUDGET))
        elif verb == 'patch':
            self._run(lambda: self._patch(bytes.fromhex(w[0]).decode(), bytes.fromhex(w[1]).decode(), x(2)))
        elif verb == 'order':
            self._run(lambda: o.call(TAKE_ORDER, [u(ORDER_PTR), u(u(SAVE) + 0x14) + 0x360], budget=BUDGET))
        elif verb == 'frames':
            self._run(lambda: [o.call(FRAME, [u(UI)], budget=BUDGET) for _ in range(x(0))])
        elif verb == 'attach':
            def attach():
                locks = [o.call(NEW, [0x40]) for _ in range(2)] + [0]
                for l in locks[:2]:
                    o.call(MAKE_LOCK, [l])
                n = [o.call(NEW, [0x50]) for _ in ATTACHED]
                for a, (lock, _) in zip(n, ATTACHED):
                    o.call(MAKE_TREE_NODE, [a, locks[lock]])
                for a, (_, above) in zip(n, ATTACHED):
                    if above is not None:
                        o.call(ATTACH_CHILD, [n[above], a])
                o.call(ATTACH_CHILD, [n[7], n[0]])
                return n
            n, _ = self._run(attach)
            self.log += ''.join(';' + self.r._node(a) for a in n)
        elif verb == 'drop':
            self._run(lambda: o.call(DROP, [u(UI), x(0)], budget=BUDGET))
        elif verb == 'finish':
            n = self._screens()[x(0)]
            self.byte(n + 0xD, x(1))
            self.byte(n + 0xE, x(2))
            got, _ = self._run(lambda: o.call(FINISH, [n], budget=BUDGET))
            self.log += ';%x' % (got & 0xFF)
        elif verb == 'end':
            o.o.write(PLAY, struct.pack('<HHfI', x(0), x(1) & 0xFFFF, 0.0, self.r.anim.holders[x(2) - 1] if x(2) else 0))
            self._run(lambda: o.call(END, [PLAY], budget=BUDGET))
        elif not self.way.op(verb, w) and not self.infos.op(verb, w) and not self.buttons.op(verb, w) and not self.choices.op(verb, w):
            raise ValueError(verb)
        return (self.line(),) + none

    def _rename(self, layout, name, to):
        """The pane `name` of the loaded layout file, of whatever kind, given the name `to`."""
        o, u = self.o, self.o.u32
        ring = u(RING) + 0x54
        o.o.write(NAME, layout.encode() + b'.bflyt\0')
        at = o.call(u(u(ring) + 0xC), [ring, GET_RESOURCE, NAME, 0], budget=BUDGET)
        off = struct.unpack('<H', o.o.read(at + 6, 2))[0]
        for _ in range(struct.unpack('<H', o.o.read(at + 0x10, 2))[0]):
            s = at + off
            if (o.o.read(s, 4) in (b'pan1', b'txt1', b'pic1', b'wnd1', b'bnd1', b'prt1')
                    and o.o.read(s + 0xC, 0x18).split(b'\0')[0] == name.encode()):
                o.o.write(s + 0xC, to.encode().ljust(0x18, b'\0'))
                self.log += ';renamed'
                return
            off += u(s + 4)

    def _patch(self, layout, name, how):
        """The pane `name` of the loaded layout file, found through the ring as the game finds the file."""
        o, u = self.o, self.o.u32
        ring = u(RING) + 0x54
        o.o.write(NAME, layout.encode() + b'.bflyt\0')
        at = o.call(u(u(ring) + 0xC), [ring, GET_RESOURCE, NAME, 0], budget=BUDGET)
        off = struct.unpack('<H', o.o.read(at + 6, 2))[0]
        for _ in range(struct.unpack('<H', o.o.read(at + 0x10, 2))[0]):
            s = at + off
            if o.o.read(s, 4) == b'pan1' and o.o.read(s + 0xC, 0x18).split(b'\0')[0] == name.encode():
                if how == 0:
                    self.byte(s + 8, self.b(s + 8) & 0xFE)
                else:
                    self.byte(s + 0xC, ord('X'))
                self.log += ';patched'
                return
            off += u(s + 4)

    def _reading(self, call):
        """_run, with the game's files read where the save data's calls are answered: the layouts, the logo, the camera"""
        rom = self.o.rom
        was, rom.active = rom.active, True
        try:
            return self._run(call)
        finally:
            rom.active = was

    def _run(self, call):
        """`call` in the task's heap; at a stop, the line ours prints from its hook."""
        try:
            return self.r._in_heap(call)
        except Exception as e:
            if type(e).__name__ == 'Fault':
                self.o.stop_line = (str(e) + self.line(), '')
            raise
