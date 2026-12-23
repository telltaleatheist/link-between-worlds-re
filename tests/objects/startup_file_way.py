"""The file select's list coming in, standing still and answering (docs/file-select.md, "How the list comes in"), as verbs of
'rtitle' (startup_title.py); file_way_ops.h is our side. The three of a new file's name (0x0047FD30, 0x0047FE10 and 0x0019AC24)
have no port and are answered: each notes the file and the name, and the last marks the keyboard asked for, as the original does.
m is a machine of the list: 0 its screen's, 1 its headline's.

  wreal              the file select's frame (0x0029CC88) is the game's own from now on
  wunanswer k        0x0047FD30 (1), 0x0047FE10 (2) or 0x0019AC24 (3) is a stop again
  wcalc n            n calcs of the scene: its own (slot +0x64), then the interface's nodes (0x0012E878)
  wsteps n           n steps of the interface's nodes alone
  wpad v             the buttons just pressed on the controller the list listens to
  wcall k            one of CALLED, by itself: its answer when it has one
  wslot s            the list's slot at vtable offset s
  wmove i            0x00459A84 for file i
  wpress b v         0x004576CC for button b, with a sound (v 1) or not
  wtyped at text     the keyboard closed: a text (hex, 16-bit characters) typed, at bytes into the input's buffer; no text: canceled
  wkeys a b          the keyboard asked for (a) or not, and closed since (b) or not
  wto m s            machine m to state s with the list's own handlers
  wstate m s         machine m said to be in state s, nothing called
  wenter m s         state s's enter handler by itself; 'wexec m s' its frame's
  wleave             Wait's exit handler (0x0045737C) by itself
  wset a v           the list's member at a: a word, or a byte (BYTES); f8 0: its opening or closing animation is over
  whead text         the headline's label (hex; 0: the very name of the one about copying)
  wwait k v how      button k's waiting animation plays (v 1) or not; how n: it has no layout
  wplays v           start's animation as it is pressed plays (v 1) or not
  wback n s x        0x001B6C2C on screen n, its state s and next x; 'wnode k s x' only sets the list's button k's, 'wfile i s x'
                     its file i's
  wframe i f         0x00532C2C on a play of the list's animation i at the frame f (a float's bits); i 10000 or more: no layout
  wspeed i f         0x00532B54 on such a play, its animation's speed f
  wmark i            0x002937AC for file i: its hard mode's mark after
  wplace i f         0x0023194C on such a play, to the frame f (a whole number)
  wmenus n           the open menus made n; 'wpush k' 0x0016656C, 'wtop k' 0x005228A4 with the list's button k, 8 the list, 9f none;
                     'wtake a v' 0x00166C00 with v, the menus taking input (a) or not
  wlose k            without: 0 the open menus, 1 to 3 the headline's, file full's and delete's boxes, 4 the guide, 5 the messages, 6 the
                     list's root pane, 7 its layout, 8 its holder, 9 the second music machine, a the headline's window (a pane of
                     another name), b the same named as a pane of another kind, c its back button, d its last choice,
                     e the seven screens, with the list kept to call things on,
                     f its root pane, with the headline's window in its place, 10 start, 11 its first file's button, 12 what that shows,
                     13 the OK button, 14 and 15 the first and second pane of a copy (renamed), 16 what the second file's root
                     pane says it is under, 17 the screens' frame
  wquiet m           its machine m given a logger with nothing to tell
  wlabel text [f]    that label (hex) taken out of the list's message file, or of the file f (hex)
  wname i text       0x002939A4 for file i with a name (hex, 16-bit characters); no text: null; 'wempty i' an empty one, 'wlong i n' one of n characters
  wnamed i n text    0x00320D78 on file i's name: n characters of the text
  wflag i f v        the event flag f of file i
  wwindow x y b a    the headline's window's size (floats' bits), where it hangs from and its alpha
  wdraw how          the list's draw by itself, with the interface's first drawer: o one its draw info is not set up with, or as it is;
                     r: between its begin and end, the commands' length and CRC (one word more: its matrices as they are)
  wwhere             the list's place among the interface's nodes
  wplaying i v       the list's animation i playing (v 1) or not
  wfstate f s        file f's button's machine in state s, nothing entered
  wfplaying f w v    file f's button's animation (w 0), or its contents' of a change (w 1), playing or not
  wkey t r h         the buttons just pressed, let go and held on that controller
  wsave t r s        the save data with a Save thread (t 1) or none, its saves read (r), its status s (+0x9C0)
  wrand a b c d      the global random generator's state
  wstreet            without the StreetPass object (it has no receiver here; its box is startup_save_delete's)
  whold id           0x00587B7C with a sound's id and the first machine's record (the list itself gives it none)
  wcopy t f          0x004C3798 copying slot f to slot t by itself: its answer, then as 'wsaved'
  wtree              what is under each pane a file's button can hang under, and what each button says it is under
  wcount n           the frames the screen's machine has been in its state
  wprev s            the state the screen's machine says it was in before
  wframeat s x       the frame's state and next, nothing called
  wsaved             what the save data holds: the three slots, the common part, the dirty words, the current slot, the status
  wdelete i          0x004C3824 for slot i by itself: its answer, then as 'wsaved'
  wfilename i        0x00320DB0 on slot i's name, the name after
  wmessage text      the starting name's message written over (hex, 16-bit characters)
  wfirstname n c     without the message: the starting name the game keeps (0x007124F8) made n characters c
  wmusic name        0x005403CC for a name (hex)
  wrealname          a played file with no name is given one by the game's own code (0x00320DB0) from now on
  wstart             what the way to the main game writes: the save data's files and status, the scene's step and fader, the
                     two faders it may use and the loading icon's picture
  wwrite             0x004C3F88 by itself, its answer, then as 'wstart'
  wguard             sead's type information of a fader's class marked as set up already (0x007263CC; ours has none)
  wdrop [1]          0x002DFC88, the holder of the screens' disposer destroyed: the holder, its disposer, Lyt_Menu's slot and
                     the ring's count then; with 1, one the class does not know for its own
  wshadows           the CRC of the StreetPass object's 20 entries
  wrecord k r        a Shadow Link's record r (hex) checked: k 0 by 0x00540270, 1 by 0x00560AB8, 2 with its name too
  witem i            0x004F01F4 for item i
  wbusy v            the busy word (+0x10 of the object at 0x00712588)
  wthread v          a Save thread there to be asked about, or none
  wdefault text      the input object's own name (0x007124F8; hex, 16-bit characters)
"""
import struct
import zlib

