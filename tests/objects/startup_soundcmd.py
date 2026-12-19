"""The sound commands (0x0032178C and the seventeen it runs; src/game/sound/sound_commands.cpp) on the original's side
of startup_run.py, after main has made the sound system:

  'scmd i a'       command i run with the argument a through the dispatcher (0x0032178C), on the sound system; then
                   the words the commands may change, whole: the singleton's +0x74, +0x76, +0x7F and +0x80, each third
                   music machine's +0x10, its state (+0x14: the frame count, the state and the one before) and
                   +0x38 to +0x6C, in the second machine's array order, each ring entry's
                   +0xF4, +0xF8 and +0x109, the second machine's second and third nodes' ramps (+0x04 to +0x13),
                   +0x128 and +0x1A8, the first machine's +0x58 to +0x63 and, with the object at 0x0070B728, its
                   flags (+0x48 to +0xC7); and, in the calls, 'sc:' with each
                   machine's handle (its sound's id, or -), each of the second machine's lists (its machines' places
                   in the array) and the ring's list (its entries' numbers, each with its handle's sound)
  'smove k l'      third machine k moved to the end of the second machine's list l (0 to 4)
  'sm3 k off v'    third machine k's word at off (38 to 5c), halfword (60, 62) or byte (64 to 6c) set to v
  'sm3h k id'      third machine k's handle given a new sound with the id
  'sring v [w]'    the ring's (+0x40) byte +0x84 set to v (and +0x85 to w)
  'sringl [h id e0 e4 b]'
                   a ring entry put at the end of the ring's list at +0x58 (offset +0x64), with a handle (+0x24) that
                   holds a new sound with the id when h is 1 and none when 0, +0xE0 e0, +0xE4 e4 and +0x109 b (all 0
                   when not given)
  'sinfo p u'      the archive's answers for any sound: its player id p (0x00569710; ffffffff: no such sound) and its
                   user parameter u (0x00569884), logged as 'pi:<archive>,<id>' and 'up:<archive>,<id>'
  'sid name i'     the archive's item `name` given the id i (the rest keep the one 'popen' sets)
  'slab name'      the archive's label for any item (0x0056CAD4), '-' for none
                   (in both names, '@n' stands for the n'th (hex) music name of the table at 0x00711EB0, '&nn' for
                   the nn'th of the field table at 0x007121C0, '$n' for the n'th text of 0x005382AC's code, '#n' for
                   the n'th name of the second machine's table at 0x00711E68 and '!' for the text in 0x00295ABC's
                   code, all read from the player's code.bin)
  'ssys off v'     the sound system's byte at off set to v
  'sm3s k id f'    the third machine's start (0x00258F5C) called on machine k with the second machine's actor
                   (+0x64), the id and the frames f; its answer, then the words and the calls as 'scmd' gives them
  'ssnd r v s'     the sound library's answers: a start's result r (0: started), what a sound's virtual +0x14
                   answers (v), and whether sounds are streams (s)
  'sscene k'       the object at 0x00709DF8 made with +0x18 the byte k, or none (ffffffff)
  'seng v'         the engine singleton's (0x00712468) byte +0x25 set to v ('bsing' makes the singleton)
  'sm2p'           the second machine's play by name (0x00297140) called with the name at 0x00711FB0 (as command 14
                   gives it); the index of the machine it answers in the second machine's array ('-' for none), then
                   the words and the calls as 'scmd' gives them
  'snode v'        the second machine's second node's value set to the float with bits v
  'sm2q name f a b'
                   the second machine's play (0x00294404) called with `name` (as 'sid'), the frames f and the marks a
                   (+0x68) and b (+0x69); its answer as 'sm2p' gives it, then the words and the calls
  'sm2i id h'      the second machine's play by id (0x00293DC0) with the hold h; the same
  'sm2x id f a'    the second machine's stop by id (0x00295D34) with the frames f and a (only the held ones); the words
                   and the calls
  'sm3n k id'      third machine k's start now (0x00258CF4) with the second machine's actor; its answer, the words and
                   the calls
  'sm3w k f'       third machine k's start or wait (0x00258520) with the frames f; the words and the calls
  'sm3c k id'      third machine k's choice of state (0x00257528) for the id; the words and the calls
  'sm3e k v'       third machine k's 0x00258ED4 with the float of bits v; the words and the calls
  'sm3st k n'      third machine k's state changed to n (0x0010CF7C on its +0x14); the words and the calls
  'sm2w off v'     the second machine's byte +0x1A4 or +0x1A5 (off 1a4, 1a5) or word +0x128 or +0x1A8 set to v
  'sbit v'         the first machine's setBit (0x00259CC4) with v; the words and the calls
  'sdemo v'        the demo (0x0070A210) made (1) or none (0)
  'ssave v'        the object at 0x0070B728 made with its flags clear and a +0x44 (an object of its own) when v is
                   not 0, or none (ffffffff)
  'srace k lo hi n'
                   the object at 0x0070D858 made with +0x70 the byte k, +0x2C0 the double word hi:lo and +0x2C8 n, or
                   none ('srace ffffffff')
  'slink p v'      the object at 0x0070FB60: none (p 0), with no +0x28 (1), or with a +0x28 whose +0x04 is the float of
                   bits v (2)
  'sstream ok l a b c'
                   the stream's answers for 0x0056A1A4: whether it read its info (ok), then its +0 (l, a byte), +4, +8
                   and +0xC

  'sscene k n a'   as 'sscene k', with the room's number (+0x1C) n and +0x20 the halfword a
  'smap k n c r g..'
                   the object at 0x0070C8E0 with the rows of kind k (as 0x00582260 reads it: 2 for 0x40 and up): its
                   +0x00 n, its count c and, when r is 1, rows with the sound groups g (none when r is 0); 'smap k'
                   alone: no object
  'sflag id v'     the flag id set (1) or cleared (0) in the object at 0x0070B728 (0x004CDF40)
  'spool h id e0 b'
                   an entry put at the end of the second list (+0x24, offset 8) of the sound system's pool at +0x3C,
                   with a handle that holds a new sound with the id when h is 1, +0xE0 e0 and +0x109 b
  'slinkk s'       Link's object (made by 'slink') given a +0x10 whose +0x40C's +0x28 is s ('slinkk ffffffff': none)
  'sroomm f [z]'   the room's music (0x0053900C) chosen with the flag f into a new FixedSafeString<64> (none when z
                   is 1); its answer and the name, then the words and the calls
  'sdark'          the dark field's rule (0x0058843C) for the room of 'sscene'; its answer
  'sm2h a'         the second machine's function at a called alone on it: its states' handlers (0x00295ABC,
                   0x00296434), its calls (0x002960B4, 0x0029699C, 0x002968E0, 0x00296844) or busy (0x00540988, its
                   answer); then the words and the calls
  'sm2st n'        the second machine's state changed to n (0x0010BC94 on its +0xC4); the words and the calls
  'sm2s name'      the sound system's 0x0058791C with `name` (as 'sid'): its answer
  'slinkd d'       Link's object (made by 'slink') given a +0x10 whose byte +0x598 is d (its +0x40C is not set up)
  'sworld v'       the object at 0x00706E20 made with no actors, or none (ffffffff)
  'sactor y k d e c'
                   an actor put in the next of its slots: of the class the type 0x006F64F4 names (y 1) or not (0),
                   its +0x2D0's +0x08 (its kind) k, +0x2D7 d, +0x2E0 e and +0x2CC c; 'sactor 2' leaves the slot null.
                   A kind of 'ka', 'kb' or 'kz' is the word at 0x00693814, 0x00693810 or 0x00693700 (read from the
                   player's code.bin)
  'ssavev v'       what the object at 0x0070B728's +0x44's virtual +0x2C answers, logged as
                   'sv:<the actor's number>'
  'slinkh v'       Link's object (made by 'slink') given a +0x1C whose +0x04 has the bits v
  'slinkc w'       Link's object given a +0x2C whose word is w
  'scred s f'      the scene (made by 'sscene') given a +0x14 whose +0xF4 is an object in state s (of 8, no handlers)
                   with +0x169 f; its state is among the words; 'scred ffffffff': no +0x14
  'spos p'         where the stream plays (0x0056A1C0's answer, logged as 'po:<id>')
  'sm1w off v'     the first machine's word at off set to v (+0x3C, +0x44 to +0x50, or +0xD8's four bytes)
  'sp24 v'         the archive player's (the sound system's +0x24) byte +0x148 set to v
  'ssysw off v'    the sound system's word at off set to v
  'sm3x k a'       third machine k's handler at a (one of M3_FUNCTIONS) called; the words and the calls
  'sm3l k p c'     third machine k's 0x002589F8 with the position p and c; the words and the calls
  'sm1x a'         the first machine's dungeon handler at a (one of M1_FUNCTIONS) called; the words and the calls
  'slink14 v'      Link's object (made by 'slink') given a +0x14 whose halfword +0x42 is v ('slink14 ffffffff': none)
  'smap1 p [k f c g...]'
                   the object at 0x0070C8E0 made with every flag clear: with no +0x40 (p 0), a +0x40 with no +0x10 (1)
                   or with one (2), and kind k's +0x00 f, count c and rows by group as 'smap' gives them; 'smap1
                   ffffffff': none
  'smapb b i'      flag i of the set b set: 0 the object's +0x76A4, 1 +0x40's +0x10's +0x1C, 2 +0x40's +0x13C, 3 its
                   +0x11C
  'sflagof i b'    0x005822A0 on the object with the flag i and the bank b: its answer
  'srec n'         the first machine's record (+0x78) given ring entry n as its +0x10 ('srec ffffffff': none)
  'sentv n v a b'  ring entry n's float +0x100 given the bits v, its bytes +0x108 a and +0x110 b

The static initializers 0x005E3428 (the names of rows 1 to 7 at 0x007120E4 and the name at 0x00711FB0) and 0x005C1AE4
(the room music's table entries the file leaves null) run before the first command, as it runs before main on the 3DS. The functions the commands reach that are not ported stop the
original as they stop ours. The library's item lookup is answered as 'popen' sets it (startup_soundprep.py) and
'sid' changes it, the sound's player and user parameter as 'sinfo' sets them.

nw::snd's sounds are the library's (src/game/sound/sound_library.h): the functions the game calls on them are hooked
(their code replaced by a return) and answered with made-up sounds (SOUNDS, each 0xB0 bytes: a vtable at +0 whose
+0x14 is a stub, the id at +0xAC), logged in the calls with the sounds by their ids: 'st:<actor>,<handle>,<id>,<info>'
(0x004090E0, the start info's words or 0; a sound that starts goes in the handle, else none), 'ss:' the same for
0x004090A0, 'sg:<id>' (0x0040D80C), 'cb:<id>,<v>' (0x0040D864), 'e4:<id>,<bits>' (0x0040D8C0), 'pz:<id>,<pause>,
<frames>' (0x0040DA3C), 'ri:<id>' (0x0056A1A4, answered as 'sstream' sets it), 'sp:<id>,<frames>'
(0x001110BC), 'v14:<id>' (the virtual +0x14), 'as:<id>' (0x00409BC8, - when the handle holds none), 'tv:<id>,<mask>,
<volume>,<frames>' (0x0040ECC8), 'sd:<id>' (0x00409B8C), 'lb:<archive>,<id>' (0x0056CAD4), 'vo:<id>,<volume>,
<frames>' (0x0040E1BC) and 'po:<id>' (0x0056A1C0, answered as 'spos' sets it).
"""
import struct

