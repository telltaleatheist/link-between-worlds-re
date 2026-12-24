"""The links to effects and sounds (src/game/effect/effect_links.cpp, sound_links.cpp) on the original's side of startup_run.py, after main;
tests/objects/links_ops.cpp runs ours. Everything is made in course_read.py's 'jheap', its free bytes cleared, over the singleton
at 0x0070A500 that is there ('r70a', or a scene's own). After each operation all there is of the links is compared: the
singleton's words, its pools', their files' places, the CommonEffects, each test's ActorEffects, every user with its part of its
file as the original has written over it, every link, and each entry of the pools a test has put in one. Numbers are hex, floats their bits.

  'lnread [x]'      0x004C8C3C; x what is not there: 'none' the singleton, 'pool1', 'pool2' a pool, 'room1', 'room2' its files'
  'lnwhole'         nothing done; for a scene's own
  'lnsys k'         the first pool has no effect system (0); or the one 'esys' made (1), that one with no records of its second
                    resource's sets (2), or with no resources at all by its number of them (3)
  'lnlist m|o|l|g|M|O [n]'   the names of the ground's materials, the options, the lights, the groups, or the sounds' materials and
                    options are not there, or are n of them
  'lnput e|s f'     the file of the bytes f, in that heap, kept with the effects' or the sounds' (0x004A2658, 0x004A6CD4): its place
  'lnfiles e|s n'   that one's number of places said to be n
  'lnset2 n i'      0x005648EC: the set n in the system's resource i
  'lnlink n h'      0x004A3968 for the user n, in that heap by itself (1) or as the current one (0): the link
  'lnagain k'       the k-th's link forgotten, as it still is in the list
  'lncount h [r n]*6'   the first pool has counters, with one who is told of what they are given or not, each running or not and
                    with a name; the i-th with a count of i + 7
  'lnworld k|none'  the world there is, its room of the kind k
  'lnplaces [n i]*' the places the test's things have: the name n (- none) is the i-th
  'lnanswer'        from here on what is not ported is answered, and what was asked is in the answer
  'lnmake k'        0x003529C0: an ActorEffects, the k-th
  'lngive k s'      its sounds' link there, the user Quiet's, its +0x1C and +0x20 5. 'lngive k e n': its effects' link
                    there, one made for the user n (0x004A3968) and not set up. 'lngive k c n i f': clips, n of them, the first the place i's name, at
                    the frame f. 'lngive k t n c name*': states, the n-th now, of c
  'lnset k b v'     its byte b
  'lnstart k n s [w v]*'   0x003525AC for the user n ('#i': the i-th of the first file; '$i': of the sounds'), with sounds or not; w one of m, p, s (the
                    matrix, position, scale: the place v), 18 or 1c (that word)
  'lnplay k n f h'  0x0010DBBC
  'lnfind e|s n'    0x005810A4 or 0x00581850: the file's place and the user's in it
  'lnback'          0x003529A0's nine words for a name and a thing
  'lnaudio x [n v]*'   the audio manager made up, with the sound archive's answers: the name n is numbered v, any other by a sum of its
                    letters; x: 'yes', 'none' no archive open, 'nodata', 'noplayer', 'no' no manager
  'lnslink n h l b [m|p v]*'   0x004A72F4 for the user n, in that heap by itself (1) or as the current one (0), l lists, its byte
                    +0x14 b
  'lnemit i g a [x y]'    a made-up set of emitters, the i-th: its generation, how many are alive, and its own size
  'lnplays k e|s i [l s g]'   the pool's i-th entry put among what the k-th's link has going; an effect's in its list l ('n' none), with
                    the set s ('n' none) as it was at the generation g
  'lnslot k l j'    the k-th's list l goes through the user's slot j, and all its values have been asked for
  'lnclose k l'     0x004A19EC with that list ('n': null)
  'lnreset k'       0x004A1B00
  'lnrun v|none'    the singleton's +0x298, or no singleton
  'lnend k'         0x00352A28: the k-th ended
  'lnbegin k n'     0x004A1B9C
  'lnfloor k'       0x0019C330 for an actor whose effects' link is the k-th's
  'lnjoint x n [j]' 0x00544010 for the name n, the thing's model being x: 'none', 'plain', 'skin' (whose joint of that name is j), 'bare'
                    (with no skeleton)
  'lnreal'          from here on only what is not ported is answered: an effect's emitters are the made-up set its set's number (mod 4)
                    says, and its step says it is over for those of 'lnover'. Every entry ever started is compared too, and all of a link's lists
  'lnover [i]*'     the entries whose next steps say so
  'lnnumber v'      0x00714AB0, the next effect's number
  'lnstep k'        0x004A1F20
  'lnat k l f'      the k-th's list l is at the frame f
  'lnunseen k v'     its link's +0x42
  'lnkinds k v'     its user's +0x30; 'lnwhere k a b c': its +0x24, +0x28 and +0x2C
  'lnpool c n'      the pool's entries, c of them, looked for from the n-th on; 'lnpool x': none. 'lnpool t': its +0x38 none
  'lndone i'        0x00110848 with the pool's i-th entry
  'lnfade i d'      0x004A3788 for the pool's i-th entry ('n': none) as it was with the number d
  'lnoption k v'    0x003521F0
  'lnmove i x y z [m]'  0x004A2F38 for the pool's i-th entry, put there; its +0x3C is m before
  'lncommon n g o [p|s x y z]*'  0x004C8AFC for the CommonEffects' effect n ('-': no name), on the ground g, with the option o, there (p) and so large (s)
  'lnbare c|l'      there are no CommonEffects, or they have no link
  'lnby k'          its link is no ActorEffects'
  'lngo k'          0x003524B0; 'lnseen k a b': its model's +0x30 and +0x168, or 'n'; 'lnpause a b': the sound system's +0x79 and +0x7A
  'lnasked'         what has been asked since the last of these operations
"""
import struct