import save_fs_script
import startup_file_choice

FILE_SELECT = 0x0029CC88
SHOW_NAME, SHOW_NEW, ASK_NAME = NAMES = (0x0047FD30, 0x0047FE10, 0x0019AC24)
# On the list, or on the seven screens.
CALLED = (0x0045918C, 0x00459388, 0x00457510, 0x00459280, 0x0012C738, 0x002DFB78, 0x002DFB38, 0x002DFCD8, 0x002DFCEC, 0x00547454,
          0x00547480, 0x00576158, 0x00547430)
MOVE_CURSOR, SET_NAME, NAME_IT, BRING_BACK, FRAME_OF, PLACE_AT, PUSH, IS_TOP, TAKE, MUSIC_AT, PRESS, SPEED, MARK = (
    0x00459A84, 0x002939A4, 0x00320D78, 0x001B6C2C, 0x00532C2C, 0x0023194C, 0x0016656C, 0x005228A4, 0x00166C00, 0x005403CC, 0x004576CC, 0x00532B54,
    0x002937AC)
SCREEN_FRAME, CHANGE_LIST, FIND_PANE, FIND_TEXTS, FLAG_BIT = 0x0012E878, 0x0066D544, 0x005229AC, 0x00582328, 0x00120B44
MENUS, MESSAGES, SAVE, INPUT, UI, SOUND, HOLDER = 0x0070B850, 0x0070D7D0, 0x00711DE8, 0x007124F0, 0x0070B800, 0x00711F50, 0x007142B0
# What ours stops at: those answered here, and what the file select's frame goes on to once a file is taken.
NOT_PORTED = [*NAMES, 0x00539210]
# The list's functions that are ported: its slots, and its states' handlers.
PORTED = (0x0045B450, 0x00456D70, 0x00456C90, 0x0045737C, 0x00457440, 0x0045B84C, 0x0045B3D8, 0x0045B1DC, 0x0045AB40, 0x0045B44C,
          0x0045A898, 0x00459630, 0x0045A3E4, 0x00458AD4, 0x0045A090, 0x00458438, 0x0045B640, 0x00459AF0, 0x004596A0, 0x0045A3F4,
          0x00458E18, 0x0045A264, 0x00458694, 0x00459BCC, 0x0045792C, 0x00457080,
          # the choice of mode and delete
          0x0045A1E4, 0x00458460, 0x0045A89C, 0x0045A570, 0x0045943C, 0x0045A054, 0x004580FC, 0x0045B384, 0x0045AEC8, 0x0045A7A4,
          0x004594AC, 0x0045969C, 0x00457350, 0x0045A808, 0x00459504, 0x0045B224, 0x0045AAC8, 0x0045A6E4, 0x00459474,
          # copy
          0x0045A918, 0x00459A4C, 0x00459634, 0x004570F0, 0x0045A324, 0x00458A3C, 0x0045AEF0, 0x0045A538, 0x00459E48, 0x00457B90,
          0x0045B400, 0x0045B33C, 0x0045972C, 0x00457594, 0x00459668, 0x004571B0, 0x00459ECC, 0x00457F88, 0x00458AFC, 0x00456FD0,
          0x00459F54, 0x00457FC0, 0x00458B00, 0x00457008, 0x00459CD0, 0x00457974)
