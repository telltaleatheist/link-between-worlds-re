"""The sound commands (0x0032178C and the seventeen it runs; src/game/sound/sound_commands.cpp) on the original's side
of startup_run.py, after main has made the sound system:

  'ssysn off'      the sound system's pointer at off (+0x24, +0x30, +0x34, +0x38, +0x3C, +0x40 or +0x4C) set to
                   null
  'saudion'        the audio manager's archive player (+0x1C) set to null
  'senter'         after the run and the root task's prepare: the root task's enter (0x004ECA20) called, its first
                   call (0x0014ADB4, which needs the fader set) answered at once and logged as 'fs:<engine singleton>'; then the
                   words as 'sactors' gives them
  'sactors'        the sound system's actors set up (0x00296ACC, which the root task's enter calls); then the words it
                   may change, whole (actors_after)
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
                   a free entry of the pool (0x002DEB3C) put at the end of the ring's list at +0x58 (offset +0x64),
                   with a handle (+0x24) that
                   holds a new sound with the id when h is 1 and none when 0, +0xE0 e0, +0xE4 e4 and +0x109 b (all 0
                   when not given)
  'sinfo p u [k]'  the archive's answers for any sound: its player id p (0x00569710; ffffffff: no such sound), its
                   user parameter u (0x00569884) and its word k (0x005699DC, 0 when not given), logged as
                   'pi:<archive>,<id>', 'up:<archive>,<id>' and 'uw:<archive>,<id>'
  'sid name i'     the archive's item `name` given the id i (the rest keep the one 'popen' sets)
  'slab name'      the archive's label for any item (0x0056CAD4), '-' for none, '=' for the name 'sid' gave that id to
                   (the first by its letters; none when it gave it to none)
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
  'sm2w off v'     the second machine's byte +0x1A4 or +0x1A5 (off 1a4, 1a5) or word +0x128 or +0x1A8 set to v; or,
                   made up, its nodes' count (164) or one of its five lists' (1c, 2c, 3c, 4c, 5c), the nodes and the
                   lists left as they are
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
  'sfield n m'     0x004EC4FC: the music of the room of 'sscene' over n frames, with the flag m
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
  'slinkh v [x z]' Link's object (made by 'slink') given a +0x1C whose +0x04 has the bits v (+0x00 x, +0x08 z, 0 when
                   not given)
  'slinkc w'       Link's object given a +0x2C whose word is w
  'scred s f'      the scene (made by 'sscene') given a +0x14 whose +0xF4 is an object in state s (of 8, no handlers)
                   with +0x169 f; its state is among the words; 'scred ffffffff': no +0x14
  'spos p'         where the stream plays (0x0056A1C0's answer, logged as 'po:<id>')
  'sm1w off v'     the first machine's word at off set to v (+0x3C, +0x44 to +0x54, or +0xD8's four bytes)
  'sp24 v'         the archive player's (the sound system's +0x24) byte +0x148 set to v
  'ssysw off v'    the sound system's word at off set to v
  'sm3x k a'       third machine k's handler at a (one of M3_FUNCTIONS) called; the words and the calls
  'sm3l k p c'     third machine k's 0x002589F8 with the position p and c; the words and the calls
  'sm1x a'         the first machine's dungeon, field or special-place handler at a (one of M1_FUNCTIONS) called; the
                   words and the calls
  'smto m a b [how]' made up: the first, second or third machine (m 1 to 3, the third's first) or the credits object's
                   (4, from state 3 to 4, after 'scred 3 1') from state a to b, as 'rzto' makes a change up
  'sguard'         BardSong's static marked made on the original's side (ours marks its own)
  'schk k'         0x00584B1C on the object at 0x0070B728 with the actor of 'sactor' k
  'sfind d'        0x0052FCA4 from d slots past the actors' first: the slot found, counted from the first
  'shas name'      0x005471AC asked for the name ('-' for none); 'sfmt p|a size n text': 0x004994B0 or 0x0049940C on
                   a string of that room holding n letters, with the text as its format
  'slink14 v'      Link's object (made by 'slink') given a +0x14 whose halfword +0x42 is v ('slink14 ffffffff': none)
  'smap1 p [k f c g...]'
                   the object at 0x0070C8E0 made with every flag clear: with no +0x40 (p 0), its +0x40 kind 0x3F with
                   no +0x10 (1), or with four rows of 0x20 bytes (MAP1_ROWS) and the first current (2); and kind k's +0x00
                   f, count c and rows by group as 'smap' gives them; 'smap1 ffffffff': none
  'smapb b i'      flag i of the set b set: 0 the object's +0x76A4, 1 +0x40's +0x10's +0x1C, 2 +0x40's +0x13C, 3 its
                   +0x11C
  'sflagset i v'   0x001BB754 on the object's +0x40 with the flag i, set (v 1) or cleared (v 0)
  'sflagof i b'    0x005822A0 on the object with the flag i and the bank b: its answer
  'srec n'         the first machine's record (+0x78) given ring entry n as its +0x10 ('srec ffffffff': none)
  'sentv n v a b'  ring entry n's float +0x100 given the bits v, its bytes +0x108 a and +0x110 b
The scene ops (SCENE_OPS) are the sound at a scene change and the buttons' sounds; each call gives the words, the calls,
then what scene_after() adds:
  'snext k n'      the scene's (made by 'sscene') next room: kind k (+0x48) and number n (+0x4C)
  'slevels a b c d'  the sound heap's levels kept at the sound system's +0x10 to +0x1C
  'sm1st n'        the first machine put in state n with no handler called
  'schange'        a scene change (0x004EB6BC)
  'slevel d'       the heap taken back to depth d (0x004EAC54); 'sstart': to the prepare's level (0x004EB9F4)
  'spstop n'       the +0x3C pool's sounds stopped over n frames (0x002DEBA0)
  'srstart n'      the ring's start of the sound n (0x0025BE98): its entry's slot
  'slcount k n'    the count of the second machine's list k, or of the +0x3C pool's second list (k 5), set to n
  'sobjs n'        the sound objects' count (+0x38's +0x00) set to n
  'sering n p x'   entry n's node in the ring's list given a previous node (p 1) and a next one (x 1), itself, or none
  'sinfo3 f'       the archive's 3D information for any sound: the flags f, or none (ffffffff, as at the start)
  'sbutton name w x p r'
                   a button's sound (0x00533078, which goes on to 0x00587BE0) with `name` (as 'sid'): no owner (w 0), one
                   with no holder (1), a holder with no layout (2), a layout with no root pane (3), a root pane at x (4), or
                   one under a parent at p (5), both the bits of floats; with the first machine's record (r 1) or none
The entry ops (ENTRY_OPS) work on the sound system's pools by slot: entry n is the +0x3C pool's slot n, object n the
+0x38 pool's, group n the +0x48 pool's; the record is the first machine's (+0x78). After each call they give the
answer, then the entries and pools as entries_summary gives them ('P=' the +0x3C pool's entries in use, 'G=' the
groups, 'K=' +0x4C's kept entries, 'Q=' +0x44's list, 'O=' the objects in use, 'A=' each actor's object and list,
'M=' the record):
  'ssp30 a b'      the floats a and b (bits) at +0x38 and +0x3C of the sounds' +0x30 part, as 0x001E007C reads them
  'sapos n x y z'  actor n's position (+0x3D0) given the bits x, y, z
  'sobj n off v'   object n's float +0x40 or +0x44, or byte off, set to v
  'srecw off v'    the record's word at off set to v
  'sebyte n off v' entry n's byte at off set to v
  'sehold n id'    0x001E0090 on entry n with the ring's part and the id: its answer
  'sebegin n id'   0x001E035C the same way
  'sring1 id'      the ring's start by id (0x0025BAE4): the entry's slot
  'segive n'       0x002DEAC8 on entry n
  'setake'         0x002DEB34: the slot taken, alone
  'sostart n id r h o'
                   object n's start (0x00199C7C) with the id, the record when r, the first third machine's handle when
                   h and the answer word when o: the slot and the word
  'sostop n'       object n's stop (0x0019A848)
  'sopause n'      object n's sounds paused (0x0019A778); 'sounpause n': let go of it (0x0019A9DC)
  'sostate n v'    the pause state (+0x9D) of the sound entry n holds set to v; 'sogone n': its handle holds none any more
  'socount n c'    object n's count of sounds (+0x30) set to c, its list left as it is
  'soget a'        0x00297674 with actor a (ffffffff: none): the slot taken, alone
  'soback n'       0x00297574 on object n
  'sasnd a name r' actor a's sound (0x001507D8) by `name` (as 'sid'), with the record when r: its answer
  'sname name r'   0x00587B50 by `name`, with the record when r: its answer
  'srtake n'       the record takes entry n (0x0025B6A8; ffffffff: none)
  'srdrop'         the record dropped (0x0025B70C)
  'srcmd v'        the record's command 0x0B with v (0x0025B74C)
  'sgmark n b'     group n marked with the bits b (0x003223B8)

The static initializers 0x005E3428 (the names of rows 1 to 7 at 0x007120E4 and the name at 0x00711FB0) and 0x005C1AE4
(the room music's table entries the file leaves null) run before the first command, as it runs before main on the 3DS. The functions the commands reach that are not ported stop the
original as they stop ours. The library's item lookup is answered as 'popen' sets it (startup_soundprep.py) and
'sid' changes it, the sound's player and user parameter as 'sinfo' sets them.

nw::snd's sounds are the library's (src/game/sound/sound_library.h): the functions the game calls on them are hooked
(their code replaced by a return) and answered with made-up sounds (SOUNDS, each 0xB0 bytes: a vtable at +0 whose
+0x14 is a stub, the id at +0xAC), logged in the calls with the sounds by their ids: 'st:<actor>,<handle>,<id>,<info>'
(0x004090E0, the start info's words or 0; a sound that starts goes in the handle, else none), 'ss:' the same for
0x004090A0, 'sg:<id>' (0x0040D80C), 'cb:<id>,<v>' (0x0040D864), 'e4:<id>,<bits>' (0x0040D8C0), 'pz:<id>,<pause>,
<frames>' (0x0040DA3C), 'pa:<sound player's number>,<pause>,<frames>' (0x00407AF4), 'ri:<id>' (0x0056A1A4, answered as 'sstream' sets it), 'sp:<id>,<frames>'
(0x001110BC), 'v14:<id>' (the virtual +0x14), 'as:<id>' (0x00409BC8, - when the handle holds none), 'tv:<id>,<mask>,
<volume>,<frames>' (0x0040ECC8), 'sd:<id>' (0x00409B8C), 'lb:<archive>,<id>' (0x0056CAD4), 'vo:<id>,<volume>,
<frames>' (0x0040E1BC), 'po:<id>' (0x0056A1C0, answered as 'spos' sets it), 'hd:<actor>,<handle>,<id>' (0x00409100:
answered as 'ssnd' sets it, a new sound in the handle when it holds; a handle already holding the sound answers 0), 'd8:<id>,<bits>' (0x0040D5EC), 'dc:<id>,<index>,<bits>' (0x0040E1B0), 'au:<id>,<frames>' (0x0040D9C8),
'd0:<id>,<bits>' (0x0040D5E4) and
't2c:'/'t2d:<id>,<track>,<bits>' (0x0040EBA8, 0x0040EE34).
"""
import struct