import arm_original

OPS = ('lnread', 'lnwhole', 'lnsys', 'lnlist', 'lncount', 'lnworld', 'lnplaces', 'lnanswer', 'lnmake', 'lngive', 'lnset', 'lnstart', 'lnplay', 'lnfind',
       'lnback', 'lnput', 'lnfiles', 'lnset2', 'lnlink', 'lnagain', 'lnaudio', 'lnslink', 'lnemit', 'lnplays', 'lnslot', 'lnclose',
       'lnreset', 'lnrun', 'lnend', 'lnbegin', 'lngo', 'lnfloor', 'lnjoint', 'lnreal', 'lnover', 'lnnumber', 'lnstep', 'lnat', 'lnunseen', 'lnkinds', 'lnpool', 'lndone', 'lnby', 'lnseen', 'lnpause', 'lnwhere', 'lnasked', 'lnfade',
       'lnoption', 'lnmove', 'lncommon', 'lnbare')
AT = arm_original.HEAP + 0x3E0000   # apart from the other modules' areas
THING, SOUND_THING, VTABLE, SOUND_VTABLE, CODE, SOUND_CODE, ARG, PLACES, STRING, WORLD, CLIPS, STATES = (
    AT + a for a in (0, 0x20, 0x40, 0x60, 0x100, 0x140, 0x300, 0x400, 0x800, 0x900, 0x1000, 0x2000))
COUNTERS, TOLD, OUT, AUDIO, PLAYER, DATA, ACTOR, MODEL, SKELETON, MATRICES = (
    AT + a for a in (0x8000, 0x8400, 0x8700, 0x8800, 0x8900, 0x8B00, 0x8E00, 0x8F00, 0x9100, 0x9200))
TEXTS, TEXT_SIZE = AT + 0x3000, 0x20   # each name's own
SETS, SET_SIZE = arm_original.HEAP + 0x3B9000, 0x300   # past link_door_read.py's
SET_PARTS = ((0, 0x10), (0x19C, 0x84), (0x280, 1))   # what is compared of one
SINGLETON, WORLD_PTR, NONE, NO_SOUNDS = 0x0070A500, 0x00709DF8, 0x007161D8, 0x00716538
AUDIO_MGR, PLAYER_VTABLE = 0x007165A0, 0x006F56C4
READ, ARGUMENT, START, PLAY, MAKE, NEW = 0x004C8C3C, 0x003529A0, 0x003525AC, 0x0010DBBC, 0x003529C0, 0x0010BAB4
FIND_EFFECTS, FIND_SOUNDS = 0x005810A4, 0x00581850
KEEP_EFFECTS, KEEP_SOUNDS, SET_NUMBER, LINK = 0x004A2658, 0x004A6CD4, 0x005648EC, 0x004A3968
SAFE_STRING = 0x006F5988
PLAY_EFFECTS, PLAY_SOUNDS, CLIP_NAME = 0x0010F958, 0x0010F9AC, 0x005229E8
FIND_GROUP, BEGIN, STEP_EFFECTS, STEP_SOUNDS, END_EFFECT, END_SET, STOP_SOUND, JOINT = (
    0x00111008, 0x00110DF0, 0x004A1F20, 0x004A6784, 0x00110848, 0x003F7FA0, 0x004A6DE0, 0x00564A78)
