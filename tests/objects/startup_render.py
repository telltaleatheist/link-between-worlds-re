"""The render task's prepare and what it makes (src/game/graphics/render_mgr.h, viewport.h, holder_2330f8.h;
docs/render-task.md) on the original's side of startup_run.py, after main and the run:

  'rtask n [h]'      a heap of n bytes in the task manager's first heap (the first root heap is full after the run),
                     and the render task's factory (0x0068821C) run in it with the manager given, so the task's +0x5C
                     is the manager; the blocks made are compared. With h 0 the task's make argument has no heap.
  'rfill k'          a block taken from the task's heap so that k bytes are left for one block (0x0058035C, alignment 4)
  'rgx h'            the graphics allocator's main-memory heap (+0x28): the task's heap (h 1) or none
  'rprep'            the task's prepare (0x0014BDE0): it stops where the port does (the resource root's load
                     0x001E1EDC, through the factory loader 0x0049A778 to a device's read), so only the stop is
                     compared
  'rinst'            the task made TaskRender's instance (0x0014B1B0, at 0x00712F70), as the root task's callback
                     (0x004ECDA8) does before the prepare
  'rpwire'           the task's prepare to its stop, and there what start-ups C to F made, read as each one's own op
                     reads it ('rcam', 'rshd', 'rgrp 0', 'rshw', 'rbuf', 'rmsg', 'rfont 1', 'rpause', 'r850', 'r898'),
                     each call's blocks those made between its call and its return (0x0014BF34 to 0x0014BFF4); the
                     line is the stop's, with the state (the boot records among it). The layout singleton's set-up
                     is half done at the stop, so of 0x0070B898 only its two words are compared.
  'rmk'              the render manager made (0x00504C5C with no heap) with the task's heap current: the blocks made,
                     its two words (0x0070BC28) and the resource manager's list of factories (its head and each node)
  'rvp l f'          with the task's heap current, a 0x4C-byte block (0x0010BAB4) and in it the viewport of the
                     framework's target for layer l (its slot +0x18) made by 0x0016E5A0 (`f` its VRAM flag): the
                     blocks made, the words written in the scratch (0x0074F838) and the VRAM regions' cursors
  'rslot l'          the framework's slot +0x18 for layer l: 't' the top screen's target, 'b' the bottom's, '0' none
  'rmt b v'          the method tree manager's byte +0x390 + b set to v
  'rpos p'           the device posture (0x00715164) set to p
  'rtgt a b x0 y0 x1 y1'   the top screen's target's size (+0x04, +0x08) and area (+0x0C ..) set (float bits)
  'rvram s a p'      0x001B79FC on the graphics allocator: its answer, the blocks made and the cursors
  'rcur a b'         the cursors of the allocator's current regions set
  'rdef'             the render manager's default files loaded (0x00505094) with the task's heap current: the default
                     shader and the LUT file, as the prepare loads them (only the stop is compared)
  'rhold'            the second singleton made (0x002330F8 with no heap) with the task's heap current: the blocks made
                     and its two words (0x0070B928)
  'rcam'             the camera holder made (0x0050450C with no heap) with the task's heap current: the blocks made
                     (its projection's two matrices left out: 0x00504698 copies them from its stack) and its two
                     words (0x0070B9E8)
  'rshd'             the shader holder made (0x002C2574 with no heap) with the task's heap current: its block, its
                     copy of the shader file, its two words (0x0070BA08), the VRAM cursors, and the upload ('V')
  'rnames'           the actors' names: on the original's side the static initializer 0x005D0FF8 run, then for each
                     id its name (the SafeString at 0x00729028), group (0x00693A60), count of model files
                     (0x00693CE0) and their names (the SafeStrings the word 0x00707C80[id] points at); on ours the
                     same from the game's tables (0x005D0FF8's rows)
  'rgrp g'           the model files of every actor in group g loaded (0x002610A0) with the task's heap current: on the
                     original's side the actors' profiles first, as the static initializers that make them (the 388
                     that call 0x0019B51C) leave them, and their names (0x005D0FF8); each id of the group with model
                     files, and its loaded files' addresses
  'rload id a h'     one actor's model files loaded (0x0019B064 on the profile for `id`, `a` its second argument, in the
                     task's heap when `h` is 1, else with none given), the task's heap current: the profiles and names
                     made first as for 'rgrp'; the profile's loaded files' addresses
  'rshw'             the shadow shapes made (0x001B8DCC with no heap) with the task's heap current (on the original's
                     side the static initializer of the shapes' names, 0x005CDBA8, run first): the singleton's and
                     its four draw items' blocks, its two words (0x0070BCD0), and of its two plane instances what the
                     set-up gives them: their layer, flags, first material's flags and each mesh's key, layer and +0x89
  'rbuf'             the screen buffer holder made (0x002C3034 with no heap) with the task's heap current: its block,
                     its command list's copy, its two words and the statics beside them (0x0070BBD8 to 0x0070BBF7) and
                     the VRAM cursors
  'rmsg'             the message manager made (0x004AE0E0 with no heap) with the task's heap current: its block, the
                     project's object, its LibMessageStudio project and section table, its colors (with their count's
                     cookie), styles and attributes; the flow files' list and each one's name; both trees' nodes;
                     each message file's object, its LibMessageStudio message and section table; its two words
                     (0x0070D7D0)
  'rpset hex'        a made-up message project file (the bytes) and a project's object as 0x004ADEDC makes it, both
                     from the task's heap: their addresses
  'rtset hex'        a made-up message file and a message file's object as 0x004AF390 makes it, the same way
  'rproj h'          0x00490724 on the project's object and file, with the task's heap (h 1) or none, the task's heap
                     current: what 'rmsg' compares of a project, the object's block whole
  'rtxt h'           0x00490988 on the message file's object and file, the same way: the object's block whole, its
                     LibMessageStudio message and section table
  'rtred key color [c]'  made up: the color of the texture tree's node of that key ('rcre''s archive's with c), or of
                     'rtree''s, set (1 red)
  'rattach root'     'rcre''s accessor attached to its archive again (0x003FF1AC) at this folder (hex)
  'rregf name'       the layout archives' factory registered again (0x0048B8B8) under this extension: the extension kept,
                     the factories' count and whether the factory is their first
  'rcol i'           0x0011E7CC on the last project 'rproj' read, the color i (hex, a negative one as 32 bits): what it
                     answers and the four bytes (aa unwritten)
  'rflow hex'        made up: 0x004AE81C again on the message manager, its file list and entries cleared first, with the
                     bytes `hex` over the start of FlowChart.byaml's in its archive in memory: the
                     files' count ('-' after it with no array for them), each one's name, size and state, and the
                     entries' tree as 'rput' gives one
  'rtree n k'        a tree map (0x14 bytes) with n nodes from the task's heap, its nodes as the message manager's
                     (k 0 the flow entries', 1 the message files'), made as 0x004AE81C makes them inline
  'rput key value'   the key and value put in it as 0x004AE81C puts them inline (0x00687F18 to insert, 0x0069149C to
                     find in a full one): the tree's count, most, free head and root, and each node (its key, value,
                     colour and children while in use, the next free one while free)
  'rreset h'         0x00232CA8 on it, with the task's heap (h 1) or none: the singleton's block, every byte written
                     since 'rhold' marked
  'rtab n'           the manager's uniform table made as 0x00505094 makes it (n words from the current heap, 0x0010CEE0),
                     each null (the game then fills them all)
  'rsym i [name=word]...'  the shader's symbol table i (0 or 1) written with those entries
  'runi i'           0x0050525C on the manager for uniform number i: the blocks made and the table
  'runi i s'         the same for shader s of the manager's default shader file (its contents' +0x18 list): the answer
  'rfind t k name'   0x005616A0 for a slot of table t and kind k: its answer, the slot's bytes and its name's offset
  'rcfg f'           nn::cfg answering the stereo camera settings' read (0x00108630, between 0x0010140C and 0x001024E0,
                     each returning at once) with the bytes f + i, logged 'cs:'
  'rpskip'           a test-only cut: from now on the root task's prepare makes no render task (its call of createTask
                     at 0x004ECCAC skipped, null its answer), logged 'RP:' with the argument's first two heap entries
                     (their parent heap and shrink byte), so it runs past the render task's prepare, which is not ported
                     to its end (startup_prepare_thread; docs/startup-world.md)
  'rroots n'         made up (main's two root heaps are always there): the root heap array's count (0x0079E048) set to n
  'rasset c'         the asset singleton made in the task's heap (0x00272570; c 1: its instance pointers cleared
                     first, so the filter's holder is there already): its address; then the singleton, its
                     environments, the post-effect filter's holder, the filter and its task, and the two singletons'
                     globals, byte for byte
  'rdata <hex>'      the bytes in a block of the task's heap, made the singleton's SceneEnv.byaml (its resource's +0x14)
  'renv k name'      0x002715F8 (the singleton, k, the name): the singleton and its environments, every byte written
  'rsw k name'       since 'rasset' marked; 'rsw' is the same for 0x00271968
  'rclr <hex>'       the bytes in a block of the task's heap read as a color-set file into the first environment's
                     color block (0x0016A508), compared as 'renv' is; answers the block's address, 0 (nothing read)
                     when there is no room
  'rfset path h [k]' the post-effect filter's set-up (0x0016CF38) on the holder's filter with the task's heap current:
                     the model file at `path` in World ('=' the set-up's own text of "Environment/PEMorningFog.bch",
                     0x0016D348), the "Filter" heap made in the task's heap (h 1) or the current heap (h 0). The
                     filter's heap (+0x24) is cleared first, as a filter never set up (its old heap left as it was),
                     unless k is 1 (the old heap then destroyed by the set-up). Compared:
                     the filter and its task; the animator, its table, play arrays, slots and the slots' block; each
                     animation's object and its two arrays; each of the instance's material states' flags (+0x00), and
                     the instance's +0x134 and +0x164
  'rm1c v'           the engine singleton's word at +0x1C set to the framework (v not 0) or null
  'rcull v'          the Culling thread's byte at +0x8C set to v (its calc then calls 0x00232F40)
  'rsleep n'         the main thread sleeps n nanoseconds (0x00106394), so the Culling thread runs: the singleton's
                     globals it wrote meanwhile (its wait, the first time) are compared
  'rsing t'          the third singleton made (0x0012F77C with no heap) with the task's heap current: every block made
                     but the Culling thread's stack (its thread runs on its own), its two words (0x0070B960), the Culling
                     thread's wait (0x0070B934), the stereo settings' flag and block (0x00714A68, 0x0079D13C), the thread
                     manager's list and the VRAM cursors. With t 0 the constructor's last part (0x00133378 on, the
                     delegate given to the engine singleton's +0x1C) is stood in for and logged 'T<singleton>'; with t 1
                     it runs: the framework's +0x18C, where it gives the delegate, is compared too
  'rlcut'            a test-only cut: from now on the light singleton's two lights are not made (each turn of its
                     constructor's loop, 0x0016CD58 to 0x0016CE10, skipped), logged 'LT:<i>'
  'rlight c'         the light singleton made in the task's heap (0x0016B550; c 1: its instance pointers cleared
                     first): its address; then the singleton, its buffers' block, its items' block, its two lights
                     with what they made and the light set's records' words they wrote (and 0x0070BA40), its two
                     words (0x0070BB18) and, the first time, the identity matrix and its guard (0x007AF2A4, 0x007270F4)
  'rlword i to from' the light set's record i (the first light's first list's copy i's source) given its word at
                     `from` at `to` too (ours: its relocation and binding with it); 'rlbyte i off v' its byte set;
                     'rlname i k v' its name's byte k set: all before a light is set up again ('rlredo')
  'rlstate k h n f'  the singleton's light k's frame count (+0x0C) set to n and +0x71 to f, then its state handler h: 0 executeSleep
                     (0x0026F4D8), 1 enterLoop (0x0026F788), 2 enterFadeOut (0x0026F8D0); the light and what it holds
  'rlredo'           a light made in the task's heap (0x0010BAB4, 0x0026FCE8) and set up from the light set
                     (0x0026F2F4): its address; the light, what it made, the records' words it wrote and 0x0070BA40
  'rlblend k t d s'  0x002FF068 on two 0x70-byte blocks of the task's heap holding d and s (0x6C bytes each, the
                     first's +0x6C the second), with k as `take` and t's bits: the first block
  'rlbuf v l e x c b t f'  a 0x6C-byte object from the task's heap (0x0010CEE0) and a block from it of the size
                     0x003FA02C gives (0x0058FAAC, alignment 0x10), laid out by 0x003F9B70 from the parameters (v+1
                     views, l lights, e environments, x extra words, the commands c, their blend b, the table t and its
                     flag f): the size and the block's address; the object and the block
  'rlent r j w0 w4 h wC w10 w14 w18 s d'  row r's entry j of the last 'rlbuf' table given its words (h the two
                     halfwords at +8), +0x1C s and +0x1D d
  'rltab k'          0x003FA6B0 on the last 'rlbuf' table with its pair k current (+0x48): the block, every byte
                     the call wrote
  'rtop b'           the render task made TaskRender's instance (0x0014B1B0, as the root task's callback does), and
                     the top screen's viewport made as the prepare makes it (0x0014BE28 to 0x0014BE64) at its +0x1B0;
                     with b 1, the bottom screen's too (to 0x0014BEA8) at its +0x1B4
  'rfont h'          the font holder made (0x0013B418 with no heap) with the task's heap current, then its fonts
                     loaded (0x0013B020, in the task's heap when h is 1, else none given): the holder (its disposer
                     when new), each font made and its file whole, the holder's two words, the table's guard
                     (0x0070D788) and, once filled, the table (0x0076F090)
  'rpause'           the pause menu's holder made (0x004AB4D0 with no heap) with the task's heap current, the static
                     initializers it reads run first (0x005E6138, 0x005C25FC, 0x005EDD90): the blocks made, its two
                     words (0x0070BD68) and the default view's target (0x0079DCB8)
  'r850', 'r898'     0x001664CC's and 0x00503BE4's singletons made with no heap, the task's heap current: the blocks
                     made and their two words (0x0070B850, 0x0070B898)
  'rpage'            a page (0x00494CF8, 0x84 bytes from the task's heap, named by the pause page's name) added to the
                     pause menu's input (0x004A0988)
  'rshow i r'        0x004A09C4 on the pause menu's input for page i (0 the pause page, then those 'rpage' made; ff
                     none), r its `remember`: the input's history head, the page shown and each page's history node
  'rff <hex>|- a'    a font file of the test's own in a block of the task's heap (alignment 0x80; '-' the last one
                     again), and a ResFont made in the heap (0x00421244) and given it (0x00420F0C), twice when a is 1:
                     the two answers; the font, and the file whole
  'rlhold n a'       a layout holder (0x00168434, 0x74 bytes from the task's heap) loaded with layout n (0x001673D0, the
                     name's bytes), room for one animation (0x0016773C) and animation a bound to it (0x00166C20, no
                     group), the task's heap current, the set-up's static initializers run the first time (as 'rgui'):
                     its address; every block made
  'rgui i s'         the singleton at 0x0070B800 made in the task's heap (0x0012DF9C with no heap), after the 3x4
                     identity is made (0x003E2134) when i is 1, and set up (0x0012D18C) when s is 1, its static
                     initializers run the first time (SET_UP_INITS): its address; every block the calls made, the
                     instance words, the identity matrices and their guards when made the first time, the stereo
                     settings when read the first time, and with s the guard of "Localize" and its string when made
                     and the layout singleton when written
  'rtypes'           each pane kind's type information's parent, as the static initializers left the words
  'r70a'             the singleton at 0x0070A500 made with no heap (0x004C8E10) and set up with the task's heap
                     (0x004C870C), that heap current: its address and its six name lists' texts; every block the
                     calls made (each pair's name word left out), the instance words and the light names' guard
  'rfaders'          the fader set made with no heap (0x0014A250), the task's heap current: the blocks made, its words
  'rfmk i'           the fader set's factory i (the table at 0x00796774) given the task's heap: the task's address
                     and the blocks made
  'rfexec i'         the loading fader 'rfmk 4' made: its machine's per-frame handler of state i, from its table
  'rscene'           the first scene's task by its factory (0x00688458), as 'rfmk': its block, state tables and names,
                     then the engine's +0x25 and the +0x16 of the singleton at 0x00712588
  'rsenter i'        the last 'rscene' task's enter handler of state i, from its table
  'rfirst'           the first scene asked for (0x0014ADB4), the engine's task manager set first: the first fader's state
                     and its request, the engine's first listener and the pool's requests
  'rbefore'          the manager's beforeCalc (0x0049D1E8): the first request's task, its states and the engine's +0x25
  'rent'             the task 'rfmk' made last entered as the task manager enters one (0x0049F7D4): its +0x1E9, its
                     two nodes, and the nodes it can join (the manager's +0x130, SysCalc, AppCalc and the three
                     AppDrawFinals), each node as its four links, its lock and its pause flag
  'rfs s a'          the slot at vtable offset s of the task 'rfmk' made last, with the argument a (the node got for
                     +0x50): its +0x1E9 and nodes and the nodes they can join, as 'rent'
  'rts s a'          the render task's slot at vtable offset s with the argument a (the node got for +0x50): its four
                     nodes and the nodes they can join, as 'rent'
  'rmtat k'          the render task's fourth node put in the method tree as kind k (its slot +0x10): that node and
                     the nodes it can join, as 'rent'
  'rtpar'            the render task put last under the task 'rfmk' made last (0x0049FBC4)
  'rt61 v'           the render task's +0x61 set to v
  'rroot'            a root task (the factory 0x00103C10) in the task's heap: its address and block; the one the next
                     four work on
  'rosel i'          root task i (in the order 'rroot' made them) the one worked on
  'ros s a'          its slot at vtable offset s with the argument a (the node got for +0x50): every root task's two
                     nodes, the nodes they can join as 'rent', and both screens' SysDraw, AppDraw and AppDrawFinal
  'ropar i'          it put last under root task i, or under the render task when i is 'r' (0x0049FBC4), under the fader
                     'rfmk' made last when 'f', or under a new fader that has no node of any kind when 'n'
  'ropd'             both its nodes given a pause listener, whose calls are logged 'P<node>:<flag>:<the flag before>'
  'ro61 v'           its +0x61 set to v
  'rbot'             the bottom screen's viewport made as the prepare makes it (0x0014BE68 to 0x0014BEA4) at the
                     render task's +0x1B4
  'rvpf w a b c d'   the render task's viewport w (0 the top's at +0x1B0, 1 the bottom's at +0x1B4) given the corners
                     (a, b) and (c, d) (float bits, +0x04 to +0x10)
  'rvp0 w'           the render task's viewport w cleared (null)
  'rstart'           the render task's enter (slot +0x30, 0x0014B768) with the task's heap current: the render
                     singleton's start (0x00132384), which loads Actor/ZSurface.bch and makes its three instances.
                     The answer: its +0x2C1E, the three instances' words and, for each instance, what the start sets
                     or reads of it; then every camera set's eye, target, up, view, inverse (+0x120), direct camera,
                     perspective (and for the camera sets its two matrices) and direct projection
  'rsclr k'          the render singleton's instance word k (0: +0x2BE4, 1: +0x2C2C, 2: +0x2C30) cleared
  'rdpj k'           0x00493EE0 on the third camera set's direct projection with a fixed matrix (put in the set's
                     perspective's +0x08: a -0, a NaN and an infinity among it) and pivot k: the projection's dirty
                     flag and matrix

0x00504ED0's part that runs the GPU (0x00504F4C to 0x00505058) is the renderer's on our side: the original's is
skipped and logged as 'V<dst>,<size>,<the bytes>'.
"""
import contextlib
import struct

import arm_original
import block_compare
import startup_calc
import startup_calc_draw
import startup_calc_input
import startup_effect_draw
import startup_effect_entry
import startup_effect_lit
import startup_effect_start
import startup_fade  # noqa: E402
import startup_layout_anim  # noqa: E402
import startup_first  # noqa: E402
import startup_window  # noqa: E402
import startup_play_screen  # noqa: E402
import startup_play_ui  # noqa: E402
import startup_root_step
import startup_title  # noqa: E402
import startup_touch_button  # noqa: E402
import startup_item_cell  # noqa: E402
import startup_item_slot  # noqa: E402
import startup_scene
import startup_sound

OPS = ('rtask', 'rprep', 'rpwire', 'rinst', 'r70a', 'rfaders', 'rfmk', 'rscene', 'rsenter', 'rfexec', 'rfirst', 'rbefore', 'rent', 'rfs', 'rts', 'rmtat', 'rtpar', 'rt61', 'rroot', 'rosel', 'ros', 'ropar', 'ropd', 'ro61', 'rmk', 'rvp', 'rslot', 'rmt', 'rpos', 'rtgt', 'rvram', 'rcur', 'rhold', 'rreset', 'rtab',
       'rsym', 'runi', 'rfind', 'rfill', 'rgx', 'rsing', 'rcfg', 'rm1c', 'rcull', 'rsleep', 'rpskip', 'rroots', 'rasset', 'rdata', 'renv', 'rsw', 'rclr', 'rfset', 'rdef', 'rlcut', 'rlight', 'rlbuf', 'rlent', 'rltab', 'rcam', 'rshd', 'rnames', 'rgrp', 'rload', 'rshw',
       'rlword', 'rlbyte', 'rlname', 'rlredo', 'rlstate', 'rlblend', 'rlyo', 'rlyt', 'rarc', 'rshb', 'rlytn', 'rtex', 'rtmax', 'rtlong', 'rcmp', 'rmpage', 'rsapp', 'rtred', 'rattach', 'rregf', 'rcre', 'rlay', 'rfmsg', 'rntext', 'rlabel', 'ruinfo', 'rfit', 'rreuse', 'rdefer', 'rcolor', 'rring', 'rkern', 'rtabl', 'rwrite', 'rfarc', 'rldraw', 'rldrawg', 'rldrawer', 'rtdraw', 'rtbox', 'rtmat', 'rpad', 'rplace', 'rldframe', 'rlwmat', 'rpat', 'rfree',
       'rbot', 'rvpf', 'rvp0', 'rstart', 'rsclr', 'rdpj',
       'rtop', 'rfont', 'rpause', 'r850', 'r898', 'rpage', 'rshow', 'rff', 'rgui', 'rlhold', 'rtypes',
       'rbuf', 'rmsg', 'rpset', 'rtset', 'rproj', 'rcol', 'rflow', 'rtxt', 'rtree', 'rput') + startup_calc.OPS + startup_calc_draw.OPS + startup_calc_input.OPS + startup_effect_draw.OPS + startup_effect_start.OPS + startup_effect_entry.OPS + startup_effect_lit.OPS + startup_fade.OPS + startup_layout_anim.OPS + startup_first.OPS + startup_root_step.OPS + startup_title.OPS + startup_item_slot.OPS + startup_touch_button.OPS + startup_item_cell.OPS + startup_window.OPS + startup_play_screen.OPS + startup_play_ui.OPS