import arm_original
import startup_first
import startup_placed_sound
import startup_sound_end
import startup_sound_frame
import startup_world_sound

SOUND_PTR = 0x00711F50
SCENE_PTR = 0x00709DF8
MUSIC_NAMES = 0x00711EB0
FIELD_NAMES = 0x007121C0
ROOM_TEXTS = [0x005385F4, 0x0053860C, 0x00538940, 0x0053894C, 0x00538960, 0x00538EF8]
# The first machine's texts: the sounds of DungeonEast, DungeonWind, DungeonCastle and DungeonHera, and 0x00539024's two
M1_TEXTS = [0x00259E18, 0x0025A348, 0x0025A840, 0x0025A1C8, 0x006A44A8, 0x006A44B8]
FIELD_SOUNDS = [0x0025942C, 0x00259510, 0x00259834, 0x00259900, 0x00259CA0, 0x0025A44C, 0x0025A494, 0x0025A618,
                0x0025AA18, 0x0025AE40, 0x0025AEC0, 0x0025AF1C]   # the field handlers' sounds (game_tables.h)
MACHINE2_NAMES, MACHINE2_TEXT = 0x00711E68, 0x00295B54
M2_FUNCTIONS = (0x00295ABC, 0x00296434, 0x002960B4, 0x0029699C, 0x002968E0, 0x00296844, 0x00540988)
SOUND_PLAYS = 0x0058791C
MACHINE_START = 0x00258F5C
ENGINE_PTR = 0x00712468
DISPATCH = 0x0032178C
STATIC_INIT = 0x005E3428
STATIC_INIT_ROOM = 0x005C1AE4   # the room music's table entries the file leaves null
STOPS = []   # the commands' unported calls, stopped on the original's side as ours stop (none now)
SET_UP_ACTORS = 0x00296ACC   # the sound system's actors set up (the root task's enter calls it)
ROOT_ENTER, FIRST_SCENE = 0x004ECA20, 0x0014ADB4   # the root task's enter, and its first call
FRAMEWORK_PTR = 0x00714FA8
AUDIO_PTR = 0x007165A0   # the audio manager