import arm_original

SOUND_PTR = 0x00711F50
SCENE_PTR = 0x00709DF8
MUSIC_NAMES = 0x00711EB0
FIELD_NAMES = 0x007121C0
ROOM_TEXTS = [0x005385F4, 0x0053860C, 0x00538940, 0x0053894C, 0x00538960, 0x00538EF8]
# The first machine's texts: the sounds of DungeonEast, DungeonWind, DungeonCastle and DungeonHera, and 0x00539024's two
M1_TEXTS = [0x00259E18, 0x0025A348, 0x0025A840, 0x0025A1C8, 0x006A44A8, 0x006A44B8]
MACHINE2_NAMES, MACHINE2_TEXT = 0x00711E68, 0x00295B54
M2_FUNCTIONS = (0x00295ABC, 0x00296434, 0x002960B4, 0x0029699C, 0x002968E0, 0x00296844, 0x00540988)
SOUND_PLAYS = 0x0058791C
MACHINE_START = 0x00258F5C
ENGINE_PTR = 0x00712468
DISPATCH = 0x0032178C
STATIC_INIT = 0x005E3428
STATIC_INIT_ROOM = 0x005C1AE4   # the room music's table entries the file leaves null
STOPS = [0x002DEB34, 0x002DF174, 0x001507D8, 0x001E0090]
OPS = ('scmd', 'smove', 'sm3', 'sm3h', 'sm3s', 'sring', 'sringl', 'sinfo', 'sid', 'slab', 'ssnd', 'sscene', 'seng',
       'ssys', 'sm2p', 'snode', 'sm2q', 'sm2i', 'sm2x', 'sm3n', 'sm3w', 'sm3c', 'sm3e', 'sbit', 'sdemo', 'ssave',
       'srace', 'slink', 'sstream', 'sm3st', 'sm2w', 'smap', 'sflag', 'spool', 'slinkk', 'sroomm', 'sdark', 'sm2h',
       'sm2s', 'slinkd', 'sm2st', 'sworld', 'sactor', 'ssavev', 'slinkh', 'slinkc', 'scred', 'spos', 'sm1w', 'sp24',
       'ssysw', 'sm3x', 'sm3l', 'sm1x', 'slink14', 'smap1', 'smapb', 'sflagof', 'srec', 'sentv')