SPOT = 0x201E8000 + 0x2A00   # the test's own: a string's two words, a play; then a text
TEXT = SPOT + 0x40
LONG_AT = 0x50000000   # mapped for the call only
COPY_LABEL = 0x007139B0   # the name of the headline about copying, compared with
ENDED = 0x0057D878   # a return: a string that is ended already has nothing to do in its slot +0x08
BYTES = (0x218, 0x224, 0x234)
LAYOUT, WINDOW = b'Mn_FileSelectB', b'W_HeadLine_00'
NONE = 0xFFFFFFFF
CURSOR, COMMANDS = 0x00715480, 0x40000   # the drawing's cursor, and the room its commands are given
STREET_PASS = 0x00709EC0
HOLD_SOUND = 0x00587B7C
COPY_FILE = 0x004C3798
PANES = (b'N_FileOne_00', b'N_FileTwo_00', b'N_FileThree_00', b'N_CopyFileOne_00', b'N_CopyFileTwo_00')
DELETE_FILE, NAME_FILE, START_NAME, RANDOM, DEFAULT_NAME = 0x004C3824, 0x00320DB0, 0x005278B4, 0x00715388, 0x007124F8


# The way to the main game: the save's write, the checks of a Shadow Link's record and what the scene and the faders hold.
WRITE, CHECK_SAVED, CHECK_FIELDS, ITEM_BAD = 0x004C3F88, 0x00540270, 0x00560AB8, 0x004F01F4
FADERS, BUSY_PTR, STREET, ENGINE, DEFAULT_NAME, MAIN_GAME = 0x00712450, 0x00712588, 0x00709EC0, 0x00712468, 0x007124F8, 0x00688254
FILES, FILES_SIZE = 0x9CC, 0x4420
DROP_SCREENS, SCREENS, LOADER = 0x002DFC88, 0x007142B0, 0x0070B898
NOBODY, NAMED, RECORD = SPOT + 0x800, SPOT + 0xA00, SPOT + 0xC00