OPS = ('saudion', 'ssysn', 'senter', 'sactors', 'scmd', 'smove', 'sm3', 'sm3h', 'sm3s', 'sring', 'sringl', 'sinfo', 'sid', 'slab', 'ssnd', 'sscene', 'seng',
       'ssys', 'sm2p', 'snode', 'sm2q', 'sm2i', 'sm2x', 'sm3n', 'sm3w', 'sm3c', 'sm3e', 'sbit', 'sdemo', 'ssave',
       'srace', 'slink', 'sstream', 'sm3st', 'sm2w', 'smap', 'sflag', 'spool', 'slinkk', 'sroomm', 'sdark', 'sfield', 'sm2h',
       'sm2s', 'slinkd', 'sm2st', 'sworld', 'sactor', 'ssavev', 'slinkh', 'slinkc', 'scred', 'spos', 'sm1w', 'sp24',
       'ssysw', 'sm3x', 'sm3l', 'sm1x', 'slink14', 'smap1', 'smapb', 'sflagset', 'sflagof', 'srec', 'sentv', 'ssp30', 'sapos',
       'sobj', 'srecw', 'sebyte', 'sehold', 'sebegin', 'sring1', 'segive', 'setake', 'sostart', 'sostop', 'sopause',
       'sounpause', 'sostate', 'sogone', 'socount', 'soget', 'soback', 'sasnd', 'sname', 'srtake', 'srdrop', 'srcmd', 'sgmark', 'snext', 'slevels', 'slevel', 'sstart', 'schange',
       'sm1st', 'sinfo3', 'sbutton', 'spstop', 'sobjs', 'sering', 'slcount', 'srstart', 'shas', 'sfmt', 'smto', 'sguard', 'schk', 'sfind') + startup_sound_frame.OPS + startup_sound_end.OPS + startup_world_sound.OPS + startup_placed_sound.OPS
INFO, USER_PARAM = 0x00569710, 0x00569884   # the archive's sound info and user parameter (startup_soundprep's ARCHIVE)
USER_WORD = 0x005699DC                      # the archive's word for a sound (0x00588194 asks with 1)
HOLD, SET_D8, SET_DC, TRACK2C, TRACK2D = 0x00409100, 0x0040D5EC, 0x0040E1B0, 0x0040EBA8, 0x0040EE34
AUTO_STOP, SET_D0 = 0x0040D9C8, 0x0040D5E4
START, STOP, ATTACH, TRACKS, DETACH, LABEL = 0x004090E0, 0x001110BC, 0x00409BC8, 0x0040ECC8, 0x00409B8C, 0x0056CAD4
AT = arm_original.HEAP + 0x6C000        # apart from the other modules' areas (their AT)
WALK_MAX = 0x100                                          # 'walk': more nodes than any pool has
ENTRY_SIZE, GROUP_SIZE, OBJECT_SIZE = 0x138, 0x30, 0x50   # the pools' slots: +0x3C's, +0x48's and +0x38's
OUT = AT + 0x480                                          # 'sostart': the answer word
VTABLE = AT + 0x4C0
LABEL_TEXT = AT + 0x500
LONG_NAME = arm_original.HEAP + 0x170000               # a name, or a string of the test's, up to 0x50000 bytes
BARD_GUARD, CHECK_ACTOR, FIND_IF = 0x00725B44, 0x00584B1C, 0x0052FCA4
LABEL_HAS, FORMAT, APPEND, BUFFERED_VTABLE = 0x005471AC, 0x004994B0, 0x0049940C, 0x006F6BB8
LONG_LABEL = arm_original.HEAP + 0x128010             # a label too long for the room there, up to 0x50000 bytes
SOUNDS, SOUND_SIZE, MAX_SOUNDS = AT + 0x600, 0xB0, 24
SAVE, LINK, LINK_PART, DEMO = AT + 0x1680, AT + 0x1750, AT + 0x1780, AT + 0x1790
NAME_TEXT, NAME2 = AT + 0x17A0, AT + 0x17F0   # 'sm2q': the name's text and a sead::SafeString over it
RACE = AT + 0x1800                            # 0x2D0 bytes
SAVE_PTR, RACE_PTR, LINK_PTR, DEMO_PTR = 0x0070B728, 0x0070D858, 0x0070FB60, 0x0070A210
MAP, ROWS, BUFFER, LINK_KIND = AT + 0x1B00, AT + 0x1C00, AT + 0x1D00, AT + 0x1D60   # 'smap', 'sroomm', 'slinkk'
LINK_BYTE = AT + 0x1FA0                                    # 'slinkd': +0x10's byte +0x598
MAP_PTR, SET_FLAG, STRING64, ROOM_MUSIC, DARK_RULE = 0x0070C8E0, 0x004CDF40, 0x00689024, 0x0053900C, 0x0058843C
PAUSE_PLAYER = 0x00407AF4   # a sound player's sounds paused
START2, PREPARED, CMD0B, SET_E4, PAUSE, STREAM_INFO = 0x004090A0, 0x0040D80C, 0x0040D864, 0x0040D8C0, 0x0040DA3C, \
    0x0056A1A4
PLAY, PLAY_ID, STOP_ID, START_NOW, START_WAIT, CHOOSE, SET_E4_M3, SET_BIT = 0x00294404, 0x00293DC0, 0x00295D34, \
    0x00258CF4, 0x00258520, 0x00257528, 0x00258ED4, 0x00259CC4
NAME_STRING = AT + 0x5C0                  # a sead::SafeString for 'sm2p': its vtable and the name
PLAY_BY_NAME, SAFE_STRING_VTABLE, NAME_00711FB0 = 0x00297140, 0x006F5988, 0x00711FB0
SLOT_V14 = 9                            # the stub for the sounds' virtual +0x14 (arm_original's stub slots)
# The first machine's dungeon handlers' objects: the map object 'smap1' makes (0x76C4 bytes), its +0x40 (its own kind
# 0x3F) and that kind's four rows, and Link's +0x14 ('slink14')
M1F = arm_original.HEAP + 0x80000
MAP1_40, MAP1_ROWS, LINK_14 = M1F + 0x44 + 0x3F * 0x16C, M1F + 0x7800, M1F + 0x79C0
SET_MAP_FLAG = 0x001BB754
M1_FUNCTIONS = (0x00259D28, 0x0025A258, 0x00259E44, 0x0025A668, 0x0025A4B0, 0x00259388, 0x00259460, 0x00259800,
                0x00259850, 0x00259C6C, 0x0025A374, 0x0025A460, 0x0025A56C, 0x0025A878, 0x0025AC00, 0x0025AE8C,
                0x0025AEE8)
FLAG_OF = 0x005822A0
SCENE = M1F + 0x8000                          # the object at 0x00709DF8 (0x64 bytes)
BUTTON = M1F + 0x8080                         # 'sbutton': the owner, its holder, the layout, the pane, its parent
SCENE_OPS = ('snext', 'slevels', 'slevel', 'sstart', 'schange', 'sm1st', 'sinfo3', 'sbutton', 'spstop', 'sobjs', 'sering', 'slcount',
             'srstart')