# 'rtdraw': its parameters, a caller's list and two colors, on the original's side
PARAMS = arm_original.HEAP + 0x900
_F32 = lambda v: struct.unpack('<f', struct.pack('<f', v))[0]
F32_TENTHS = [_F32(0.5 + _F32(_F32(0.1) * i)) for i in range(4)]   # 0.5f + 0.1f * i
# A test's own objects: a pause listener whose one slot is a function that only returns, and a vtable copied to change.
PAUSE_LISTENER, OWN_VTABLE = arm_original.HEAP + 0x780, arm_original.HEAP + 0x800
NOTHING, RETURN_NULL = 0x0025D910, 0x0010B3E4   # bx lr; mov r0, #0 then bx lr
APPEND_STRING, BUFFERED_VTABLE = 0x00689928, 0x006F6BB8
MADE_TEXT = arm_original.HEAP + 0x200000       # 'rmpage', 'rsapp': texts past a text's cap, up to 0x90020 bytes
FIRST_SCENE, FIRST_FACTORY = 0x0014ADB4, 0x00688458
SINGLETON, MAKE_SINGLETON = 0x0070B960, 0x0012F77C
TAIL, TAIL_END = 0x00133378, 0x001333EC
CFG_INIT, CFG_READ, CFG_END = 0x0010140C, 0x00108630, 0x001024E0
ENGINE, THREAD_MGR = 0x00712468, 0x00715430
SINGLETON_GLOBALS = [(0x0070B934, 0xC), (0x0070B960, 8), (0x00714A68, 1), (0x0079D13C, 0x20)]
BX_LR = 0xE12FFF1E
FACTORY, PREPARE = 0x0068821C, 0x0014BDE0
# In the manager's createTask, before it fills the new task's heaps: their array is at sp + 0x18
MAKE_TASK_HEAPS = 0x0049D4C4
# 'rpwire': where the prepare's start-up C to F calls return; the first (the light singleton's) starts the count
WIRE_RETURNS = (0x0014BF2C, 0x0014BF38, 0x0014BF58, 0x0014BF7C, 0x0014BF88, 0x0014BF94, 0x0014BFA0, 0x0014BFAC,
                0x0014BFB8, 0x0014BFD0, 0x0014BFDC, 0x0014BFE8, 0x0014BFF4,
                # start-ups G-b and H: the layout singleton's set-up; the interface object's; the singleton at 0x0070A500
                # set up; the capture heap; the fader set; its tasks
                0x0014C000, 0x0014C018, 0x0014C03C, 0x0014C068, 0x0014C074, 0x0014C088)
PREPARE_BUDGET = 2_000_000_000
FRAME_HEAP_VTABLE, UNIT_HEAP_VTABLE = 0x006F7D40, 0x006F79B0
# 'rstart': the render singleton's three instance words; 'rdpj': 0x00493EE0 and the matrix it is given
START_WORDS = (0x2BE4, 0x2C2C, 0x2C30)
DIRECT_SET = 0x00493EE0
DPJ_MATRIX = (0x3F800000, 0x40000000, 0x40400000, 0x40800000, 0x80000000, 0x7FC00000, 0x40E00000, 0x41000000,
              0x7F800000, 0x41200000, 0xC1300000, 0x41400000, 0x41500000, 0x41600000, 0x41700000, 0x00000000)
ROOT_HEAPS = 0x0079E048
MAKE_RENDER_TASK = 0x004ECCAC   # the root task's prepare's call of createTask for the render task
RENDER_MGR, HOLDER = 0x0070BC28, 0x0070B928
MAKE_MGR, MAKE_HOLDER, RESET_HOLDER = 0x00504C5C, 0x002330F8, 0x00232CA8
LOAD_DEFAULTS = 0x00505094
CAMERAS, MAKE_CAMERAS = 0x0070B9E8, 0x0050450C
SHADERS, MAKE_SHADERS = 0x0070BA08, 0x002C2574
LAYOUT, MAKE_LAYOUT, SET_UP_LAYOUT, LOAD_ARCHIVE = 0x0070B898, 0x00503BE4, 0x00503A8C, 0x00503CA4
NEW_ARCHIVE, CREATE_ARCHIVE, ADD_TEXTURE = 0x006892D0, 0x0023288C, 0x0026E810
GET_COLOR, READ_FLOW = 0x0011E7CC, 0x004AE81C
ATTACH, REGISTER_FACTORY = 0x003FF1AC, 0x0048B8B8
# Start-up G-a: the layout build (0x004045A8), a layout's constructor (0x00404C78) and the game's layout vtable; the
# control creator's slot +0x08 the test gives (0x002319CC, which does nothing and nothing in the build calls)
DEFAULT_TAGS, DEFAULT_TAGS_INIT = 0x00725968, 0x005EFB5C   # nw::font's default tag processor and its initializer
# the text box's constructor, the game box's vtable and the base's
TEXT_BOX, GAME_TEXT_BOX_VTABLE, TEXT_BOX_VTABLE = 0x00405AE0, 0x006C6380, 0x006F014C
BUILD_LAYOUT, MAKE_LAYOUT_OBJ, GAME_LAYOUT_VTABLE, GET_RESOURCE = 0x004045A8, 0x00404C78, 0x006EE450, 0x003FF0D8
CREATE_CONTROL = 0x002319CC
GET_TEXTURE, COMPARE_KEYS = 0x0026EA80, 0x0069190C
LAYOUT_LOAD_CALL, FONT_ALLOCATORS, RESOURCE_MGR = 0x00503B90, 0x00714C80, 0x007153D0
SET_UP_DRAWER, ARCHIVE_NAMES = 0x003FDFF4, 0x0074F5C0
# Start-up E (docs/startup-world.md): the font holder and its loader, the table it fills and the table's guard; the
# pause menu's holder; two singletons; the static initializers the pause menu reads (0x005E6138: the rectangle at
# 0x0070BD58 and the texts at 0x0074FAD0; 0x005C25FC: the default view at 0x0079DBA0).
FONTS, MAKE_FONTS, LOAD_FONTS, FONT_TABLE, FONT_GUARD = 0x0070D780, 0x0013B418, 0x0013B020, 0x0076F090, 0x0070D788
PAUSE, MAKE_PAUSE = 0x0070BD68, 0x004AB4D0
INVALID_POINTER, INVALID_POINTER_INIT = 0x00714EC8, 0x005EDD90   # as startup_inputprep.py runs it
MAKE_RES_FONT, SET_RESOURCE = 0x00421244, 0x00420F0C
MAKE_PAGE, ADD_PAGE, SHOW_PAGE = 0x00494CF8, 0x004A0988, 0x004A09C4
MAKE_INSTANCE = 0x0014B1B0   # the render task made TaskRender's instance (0x00712F70)
OBJ850, MAKE_850, OBJ898, MAKE_898 = 0x0070B850, 0x001664CC, LAYOUT, MAKE_LAYOUT
PAUSE_INIT, PAUSE_INIT_WORDS, VIEW_INIT, VIEW = 0x005E6138, (0x0070BD48, 0x20), 0x005C25FC, 0x0079DBA0
COMMAND_CURSOR = 0x00715480   # what 0x0041F7CC gives and 0x0041F7DC sets
PICTURE_VTABLE, WINDOW_VTABLE, PART_VTABLE = 0x006F00EC, 0x006F0090, 0x006D77FC
ALONE_COMMANDS = 0x1000   # the same for 'rldrawer'
TEXT_COMMANDS = 0x4000   # the same for 'rtdraw'
WINDOW_COMMANDS = 0x18000   # the bytes 'rzwdraw' gives a window's commands
DRAW_COMMANDS = 0x8000   # the bytes 'rldraw' gives a layout's commands
GAME_UI, MAKE_GAME_UI, SET_UP_GAME_UI = 0x0070B800, 0x0012DF9C, 0x0012D18C
# 0x0012D18C's static initializers: the cameras' angle (0x0070B808), the two layouts' names (0x00713BA0, 0x007135E0) and
# the type information of the pane, the picture, the bounding box, the part, the window, the text box, and the game's text
# box and part (0x00714C8C, 0x00714C94, 0x00714C6C, 0x00714C90, 0x00714CA0, 0x00714C9C, 0x0070B880, 0x0070B884), each pane
# kind's parent read in the walk over the layout's panes
SET_UP_INITS = [0x005A5A38, 0x005E4354, 0x005ECE88, 0x0059F778, 0x005AEB54, 0x005B9410, 0x005A3984, 0x005A851C,
                0x005AEB6C, 0x005C3EA0, 0x005EAE58, 0x005EF9A4]   # the faders' layouts' names, "Cm_LoadIconT" and "Cm_Wipe"
PANE_TYPES = (0x00714C6C, 0x00714C8C, 0x00714C90, 0x00714C94, 0x00714C9C, 0x00714CA0, 0x0070B880, 0x0070B884)   # 'rtypes'
MAKE_HOLDER_74, LOAD_LAYOUT, ALLOC_ANIMS, BIND_ANIM = 0x00168434, 0x001673D0, 0x0016773C, 0x00166C20   # 'rlhold'
LOCALIZE_GUARD = 0x0070B8B0   # the guard of 0x001677CC's static "Localize" (the SafeString after it)
ACTOR_NAMES_INIT, ACTOR_NAMES, ACTOR_MODELS = 0x005D0FF8, 0x00729028, 0x00707C80
ACTOR_GROUPS, ACTOR_COUNTS = 0x00693A60, 0x00693CE0
SHADOWS, MAKE_SHADOWS = 0x0070BCD0, 0x001B8DCC
SCREEN_BUFFER, MAKE_SCREEN_BUFFER = 0x0070BBD8, 0x002C3034
APP_TEXT_SEARCHER, UNWRITTEN = 0x006EF5F8, 0xAAAAAAAA
MATERIAL_INIT = 0x00406674
MESSAGES, MAKE_MESSAGES = 0x0070D7D0, 0x004AE0E0
READ_PROJECT, READ_TEXT = 0x00490724, 0x00490988
PROJECT_VTABLE, TEXT_VTABLE = 0x006F5920, 0x006F4F10
TREE_INSERT, TREE_FIND, NODE_VTABLES, SAFE_STRING = 0x00687F18, 0x0069149C, (0x006F4F5C, 0x006F4F48), 0x006F5988
SHAPES_INIT, SHAPE_NAMES, SHAPES_INIT_WORDS = 0x005CDBA8, 0x0074F7E8, 0x0070BCE0
PROFILES, MAKE_PROFILE, LOAD_GROUP, LOAD_MODELS = 0x00727C28, 0x0019B51C, 0x002610A0, 0x0019B064
INIT_TABLE, INIT_TABLE_END = 0x006FD2C0, 0x006FE5F8   # the static initializers, each entry its address plus its word
PROFILE_SIZE = 0x248                                  # through the 0x20 model slots at +0x1C8
_profiles_made = None


def _profiles(code):
    """The profiles as the static initializers that make them leave them: each initializer that calls 0x0019B51C run
    in an emulator of its own over code.bin alone (they make no heap blocks), and each profile's bytes and the table's
    words taken from it. Every id must have exactly one profile, its id at +8."""
    global _profiles_made
    if _profiles_made is not None:
        return _profiles_made
    from unicorn import arm_const as A
    base = 0x00100000
    starts = sorted({(INIT_TABLE + i + struct.unpack_from('<i', code, INIT_TABLE + i - base)[0]) & 0xFFFFFFFF
                     for i in range(0, INIT_TABLE_END - INIT_TABLE, 4)})
    sites = []
    for off in range(0, INIT_TABLE - base, 4):
        w = struct.unpack_from('<I', code, off)[0]
        if w >> 24 == 0xEB and (base + off + 8 + (((w & 0xFFFFFF) ^ 0x800000) - 0x800000) * 4) == MAKE_PROFILE:
            sites.append(base + off)
    inits = sorted({max(s for s in starts if s <= site) for site in sites})
    uc = arm_original.Emulator()
    uc.mem_map(base, 0x900000)
    uc.mem_write(base, code)
    ret = 0x10000000
    uc.mem_map(ret, 0x10000)
    uc.reg_write(A.UC_ARM_REG_C1_C0_2, uc.reg_read(A.UC_ARM_REG_C1_C0_2) | (0xF << 20))
    uc.reg_write(A.UC_ARM_REG_FPEXC, 0x40000000)
    for f in inits:
        uc.reg_write(A.UC_ARM_REG_SP, ret + 0xF000)
        uc.reg_write(A.UC_ARM_REG_LR, ret)
        uc.emu_start(f, ret, count=1_000_000)
        if uc.reg_read(A.UC_ARM_REG_PC) != ret:
            raise RuntimeError('the static initializer %X did not return' % f)
    table = bytes(uc.mem_read(PROFILES, 4 * 0x280))
    ptrs = struct.unpack('<640I', table)
    bad = [i for i, p in enumerate(ptrs) if not p or struct.unpack('<I', uc.mem_read(p + 8, 4))[0] != i]
    if bad or len(set(ptrs)) != 0x280:
        raise RuntimeError('the profile table is not one profile per id with its id at +8: %d sites, %d initializers, '
                           'ids %s' % (len(sites), len(inits), bad[:10]))
    _profiles_made = (table, [(p, bytes(uc.mem_read(p, PROFILE_SIZE))) for p in ptrs])
    return _profiles_made
def prepare_statics(o):
    """The static initializers TaskRender's prepare reads from the camera holder to the layout singleton, run as the
    3DS runs them before main (docs/startup-world.md, "The static initializers each step reads"): the actors'
    profiles (the 388 that call 0x0019B51C) and names (0x005D0FF8), the shadow shapes' names (0x005CDBA8), and the
    pause menu's rectangle, texts, default view and the pointer not on the panel (0x005E6138, 0x005C25FC,
    0x005EDD90), the ten options' names (0x0059A5F8), the fader set's factories (0x005A7CEC) and what the game UI's
    set-up reads (SET_UP_INITS). `o` is
    startup_run's original side, before main."""
    table, profiles = _profiles(o.code)
    o.o.write(PROFILES, table)
    for at, data in profiles:
        o.o.write(at, data)
    o.call(ACTOR_NAMES_INIT, [], budget=PREPARE_BUDGET)
    o.call(SHAPES_INIT, [])
    o.call(PAUSE_INIT, [])
    o.call(VIEW_INIT, [])
    o.call(INVALID_POINTER_INIT, [])
    o.call(OPTIONS_INIT, [])
    o.call(FADER_TABLE_INIT, [])
    for init in SET_UP_INITS:
        o.call(init, [])


VIEWPORT, NEW, NEW_IN = 0x0016E5A0, 0x0010BAB4, 0x0010CEE0
SLOT_TARGET = 0x0057FEF0
VRAM = 0x001B79FC
RECORD, FIND = 0x0050525C, 0x005616A0
POSTURE = 0x00715164
SCRATCH, SCRATCH_SIZE = 0x0074F838, 0x100
UPLOAD_GPU, UPLOAD_END = 0x00504F4C, 0x0050505C
# Not ported: the scene environments' own slots and the singletons' disposers. An op that calls one of
# them itself lets that call through (RenderOps.direct).
STOPS = [0x00270920, 0x00272DC0, 0x0016B880]
LIGHT_HANDLERS = [0x0026F4D8, 0x0026F788, 0x0026F8D0]   # 'rlstate': executeSleep, enterLoop, enterFadeOut
# Start-up H1: the singleton at 0x0070A500 (its maker and set-up), the light names' guard, the fader set and its table
OBJ70A, MAKE_70A, SET_UP_70A, LIGHT_NAMES_GUARD = 0x0070A500, 0x004C8E10, 0x004C870C, 0x00709E18
FADERS, MAKE_FADERS, FADER_TABLE = 0x00712450, 0x0014A250, 0x00796774
# 'rent', 'rts': a task entered as the task manager enters it, and a tree node put last under another
ENTER_COMMON, PUSH_BACK_CHILD = 0x0049F7D4, 0x0049FBC4
MAKE_ROOT = 0x00103C10
OPTIONS_INIT, FADER_TABLE_INIT = 0x0059A5F8, 0x005A7CEC
LIGHT, MAKE_LIGHT, LIGHT_LOOP, LIGHT_NEXT = 0x0070BB18, 0x0016B550, 0x0016CD58, 0x0016CE10
ID_GUARD, IDENTITY = 0x007270F4, 0x007AF2A4
IDENTITIES = [(0x007270F8, (0x007AF2D4, 0x40)), (ID_GUARD, (IDENTITY, 0x30))]   # each guard and its matrix
LIGHT_SIZE, LIGHT_ITEMS = 0x16248, 0xB00   # the singleton's buffers' block (0x003FA02C of its parameters), items'
BUF_SIZE, BUF_SET_UP, BUF_TABLE, TRY_NEW = 0x003FA02C, 0x003F9B70, 0x003FA6B0, 0x0058FAAC
ASSET, MAKE_ASSET, PE_HOLDER = 0x0070BC60, 0x00272570, 0x0070BB80
ASSET_ENVS = [(0x10, 0x588), (0x14, 0x588), (0x18, 0x5D4)]
READ_ENV, READ_SWITCHES = 0x002715F8, 0x00271968
SET_UP_FILTER, MORNING_FOG = 0x0016CF38, 0x0016D348
ENV_NAME = arm_original.HEAP + 0x6E000 + 0x1C00   # a SafeString and its text, for 'renv' and 'rsw'
CLR_ITER = ENV_NAME + 0x100                       # the iterator 'rclr' reads through
BYAML_ITER, READ_COLORS = 0x003C7A20, 0x0016A508
FRAMEWORK, GX_ALLOCATOR, RESOURCE_MGR = 0x00714FA8, 0x0070BB50, 0x007153D0
AT = arm_original.HEAP + 0x6E000   # the made-up shader: its symbols, a uniform, two tables and a slot
SYMS, UNIFORM, SLOT = AT, AT + 0x80, AT + 0xC0
TABLES = [AT + 0x100, AT + 0x800]
NAMES_AT = 0x200                    # each table's names, from its start
PARAM = 0x1234