START_EMITTERS, STEP_EFFECT, SOUND_OF = 0x00111AA0, 0x004A2934, 0x004A6694
COLORED, STEPPED = NOT_PORTED = (0x0020029C, 0x001FFE2C)
SOUNDS = (PLAY_SOUNDS, STEP_SOUNDS, STOP_SOUND, SOUND_OF)   # ported (startup_sound_play compares them): answered here when asked
COLORS = 0x005A3A28   # the static initializer of sead's colors
GO, SOUND_SYSTEM = 0x003524B0, 0x00711F50
FADE_OUT, SET_OPTION = 0x004A3788, 0x003521F0
NUMBER, FIXED_STRING = 0x00714AB0, 0x006F5BF8
PUT_AT, START_COMMON = 0x004A2F38, 0x004C8AFC
STOPS = (PLAY_EFFECTS, PLAY_SOUNDS, CLIP_NAME, FIND_GROUP, BEGIN, STEP_EFFECTS, STEP_SOUNDS, END_EFFECT, END_SET, STOP_SOUND, JOINT,
         START_EMITTERS, STEP_EFFECT, SOUND_OF) + NOT_PORTED
HAS_ARCHIVE, ITEM_ID, SOUND_INFO, USER_PARAM = 0x0057F260, 0x0056D3E4, 0x00569710, 0x00569884
START_GO = 0x0019C330
MAKE_SOUND_ARG, MAKE_SOUND, CLOSE, RESET, END, START_EFFECT, PLACE_OF, INSERT = (
    0x004A6848, 0x004A72F4, 0x004A19EC, 0x004A1B00, 0x00352A28, 0x004A1B9C, 0x00544010, 0x0010F1DC)
LISTS = {'m': 0x18, 'o': 0x1C, 'l': 0x20, 'g': 0x14, 'M': 0x34, 'O': 0x38}
BUDGET = 400_000_000


def number_of(name):
    """The sound archive's number for a name it was given none for."""
    n = 0x01000000
    for c in name.encode():
        n = (n * 31 + c) & 0xFFFFFF | 0x01000000
    return n


def words(*v):
    return struct.pack('<%dI' % len(v), *(a & 0xFFFFFFFF for a in v))