SCENE_ASKED, LOAD_LEVEL, LOAD_START, BUTTON_SOUND, INFO_3D = 0x004EB6BC, 0x004EAC54, 0x004EB9F4, 0x00533078, 0x005697E0
STOP_FOR_SCENE, RING_START = 0x002DEBA0, 0x0025BE98
# The third machine's handlers' objects, apart from startup_effect's area (HEAP + 0x70000)
M3F = arm_original.HEAP + 0x78000
WORLD = M3F - 0x3DBBC                         # the object at 0x00706E20: only +0x3DBBC to +0x3DBCB are written
SLOTS, MAX_ACTORS = M3F + 0x20, 8             # its actors' slots
ACTOR_VT_YES, ACTOR_VT_NO = M3F + 0x40, M3F + 0x60   # slot 0, the type check: answers 1 or 0
SAVE_VT = M3F + 0x80                          # the save object's +0x44's vtable: +0x2C the stub SLOT_SAVE
SAVE44 = M3F + 0xB0                           # 'ssave': the object its +0x44 points to (none for 0)
INFOS = M3F + 0x100                           # the actors' +0x2D0 objects, 0x10 apart
ACTORS, ACTOR_SIZE = M3F + 0x2000, 0x410   # read to +0x407 (0x001507D8)
LINK_1C, LINK_2C = M3F + 0x1A00, M3F + 0x1A10   # 'slinkh', 'slinkc'
CRED_Y, CRED_X, CRED_TABLES = M3F + 0x1A20, M3F + 0x1B20, M3F + 0x1D00   # 'scred': the scene's +0x14 and its +0xF4
CRED_NAMES = M3F + 0x1E00   # the names a logger reads
WORLD_PTR = 0x00706E20
SLOT_YES, SLOT_NO, SLOT_SAVE = 10, 11, 12
M3_FUNCTIONS = (0x00257A68, 0x0025808C, 0x002587A8, 0x002583E4, 0x0025915C, 0x002585A0, 0x0025862C, 0x00258890,
                0x00258B6C)
CHECK_LOOP, POSITION, VOLUME = 0x002589F8, 0x0056A1C0, 0x0040E1BC
ACTOR_KINDS = {'ka': 0x00693814, 'kb': 0x00693810, 'kz': 0x00693700}   # 'sactor': the kinds the handlers look for
BX_LR = 0xE12FFF1E

ENTRY_OPS = ('ssp30', 'sapos', 'sobj', 'srecw', 'sebyte', 'sehold', 'sebegin', 'sring1', 'segive', 'setake', 'sostart',
             'sostop', 'sopause', 'sounpause', 'sostate', 'sogone', 'socount', 'soget', 'soback', 'srtake', 'srdrop', 'srcmd', 'sgmark')
ENTRY_FUNCTIONS = {'sehold': 0x001E0090, 'sebegin': 0x001E035C, 'sring1': 0x0025BAE4, 'segive': 0x002DEAC8,
                   'setake': 0x002DEB34, 'sostart': 0x00199C7C, 'sostop': 0x0019A848, 'sopause': 0x0019A778, 'sounpause': 0x0019A9DC,
                   'soget': 0x00297674,
                   'soback': 0x00297574, 'sasnd': 0x001507D8, 'sname': 0x00587B50, 'srtake': 0x0025B6A8, 'srdrop': 0x0025B70C,
                   'srcmd': 0x0025B74C, 'sgmark': 0x003223B8}