INFO, USER_PARAM = 0x00569710, 0x00569884   # the archive's sound info and user parameter (startup_soundprep's ARCHIVE)
START, STOP, ATTACH, TRACKS, DETACH, LABEL = 0x004090E0, 0x001110BC, 0x00409BC8, 0x0040ECC8, 0x00409B8C, 0x0056CAD4
AT = arm_original.HEAP + 0x6C000        # apart from the other modules' areas (their AT)
ENTRIES, ENTRY_SIZE, MAX_ENTRIES = AT, 0x120, 4   # an entry is read to +0x110 (0x001E0634)
ENTRY_HANDLES = AT + 0x480
VTABLE = AT + 0x4C0
LABEL_TEXT = AT + 0x500
SCENE = AT + 0x580
SOUNDS, SOUND_SIZE, MAX_SOUNDS = AT + 0x600, 0xB0, 24
SAVE, LINK, LINK_PART, DEMO = AT + 0x1680, AT + 0x1750, AT + 0x1780, AT + 0x1790
NAME_TEXT, NAME2 = AT + 0x17A0, AT + 0x17F0   # 'sm2q': the name's text and a sead::SafeString over it
RACE = AT + 0x1800                            # 0x2D0 bytes
SAVE_PTR, RACE_PTR, LINK_PTR, DEMO_PTR = 0x0070B728, 0x0070D858, 0x0070FB60, 0x0070A210
MAP, ROWS, BUFFER, LINK_KIND = AT + 0x1B00, AT + 0x1C00, AT + 0x1D00, AT + 0x1D60   # 'smap', 'sroomm', 'slinkk'
POOL, POOL_HANDLES, MAX_POOL = AT + 0x1D70, AT + 0x1F90, 2   # 'spool': entries 0x110 apart, to AT + 0x1F98
LINK_BYTE = AT + 0x1FA0                                    # 'slinkd': +0x10's byte +0x598
MAP_PTR, SET_FLAG, STRING64, ROOM_MUSIC, DARK_RULE = 0x0070C8E0, 0x004CDF40, 0x00689024, 0x0053900C, 0x0058843C
START2, PREPARED, CMD0B, SET_E4, PAUSE, STREAM_INFO = 0x004090A0, 0x0040D80C, 0x0040D864, 0x0040D8C0, 0x0040DA3C, \
    0x0056A1A4
PLAY, PLAY_ID, STOP_ID, START_NOW, START_WAIT, CHOOSE, SET_E4_M3, SET_BIT = 0x00294404, 0x00293DC0, 0x00295D34, \
    0x00258CF4, 0x00258520, 0x00257528, 0x00258ED4, 0x00259CC4
NAME_STRING = AT + 0x5C0                  # a sead::SafeString for 'sm2p': its vtable and the name
PLAY_BY_NAME, SAFE_STRING_VTABLE, NAME_00711FB0 = 0x00297140, 0x006F5988, 0x00711FB0
SLOT_V14 = 9                            # the stub for the sounds' virtual +0x14 (arm_original's stub slots)
# The first machine's dungeon handlers' objects: the map object 'smap1' makes (0x76C4 bytes), its +0x40 and that one's
# +0x10, and Link's +0x14 ('slink14')
M1F = arm_original.HEAP + 0x80000
MAP1_40, MAP1_40_10, LINK_14 = M1F + 0x7800, M1F + 0x7980, M1F + 0x79C0
M1_FUNCTIONS = (0x00259D28, 0x0025A258, 0x00259E44, 0x0025A668, 0x0025A4B0)
FLAG_OF = 0x005822A0
# The third machine's handlers' objects, apart from startup_effect's area (HEAP + 0x70000)
M3F = arm_original.HEAP + 0x78000
WORLD = M3F - 0x3DBBC                         # the object at 0x00706E20: only +0x3DBBC to +0x3DBCB are written
SLOTS, MAX_ACTORS = M3F + 0x20, 8             # its actors' slots
ACTOR_VT_YES, ACTOR_VT_NO = M3F + 0x40, M3F + 0x60   # slot 0, the type check: answers 1 or 0
SAVE_VT = M3F + 0x80                          # the save object's +0x44's vtable: +0x2C the stub SLOT_SAVE
SAVE44 = M3F + 0xB0                           # 'ssave': the object its +0x44 points to (none for 0)
INFOS = M3F + 0x100                           # the actors' +0x2D0 objects, 0x10 apart
ACTORS, ACTOR_SIZE = M3F + 0x200, 0x300
LINK_1C, LINK_2C = M3F + 0x1A00, M3F + 0x1A10   # 'slinkh', 'slinkc'
CRED_Y, CRED_X, CRED_TABLES = M3F + 0x1A20, M3F + 0x1B20, M3F + 0x1D00   # 'scred': the scene's +0x14 and its +0xF4
WORLD_PTR = 0x00706E20
SLOT_YES, SLOT_NO, SLOT_SAVE = 10, 11, 12
M3_FUNCTIONS = (0x00257A68, 0x0025808C, 0x002587A8, 0x002583E4, 0x0025915C, 0x002585A0, 0x0025862C, 0x00258890,
                0x00258B6C)
CHECK_LOOP, POSITION, VOLUME = 0x002589F8, 0x0056A1C0, 0x0040E1BC
ACTOR_KINDS = {'ka': 0x00693814, 'kb': 0x00693810, 'kz': 0x00693700}   # 'sactor': the kinds the handlers look for
BX_LR = 0xE12FFF1E