class FileWayOps(startup_file_choice.FileChoiceOps):
    real, kept, real_name, long, naming = False, 0, False, False, False

    def start_text(self):
        o, t, u = self.o, self.t, self.o.u32
        s, task = u(SAVE), t.title
        out = ';g' + ''.join(',%x' % v for v in [
            save_fs_script.byte_sum(o.o.read(s + FILES, FILES_SIZE)), u(s + 0x9C0), u(s + 0x9BC), t.b(s + 0x9BB), t.b(task + 0xF0),
            t.b(task + 0x150), u(task + 0x154) != 0, u(u(ENGINE) + 0x28) != 0])
        faders = u(FADERS)
        for i in (0, 5):
            f = u(faders + 0x10 + 4 * i)
            factory = u(f + 0x78)
            out += ''.join(',%x' % v for v in [
                t.b(f + 0x1E9), u(f + 0x1D8), u(f + 0x1DC), u(f + 0x1E0), t.b(f + 0x74),
                (2 if factory == MAIN_GAME else 1) if factory else 0, u(f + 0x74 + 0x68) == task])
        black = u(faders + 0x24)
        out += ''.join(',%x' % u(black + a) for a in (0x1FC, 0x200, 0x204))
        node = u(u(faders + 0x10) + 0x1EC)
        if node:
            out += ''.join(',%x' % t.b(u(node + a) + 0x44) for a in (0x80, 0x84, 0x88))
        return out

    def list(self):
        return self.kept or self.o.u32(self.screens() + 0x24)

    def answers(self, pc, r):
        """Whether this address is answered here, and done."""
        o, t, u = self.o, self.t, self.o.u32
        if pc in NAMES:
            who = r[0] == u(INPUT) if pc == ASK_NAME else next((i for i in range(3) if u(self.button(i) + 0xFC) == r[0]), 9)
            t.note(pc, who, *([] if pc == SHOW_NEW else [self._name_crc(r[1] if pc == ASK_NAME else u(r[1] + 4))]))
            if pc == ASK_NAME:
                o.o.write(r[0] + 0x671, b'\1\0')
        else:
            return False
        return True

    def _name_crc(self, at):
        text = b''
        while at and (c := bytes(self.o.o.read(at + len(text), 2))) != b'\0\0':
            text += c
        return zlib.crc32(text)

    # --- where things stand ---
    def _box(self, b):
        o, t, u = self.o, self.t, self.o.u32
        if not b:
            return '/-'
        n, text, shown = t.h(b + 0xCE), u(b + 0xA4), u(b + 0xFC)
        return '/%x,%x,%x,%x,%x,%s' % (t.b(b + 0x44), t.b(b + 0xF4), u(b + 0xB8), n, t.b(shown + 6) if shown else 2,
                                       bytes(o.o.read(text, 2 * n + 2)).hex() if text else '')

    def text(self):
        o, t, u = self.o, self.t, self.o.u32
        n = self.list()
        label = b''
        while (c := bytes(o.o.read(u(n + 0x1FC) + len(label), 1))) != b'\0':
            label += c
        out = ';w' + ''.join(',%x' % v for v in [
            *(v for m in (0x17C, 0x1A0) for v in (u(n + m), t.b(n + m + 4), t.b(n + m + 5))), t.b(n + 0xC), t.b(n + 0xD), t.b(n + 0xE),
            u(n + 0x18), u(n + 0x50), u(n + 0x60), u(n + 0x210), u(n + 0x214), t.b(n + 0x218), t.b(n + 0x224), u(n + 0x228), u(n + 0x22C),
            u(n + 0x230), t.b(n + 0x234), zlib.crc32(label), self._name_crc(u(n + 0x220))])
        if u(INPUT):
            out += ',%x,%x' % (t.b(u(INPUT) + 0x671), t.b(u(INPUT) + 0x672))
        out += self._crc(''.join(t._play(n + at) for at in range(0x74, 0x17C, 12))) + t._play(n + 0x14C)
        for at in (0x1F0, 0x200, 0x208):
            w = u(n + at)
            out += '/%x,%x,%x,%x' % (t.h(w + 0x32), t.b(w + 0x3D), t.h(w + 0x60), t.h(w + 0x62)) + self._box(u(n + at + 4))
        if u(n + 0x1C) and u(u(n + 0x1C)):
            out += ',%x' % zlib.crc32(self._anims(u(n + 0x1C)).encode())
        out += ''.join(self._button(self.button(i)) for i in range(3))
        out += self._crc(''.join(self._text(self.choice(k)) for k in range(8)))
        m = u(MENUS)
        if m:
            count = u(m + 0x18)
            out += ';m%x,%x,%x,%x' % (count, t.b(m + 0xA4), t.b(m + 0xA5), bool(count) and u(u(m + 0x20) + 4 * (count - 1)) == n)
        return out

    def _saved(self):
        o, u = self.o, self.o.u32
        save = u(SAVE)
        files = save + 0x9CC
        summed = lambda at, n: save_fs_script.byte_sum(o.o.read(at, n))
        out = [summed(files + 0x1604 * i, 0x1604) for i in range(3)] + [summed(files + 3 * 0x1604, 0x200)]
        out += [u(files + 0x440C + 4 * i) for i in range(3)] + [u(save + 0x9BC), (u(save + 0x14) - files) & NONE, u(save + 0x9C0),
                                                              o.o.read(save + 0x9C4, 1)[0]]
        out += struct.unpack('<4I', o.o.read(u(RANDOM), 16))
        self.t.log += ';s' + ''.join(',%x' % v for v in out)

    def panes(self):
        n = self.list()
        return self._panes(n) if u_root(self.o, n) else ''

    def _calcs(self, n, scene):
        t, o, u = self.t, self.o, self.o.u32
        for _ in range(n):
            if scene:
                self.slot(t.title, 0x64)
            self.call(SCREEN_FRAME, [u(UI)])
            t.log += self.text() + self.panes()
            log, t.log = t.log, ''
            whole = t.line()
            t.log = log + self._crc(whole)

    # --- the work ---
    def _string(self, text):
        self.o.o.write(TEXT, text + b'\0\0')
        self.o.o.write(SPOT, struct.pack('<2I', startup_file_choice.SAFE_STRING, TEXT))
        return SPOT

    def _drawn(self, n, matrices):
        """The list's slot +0x10 as startup_render.py's draw_window draws a window, the three files' layouts too."""
        o, u, r = self.o, self.o.u32, self.t.r
        ui = u(UI)
        drawer, info = ui + 0x20, ui + 0x6B4
        layouts = [u(u(b + 0x1C)) for b in [n] + [self.button(i) for i in range(3)]]
        slot = lambda obj, at, args: o.call(u(u(obj) + at), [obj] + args, budget=80_000_000)

        def draw():
            buf = o.call(0x0010BA78, [COMMANDS])
            o.o.write(buf, bytes(COMMANDS))
            o.o.write(drawer + 0x88, bytes(0x570)), o.o.write(drawer + 0x62C, bytes(8))
            for lay in layouts:
                for m in (m for p in r._panes(lay) for m in r._materials(p)):
                    if not o.o.read(m + 0x9E, 1)[0] & 4:
                        o.o.write(m + 0x6A, bytes(2))
                if matrices:
                    slot(lay, 0x30, [info, 1])
            o.call(0x001150B0, [info, ui + 0x179C])
            o.put(CURSOR, slot(drawer, 0x20, [buf, info, 0]))
            slot(n, 0x10, [drawer, info])
            size = o.call(0x00403F18, [drawer, u(CURSOR), info, 0]) - buf
            crc = zlib.crc32(o.o.read(buf, size))
            o.call(0x0058FA5C, [buf])
            return ';%x,%x' % (size, crc)
        was = u(CURSOR)
        try:
            return r._in_heap(draw)[0]
        finally:
            o.put(CURSOR, was)

    def _pane(self, name):
        return self.call(FIND_PANE, [self.o.u32(self.list() + 0x1C), self._string(name)])

    def _play_at(self, i):
        self.o.o.write(SPOT, struct.pack('<HHfI', 0, i & 0xFFFF, 0.0, 0 if i >= 0x10000 else self.o.u32(self.list() + 0x1C)))
        return SPOT

    def _way_node(self, k):
        return 0 if k == 0x9F else self.list() if k == 8 else self.choice(k)

    def _name_file(self, i, at):
        self.o.o.write(SPOT, struct.pack('<7I', SPOT + 0x10, at, 0, 0, 0, 0, ENDED))
        self.t._run(lambda: self.o.call(SET_NAME, [self.o.u32(SAVE) + 0x9CC, i, SPOT], budget=40_000_000))
        self._names(i)

    def _names(self, i):
        self.t.log += ';%s' % bytes(self.o.o.read(self.o.u32(SAVE) + 0x9CC + 0x1604 * i + 0xD5E, 0x20)).hex()

    def _label(self, name, file):
        """The label taken out of the message file, as its LBL1 section has them."""
        o = self.o
        texts = self.call(FIND_TEXTS, [o.u32(MESSAGES), self._string(file)])
        at = o.u32(texts) + 0x20
        while bytes(o.o.read(at, 4)) != b'LBL1':
            at += 0x10 + (o.u32(at + 4) + 15 & ~15)
        for i in range(o.u32(at + 0x10)):
            q = at + 0x10 + o.u32(at + 0x18 + 8 * i)
            for _ in range(o.u32(at + 0x14 + 8 * i)):
                n = self.t.b(q)
                if bytes(o.o.read(q + 1, n)) == name:
                    self.t.byte(q + 1, ord('X'))
                    self.t.log += ';out'
                q += 5 + n

    def _lose(self, k):
        o, u, n = self.o, self.o.u32, self.list()
        if k in (0, 5):
            o.put(MENUS if k == 0 else MESSAGES, 0)
        elif k in (1, 2, 3):
            o.put(n + (0x1F4, 0x204, 0x20C)[k - 1], 0)
        elif k == 4:
            o.put(self.screens() + 0x20, 0)
        elif k in (6, 7, 8):
            o.put((u(u(n + 0x1C)) + 0x10, u(n + 0x1C), n + 0x1C)[k - 6], 0)
        elif k == 9:
            o.put(u(SOUND) + 0x4C, 0)
        elif k in (0xC, 0xD):
            o.put(n + (0x1E0 if k == 0xC else 0x1C4 + 4 * 5), 0)
        elif k in (0x10, 0x11, 0x12):
            o.put((n + 0x1DC, n + 0x1E4, self.button(0) + 0xFC)[k - 0x10], 0)
        elif k == 0x13:
            o.put(n + 0x1C4, 0)
        elif k in (0x14, 0x15):
            o.o.write(self._pane(PANES[k - 0x11]) + 0x80, b'X\0')
        elif k == 0x16:
            o.put(self._root(1) + 0xC, 0)
        elif k == 0x17:
            o.put(self.screens() + 0x28, 0)
        elif k == 0xE:
            self.kept = n
            o.put(HOLDER, 0)
        elif k == 0xF:
            o.put(u(u(n + 0x1C)) + 0x10, self._pane(WINDOW))
        else:
            self.t.byte(self._pane(WINDOW) + 0x80, ord('X'))
            if k == 0xB:
                p = self._pane(b'T_FileFull_00')
                o.o.write(p + 0x80, WINDOW + b'\0')

    def _root(self, i):
        u = self.o.u32
        return u(u(u(self.button(i) + 0x1C)) + 0x10)

    def _tree(self):
        o, u = self.o, self.o.u32
        roots = [self._root(i) for i in range(3)]
        out = ';t'
        for name in PANES:
            out += '|'
            p = self._pane(name)
            if not p:
                out += '-'
                continue
            link = u(p + 0x14)
            while link != p + 0x14:
                out += str(roots.index(link - 4)) if link - 4 in roots else 'x'
                link = u(link)
        for root in roots:
            parent = u(root + 0xC)
            name = bytes(o.o.read(parent + 0x80, 24)).split(b'\0')[0].decode() if parent else '-'
            out += '|' + name
        return out

    def op(self, verb, w):
        """Whether the verb is one of these; what it says is added to the title's log."""
        o, u, t = self.o, self.o.u32, self.t
        x = lambda i: int(w[i], 16) if i < len(w) else 0
        run = lambda *a: t._run(lambda: self.call(*a))
        if verb == 'wrealname':
            self.real_name = True
            return True
        if verb in ('wstart', 'wwrite'):
            if verb == 'wwrite':
                got, _ = run(WRITE, [u(SAVE)])
                t.log += ';%x' % (got & 0xFF)
            t.log += self.start_text()
            return True
        if verb == 'wguard':
            o.put(0x007263CC, 1)
            return True
        if verb == 'wdrop':
            if x(0):
                o.put(SCREENS + 4, 0)
            run(DROP_SCREENS, [u(SCREENS) + 4])
            loader = u(LOADER)
            t.log += ';d%x,%x,%x,%x' % (u(SCREENS) != 0, u(SCREENS + 4) != 0, u(loader + 0x10 + 4 * 0xA) != 0, u(loader + 0x64))
            return True
        if verb == 'wshadows':
            t.log += ';p%x' % zlib.crc32(o.o.read(u(STREET) + 4, 20 * 0x40))
            return True
        if verb == 'wrecord':
            o.o.write(RECORD, bytes.fromhex(w[1]).ljust(0x38, b'\0')[:0x38])
            got, _ = run(CHECK_SAVED if x(0) == 0 else CHECK_FIELDS, [RECORD, int(x(0) == 2)])
            t.log += ';%x' % got
            return True
        if verb == 'witem':
            got, _ = run(ITEM_BAD, [x(0)])
            t.log += ';%x' % got
            return True
        if verb == 'wbusy':
            o.put(u(BUSY_PTR) + 0x10, x(0))
            return True
        if verb == 'wthread':
            o.put(u(SAVE) + 0x10, NOBODY if x(0) else 0)
            return True
        if verb == 'wdefault':
            o.o.write(NAMED, bytes.fromhex(w[0] if w else '') + b'\0\0')
            o.put(DEFAULT_NAME, NAMED)
            return True
        if verb == 'wreal':
            self.real = True
            return True
        if verb == 'wunanswer':
            o.until.discard(NAMES[x(0) - 1])
            return True
        if verb in ('wcalc', 'wsteps'):
            t._run(lambda: self._calcs(x(0), verb == 'wcalc'))
            return True
        n = self.list() if self.kept or self.screens() else 0
        shown = True
        if verb == 'wpad':
            o.put(u(INPUT) + 0x20 + 0x190 * u(n + 0x70), x(0))
            shown = False
        elif verb == 'wcall':
            k = x(0)
            got, _ = run(CALLED[k], [n if k < 4 else self.screens()])
            if k >= 9:
                t.log += ';%x' % (got & (0xFF if k < 11 else NONE))
        elif verb == 'wslot':
            t._run(lambda: self.slot(n, x(0)))
        elif verb == 'wmove':
            run(MOVE_CURSOR, [n, x(0)])
        elif verb == 'wpress':
            run(PRESS, [n, x(0), x(1)])
        elif verb == 'wtyped':
            i = u(INPUT)
            if len(w) > 1:
                o.o.write(u(i + 0xA78) + x(0), bytes.fromhex(w[1]) + b'\0\0')
            o.put(i + 0x7B8, x(0) if len(w) > 1 else NONE)
            o.o.write(i + 0x671, b'\0\1')
            shown = False
        elif verb == 'wkeys':
            o.o.write(u(INPUT) + 0x671, bytes([x(0), x(1)]))
            shown = False
        elif verb == 'wmark':
            run(MARK, [u(SAVE) + 0x9CC, x(0)])
            t.log += ';%x' % t.b(u(SAVE) + 0x9CC + 0x1604 * x(0) + 0xD76)
            shown = False
        elif verb == 'wspeed':
            p = self._play_at(x(0))
            if x(0) < 0x8000:
                o.put(u(u(n + 0x1C) + 0xC) + 0x38 * x(0) + 0x1C, x(1))
            t.log += ';%x' % t._run(lambda: (self.call(SPEED, [p]), o.uc.reg_read(o.A.UC_ARM_REG_S0))[1])[0]
        elif verb == 'wto':
            run(CHANGE_LIST, [n + (0x17C, 0x1A0)[x(0)], x(1)])
        elif verb == 'wstate':
            t.byte(n + (0x180, 0x1A4)[x(0)], x(1))
            shown = False
        elif verb == 'wfstate':
            t.byte(self.button(x(0)) + 0xCC, x(1))
            shown = False
        elif verb in ('wenter', 'wexec'):
            table = u(n + (0x17C, 0x1A0)[x(0)] + (0x18 if verb == 'wenter' else 0x1C))
            run(u(table + 8 * x(1)), [n])
        elif verb == 'wset':
            if x(0) == 0xF8:
                t.byte(u(u(n + 0x1C) + 0xC) + 0x38 * t.h(n + 0xFA) + 0x35, x(1))
            else:
                (t.byte if x(0) in BYTES else o.put)(n + x(0), x(1))
            shown = False
        elif verb == 'wquiet':
            o.put(n + (0x17C, 0x1A0)[x(0)] + 0x10, t.logger)
            shown = False
        elif verb == 'whead':
            o.o.write(TEXT + 0x80, (bytes.fromhex(w[0]) if len(w[0]) > 1 else b'') + b'\0' if w else b'\0')
            o.put(n + 0x1FC, u(COPY_LABEL + 4) if w == ['0'] else TEXT + 0x80)
            shown = False
        elif verb == 'wwait':
            b, how = self.choice(x(0)), w[2] if len(w) > 2 else ''
            o.o.write(b + 0x90, struct.pack('<2HfI', 0, 6, 0.0, 0 if 'n' in how else u(b + 0x1C)))
            t.byte(u(u(b + 0x1C) + 0xC) + 0x38 * 6 + 0x35, x(1))
        elif verb == 'wleave':
            run(u(u(n + 0x17C + 0x20)), [n, 2])
        elif verb == 'wplays':
            t.byte(u(u(self.choice(6) + 0x1C) + 0xC) + 0x38 * 3 + 0x35, x(0))
            shown = False
        elif verb in ('wback', 'wnode', 'wfile'):
            b = t._screens()[x(0)] if verb == 'wback' else self.choice(x(0)) if verb == 'wnode' else self.button(x(0))
            o.o.write(b + 0xD, bytes([x(1), x(2)]))
            if verb == 'wback':
                run(BRING_BACK, [b])
        elif verb == 'wframe':
            p = self._play_at(x(0))
            if x(0) < 0x8000:
                o.put(u(u(n + 0x1C) + 0xC) + 0x38 * x(0) + 0x14, x(1))
            got, _ = run(FRAME_OF, [p])
            t.log += ';%x' % got
        elif verb == 'wplace':
            p = self._play_at(x(0))
            run(PLACE_AT, [p, x(1)])
        elif verb == 'wmenus':
            m = u(MENUS)
            o.put(m + 0x18, x(0))
            for i in range(x(0)):
                o.put(u(m + 0x20) + 4 * i, t._screens()[0])
        elif verb == 'wpush':
            run(PUSH, [u(MENUS), self._way_node(x(0))])
        elif verb == 'wtop':
            got, _ = run(IS_TOP, [u(MENUS), self._way_node(x(0))])
            t.log += ';%x' % (got & 0xFF)
        elif verb == 'wtake':
            o.o.write(u(MENUS) + 0xA4, bytes([x(0), 0]))
            run(TAKE, [u(MENUS), x(1)])
        elif verb == 'wlose':
            self._lose(x(0))
            shown = False
        elif verb == 'wlabel':
            self._label(bytes.fromhex(w[0]), bytes.fromhex(w[1]) if len(w) > 1 else LAYOUT)
            shown = False
        elif verb == 'wname':
            if len(w) > 1:
                o.o.write(TEXT, bytes.fromhex(w[1]) + b'\0\0')
            self._name_file(x(0), TEXT if len(w) > 1 else 0)
            shown = False
        elif verb == 'wempty':
            o.o.write(TEXT, b'\0\0')
            self._name_file(x(0), TEXT)
            shown = False
        elif verb == 'wlong':
            o.uc.mem_map(LONG_AT, 0x100000)
            o.o.write(LONG_AT, b'A\0' * x(1) + b'\0\0')
            self._name_file(x(0), LONG_AT)
            o.uc.mem_unmap(LONG_AT, 0x100000)
            shown = False
        elif verb == 'wnamed':
            if len(w) > 2:
                o.o.write(TEXT, bytes.fromhex(w[2]) + b'\0\0')
            run(NAME_IT, [u(SAVE) + 0x9CC + 0x1604 * x(0) + 0xD60, TEXT if len(w) > 2 else 0, x(1)])
            self._names(x(0))
            shown = False
        elif verb == 'wflag':
            bit = self.call(FLAG_BIT, [x(1)])
            at = u(SAVE) + 0x9CC + 0x1604 * x(0) + 0x40 + (bit >> 3)
            t.byte(at, t.b(at) & ~(1 << (bit & 7)) | (1 << (bit & 7) if x(2) else 0))
            shown = False
        elif verb == 'wwindow':
            p = self._pane(WINDOW)
            o.put(p + 0x3C, x(0)), o.put(p + 0x40, x(1)), t.byte(p + 0x47, x(2)), t.byte(p + 0x46, x(3))
            shown = False
        elif verb == 'wdraw' and w and w[0] == 'r':
            t.log += self._drawn(n, len(w) < 2)
            shown = False
        elif verb == 'wdraw':
            drawer, info = u(UI) + 0x20, u(UI) + 0x6B4
            was = u(info + 0xC0)
            o.put(info + 0xC0, 0 if w and w[0] == 'o' else drawer)
            run(u(u(n) + 0x10), [n, drawer, info])
            o.put(info + 0xC0, was)
            shown = False
        elif verb == 'wwhere':
            at = u(u(UI) + 0xE18)
            t.log += ';%x' % next(i for i in range(0x40) if u(at + 4 * i) == n)
            shown = False
        elif verb == 'wkey':
            at = u(INPUT) + 0x20 + 0x190 * u(n + 0x70)
            o.put(at, x(0)), o.put(at + 4, x(1)), o.put(at + 0x10C, x(2))
            shown = False
        elif verb == 'wsave':
            save = u(SAVE)
            o.put(save + 0x10, SPOT if x(0) else 0), t.byte(save + 0x9B9, x(1)), o.put(save + 0x9C0, x(2))
            shown = False
        elif verb == 'wrand':
            o.o.write(u(RANDOM), struct.pack('<4I', x(0), x(1), x(2), x(3)))
            shown = False
        elif verb == 'wsaved':
            self._saved()
            shown = False
        elif verb == 'wcopy':
            got, _ = run(COPY_FILE, [u(SAVE), x(0), x(1)])
            t.log += ';%x' % (got & 0xFF)
            self._saved()
            shown = False
        elif verb == 'wtree':
            t.log += self._tree()
            shown = False
        elif verb == 'wcount':
            o.put(n + 0x17C, x(0))
            shown = False
        elif verb == 'wprev':
            t.byte(n + 0x181, x(0))
            shown = False
        elif verb == 'wframeat':
            o.o.write(u(self.screens() + 0x28) + 0xD, bytes([x(0), x(1)]))
            shown = False
        elif verb == 'wdelete':
            got, _ = run(DELETE_FILE, [u(SAVE), x(0)])
            t.log += ';%x' % (got & 0xFF)
            self._saved()
            shown = False
        elif verb == 'whold':
            got, _ = run(HOLD_SOUND, [u(SOUND), x(0), u(u(SOUND) + 0x50) + 0x78])
            t.log += ';%x' % (got & 0xFF)
        elif verb == 'wstreet':
            o.put(STREET_PASS, 0)
            shown = False
        elif verb == 'wplaying':
            t.byte(u(u(n + 0x1C) + 0xC) + 0x38 * x(0) + 0x35, x(1))
            shown = False
        elif verb == 'wfplaying':
            b = self.button(x(0))
            play = u(b + 0xFC) + 0x2C if x(1) else b + 0xEC
            t.byte(u(u(play + 8) + 0xC) + 0x38 * t.h(play + 2) + 0x35, x(2))
            shown = False
        elif verb == 'wfilename':
            self.naming = True
            run(NAME_FILE, [u(SAVE) + 0x9CC + 0x1604 * x(0) + 0xD60])
            self._names(x(0))
            shown = False
        elif verb == 'wmessage':
            got, _ = run(START_NAME, [])
            o.o.write(got, bytes.fromhex(w[0] if w else '') + b'\0\0')
            shown = False
        elif verb == 'wfirstname':
            if not self.long:
                o.uc.mem_map(LONG_AT, 0x100000)
                self.long = True
            o.o.write(LONG_AT, struct.pack('<H', x(1)) * x(0) + b'\0\0')
            o.put(DEFAULT_NAME, LONG_AT)
            shown = False
        elif verb == 'wmusic':
            got, _ = run(MUSIC_AT, [u(SOUND), self._string(bytes.fromhex(w[0]))])
            t.log += ';%x' % got
            m2 = u(u(SOUND) + 0x4C) if u(SOUND) else 0
            for m in [u(u(m2 + 8) + 4 * i) for i in range(u(m2))] if m2 else []:
                sound = u(m + 0xC)
                t.log += ',%x/%x/%x' % (u(sound + 0xAC) if sound else 0, u(m + 0x44), o.o.read(m + 0x64, 1)[0])
            shown = False
        else:
            return False
        if shown:
            t.log += self.text() + self.panes()
        return True


def u_root(o, n):
    """Whether the list has a layout with its panes."""
    h = o.u32(n + 0x1C)
    return h and o.u32(h) and o.u32(o.u32(h) + 0x10)