class SoundCommands:
    def __init__(self, orig, fault):
        self.orig, self.fault = orig, fault
        self.hooks, self.info_hooks, self.lib_hooks = [], [], []
        self.patched = {}
        self.frame = startup_sound_frame.SoundFrameOps(self)
        self.end = startup_sound_end.SoundEndOps(self)
        self.world = startup_world_sound.WorldSoundOps(self)
        self.placed = startup_placed_sound.PlacedSoundOps(self)
        self.reset()

    def reset(self):
        self.close()
        self.frame.reset()
        self.world.reset()
        self.info = (0xFFFFFFFF, 0, 0)
        self.info3d = 0xFFFFFFFF
        self.label = None
        self.answers = (0, 0, 0)   # the start's result, the virtual +0x14's answer, streams
        self.stream = (0, 0, 0, 0, 0)
        self.sounds = 0
        self.p30 = (0, 0)
        self.position = 0
        self.null_actors = set()
        self.params = {}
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
        for a, h in ((INFO, self.on_info), (USER_PARAM, self.on_user_param), (USER_WORD, self.on_user_word)):
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.info_hooks.append(o.uc.hook_add(UC_HOOK_CODE, h, None, a, a))
        o.uc.ctl_flush_tb()

    def _install_library(self):
        o = self.orig
        for a, h in ((START, self.on_start), (STOP, self.on_stop), (ATTACH, self.on_attach), (TRACKS, self.on_tracks),
                     (DETACH, self.on_detach), (START2, self.on_start2), (PREPARED, self.on_prepared),
                     (CMD0B, self.on_cmd0b), (SET_E4, self.on_e4), (PAUSE, self.on_pause), (PAUSE_PLAYER, self.on_pause_player),
                     (STREAM_INFO, self.on_stream_info), (POSITION, self.on_position), (VOLUME, self.on_volume),
                     (HOLD, self.on_hold), (SET_D8, self.on_d8), (SET_DC, self.on_dc), (AUTO_STOP, self.on_as), (SET_D0, self.on_d0), (TRACK2C, self.on_t2c),
                     (TRACK2D, self.on_t2d), (INFO_3D, self.on_info_3d)):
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

    def entry_op(self, kind, args, words):
        """The ops on the sound entries, groups and sound objects (startup_cli.cpp's soundEntryOp)."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        w = (words + [0] * 6)[:max(6, len(words))]
        rec = o.u32(s + 0x50) + 0x78
        if kind == 'ssp30':
            self.p30 = (w[0], w[1])
            return '-', [], False
        if kind == 'sapos':
            for i in range(3):
                o.put(ACTORS + ACTOR_SIZE * w[0] + 0x3D0 + 4 * i, w[1 + i])
            return '-', [], False
        if kind == 'sobj':
            ob = self.object_at(w[0])
            if w[1] in (0x40, 0x44):
                o.put(ob + w[1], w[2])
            else:
                o.o.write(ob + w[1], bytes([w[2] & 0xFF]))
            return '-', [], False
        if kind == 'srecw':
            o.put(rec + w[0], w[1])
            return '-', [], False
        if kind == 'sebyte':
            o.o.write(self.entry_at(w[0]) + w[1], bytes([w[2] & 0xFF]))
            return '-', [], False
        if kind == 'sostate':
            o.o.write(o.u32(o.u32(self.entry_at(w[0]) + 0x24)) + 0x9D, bytes([w[1]]))
            return '-', [], False
        if kind == 'socount':
            o.put(self.object_at(w[0]) + 0x30, w[1])
            return '-', [], False
        if kind == 'sogone':
            o.put(o.u32(self.entry_at(w[0]) + 0x24), 0)
            return '-', [], False
        self._library_all()
        es = self.slots(self.pool3c())
        ring, m0 = o.u32(s + 0x40), self.machines()[0][0] + 0xC
        entry = lambda i: 0 if i == 0xFFFFFFFF else self.entry_at(i)
        f = ENTRY_FUNCTIONS[kind]
        answer = '-'
        if kind in ('sehold', 'sebegin'):
            answer = '%x' % (o.call(f, [self.entry_at(w[0]), ring, w[1]]) & 0xFF)
        elif kind == 'sring1':
            answer = self.slot_text(es, o.call(f, [ring, w[0]]))
        elif kind == 'segive':
            o.call(f, [s, self.entry_at(w[0])])
        elif kind == 'setake':   # alone
            return self.slot_text(es, o.call(f, [s])), [], False
        elif kind == 'sostart':
            o.put(OUT, 0xFFFFFFFF)
            r0 = o.call(f, [self.object_at(w[0]), w[1], rec if w[2] else 0, m0 if w[3] else 0, OUT if w[4] else 0])
            answer = '%s:%x' % (self.slot_text(es, r0), o.u32(OUT))
        elif kind in ('sopause', 'sounpause'):
            o.call(f, [self.object_at(w[0])])
        elif kind == 'sostop':
            o.call(f, [self.object_at(w[0])])
        elif kind == 'soget':   # alone
            return self.slot_text(self.slots(o.u32(s + 0x38)),
                                  o.call(f, [s, 0 if w[0] == 0xFFFFFFFF else ACTORS + ACTOR_SIZE * w[0]])), [], False
        elif kind == 'soback':
            o.call(f, [s, self.object_at(w[0])])
        elif kind == 'sasnd':
            i, name, r = int(args[0], 16), self.name(args[1]), int(args[2], 16)
            o.o.write(NAME_TEXT, name.encode() + b'\0')
            o.o.write(NAME2, struct.pack('<II', SAFE_STRING_VTABLE, NAME_TEXT))
            answer = '%x' % (o.call(f, [ACTORS + ACTOR_SIZE * i, NAME2, rec if r else 0]) & 0xFF)
        elif kind == 'sname':
            o.o.write(NAME_TEXT, self.name(args[0]).encode() + b'\0')
            o.o.write(NAME2, struct.pack('<II', SAFE_STRING_VTABLE, NAME_TEXT))
            answer = '%x' % (o.call(f, [s, NAME2, rec if int(args[1], 16) else 0]) & 0xFF)
        elif kind == 'srtake':
            o.call(f, [rec, entry(w[0])])
        elif kind == 'srdrop':
            o.call(f, [rec])
        elif kind == 'srcmd':
            o.call(f, [rec, w[0] & 0xFF])
        elif kind == 'sgmark':
            pool48 = o.u32(s + 0x48)
            o.call(f, [o.u32(o.u32(pool48 + 8) + 4 * w[0]), w[1]])
        self.after()
        return answer, [], False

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
        o.put(at + 0x38, self.p30[0])
        o.put(at + 0x3C, self.p30[1])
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
        o.ret(self.params.get(o.reg(1), self.info[1]))

    def on_user_word(self, uc, pc, size, user):   # (archive, id, index, out): the word in out, found
        o = self.orig
        o.calls.append('uw:%x,%x' % (o.reg(0), o.reg(1)))
        o.put(o.reg(3), self.info[2])
        o.ret(1)

    def on_hold(self, uc, pc, size, user):   # (actor, handle, id, info): a handle holding the sound is left so
        o = self.orig
        actor, handle, ident = o.reg(0), o.reg(1), o.reg(2)
        sound = o.u32(handle)
        same = sound and o.u32(sound + 0xAC) == ident
        if not actor and not same:
            raise self.fault('fault@409170')   # the actor's vtable, read to prepare the sound
        o.calls.append('hd:%x,%x,%x' % (actor, handle, ident))
        if same:
            return o.ret(0)
        result = self.answers[0]
        o.put(handle, self.new_sound(ident) if result == 0 else 0)
        o.ret(result)

    def on_info_3d(self, uc, pc, size, user):   # (archive, id, info): the info's first word, its flags
        o = self.orig
        o.calls.append('i3:%x,%x' % (o.reg(0), o.reg(1)))
        if self.info3d == 0xFFFFFFFF:
            return o.ret(0)
        o.put(o.reg(2), self.info3d)
        if self.frame.ready:
            o.o.write(o.reg(2) + 4, struct.pack('<IBB', *self.frame.info))
        o.ret(1)

    def scene_op(self, kind, args):
        """The ops on the sound at a scene change and the buttons' sounds (startup_cli.cpp's sceneSoundOp)."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        w = ([int(a, 16) for a in (args[1:] if kind == 'sbutton' else args)] + [0] * 6)[:6]
        if kind == 'snext':
            o.o.write(SCENE + 0x48, bytes([w[0] & 0xFF]))
            o.put(SCENE + 0x4C, w[1])
            return '-', [], False
        if kind == 'slevels':
            for i in range(4):
                o.put(s + 0x10 + 4 * i, w[i])
            return '-', [], False
        if kind == 'sm1st':
            o.o.write(o.u32(s + 0x50) + 4, bytes([w[0] & 0xFF]))
            return '-', [], False
        if kind == 'sinfo3':
            self.info3d = w[0]
            return '-', [], False
        if kind == 'sobjs':
            o.put(o.u32(s + 0x38), w[0])
            return '-', [], False
        if kind == 'slcount':
            o.put((self.machines()[1] + 0x14 + 0x10 * w[0] if w[0] < 5 else self.pool3c() + 0x24) + 8, w[1])
            return '-', [], False
        if kind == 'sering':
            at = self.entry_at(w[0])
            o.put(at, at if w[1] else 0)
            o.put(at + 4, at if w[2] else 0)
            return '-', [], False
        self._library_all()
        answer = '-'
        if kind == 'srstart':
            answer = self.slot_text(self.slots(self.pool3c()), o.call(RING_START, [o.u32(s + 0x40), w[0]]))
        elif kind == 'spstop':
            o.call(STOP_FOR_SCENE, [self.pool3c(), w[0]])
        elif kind == 'slevel':
            o.call(LOAD_LEVEL, [s, w[0]])
        elif kind == 'sstart':
            o.call(LOAD_START, [s])
        elif kind == 'schange':
            o.call(SCENE_ASKED, [s])
        else:
            o.o.write(NAME_TEXT, self.name(args[0]).encode() + b'\0')
            o.o.write(NAME2, struct.pack('<II', SAFE_STRING_VTABLE, NAME_TEXT))
            owner, holder, layout, pane, above = [BUTTON + 0x40 * i for i in range(5)]
            o.o.write(BUTTON, bytes(0x140))
            for i, (at, v) in enumerate(((owner + 0x1C, holder), (holder, layout), (layout + 0x10, pane),
                                         (pane + 0xC, above))):
                o.put(at, v if w[0] >= i + 2 else 0)
            o.put(pane + 0x1C, w[1])
            o.put(above + 0x1C, w[2])
            rec = o.u32(s + 0x50) + 0x78
            answer = '%x' % (o.call(BUTTON_SOUND, [owner if w[0] else 0, NAME2, rec if w[3] else 0]) & 0xFF)
        self.after()
        self.scene_after()
        return answer, [], False

    def scene_after(self):
        """What a scene change writes that after() leaves out: the heap's levels, the system's and the first machine's
        marks and state, the ring's +0x84 and +0x85 and each sound object's +0x4A."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        m1, ring, pool = o.u32(s + 0x50), o.u32(s + 0x40), o.u32(s + 0x38)
        pieces = [(s + 0x10, 0x10), (s + 0x78, 7), (s + 0x81, 1), (m1, 6), (m1 + 0x44, 0x10), (m1 + 0xD8, 4), (ring + 0x84, 2)]
        pieces += [(o.u32(o.u32(pool + 8) + 4 * i) + 0x4A, 1) for i in range(o.u32(pool))]
        o.bl += ' ' + ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))

    def on_d8(self, uc, pc, size, user):   # (sound), the value in s0
        o = self.orig
        o.calls.append('d8:%s,%x' % (self.sound_id(o.reg(0)), o.uc.reg_read(o.A.UC_ARM_REG_S0)))

    def on_dc(self, uc, pc, size, user):   # (sound, index), the value in s0
        o = self.orig
        o.calls.append('dc:%s,%x,%x' % (self.sound_id(o.reg(0)), o.reg(1), o.uc.reg_read(o.A.UC_ARM_REG_S0)))

    def on_d0(self, uc, pc, size, user):   # (sound), the value in s0
        o = self.orig
        o.calls.append('d0:%s,%x' % (self.sound_id(o.reg(0)), o.uc.reg_read(o.A.UC_ARM_REG_S0)))

    def on_as(self, uc, pc, size, user):   # (sound, frames)
        o = self.orig
        o.calls.append('au:%s,%x' % (self.sound_id(o.reg(0)), o.reg(1)))

    def on_t2c(self, uc, pc, size, user, tag='t2c'):   # (stream, mask), the value in s0
        o = self.orig
        o.calls.append('%s:%s,%x,%x' % (tag, self.sound_id(o.reg(0)), o.reg(1), o.uc.reg_read(o.A.UC_ARM_REG_S0)))

    def on_t2d(self, uc, pc, size, user):
        self.on_t2c(uc, pc, size, user, 't2d')

    def on_start(self, uc, pc, size, user, tag='st'):   # (actor, handle, id, info)
        o = self.orig
        if not o.reg(0) and tag == 'st':
            raise self.fault('fault@4090e8')   # the actor's vtable
        info = o.reg(3)
        text = '0'
        if info:
            u, b = o.u32, lambda at: o.o.read(at, 1)[0]
            words = [u(info), b(info + 4), u(info + 8)] + [u(info + k) for k in range(0x18, 0x3C, 4)] + \
                [b(info + 0x3C), b(info + 0x3D), u(info + 0x44)]
            text = '.'.join('%x' % w for w in words) + ('/' + self.frame.info_text(info) if self.frame.ready and tag == 'ss' else '')
        o.calls.append('%s:%x,%x,%x,%s' % (tag, o.reg(0), o.reg(1), o.reg(2), text))
        result = self.answers[0]
        o.put(o.reg(1), self.new_sound(o.reg(2)) if result == 0 and not self.frame.empty else 0)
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

    def on_pause_player(self, uc, pc, size, user):   # (sound player, pause, frames)
        o = self.orig
        players = o.u32(o.u32(o.u32(SOUND_PTR) + 0x24) + 0x20)
        if not players:   # the call's first read, of the player's list
            raise self.fault('fault@407b00')
        k = (o.reg(0) - players) // 0x5C
        o.calls.append('pa:%x,%x,%x' % (k, o.reg(1) & 0xFF, o.reg(2)))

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
        if self.label == '=':
            names = sorted(n for n, i in o.prep.ids.items() if i == o.reg(1))
            if names:
                o.o.write(LABEL_TEXT, names[0].encode() + b'\0')
            o.ret(LABEL_TEXT if names else 0)
            o.uc.reg_write(o.A.UC_ARM_REG_PC, o.uc.reg_read(o.A.UC_ARM_REG_LR))
            return
        o.ret(self.label_at if self.label is not None else 0)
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
        """A list's nodes. No list here holds more than WALK_MAX: a longer walk is a list that loops (a node pushed
        while still in it), a bug in the case, and stops the run."""
        o = self.orig
        out, n = [], o.u32(head + 4)
        while n != head:
            if len(out) >= WALK_MAX:
                raise RuntimeError('startup_soundcmd: the list at %x loops' % head)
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
        es = self.slots(self.pool3c())
        parts.append('R=' + ','.join('%s:%s' % (self.slot_text(es, n), self.sound_id(o.u32(o.u32(n + 0x24))))
                                     for n in self.walk(ring)))
        return 'sc:' + ' '.join(parts) + self.entries_summary()

    # --- the sound entries, groups and sound objects ---
    def pool3c(self):
        return self.orig.u32(self.orig.u32(SOUND_PTR) + 0x3C)

    def slots(self, array):
        """An ObjArray's objects by address: their slots (the pools make their objects in order)."""
        o = self.orig
        ptrs = o.u32(array + 8)
        return {o.u32(ptrs + 4 * i): i for i in range(o.u32(array))}

    @staticmethod
    def slot_text(slots, at):
        return '%x' % slots[at] if at in slots else '-'

    def members(self, head):
        """The objects of an offset list (its offset at +0x0C)."""
        off = self.orig.u32(head + 0xC)
        return [n - off for n in self.walk(head)]

    def entry_at(self, i):
        o = self.orig
        return o.u32(o.u32(self.pool3c() + 8) + 4 * i)

    def object_at(self, i):
        o = self.orig
        pool = o.u32(o.u32(SOUND_PTR) + 0x38)
        return o.u32(o.u32(pool + 8) + 4 * i)

    def entries_after(self):
        """The words of the pool entries in use (the +0x3C pool's second list) with their first five ramps' +0x04 to
        +0x13, and the sound objects' positions."""
        o = self.orig
        pieces = []
        for e in self.members(self.pool3c() + 0x24):
            pieces += [(e + 0x30, 1), (e + 0x34, 4), (e + 0x40, 4), (e + 0xE0, 0x32), (e + 0x118, 0x20)]
            pieces += [(o.u32(o.u32(e + 0x84) + 4 * i) + 4, 0x10) for i in range(min(o.u32(e + 0x7C), 5))]
        for ob in self.members(o.u32(o.u32(SOUND_PTR) + 0x38) + 0x24):
            part = o.u32(ob + 0x14)
            if part:
                pieces.append((part + 4 + 0x68, 0x19))
        return pieces

    def entries_summary(self):
        """The pool entries in use (slot, sound, handle, owner, record, actor), the groups, the third list of
        +0x48, the list at +0x44, the sound objects in use, the actors' objects and the first machine's record."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        es, gs = self.slots(self.pool3c()), self.slots(o.u32(s + 0x48))
        pool38 = o.u32(s + 0x38)
        os_ = self.slots(pool38)
        rec = o.u32(s + 0x50) + 0x78

        def names(head):
            return '.'.join(self.slot_text(es, e) for e in self.members(head))
        out = []
        for e in self.members(self.pool3c() + 0x24):
            h = o.u32(e + 0x24)
            hs = '-' if not h else 'i' if h == e + 0x20 else '%x' % h
            owner, record = o.u32(e + 0x28), o.u32(e + 0x2C)
            out.append('%s:%s:%s:%s:%s:%x' % (
                self.slot_text(es, e), self.sound_id(o.u32(h) if h else 0), hs,
                'o' + self.slot_text(os_, owner) if owner else '-',
                '-' if not record else 'm' if record == rec else 'x', o.u32(e + 0x114)))
        text = ' P=' + ','.join(out)
        pool48 = o.u32(s + 0x48)
        text += ' G=' + ','.join('%s:%x:%x:%x:%x:%x:%s' % (
            self.slot_text(gs, g), o.u32(g + 0x18), o.u32(g + 0x24), o.u32(g + 0x28),
            struct.unpack('<H', o.o.read(g + 0x2C, 2))[0], struct.unpack('<H', o.o.read(g + 0x2E, 2))[0],
            names(g + 8)) for g in self.members(pool48 + 0x24))
        list34, list44 = o.u32(pool48 + 0x34), o.u32(s + 0x44)
        text += ' K=' + (names(list34) if list34 else '-')
        text += ' Q=' + (names(list44) if list44 else '-')
        text += ' O=' + ','.join('%s:%x:%x:%s:%s' % (
            self.slot_text(os_, ob), o.u32(ob + 0x38), o.u32(ob + 0x3C),
            '.'.join('%x' % v for v in o.o.read(ob + 0x48, 6)), names(ob + 0x28))
            for ob in self.members(pool38 + 0x24))
        acts = []
        for i in range(self.actors):
            if i in self.null_actors:
                continue
            at = ACTORS + ACTOR_SIZE * i
            acts.append('%x:%s:%s' % (i, self.slot_text(os_, o.u32(at + 0x3F4)),
                                      '.'.join(self.slot_text(os_, ob) for ob in self.members(at + 0x3F8))))
        text += ' A=' + ','.join(acts)
        text += ' M=%s:%x' % (self.slot_text(es, o.u32(rec + 0x10)), o.u32(rec + 0x14))
        return text

    def name(self, spec):
        """`spec` with each '@n' replaced by the n'th music name of the table at 0x00711EB0, each '&nn' by the nn'th of
        the field table at 0x007121C0, each '$n' by the n'th of the texts in 0x005382AC's code (ROOM_TEXTS), each '#n'
        by the n'th of the second machine's names (MACHINE2_NAMES), each '!' by the text at MACHINE2_TEXT and each '%n'
        by the n'th of the first machine's texts (M1_TEXTS) and each '^n' by the n'th of its field sounds (FIELD_SOUNDS)."""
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
            elif spec[i] == '^':
                out += o.cstr(FIELD_SOUNDS[int(spec[i + 1], 16)])
                i += 2
            else:
                out += spec[i]
                i += 1
        return out

    def actors_after(self):
        """What 0x00296ACC may change, whole: each actor's archive player (+0x04), its players' limits and +0x54 and
        +0x55; of each object of the pool at +0x38 the 3D actor (its part's +0x04) and its +0x5C, +0x60, +0x81 and +0x82;
        the ring's actor and +0x7C; the second machine's actor (+0x64), its two players and +0x194 and +0x198."""
        o = self.orig
        s = o.u32(SOUND_PTR)

        def actor(a):
            return [(a + 4, 4)] + [(a + 8 + 0x10 * i + 0xC, 4) for i in range(4)] + [(a + 0x54, 2)]
        pieces = []
        pool = o.u32(s + 0x38)
        for i in range(o.u32(pool)):
            a = o.u32(o.u32(o.u32(pool + 8) + 4 * i) + 0x14) + 4
            pieces += actor(a) + [(a + 0x5C, 8), (a + 0x81, 2)]
        ring = o.u32(s + 0x40)
        pieces += actor(ring) + [(ring + 0x7C, 4)]
        m2 = o.u32(s + 0x4C)
        pieces += actor(m2 + 0x64) + [(m2 + 0xBC, 8), (m2 + 0x194, 8)]
        o.bl = ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))

    def after(self):
        """The words a command may change, as blocks, and the handles and lists in the calls."""
        o = self.orig
        s = o.u32(SOUND_PTR)
        pieces = [(s + 0x74, 4), (s + 0x7F, 2)]
        for m in self.machines()[0]:
            pieces += [(m + 0x10, 1), (m + 0x14, 6), (m + 0x38, 0x35)]
        pieces.append((o.u32(s + 0x50) + 0x54, 0x10))   # the first machine's +0x54 and bits
        pieces += [(self.machines()[1] + 0x128, 4), (self.machines()[1] + 0x1A8, 4)]
        if o.u32(SAVE_PTR):
            pieces.append((SAVE + 0x48, 0x80))
        pieces += self.entries_after()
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
                self.label_at = LABEL_TEXT if len(self.label) < 0x100 else LONG_LABEL
                o.o.write(self.label_at, self.label.encode() + b'\0')
            self._library()
            return '-', [], False
        if kind == 'smto':
            self._library_all()
            m, ms = int(args[0]), None
            if m == 1:
                machine = o.u32(s + 0x50)
                call = lambda b: o.call(0x0010BB50, [machine, b])
            elif m == 2:
                machine = self.machines()[1] + 0xC4
                call = lambda b: o.call(0x0010BC94, [machine, b])
            elif m == 3:
                machine = self.machines()[0][0] + 0x14
                call = lambda b: o.call(0x0010CF7C, [machine, b])
            else:   # the credits object's machine, changed by its own function (to state 4 from 3)
                machine = CRED_X + 0x10
                call = lambda b: o.call(0x0031D8CC, [CRED_X])
                if 'l' in ''.join(args[3:4]):   # a logger reads the state's name
                    o.put(machine + 8, 8 if 'n' in args[3] else 1)   # past four names, or not
                    o.put(machine + 0xC, CRED_NAMES)
                    for at in (CRED_NAMES, CRED_NAMES + 0x90):   # the first name, or the one past them
                        o.o.write(at, struct.pack('<II', SAFE_STRING_VTABLE, at + 8) + b'x\0')
            notes = startup_first.change_made_up(o, lambda f: f(), call, machine, args[1:])
            return '%x,%x,%x' % (o.u32(machine), o.u8(machine + 4), o.u8(machine + 5)) + notes, [], False
        if kind == 'sguard':   # BardSong's static already made: bit 0 of its guard set (ours keeps its own)
            o.put(BARD_GUARD, 1)
            return '-', [], False
        if kind == 'schk':
            self._library_all()
            return '%x' % (o.call(CHECK_ACTOR, [o.u32(SAVE_PTR), ACTORS + ACTOR_SIZE * int(args[0], 16)]) & 0xFF), [], False
        if kind == 'sfind':
            begin = o.u32(WORLD + 0x3DBC0)
            pred = OUT + 0x20
            o.o.write(pred, struct.pack('<2I', 0, 0))
            got = o.call(FIND_IF, [WORLD + 0x3DBBC, (begin + 4 * int(args[0])) & 0xFFFFFFFF, pred])
            return '%d' % ((got - begin) // 4), [], False
        if kind == 'shas':
            self._library_all()
            text = '' if args[0] == '-' else self.name(args[0])
            o.o.write(LONG_NAME, text.encode() + b'\0')
            o.o.write(NAME2, struct.pack('<II', SAFE_STRING_VTABLE, LONG_NAME))
            return '%x' % (o.call(LABEL_HAS, [s, NAME2], budget=50_000_000) & 0xFF), [], False
        if kind == 'sfmt':
            size, n = int(args[1], 16), int(args[2], 16)
            o.o.write(LONG_NAME, b'q' * n + bytes(size - n))
            o.o.write(NAME2, struct.pack('<III', BUFFERED_VTABLE, LONG_NAME, size))
            o.o.write(NAME_TEXT, args[3].encode() + b'\0')
            got = o.call(FORMAT if args[0] == 'p' else APPEND, [NAME2, NAME_TEXT], budget=50_000_000)
            text = o.o.read(LONG_NAME, size).split(b'\0')[0]
            tail = text[-40:].decode('latin-1')
            return '%x,%x,%s' % (got if args[0] == 'a' else 0, len(text), tail), [], False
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
        if kind in ('sasnd', 'sname'):
            return self.entry_op(kind, args, [])
        if kind in startup_sound_frame.OPS:
            return self.frame.op(kind, args)
        if kind in startup_sound_end.OPS:
            return self.end.op(kind, args)
        if kind in startup_placed_sound.OPS:
            return self.placed.op(kind, args)
        if kind in startup_world_sound.OPS:
            return self.world.op(kind, args)
        if kind in SCENE_OPS:
            return self.scene_op(kind, args)
        if kind == 'sactor':
            vals = [o.u32(ACTOR_KINDS[w]) if w in ACTOR_KINDS else int(w, 16) for w in args]
            y, kind_, d7, e0, cc = (vals + [0] * 5)[:5]
            if self.actors >= MAX_ACTORS:
                raise RuntimeError('startup_soundcmd: more than %d actors' % MAX_ACTORS)
            i = self.actors
            self.actors += 1
            if y == 2:
                o.put(SLOTS + 4 * i, 0)
                self.null_actors.add(i)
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
                o.put(at + 0x3F8, at + 0x3F8)   # its list of sound objects: empty, by their +0x20
                o.put(at + 0x3FC, at + 0x3F8)
                o.put(at + 0x404, 0x20)
                o.put(SLOTS + 4 * i, at)
            o.put(WORLD + 0x3DBC8, SLOTS + 4 * self.actors)
            return '-', [], False
        if kind == 'saudion':
            o.put(o.u32(AUDIO_PTR) + 0x1C, 0)
            return '-', [], False
        if kind == 'ssysn':
            o.put(s + int(args[0], 16), 0)
            return '-', [], False
        if kind == 'senter':
            if not self.hooks:
                self._install()
            if FIRST_SCENE not in self.patched:
                def first_scene(uc, pc, size, user):
                    o.calls.append('fs:%x' % o.reg(0))
                self._patch(FIRST_SCENE, first_scene)
                o.uc.ctl_flush_tb()
            root = o.u32(o.u32(o.u32(FRAMEWORK_PTR) + 0x1C) + 0x28)
            o.until.add(FIRST_SCENE)   # the not-ported stop let through: the stand-in answers it
            try:
                o.call(ROOT_ENTER, [root])
            finally:
                o.until.discard(FIRST_SCENE)
            self.actors_after()
            return '-', [], False
        if kind == 'sactors':
            if not self.hooks:
                self._install()
            o.call(SET_UP_ACTORS, [s])
            self.actors_after()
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
            at = o.call(0x002DEB3C, [self.pool3c()])   # taken: at the end of the pool's second list
            o.put(at + 0x24, at + 0x20)
            o.put(at + 0xE0, e0)
            o.o.write(at + 0x109, bytes([b & 0xFF]))
            if h:
                self._library()
            o.put(at + 0x20, self.new_sound(ident) if h else 0)
            return '-', [], False
        if kind == 'sm2h':
            self._library_all()
            a = words[0]
            if a not in M2_FUNCTIONS:
                raise RuntimeError('startup_soundcmd: 0x%08X is not one of the second machine\'s functions' % a)
            r0 = o.call(a, [self.machines()[1]])
            self.after()
            return ('%x' % (r0 & 0xFF)) if a == 0x00540988 else '-', [], False
        if kind == 'sfield':
            self._library_all()
            o.call(0x004EC4FC, [s, words[0], words[1]])
            self.after()
            return '-', [], False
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
            at = o.call(0x002DEB3C, [self.pool3c()])
            o.put(at + 0x24, at + 0x20)
            o.put(at + 0xE0, e0)
            o.put(at + 0xE4, e4)
            o.o.write(at + 0x109, bytes([b & 0xFF]))
            if h:
                self._library()
            o.put(at + 0x20, self.new_sound(ident) if h else 0)
            head = o.u32(s + 0x40) + 0x58
            o.call(0x0010F1DC, [head, at])   # the list's start inserts it in front: at the end
            o.put(head + 8, o.u32(head + 8) + 1)
            return '-', [], False
        if kind == 'sinfo':
            self.info = tuple((words + [0] * 3)[:3])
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
                o.o.write(SCENE, bytes(0x64))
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
            self.null_actors = set()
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
            o.put(LINK_1C, words[1] if len(words) > 1 else 0)
            o.put(LINK_1C + 8, words[2] if len(words) > 2 else 0)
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
                raise RuntimeError('startup_soundcmd: 0x%08X is not one of the first machine\'s handlers' % words[0])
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
            o.o.write(MAP1_ROWS, bytes(0x80))
            o.put(M1F + 0x40, MAP1_40 if words[0] else 0)
            if words[0] == 2:
                o.put(MAP1_40 + 0xE8, 4)
                o.put(MAP1_40 + 0xEC, MAP1_ROWS)
                o.put(MAP1_40 + 0x10, MAP1_ROWS)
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
            base = {0: M1F + 0x76A4, 1: MAP1_ROWS + 0x1C, 2: MAP1_40 + 0x13C, 3: MAP1_40 + 0x11C}[bank]
            at = base + 4 * (ident >> 5)
            o.put(at, o.u32(at) | 1 << (ident & 31))
            return '-', [], False
        if kind == 'sflagset':
            o.call(SET_MAP_FLAG, [o.u32(M1F + 0x40), words[0], words[1]])
            return '-', [], False
        if kind == 'sflagof':
            return '%x' % (o.call(FLAG_OF, [o.u32(MAP_PTR), words[0], words[1]]) & 0xFF), [], False
        if kind == 'srec':
            o.put(o.u32(s + 0x50) + 0x78 + 0x10, 0 if words[0] == 0xFFFFFFFF else self.entry_at(words[0]))
            return '-', [], False
        if kind == 'sentv':
            at = self.entry_at(words[0])
            o.put(at + 0x100, words[1])
            o.o.write(at + 0x108, bytes([words[2] & 0xFF]))
            o.o.write(at + 0x110, bytes([words[3] & 0xFF]))
            return '-', [], False
        if kind in ENTRY_OPS:
            return self.entry_op(kind, args, words)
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