class SoundCommands:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.hooks, self.info_hooks, self.lib_hooks = [], [], []
        self.patched = {}
        self.reset()

    def reset(self):
        self.close()
        self.info = (0xFFFFFFFF, 0)
        self.label = None
        self.answers = (0, 0, 0)   # the start's result, the virtual +0x14's answer, streams
        self.stream = (0, 0, 0, 0, 0)
        self.sounds = 0
        self.entries = 0
        self.pool = 0
        self.position = 0
        self.save_answer = 0
        self.actors = 0

    def close(self):
        for h in self.hooks + self.info_hooks + self.lib_hooks:
            self.orig.uc.hook_del(h)
        for a, v in self.patched.items():
            self.orig.o.write(a, v)
        if self.patched:
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.info_hooks, self.lib_hooks, self.patched = [], [], [], {}

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        o.call(STATIC_INIT, [])
        o.call(STATIC_INIT_ROOM, [])
        for a in STOPS:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, self._stop(a), None, a, a))
        self._library()
        if not self.info_hooks:
            self._install_info()

    def _patch(self, a, handler, ret=True):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        if ret:
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
        self.lib_hooks.append(o.uc.hook_add(UC_HOOK_CODE, handler, None, a, a))

    def _install_info(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig
        for a, h in ((INFO, self.on_info), (USER_PARAM, self.on_user_param)):
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.info_hooks.append(o.uc.hook_add(UC_HOOK_CODE, h, None, a, a))
        o.uc.ctl_flush_tb()

    def _install_library(self):
        o = self.orig
        for a, h in ((START, self.on_start), (STOP, self.on_stop), (ATTACH, self.on_attach), (TRACKS, self.on_tracks),
                     (DETACH, self.on_detach), (START2, self.on_start2), (PREPARED, self.on_prepared),
                     (CMD0B, self.on_cmd0b), (SET_E4, self.on_e4), (PAUSE, self.on_pause),
                     (STREAM_INFO, self.on_stream_info), (POSITION, self.on_position), (VOLUME, self.on_volume)):
            self._patch(a, h)
        self._patch(LABEL, self.on_label, ret=False)   # left to run when there is no archive: it reads through null
        stub = o.o.stub([BX_LR], slot=SLOT_V14)
        self._patch(stub, self.on_v14, ret=False)
        o.o.write(VTABLE, bytes(0x20))
        o.put(VTABLE + 0x14, stub)
        save = o.o.stub([BX_LR], slot=SLOT_SAVE)
        self._patch(save, self.on_save_virtual, ret=False)
        o.o.write(SAVE_VT, bytes(0x30))
        o.put(SAVE_VT + 0x2C, save)
        o.uc.ctl_flush_tb()

    def _library(self):
        if not self.lib_hooks:
            self._install_library()

    def _library_all(self):
        if not self.hooks:
            self._install()

    def answer_machine(self, r0):
        """A machine the second machine answers, by its index in its array ('-' for none); then the words."""
        ms = self.machines()[0]
        self.after()
        return ('%x' % ms.index(r0)) if r0 in ms else ('-' if r0 == 0 else 'bad:%x' % r0)

    # --- the made-up sounds ---
    def new_sound(self, ident):
        o = self.orig
        if self.sounds >= MAX_SOUNDS:
            raise RuntimeError('startup_soundcmd: more than %d sounds' % MAX_SOUNDS)
        at = SOUNDS + SOUND_SIZE * self.sounds
        self.sounds += 1
        o.o.write(at, bytes(SOUND_SIZE))
        o.put(at, VTABLE)
        o.put(at + 0xAC, ident)
        return at

    def sound_id(self, sound):
        return '%x' % self.orig.u32(sound + 0xAC) if sound else '-'

    def on_info(self, uc, pc, size, user):   # 0x00569710(archive, id, info): +4 of the info is the player
        o = self.orig
        o.calls.append('pi:%x,%x' % (o.reg(0), o.reg(1)))
        if self.info[0] == 0xFFFFFFFF:
            return o.ret(0)
        o.put(o.reg(2) + 4, self.info[0])
        o.ret(1)

    def on_user_param(self, uc, pc, size, user):
        o = self.orig
        o.calls.append('up:%x,%x' % (o.reg(0), o.reg(1)))
        o.ret(self.info[1])

    def on_start(self, uc, pc, size, user, tag='st'):   # (actor, handle, id, info)
        o = self.orig
        info = o.reg(3)
        text = '0'
        if info:
            u, b = o.u32, lambda at: o.o.read(at, 1)[0]
            words = [u(info), b(info + 4), u(info + 8)] + [u(info + k) for k in range(0x18, 0x3C, 4)] + \
                [b(info + 0x3C), b(info + 0x3D), u(info + 0x44)]
            text = '.'.join('%x' % w for w in words)
        o.calls.append('%s:%x,%x,%x,%s' % (tag, o.reg(0), o.reg(1), o.reg(2), text))
        result = self.answers[0]
        o.put(o.reg(1), self.new_sound(o.reg(2)) if result == 0 else 0)
        o.ret(result)

    def on_start2(self, uc, pc, size, user):
        self.on_start(uc, pc, size, user, 'ss')

    def on_prepared(self, uc, pc, size, user):   # (sound)
        self.orig.calls.append('sg:%s' % self.sound_id(self.orig.reg(0)))

    def on_cmd0b(self, uc, pc, size, user):   # (sound, value)
        o = self.orig
        o.calls.append('cb:%s,%x' % (self.sound_id(o.reg(0)), o.reg(1) & 0xFF))

    def on_e4(self, uc, pc, size, user):   # (sound), the value in s0
        o = self.orig
        o.calls.append('e4:%s,%x' % (self.sound_id(o.reg(0)), o.uc.reg_read(o.A.UC_ARM_REG_S0)))

    def on_pause(self, uc, pc, size, user):   # (sound, pause, frames)
        o = self.orig
        o.calls.append('pz:%s,%x,%x' % (self.sound_id(o.reg(0)), o.reg(1) & 0xFF, o.reg(2)))

    def on_stream_info(self, uc, pc, size, user):   # (stream, info)
        o = self.orig
        o.calls.append('ri:%s' % self.sound_id(o.reg(0)))
        ok, loop, a, b, c = self.stream
        if ok:
            o.o.write(o.reg(1), struct.pack('<bxxxIII', ((loop & 0xFF) ^ 0x80) - 0x80, a, b, c))
        o.ret(1 if ok else 0)

    def on_position(self, uc, pc, size, user):   # (stream)
        o = self.orig
        o.calls.append('po:%s' % self.sound_id(o.reg(0)))
        o.ret(self.position)

    def on_volume(self, uc, pc, size, user):   # (sound, frames), the volume in s0
        o = self.orig
        volume = o.uc.reg_read(o.A.UC_ARM_REG_S0)
        o.calls.append('vo:%s,%x,%x' % (self.sound_id(o.reg(0)), volume, o.reg(1)))

    def on_save_virtual(self, uc, pc, size, user):   # (save object, actor)
        o = self.orig
        o.calls.append('sv:%x' % ((o.reg(1) - ACTORS) // ACTOR_SIZE))
        o.ret(self.save_answer)

    def on_stop(self, uc, pc, size, user):   # (sound, frames)
        o = self.orig
        o.calls.append('sp:%s,%x' % (self.sound_id(o.reg(0)), o.reg(1)))

    def on_v14(self, uc, pc, size, user):
        o = self.orig
        o.calls.append('v14:%s' % self.sound_id(o.reg(0)))
        o.ret(self.answers[1])

    def on_attach(self, uc, pc, size, user):   # (stream handle, handle): the handle's sound when it is a stream
        o = self.orig
        h, sound = o.reg(0), o.u32(o.reg(1)) if o.reg(1) else 0
        o.calls.append('as:%s' % self.sound_id(sound))
        o.put(h, sound if sound and self.answers[2] else 0)
        o.ret(h)

    def on_tracks(self, uc, pc, size, user):   # (stream, mask, frames), the volume in s0
        o = self.orig
        volume = o.uc.reg_read(o.A.UC_ARM_REG_S0)
        o.calls.append('tv:%s,%x,%x,%x' % (self.sound_id(o.reg(0)), o.reg(1), volume, o.reg(2)))

    def on_detach(self, uc, pc, size, user):
        o = self.orig
        o.calls.append('sd:%s' % self.sound_id(o.u32(o.reg(0))))
        o.put(o.reg(0), 0)

    def on_label(self, uc, pc, size, user):   # (archive, id)
        o = self.orig
        if not o.reg(0):
            return
        o.calls.append('lb:%x,%x' % (o.reg(0), o.reg(1)))
        o.ret(LABEL_TEXT if self.label is not None else 0)
        o.uc.reg_write(o.A.UC_ARM_REG_PC, o.uc.reg_read(o.A.UC_ARM_REG_LR))

    def _stop(self, at):
        def hook(uc, pc, size, user):
            raise self.fault('notported@%x' % at)
        return hook

    def machines(self):
        o = self.orig
        m2 = o.u32(o.u32(SOUND_PTR) + 0x4C)
        return [o.u32(o.u32(m2 + 8) + 4 * i) for i in range(o.u32(m2))], m2

    def walk(self, head):
        o = self.orig
        out, n = [], o.u32(head + 4)
        while n != head:
            out.append(n)
            n = o.u32(n + 4)
        return out

    def summary(self):
        o = self.orig
        ms, m2 = self.machines()
        parts = ['h' + ','.join(self.sound_id(o.u32(m + 0xC)) for m in ms)]
        for i in range(5):
            parts.append('L%d=%s' % (i, ','.join('%x' % ms.index(n) for n in self.walk(m2 + 0x14 + 0x10 * i))))
        ring = o.u32(o.u32(SOUND_PTR) + 0x40) + 0x58
        parts.append('R=' + ','.join('%x:%s' % ((n - ENTRIES) // ENTRY_SIZE, self.sound_id(o.u32(o.u32(n + 0x24))))
                                     for n in self.walk(ring)))
        return 'sc:' + ' '.join(parts)

    def name(self, spec):
        """`spec` with each '@n' replaced by the n'th music name of the table at 0x00711EB0, each '&nn' by the nn'th of
        the field table at 0x007121C0, each '$n' by the n'th of the texts in 0x005382AC's code (ROOM_TEXTS), each '#n'
        by the n'th of the second machine's names (MACHINE2_NAMES), each '!' by the text at MACHINE2_TEXT and each '%n'
        by the n'th of the first machine's texts (M1_TEXTS)."""
        o = self.orig
        out, i = '', 0
        while i < len(spec):
            if spec[i] == '@':
                out += o.cstr(o.u32(MUSIC_NAMES + 4 * int(spec[i + 1], 16)))
                i += 2
            elif spec[i] == '&':
                out += o.cstr(o.u32(FIELD_NAMES + 4 * int(spec[i + 1:i + 3], 16)))
                i += 3
            elif spec[i] == '$':
                out += o.cstr(ROOM_TEXTS[int(spec[i + 1], 16)])
                i += 2
            elif spec[i] == '#':
                out += o.cstr(o.u32(MACHINE2_NAMES + 4 * int(spec[i + 1], 16)))
                i += 2
            elif spec[i] == '!':
                out += o.cstr(MACHINE2_TEXT)
                i += 1
            elif spec[i] == '%':
                out += o.cstr(M1_TEXTS[int(spec[i + 1], 16)])
                i += 2
            else:
                out += spec[i]
                i += 1
        return out

    def after(self):
        """The words a command may change, as blocks, and the handles and lists in the calls."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        pieces = [(s + 0x74, 4), (s + 0x7F, 2)]
        for m in self.machines()[0]:
            pieces += [(m + 0x10, 1), (m + 0x14, 6), (m + 0x38, 0x35)]
        pieces.append((o.u32(s + 0x50) + 0x58, 0xC))   # the first machine's bits
        pieces += [(self.machines()[1] + 0x128, 4), (self.machines()[1] + 0x1A8, 4)]
        if o.u32(SAVE_PTR):
            pieces.append((SAVE + 0x48, 0x80))
        for e in range(self.entries):
            at = ENTRIES + ENTRY_SIZE * e
            pieces += [(at + 0xF4, 8), (at + 0x109, 1)]
        pieces.append((o.u32(o.u32(self.machines()[1] + 0x16C) + 4) + 4, 0x10))   # the second node's ramp
        pieces.append((o.u32(o.u32(self.machines()[1] + 0x16C) + 8) + 4, 0x10))   # the third's
        m2 = self.machines()[1]
        pieces += [(m2 + 0xC4, 6), (m2 + 0x1A4, 2)]   # its state, +0x1A4 and +0x1A5
        if o.u32(m2 + 0x178) > 1:
            pieces.append((o.u32(o.u32(m2 + 0x180) + 4) + 4, 0x10))   # its second ramp
        if o.u32(SCENE_PTR) and o.u32(SCENE + 0x14):
            pieces.append((CRED_X + 0x10, 6))   # the credits' state
        if o.u32(m2 + 0x178) > 2:
            pieces.append((o.u32(o.u32(m2 + 0x180) + 8) + 4, 0x10))   # its third ramp
        pool = o.u32(s + 0x38)
        pieces += [(pool + 0x60, 0x10), (pool + 0x78, 0x10), (pool + 0x8C, 8)]   # +0x38's two ramps and values
        part18 = o.u32(o.u32(s + 0x34) + 0x18)
        pieces += [(part18 + 0x2C, 0x10), (part18 + 0x40, 8)]                 # +0x34's +0x18's ramp and values
        for e in range(self.entries):
            pieces.append((ENTRIES + ENTRY_SIZE * e + 0x100, 8))
        part24 = o.u32(s + 0x24)
        for i in (4, 8, 9, 10):   # the sound players' volume ramps that 0x004EB970 and 0x004EBFFC set
            if i < o.u32(part24 + 0x16C):
                pieces.append((o.u32(o.u32(part24 + 0x174) + 4 * i) + 4, 0x10))
        o.bl = ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))
        o.calls.append(self.summary())

    def op(self, kind, rest):
        o = self.orig
        args = rest.split()
        s = o.u32(SOUND_PTR)
        if kind == 'sid':
            o.prep.ids[self.name(args[0])] = int(args[1], 16)
            return '-', [], False
        if kind == 'slab':
            self.label = None if args[0] == '-' else self.name(args[0])
            if self.label is not None:
                o.o.write(LABEL_TEXT, self.label.encode() + b'\0')
            self._library()
            return '-', [], False
        if kind == 'sm2s':
            self._library_all()
            o.o.write(NAME_TEXT, self.name(args[0]).encode() + b'\0')
            o.o.write(NAME2, struct.pack('<II', SAFE_STRING_VTABLE, NAME_TEXT))
            return '%x' % (o.call(SOUND_PLAYS, [s, NAME2]) & 0xFF), [], False
        if kind == 'sm2q':
            self._library_all()
            ms, m2 = self.machines()
            text = self.name(args[0]).encode()
            o.o.write(NAME_TEXT, text + b'\0')
            o.o.write(NAME2, struct.pack('<II', SAFE_STRING_VTABLE, NAME_TEXT))
            f, a, b = [int(w, 16) for w in args[1:4]]
            return self.answer_machine(o.call(PLAY, [m2, NAME2, f, a, b])), [], False
        if kind == 'sactor':
            vals = [o.u32(ACTOR_KINDS[w]) if w in ACTOR_KINDS else int(w, 16) for w in args]
            y, kind_, d7, e0, cc = (vals + [0] * 5)[:5]
            if self.actors >= MAX_ACTORS:
                raise RuntimeError('startup_soundcmd: more than %d actors' % MAX_ACTORS)
            i = self.actors
            self.actors += 1
            if y == 2:
                o.put(SLOTS + 4 * i, 0)
            else:
                at = ACTORS + ACTOR_SIZE * i
                o.o.write(at, bytes(ACTOR_SIZE))
                o.put(at, ACTOR_VT_YES if y else ACTOR_VT_NO)
                o.o.write(INFOS + 0x10 * i, bytes(0x10))
                o.put(INFOS + 0x10 * i + 8, kind_)
                o.put(at + 0x2D0, INFOS + 0x10 * i)
                o.o.write(at + 0x2D7, bytes([d7 & 0xFF]))
                o.put(at + 0x2E0, e0)
                o.put(at + 0x2CC, cc)
                o.put(SLOTS + 4 * i, at)
            o.put(WORLD + 0x3DBC8, SLOTS + 4 * self.actors)
            return '-', [], False
        words = [int(w, 16) for w in args]
        if kind == 'scmd':
            if not self.hooks:
                self._install()
            o.call(DISPATCH, [s, words[0], words[1]])
            self.after()
            return '-', [], False
        if kind == 'sm3s':
            if not self.hooks:
                self._install()
            k, ident, frames = words
            ms, m2 = self.machines()
            r0 = o.call(MACHINE_START, [ms[k], m2 + 0x64, ident, frames])
            self.after()
            return '%x' % (r0 & 0xFF), [], False
        if kind == 'sm2p':
            if not self.hooks:
                self._install()
            ms, m2 = self.machines()
            o.o.write(NAME_STRING, struct.pack('<II', SAFE_STRING_VTABLE, o.u32(NAME_00711FB0)))
            r0 = o.call(PLAY_BY_NAME, [m2, NAME_STRING])
            self.after()
            return ('%x' % ms.index(r0)) if r0 in ms else ('-' if r0 == 0 else 'bad:%x' % r0), [], False
        if kind == 'sm2w':
            off, v = words
            m2 = self.machines()[1]
            if off in (0x1A4, 0x1A5):
                o.o.write(m2 + off, bytes([v & 0xFF]))
            else:
                o.put(m2 + off, v)
            return '-', [], False
        if kind in ('sm2i', 'sm2x', 'sm3n', 'sm3w', 'sm3c', 'sm3e', 'sbit', 'sm3st'):
            self._library_all()
            ms, m2 = self.machines()
            if kind == 'sm2i':
                return self.answer_machine(o.call(PLAY_ID, [m2, words[0], words[1]])), [], False
            if kind == 'sm2x':
                o.call(STOP_ID, [m2, words[0], words[1], words[2]])
            elif kind == 'sm3n':
                r0 = o.call(START_NOW, [ms[words[0]], m2 + 0x64, words[1]])
                self.after()
                return '%x' % (r0 & 0xFF), [], False
            elif kind == 'sm3w':
                o.call(START_WAIT, [ms[words[0]], words[1]])
            elif kind == 'sm3st':
                o.call(0x0010CF7C, [ms[words[0]] + 0x14, words[1]])
            elif kind == 'sm3c':
                o.call(CHOOSE, [ms[words[0]], words[1]])
            elif kind == 'sm3e':
                o.call(SET_E4_M3, [ms[words[0]]], [words[1]])
            else:
                o.call(SET_BIT, [o.u32(s + 0x50), words[0]])
            self.after()
            return '-', [], False
        if kind == 'sdemo':
            o.put(DEMO_PTR, DEMO if words[0] else 0)
            return '-', [], False
        if kind == 'ssave':
            if words[0] == 0xFFFFFFFF:
                o.put(SAVE_PTR, 0)
            else:
                o.o.write(SAVE, bytes(0xC8))
                o.put(SAVE44, SAVE_VT)
                o.put(SAVE + 0x44, SAVE44 if words[0] else 0)
                o.put(SAVE_PTR, SAVE)
            return '-', [], False
        if kind == 'srace':
            if words[0] == 0xFFFFFFFF:
                o.put(RACE_PTR, 0)
            else:
                o.o.write(RACE, bytes(0x2D0))
                o.o.write(RACE + 0x70, bytes([words[0] & 0xFF]))
                o.put(RACE + 0x2C0, words[1])
                o.put(RACE + 0x2C4, words[2])
                o.put(RACE + 0x2C8, words[3])
                o.put(RACE_PTR, RACE)
            return '-', [], False
        if kind == 'slink':
            p, v = words
            o.o.write(LINK, bytes(0x30))
            o.put(LINK + 0x28, LINK_PART if p == 2 else 0)
            o.put(LINK_PART + 4, v)
            o.put(LINK_PTR, LINK if p else 0)
            return '-', [], False
        if kind == 'smap':
            if len(words) == 1:
                o.put(MAP_PTR, 0)
                return '-', [], False
            k = words[0] if words[0] < 0x40 else 2
            o.o.write(MAP, bytes(0xF0))
            o.put(MAP, words[1])
            o.put(MAP + 0xE8, words[2])
            o.put(MAP + 0xEC, ROWS if words[3] else 0)
            o.o.write(ROWS, bytes(0x100))
            for i, g in enumerate(words[4:]):
                o.o.write(ROWS + 0x20 * i, struct.pack('<I', g) + bytes(0x1C))
            o.put(MAP_PTR, (MAP - 0x44 - 0x16C * k) & 0xFFFFFFFF)
            return '-', [], False
        if kind == 'sflag':
            o.call(SET_FLAG, [SAVE, words[0], words[1]])
            return '-', [], False
        if kind == 'spool':
            h, ident, e0, b = (words + [0] * 4)[:4]
            if self.pool >= MAX_POOL:
                raise RuntimeError('startup_soundcmd: more than %d pool entries' % MAX_POOL)
            at, handle = POOL + ENTRY_SIZE * self.pool, POOL_HANDLES + 4 * self.pool
            self.pool += 1
            o.o.write(at, bytes(0x10A))
            o.put(at + 0x24, handle)
            o.put(at + 0xE0, e0)
            o.o.write(at + 0x109, bytes([b & 0xFF]))
            if h:
                self._library()
            o.put(handle, self.new_sound(ident) if h else 0)
            head = o.u32(s + 0x3C) + 0x24
            o.call(0x0010F1DC, [head, at + 8])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sm2h':
            self._library_all()
            a = words[0]
            if a not in M2_FUNCTIONS:
                raise RuntimeError('startup_soundcmd: 0x%08X is not one of the second machine\'s functions' % a)
            r0 = o.call(a, [self.machines()[1]])
            self.after()
            return ('%x' % (r0 & 0xFF)) if a == 0x00540988 else '-', [], False
        if kind == 'sm2st':
            self._library_all()
            o.call(0x0010BC94, [self.machines()[1] + 0xC4, words[0]])
            self.after()
            return '-', [], False
        if kind == 'slinkd':
            o.put(LINK + 0x10, LINK_BYTE - 0x598)
            o.o.write(LINK_BYTE, bytes([words[0] & 0xFF]))
            return '-', [], False
        if kind == 'slinkk':
            o.put(LINK + 0x10, 0 if words[0] == 0xFFFFFFFF else LINK_KIND - 0x434)
            o.put(LINK_KIND, words[0])
            return '-', [], False
        if kind == 'sroomm':
            self._library_all()
            o.call(STRING64, [BUFFER])
            r0 = o.call(ROOM_MUSIC, [o.u32(s + 0x50), 0 if words[1:2] == [1] else BUFFER, words[0]])
            self.after()
            return '%x:%s' % (r0 & 0xFF, o.cstr(BUFFER + 0xC)), [], False
        if kind == 'sdark':
            self._library_all()
            return '%x' % (o.call(DARK_RULE, [s, SCENE + 0x18]) & 0xFF), [], False
        if kind == 'sstream':
            self.stream = tuple(words[:5])
            self._library()
            return '-', [], False
        if kind == 'snode':
            ms, m2 = self.machines()
            o.put(o.u32(o.u32(m2 + 0x16C) + 4) + 4, words[0])
            return '-', [], False
        if kind == 'ssys':
            o.o.write(s + words[0], bytes([words[1] & 0xFF]))
            return '-', [], False
        if kind == 'smove':
            k, l = words
            ms, m2 = self.machines()
            node = ms[k]
            # its list: the one whose count drops, found by walking each (the node's own list is not kept)
            for i in range(5):
                head = m2 + 0x14 + 0x10 * i
                if node in self.walk(head):
                    o.call(0x0010F1F8, [node])   # erase_
                    o.put(head + 8, o.u32(head + 8) - 1)
                    break
            head = m2 + 0x14 + 0x10 * l
            o.call(0x0010F1DC, [head, node])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sm3':
            k, off, v = words
            m = self.machines()[0][k]
            if off < 0x60:
                o.put(m + off, v)
            elif off < 0x64:
                o.o.write(m + off, struct.pack('<H', v & 0xFFFF))
            else:
                o.o.write(m + off, bytes([v & 0xFF]))
            return '-', [], False
        if kind == 'sm3h':
            k, ident = words
            self._library()
            o.put(self.machines()[0][k] + 0xC, self.new_sound(ident))
            return '-', [], False
        if kind == 'sring':
            o.o.write(o.u32(s + 0x40) + 0x84, bytes(w & 0xFF for w in words[:2]))
            return '-', [], False
        if kind == 'sringl':
            h, ident, e0, e4, b = (words + [0] * 5)[:5]
            if self.entries >= MAX_ENTRIES:
                raise RuntimeError('startup_soundcmd: more than %d ring entries' % MAX_ENTRIES)
            at, handle = ENTRIES + ENTRY_SIZE * self.entries, ENTRY_HANDLES + 4 * self.entries
            self.entries += 1
            o.o.write(at, bytes(ENTRY_SIZE))
            o.put(at + 0x24, handle)
            o.put(at + 0xE0, e0)
            o.put(at + 0xE4, e4)
            o.o.write(at + 0x109, bytes([b & 0xFF]))
            if h:
                self._library()
            o.put(handle, self.new_sound(ident) if h else 0)
            head = o.u32(s + 0x40) + 0x58
            o.call(0x0010F1DC, [head, at])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sinfo':
            self.info = (words[0], words[1])
            if not self.info_hooks:
                self._install_info()
            return '-', [], False
        if kind == 'ssnd':
            self.answers = tuple(words[:3])
            self._library()
            return '-', [], False
        if kind == 'sscene':
            if words[0] == 0xFFFFFFFF:
                o.put(SCENE_PTR, 0)
            else:
                o.o.write(SCENE, bytes(0x24))
                o.o.write(SCENE + 0x18, bytes([words[0] & 0xFF]))
                if len(words) > 2:
                    o.put(SCENE + 0x1C, words[1])
                    o.o.write(SCENE + 0x20, struct.pack('<H', words[2] & 0xFFFF))
                o.put(SCENE_PTR, SCENE)
            return '-', [], False
        if kind == 'sworld':
            if words[0] == 0xFFFFFFFF:
                o.put(WORLD_PTR, 0)
                return '-', [], False
            o.o.write(ACTOR_VT_YES, bytes(0x20))
            o.o.write(ACTOR_VT_NO, bytes(0x20))
            o.put(ACTOR_VT_YES, o.o.stub([0xE3A00001, BX_LR], slot=SLOT_YES))   # mov r0, #1
            o.put(ACTOR_VT_NO, o.o.stub([0xE3A00000, BX_LR], slot=SLOT_NO))     # mov r0, #0
            self.actors = 0
            o.o.write(M3F, bytes(0x10))
            o.put(WORLD + 0x3DBC0, SLOTS)
            o.put(WORLD + 0x3DBC8, SLOTS)
            o.put(WORLD_PTR, WORLD)
            return '-', [], False
        if kind == 'ssavev':
            self.save_answer = words[0]
            self._library()
            return '-', [], False
        if kind == 'slinkh':
            o.put(LINK + 0x1C, LINK_1C)
            o.put(LINK_1C + 4, words[0])
            return '-', [], False
        if kind == 'slinkc':
            o.put(LINK + 0x2C, LINK_2C)
            o.put(LINK_2C, words[0])
            return '-', [], False
        if kind == 'scred':
            if words[0] == 0xFFFFFFFF:
                o.put(SCENE + 0x14, 0)
                return '-', [], False
            o.o.write(CRED_Y, bytes(0xF8))
            o.put(CRED_Y + 0xF4, CRED_X)
            o.o.write(CRED_X, bytes(0x170))
            o.o.write(CRED_X + 0x14, bytes([words[0] & 0xFF, 0xFF, 8]))   # the state, the one before (-1), 8 states
            o.put(CRED_X + 0x24, CRED_X)                                  # the owner
            o.o.write(CRED_TABLES, bytes(0xC0))                           # no handlers
            o.put(CRED_X + 0x28, CRED_TABLES)
            o.put(CRED_X + 0x2C, CRED_TABLES + 0x40)
            o.put(CRED_X + 0x30, CRED_TABLES + 0x80)
            o.o.write(CRED_X + 0x169, bytes([words[1] & 0xFF]))
            o.put(SCENE + 0x14, CRED_Y)
            return '-', [], False
        if kind == 'spos':
            self.position = words[0]
            self._library()
            return '-', [], False
        if kind == 'sm1w':
            o.put(o.u32(s + 0x50) + words[0], words[1])
            return '-', [], False
        if kind == 'sm1x':
            if words[0] not in M1_FUNCTIONS:
                raise RuntimeError('startup_soundcmd: 0x%08X is not one of the first machine\'s dungeon handlers' % words[0])
            self._library_all()
            o.call(words[0], [o.u32(s + 0x50)])
            self.after()
            return '-', [], False
        if kind == 'slink14':
            o.o.write(LINK_14, bytes(0x44))
            o.o.write(LINK_14 + 0x42, struct.pack('<H', words[0] & 0xFFFF))
            o.put(LINK + 0x14, 0 if words[0] == 0xFFFFFFFF else LINK_14)
            return '-', [], False
        if kind == 'smap1':
            if words[0] == 0xFFFFFFFF:
                o.put(MAP_PTR, 0)
                return '-', [], False
            o.o.write(M1F, bytes(0x76C4))
            o.o.write(MAP1_40, bytes(0x16C))
            o.o.write(MAP1_40_10, bytes(0x3C))
            o.put(M1F + 0x40, MAP1_40 if words[0] else 0)
            o.put(MAP1_40 + 0x10, MAP1_40_10 if words[0] == 2 else 0)
            if len(words) > 1:   # kind k's +0x00, count and rows, as 'smap' gives them
                k = M1F + 0x44 + 0x16C * (words[1] if words[1] < 0x40 else 2)
                o.put(k, words[2])
                o.put(k + 0xE8, words[3])
                o.put(k + 0xEC, ROWS)
                o.o.write(ROWS, bytes(0x100))
                for i, g in enumerate(words[4:]):
                    o.o.write(ROWS + 0x20 * i, struct.pack('<I', g) + bytes(0x1C))
            o.put(MAP_PTR, M1F)
            return '-', [], False
        if kind == 'smapb':
            bank, ident = words
            base = {0: M1F + 0x76A4, 1: MAP1_40_10 + 0x1C, 2: MAP1_40 + 0x13C, 3: MAP1_40 + 0x11C}[bank]
            at = base + 4 * (ident >> 5)
            o.put(at, o.u32(at) | 1 << (ident & 31))
            return '-', [], False
        if kind == 'sflagof':
            return '%x' % (o.call(FLAG_OF, [o.u32(MAP_PTR), words[0], words[1]]) & 0xFF), [], False
        if kind == 'srec':
            o.put(o.u32(s + 0x50) + 0x78 + 0x10, 0 if words[0] == 0xFFFFFFFF else ENTRIES + ENTRY_SIZE * words[0])
            return '-', [], False
        if kind == 'sentv':
            at = ENTRIES + ENTRY_SIZE * words[0]
            o.put(at + 0x100, words[1])
            o.o.write(at + 0x108, bytes([words[2] & 0xFF]))
            o.o.write(at + 0x110, bytes([words[3] & 0xFF]))
            return '-', [], False
        if kind == 'sp24':
            o.o.write(o.u32(s + 0x24) + 0x148, bytes([words[0] & 0xFF]))
            return '-', [], False
        if kind == 'ssysw':
            o.put(s + words[0], words[1])
            return '-', [], False
        if kind in ('sm3x', 'sm3l'):
            self._library_all()
            ms = self.machines()[0]
            if kind == 'sm3x':
                if words[1] not in M3_FUNCTIONS:
                    raise RuntimeError('startup_soundcmd: 0x%08X is not one of the third machine\'s handlers' % words[1])
                o.call(words[1], [ms[words[0]]])
            else:
                o.call(CHECK_LOOP, [ms[words[0]], words[1], words[2]])
            self.after()
            return '-', [], False
        if kind == 'seng':
            o.o.write(o.u32(ENGINE_PTR) + 0x25, bytes([words[0] & 0xFF]))
            return '-', [], False
        return '-', [], False