class LinksOps:
    def __init__(self, orig):
        from unicorn import UC_HOOK_CODE
        self.orig = orig
        self.things, self.log, self.places, self.names, self.commons, self.answering = {}, [], {}, {}, [], False
        self.others = ()   # links another module's hooks answer for
        self.told = None   # startup_effect_entry.py's, for what an effect tells
        self.real_joint = False   # link_made_read.py's: the model's own answer
        self.sounds, self.archive, self.joint, self.entries, self.counters = {}, None, 0xFFFF, [], False
        self.real, self.over, self.started = False, set(), []
        for at in STOPS + (TOLD + 0x40, CODE, SOUND_CODE, HAS_ARCHIVE, ITEM_ID, SOUND_INFO, USER_PARAM):
            orig.hooks.append(orig.uc.hook_add(UC_HOOK_CODE, self._reached, None, at, at))

    def _reached(self, uc, pc, size, user):
        o = self.orig
        if pc in (SOUND_INFO, USER_PARAM):   # a player the ring takes some of its sounds from, and nothing against any sound
            if self.archive is None:
                return
            self.log.append('%s%x' % ('pl' if pc == SOUND_INFO else 'up', o.reg(1)))
            if pc == SOUND_INFO:
                o.put(o.reg(2) + 4, 0x04000002)
            uc.reg_write(o.A.UC_ARM_REG_R0, int(pc == SOUND_INFO))
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))
            return
        if pc in (HAS_ARCHIVE, ITEM_ID):
            if self.archive is None or not o.reg(0):
                return
            if pc == ITEM_ID:
                name = o.cstr(o.reg(1))
                self.log.append('=' + name)
            uc.reg_write(o.A.UC_ARM_REG_R0, self.archive if pc == HAS_ARCHIVE else self.sounds.get(name, number_of(name)))
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))
            return
        if pc in (CODE, SOUND_CODE):
            name = o.cstr(o.reg(1))
            self.log.append('?!'[pc == SOUND_CODE] + name)
            uc.reg_write(o.A.UC_ARM_REG_R0, PLACES + 0x40 * self.places[name] if name in self.places else 0)
            return
        if pc == TOLD + 0x40:
            self.log.append('told%x' % ((o.reg(1) - COUNTERS) // 0xA0))
            return
        if pc == JOINT and self.real_joint or pc in (PLAY_EFFECTS, PLAY_SOUNDS) and o.reg(0) in self.others:
            return
        if pc in NOT_PORTED:
            if not self.told:
                return o._not_ported(uc, pc, size, user)
            self.told(pc, o.reg(1))
            uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))
            return
        if not self.answering:
            return
        if self.real and pc not in (START_EMITTERS, STEP_EFFECT) + SOUNDS + (END_SET, CLIP_NAME):   # a made-up set is no whole one, nor is a clip
            return
        r = [o.reg(i) for i in range(4)]
        if pc in (PLAY_EFFECTS, PLAY_SOUNDS):
            self.log.append('%x,%x,%s,%x,%x' % (pc, r[0], o.cstr(r[1]), r[2], r[3]))
        elif pc in (STEP_EFFECTS, STEP_SOUNDS, END_EFFECT, END_SET):
            self.log.append('%x,%x' % (pc, r[0]))
        elif pc == START_EMITTERS:
            s = SETS + SET_SIZE * (o.u32(r[1] + 0x24) >> 16 & 3)
            self.log.append('%x,%x,%x' % (pc, r[0], r[1]))
            o.o.write(r[0] + 0x20, words(s, o.u32(s + 0xC)))
        elif pc == STEP_EFFECT:
            self.log.append('%x,%x' % (pc, r[0]))
            uc.reg_write(o.A.UC_ARM_REG_R0, int((r[0] - o.u32(o.u32(o.u32(SINGLETON) + 0x10) + 0x14)) // 0x40 in self.over))
        elif pc == SOUND_OF:
            self.log.append('%x,%x,%s' % (pc, r[1], o.cstr(r[2])))
        elif pc == STOP_SOUND:
            self.log.append('%x,%x,%x' % (pc, r[0], r[1]))
        elif pc == JOINT:
            self.log.append('%x,%s' % (pc, o.cstr(o.u32(r[1] + 4))))
            uc.reg_write(o.A.UC_ARM_REG_R0, self.joint)
        elif pc == FIND_GROUP:   # its first, when it is that
            self.log.append('%x,%x,%s' % (pc, r[0], o.cstr(r[1])))
            found = o.u32(o.u32(r[0]) + 0xC) and o.cstr(o.u32(o.u32(r[0] + 0x14) + 4)) == o.cstr(r[1])
            uc.reg_write(o.A.UC_ARM_REG_R0, o.u32(r[0] + 0x14) if found else 0)
        elif pc == BEGIN:
            sp = uc.reg_read(o.A.UC_ARM_REG_SP)
            self.log.append('%x,%x,%s,%x,%x,%x' % (pc, r[1], '.'.join('%x' % o.u32(r[2] + 4 * i) for i in range(4)), r[3], o.u32(sp), o.u32(sp + 4)))
            o.o.write(r[0], words(o.u32(o.u32(o.u32(SINGLETON) + 0x10) + 0x14), 0x1234))
        else:   # a clip is its own name here
            self.log.append('%x' % pc)
            uc.reg_write(o.A.UC_ARM_REG_R0, r[1])
        uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))

    # --- what is compared ---
    def _sound_user(self, at):
        u, read = self.orig.u32, self.orig.o.read
        pieces = [(at, bytes(read(at, 0x2C)))]
        file = u(at + 0xC)
        calls = 0
        if file:
            d = bytearray(read(file, 0x24))
            if u(file) == NO_SOUNDS:   # the rest is as the heap's memory was
                d[4:0x1C] = bytes(0x18)
            pieces.append((file, bytes(d)))
            if u(file) != NO_SOUNDS:
                h = u(file)
                end = 0x3C
                counts = [max(struct.unpack('<i', bytes(read(h + 0xC + 4 * i, 4)))[0], 0) for i in range(4)]
                for n, unit in zip(counts, (0xC, 0xC, 0x44, 0x3C)):
                    end += n * unit
                if counts[0] and not any(counts[1:]):   # sounds past the header's number of them
                    for i in range(counts[0]):
                        end = max(end, 0x3C + 0xC * counts[0] + 0x44 * (1 + struct.unpack('<h', bytes(read(h + 0x3C + 0xC * i + 0xA, 2)))[0]))
                pieces.append((h, bytes(read(h, end))))
                calls = counts[3]
        node = u(at + 0x14)
        while node != at + 0x10:
            pieces.append((node, bytes(read(node, 0x4C))))
            for off, size in ((0x24, 0xC * u(node + 0x28)), (0x2C, 8 * u(node + 0x30)), (0x34, calls)):
                if u(node + off) and size:
                    pieces.append((u(node + off), bytes(read(u(node + off), size))))
            node = u(node + 4)
        return pieces

    def _user(self, at):
        u, read = self.orig.u32, self.orig.o.read
        pieces = [(at, bytes(read(at, 0x34)))]
        file = u(at + 0xC)
        if file:
            d = bytearray(read(file, 0x28))
            if u(file) == NONE:   # the rest is as the heap's memory was
                d[8:0x20] = bytes(0x18)
            pieces.append((file, bytes(d)))
            if u(file) != NONE:
                pieces.append((u(file), bytes(read(u(file), u(u(file) + 0x14)))))
        calls, values = (u(u(file) + 4), u(u(file) + 8)) if file else (0, 0)
        node = u(at + 0x14)
        while node != at + 0x10:
            pieces.append((node, bytes(read(node, 0x5C))))
            for off, size in ((0x38, 0xC * u(node + 0x3C)), (0x54, 8 * calls), (0x58, 0x10 * values)):
                if u(node + off) and size:
                    d = bytearray(read(u(node + off), size))
                    if off == 0x38 and not self.real:   # what no code writes
                        for i in range(0, size, 0xC):
                            d[i + 4:i + 0xC] = bytes(8)
                    if off == 0x58:   # with no effect, its number is what a register held
                        for i in range(0, size, 0x10):
                            if not any(d[i + 4:i + 8]):
                                d[i + 8:i + 0xC] = bytes(4)
                    pieces.append((u(node + off), bytes(d)))
            node = u(node + 4)
        return pieces

    def _pieces(self):
        u, read = self.orig.u32, self.orig.o.read
        s = u(SINGLETON)
        if not s:
            return []
        pieces = [(s + 0x10, bytes(read(s + 0x10, 0x38)))]
        first, second = u(s + 0x10), u(s + 0x30)
        for pool, size, files in ((first, 0x40, 0x2C), (second, 0x28, 0x20)):
            if pool:
                pieces.append((pool, bytes(read(pool, size))))
                if u(pool + files):
                    pieces.append((u(u(pool + files) + 8), bytes(read(u(u(pool + files) + 8), 0x40))))
        if not u(s + 0x2C):   # let go of, with the world
            self.commons = []
        elif u(s + 0x2C) not in self.commons:   # each one there has been
            self.commons.append(u(s + 0x2C))
        for at in self.commons:
            pieces.append((at, bytes(read(at, 0x5C))))
        for k, at in sorted(self.things.items()):
            pieces += [(at, bytes(read(at, 0x40))),
                       (CLIPS + 0x200 * k + 0xA4, bytes(read(CLIPS + 0x200 * k + 0xA4, 4))),
                       (STATES + 0x200 * k + 0x10, bytes(read(STATES + 0x200 * k + 0x10, 4)))]
        node = u(first + 8) if first else 0
        while node and node != first + 4:
            pieces += self._user(node)
            node = u(node + 4)
        node = u(second + 8) if second else 0
        while node and node != second + 4:
            pieces += self._sound_user(node)
            node = u(node + 4)
        if self.real:
            pool = u(first + 0x14)
            for i in range(0x12C):
                if u(pool + 0x40 * i + 0x18) and (pool + 0x40 * i, 0x40) not in self.entries:
                    self.entries.append((pool + 0x40 * i, 0x40))
            pieces.append((NUMBER, bytes(read(NUMBER, 4))))
            pieces += [(SETS + SET_SIZE * i + off, bytes(read(SETS + SET_SIZE * i + off, size))) for i in range(4) for off, size in SET_PARTS]
        for at, size in self.entries:
            d = bytearray(read(at, size))
            if size == 0x40 and not any(d[0x20:0x24]):   # with no set, its generation is as the heap's memory was
                d[0x24:0x28] = bytes(4)
            pieces.append((at, bytes(d)))
        if self.counters:
            pieces.append((COUNTERS, bytes(read(COUNTERS, 0x3C0))))
        return pieces

    def _shown(self, answer='-'):
        o = self.orig
        o.bl = o.course._whole(dict(self._pieces()).items())
        log, self.log = self.log, []
        return '%s;%s' % (answer, ' '.join(log)), [o.course.heap], False

    def _text(self, name):
        """The name's address: a user's own in the first file for '#i', in the sounds' first for '$i'."""
        o = self.orig
        if name.startswith('$'):
            file = o.u32(o.u32(o.u32(o.u32(SINGLETON) + 0x30) + 0x20) + 8)
            file = o.u32(file)
            return file + 0x10 + 4 * o.u32(file + 0xC) + o.u32(file + o.u32(file + 0x10 + 4 * int(name[1:], 16)) + 8)
        if name.startswith('#'):
            file = o.u32(o.u32(o.u32(o.u32(SINGLETON) + 0x10) + 0x2C) + 8)
            file = o.u32(file)
            return file + o.u32(file + 0xC) + o.u32(file + 0x14 + 8 * int(name[1:], 16))
        at = self.names.setdefault(name, TEXTS + TEXT_SIZE * len(self.names))
        o.o.write(at, name.encode() + b'\0')
        return at

    def _thing(self):
        o = self.orig
        o.o.write(ARG, b'\x77' * 0x24)
        o.o.write(THING, words(VTABLE))
        o.o.write(VTABLE, words(CODE))
        o.o.write(SOUND_THING, words(SOUND_VTABLE))
        o.o.write(SOUND_VTABLE, words(0, 0, SOUND_CODE))
        o.put(CODE, 0xE12FFF1E)
        o.put(SOUND_CODE, 0xE12FFF1E)

    def _sound_link(self, name, heap, lists, b14, more=()):
        """0x004A72F4 for a user."""
        o = self.orig
        self._thing()
        o.call(MAKE_SOUND_ARG, [ARG, self._text(name), SOUND_THING])
        for i in range(0, len(more), 2):
            o.put(ARG + {'m': 8, 'p': 0xC}[more[i]], PLACES + 0x40 * int(more[i + 1], 16))
        o.put(ARG + 0x10, lists)
        o.o.write(ARG + 0x14, bytes([b14]))
        return o.course._in_heap(lambda: o.call(MAKE_SOUND, [o.u32(o.u32(SINGLETON) + 0x30), ARG, heap], budget=BUDGET))

    def _arg(self, name):
        o = self.orig
        self._thing()
        o.call(ARGUMENT, [ARG, name, THING])

    def op(self, kind, rest):
        o = self.orig
        w = rest.split()
        u, put, write = o.u32, o.put, o.o.write
        x = lambda i: int(w[i], 16)
        in_heap = lambda at, *args: o.course._in_heap(lambda: o.call(at, list(args), budget=BUDGET))
        nothing = ('-', [], False)
        if kind == 'lnasked':
            log, self.log = self.log, []
            return ' '.join(log) or '-', [], False
        self.log = []
        s = u(SINGLETON)
        first = u(s + 0x10) if s else 0
        if kind == 'lnread':
            how = w[0] if w else ''
            if how in ('pool1', 'pool2'):
                put(s + (0x10 if how == 'pool1' else 0x30), 0)
            elif how in ('room1', 'room2'):
                put(first + 0x2C if how == 'room1' else u(s + 0x30) + 0x20, 0)
            in_heap(READ, 0 if how == 'none' else s)
            return self._shown()
        if kind == 'lnwhole':
            return self._shown()[0], [], False
        if kind == 'lnsys':
            put(first + 0x20, o.effect.system if x(0) else 0)
            if x(0) == 2:
                put(u(u(o.effect.system + 0xC) + 4) + 0x18, 0)
            if x(0) == 3:
                put(o.effect.system + 0x10, -8)
            return nothing
        if kind == 'lnlist':
            if len(w) > 1:
                put(u(s + LISTS[w[0]]) + 4, x(1))
                return nothing
            put(s + LISTS[w[0]], 0)
            if w[0] == 'g':
                put(first + 0x28, 0)
            return nothing
        if kind == 'lncount':
            put(first + 0x24, COUNTERS)
            write(COUNTERS, bytes(0x3C8))
            write(TOLD, words(TOLD + 0x20))
            write(TOLD + 0x20, words(TOLD + 0x40))
            put(TOLD + 0x40, 0xE12FFF1E)
            put(COUNTERS + 0x3C4, TOLD if x(0) else 0)
            for i in range(6):
                c = COUNTERS + 0xA0 * i
                running, text = (x(1 + 2 * i), w[2 + 2 * i]) if len(w) > 2 * i + 2 else (0, '')
                write(c, bytes([running]))
                write(c + 4, words(FIXED_STRING, c + 0x10, 0x40) + text.encode() + b'\0')
                write(c + 0x50, words(FIXED_STRING, c + 0x5C, 0x40))
                put(c + 0x9C, i + 7)
            self.counters = True
            return nothing
        if kind == 'lnaudio':
            put(AUDIO_MGR, 0 if w[0] == 'no' else AUDIO)
            put(AUDIO + 0x1C, 0 if w[0] == 'noplayer' else PLAYER)
            put(PLAYER, PLAYER_VTABLE)
            put(PLAYER + 0x140, 0 if w[0] == 'nodata' else DATA)
            self.archive = int(w[0] != 'none')
            self.sounds = {w[i]: x(i + 1) for i in range(1, len(w), 2)}
            return nothing
        if kind == 'lnslink':
            return self._shown('%x' % self._sound_link(w[0], o.course.heap if x(1) else 0, x(2), x(3), w[4:]))
        if kind == 'lnemit':
            at = SETS + SET_SIZE * x(0)
            write(at, bytes(0x288))
            write(at, words(0, x(2), 0, x(1)))
            if len(w) > 3:
                write(at + 0x208, words(x(3), x(4)))
            return nothing
        if kind == 'lnreal':
            self.answering = self.real = True
            o.call(COLORS, [])
            return nothing
        if kind == 'lnover':
            self.over = {int(v, 16) for v in w}
            return nothing
        if kind == 'lnnumber':
            put(NUMBER, x(0))
            return nothing
        if kind == 'lnpool':
            if w[0] == 't':
                put(first + 0x38, 0)
            elif w[0] == 'x':
                put(first + 0x14, 0)
            else:
                write(first + 0x18, words(x(0), x(1)))
            return nothing
        if kind == 'lnpause':
            if w[0] == 'none':
                put(SOUND_SYSTEM, 0)
            else:
                write(u(SOUND_SYSTEM) + 0x79, bytes([x(0), x(1)]))
            return nothing
        if kind == 'lndone':
            o.call(END_EFFECT, [u(first + 0x14) + 0x40 * x(0)])
            return self._shown()
        if kind == 'lnfade':
            write(OUT, words(0 if w[0] == 'n' else u(first + 0x14) + 0x40 * x(0), x(1)))
            o.call(FADE_OUT, [OUT])
            return self._shown()
        if kind == 'lnmove':
            write(OUT, words(x(1), x(2), x(3)))
            if len(w) > 4:
                put(u(first + 0x14) + 0x40 * x(0) + 0x3C, x(4))
            o.call(PUT_AT, [u(first + 0x14) + 0x40 * x(0), OUT], budget=BUDGET)
            return self._shown()
        if kind == 'lnbare':
            if w[0] == 'c':
                put(s + 0x2C, 0)
            else:
                put(u(s + 0x2C) + 0x24, 0)
            return nothing
        if kind == 'lncommon':
            given = {w[i]: OUT + 0x20 + 0x10 * i for i in range(3, len(w), 4)}
            for i in range(3, len(w), 4):
                write(OUT + 0x20 + 0x10 * i, words(x(i + 1), x(i + 2), x(i + 3)))
            write(OUT, words(SAFE_STRING, self._text('' if w[0] == '-' else w[0]), given.get('p', 0), given.get('s', 0), x(1), x(2)))
            o.call(START_COMMON, [s, OUT], budget=BUDGET)
            return self._shown()
        if kind == 'lnrun':
            if w[0] == 'none':
                put(SINGLETON, 0)
            else:
                write(s + 0x298, bytes([x(0)]))
            return nothing
        if kind == 'lnjoint':
            write(ACTOR, bytes(0x40))
            put(ACTOR + 0x2C, 0 if w[0] == 'none' else MODEL)
            write(MODEL, bytes(0x178))
            write(MODEL + 0x16B, bytes([w[0] in ('skin', 'bare')]))
            put(MODEL + 0x24, 0 if w[0] == 'bare' else SKELETON)
            put(SKELETON + 0x14, MATRICES)
            self.joint = x(2) if len(w) > 2 else 0xFFFF
            got = o.call(PLACE_OF, [ACTOR, self._text(w[1])])
            log, self.log = self.log, []
            return '%s;%s' % ('own' if got == MODEL + 0x104 else 'j%x' % (got - MATRICES) if got else '0', ' '.join(log)), [], False
        if kind == 'lnworld':
            write(WORLD, bytes(0x80))
            put(WORLD_PTR, 0 if w[0] == 'none' else WORLD)
            if w[0] != 'none':
                write(WORLD + 0x18, bytes([x(0)]))
            return nothing
        if kind == 'lnplaces':
            self.places = {w[i]: x(i + 1) for i in range(0, len(w), 2)}
            return nothing
        if kind == 'lnanswer':
            self.answering = True
            return nothing
        if kind == 'lnback':
            self._arg(self._text('Name'))
            return bytes(o.o.read(ARG, 0x24)).hex(), [], False
        files = (u(first + 0x2C) if w[0] == 'e' else u(u(s + 0x30) + 0x20)) if kind in ('lnfind', 'lnput', 'lnfiles') else 0
        if kind == 'lnput':
            data = bytes.fromhex(w[1])
            at = in_heap(NEW, len(data))
            write(at, data)
            return self._shown('%x' % o.call(KEEP_EFFECTS if w[0] == 'e' else KEEP_SOUNDS, [files, at]))
        if kind == 'lnfiles':
            put(files + 4, x(1))
            return nothing
        if kind == 'lnset2':
            return '%x' % o.call(SET_NUMBER, [o.effect.system, self._text(' '.join(w[:-1])), x(-1)], budget=BUDGET), [], False
        if kind == 'lnlink':
            self._arg(self._text(w[0]))
            return self._shown('%x' % in_heap(LINK, first, ARG, o.course.heap if x(1) else 0))
        if kind == 'lnfind':
            at = o.call(FIND_EFFECTS if w[0] == 'e' else FIND_SOUNDS, [files, self._text(w[1])], budget=BUDGET)
            return '%x' % at, [], False
        k = x(0)
        if kind == 'lnmake':
            at = in_heap(NEW, 0x40)
            in_heap(MAKE, at)
            self.things[k] = at
            for area, size in ((CLIPS + 0x200 * k, 0x200), (STATES + 0x200 * k, 0x200)):
                write(area, bytes(size))
            return self._shown('%x' % at)
        at = self.things[k]
        if kind == 'lngive':
            if w[1] == 's':
                link = self._sound_link('Quiet', 0, 1, 0)
                put(at + 0x24, link)
                write(link + 0x1C, words(5, 5))
            elif w[1] == 'e':
                self._arg(self._text(w[2]))
                put(at + 0x20, in_heap(LINK, first, ARG, 0))
            elif w[1] == 'c':
                c = CLIPS + 0x200 * k
                put(at + 0x2C, c)
                write(c + 0xC, words(x(2), 0, c + 0x100))
                write(c + 0x100, words(c + 0x120, 0, x(4)))
                write(c + 0x120, w[3].encode() + b'\0')
            else:
                t = STATES + 0x200 * k
                put(at + 0x30, t)
                write(t + 4, bytes([x(2)]))
                write(t + 8, words(x(3), t + 0x40))
                for i, name in enumerate(w[4:]):
                    text = t + 0x40 + 0x24 * i
                    write(text, words(SAFE_STRING, text + 0xC) + words(0x18) + name.encode() + b'\0')
            return self._shown()
        if kind == 'lnagain':
            put(at + 0x20, 0)
            return nothing
        if kind == 'lnset':
            write(at + x(1), bytes([x(2)]))
            return nothing
        if kind == 'lnplay':
            write(STRING, words(SAFE_STRING, STRING + 0x10, 0, 0) + (b'' if w[1] == '-' else w[1].encode()) + b'\0')
            o.call(PLAY, [at, STRING, x(3)], [x(2)])
            return self._shown()
        if kind == 'lnoption':
            o.call(SET_OPTION, [at, x(1)])
            return self._shown()
        link = u(at + 0x20)
        if kind == 'lnplays':
            sound = w[1] == 's'
            link = u(at + 0x24) if sound else link
            size = 0x48 if sound else 0x40
            entry = u((u(s + 0x30) if sound else first) + 0x14) + size * x(2)
            if not sound:
                write(entry + 0x14, words(0 if w[3] == 'n' else u(link + 0x38) + 0xC * x(3), link, 6, 0 if w[4] == 'n' else SETS + SET_SIZE * x(4), x(5)))
                write(entry + 0x3C, words(0xFFFFFFF7))
            playing = link + (0x3C if sound else 0x44)
            o.call(INSERT, [playing, entry])
            put(playing + 8, u(playing + 8) + 1)
            if (entry, size) not in self.entries:
                self.entries.append((entry, size))
            return self._shown()
        if kind == 'lnslot':
            file = u(u(link + 0xC) + 0xC)
            put(u(link + 0x38) + 0xC * x(1), u(file + 0x18) + 0xC * x(2))
            for i in range(u(u(file) + 8) if u(link + 0x58) else 0):
                write(u(link + 0x58) + 0x10 * i + 4, words(u(first + 0x14) + 0x40 * 7, 9))
            return self._shown()
        if kind == 'lnstep':
            o.call(STEP_EFFECTS, [link], budget=BUDGET)
            return self._shown()
        if kind == 'lngo':
            o.call(GO, [at], budget=BUDGET)
            return self._shown()
        if kind == 'lnseen':
            put(at + 0x28, 0 if w[1] == 'n' else MODEL)
            if w[1] != 'n':
                write(MODEL + 0x30, bytes([x(1)]))
                write(MODEL + 0x168, bytes([x(2)]))
            return nothing
        if kind == 'lnat':
            put(u(link + 0x38) + 0xC * x(1) + 4, x(2))
            return nothing
        if kind == 'lnunseen':
            write(link + 0x42, bytes([x(1)]))
            return nothing
        if kind == 'lnwhere':
            write(link + 0x24, words(x(1), x(2), x(3)))
            return nothing
        if kind == 'lnkinds':
            put(u(link + 0xC) + 0x30, x(1))
            return nothing
        if kind == 'lnby':
            put(link + 0x30, 0)
            return nothing
        if kind == 'lnclose':
            o.call(CLOSE, [0 if w[1] == 'n' else u(link + 0x38) + 0xC * x(1), link])
            return self._shown()
        if kind == 'lnreset':
            o.call(RESET, [link])
            return self._shown()
        if kind == 'lnend':
            o.call(END, [at], budget=BUDGET)
            del self.things[k]
            return self._shown()
        if kind == 'lnbegin':
            write(OUT, bytes(8))
            o.call(START_EFFECT, [OUT, link, self._text(w[1])])
            return self._shown('%x,%x' % (u(OUT) - u(first + 0x14), u(OUT + 4)) if u(OUT) else 'none')
        if kind == 'lnfloor':
            o.call(START_GO, [at - 0x324])
            return self._shown()
        self._arg(self._text(w[1]))   # 'lnstart'
        for i in range(3, len(w), 2):
            if w[i] in 'mps':
                put(ARG + {'m': 8, 'p': 0xC, 's': 0x10}[w[i]], PLACES + 0x40 * x(i + 1))
            else:
                put(ARG + int(w[i], 16), x(i + 1))
        in_heap(START, at, ARG, SOUND_THING if x(2) else 0)
        return self._shown()