class RenderOps:
    def __init__(self, orig, name, heap_mgr_ptr, device, device_size, roots, fault):
        self.root_tasks, self.root = [], 0
        self.orig, self.name, self.hm, self.roots, self.fault = orig, name, heap_mgr_ptr, roots, fault
        self.device = (device, device_size)
        self.watch = block_compare.BlockWatch(orig.uc, [(device, device_size), (SCRATCH, SCRATCH_SIZE)] +
                                              SINGLETON_GLOBALS + [(ASSET, 8), (PE_HOLDER, 8),
                                              (LIGHT, 8), (ID_GUARD, 4), (IDENTITY, 0x30), (0x0070BA40, 8),
                                              (FONTS, 0xC), (FONT_TABLE, 0x20), (PAUSE, 8), (OBJ850, 8),
                                              (OBJ898, 8), (VIEW + 0x118, 4)])
        self.hooks = []
        self.made_archive = 0   # the resource the last 'rcre' made
        self.fade = startup_fade.FadeOps(self)
        self.anim = startup_layout_anim.AnimOps(self)
        self.calc = startup_calc.CalcOps(self)
        self.draw = startup_calc_draw.DrawOps(self)
        self.input = startup_calc_input.InputOps(self)
        self.effect_draw = startup_effect_draw.EffectDrawOps(self)
        self.effect_start = startup_effect_start.EffectStartOps(self)
        self.effect_entry = startup_effect_entry.EffectEntryOps(self, self.effect_start)
        self.effect_lit = startup_effect_lit.EffectLitOps(self, self.effect_start, self.effect_entry)
        self.first = startup_first.FirstOps(self)
        self.window = startup_window.WindowOps(self)
        self.play_screen = startup_play_screen.PlayScreenOps(self)
        self.play_ui = startup_play_ui.PlayUiOps(self)
        self.title = startup_title.TitleOps(self)
        self.touch_button = startup_touch_button.TouchButtonOps(self)
        self.item_cell = startup_item_cell.ItemCellOps(self)
        self.item_slot = startup_item_slot.ItemSlotOps(self)
        self.root_step = startup_root_step.RootStepOps(self)
        self.reset()

    def reset(self):
        self.made_archive = 0
        self.close()
        self.task, self.heap, self.holder, self.pages = 0, 0, [], []
        self.scene = 0
        self.stereo, self.tail = 0, 1
        self.direct = None   # the stop an op calls itself, not stopped at
        self.set_up_inits = False
        self.anim.reset()

    def close(self):
        self.fade.close()
        for h in self.hooks:
            self.orig.uc.hook_del(h)
        for a, v in getattr(self, 'patched', {}).items():
            self.orig.o.write(a, v)
        if getattr(self, 'patched', {}):
            self.orig.uc.ctl_flush_tb()
        self.hooks, self.patched = [], {}

    def _install(self):
        from unicorn import UC_HOOK_CODE
        o = self.orig

        def stop(at):
            def hook(uc, pc, size, user):
                if at != self.direct:
                    raise self.fault('notported@%x' % at)
            return hook

        def upload(uc, pc, size, user):
            A = o.A
            sp = uc.reg_read(A.UC_ARM_REG_SP)
            dst, n = uc.reg_read(A.UC_ARM_REG_R10), uc.reg_read(A.UC_ARM_REG_R9)
            src = o.u32(sp)
            o.calls.append('V%x,%x,%s' % (dst, n, o.o.read(src, n).hex()))
            uc.reg_write(A.UC_ARM_REG_PC, UPLOAD_END)

        def tail(uc, pc, size, user):
            if not self.tail:
                o.calls.append('T%x' % uc.reg_read(o.A.UC_ARM_REG_R5))
                uc.reg_write(o.A.UC_ARM_REG_PC, TAIL_END)

        def cfg(uc, pc, size, user):
            if pc == CFG_READ:
                o.calls.append('cs:')
                out = o.reg(0)
                o.o.write(out, bytes((self.stereo + i) & 0xFF for i in range(0x20)))
                self.watch.written.update(range(out, out + 0x20))
            o.ret(0)

        for a in STOPS:
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, stop(a), None, a, a))
        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, tail, None, TAIL, TAIL))
        self.hooks.append(self.first.install())
        for a in (CFG_INIT, CFG_READ, CFG_END):
            self.patched[a] = o.o.read(a, 4)
            o.o.write(a, struct.pack('<I', BX_LR))
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, cfg, None, a, a))
        self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, upload, None, UPLOAD_GPU, UPLOAD_GPU))
        o.uc.ctl_flush_tb()

    def _node(self, at):
        """a method tree node's links, its lock and its pause flag, as h_ops.h's node() answers them"""
        o = self.orig
        return ','.join('%x' % o.u32(at + off) for off in (0x10, 0x14, 0x18, 0x1C, 0x3C, 0x44))

    def _trees(self):
        """the task manager's node at +0x130, then the method tree's SysCalc, AppCalc and the three AppDrawFinals"""
        mt = self.orig.u32(self.orig.u32(FRAMEWORK) + 0x20)
        return ';'.join([self._node(self._tm() + 0x130)] + [self._node(mt + at) for at in (0x70, 0xC0, 0x200, 0x340, 0x484)])

    def _tm(self):
        return self.orig.u32(self.orig.u32(FRAMEWORK) + 0x1C)

    def _used(self):
        # the ExpHeaps' blocks: a frame heap (the message manager's) and a unit heap (the actors') keep no list of them
        u = self.orig.u32
        return {b for h in startup_sound.heaps(u, self.roots) if u(h) not in (FRAME_HEAP_VTABLE, UNIT_HEAP_VTABLE)
                for b in block_compare.used_blocks(u, h)}

    def _sizes(self, blocks):
        """The heaps' blocks among `blocks` (addresses, 0 for none), as (address, size)."""
        return [b for b in self._used() if b[0] in blocks]

    def _filter_pieces(self, f):
        """What 'rfset' compares (the op's text above), as (address, size) pieces."""
        u = self.orig.u32
        pieces = [(f, 0x38)]
        if u(f + 8):
            pieces.append((u(f + 8), 0x58))
        a = u(f + 0xC)
        if a:
            pieces.append((a, 0xA8))
            if u(a + 8):
                pieces.append((u(a + 8), 4 * u(a + 4)))
            for k in (0x0C, 0x18):
                if u(a + k + 8):
                    pieces.append((u(a + k + 8), 0x28 * u(a + k + 4)))
            slots, count = u(a + 0x94), u(a + 0x90)
            if slots:
                pieces.append((slots, 0x14 * count))
                # the slots' block: each slot's targets and frames, from its first array (the block's start)
                al = lambda n: (n + 3) & ~3
                size = (al(2 * u(slots + 4)) + al(32 * u(slots + 0xC))) * count
                first = u(slots) or u(slots + 8)
                if first and size:
                    pieces.append((first, size))
            for i in range(u(a + 4)):
                anim = u(u(a + 8) + 4 * i)
                if anim:
                    pieces.append((anim, 0x18))
                    for at, size in ((u(anim + 8), 2 * u(anim + 0xC)), (u(anim + 0x10), 4 * u(anim + 0x14))):
                        if at:
                            pieces.append((at, size))
        inst = u(f)
        if inst:
            pieces += [(inst + 0x134, 4), (inst + 0x164, 4)]
            states = u(inst + 0x20)
            if states:
                pieces += [(u(states) + 0x154 * i, 2) for i in range(u(states + 4))]
        return pieces

    def _message_pieces(self, s):
        """What 'rmsg' compares (the op's text above), as (address, size) pieces."""
        u = self.orig.u32
        pieces = [(s, 0x68)]

        p = u(s + 0x18)
        if p:
            pieces.append((p, 0x24))
            pieces += self._project_pieces(p)
        files, n = u(s + 0x20), u(s + 0x1C)
        if files:
            pieces.append((files, 8 * n))
            for i in range(n):
                e = u(files + 8 * i)
                if e:
                    pieces.append((e, 0xC))
                    if u(e + 4):
                        pieces.append((u(e + 4), u(e + 8)))
        for tree, texts in ((s + 0x24, False), (s + 0x38, True)):
            nodes, most = u(tree + 8), u(tree + 0x10)
            if not nodes:
                continue
            pieces.append((nodes, 0x54 * most))
            if not texts:
                continue
            seen, todo = set(), [u(tree)]
            while todo:   # the nodes in the tree, from its root
                node = todo.pop()
                if not node or node in seen:
                    continue
                seen.add(node)
                todo += [u(node + 4), u(node + 8)]
                t = u(node + 0x18)
                if t:
                    pieces.append((t, 0x10))
                    pieces += self._lms_pieces(u(t + 8), 0x20)
        return pieces

    def _put(self, key, value):
        """'rput': the inline put of 0x004AE81C (0x004AECAC to 0x004AEDFC), its calls the original's."""
        o = self.orig
        u = o.u32
        m, vtable = self.tree
        text = o.call(NEW_IN, [len(key) + 1 + 8, self.heap, 4])
        o.o.write(text, struct.pack('<II', SAFE_STRING, text + 8) + key.encode() + b'\0')
        signed = lambda v: v - (1 << 32) if v & 0x80000000 else v
        if signed(u(m + 0x10)) <= signed(u(m + 0xC)):
            node = self._in_heap(lambda: o.call(TREE_FIND, [m, u(m), text]))[0]
            if node:
                o.put(node + 0x18, value)
        else:
            x = u(m + 4)
            if x:
                o.put(m + 4, u(x))
                length = min(len(key), 0x30)
                o.o.write(x, struct.pack('<3IB3x4I', vtable, 0, 0, 1, SAFE_STRING, x + 0x20, value, m))
                o.o.write(x + 0x20, key.encode()[:length] + b'\0')
                o.o.write(x + 0x50, b'\0')
            o.put(m + 0xC, u(m + 0xC) + 1)
            root = self._in_heap(lambda: o.call(TREE_INSERT, [m, u(m), x]))[0]
            o.put(m, root)
            o.o.write(root + 0xC, b'\0')
        return self._tree_text(m, vtable)

    def _tree_text(self, m, vtable):
        o = self.orig
        u = o.u32
        signed = lambda v: v - (1 << 32) if v & 0x80000000 else v
        nodes, most = u(m + 8), signed(u(m + 0x10))
        at = lambda n: str((n - nodes) // 0x54) if n else '-1'
        out = '%d,%d,%s,%s' % (signed(u(m + 0xC)), most, at(u(m + 4)), at(u(m)))
        for i in range(max(most, 0)):
            n = nodes + 0x54 * i
            out += ';%d:' % i
            if u(n) != vtable:
                out += 'free>' + at(u(n))
                continue
            key_at = u(n + 0x14)
            k = o.o.read(key_at, 0x31).split(b'\0')[0].decode('latin-1')
            out += '%s:%x:%d:%s:%s' % (k, u(n + 0x18), o.u8(n + 0xC), at(u(n + 4)), at(u(n + 8)))
        return out

    def _lms_pieces(self, at, size):
        """A LibMessageStudio object of `size` bytes at `at` (none for 0) and its section table."""
        u = self.orig.u32
        if not at:
            return []
        n = struct.unpack('<H', self.orig.o.read(at + 0xA, 2))[0]
        return [(at, size)] + ([(u(at + 0xC), 0x10 * n)] if u(at + 0xC) else [])

    def _project_pieces(self, p):
        """What a message project's object (at `p`) holds: its library object, its colors (from their cookie), styles
        and attributes."""
        u = self.orig.u32
        pieces = self._lms_pieces(u(p + 4), 0x40)
        if u(p + 0xC):
            pieces.append((u(p + 0xC) - 8, 8 + 4 * u(p + 8)))
        for at, n, size in ((u(p + 0x14), u(p + 0x10), 0x10), (u(p + 0x1C), u(p + 0x18), 8)):
            if at:
                pieces.append((at, size * n))
        return pieces

    def _line(self, pieces, whole):
        """The blocks line of `pieces` (the watched bytes marked) and of `whole` (every byte compared)."""
        return ' '.join(x for x in (block_compare.blocks_line(self.orig.o, self.watch, pieces), self._whole(whole)) if x)

    # What each start-up C to F singleton's op compares, given what its call made ('rpwire' reads them all at once).
    def _cam_pieces(self, got, made):
        s = self.orig.u32(CAMERAS)
        if got and s == got:   # the projection's two matrices, copied from the constructor's stack (0x00504770)
            self.watch.written.difference_update(range(s + 0x664, s + 0x6E4))
        return made, [(CAMERAS, 8)]

    def _shd_pieces(self, had, made):
        o = self.orig
        s = o.u32(SHADERS)
        pieces = []
        if s and not had:   # the holder and its copy of the file; the load's own blocks are the load's
            pieces.append((s, 0x37CA0))
            b = o.u32(s + 0x10)
            pieces += [p for p in made if p[0] == b]
        return pieces, [(SHADERS, 8)] + self._cursors()

    def _shw_pieces(self, had):
        """The shadow shapes' pieces, and their two plane instances' set-up as text for the answer."""
        o = self.orig
        s = o.u32(SHADOWS)
        pieces, planes = [], ''
        if s and not had:
            pieces.append((s, 0x154))
            pieces += [(o.u32(s + 0x140 + 4 * i), 0x98) for i in range(4) if o.u32(s + 0x140 + 4 * i)]
            for inst in (o.u32(s + 0x138), o.u32(s + 0x13C)):
                planes += ';%x:%x:%x:%x' % (inst, o.u8(inst + 0x16A), o.u32(inst + 0x164),
                                            struct.unpack('<H', o.o.read(o.u32(o.u32(inst + 0x20)), 2))[0])
                meshes = o.u32(inst + 0x64)
                for i in range(o.u32(inst + 0x5C)):
                    d = o.u32(meshes + 4 * i)
                    planes += ',%x/%x/%x' % (o.u32(d + 0x7C), o.u8(d + 0x87), o.u8(d + 0x89))
        return pieces, [(SHADOWS, 8)], planes

    def _buf_pieces(self, had):
        o = self.orig
        s = o.u32(SCREEN_BUFFER)
        pieces = []
        if s and not had:
            pieces.append((s, 0x28))
            if o.u32(s + 0x20):
                pieces.append((o.u32(s + 0x20), 4 * o.u32(s + 0x24)))
        return pieces, [(SCREEN_BUFFER, 0x20)] + self._cursors()

    def _group_answer(self, g):
        """Each id of group g with model files, and its loaded files' addresses."""
        o = self.orig
        parts = []
        for i in range(0x280):
            n = o.u8(ACTOR_COUNTS + i)
            if n and (o.u8(ACTOR_GROUPS + i) ^ 0x80) - 0x80 == g:
                p = o.u32(PROFILES + 4 * i)
                parts.append('%d:%s;' % (i, ','.join('%x' % o.u32(p + 0x1C8 + 4 * k) for k in range(n))))
        return ''.join(parts)

    def _font_pieces(self, before):
        o = self.orig
        s = o.u32(FONTS)
        pieces = [(s, 0x18)] if s else []
        for i in range(2):
            f = o.u32(s + 0x10 + 4 * i) if s else 0
            if f and f != before[i]:
                pieces.append((f, 0x50))
                file = o.u32(f + 8)
                if file:   # the words the conversion turned into addresses, and its magic
                    pieces.append((file, o.u32(file + 0xC)))
        return pieces, [(FONTS, 8), (FONT_GUARD, 4)] + ([(FONT_TABLE, 0x20)] if o.u32(FONT_GUARD) else [])

    def _single_pieces(self, kind, had, made):
        glob = {'rpause': PAUSE, 'r850': OBJ850, 'r898': OBJ898}[kind]
        return [] if had else made, [(glob, 8)] + ([(VIEW + 0x118, 4)] if kind == 'rpause' else [])

    def _wire(self):
        """'rpwire': the prepare to its stop, each start-up C to F call's blocks split at its return."""
        from unicorn import UC_HOOK_CODE
        o = self.orig
        had = {g: o.u32(g) for g in (CAMERAS, SHADERS, SHADOWS, SCREEN_BUFFER, MESSAGES, FONTS, PAUSE, OBJ850, OBJ898)}
        used = {}

        def at(uc, pc, size, user):
            # Writes into blocks a call made and freed again (a file's load buffer) are not what any op compares: only
            # the marks inside the blocks still in use are kept, as each op's own watch would see them.
            now = self._used()
            used[pc] = now
            # The blocks that hold no other: a heap's own block holds its blocks, and its free room is no block.
            blocks = sorted(now)
            leaves = [(b, n) for i, (b, n) in enumerate(blocks)
                      if not (i + 1 < len(blocks) and blocks[i + 1][0] < b + n)]
            end = self.device[0]
            for b, n in leaves + [(self.device[0] + self.device[1], 0)]:
                if b > end:
                    self.watch.written.difference_update(range(end, b))
                end = max(end, b + n)

        def clear(uc, pc, size, user):   # the task's heaps past the root heaps' count: the stack's leftovers, ours are 0
            o.o.write(uc.reg_read(o.A.UC_ARM_REG_SP) + 0x18, bytes(0x10))
        hooks = [o.uc.hook_add(UC_HOOK_CODE, at, None, a, a) for a in WIRE_RETURNS]
        hooks.append(o.uc.hook_add(UC_HOOK_CODE, clear, None, MAKE_TASK_HEAPS, MAKE_TASK_HEAPS))
        logged = len(o.calls)
        self.watch.clear()
        self.watch.start()
        try:
            o.call(PREPARE, [self.task], budget=PREPARE_BUDGET)
            stop = None
        except self.fault as e:
            stop = str(e)
        finally:
            self.watch.stop()
            for h in hooks:
                o.uc.hook_del(h)
        made, prev = {}, None
        for a in WIRE_RETURNS:
            if a in used:
                made[a] = sorted(used[a] - prev) if prev is not None else []
                prev = used[a]
        get = lambda a: made.get(a, [])
        lines, answer = [], []
        cam = o.u32(CAMERAS)
        lines.append(self._line(*self._cam_pieces(cam, get(0x0014BF38))))
        lines.append(self._line(*self._shd_pieces(had[SHADERS], get(0x0014BF58))))
        answer.append(self._group_answer(0) if 0x0014BF94 in used else '-')   # once the shadow shapes after it are made
        pieces, whole, planes = self._shw_pieces(had[SHADOWS])
        answer.append(planes)
        lines.append(self._line(pieces, whole))
        lines.append(self._line(*self._buf_pieces(had[SCREEN_BUFFER])))
        s = o.u32(MESSAGES)
        lines.append(self._line(self._message_pieces(s) if s and not had[MESSAGES] else [], [(MESSAGES, 8)]))
        lines.append(self._line(*self._font_pieces([0, 0])))
        lines.append(self._line(*self._single_pieces('rpause', had[PAUSE], get(0x0014BFDC))))
        lines.append(self._line(*self._single_pieces('r850', had[OBJ850], get(0x0014BFE8))))
        lines.append(self._whole([(OBJ898, 8)]))
        # start-ups G-b and H; the GPU memory blocks from the graphics allocator are the state line's
        gpu = {int(c.split('=')[1], 16) for c in o.calls[logged:] if c.startswith('a') and '=' in c}
        heaps = startup_sound.heaps(o.u32, self.roots)   # each fader's own: the heap tree compares them
        pieces = [b for a in (0x0014C018, 0x0014C03C, 0x0014C074, 0x0014C088) for b in get(a)
                  if b[0] not in gpu and not any(b[0] <= h < b[0] + b[1] for h in heaps)]
        answer.append(self._name_lists(o.u32(OBJ70A)))   # first: its names' words are left out of the line
        lay = o.u32(OBJ898)
        if lay and o.u32(lay + 0x10):   # what the loading icon's archive wrote in it; startup_layout compares the rest
            keep = {lay + k + i for k in (0x10, 0xAC, 0x64, 0x6C) for i in range(4)}
            self.watch.written.difference_update(set(range(lay, lay + 0x170)) - keep)
            pieces.append((lay, 0x170))
        lines.append(self._line(pieces, [(g, 8) for g in (GAME_UI, OBJ70A, FADERS)]))
        return stop, ' '.join(answer), ' '.join(x for x in lines if x)

    def _name_lists(self, inst):
        """The six name lists of the singleton at 0x0070A500 (at `inst`; none for 0) as text: their words are the texts'
        addresses, which ours cannot give."""
        o, out = self.orig, ''
        for off in (0x14, 0x18, 0x1C, 0x20, 0x34, 0x38) if inst else ():
            out += ';'
            lst = o.u32(inst + off)
            pairs = o.u32(lst + 8) if lst else 0
            for i in range(o.u32(lst + 4) if pairs else 0):
                out += o.cstr(o.u32(pairs + 8 * i)) + ','
                self.watch.written.difference_update(range(pairs + 8 * i, pairs + 8 * i + 4))
        return out

    def _whole(self, pieces):
        o = self.orig
        return ' '.join('B%x:%s:%s' % (at, o.o.read(at, n).hex(), '1' * n) for at, n in sorted(pieces))

    def _cursors(self):
        o = self.orig
        g = o.u32(GX_ALLOCATOR)
        return [(o.u32(g + 0x20) + 8, 4), (o.u32(g + 0x24) + 8, 4)]

    def _factories(self):
        o = self.orig
        mgr, render = o.u32(RESOURCE_MGR), o.u32(RENDER_MGR)
        out, head = [(mgr + 0x10, 0xC)], mgr + 0x10
        n = o.u32(head + 4)
        while n != head and len(out) < 50:
            if not render <= n < render + 0x118:   # the render manager's own are in its block
                out.append((n, 0x10))
            n = o.u32(n + 4)
        return out

    @staticmethod
    def _light_pieces(o, s):
        """The singleton's two lights (0x0026FCE8, set up by 0x0026F2F4), each as _one_light gives it, and the two
        words at 0x0070BA40."""
        pieces = []
        for k in range(2):
            light = o.u32(s + 0xF9C + 4 * k)
            if light:
                pieces += RenderOps._one_light(o, light) + [(0x0070BA40, 8)]
        return pieces

    @staticmethod
    def _one_light(o, light):
        """A light: itself, its state tables and names, its two lists and their copies, and the file's records the
        first list copied (the words written in them)."""
        pieces = [(light, 0x74)]
        if o.u32(light + 0x18):
            pieces.append((o.u32(light + 0x18) - 8, 8 + 5 * 0x24))
        for table, size in ((0x24, 0x50), (0x2C, 0x28)):
            if o.u32(light + table):
                pieces.append((o.u32(light + table), size))
        for n in range(2):
            lst = o.u32(light + 4 * n)
            if not lst:
                continue
            pieces.append((lst, 0x54))
            for i in range(16):
                copy = o.u32(lst + 0xC + 4 * i)
                if copy:
                    pieces.append((copy, 0x70))
                    if n == 0 and o.u32(copy + 0x6C):
                        pieces.append((o.u32(copy + 0x6C), 0x6C))
        return pieces

    def _light_record(self, i):
        """The light set's record i: the singleton's first light's first list's copy i's source."""
        o = self.orig
        lst = o.u32(o.u32(o.u32(LIGHT) + 0xF9C))
        return o.u32(o.u32(lst + 0xC + 4 * i) + 0x6C)

    def _words(self, at, n):
        return ','.join('%x' % self.orig.u32(at + 4 * i) for i in range(n))

    def _start_line(self):
        """'rstart''s answer (h_ops.h's startLine is ours)."""
        o = self.orig
        s = o.u32(SINGLETON)
        out = ['%x' % o.u8(s + 0x2C1E)]
        for at in START_WORDS:
            i = o.u32(s + at)
            out.append('%x' % i)
            if i:
                out.append('%x,%x,%x,%x,%x,%x,%x' % (o.u8(i + 0x30), o.u32(i + 0x4C), o.u32(i + 0x50), o.u32(i + 0x134),
                                                     o.u32(i + 0x160), o.u32(i + 0x164), o.u8(i + 0x16A)))
        for k in range(6):
            c = o.u32(s + 0x28D0 + 4 * k)
            if not c:
                out.append('0')
                continue
            p = c + 0x68
            parts = [self._words(c + 0x14, 12), self._words(c + 0x44, 9), self._words(c + 0x120, 12),
                     self._words(c + 0x1C4, 12), '%x,%x' % (o.u8(p + 4), o.u8(p + 5)), self._words(p + 0x94, 9)]
            if k >= 3:   # the camera sets' perspective matrices are made; the stereo sets' are left as they were
                parts.append(self._words(p + 8, 32))
            parts += ['%x' % o.u8(c + 0x1F4 + 4), self._words(c + 0x1F4 + 0x94, 16)]
            out.append('|'.join(parts))
        return ';'.join(out)

    def _panes(self, lay):
        """The layout's panes, as drawingState goes through them."""
        todo, out = [self.orig.u32(lay + 0x10)], []
        while todo:
            p = todo.pop()
            out.append(p)
            link = self.orig.u32(p + 0x14)
            while link != p + 0x14:
                todo.append(link - 4)
                link = self.orig.u32(link)
        return out

    def _materials(self, p):
        """The materials of the picture or window at p, the content's before the frames'."""
        o = self.orig
        if o.u32(p) == PICTURE_VTABLE:
            found = [o.u32(p + 0xA4)]
        elif o.u32(p) == WINDOW_VTABLE:
            found = [o.u32(p + 0xD4)] + [o.u32(o.u32(p + 0xD0) + 8 * i + 4) for i in range(o.o.read(p + 0xCD, 1)[0])]
        else:
            found = []
        return [m for m in found if m]

    def _clear_kinds(self, lay):
        """render_ops.cpp's clearKinds: what a draw reads of the materials and their making leaves as the heap had it."""
        o = self.orig
        for m in (m for p in self._panes(lay) for m in self._materials(p)):
            if not o.o.read(m + 0x9E, 1)[0] & 4:
                o.o.write(m + 0x6A, b'\0\0')
            for i in range(o.u32(m + 0x74) & 3 if o.u32(m + 0x7C) else 0):
                t = o.u32(m + 0x7C) + 0x20 * i
                if o.o.read(t + 9, 1)[0] not in (*range(12), 18, 19):
                    o.put(t + 0x1C, 0)

    def _change(self, lay, change):
        """render_ops.cpp's changeMaterials, made in the original's memory."""
        o = self.orig
        for p in self._panes(lay):
            kind = o.u32(p)
            if kind == PICTURE_VTABLE:
                m = o.u32(p + 0xA4)
                if change == 1:
                    o.put(p + 0xA4, 0)
                elif change == 0xB:
                    o.o.write(m + 0x66, b'\x01')
                    cap, n = o.u32(m + 0x74), o.u32(m + 0x78) >> 4 & 3
                    for i in range(n):
                        o.o.write(o.u32(m + 0x7C) + (cap & 3) * 0x20 + (cap >> 2 & 3) * 0x14 + 8 * i + 1, b'\x03')
                elif change <= 3 and o.u32(m + 0x78) & 3 > change - 2:
                    o.o.write(o.u32(m + 0x7C) + 0x20 * (change - 2) + 9, b'\x01')
            elif kind == WINDOW_VTABLE:
                if change in (4, 6):
                    for i in range(change == 6, o.o.read(p + 0xCD, 1)[0]):
                        o.put(o.u32(p + 0xD0) + 8 * i + 4, 0)
                if change == 5:
                    o.put(p + 0xD4, 0)
            elif kind == PART_VTABLE and 7 <= change <= 10:
                o.o.write(p + (0xC0 if change in (7, 9) else 0xC1), b'\x01')

    def draw_window(self, w, words):
        """startup_first.py's 'rzwdraw': the window's own slot +0x10 between the drawer's begin and end, as 'rldraw'."""
        o = self.orig
        ui, holder = o.u32(GAME_UI), o.u32(w + 0x1C)
        lay = o.u32(holder)
        drawer, info = ui + 0x20, ui + 0x6B4
        kids, n = [], o.u32(w + 0x4C)
        while n != w + 0x48:
            kids.append(n - 4)
            n = o.u32(n + 4)
        self._clear_kinds(lay)

        def slot(obj, at, args):
            return o.call(o.u32(o.u32(obj) + at), [obj] + args, budget=PREPARE_BUDGET)

        def draw():
            buf = o.call(0x0010BA78, [WINDOW_COMMANDS])
            o.o.write(buf, b'\0' * WINDOW_COMMANDS)
            o.o.write(drawer + 0x88, b'\0' * 0x570)
            o.o.write(drawer + 0x62C, b'\0' * 8)
            slot(lay, 0x30, [info, 1])
            o.call(0x001150B0, [info, ui + 0x179C])
            o.put(COMMAND_CURSOR, slot(drawer, 0x20, [buf, info, 0]))
            kept = [(a, o.u32(a)) for a in [w + 0x18, holder + 0x10, holder, w + 0x1C] + [k + 0x18 for k in kids]]
            o.put(w + 0x18, words[0])
            for k in kids:
                o.put(k + 0x18, words[1])
            o.put(holder + 0x10, words[2])
            if len(words) > 3:
                o.put(holder if words[3] == 1 else w + 0x1C, 0)
            slot(w, 0x10, [drawer, info])
            for a, v in kept:
                o.put(a, v)
            return o.call(0x00403F18, [drawer, o.u32(COMMAND_CURSOR), info, 0]) - buf
        cursor = o.u32(COMMAND_CURSOR)
        try:
            got, made = self._in_heap(draw)
        finally:
            o.put(COMMAND_CURSOR, cursor)
        o.bl = block_compare.blocks_line(o.o, self.watch, made)
        return '%x' % got + self._drawing_state(ui, lay, made), [], False

    def _drawing_state(self, ui, lay, made):
        """render_ops.cpp's drawingState, read from the original's memory; and every byte the draw wrote in the task's heap
        is in what it covers or in the blocks `made`."""
        o, out, covered = self.orig, '', [(a, a + n) for a, n in made]

        def words(at, n):
            return ''.join(',%x' % o.u32(at + 4 * i) for i in range(n))
        for p in self._panes(lay):
            flags, alpha = o.o.read(p + 0x44, 1)[0], o.o.read(p + 0x46, 1)[0]
            out += ';p%x,%x' % (flags, alpha) + words(p + 0x48, 12)
            covered.append((p + 0x44, p + 0x78))
            for m in self._materials(p):
                done = o.o.read(m + 0x9E, 1)[0]
                out += ';m%x,%x' % (done, o.u32(m + 0x68) >> 16)
                covered += [(m + 0x9E, m + 0x9F), (m + 0x6A, m + 0x6C)]
                if done & 4:
                    count, gens = o.o.read(m + 0x64, 1)[0], o.u32(m + 0x78) >> 4 & 3
                    out += ',%x' % count + ''.join(',%x' % b for b in o.o.read(m + 0x65, 2))
                    out += ''.join(',%x' % b for b in o.o.read(m + 0x67, gens))
                    out += words(m + 4, 4 * count)
                    covered.append((m + 4, m + 0x6C))
            if o.u32(p) == PART_VTABLE and any(o.o.read(p + 0xC0, 2)):   # drawn with others (heart_row.h, PartsBatch)
                num, room, at = o.u32(p + 0xB4), o.u32(p + 0xB8), o.u32(p + 0xBC)
                out += ';b%x:' % num + ''.join('%x' % b for b in o.o.read(at, num))
                covered += [(p + 0xB4, p + 0xB8), (at, at + room)]
                batch = o.u32(p + 0xB0)
                if batch and o.o.read(p + 0xC1, 1)[0]:
                    drawn = o.u32(batch + 0x10)
                    out += ',%x' % drawn + words(o.u32(batch + 0x18), 3 * drawn)
                    covered += [(batch + 0x10, batch + 0x14), (o.u32(batch + 0x18), o.u32(batch + 0x18) + 12 * drawn)]
            if o.u32(p) in (GAME_TEXT_BOX_VTABLE, TEXT_BOX_VTABLE):   # its flags, and its text as it was last laid out
                out += ';t%x' % o.o.read(p + 0xF4, 1)[0]
                t = o.u32(p + 0xFC)
                covered.append((p, p + (0x14C if o.u32(p) == GAME_TEXT_BOX_VTABLE else 0x104)))
                covered += [(a, a + n) for a, n in self._sizes([o.u32(p + 0xA4), t, o.u32(p + 0x100)])]
                if t:
                    out += ',%x,%x,%x' % (struct.unpack('<H', o.o.read(t + 4, 2))[0], *o.o.read(t + 6, 2))
                    if o.o.read(t + 6, 1)[0]:
                        out += words(t + 0xC, 1) + words(t + 0x1C, 2) + words(o.u32(t + 0x10), o.u32(t + 0xC))
        out += self.drawer_state(ui)
        info, d = ui + 0x6B4, ui + 0x20
        covered += [(info + 4, info + 0x44), (info + 0x74, info + 0xA4), (info + 0xB0, info + 0xB4), (info + 0xBA, info + 0xBB),
                    (info + 0xC0, info + 0xC4), (d + 0x30, d + 0x694)]
        stray = [i for i in self.watch.written if not any(a <= i < b for a, b in covered)]
        used = block_compare.used_blocks(o.u32, self.heap) if stray else []
        for i in stray:
            if any(a <= i < a + n for a, n in used):
                raise AssertionError('rldraw: the original wrote %08x, which the state does not cover' % i)
        return out

    def drawer_state(self, ui):
        """render_ops.cpp's drawerState."""
        o = self.orig

        def words(at, n):
            return ''.join(',%x' % o.u32(at + 4 * i) for i in range(n))
        info, d = ui + 0x6B4, ui + 0x20
        out = ';i%x,%x' % (o.u32(info + 0xB0) != 0, o.u32(info + 0xC0) != 0) + words(info + 4, 16)
        out += words(info + 0x74, 12) + ',%x' % o.o.read(info + 0xBA, 1)[0]
        out += ';d' + ''.join('%x.' % o.o.read(d + a, 1)[0] for a in (
            0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x5F8, 0x5F9, 0x5FA, 0x5FB, 0x628, 0x629, 0x62A, 0x62B))
        out += words(d + 0x38, 20) + words(d + 0x60C, 1) + words(d + 0x61C, 3) + words(d + 0x62C, 2) + words(d + 0x634, 24)
        return out + words(d + 0x5FC, 4) + words(d + 0x88, 4 * (23 + 32 + 32))

    def run_inits(self):
        """The static initializers a layout's set-up reads (SET_UP_INITS), run the first time, as the 3DS runs them before main."""
        if not self.set_up_inits:
            for a in SET_UP_INITS:
                self.orig.call(a, [])
            self.set_up_inits = True

    def _in_heap(self, call):
        """`call` with the task's heap current; the blocks it made, the written bytes marked (the watch cleared)."""
        o = self.orig
        mgr = o.u32(self.hm)
        before = self._used()
        self.watch.clear()
        prev = o.call(0x0010983C, [mgr, self.heap])
        self.watch.start()
        try:
            got = call()
        finally:
            self.watch.stop()
            o.call(0x0010983C, [mgr, prev])
        return got, sorted(self._used() - before)

    def _statics(self):
        """The static initializers the pause menu reads, as the 3DS runs them before main (once): its rectangle and texts,
        the default view, and the pointer not on the panel (0x00714EC8, 0x00714ED0)."""
        o = self.orig
        if not o.u32(0x0074FAD0):
            at, n = PAUSE_INIT_WORDS
            if any(o.u32(a) for a in range(at, at + n, 4)):
                raise RuntimeError('0x005E6138 would overwrite words the run has set (0x0070BD48 to 0x0070BD67)')
            o.call(PAUSE_INIT, [])
        if not o.u32(VIEW):
            o.call(VIEW_INIT, [])
        if not o.u32(INVALID_POINTER):   # the pointer not on the panel, which a controller wrapper copies
            o.call(INVALID_POINTER_INIT, [])

    @contextlib.contextmanager
    def _refusing(self, which):
        """The font allocator's allocations (0x00404138) made meanwhile refused where `which` has their bit, in order."""
        from unicorn import UC_HOOK_CODE
        o, left = self.orig, [which]

        def asked(uc, pc, size, user):
            no, left[0] = left[0] & 1, left[0] >> 1
            if no:
                o.ret(0)
                uc.reg_write(o.A.UC_ARM_REG_PC, uc.reg_read(o.A.UC_ARM_REG_LR))
        h = o.uc.hook_add(UC_HOOK_CODE, asked, None, 0x00404138, 0x00404138) if which else None
        try:
            yield
        finally:
            if h:
                o.uc.hook_del(h)

    def _font_sheet(self, i):
        """Font i of the font holder, and the address of its first texture sheet's data in its file (its sheet's offset
        was made an address when the font was set up)."""
        o = self.orig
        font = o.u32(o.u32(FONTS) + 0x10 + 4 * i)
        file = o.u32(font + 8)
        block = file + struct.unpack('<H', o.o.read(file + 6, 2))[0]
        for _ in range(struct.unpack('<H', o.o.read(file + 0x10, 2))[0]):
            if o.u32(block) == 0x504C4754:   # "TGLP"
                return font, o.u32(block + 0x1C)
            block += o.u32(block + 4)
        raise RuntimeError('font %d has no texture sheet' % i)

    def _write_text(self, words):
        """'rwrite <font> <text> [...]', made up: a text writer of the test's own (0x006806AC) printing the text (its
        UTF-16 bytes with a last 0) into a display string buffer (0x0041E6F0), and the UI singleton's second drawer building
        its commands (0x0041F270); every block is compared. The words after:
          w<at>.<value>  a field of the writer (its offset)      G   the last layout's first game box's tag processor
          n<characters>, k<bytes>  the buffer's and its commands' room      l<length>  the length printed
          M   first: a line's height with no font (0x0069141C), the text's rectangle (0x0067FFC8), its first line's
              (0x0067FB90); the pen is put back after
          h<i>.<color>.<color>.<sheet>.<font>  a character laid out, changed before the commands are built
          t<font>.<height>.<width>.<format>.<parameter>[.<physical>]  a font's texture object changed
          c<font>.<4 or 5>.<value>  a font's byte +0x04 or +0x05
          Y<answer>  a tag processor of the test's own, whose two slots do nothing and give that answer
          d<flags>, S, m<byte>  the build's flags, a shadow given, the buffer's +0x07
          v<address>  the drawer's vertex address      F<vertices>  after: one more batch flushed (0x0041F43C)
          V<vertices>  the drawer's count of vertices when the build starts (left by nothing, but the build takes it)
          D<words>  after: the build again (0x0041E948), its commands from that many words into the list
          Xfont (only while measured), Xwriter, Xbuffer, Xcommands, Xblock  that one null"""
        o = self.orig
        new = lambda size: o.call(0x0010BA78, [size])
        s0 = lambda: '%x' % o.uc.reg_read(o.A.UC_ARM_REG_S0)
        fonts = [o.u32(o.u32(FONTS) + 0x10 + 4 * i) for i in range(2)]
        font, text = fonts[int(words[0], 16)], bytes.fromhex(words[1])
        opts = {}
        for w in words[2:]:
            opts.setdefault(w[0], []).append(w[1:] if w[0] == 'X' else [int(x, 16) for x in w[1:].split('.') if x])
        one = lambda k, d: opts[k][0][0] if k in opts else d
        length = one('l', len(text) // 2 - 1)
        room, size = one('n', len(text) // 2 - 1), one('k', 0x3000)
        without = opts.get('X', [''])[0]
        drawer = o.u32(GAME_UI) + 0x77C
        mark = lambda a, n: self.watch.written.update(range(a, a + n))

        def put(a, data):
            o.o.write(a, data)
            mark(a, len(data))
        if 'v' in opts:   # not compared: nothing the port has writes it
            o.put(drawer + 0x28, one('v', 0))
        for i, at, v in opts.get('c', []):
            o.o.write(fonts[i] + at, bytes([v]))
        for i, height, width, fmt, param, *physical in opts.get('t', []):
            o.o.write(fonts[i] + 0x18, struct.pack('<HH', height, width))
            o.o.write(fonts[i] + 0x1E, bytes([fmt]))
            o.put(fonts[i] + 0x24, param)
            if physical:
                o.put(fonts[i] + 0x14, physical[0])
        if not o.u32(DEFAULT_TAGS):
            o.call(DEFAULT_TAGS_INIT, [])

        def write():
            out = []
            t = new(len(text))
            o.o.write(t, text)
            commands = new(size)
            block = new(o.call(0x0041E728, [room]))
            if without == 'block':
                return '%x' % o.call(0x0041E6F0, [0, commands, size, room])
            buf = o.call(0x0041E6F0, [block, 0 if without == 'commands' else commands, size, room])
            put(buf + 7, bytes([one('m', 0)]))
            w = new(0x48)
            o.call(0x006806AC, [w])
            put(w + 0x24, struct.pack('<II', font, buf))
            if 'Y' in opts:   # its vtable at +4 (slots +0x0C to +0x18), its code at +0x20
                p = new(0x28)
                o.o.write(p, struct.pack('<9I', p + 4, 0, 0, 0, p + 0x20, p + 0x20, p + 0x20, p + 0x20,
                                         0xE3A00000 | one('Y', 0)) + struct.pack('<I', 0xE12FFF1E))
                put(w + 0x44, struct.pack('<I', p))
            if 'G' in opts:
                put(w + 0x44, struct.pack('<I', self.box + 0x114))

            def fields():
                for at, v in opts.get('w', []):
                    put(w + at, bytes([v]) if at == 0x2D else struct.pack('<I', v))
            fields()
            if 'M' in opts:
                o.put(w + 0x24, 0)
                o.call(0x0069141C, [w])
                out.append(s0())
                o.put(w + 0x24, 0 if without == 'font' else font)
                rects = new(0x24)
                o.call(0x0067FFC8, [w, rects, t, length])
                out += ['%x' % o.u32(w + 0x10), '%x' % o.u32(w + 0x14)]
                put(rects + 0x20, struct.pack('<I', t))
                out.append('%x' % o.call(0x0067FB90, [w, rects + 0x10, rects + 0x20, length]))
                put(w + 0x10, bytes(8))
                fields()
            o.call(0x0041E61C, [w])
            o.call(0x006800B0, [w, t, length])
            out.append(s0())
            o.call(0x0041E744, [w])
            for i, c0, c1, sheet, f in opts.get('h', []):
                put(buf + 0x44 + 0x20 * i + 8, struct.pack('<II', c0, c1))
                put(buf + 0x44 + 0x20 * i + 0x18, struct.pack('<I', fonts[f] + 0x10))
                put(buf + 0x44 + 0x20 * i + 0x1E, struct.pack('<H', sheet))
            shadow = 0
            if 'S' in opts:   # in the test's scratch, outside what is compared
                shadow = SCRATCH
                o.o.write(shadow, struct.pack('<IIfffff', 0x10203040, 0x50607080, 1.0, 2.0, 0.5, 1.5, 3.75))
            if without == 'buffer':
                put(w + 0x28, bytes(4))
            if 'V' in opts:
                put(drawer + 0x30, bytes([one('V', 0)]))
            o.call(0x0041F270, [drawer, 0 if without == 'writer' else w, shadow, one('d', 2)], budget=PREPARE_BUDGET)
            if 'D' in opts:
                out.append('%x' % ((o.call(0x0041E948, [drawer, commands + 4 * one('D', 0), 0, buf],
                                           budget=PREPARE_BUDGET) - commands) // 4))
            if 'F' in opts:
                put(drawer + 0x30, bytes([one('F', 0)]))
                out.append('%x' % ((o.call(0x0041F43C, [drawer, commands]) - commands) // 4))
            return ','.join(out)
        answer, made = self._in_heap(write)
        built = [(drawer, 0x694)] if any(a in self.watch.written for a in range(drawer, drawer + 0x694)) else []
        o.bl = block_compare.blocks_line(o.o, self.watch, made + built)
        return answer

    def _scratch(self):
        written = sorted(a for a in self.watch.written if SCRATCH <= a < SCRATCH + SCRATCH_SIZE)
        return [(SCRATCH, written[-1] + 1 - SCRATCH)] if written else []

    def op(self, kind, rest):
        o = self.orig
        if not self.hooks:
            self._install()
        words = rest.split()
        if kind == 'rtask':
            tm = self._tm()
            n = int(words[0], 16)
            heap = o.call(0x0010B954, [n, self.name, o.u32(tm + 0x74), 1, 0])
            answer = '%x' % (o.u32(heap + 0x1C) if heap else 0)
            if heap:
                given = heap if len(words) < 2 or int(words[1], 16) else 0
                o.o.write(startup_scene.MAKE, struct.pack('<6I', given, 0, 0, 0, 0, 0))
                o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, tm, PARAM))
                self.heap = heap
                got, made = self._in_heap(lambda: o.call(FACTORY, [startup_scene.CTX]))
                self.task = got
                answer += ',%x' % got
                o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return answer, [o.u32(tm + 0x74)], False
        if kind == 'rfill':
            room = o.call(0x0058035C, [self.heap, 4])
            k = int(words[0], 16)
            if room > k:
                o.call(NEW_IN, [room - k, self.heap, 4])
            return '%x' % o.call(0x0058035C, [self.heap, 4]), [], False
        if kind == 'rgx':
            o.put(o.u32(GX_ALLOCATOR) + 0x28, self.heap if int(words[0], 16) else 0)
            return '-', [], False
        if kind == 'rinst':
            o.call(MAKE_INSTANCE, [self.task])
            return '-', [], False
        if kind == 'rpwire':
            stop, answer, blocks = self._wire()
            if stop is None:
                o.bl = blocks
                return '- ' + answer, [o.u32(self._tm() + 0x74)], False
            o.stop_line = (stop + ' ' + answer, blocks)   # startup_run.run: the stop's own line
            raise self.fault(stop)
        if kind == 'rprep':
            if self.task:
                # The effect file's set-up (0x002E32DC) runs far past the default budget: JackAll.ptcl's 782 sets
                o.call(PREPARE, [self.task], budget=PREPARE_BUDGET)
            return '-', [], False
        if kind == 'rdef':
            self._in_heap(lambda: o.call(LOAD_DEFAULTS, [o.u32(RENDER_MGR)], budget=PREPARE_BUDGET))
            return '-', [], False
        if kind == 'rmk':
            had = o.u32(RENDER_MGR)
            got, made = self._in_heap(lambda: o.call(MAKE_MGR, [0]))
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                        self._whole([(RENDER_MGR, 8)] + ([] if had else self._factories()))) if x)
            return '%x' % got, [], False
        if kind == 'rvp':
            layer, flag = (int(w, 16) for w in words)

            def make():
                block = o.call(NEW, [0x4C])
                if not block:
                    return 0
                fw = o.u32(FRAMEWORK)
                target = o.call(SLOT_TARGET, [fw, layer])
                return o.call(VIEWPORT, [block, target, flag])

            got, made = self._in_heap(make)
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made + self._scratch()),
                                        self._whole(self._cursors())) if x)
            return '%x' % got, [], False
        if kind == 'rslot':
            fw = o.u32(FRAMEWORK)
            t = o.call(SLOT_TARGET, [fw, int(words[0], 16)])
            return '0' if not t else {o.u32(fw + 0x11C): 't', o.u32(fw + 0x120): 'b'}.get(t, '?'), [], False
        if kind == 'rmt':
            mt = o.u32(o.u32(FRAMEWORK) + 0x20)
            o.o.write(mt + 0x390 + int(words[0], 16), bytes([int(words[1], 16) & 0xFF]))
            return '-', [], False
        if kind == 'rpos':
            o.o.write(POSTURE, bytes([int(words[0], 16) & 0xFF]))
            return '-', [], False
        if kind == 'rtgt':
            t = o.u32(o.u32(FRAMEWORK) + 0x11C)
            o.o.write(t + 4, struct.pack('<6I', *(int(w, 16) for w in words)))
            return '-', [], False
        if kind == 'rvram':
            s, a, p = (int(w, 16) for w in words)
            got, made = self._in_heap(lambda: o.call(VRAM, [o.u32(GX_ALLOCATOR), s, a, p]))
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                        self._whole(self._cursors())) if x)
            return '%x' % got, [], False
        if kind == 'rcur':
            for (at, _), w in zip(self._cursors(), words):
                o.put(at, int(w, 16))
            return '-', [], False
        if kind == 'rhold':
            got, made = self._in_heap(lambda: o.call(MAKE_HOLDER, [0]))
            self.holder = made
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                        self._whole([(HOLDER, 8)])) if x)
            return '%x' % got, [], False
        if kind == 'rcam':
            got, made = self._in_heap(lambda: o.call(MAKE_CAMERAS, [0]))
            o.bl = self._line(*self._cam_pieces(got, made))
            return '%x' % got, [], False
        if kind == 'rnames':   # 0x005D0FF8 run as the start-up runs it, then each actor's names read back
            o.call(ACTOR_NAMES_INIT, [], budget=PREPARE_BUDGET)
            parts = []
            for i in range(0x280):
                n = o.u8(ACTOR_COUNTS + i)
                g = o.u8(ACTOR_GROUPS + i)
                g = g - 0x100 if g & 0x80 else g
                at = o.u32(ACTOR_MODELS + 4 * i)
                models = ','.join(o.cstr(o.u32(at + 8 * k + 4)) for k in range(n))
                parts.append('%d:%s:%d:%d:%s;' % (i, o.cstr(o.u32(ACTOR_NAMES + 8 * i + 4)), g, n, models))
            return ''.join(parts), [], False
        if kind in ('rgrp', 'rload') and not o.u32(PROFILES):
            table, profiles = _profiles(o.code)
            o.o.write(PROFILES, table)
            for at, data in profiles:
                o.o.write(at, data)
            o.call(ACTOR_NAMES_INIT, [], budget=PREPARE_BUDGET)
        if kind == 'rshw':
            if not o.u32(SHAPE_NAMES):   # their static initializer, as the 3DS runs it before main
                if any(o.u32(a) for a in range(SHAPES_INIT_WORDS, SHAPES_INIT_WORDS + 0x10, 4)):
                    raise RuntimeError('0x005CDBA8 would overwrite words the run has set (0x0070BCE0 to 0x0070BCEF)')
                o.call(SHAPES_INIT, [])
            had = o.u32(SHADOWS)
            got, made = self._in_heap(lambda: o.call(MAKE_SHADOWS, [0], budget=PREPARE_BUDGET))
            pieces, whole, planes = self._shw_pieces(had)
            o.bl = self._line(pieces, whole)
            return '%x' % got + planes, [], False
        if kind == 'rbuf':
            had = o.u32(SCREEN_BUFFER)
            got, made = self._in_heap(lambda: o.call(MAKE_SCREEN_BUFFER, [0]))
            o.bl = self._line(*self._buf_pieces(had))
            return '%x' % got, [], False
        if kind in ('rpset', 'rtset'):
            blob = bytes.fromhex(words[0])
            project = kind == 'rpset'
            obj = o.call(NEW_IN, [0x24 if project else 0x10, self.heap, 4])
            at = o.call(NEW_IN, [len(blob), self.heap, 4])
            if at:
                o.o.write(at, blob)
            if obj:   # as 0x004ADEDC and 0x004AF390 make them
                o.o.write(obj, struct.pack('<I', PROJECT_VTABLE) + bytes(0x20) if project
                          else struct.pack('<4I', 0, TEXT_VTABLE, 0, 0))
            self.made_up = (obj, at)
            return '%x,%x' % (obj, at), [], False
        if kind in ('rproj', 'rtxt'):
            obj, at = self.made_up
            heap = self.heap if int(words[0], 16) else 0
            if kind == 'rproj':
                got, _ = self._in_heap(lambda: o.call(READ_PROJECT, [obj, at, heap]))
                pieces, size = self._project_pieces(obj), 0x24
            else:
                o.put(obj, at)   # as 0x004AF2A0 sets it
                got, _ = self._in_heap(lambda: o.call(READ_TEXT, [obj + 4, at, heap]))
                pieces, size = self._lms_pieces(o.u32(obj + 8), 0x20), 0x10
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, pieces),
                                        self._whole([(obj, size)])) if x)
            return '%x' % got, [], False
        if kind == 'rflow':
            blob, s = bytes.fromhex(words[0]), o.u32(MESSAGES)
            o.o.write(o.u32(o.u32(s + 0x14) + 0x14), blob)
            o.o.write(s + 0x1C, bytes(0x1C))
            self._in_heap(lambda: o.call(READ_FLOW, [s], budget=PREPARE_BUDGET))
            files, out = o.u32(s + 0x20), []
            for i in range(o.u32(s + 0x1C)):
                e = o.u32(files + 8 * i)
                out.append('%s,%x,%d' % (o.cstr(o.u32(e + 4)) if e else '-', o.u32(e + 8) if e else 0,
                                         o.u8(files + 8 * i + 4)))
            return ';'.join(['%d%s' % (len(out), '' if files else '-')] + out + [self._tree_text(s + 0x24, NODE_VTABLES[0])]), [], False
        if kind == 'rcol':
            o.o.write(PARAMS, b'\xaa' * 4)
            got = o.call(GET_COLOR, [o.u32(self.made_up[0] + 4), int(words[0], 16), PARAMS])
            return '%x,%s' % (got, o.o.read(PARAMS, 4).hex()), [], False
        if kind == 'rtree':
            n, k = int(words[0], 16), int(words[1], 16)
            m = o.call(NEW_IN, [0x14, self.heap, 4])
            nodes = o.call(NEW_IN, [0x54 * n, self.heap, 4]) if n else 0
            for i in range(n if nodes else 0):   # each free node naming the next
                o.o.write(nodes + 0x54 * i, struct.pack('<I', nodes + 0x54 * (i + 1) if i + 1 < n else 0))
            o.o.write(m, struct.pack('<5I', 0, nodes, nodes, 0, n if nodes else 0))
            self.tree = (m, NODE_VTABLES[k])
            return '-', [], False
        if kind == 'rput':
            return self._put(words[0], int(words[1], 16)), [], False
        if kind == 'rmsg':
            had = o.u32(MESSAGES)
            got, made = self._in_heap(lambda: o.call(MAKE_MESSAGES, [0], budget=PREPARE_BUDGET))
            s = o.u32(MESSAGES)
            o.bl = self._line(self._message_pieces(s) if s and not had else [], [(MESSAGES, 8)])
            return '%x' % got, [], False
        if kind == 'rload':
            i, a, h = (int(w, 16) for w in words)
            p = o.u32(PROFILES + 4 * i)
            self._in_heap(lambda: o.call(LOAD_MODELS, [p, a, self.heap if h else 0], budget=PREPARE_BUDGET))
            return ','.join('%x' % o.u32(p + 0x1C8 + 4 * k) for k in range(o.u8(ACTOR_COUNTS + i))), [], False
        if kind == 'rgrp':
            g = int(words[0], 16)
            g = g - 0x100000000 if g & 0x80000000 else g
            self._in_heap(lambda: o.call(LOAD_GROUP, [g & 0xFFFFFFFF], budget=PREPARE_BUDGET))
            return self._group_answer(g), [], False
        if kind == 'rlyo':
            got, _ = self._in_heap(lambda: o.call(MAKE_LAYOUT, [0]))
            return '%x' % got, [], False
        if kind == 'rlyt':
            from unicorn import UC_HOOK_CODE
            obj, mgr = o.u32(LAYOUT), o.u32(RESOURCE_MGR)
            last = o.u32(mgr + 0x10)
            cut, before = [], []
            if int(words[0], 16):
                def skip(uc, pc, size, user):
                    uc.reg_write(o.A.UC_ARM_REG_PC, LAYOUT_LOAD_CALL + 4)
                cut.append(o.uc.hook_add(UC_HOOK_CODE, skip, None, LAYOUT_LOAD_CALL, LAYOUT_LOAD_CALL))
            else:   # the blocks in use when Lyt_Common's load starts: the load's are the ones made after
                def mark(uc, pc, size, user):
                    before.append(self._used())
                cut.append(o.uc.hook_add(UC_HOOK_CODE, mark, None, LAYOUT_LOAD_CALL, LAYOUT_LOAD_CALL))
            try:
                _, made = self._in_heap(lambda: o.call(SET_UP_LAYOUT, [obj], budget=PREPARE_BUDGET))
            finally:
                for h in cut:
                    o.uc.hook_del(h)
            block = o.u32(obj + 0xF0)
            # the drawer's block and, with the load not cut, every block Lyt_Common's load made
            pieces = [(obj, 0x170), (mgr + 0x10, 0xC)] + [p for p in made if p[0] == block or
                                                            (before and p not in before[0])]
            if last != obj + 0x130:   # its own node (a second set-up) is the singleton's
                pieces.append((last, 8) if last != mgr + 0x10 else (mgr + 0x10, 0xC))
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, pieces),
                                        self._whole([(FONT_ALLOCATORS, 8)])) if x)
            return '-', [], False
        if kind == 'rarc':
            obj = o.u32(LAYOUT)
            heap = self.heap if int(words[1], 16) else 0
            _, made = self._in_heap(lambda: o.call(LOAD_ARCHIVE, [obj, int(words[0], 16), heap],
                                                   budget=PREPARE_BUDGET))
            o.bl = block_compare.blocks_line(o.o, self.watch, [(obj, 0x170)] + made)
            return '-', [], False
        if kind == 'rshb':   # the bytes as given, in a block of the task's heap (0x0010BA78), then 0x003FDFF4 again
            obj = o.u32(LAYOUT)
            data = bytes.fromhex(words[0])
            got, _ = self._in_heap(lambda: o.call(0x0010BA78, [len(data)]))
            o.o.write(got, data)
            o.o.write(obj + 0xF0 + 0x28, b'\0')
            o.o.write(obj + 0xF0 + 0x2C, b'\0')
            _, made = self._in_heap(lambda: o.call(SET_UP_DRAWER, [obj + 0xF0, got, len(data)],
                                                   budget=PREPARE_BUDGET))
            block = o.u32(obj + 0xF0)
            o.bl = block_compare.blocks_line(o.o, self.watch, [(obj, 0x170)] + [p for p in made if p[0] == block])
            return '%x' % got, [], False
        if kind == 'rfree':   # a block of 0x10 made in the task's heap and given back through 0x0040411C
            blk, _ = self._in_heap(lambda: o.call(0x0010BA78, [0x10]))
            o.call(0x0040411C, [blk])
            return '-', [], False
        if kind == 'rkern':   # made up: font i of the font holder given a kerning table (its bytes), written over the
            # start of its first texture sheet's data in its file (no layout reads that); the font's +0x28 its address
            font, sheet = self._font_sheet(int(words[0], 16))
            o.o.write(sheet, bytes.fromhex(words[1]))
            o.put(font + 0x28, sheet)
            return '-', [], False
        if kind == 'rtabl':   # made up: font i's tables: bytes written over its first texture sheet's data; then
            # r<at>.<to>, the word at `at` of them made the address of `to`; w<at> and m<at>, its information's first width
            # table and character map there (w and m alone: none); i<at>.<value>, a byte of its information
            font, sheet = self._font_sheet(int(words[0], 16))
            info = o.u32(font + 0xC)
            o.o.write(sheet, bytes.fromhex(words[1]))
            for w in words[2:]:
                v = [int(x, 16) for x in w[1:].split('.') if x]
                if w[0] == 'r':
                    o.put(sheet + v[0], sheet + v[1])
                elif w[0] in 'wm':
                    o.put(info + (0x10 if w[0] == 'w' else 0x14), sheet + v[0] if v else 0)
                elif w[0] == 'i':
                    o.o.write(info + v[0], bytes([v[1]]))
            return '-', [], False
        if kind == 'rfarc':   # made up: a layout archive's resource made and created from the bytes given, copied into the
            # task's heap (as 'rcre'), then fonts got by name from its accessor (0x003FF20C), g<name>; f<room>, the heap
            # filled to that room first; e, the accessor's list of fonts emptied; h, the last one's texture handle made 1; N, the newest
            # name in the list made 0x80 'n's, with no 0; x, the last one got destroyed (0x0042125C). The fonts' addresses, 0 for none
            data = bytes.fromhex(words[0])

            def resource():
                got = o.call(0x0010BA78, [len(data)])
                o.o.write(got, data)
                r = o.call(NEW_ARCHIVE, [o.u32(LAYOUT) + 0x120, self.heap, 0x80])
                o.call(CREATE_ARCHIVE, [r, got, len(data), self.heap], budget=PREPARE_BUDGET)
                return r, [o.call(0x0010BA78, [0x100]) for _ in words[1:]]
            (res, names), _ = self._in_heap(resource)

            def get():
                out = []
                for w, name in zip(words[1:], names):
                    if w[0] == 'f':
                        o.call(NEW_IN, [o.call(0x0058035C, [self.heap, 4]) - int(w[1:], 16), self.heap, 4])
                    elif w[0] == 'g':
                        o.o.write(name, bytes.fromhex(w[1:]) + b'\0')
                        out.append(o.call(0x003FF20C, [res + 0xB4, name]))
                    elif w[0] == 'h':
                        o.put(out[-1] + 0x10, 1)
                    elif w[0] == 'N':
                        e = o.u32(res + 0xE0)
                        o.o.write(e + 8, b'n' * 0x80)
                        self.watch.written.update(range(e + 8, e + 0x88))
                    elif w[0] == 'e':
                        o.put(res + 0xDC, res + 0xDC)
                        o.put(res + 0xE0, res + 0xDC)
                    else:
                        o.call(0x0042125C, [out[-1]])
                return out
            got, made = self._in_heap(get)
            # the accessor's list, which the new links go into
            o.bl = block_compare.blocks_line(o.o, self.watch, made + [(res + 0xB4 + 0x24, 0xC)])
            return ','.join('%x' % g for g in got), [], False
        if kind == 'rwrite':
            return self._write_text(words), [], False
        if kind == 'rdefer':   # the byte at 0x0070B878 (the game's text boxes not laid out as they are built) set
            o.o.write(0x0070B878, bytes([int(words[0], 16)]))
            return '-', [], False
        if kind == 'rcolor':   # the message project's color (0x00582388) asked for by index; a second word: the message
            # manager without its project (its +0x18) for the call
            mgr, out = o.u32(MESSAGES), arm_original.HEAP + 0x7F0
            project = o.u32(mgr + 0x18) if len(words) > 1 else 0
            if len(words) > 1:
                o.put(mgr + 0x18, 0)
            o.call(0x00582388, [out, mgr, int(words[0], 16)])
            if len(words) > 1:
                o.put(mgr + 0x18, project)
            return '%x' % o.u32(out), [], False
        if kind == 'rfmsg':   # a message looked for (0x00582328, then 0x005826A4) by its file's name and its label ('-': an
            # empty name); words after them: n, no place for the answer; p<at>.<word> and q<at>.<word>, for the calls, a
            # word of the message file's object and of its LibMessageStudio message. The answer: the file, whether found, and
            # the four words written ('u': left as it was), the text as its bytes and the two after them
            names = [b'' if w == '-' else bytes.fromhex(w) for w in words[:2]]
            mgr = o.u32(MESSAGES)

            def find_message():
                at = o.call(0x0010BA78, [0x20])
                strings = []
                for i, name in enumerate(names):
                    s = o.call(0x0010BA78, [len(name) + 1])
                    o.o.write(s, name + b'\0')
                    o.o.write(at + 0x10 + 8 * i, struct.pack('<2I', SAFE_STRING, s))
                    strings.append(at + 0x10 + 8 * i)
                o.o.write(at, struct.pack('<4I', *[UNWRITTEN] * 4))
                file = o.call(0x00582328, [mgr, strings[0]])
                kept = []
                for w in words[2:]:
                    if w[0] in 'pq':
                        off, v = (int(x, 16) for x in w[1:].split('.'))
                        a = (file if w[0] == 'p' else o.u32(file + 8)) + off
                        kept.append((a, o.u32(a)))
                        o.put(a, v)
                got = o.call(0x005826A4, [mgr, 0 if 'n' in words[2:] else at, *strings])
                for a, v in reversed(kept):
                    o.put(a, v)
                return file, got, [o.u32(at + 4 * i) for i in range(4)]
            (file, got, out), _ = self._in_heap(find_message)
            show = ['u' if v == UNWRITTEN else '%x' % v for v in out]
            if out[0] not in (UNWRITTEN, 0):
                n = out[2] if out[2] < 0x80000000 else 0
                show[0] = o.o.read(out[0], n + 2).hex()
            return ','.join(['%x' % file, '%x' % got] + show), [], False
        if kind == 'rlabel':   # a file's label's number (0x0011EB7C); '-': an empty label
            name, label = (b'' if w == '-' else bytes.fromhex(w) for w in words)

            def label_at():
                at = o.call(0x0010BA78, [18 + len(name) + len(label)])
                o.o.write(at, struct.pack('<4I', SAFE_STRING, at + 16, SAFE_STRING, at + 17 + len(name)) + name + b'\0' +
                          label + b'\0')
                return o.call(0x0011EB7C, [o.call(0x00582328, [o.u32(MESSAGES), at]), at + 8])
            return '%x' % self._in_heap(label_at)[0], [], False
        if kind == 'rntext':   # a file's text by its number (a word), as the game's other callers of the two getters ask:
            # its length (0x00582888), and its bytes and the two after them (0x00582858; '-': none); with a third word, the
            # length alone from the function under it (0x0057E9F4)
            name = bytes.fromhex(words[0]) + b'\0'

            def text_at():
                at = o.call(0x0010BA78, [8 + len(name)])
                o.o.write(at, struct.pack('<2I', SAFE_STRING, at + 8) + name)
                file = o.call(0x00582328, [o.u32(MESSAGES), at])
                n = int(words[1], 16)
                if len(words) > 2:
                    return o.call(0x0057E9F4, [file + 4, n]), None
                return o.call(0x00582888, [file, n]), o.call(0x00582858, [file, n])
            (n, at), _ = self._in_heap(text_at)
            if at is None:
                return '%x' % n, [], False
            return '%x,%s' % (n, o.o.read(at, n + 2).hex() if at else '-'), [], False
        if kind == 'rfit':   # the font of the first of the last 'rlay's game boxes narrowed to fit a text (0x0012F08C), with
            # its +0x148 set to a byte and its +0xF4 bit 2 cleared first: its font size and its +0xF4 after
            text_ = bytes.fromhex(words[1])
            at = self._in_heap(lambda: o.call(0x0010BA78, [0x10 + len(text_)]))[0]
            o.o.write(at, struct.pack('<4I', at + 0x10, 0, len(text_) - 2, 0) + text_)
            o.o.write(self.box + 0x148, bytes([int(words[0], 16)]))
            o.o.write(self.box + 0xF4, bytes([o.u8(self.box + 0xF4) & ~4]))
            o.call(0x0012F08C, [self.box, at])
            return '%x,%x,%x' % (o.u32(self.box + 0xB8), o.u32(self.box + 0xBC), o.u8(self.box + 0xF4)), [], False
        if kind == 'ruinfo':   # the user data of the first of the last 'rlay's game boxes set (0x003FF924) to a text: what
            # it is after, up to its 0
            text_ = bytes.fromhex(words[0]) + b'\0' if words[0] != '-' else b'\0'

            def set_info():
                at = o.call(0x0010BA78, [len(text_) + 1])
                o.o.write(at, text_ + b'\0')
                o.call(0x003FF924, [self.box, at])
            self._in_heap(set_info)
            return o.o.read(self.box + 0x99, 9).split(b'\0')[0].hex() or '-', [], False
        if kind == 'rring':   # the layout singleton's ring of archives (its +0x54): its head, then the archives in it
            head, *slots = [int(w, 16) for w in words]
            ring = o.u32(LAYOUT) + 0x54
            o.o.write(ring + 0xC, struct.pack('<2I', head, len(slots)))
            for i, slot in enumerate(slots):
                o.put(o.u32(ring + 4) + 4 * ((head + i) % o.u32(ring + 8)), slot)
            return '-', [], False
        if kind == 'rreuse':   # made up, for the watch (block_compare.BlockWatch): in the task's heap, 0x40 bytes made
            # and cleared by the game's code (0x00110490), given back (0x0040411C), 0x10 made there and given back (the
            # heap's header for the rest written inside the first block), and 0x40 made there again; the last block and
            # how far it is from the first are the answer
            def seq():
                a = o.call(0x0010BA78, [0x40])
                o.call(0x00110490, [a, 0x40])
                o.call(0x0040411C, [a])
                o.call(0x0040411C, [o.call(0x0010BA78, [0x10])])
                return a, o.call(0x0010BA78, [0x40])
            (first, last), made = self._in_heap(seq)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return '%x' % (last - first), [], False
        if kind == 'rpat':   # bytes of "<name>.bflyt" in archive slot i (the name's bytes) changed where it is loaded,
            # at an offset into the file: a layout the dump doesn't have, made at run time (test_layout_build.py); with
            # a fifth word a, of "<name>.bflan"
            res = o.u32(o.u32(LAYOUT) + 0x10 + 4 * int(words[0], 16))
            anim = len(words) > 4 and words[4] == 'a'   # an animation, "<name>.bflan"
            path = bytes.fromhex(words[1]) + (b'.bflan' if anim else b'.bflyt')

            def find():
                at = o.call(0x0010BA78, [len(path) + 1])
                o.o.write(at, path + b'\0')
                return o.call(GET_RESOURCE, [res + 0xB4, 0x616E696D if anim else 0x626C7974, at, 0])
            data, _ = self._in_heap(find)
            o.o.write(data + int(words[2], 16), bytes.fromhex(words[3]))
            return '-', [], False
        if kind == 'rlay':   # a game layout (0x34 bytes, cleared, 0x00404C78, the game's vtable) built (0x004045A8)
            # from "<name>.bflyt" of archive slot i (the name's bytes); with c, a control creator given, whose calls
            # (the control's name, counts and names, and the layout) are the answer; with f<room>, the heap filled to
            # that room (as 'rfill') after the layout is made, before the build
            res = o.u32(o.u32(LAYOUT) + 0x10 + 4 * int(words[0], 16))
            acc = o.u32(LAYOUT) + 0x54 if 'g' in words[2:] else res + 0xB4   # g: the ring, as 0x001673D0 gives it
            path = bytes.fromhex(words[1]) + b'.bflyt'
            creator = 'c' in words[2:]
            fill = [int(w[1:], 16) for w in words[2:] if w[0] == 'f']   # f<room>: the heap filled to that room first
            # s<length>.<buffer length>.<text>: a text searcher, an object of a made-up vtable whose slot +8 is a stub
            # ('bx lr' in its own block) the hook below answers; m: the game's own (0x00167E48), as 0x001673D0 gives it
            search = [w[1:].split('.') for w in words[2:] if w[0] == 's']
            own = 'm' in words[2:]
            # p: a plain layout (NintendoWare's vtable); o<lines>.<most>.<place>.<2C>.<3C>: made up, after the build each
            # game box (by address) given an owner (0x40 bytes, cleared, those fields, its text the box's), then every
            # text box's commands built (0x00405810) by the UI singleton's second drawer; after them, optionally
            # .<1E>.<1F>.<20>, the tag processor's bytes; a, b, l, n and t, before those: each text box's own calls (below)
            plain = 'p' in words[2:]
            if not o.u32(DEFAULT_TAGS):   # the font library's default tag processor (a plain box's), as the 3DS makes it
                o.call(DEFAULT_TAGS_INIT, [])   # before main; outside the watch, as ours is made on its first use
            owner = [[int(v, 16) for v in w[1:].split('.')] for w in words[2:] if w[0] == 'o']

            def find():
                at = o.call(0x0010BA78, [len(path) + 1])
                o.o.write(at, path + b'\0')
                cre = 0
                if creator:   # the object and its vtable, slot +0x08 the do-nothing function
                    cre = o.call(0x0010BA78, [0x10])
                    o.put(cre, cre + 4)
                    o.put(cre + 4 + 8, CREATE_CONTROL)
                srch = text = 0
                if own:
                    srch = o.call(0x0010BA78, [4])
                    o.put(srch, APP_TEXT_SEARCHER)
                if search:   # the object (its vtable at +4, slot +8 at +0xC) and the stub at +0x10
                    srch = o.call(0x0010BA78, [0x14])
                    o.put(srch, srch + 4)
                    o.put(srch + 4 + 8, srch + 0x10)
                    o.put(srch + 0x10, 0xE12FFF1E)
                    if search[0][2] != '-':
                        t = bytes.fromhex(search[0][2])
                        text = o.call(0x0010BA78, [len(t)])
                        o.o.write(text, t)
                return o.call(GET_RESOURCE, [res + 0xB4, 0x626C7974, at, 0]), cre, srch, text
            (data, cre, srch, text), _ = self._in_heap(find)
            calls, searches, sets = [], [], []

            def control(uc, pc, size, user):
                src = o.reg(1)
                calls.append('%x:%x:%x:%x:%x:%x' % (o.u32(src), o.u32(src + 4) & 0xFFFF, o.u32(src + 4) >> 16, o.u32(src + 8),
                                                    o.u32(src + 0xC), o.reg(2)))
            def searched(uc, pc, size, user):   # (out, id, layout, box, the set's layout)
                out = o.reg(1)
                sp = o.uc.reg_read(o.A.UC_ARM_REG_SP)   # the fourth and fifth arguments on the stack
                searches.append('%x:%x:%x:%x:%x' % (o.reg(2), o.reg(3), o.u32(sp), o.u32(sp + 4),
                                                    o.u32(out + 0xC)))
                if text:
                    o.put(out, text)
                    o.put(out + 4, int(search[0][0], 16))
                    o.put(out + 8, int(search[0][1], 16))
            boxes = []

            def box_made(uc, pc, size, user):   # every text box's constructor, the game's too
                boxes.append(o.reg(0))
            from unicorn import UC_HOOK_CODE
            h = o.uc.hook_add(UC_HOOK_CODE, control, None, CREATE_CONTROL, CREATE_CONTROL)
            hooks = [h, o.uc.hook_add(UC_HOOK_CODE, box_made, None, TEXT_BOX, TEXT_BOX)]

            def material_made(uc, pc, size, user):   # its two counts: 0x00406660 keeps the bits from 17, the heap's
                o.o.write(o.reg(0) + 0x74, bytes(8))   # leftovers, which nothing reads; ours are 0
            hooks.append(o.uc.hook_add(UC_HOOK_CODE, material_made, None, MATERIAL_INIT, MATERIAL_INIT))
            if search:
                hooks.append(o.uc.hook_add(UC_HOOK_CODE, searched, None, srch + 0x10, srch + 0x10))

            def build():
                lay = o.call(0x0010BA78, [0x34])
                o.o.write(lay, b'\0' * 0x34)
                o.call(MAKE_LAYOUT_OBJ, [lay])
                if not plain:
                    o.put(lay, GAME_LAYOUT_VTABLE)
                if fill:
                    room = o.call(0x0058035C, [self.heap, 4])
                    if room > fill[0]:
                        o.call(NEW_IN, [room - fill[0], self.heap, 4])
                o.call(BUILD_LAYOUT, [lay, data, acc, cre, srch], budget=PREPARE_BUDGET)
                for box in boxes if own else []:   # a box filled later: past its empty text the original's buffer has
                    if o.u8(box + 0x99) == 0x40 and o.u32(box + 0xA4):   # the code after 0x001680F8, ours zeros (FIX (A))
                        room = struct.unpack('<H', o.o.read(box + 0xCC, 2))[0]
                        o.o.write(o.u32(box + 0xA4) + 2, bytes(2 * room - 2))
                self.built_layout = lay
                games = [b for b in sorted(boxes) if o.u32(b) == GAME_TEXT_BOX_VTABLE]
                self.box = games[0] if games else 0
                for w in words[2:]:   # each text box's own calls, in the words' order
                    if w[0] not in 'ablnqt':
                        continue
                    for box in sorted(boxes):
                        if w[0] in 'aq':   # a<length>: room for a text (0x00403FE4); what the box had is given back, its
                            # bytes left out of what is compared
                            *which, n = [int(x, 16) for x in w[1:].split('.')]
                            if n and n + 1 > struct.unpack('<H', o.o.read(box + 0xCC, 2))[0]:
                                for at, size in self._sizes([o.u32(box + 0xA4), o.u32(box + 0xFC), o.u32(box + 0x100)]):
                                    self.watch.written.difference_update(range(at, at + size))
                            with self._refusing(which[0] if which else 0):   # q<which>.<length>: some refused
                                o.call(0x00403FE4, [box, n])
                        elif w[0] == 'b':   # b<bits>: its +0xF4
                            o.o.write(box + 0xF4, bytes([int(w[1:], 16)]))
                        elif w[0] == 'l':   # l<length>: its +0xCC
                            o.o.write(box + 0xCC, struct.pack('<H', int(w[1:], 16)))
                        elif w[0] == 'n':   # n: no font
                            o.put(box + 0xB4, 0)
                        else:   # t<from>.<text>: characters set (0x00405A44)
                            at, _, text_ = w[1:].partition('.')
                            data_ = bytes.fromhex(text_)
                            p = o.call(0x0010BA78, [len(data_)])
                            o.o.write(p, data_)
                            sets.append('%x' % (o.call(0x00405A44, [box, p, int(at, 16), len(data_) // 2]) & 0xFFFF))
                if owner:
                    ui = o.u32(GAME_UI)
                    for box in sorted(boxes):
                        if o.u32(box) != GAME_TEXT_BOX_VTABLE:
                            continue
                        ow = o.call(0x0010BA78, [0x40])
                        o.o.write(ow, bytes(0x40))
                        lines, most, place, b2c, b3c, *proc = owner[0]
                        o.o.write(ow + 0x22, struct.pack('<H', place))
                        o.o.write(ow + 0x32, struct.pack('<HH', lines, most))
                        o.o.write(ow + 0x2C, bytes([b2c]))
                        o.o.write(ow + 0x3C, bytes([b3c]))
                        o.put(ow + 8, o.u32(box + 0xA4))
                        o.put(box + 0x114 + 0x14, ow)
                        self.watch.written.update(range(ow, ow + 0x40))
                        self.watch.written.update(range(box + 0x128, box + 0x12C))
                        if proc:   # the tag processor's bytes +0x1E, +0x1F, +0x20
                            o.o.write(box + 0x114 + 0x1E, bytes(proc))
                            self.watch.written.update(range(box + 0x132, box + 0x132 + len(proc)))
                    for box in sorted(boxes):
                        o.call(0x00405810, [box, ui + 0x77C if ui else 0], budget=PREPARE_BUDGET)
                return lay
            try:
                _, made = self._in_heap(build)
            finally:
                for x in hooks:
                    o.uc.hook_del(x)
            ui = o.u32(GAME_UI)
            # what the game's text boxes wrote in the UI singleton's second drawer (0x694 bytes at +0x77C)
            drawer = [(ui + 0x77C, 0x694)] if ui and any(a in self.watch.written for a in range(ui + 0x77C, ui + 0xE10)) \
                else []
            o.bl = block_compare.blocks_line(o.o, self.watch, made + drawer)
            answer = ','.join(calls) or '-'
            if search:
                answer += ';' + (','.join(searches) or '-')
            answer += ''.join(';' + x for x in sets)
            return answer, [], False
        if kind == 'rldraw':   # the layout the last 'rlay' built drawn as the interface object draws a node's each frame,
            # with its first drawer (+0x20) and draw info (+0x6B4): the matrices (0x0012ED94: the layout's slot +0x30),
            # then 0x0012D9A8's projection copy, the drawer begun (slot +0x20), the layout drawn (0x0023248C: slot
            # +0x24) and the drawer ended (0x00403F18), the command cursor over a cleared buffer of the task's heap:
            # the bytes of commands written; the buffer and the blocks the draw writes
            ui, lay = o.u32(GAME_UI), self.built_layout
            drawer, info = ui + 0x20, ui + 0x6B4
            # words: 1 to force every matrix; the draw info's flags (+0xC4), its scale (+0xA4) then 1.5 by 0.75; the
            # options of the drawer's begin and end; 1 to give each pane with flag 0x20 the projection's first three rows
            # as its matrix (+0x78); 1 to take the pictures' materials away (+0xA4), 2 or 3 to give their first or
            # second texture map (+9) the format 1, which no texture of the game has; 4 to take the windows' frames'
            # materials away, 6 all but the first's, 5 their contents'; 7 or 8 to set the parts' +0xC0 or +0xC1, 9 or 10
            # the same once the matrices are made; b to mark the pictures' materials as having projected rows, their
            # generators' kinds changed to 3, then too
            force, options = (int(words[i], 16) if len(words) > i else 0 for i in (0, 2))
            if len(words) > 1:
                o.o.write(info + 0xC4, bytes([int(words[1], 16)]))
                o.o.write(info + 0xA4, struct.pack('<ff', 1.5, 0.75))

            change = int(words[4], 16) if len(words) > 4 else 0
            self._clear_kinds(lay)
            if 0 < change < 9:
                self._change(lay, change)
            if len(words) > 3 and int(words[3], 16):
                for p in self._panes(lay):
                    if o.o.read(p + 0x44, 1)[0] & 0x20:
                        o.put(p + 0x78, ui + 0x179C)

            def slot(obj, at, args):
                return o.call(o.u32(o.u32(obj) + at), [obj] + args, budget=PREPARE_BUDGET)

            def draw():
                buf = o.call(0x0010BA78, [DRAW_COMMANDS])
                if not buf:
                    raise RuntimeError('rldraw: the heap has no room for the commands; draw fewer times in a case')
                o.o.write(buf, b'\0' * DRAW_COMMANDS)
                o.o.write(drawer + 0x88, b'\0' * 0x570)   # the rows and colors nothing writes when it is made
                o.o.write(drawer + 0x62C, b'\0' * 8)
                slot(lay, 0x30, [info, force])
                if change >= 9:
                    self._change(lay, change)
                o.call(0x001150B0, [info, ui + 0x179C])
                o.put(COMMAND_CURSOR, buf)
                o.put(COMMAND_CURSOR, slot(drawer, 0x20, [o.u32(COMMAND_CURSOR), info, options]))
                o.put(COMMAND_CURSOR, slot(drawer, 0x24, [o.u32(COMMAND_CURSOR), lay, info]))
                o.put(COMMAND_CURSOR, o.call(0x00403F18, [drawer, o.u32(COMMAND_CURSOR), info, options]))
                return o.u32(COMMAND_CURSOR) - buf
            cursor = o.u32(COMMAND_CURSOR)
            try:
                got, made = self._in_heap(draw)
            finally:
                o.put(COMMAND_CURSOR, cursor)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return '%x' % got + self._drawing_state(ui, lay, made), [], False
        if kind == 'rldframe':   # a frame function called by itself (render_ops.cpp says what the words are)
            ui, lay = o.u32(GAME_UI), self.built_layout
            d, info = ui + 0x20, ui + 0x6B4
            n = [int(w, 16) for w in words]
            window = next(p for p in self._panes(lay) if o.u32(p) == WINDOW_VTABLE)
            self._clear_kinds(lay)
            counts = []

            def alone():
                buf = o.call(0x0010BA78, [DRAW_COMMANDS])
                places = buf + DRAW_COMMANDS - 0x18   # past any command
                o.o.write(buf, b'\0' * DRAW_COMMANDS)
                o.o.write(places, struct.pack('<6f', -10.0, 5.5, 16.0, 12.0, 8.0, 20.0))
                o.o.write(d + 0x88, b'\0' * 0x570)
                o.o.write(d + 0x62C, b'\0' * 8)
                o.call(o.u32(o.u32(lay) + 0x30), [lay, info, 0], budget=PREPARE_BUDGET)
                at = o.call(0x00403F7C, [d, buf, info, 0])
                at = o.call(0x00400748, [d, at, window, info])
                count = o.o.read(window + 0xCD, 1)
                o.o.write(window + 0xCD, bytes(n[1:2]))
                o.o.write(d + 0x30, bytes([n[2], n[3], n[3], n[4], n[4]]))
                if len(n) > 5:
                    o.put(d + 0x624, n[5])
                frames = (0x00402470, 0x0040279C, 0x00403694, 0x00403A38, 0x00403BEC)
                at = o.call(frames[n[0]], [d, at, window, info, places, places + 8])
                o.o.write(window + 0xCD, count)
                b = o.o.read(d + 0x30, 4)
                counts.append('%x,%x,%x,%x' % (at - buf, b[0], b[1], b[3]))
                at = o.call(0x00403F18, [d, at, info, 0])

            _, made = self._in_heap(alone)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return counts[0] + self._drawing_state(ui, lay, made), [], False
        if kind == 'rlwmat':   # each window's materials asked for by number (render_ops.cpp says which)
            out = ''
            for p in self._panes(self.built_layout):
                if o.u32(p) == WINDOW_VTABLE:
                    n = o.call(o.u32(WINDOW_VTABLE + 0x24), [p])
                    out += ';%x' % n + ''.join(',%x' % o.call(o.u32(WINDOW_VTABLE + 0x28), [p, i])
                                               for i in (*range(n + 1), 0x100, 0x101))
            return out, [], False
        if kind == 'rldrawer':   # the first drawer alone, from counts no layout leaves it at (render_ops.cpp says what the
            # words are)
            d = o.u32(GAME_UI) + 0x20
            n = [int(w, 16) for w in words]
            address = o.u32(d + 0x28)
            out = []

            def alone():
                buf = at = o.call(0x0010BA78, [ALONE_COMMANDS])
                o.o.write(buf, b'\0' * ALONE_COMMANDS)
                for part in range(2):
                    o.o.write(d + 0x88, struct.pack('<%df' % (4 * (23 + 32 + 32)), *range(4 * (23 + 32 + 32))))
                    o.o.write(d + 0x30, bytes(n[:5]))
                    o.put(d + 0x28, n[5])
                    at = o.call(0x004010C8, [d, at]) if part else o.call(0x004030E4, [d, at] + n[6:10])
                    out.append('%x,' % (at - buf) + ','.join('%x' % b for b in o.o.read(d + 0x30, 5)))
                o.call(0x00401498, [d, 0, 0x80])
                out.append('%x' % o.u32(d + 0x608))
                o.o.write(d + 0x30, b'\0')
                o.put(d + 0x28, address)
            _, made = self._in_heap(alone)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return ';'.join(out), [], False
        if kind == 'rpad':   # zeros after a piece of commands so many bytes long (0x003CC1E4), over ones: how many; the words
            def pad():
                buf = o.call(0x0010BA78, [0x10])
                o.o.write(buf, b'\xff' * 0x10)
                return o.call(0x003CC1E4, [buf, int(words[0], 16)]) - buf
            got, made = self._in_heap(pad)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return '%x' % got, [], False
        if kind in ('rplace', 'rtdraw', 'rtbox', 'rtmat'):
            ui = o.u32(GAME_UI)
            box = [p for p in self._panes(self.built_layout) if o.u32(p) in (GAME_TEXT_BOX_VTABLE, TEXT_BOX_VTABLE)][0]
        if kind == 'rtbox':   # the last layout's first text box changed: c its text changed (+0xF4 bit 2), l no characters,
            # f no font, m no material, b no display buffer
            for w in words:
                if w == 'c':
                    o.o.write(box + 0xF4, bytes([o.o.read(box + 0xF4, 1)[0] | 4]))
                elif w == 'l':
                    o.o.write(box + 0xCE, b'\0\0')
                else:
                    o.put(box + {'f': 0xB4, 'm': 0xF8, 'b': 0xFC}[w], 0)
            return '-', [], False
        if kind == 'rtmat':   # that box's materials: how many (slot +0x24), and whether there is a first and a second (+0x28)
            slot = lambda at, *a: o.call(o.u32(o.u32(box) + at), [box, *a])
            return '%x,%x,%x' % (slot(0x24), slot(0x28, 0) != 0, slot(0x28, 1) != 0), [], False
        if kind == 'rplace':   # where a text goes in an area (0x00569264): its position, the area's two floats, 1 to round up
            was, area = o.o.read(box + 0xD0, 1), arm_original.HEAP + 0x7F0
            o.o.write(box + 0xD0, bytes([int(words[0], 16)]))
            o.put(area, int(words[1], 16))
            o.put(area + 4, int(words[2], 16))
            o.call(0x00569264, [box, area, int(words[3], 16)])
            o.o.write(box + 0xD0, was)
            return '%x,%x' % tuple(o.uc.reg_read(r) for r in (o.A.UC_ARM_REG_S0, o.A.UC_ARM_REG_S1)), [], False
        if kind == 'rtdraw':
            # The last layout's first text, laid out, drawn alone by the interface object's first drawer (its slot +0x14,
            # 0x0041F970) with made-up colors: P, M, S a projection, a matrix, a second one; c<x> the colors x and ~x;
            # b<x> the bits; f<x> the buffer's +7; k<x> its own copy of the commands at +0x14, from its xth word; i the
            # identity not made yet (ours is a C++ static); n no commands; x no characters; X no buffer; t<x> drawn x times; a<x> from the xth word on; l<x> a caller's
            # list with x words in it. The bytes of commands, the calls' places, the list, the drawing state; the commands.
            d, b, view = ui + 0x20, o.u32(box + 0xFC), ui + 0x179C
            was = o.o.read(b, 0x44)
            param, lst, colors = PARAMS, PARAMS + 0x60, PARAMS + 0x80
            o.o.write(param, struct.pack('<4I16f2I', b, 0, 0, 0, *(0.125 * i for i in range(4)),
                                         *(1.0 - 0.0625 * i for i in range(4)), *(0.25 * i for i in range(4)),
                                         *F32_TENTHS, 0, 0))
            got = []

            def alone():
                buf = at = o.call(0x0010BA78, [TEXT_COMMANDS])
                o.o.write(buf, b'\0' * TEXT_COMMANDS)
                times = 1
                for w in words:
                    v = int(w[1:] or '0', 16)
                    if w[0] in 'PMS':
                        o.put(param + {'P': 4, 'M': 8, 'S': 12}[w[0]], view + (0x10 if w[0] == 'S' else 0))
                    elif w[0] == 'c':
                        o.o.write(colors, struct.pack('<2I', v, ~v & 0xFFFFFFFF))
                        o.put(param + 0x50, colors)
                    elif w[0] == 'b':
                        o.put(param + 0x54, v)
                    elif w[0] == 'f':
                        o.o.write(b + 7, bytes([v]))
                    elif w[0] == 'k':
                        o.put(b + 0x14, o.u32(b + 0x10) + 4 * v)
                    elif w[0] == 'i':
                        o.put(ID_GUARD, 0)
                    elif w[0] == 'n':
                        o.put(b + 0x10, 0)
                    elif w[0] == 'x':
                        o.o.write(b + 4, b'\0\0')
                    elif w[0] == 'X':
                        o.put(param, 0)
                    elif w[0] == 't':
                        times = v
                    elif w[0] == 'a':
                        at = buf + 4 * v
                    elif w[0] == 'l':
                        o.o.write(lst, struct.pack('<5I', buf + 4 * v, buf, buf, 0, 0))
                        o.put(d + 0x618, lst)
                start = at
                for _ in range(times):
                    at = o.call(0x0041F970, [d, at, param], budget=PREPARE_BUDGET)
                got.append('%x' % (at - start) + ''.join(',%x' % o.u32(d + i) for i in (0x60C, 0x610, 0x614)))
                if o.u32(d + 0x618):
                    got.append(';' + ''.join(',%x' % o.u32(lst + 4 * i) for i in range(5)))
                o.o.write(d + 0x60C, bytes(16))
                o.o.write(b, was)
            _, made = self._in_heap(alone)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return ''.join(got) + self._drawing_state(ui, self.built_layout, made), [], False
        if kind == 'rldrawg':   # what the drawing refuses: no commands, a draw info not begun, no commands to end, and a
            # layout with no panes
            ui, lay = o.u32(GAME_UI), self.built_layout
            drawer, info = ui + 0x20, ui + 0x6B4

            def refused():
                def slot(obj, off, args):
                    return o.call(o.u32(o.u32(obj) + off), [obj] + args, budget=PREPARE_BUDGET)
                got = [slot(drawer, 0x24, [0, lay, info]) == 0, slot(drawer, 0x24, [drawer, lay, info]) == drawer,
                       o.call(0x00403F18, [drawer, 0, info, 0]) == 0]
                root = o.u32(lay + 0x10)
                o.put(lay + 0x10, 0)
                slot(lay, 0x30, [info, 1])
                o.put(info + 0xC0, drawer)
                got.append(slot(drawer, 0x24, [drawer, lay, info]) == drawer)
                o.put(info + 0xC0, 0)
                o.put(lay + 0x10, root)
                return got
            got, made = self._in_heap(refused)
            return ''.join('%x' % g for g in got) + self._drawing_state(ui, lay, made), [], False
        if kind == 'rlhold':   # a layout holder (0x00168434, 0x74 bytes from the task's heap) loaded with the layout named
            # (0x001673D0, the name's bytes), room for one animation made (0x0016773C) and the animation named bound to
            # it (0x00166C20, no group), the task's heap current, the set-up's static initializers run the first time
            # (as 'rgui'): its address; every block made
            # with - for the animation, none is; with s, a text searcher that gives no text ('bx lr' for its slot +8)
            name, anim = bytes.fromhex(words[0]), None if words[1] == '-' else bytes.fromhex(words[1])
            self.run_inits()
            at = ENV_NAME if len(name) < 0x70 else MADE_TEXT   # a long one apart
            o.o.write(at, struct.pack('<II', 0x006F5988, at + 8) + name + b'\0')
            o.o.write(ENV_NAME + 0x80, struct.pack('<II', 0x006F5988, ENV_NAME + 0x88) + (anim or b'') + b'\0')
            searcher = 0
            if 's' in words[2:]:
                searcher = ENV_NAME + 0x100
                o.o.write(searcher, struct.pack('<IIII', searcher + 4, 0, 0, NOTHING))
                if not o.u32(DEFAULT_TAGS):   # the font library's default tag processor, as for 'rlay'
                    o.call(DEFAULT_TAGS_INIT, [])

            def hold():
                h = o.call(NEW, [0x74])
                if not h:
                    return 0
                o.call(MAKE_HOLDER_74, [h])
                o.call(LOAD_LAYOUT, [h, at, searcher], budget=PREPARE_BUDGET)
                if anim is None:
                    return h
                o.call(ALLOC_ANIMS, [h, 1])
                o.call(BIND_ANIM, [h, 0, ENV_NAME + 0x80, 0], budget=PREPARE_BUDGET)
                return h

            got, made = self._in_heap(hold)
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return '%x' % got, [], False
        if kind == 'rtypes':
            self.run_inits()
            return ','.join('%x' % o.u32(a) for a in PANE_TYPES), [], False
        if kind == 'rgui':
            if words and int(words[0], 16):
                o.call(0x003E2134, [])
            set_up = len(words) > 1 and int(words[1], 16)
            if set_up:
                self.run_inits()
            had, localize = o.u32(GAME_UI), o.u32(LOCALIZE_GUARD)
            guards = [o.u32(g) for g, _ in IDENTITIES]

            def make():
                got = o.call(MAKE_GAME_UI, [0], budget=PREPARE_BUDGET)
                if set_up:
                    o.call(SET_UP_GAME_UI, [got], budget=PREPARE_BUDGET)
                return got

            logged = len(o.calls)
            got, made = self._in_heap(make)
            # the GPU memory blocks' nodes and memory, from the graphics allocator, are the state line's
            gpu = {int(c.split('=')[1], 16) for c in o.calls[logged:] if c.startswith('a') and '=' in c}
            made = [b for b in made if b[0] not in gpu]
            whole = [] if had else [(GAME_UI, 8)]
            for (g, m), was in zip(IDENTITIES, guards):
                if not was and o.u32(g):
                    whole += [(g, 4), m]
            if not localize and o.u32(LOCALIZE_GUARD):
                whole += [(LOCALIZE_GUARD, 0xC)]
            pieces = made + [(a, n) for a, n in SINGLETON_GLOBALS if any(a + i in self.watch.written for i in range(n))]
            if set_up and had:   # the singleton set up again: what the set-up wrote in it
                pieces.append((had, 0x1850))
            if set_up:   # the layout singleton, when the loading icon's archive was loaded into it
                lay = o.u32(LAYOUT)
                if lay and any(lay + i in self.watch.written for i in range(0x170)):
                    pieces.append((lay, 0x170))
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, pieces), self._whole(whole)) if x)
            return '%x' % got, [], False
        if kind in ('rtex', 'rtmax'):   # the resource: Lyt_Common's, or with c the last one 'rcre' made
            res = self.made_archive if len(words) > 1 and int(words[1], 16) else o.u32(o.u32(LAYOUT) + 0x10 + 4 * 2)
        if kind == 'rtex':   # a texture added by name (0x0026E810); the name's bytes ('-': none)
            text = b'' if words[0] == '-' else bytes.fromhex(words[0])
            name, _ = self._in_heap(lambda: o.call(0x0010BA78, [len(text) + 1]))
            o.o.write(name, text + b'\0')
            _, made = self._in_heap(lambda: o.call(ADD_TEXTURE, [res + 0xB4, name], budget=PREPARE_BUDGET))
            # The resource's block compared whole: every byte of it was written when it was made (the factory clears
            # it), and what this call writes is among them.
            self.watch.written.update(range(res, res + 0x9744))
            o.bl = block_compare.blocks_line(o.o, self.watch, [(res, 0x9744)] + made)
            return '-', [], False
        if kind == 'rtmax':   # the limit of the texture tree set (its +0x10)
            o.put(res + 0xB4 + 0x7C + 0x10, int(words[0], 16))
            return '-', [], False
        if kind == 'rtlong':   # made up: the root's key n L's and a name alike as far as counted ('g' looked up, 'p' added)
            n = int(words[0], 16)
            acc = o.u32(o.u32(LAYOUT) + 0x10 + 4 * 2) + 0xB4
            tree = acc + 0x7C
            node = o.u32(tree)
            key, _ = self._in_heap(lambda: o.call(0x0010BA78, [n + 1]))
            name, _ = self._in_heap(lambda: o.call(0x0010BA78, [n + 1]))
            o.o.write(key, b'L' * n + b'\0')
            text = bytearray(b'L' * n)
            if n > 0x40000:
                text[0x40000] = ord('M')   # past the last character compared
            o.o.write(name, bytes(text) + b'\0')
            if 's' in words[2:]:
                name = key
            had_key, had_value, most = o.u32(node + 0x14), o.u32(node + 0x18), o.u32(tree + 0x10)
            o.put(node + 0x14, key)
            if words[1] == 'g':
                got = '%d' % (o.call(GET_TEXTURE, [acc, name], budget=PREPARE_BUDGET) == had_value)
            else:
                o.put(tree + 0x10, o.u32(tree + 0xC))
                self._in_heap(lambda: o.call(ADD_TEXTURE, [acc, name], budget=PREPARE_BUDGET))
                got = '%d,%x' % (o.u32(node + 0x18) != had_value, o.u32(tree + 0xC))
                o.put(tree + 0x10, most)
            o.put(node + 0x14, had_key)
            o.put(node + 0x18, had_value)
            return got, [], False
        if kind == 'rmpage':   # a menu page made (0x00494CF8) with a name of n letters: the name it holds
            n = int(words[0], 16)
            o.o.write(MADE_TEXT, struct.pack('<II', SAFE_STRING, MADE_TEXT + 8) + b'p' * n + b'\0')
            block, _ = self._in_heap(lambda: o.call(NEW_IN, [0x84, self.heap, 4]))
            self._in_heap(lambda: o.call(MAKE_PAGE, [block, 0, MADE_TEXT], budget=PREPARE_BUDGET))
            return o.cstr(block + 0x44), [], False
        if kind == 'rsapp':   # 0x00689928: a string of room d holding n letters, one of m, k of them asked for
            room, held, more, asked = (int(w, 16) for w in words[:4])
            at, src = MADE_TEXT, MADE_TEXT + 0x48000
            o.o.write(at, struct.pack('<III', BUFFERED_VTABLE, at + 0xC, room) + b'd' * held + bytes(room - held))
            o.o.write(src, struct.pack('<III', BUFFERED_VTABLE, src + 0xC, 0x48000) + b's' * more + b'\0')
            got = o.call(APPEND_STRING, [at, src, asked], budget=PREPARE_BUDGET)
            text = o.o.read(at + 0xC, room).split(b'\0')[0]
            return '%x,%x,%s' % (got, len(text), text[-40:].decode('latin-1')), [], False
        if kind == 'rcmp':   # two keys compared (0x0069190C) up to n
            a = bytearray(b'L' * 0x40001)
            b = bytearray(a)
            b[1 if words[0] == 'd' else 0x40000] = ord('M')
            texts = []
            for t in (a, b):
                at, _ = self._in_heap(lambda: o.call(0x0010BA78, [len(t) + 9]))
                o.o.write(at, struct.pack('<II', SAFE_STRING, at + 8) + bytes(t) + b'\0')
                texts.append(at)
            got = o.call(COMPARE_KEYS, [texts[0], texts[0 if words[0] == 's' else 1], int(words[1], 16)],
                         budget=PREPARE_BUDGET)
            return str(got - (1 << 32) if got >> 31 else got), [], False
        if kind == 'rtred':   # made up: the color of the node of a key, in rtree's tree, or with c in rcre's textures'
            nodes, step, at, n = ((self.made_archive + 0x144, 0x64, 0x20, o.u32(self.made_archive + 0x13C)) if
                                  len(words) > 2 else (o.u32(self.tree[0] + 8), 0x54, 0x20, o.u32(self.tree[0] + 0xC)))
            for i in range(n):
                if o.cstr(nodes + step * i + at) == words[0]:
                    o.o.write(nodes + step * i + 0xC, bytes([int(words[1], 16)]))
            return '-', [], False
        if kind == 'rattach':   # rcre's accessor attached to its archive again (0x003FF1AC) with the root given
            res = self.made_archive
            text = bytes.fromhex(words[0])
            name, _ = self._in_heap(lambda: o.call(0x0010BA78, [len(text) + 1]))
            o.o.write(name, text + b'\0')
            got, _ = self._in_heap(lambda: o.call(ATTACH, [res + 0xB4, o.u32(res + 0xB4 + 0x20), name]))
            self.watch.written.update(range(res, res + 0x9744))
            o.bl = block_compare.blocks_line(o.o, self.watch, [(res, 0x9744)])
            return '%x' % got, [], False
        if kind == 'rregf':   # the layout archives' factory registered again (0x0048B8B8) under the name given
            f, mgr = o.u32(LAYOUT) + 0x120, o.u32(RESOURCE_MGR)
            text = words[0].encode()
            name, _ = self._in_heap(lambda: o.call(0x0010BA78, [len(text) + 9]))
            o.o.write(name, struct.pack('<II', SAFE_STRING, name + 8) + text + b'\0')
            o.call(REGISTER_FACTORY, [mgr, f, name])
            return '%s,%d,%d' % (o.cstr(o.u32(f + 0x24)), o.u32(mgr + 0x18), o.u32(mgr + 0x10) == f + 0x10), [], False
        if kind == 'rcre':   # a resource made by the archive factory (0x006892D0) and created (0x0023288C) from the
            # bytes given ('-': none; 'null': no archive at all), copied into the task's heap; with h, created in the
            # task's heap; with k, the heap then filled to leave k bytes (as 'rfill')
            obj = o.u32(LAYOUT)
            data = b'' if words[0] in ('-', 'null') else bytes.fromhex(words[0])
            heap = self.heap if int(words[1], 16) else 0
            got = 0
            if words[0] != 'null':
                got, _ = self._in_heap(lambda: o.call(0x0010BA78, [len(data) or 1]))
                o.o.write(got, data)
            if len(words) > 2:
                room, k = o.call(0x0058035C, [self.heap, 4]), int(words[2], 16)
                if room > k:
                    o.call(NEW_IN, [room - k, self.heap, 4])

            def make():
                r = o.call(NEW_ARCHIVE, [obj + 0x120, self.heap, 0x80])
                if r:
                    o.call(CREATE_ARCHIVE, [r, got, len(data), heap], budget=PREPARE_BUDGET)
                return r

            r, made = self._in_heap(make)
            self.made_archive = r
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            return '%x' % r, [], False
        if kind == 'rlytn':
            names = ''.join(o.cstr(o.u32(ARCHIVE_NAMES + 8 * i + 4)) + ',' for i in range(17))
            return names + ''.join('%x,' % o.u32(LAYOUT + 8 + 4 * i) for i in range(4)), [], False
        if kind == 'rshd':
            had = o.u32(SHADERS)
            got, made = self._in_heap(lambda: o.call(MAKE_SHADERS, [0], budget=PREPARE_BUDGET))
            o.bl = self._line(*self._shd_pieces(had, made))
            return '%x' % got, [], False
        if kind == 'rtop':   # the top screen's viewport as the prepare makes it (0x0014BE28 to 0x0014BE64); with 1,
            # the bottom's too (to 0x0014BEA8)
            def make(layer):
                block = o.call(NEW, [0x4C])
                if not block:
                    return 0
                return o.call(VIEWPORT, [block, o.call(SLOT_TARGET, [o.u32(FRAMEWORK), layer]), 1])

            o.call(MAKE_INSTANCE, [self.task])
            got, _ = self._in_heap(lambda: make(6))
            o.put(self.task + 0x1B0, got)
            if words and int(words[0], 16):
                bottom, _ = self._in_heap(lambda: make(9))
                o.put(self.task + 0x1B4, bottom)
                return '%x,%x' % (got, bottom), [], False
            return '%x' % got, [], False
        if kind == 'rpage':
            menu = o.u32(o.u32(PAUSE) + 0x10)
            inp = menu + 0x10
            first = o.u32(inp + 4 + 4) - 0x10   # the pages' first node, at its page's +0x10
            block = o.call(NEW_IN, [0x84, self.heap, 4])
            o.call(MAKE_PAGE, [block, 0, first + 0x38])
            o.call(ADD_PAGE, [inp, block])
            self.pages.append(block)
            return '%x' % block, [], False
        if kind == 'rshow':
            menu = o.u32(o.u32(PAUSE) + 0x10)
            inp = menu + 0x10
            i = int(words[0], 16)
            first = o.u32(inp + 4 + 4) - 0x10
            page = 0 if i == 0xFF else first if i == 0 else self.pages[i - 1]
            o.call(SHOW_PAGE, [inp, page, int(words[1], 16)])
            pieces = [(inp + 0x14, 0xC), (inp + 0x24, 4)] + [(p + 0x18, 8) for p in [first] + self.pages]
            o.bl = self._whole(pieces)
            return '-', [], False
        if kind == 'rff':
            if words[0] != '-':
                data = bytes.fromhex(words[0])
                file = o.call(NEW_IN, [len(data), self.heap, 0x80])
                o.o.write(file, data)
                self.font_file = (file, len(data))
            file, n = self.font_file
            twice = int(words[1], 16)

            def make():
                font = o.call(NEW_IN, [0x48, self.heap, 4])
                o.call(MAKE_RES_FONT, [font])
                first = o.call(SET_RESOURCE, [font, file])
                return font, first, o.call(SET_RESOURCE, [font, file]) if twice else 0

            (font, first, second), made = self._in_heap(make)
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, [(font, 0x48)]),
                                        self._whole([(file, n)])) if x)
            return '%x,%x' % (first & 0xFF, second & 0xFF), [], False
        if kind == 'rfont':
            had = o.u32(FONTS)
            before = [o.u32(had + 0x10 + 4 * i) for i in range(2)] if had else [0, 0]

            def make():
                got = o.call(MAKE_FONTS, [0])
                o.call(LOAD_FONTS, [o.u32(FONTS), self.heap if int(words[0], 16) else 0, 0], budget=PREPARE_BUDGET)
                return got

            got, made = self._in_heap(make)
            o.bl = self._line(*self._font_pieces(before))
            return '%x' % got, [], False
        if kind in ('rpause', 'r850', 'r898'):
            if kind == 'rpause':
                self._statics()
            glob, maker = {'rpause': (PAUSE, MAKE_PAUSE), 'r850': (OBJ850, MAKE_850), 'r898': (OBJ898, MAKE_898)}[kind]
            had = o.u32(glob)
            got, made = self._in_heap(lambda: o.call(maker, [0], budget=PREPARE_BUDGET))
            o.bl = self._line(*self._single_pieces(kind, had, made))
            return '%x' % got, [], False
        if kind == 'r70a':
            had = o.u32(OBJ70A)
            guard = o.u32(LIGHT_NAMES_GUARD)

            def make():
                inst = o.call(MAKE_70A, [0], budget=PREPARE_BUDGET)
                if inst:
                    o.call(SET_UP_70A, [inst, self.heap, 0], budget=PREPARE_BUDGET)
                return inst

            got, made = self._in_heap(make)
            answer = '%x' % got
            inst = o.u32(OBJ70A)
            answer += self._name_lists(inst)
            whole = [(OBJ70A, 8)] + ([(LIGHT_NAMES_GUARD, 4)] if not guard and o.u32(LIGHT_NAMES_GUARD) else [])
            o.bl = self._line(made + ([(had, 0x29C)] if had else []), whole)
            return answer, [], False
        if kind == 'rfaders':
            had = o.u32(FADERS)
            got, made = self._in_heap(lambda: o.call(MAKE_FADERS, [0], budget=PREPARE_BUDGET))
            o.bl = self._line([] if had else made, [(FADERS, 8)])
            return '%x' % got, [], False
        if kind == 'rfmk':
            factory = o.u32(FADER_TABLE + 8 * int(words[0], 16) + 4)
            o.o.write(startup_scene.MAKE, struct.pack('<6I', self.heap, 0, 0, 0, 0, 0))
            o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, self._tm(), PARAM))
            got, made = self._in_heap(lambda: o.call(factory, [startup_scene.CTX], budget=PREPARE_BUDGET))
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            self.fader = got
            return '%x' % got, [], False
        if kind == 'rfexec':
            t = self.fader
            o.call(o.u32(o.u32(t + 0x210 + 0x1C) + 8 * int(words[0], 16)), [t])
            b = lambda at: o.o.read(t + at, 1)[0]
            return '%x,%x,%x,%x,%x' % (o.u32(t + 0x210), b(0x214), b(0x215), o.u32(t + 0x1D8), b(0x1E9)), [], False
        if kind == 'rscene':
            o.o.write(startup_scene.MAKE, struct.pack('<6I', self.heap, 0, 0, 0, 0, 0))
            o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, self._tm(), PARAM))
            got, made = self._in_heap(lambda: o.call(FIRST_FACTORY, [startup_scene.CTX], budget=PREPARE_BUDGET))
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            self.scene = got
            return '%x,%x,%x' % (got, o.o.read(o.u32(ENGINE) + 0x25, 1)[0], o.o.read(o.u32(0x00712588) + 0x16, 1)[0]), [], False
        if kind == 'rsenter':
            t = self.scene
            o.call(o.u32(o.u32(t + 0xC0 + 0x18) + 8 * int(words[0], 16)), [t])
            return '%x,%x,%x,%x' % ((o.u32(t + 0xC0), o.o.read(t + 0xC4, 1)[0]) + struct.unpack('<2H', o.o.read(t + 0xBC, 4))), [], False
        if kind == 'rfirst':
            e, tm = o.u32(ENGINE), self._tm()
            o.put(e + 0x18, tm)
            o.call(FIRST_SCENE, [e], budget=PREPARE_BUDGET)
            f, pool = o.u32(o.u32(startup_fade.FADERS) + 0x10), o.u32(tm + 0x8C)
            b = lambda at: o.o.read(at, 1)[0]
            out = '%x,%x,%x,%x;%x,%x,%x,%x;%x,%x' % (
                b(f + 0x1E9), b(f + 0x1E8), o.u32(f + 0x1D4), b(f + 0x6C), b(f + 0x74), o.u32(f + 0x78) == FIRST_FACTORY,
                o.u32(f + 0x74 + 0x64) == f, o.u32(f + 0x74 + 0x70) == e + 0x10B0, b(e + 0x10B0 + 0x38), o.u32(pool + 8))
            n = o.u32(pool + 4)
            while n != pool:
                r = n - 0x94
                out += ',%x:%x:%x' % (o.u32(r + 0x90), b(r + 4), o.u32(r + 8) == FIRST_FACTORY)
                n = o.u32(n + 4)
            return out, [], False
        if kind == 'rbefore':
            o.call(startup_fade.BEFORE, [self._tm()], budget=PREPARE_BUDGET)
            t = o.u32(o.u32(o.u32(self._tm() + 0x8C) + 4) - 0x94)
            if not t or o.u32(t) != 0x006E5B40:
                return '-', [], False
            b = lambda at: o.o.read(at, 1)[0]
            return '%x,%x,%x,%x,%x' % (t, b(t + 0x60), o.u32(t + 0x30), b(t + 0xC4), b(o.u32(ENGINE) + 0x25)), [], False
        if kind == 'rent':
            o.call(ENTER_COMMON, [self.fader])
            t = self.fader
            return ';'.join(['%x' % o.o.read(t + 0x1E9, 1)[0], self._node(t + 0x134), self._node(t + 0x184),
                             self._trees()]), [], False
        if kind == 'rfs':
            slot, a = int(words[0], 16), int(words[1], 16) if len(words) > 1 else 0
            t = self.fader
            got = o.call(o.u32(o.u32(t) + slot), [t, a])
            return ';'.join(['%x' % got if slot == 0x50 else '-', '%x' % o.o.read(t + 0x1E9, 1)[0], self._node(t + 0x134),
                             self._node(t + 0x184), self._trees()]), [], False
        if kind == 'rts':
            slot, a = int(words[0], 16), int(words[1], 16) if len(words) > 1 else 0
            t = self.task
            got = o.call(o.u32(o.u32(t) + slot), [t, a])
            answer = '%x' % got if slot == 0x50 else '-'
            return ';'.join([answer] + [self._node(t + at) for at in (0x6C, 0xBC, 0x10C, 0x15C)] + [self._trees()]), [], False
        if kind == 'rmtat':
            mt, t = o.u32(o.u32(FRAMEWORK) + 0x20), self.task
            o.call(o.u32(o.u32(mt) + 0x10), [mt, int(words[0], 16), t + 0x15C])
            return ';'.join([self._node(t + 0x15C), self._trees()]), [], False
        if kind == 'rtpar':
            o.call(PUSH_BACK_CHILD, [self.fader + 0x10, self.task + 0x10])
            return '-', [], False
        if kind == 'rt61':
            o.o.write(self.task + 0x61, bytes([int(words[0], 16) & 0xFF]))
            return '-', [], False
        if kind in startup_layout_anim.OPS:
            return self.anim.op(words)
        if kind in startup_calc.OPS:
            return self.calc.op(kind, words), [], False
        if kind in startup_calc_draw.OPS:
            return self.draw.op(kind, words), [], False
        if kind in startup_calc_input.OPS:
            return self.input.op(kind, words), [], False
        if kind in startup_effect_draw.OPS:
            return self.effect_draw.op(kind, words), [], False
        if kind in startup_effect_start.OPS:
            return self.effect_start.op(kind, words), [], False
        if kind in startup_effect_entry.OPS:
            return self.effect_entry.op(kind, words), [], False
        if kind in startup_effect_lit.OPS:
            return self.effect_lit.op(kind, words), [], False
        if kind in startup_fade.OPS:
            return self.fade.op(kind, words), [], False
        if kind in startup_first.OPS:
            return self.first.op(kind, words)
        if kind in startup_play_ui.OPS:
            return self.play_ui.op(words), [], False
        if kind in startup_play_screen.OPS:
            return self.play_screen.op(words), [], False
        if kind in startup_window.OPS:
            return self.window.op(kind, words), [], False
        if kind in startup_title.OPS:
            return self.title.op(words)
        if kind in startup_touch_button.OPS:
            return self.touch_button.op(words)
        if kind in startup_item_cell.OPS:
            return self.item_cell.op(words)
        if kind in startup_item_slot.OPS:
            return self.item_slot.op(words)
        if kind in startup_root_step.OPS:
            return self.root_step.op(kind, words)
        if kind == 'rroot':
            o.o.write(startup_scene.MAKE, struct.pack('<6I', self.heap, 0, 0, 0, 0, 0))
            o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, self._tm(), PARAM))
            got, made = self._in_heap(lambda: o.call(MAKE_ROOT, [startup_scene.CTX]))
            o.bl = block_compare.blocks_line(o.o, self.watch, made)
            self.root_tasks.append(got)
            self.root = len(self.root_tasks) - 1
            return '%x' % got, [], False
        if kind == 'rosel':
            self.root = int(words[0], 16)
            return '-', [], False
        if kind == 'ros':
            slot, a = int(words[0], 16), int(words[1], 16) if len(words) > 1 else 0
            t = self.root_tasks[self.root]
            got = o.call(o.u32(o.u32(t) + slot), [t, a])
            mt = o.u32(o.u32(FRAMEWORK) + 0x20)
            return ';'.join(['%x' % got if slot == 0x50 else '-'] +
                            [self._node(r + at) for r in self.root_tasks for at in (0x6C, 0xBC)] + [self._trees()] +
                            [self._node(mt + at) for at in (0x160, 0x1B0, 0x200, 0x2A0, 0x2F0, 0x340)]), [], False
        if kind == 'ropar':
            if words[0] == 'n':
                o.o.write(startup_scene.MAKE, struct.pack('<6I', self.heap, 0, 0, 0, 0, 0))
                o.o.write(startup_scene.CTX, struct.pack('<3I', startup_scene.MAKE, self._tm(), 0))
                above = o.call(startup_fade.FACTORY_NONE, [startup_scene.CTX], budget=PREPARE_BUDGET)
                o.o.write(OWN_VTABLE, bytes(o.o.read(o.u32(above), 0x80)))
                o.put(OWN_VTABLE + 0x50, RETURN_NULL)
                o.put(above, OWN_VTABLE)
            else:
                above = (self.task if words[0] == 'r' else self.fader if words[0] == 'f' else
                         self.root_tasks[int(words[0], 16)])
            o.call(PUSH_BACK_CHILD, [above + 0x10, self.root_tasks[self.root] + 0x10])
            return '-', [], False
        if kind == 'ropd':
            from unicorn import UC_HOOK_CODE

            def paused(uc, pc, size, user):
                if o.reg(0) == PAUSE_LISTENER:
                    o.calls.append('P%x:%x:%x' % (o.reg(1), o.reg(2), o.u32(o.reg(1) + 0x44)))
            self.fade.hooks.append(o.uc.hook_add(UC_HOOK_CODE, paused, None, NOTHING, NOTHING))
            o.put(PAUSE_LISTENER, PAUSE_LISTENER + 4)
            o.put(PAUSE_LISTENER + 4, NOTHING)
            for at in (0x6C, 0xBC):
                o.put(self.root_tasks[self.root] + at + 0x48, PAUSE_LISTENER)
            return '-', [], False
        if kind == 'ro61':
            o.o.write(self.root_tasks[self.root] + 0x61, bytes([int(words[0], 16) & 0xFF]))
            return '-', [], False
        if kind == 'rbot':   # the bottom screen's viewport as the prepare makes it (0x0014BE68 to 0x0014BEA4)
            def make():
                block = o.call(NEW, [0x4C])
                if not block:
                    return 0
                return o.call(VIEWPORT, [block, o.call(SLOT_TARGET, [o.u32(FRAMEWORK), 9]), 1])

            got, _ = self._in_heap(make)
            o.put(self.task + 0x1B4, got)
            return '%x' % got, [], False
        if kind == 'rvpf':
            v = o.u32(self.task + 0x1B0 + 4 * int(words[0], 16))
            o.o.write(v + 4, struct.pack('<4I', *(int(w, 16) for w in words[1:5])))
            return '-', [], False
        if kind == 'rvp0':
            o.put(self.task + 0x1B0 + 4 * int(words[0], 16), 0)
            return '-', [], False
        if kind == 'rsclr':
            o.put(o.u32(SINGLETON) + START_WORDS[int(words[0], 16)], 0)
            return '-', [], False
        if kind == 'rdpj':
            c = o.u32(o.u32(SINGLETON) + 0x28DC + 8)
            o.o.write(c + 0x68 + 8, struct.pack('<16I', *DPJ_MATRIX))
            o.call(DIRECT_SET, [c + 0x1F4, c + 0x68 + 8, int(words[0], 16)])
            return '%x;%s' % (o.u8(c + 0x1F4 + 4), self._words(c + 0x1F4 + 0x94, 16)), [], False
        if kind == 'rstart':
            t = self.task
            self._in_heap(lambda: o.call(o.u32(o.u32(t) + 0x30), [t], budget=PREPARE_BUDGET))
            return self._start_line(), [], False
        if kind == 'rcfg':
            self.stereo = int(words[0], 16)
            return '-', [], False
        if kind == 'rpskip':
            from unicorn import UC_HOOK_CODE

            def skip(uc, pc, size, user):
                arg = uc.reg_read(o.A.UC_ARM_REG_R1) + 8
                o.calls.append('RP:' + ''.join('%x,%d;' % (o.u32(arg + 0x14 * i), o.u8(arg + 0x14 * i + 0x10))
                                               for i in range(2)))
                uc.reg_write(o.A.UC_ARM_REG_R0, 0)
                uc.reg_write(o.A.UC_ARM_REG_PC, MAKE_RENDER_TASK + 4)
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, skip, None, MAKE_RENDER_TASK, MAKE_RENDER_TASK))
            return '-', [], False
        if kind == 'rroots':
            o.put(ROOT_HEAPS, int(words[0], 16))
            return '-', [], False
        if kind == 'rm1c':
            e = o.u32(ENGINE)
            if e:
                o.put(e + 0x1C, o.u32(FRAMEWORK) if int(words[0], 16) else 0)
            return '-', [], False
        if kind == 'rcull':
            s = o.u32(SINGLETON)
            if s and o.u32(s + 0x28EC):
                o.o.write(o.u32(s + 0x28EC) + 0x8C, bytes([int(words[0], 16) & 0xFF]))
            return '-', [], False
        if kind == 'rsleep':
            n = int(words[0], 16)
            self.watch.clear()
            self.watch.start()
            try:
                o.call(0x00106394, [n & 0xFFFFFFFF, n >> 32])
            finally:
                self.watch.stop()
            pieces = [(a, k) for a, k in SINGLETON_GLOBALS if any(a + i in self.watch.written for i in range(k))]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '-', [], False
        if kind == 'rsing':
            self.tail = int(words[0], 16) if words else 0
            had = o.u32(SINGLETON)
            tm = o.u32(THREAD_MGR)
            old_last = o.u32(tm + 0x14)
            logged = len(o.calls)
            got, made = self._in_heap(lambda: o.call(MAKE_SINGLETON, [0]))
            # the GPU memory blocks' nodes and memory, from the graphics allocator, are the state line's
            gpu = {int(c.split('=')[1], 16) for c in o.calls[logged:] if c.startswith('a') and '=' in c}
            pieces = [b for b in made if b[0] not in gpu]
            s = o.u32(SINGLETON)
            if s and not had:
                t = o.u32(s + 0x28EC)
                if t:   # its stack is its own thread's
                    pieces = [b for b in pieces if b[0] != o.u32(t + 0x80)]
                pieces += [(tm + 0x14, 0xC)]   # the thread manager's list, which the Culling thread joined
                if old_last != tm + 0x14:
                    pieces.append((old_last + 4, 4))
            else:
                pieces = []
            # the globals a case wrote (the Culling thread's wait once its calc has run, the stereo settings once read)
            pieces += [(a, n) for a, n in SINGLETON_GLOBALS if any(a + i in self.watch.written for i in range(n))]
            fw = o.u32(FRAMEWORK)
            if fw and fw + 0x18C in self.watch.written:   # the tail's delegate, given to the framework
                pieces.append((fw + 0x18C, 4))
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, pieces),
                                        self._whole(self._cursors())) if x)
            return '%x' % got, [], False
        if kind == 'rasset':
            if words and int(words[0], 16):
                o.o.write(ASSET, bytes(8))
            had, had_holder = o.u32(ASSET), o.u32(PE_HOLDER)
            got, made = self._in_heap(lambda: o.call(MAKE_ASSET, [0], budget=PREPARE_BUDGET))
            pieces = []
            s, h = o.u32(ASSET), o.u32(PE_HOLDER)
            if s and not had:
                pieces.append((s, 0x7CDC))
                pieces += [(o.u32(s + k), n) for k, n in ASSET_ENVS if o.u32(s + k)]
            if h and not had_holder:
                pieces.append((h, 0x60))
                f = o.u32(h + 0x10)
                if f:
                    pieces.append((f, 0x38))
                    if o.u32(f + 8):
                        pieces.append((o.u32(f + 8), 0x58))
            # the holder is asked for (0x002701E0) only once the singleton's block is had
            pieces += [(a, 8) for a, made in ((ASSET, not had), (PE_HOLDER, not had and not had_holder and s)) if made]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '%x' % got, [], False
        if kind == 'rdata':
            s = o.u32(ASSET)
            blob = bytes.fromhex(words[0])
            at = o.call(NEW_IN, [len(blob), self.heap, 4]) if s and o.u32(s + 0x7CA8) else 0
            if at:
                o.o.write(at, blob)
                o.put(o.u32(s + 0x7CA8) + 0x14, at)
            return '%x' % at, [], False
        if kind == 'rclr':
            s = o.u32(ASSET)
            blob = bytes.fromhex(words[0])
            env = o.u32(s + 0x10) if s else 0
            at = o.call(NEW_IN, [len(blob), self.heap, 4]) if env else 0
            if not at:
                return '0', [], False
            o.o.write(at, blob)
            o.call(BYAML_ITER, [CLR_ITER, at])
            self.watch.start()   # not cleared, as 'renv'
            try:
                o.call(READ_COLORS, [env + 0x380, CLR_ITER])
            finally:
                self.watch.stop()
            pieces = [(s, 0x7CDC)] + [(o.u32(s + k), n) for k, n in ASSET_ENVS if o.u32(s + k)]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '%x' % at, [], False
        if kind == 'rlcut':
            from unicorn import UC_HOOK_CODE

            def skip(uc, pc, size, user):
                o.calls.append('LT:%d' % uc.reg_read(o.A.UC_ARM_REG_R4))
                uc.reg_write(o.A.UC_ARM_REG_PC, LIGHT_NEXT)
            self.hooks.append(o.uc.hook_add(UC_HOOK_CODE, skip, None, LIGHT_LOOP, LIGHT_LOOP))
            return '-', [], False
        if kind == 'rlight':
            if words and int(words[0], 16):
                o.o.write(LIGHT, bytes(8))
            had, had_guard = o.u32(LIGHT), o.u32(ID_GUARD)
            got, made = self._in_heap(lambda: o.call(MAKE_LIGHT, [0], budget=PREPARE_BUDGET))
            s = o.u32(LIGHT)
            pieces = []
            if s and not had:
                pieces.append((s, 0xFAC))
                if o.u32(s + 0x74):
                    pieces.append((o.u32(o.u32(s + 0x74) + 0x10), LIGHT_SIZE))
                if o.u32(s + 0x8C):
                    pieces.append((o.u32(s + 0x8C), LIGHT_ITEMS))
                pieces += self._light_pieces(o, s)
            if not had:
                pieces.append((LIGHT, 8))
            if not had_guard and o.u32(ID_GUARD):
                pieces += [(ID_GUARD, 4), (IDENTITY, 0x30)]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '%x' % got, [], False
        if kind == 'rlword':
            rec = self._light_record(int(words[0], 16))
            o.o.write(rec + int(words[1], 16), o.o.read(rec + int(words[2], 16), 4))
            return '-', [], False
        if kind == 'rlbyte':
            rec = self._light_record(int(words[0], 16))
            o.o.write(rec + int(words[1], 16), bytes([int(words[2], 16)]))
            return '-', [], False
        if kind == 'rlname':
            rec = self._light_record(int(words[0], 16))
            o.o.write(o.u32(rec) + int(words[1], 16), bytes([int(words[2], 16)]))
            return '-', [], False
        if kind == 'rlstate':
            light = o.u32(o.u32(LIGHT) + 0xF9C + 4 * int(words[0], 16))
            o.o.write(light + 0xC, struct.pack('<I', int(words[2], 16)))
            o.o.write(light + 0x71, bytes([int(words[3], 16)]))
            self.watch.start()   # not cleared, as 'renv': the light's bytes stay marked as 'rlight' wrote them
            try:
                o.call(LIGHT_HANDLERS[int(words[1], 16)], [light], budget=PREPARE_BUDGET)
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, self._one_light(o, light))
            return '-', [], False
        if kind == 'rlredo':
            lights = o.u32(o.u32(o.u32(LIGHT) + 0xF9C))   # the light set: the first light's first list's +0x4C
            res = o.u32(lights + 0x4C)

            def redo():
                at = o.call(NEW, [0x74])
                if at:
                    o.call(0x0026FCE8, [at], budget=PREPARE_BUDGET)
                    o.call(0x0026F2F4, [at, res, 0, 0], budget=PREPARE_BUDGET)
                return at
            got, made = self._in_heap(redo)
            pieces = (self._one_light(o, got) + [(0x0070BA40, 8)]) if got else []
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '%x' % got, [], False
        if kind == 'rlblend':
            take, t, dst, src = int(words[0], 16), int(words[1], 16), bytes.fromhex(words[2]), bytes.fromhex(words[3])
            a = o.call(NEW_IN, [0x70, self.heap, 4])
            b = o.call(NEW_IN, [0x70, self.heap, 4])
            o.o.write(a, dst + struct.pack('<I', b))
            o.o.write(b, src)
            self.watch.clear()
            self.watch.start()
            try:
                o.call(0x002FF068, [a, b, take], floats=[t])
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(a, 0x70)])
            return '-', [], False
        if kind == 'rlbuf':
            v = [int(w, 16) for w in words]
            o.o.write(ENV_NAME, struct.pack('<HHHHBBBB', *v))
            had_guard = o.u32(ID_GUARD)

            def lay_out():
                obj = o.call(NEW_IN, [0x6C, self.heap, 4])
                size = o.call(BUF_SIZE, [ENV_NAME])
                block = o.call(TRY_NEW, [size, 0x10])
                self.lbuf = (obj, block, size)
                o.call(BUF_SET_UP, [obj, block, ENV_NAME], budget=PREPARE_BUDGET)
                return '%x,%x' % (size, block)
            got, made = self._in_heap(lay_out)
            obj, block, size = self.lbuf
            pieces = [(obj, 0x6C)] + ([(block, size)] if block else [])
            if not had_guard and o.u32(ID_GUARD):
                pieces += [(ID_GUARD, 4), (IDENTITY, 0x30)]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return got, [], False
        if kind == 'rlent':
            v = [int(w, 16) for w in words]
            obj, block, size = self.lbuf
            e = o.u32(o.u32(obj + 0x64)) + (v[0] << 8) + 0x20 * v[1]
            o.o.write(e, struct.pack('<7IBB', *v[2:]))
            return '-', [], False
        if kind == 'rltab':
            obj, block, size = self.lbuf
            y = o.u32(obj + 0x64)
            o.put(y + 0x48, int(words[0], 16))
            self.watch.clear()
            self.watch.start()
            try:
                o.call(BUF_TABLE, [y], budget=PREPARE_BUDGET)
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, [(block, size)])
            return '-', [], False
        if kind == 'rfset':
            f = o.u32(o.u32(PE_HOLDER) + 0x10)
            if words[0] == '=':
                text_at = MORNING_FOG
            else:
                text_at = ENV_NAME + 8
                o.o.write(text_at, words[0].encode() + b'\0')
            o.o.write(ENV_NAME, struct.pack('<II', 0x006F5988, text_at))
            heap = self.heap if int(words[1], 16) else 0
            if not (len(words) > 2 and int(words[2], 16)):
                o.o.write(f + 0x24, bytes(4))
            self._in_heap(lambda: o.call(SET_UP_FILTER, [f, ENV_NAME, heap], budget=PREPARE_BUDGET))
            o.bl = block_compare.blocks_line(o.o, self.watch, sorted(self._filter_pieces(f)))
            return '-', [], False
        if kind in ('renv', 'rsw'):
            s = o.u32(ASSET)
            text = words[1].encode() if len(words) > 1 else b''
            o.o.write(ENV_NAME, struct.pack('<II', 0x006F5988, ENV_NAME + 8) + text + b'\0')
            self.watch.start()   # not cleared: the marks are every byte written since 'rasset'
            try:
                o.call(READ_ENV if kind == 'renv' else READ_SWITCHES, [s, int(words[0], 16), ENV_NAME],
                       budget=PREPARE_BUDGET)
            finally:
                self.watch.stop()
            pieces = [(s, 0x7CDC)] + [(o.u32(s + k), n) for k, n in ASSET_ENVS if o.u32(s + k)]
            o.bl = block_compare.blocks_line(o.o, self.watch, pieces)
            return '-', [], False
        if kind == 'rreset':
            heap = self.heap if int(words[0], 16) else 0
            self.watch.start()
            try:
                o.call(RESET_HOLDER, [o.u32(HOLDER), heap])
            finally:
                self.watch.stop()
            o.bl = block_compare.blocks_line(o.o, self.watch, self.holder)
            return '-', [], False
        if kind == 'rtab':
            n = int(words[0], 16)
            mgr = o.u32(RENDER_MGR)
            if not mgr:
                return '0', [], False

            def make():
                t = o.call(NEW_IN, [n * 4, 0, 4])
                if t:
                    o.o.write(t, bytes(4 * n))
                    o.put(mgr + 0x14, t)
                    o.put(mgr + 0x10, n)
                return t

            got, _ = self._in_heap(make)
            return '%x' % got, [], False
        if kind == 'rsym':
            i = int(words[0])
            entries = [w.partition('=') for w in words[1:]]
            table = TABLES[i]
            names, at = b'', []
            for name, _, _ in entries:
                at.append(len(names))   # from the start of the names
                names += name.encode() + b'\0'
            head = struct.pack('<12I', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) + struct.pack('<3I', 0x40, len(entries),
                                                                                           NAMES_AT)
            body = b''.join(struct.pack('<2I', off, int(w, 16)) for off, (_, _, w) in zip(at, entries))
            o.o.write(table, (head + b'\0' * 4 + body).ljust(NAMES_AT, b'\0') + names + b'\0')
            o.o.write(SYMS, struct.pack('<6I', 0, 1, 0, 0, TABLES[0], TABLES[1]))
            o.o.write(UNIFORM + 0x24, struct.pack('<I', SYMS))
            return '-', [], False
        if kind == 'runi' and len(words) > 1:   # for shader s of the manager's default shader file: the answer alone
            mgr = o.u32(RENDER_MGR)
            contents = o.u32(o.u32(o.u32(mgr + 0xB0) + 0xC4) + 0x30)
            record = o.u32(o.u32(contents + 0x18) + 4 * int(words[1], 16))
            got, _ = self._in_heap(lambda: o.call(RECORD, [mgr, int(words[0], 16), record, 0]))
            return '%x' % (1 if got else 0), [], False
        if kind == 'runi':
            mgr = o.u32(RENDER_MGR)
            got, made = self._in_heap(lambda: o.call(RECORD, [mgr, int(words[0], 16), UNIFORM, 0]))
            table = o.u32(mgr + 0x14)
            o.bl = ' '.join(x for x in (block_compare.blocks_line(o.o, self.watch, made),
                                        self._whole([(table, 4 * o.u32(mgr + 0x10))] if table else [])) if x)
            return '%x' % (1 if got else 0), [], False
        if kind == 'rfind':
            t, k, name = int(words[0], 16), int(words[1], 16), words[2]
            o.o.write(SLOT, struct.pack('<4BI', t, k, 0xFF, 0xFF, 0))
            o.o.write(SLOT + 0x10, name.encode() + b'\0')
            got = o.call(FIND, [SYMS, SLOT, SLOT + 0x10])
            b = o.o.read(SLOT, 4)
            p = o.u32(SLOT + 4)
            table = TABLES[1] if t == 1 else TABLES[0]
            return '%x,%x,%x,%x' % (got & 0xFF, b[2], b[3], p - table if p else 0xFFFFFFFF), [], False
        return '-', [], False
