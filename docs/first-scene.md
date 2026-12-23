# The first scene: what the game checks in a save, asks, and deletes

Written 2026-12-22, at d6e5d3e2 (ALBW-305), as a survey. All five pieces of the list below are ported since (ALBW-299, ALBW-308,
ALBW-416), but for what "What is left" names. The scene is "TaskFileFormatCheck"
(constructor `0x0037B310`, vtable `0x006E5B40`); docs/render-task.md, "The first scene", has how it is made and its
table of states. docs/saves.md has the files' format and the Save thread that reads and writes them.
docs/file-select.md has the scene it goes on to.

"Ran" below means seen in the original, in the test harness, with saves made up for it. "Read" means read in the code
and never seen running.

## In short

- **The scene checks no file itself.** It asks for the save data to be opened (`0x004C36DC`), and the Save thread checks
  the files behind it. The scene only looks at one status word.
- **The game deletes and rewrites saves without asking.** One file missing, too short or unreadable, the common file
  damaged or of a wrong version, or a slot damaged in its first part, and all four files are deleted and made again,
  blank: the two good slots go with the bad one. The player sees no message.
- **It can format the whole save archive without asking**, when the archive's own description can't be read or isn't
  what the game made. Any failure of that one call does it.
- **The questions the scene is named for come only when the player holds A, B, X and Y** as it starts. That is a hidden
  "delete all save data", asked twice. Damage never brings it up.

## What happens to each kind of save

All of these ran. The scene stayed in Wait, showed no message of its own, and left in calc 182, as with a good save.
(The runs with a failing read, write, open, mount or format were stopped at calc 30, long after the files were dealt
with, or at the fatal error.) The files are dealt with in calc 2.

| The save | What the game does | The files after |
|---|---|---|
| no save, archive not formatted | formats, opens, makes a new save | all four made |
| archive formatted, no files | makes a new save | all four made |
| good | loads it | untouched |
| `SaveCommon.bin`: wrong checksum; version 3 with a right checksum; short (0x100 bytes); missing; can't be opened; can't be read | a new save | **all four deleted and made again**, or made if missing |
| `SaveCommon.bin` too long (0x210 bytes) | loads it; the extra bytes land in the slots' flag words after it (+0x4DD8) | untouched |
| slot 0, 1 or 2: first part's checksum wrong | a new save | **all four deleted and made again** |
| slot 1: short (0x1600 bytes); missing; can't be read | a new save | **all four deleted and made again**, or made if missing |
| slot 1: second or third part's checksum wrong | loads it, that part put back to empty in memory | untouched |
| slot 1: its last 4 bytes changed, or too long (0x1700 bytes) | loads it as good | untouched |
| all four damaged | a new save | **all four deleted and made again** |
| the archive's description can't be read (a media error, or "not formatted" when it is) | **formats** over good files, makes a new save | **all four gone, blank ones made** |
| the archive says 3 files, or no duplicate data | the same | the same |
| opening it fails once with description 0x154 or 0x187 | the same | the same |
| opening it fails with a media error | fatal error (`0x0010AC24`) | untouched |
| the format fails once | tries again at once, and goes on when it works | a new save |

A new save that itself goes wrong, started by a damaged slot:

| What fails | What the game does | The files after |
|---|---|---|
| every write | goes on as if it had worked, and commits | **the good files are gone; blank ones, whose data was never written, stand in their place** |
| every delete | writes over the old files | all four blank |
| every create, with a media error | opens each file as it is and writes over it | all four blank |
| the create of one slot, once, with description 0x187 | leaves that file out, writes the rest | that slot's old file stays; the other three are blank. In memory all three slots are new |
| the commit, with a code the game accepts (0x78) | goes on | untouched on the card, blank in memory |
| the commit, with a media error | fatal error | untouched |

The commit is what makes any of it last: the files above are what the last commit left. The harness's archive forgets
everything not committed, as docs/saves.md assumes the console does.

## What is checked, and where

1. **The scene's enter** (`0x0037AED4`) calls `0x004C36DC` with the Save thread (the engine's +0x112C). On its first
   call it asks the archive for its description (`0x003C7DEC`). Any failure, or anything but 4 files, 1 directory and
   duplicate data, sets the status word (the save data's +0x9C0) to 2; else to 3 (`0x004C3750` to `0x004C378C`).
2. **Each frame** `0x004C4110`, called from `0x0014AC44`, turns the status into work for the Save thread:

   | Status | What it asks for | Then |
   |---|---|---|
   | 2 | format (`0x0025D3D8`) | 5 |
   | 3 | open (`0x0025D328`) | 5 |
   | 4 | load (`0x0025D430`) | 5 |
   | 6 | nothing: the thread is done | 1, with +0x9B9 (opened) set and +0x9BA cleared |
   | 7 | write a slot (`0x0025D380`) | 9 |
   | 8 | write the common file (`0x0025C464`) | 9 |
   | 10 | nothing: a write is done | 1, the slot's three flag bits cleared |

   5 and 9 mean "busy". 0 and 1 mean "nothing to do". Statuses 2, 3 and 6 ran; no start reaches 4, 7, 8 and 10, which
   ran only set by hand (`startup_save_open`, docs/saves.md, "The status").
3. **The Save thread** formats, opens and loads in one go. The load (`0x0025C9CC`) wants `SaveCommon.bin` 0x200 bytes
   long with a right CRC-32 at +0x1FC and 4 in its first word, then each `Save_N.bin` 0x1604 bytes long with a right
   CRC-32 at +0xDFC. The first check that fails ends the load and starts a new save (`0x0025CF08`). There is no magic
   word.

A new save sets the save data's +0x9B8 (`0x0025D2E4`), which could have told the player. A search of the binary for a
byte load at that offset found none, so nothing seen reads it; a load with the offset in a register was not searched
for. The next scene clears it (`0x004C36F8`, called from `0x0029D950`).

That same call by the next scene asks for the load again (status 4) if +0x9BA is set and nothing is running. The flag is
set from a new save's start until its end is seen, and it was clear by then in every run, so this never happened.

## The scene, state by state

Every handler ran except where noted. A message is named by its label in the message file "Common".

| State | What it shows | What moves it on |
|---|---|---|
| Wait | nothing | Its enter goes to Preparing if the status is above 1 (`0x0037B080`); at the start it is 0. For its first six frames (+0xBC counts them) it looks for A, B, X and Y all held (0x1B at the input singleton's +0x5DC): then Ask. After that it asks for the next scene each frame |
| Preparing | `cmn_fileselect_preparing`, and the save icon | the status is 1 or less and the message is done: Prepared |
| Prepared | `cmn_fileselect_initialized` | the player presses A: the next scene |
| Ask | `cmn_fileformat_ask`, with two answers | first answer: Confirm. Second: the next scene |
| Confirm | `cmn_fileformat_confirm`, with two answers | first answer: back to Ask. Second: DeleteStart |
| DeleteStart | `cmn_fileformat_formatting`, and the save icon | the status is 1 or less: `0x004C4218` closes the archive if it is open and sets the status to 2, then Deleting |
| Deleting | the same | the status is 1 or less: Deleted |
| Deleted | the save icon goes | it is gone: DeleteEnd |
| DeleteEnd | `cmn_fileformat_formatted` | the message is done: the next scene |

**Preparing and Prepared never came up by themselves.** They need a status above 1 at the scene's prepare, and no run
had one. They ran only with the status forced to 5 there. The scene is asked for in one place only (`0x0014ADB4`, from
the root task's enter `0x004ECA20`), before anything touches the save data.

**The buttons.** Held in calc 6 only, they bring the question; in calc 7 only, or from calc 8 on, they don't; A, B and X
without Y don't either. In play that is about a tenth of a second, so they must be held already as the scene starts.

**The answers.** The cursor starts on the first answer both times. A takes the answer it is on. So pressing A alone goes
from the first question to the second and back, for as long as one likes, and deletes nothing. Deleting takes A, then
down and A. On the first question B moves to the second answer, and B again takes it: out, nothing deleted. On the
second question B does nothing: its last answer carries a tag (16 of group 1) that says B may not choose it, and that answer
is the one that deletes.

| Path (a good save) | What happens to the files |
|---|---|
| first question, second answer | untouched; the scene ends |
| second question, first answer | untouched; the first question again |
| second question, second answer | the archive is formatted, all four files with it, then a new save is made and committed: all four blank |
| the same, the format failing once | tried again, the same end |

**The question doesn't protect a damaged save.** Status work runs behind it from the scene's first frame. With slot 1
damaged and the four buttons held, all four files had been replaced in calc 2, while the first question was not yet on
the screen (it appears in calc 137). Answering "no" then saved nothing.

**The next scene** is asked for through `0x0014ABEC` and `0x0014AA1C` (factory `0x00688340`, the title and file select: docs/title-scene.md). In the good
run it was asked from calc 7 on and refused 144 times, for want of a free fader (`0x0014A354` answers none until calc
151; the opening fade is still running). So the wait before the title is the fade, not the save.

While the scene lives, the engine's +0x25 is 1, which turns the soft reset off (`0x0014AC44`).

## How it was measured

The original in the test harness, as in the start-up's other surveys: every static initializer run first (1,230, none
failed), then the game's own start, and its main loop until three frames after the scene's exit or a set frame. The
files' bytes and the three slots in memory were compared before and after.

The saves were built from the format in docs/saves.md: checksums right, a few marks to tell the slots apart, then one
thing broken in each run. No real save was used.

These answers were made up, so they are **stand-ins, not the console's**:

| Stand-in | Where | Answer |
|---|---|---|
| the save archive | `0x003C7DEC` (description), `0x003C7BAC` (open), `0x003C7C84` (format), `0x003C7C28` (commit), `0x00102130` (close), `0x003C7D28`, `0x003C8874`, `0x003C89CC`, `0x003C8A48`, `0x003C8BA4`, `0x003C8BD8`, `0x003C9BCC`, `0x003C9C94`, `0x003C9D1C`, `0x003C9DCC` (files) | an archive in memory that keeps what was committed, with failures put in where a run asks for them |
| the shared page `0x1FF81000` | mapped | zeros |
| the vblank wait | `0x003E336C` | both screens' counts up by one and a wait of 16.715 ms; 1 ms from `0x006017F0` |
| the GPU service's functions | `0x003E31E4` to `0x003E3F10` | 0 |
| services and other kernel calls the harness does not know | | success |
| getting an applet ready | `0x00108CDC` | 0 |
| StreetPass's box emptied after a format | `0x00152220` | 0 |
| music and sounds | `0x004EB6BC`, `0x0025B57C`, `0x0019A4D4`, `0x00587F74`, `0x00587BE0` | 0, 1, 0, 1 and 0 |

Code was counted by a hook on every block, inside the scene's prepare, enter, per-frame step and exit, the status step
`0x004C4110`, and the virtual functions of the scene's message window and its buttons. What that code calls directly but
never ran was followed through the inventory, with its `falls_into`.

## What ALBW-299 needs

The scene's own handlers and slots are small (1,416 bytes). What they stand on is not: **212 functions, 35,132 bytes**
that are not ported at d6e5d3e2 and that no other story has. 188 of them, 30,396 bytes, ran; 24, 4,736 bytes, are read
only.

In porting order, each 8 KB (8,192 bytes) or less:

| Piece | Bytes | Functions | Ran | What | For players | The test that reaches it |
|---|---|---|---|---|---|---|
| 1 | 8,104 | 50 | 7,812 | the scene's four slots and Wait; the status word and what it asks of the Save thread; the request for the next scene; the StreetPass object the prepare makes (`0x0029FAB4`) | the save is opened, checked and loaded, and the game goes on to the title | `startup_first_scene`, on from its stop at `0x0025D9A0`: a good save, none, and each damaged one, with `startup_save_thread`'s scripted archive; the files, the save data and the task compared after each frame. An op that sets the status word, for 4, 7, 8 and 10 |
| 2 | 8,176 | 20 | 8,176 | the message window is made (`0x002DF790`, `0x004B9930`, `0x00488234`, `0x00441330`), with its four buttons (`0x00425D24`) | nothing to see yet: the scene makes its message box and hides it | the same door, through the prepare: the window's blocks compared. With 1 and 2 the scene runs whole for every save in the first table |
| 3 | 8,112 | 23 | 4,220 | the message itself: read with its tags and written out letter by letter (`0x001788EC`, `0x00179BC4`, `0x0017A190`) | the words of a message appear at the game's pace | an op on the window with the game's own messages, by label, each frame's text compared; the tags no message here has need others from the player's message files |
| 4 | 8,116 | 85 | 7,564 | the window's states and its buttons: opening, waiting, the cursor, the choice, closing | the box opens, the cursor moves, A and B answer | an op on the window with scripted buttons: each answer, by A, down and A, and B |
| 5 | 2,624 | 34 | 2,624 | the other eight states, the labels' shows (`0x002DF710` to `0x002DFABC`), the save icon, and the delete (`0x004C4218`) | hold A, B, X and Y at the start to delete all save data, asked twice | `startup_first_scene` with the four buttons held: each path in the table of answers, the archive compared; the two Preparing states with the status word set |

**Pieces 1 and 2 are all a normal start needs**, whatever state the save is in, but for two small functions of piece 4,
`0x0023248C` and `0x004B98C8` (216 bytes), which the hidden window runs from calc 137 on. They are ported with piece 2. Pieces 3 to 5 matter only with
the four buttons held (and to later message boxes, if they use this window: not checked).

### What it needs from other stories

The runs reached these too. They are left out above, and the scene does not run whole without them:

| What | Size | Story |
|---|---|---|
| layouts built, stepped and drawn, text boxes, and the start-up's frame | 147 functions, 37,226 bytes ran | ported, not on main yet: ALBW-275, 283, 284, 285, 292, 295, 296, 302 and the start-up's stories |
| the rest of the interface object's tree (`0x00166C20`, `0x001673D0`, `0x001677CC`) | 8 functions, 4,680 bytes ran; 6, 1,120 read | ALBW-283; `0x001673D0` runs on from `0x0016739C` |
| a message found by its label (`0x005826A4`) and the text searcher (`0x00167E48`) | 10, 1,836 ran; 2, 160 read | ported on ALBW-289 (docs/messages.md, docs/text.md). The scene's messages and the StreetPass object use the first directly |
| the rest of how layouts step each frame | 25, 5,316 ran; 2, 140 read | ALBW-302 |
| the rest of how text is drawn | 9, 3,252 ran; 3, 472 read | ALBW-297 |
| layout functions no list names | 9, 1,300 ran; 3, 1,412 read | none yet: `0x002325F8`, `0x00401160`, `0x00401E14`, `0x00402110`, `0x00405024`, `0x004371D8`, `0x005036A0`, `0x0051E5AC`, `0x0053AB58`, `0x0056921C`. Built or drawn by this window's layout; ask the layout stories |
| music for the next scene (`0x004EB6BC`) and the buttons' sounds (`0x00587BE0`) | read under the stand-ins: 36 functions, 5,348 bytes with both | ported on ALBW-324 (docs/sound.md, "A scene change", "The buttons' sounds"): the game's own part is 12 functions, 2,044 bytes |
| getting an applet ready (`0x00108CDC`) | read under the stand-in: 10, 1,196 | a platform call: ours leaves it out, a PC having no applets (docs/fixes.md) |
| three partial rows of the task system (`0x00490A18`, `0x0049FB60`, `0x0049FBC4`) | 356 bytes | partial in docs/ported.tsv |

And one the runs here missed: when the scene formats the archive with a StreetPass object made, as its prepare always
has, Save then opens, empties and closes the StreetPass box (`0x00152220`, from `0x0025C2E8`; docs/streetpass.md, section 7).

Also left out: the C runtime (`0x00100118`, `0x0010E74C` and the like), the menus' input step `0x00520B48` (ALBW-278's
K3), and the state machines' optional log (`0x0010BEB4` and what it calls), which needs an object at the machine's +0x10
that none had here.

## The questions

src/game/common/scene_tasks.cpp has the scene's states, message_window.cpp the window, message_text.cpp the writer. The scene asks
the messages' object (`0x00714248`) for each message by its label and looks at two things each frame: whether the window
has ended (its base in EndMsg) and which answer was taken.

### The message itself

`MessageText`, at the window's +0x74, with four more under it for the answers. A message comes as its text, its bytes and its
file (`0x005826A4`).

- **Read once for its tags** (`0x00178F40`) before anything is copied. A tag is 0x0E, a group, a number, the bytes of its
  parameters and those. Group 1's say how the message behaves:

  | Tag | What it does |
  |---|---|
  | 5 | a number: its own, or one of the four the caller gives (+0x60), with two to five digits at the least; then a word for one or many |
  | 6 | its answers: that many, the messages after this one in the file; all but the last are marked as not given by B |
  | 7 | how many frames it stays when it is all written, then goes on by itself |
  | 14 | the message ends without its end showing: the last letter waits |
  | 15 | the window's animation "Action" is played as it starts |
  | 16 | as an answer: B may not choose it |

  Group 0's tag 2 is the size of the letters: one larger than usual puts the text at the top of the box with no room between lines.
- **Copied in pieces** (`0x001787B4`): 0x200 bytes at most, cut back to a newline. Tags that stand for a word are put in their
  place (`0x00178DB0`, `0x00179BC4`), the others taken out.
- **Written a letter each four frames, two in this window** (`0x0017A190`), a page of three lines at a time. A letter sounds
  "SE_S_TALK_CHAR", the end of a page another sound, when the window is of a kind that has a name plate.
- **Hurried** (`0x00178B5C`) by A, by B or by touching the screen anywhere: the whole page at once.

The text box is given the letters written so far each frame, trailing newlines left out (`0x00524708`), which makes it lay the
text out again (`0x0012F464`).

### The window

Two machines run in it. The base's says where the message is, the window's own what the buttons do:

| Base | What happens | Then |
|---|---|---|
| 1 RunMsg | the text is written; not while a fader is at work (`0x00520B48`) | with answers WaitChoice, else WaitNext |
| 2 WaitNext | the arrow shows, unless the message has a time to stay; A, B or a touch takes it away | the next page, or EndMsg |
| 3 WaitChoice | the cursor; an answer taken | EndMsg |
| 4 EndMsg | nothing: the scene sees it | a new message (`0x0044121C`) starts it again |
| 5 Reset | the buttons of the message before go | RunMsg |

| The window's | What happens | Then |
|---|---|---|
| 1 WriteMsg | nothing | |
| 2 BtnIn | the buttons come in, by an animation for two, three or four | BtnWait |
| 3 BtnWait | 20 frames | Branch |
| 4 Branch | the buttons can be pressed | |
| 5 BtnOut | the same animation backward | WriteMsg |

Up and down go round. With no answer under the cursor any of A, B, up and down puts it on the first. A is the button's own:
it plays its decision and is "taken" when that is over.

The window goes on the stack of open menus as it shows (`0x0016656C`) and hears the buttons only while it is on top. As it comes in the
music is lowered to 0.4 over 15 frames (`0x004EC690`) and raised again as it goes (`0x004EC8E8`), except in the rooms of the kinds
that `0x004B083C` names.

The save's icon has a machine of its own (+0x160): it comes in, turns for as many rounds as it was given (0: until told), is
waited for until its animation passes its start, and goes.

### A message's further pages

A page waited at is taken by A (`0x00440E6C` calls `0x00429FCC`); one with a time to stay (tag 7) goes by itself, by the same
steps inside `0x0017A190`. The page written is cut off the front of the text (`0x00179664`), and more of the message is read in
behind what is left (`0x001787B4`) when that is at most 0x160 bytes or holds fewer newlines than two pages. Reading a piece goes
over the whole buffer's tags again, so a name's tag that stayed because it ended the text would be expanded once more.

### The words

A tag of group 1 is cut out of the text and what it stands for put there (`0x00179BC4`); a number's (tag 5) is cut as it is put.

| Group, number | What is put | From |
|---|---|---|
| 1, 0 | the player's name, at most ten letters; "Link" for an empty one or with no slot current | the current save slot's +0xD60 (`0x00584084`) |
| 1, 1 | the console's user name; "?" when the byte at +0x16 of it is set | the engine singleton's copy, +0x1098 |
| 1, 2 and 3 | a StreetPass player's name and user name; "PLAYERNAME" and "USERNAME" for an empty one, "?" with no Shadow Link | +0x10 and +0x28 of the record at +0x51C of the manager in play (`0x005847EC`, `0x005847C0`) |
| 1, 4 | a text the caller gives, when its size is above 0 | the writer's +0x68 and +0x70 |
| 1, 5 | a number with two to five digits at the least; then, when the number is the caller's, a word for one or many | the tag, or the writer's +0x60; the word below |
| 1, 9 | the bits set in two words, 50 at the most | the manager in play's +0x56C and +0x570 (`0x00584438`) |
| 1, 10 | a byte with a sign | +7 of the same record (`0x005847DC`) |
| 1, 11 | a half-word with a sign | +0x10 of what the manager in play's +0x5B0 points at (`0x005844EC`) |
| 2, 0 | a character's name | the message file "NPCName" (`0x0017988C`) |
| 2, 1 and 2 | a place's and an item's name, with or without a capital | "LocationName", "LocationNameUpper", "ItemName", "ItemNameUpper" |

With no StreetPass manager in play, the tags 2, 3, 9, 10 and 11 put nothing. Numbers 9 to 11 go through the writing of a number, so
one below 0 is taken as "the caller's first number" and that is written instead.

A group 2 tag's parameters are which name (a byte), whether it is colored and whether it starts with a capital. A colored one gets
the texts "sys_coloring_start" and "sys_coloring_end" of the file "System" around it. In an answer's text a group 2 tag is not cut:
the name goes after it.

The word that goes with a number (`0x00179190`) is of three kinds, rupees, seconds and minutes, each a label of "System"
("sys_unit_rupee_singular", "sys_unit_rupee_plural" and so on). One takes the singular. None (0, and -32768, which stays below 0
when its sign is taken off) takes the singular for the language bytes 0 and 3 (French) and the plural for any other.

### What is left

The three other scenes' makers (`0x00688254`, `0x00688308`, `0x00688378`) stop the program at their address.

`startup_question` runs the scene after the game's whole start, with the four buttons held, and compares every frame's
calls, the window, the save data and the files: yes, no, out by B, both yes, the format failing once and slow, a damaged
slot, and no save. `startup_question_window` runs the window and the writer on made-up messages and states, windows of the
other kinds, and each sound. `startup_message_words` does the same for the further pages and each word, and
`startup_message_files_english`, `_french` and `_spanish` write every message of the player's own message files with the
writer alone, a letter every frame and each page taken as A takes it, comparing the writer after every frame.

## The scene goes

The next scene's fader covers the screen in 30 steps. On the one after them the task manager ends the first scene (`0x0049D774`):

1. The scene's exit (`0x0025D92C`): the effects cleared, the resource root's scene slot closed with its three heaps.
2. Its heap destroyed, which destroys what was made in it, each through its disposer: the StreetPass object
   (`0x0029FB90`), its receiver (`0x00152CB4`) with the message box closed if it is open (`0x003D0E10`), the receiver's
   thread (`0x00297A7C`), the messages (`0x002DF8FC`) and their window (`0x0044191C`).
3. The window leaves two lists as it goes: the open menus (`0x00166620`; the menu left on top starts over if the one that went was on
   top) and the interface's nodes (`0x0012ED38`). Every node of the interface does.

The heap goes back whole to the one it was made in, and both singletons' words are null. The title is made on the next
frame. It makes a StreetPass object of its own. `startup_scene_change` compares every heap, list and tree across the change, up to the
title's first frames.

## Not checked

- A real save, or a real console: how its archive fails, and whether a failing read of the description happens in
  practice.
- Two or more things wrong at once, beyond "all four damaged"; slots 0 and 2 short, missing or unreadable (only slot 1).
- What the messages look like. Drawing was run, not looked at, and the sounds were answered for.
- The touch screen on an answer: the answers were given with buttons only. A touch anywhere, which hurries the text, was run.
- Who else sets the status word to 4, 7, 8 and 10, and who else uses the message window.
- What the messages of the other files look like in their windows: the writer alone was run on them.
- Calls through pointers in the 24 functions that never ran.

## The functions

"Seen": `start` ran with no buttons held; `question` ran only with the four buttons held; `forced` ran only with the
status forced; `read` never ran. "From" is one caller.

| piece | address | bytes | seen | from |
|---|---|---|---|---|
| 1 | 00102A2C | 32 | start | 002DF3F0 |
| 1 | 00105820 | 44 | start | 002DF3F0 |
| 1 | 001339A4 | 728 | start | 001E1750 |
| 1 | 00133C7C | 184 | start | 0025D92C |
| 1 | 0014A70C | 28 | start | 0025D92C |
| 1 | 0014A814 | 28 | start | 0025D92C |
| 1 | 0014A980 | 12 | start | 0037AED4 |
| 1 | 0014AA1C | 464 | start | 0014ABEC |
| 1 | 0014ABEC | 48 | start | 0037AE48 |
| 1 | 0014B188 | 40 | start | 0025D9A0 |
| 1 | 0014CEA4 | 64 | start | 0025D92C |
| 1 | 00152B6C | 328 | start | 0029FAB4 |
| 1 | 0019AA9C | 96 | read | 0014AA1C |
| 1 | 0019CE50 | 160 | start | 0029FAB4 |
| 1 | 001E0C5C | 596 | start | 001E1750 |
| 1 | 001E0EF8 | 8 | start | 0025D92C |
| 1 | 001E0F00 | 320 | start | 001E1750 |
| 1 | 001E1750 | 264 | start | 0025D9A0 |
| 1 | 0025D920 | 12 | read | - |
| 1 | 0025D92C | 104 | start | 0049DA04 |
| 1 | 0025D994 | 12 | start | 0049DA04 |
| 1 | 0025D9A0 | 72 | start | 0049E3C8 |
| 1 | 00297A04 | 120 | start | 00152B6C |
| 1 | 0029FAB4 | 220 | start | 0037AFFC |
| 1 | 002DF3F0 | 40 | start | 0049DA04 |
| 1 | 00328938 | 76 | start | 00152B6C |
| 1 | 00370608 | 168 | start | 0019CE50 |
| 1 | 003706B0 | 164 | start | 003C02E0 |
| 1 | 0037AE48 | 136 | start | 00490BD8 |
| 1 | 0037AED4 | 96 | start | 0049DA04 |
| 1 | 0037AFFC | 88 | start | 0025D9A0 |
| 1 | 0037B080 | 44 | start | 0037AFFC |
| 1 | 0037B2B8 | 88 | start | 0037AE48 |
| 1 | 003C02E0 | 296 | start | 0019CE50 |
| 1 | 003C7DEC | 100 | start | 004C36DC |
| 1 | 003C97F4 | 140 | read | 003C7DEC |
| 1 | 003CEACC | 44 | read | 003D0ECC |
| 1 | 003D0ECC | 216 | start | 004C65A0 |
| 1 | 003F7D70 | 8 | start | 0014CEA4 |
| 1 | 003F7D78 | 552 | start | 003F7D70 |
| 1 | 0048DAB4 | 232 | start | 0049D884 |
| 1 | 0049D884 | 92 | start | 0014AA1C |
| 1 | 0049E254 | 372 | start | 0014AA1C |
| 1 | 0049F734 | 56 | start | 0049E3C8 |
| 1 | 0049F79C | 28 | start | 0014AA1C |
| 1 | 004A1688 | 284 | start | 0014AA1C |
| 1 | 004C36DC | 188 | start | 0037AED4 |
| 1 | 004C4110 | 264 | start | 0014AC44 |
| 1 | 004C65A0 | 24 | start | 00152B6C |
| 1 | 0066777C | 324 | start | 0037AFFC |
| 2 | 00168100 | 228 | start | 00254EFC |
| 2 | 0017A520 | 360 | start | 00441330 |
| 2 | 002313DC | 104 | start | 00254EFC |
| 2 | 00254ECC | 12 | start | 00441330 |
| 2 | 00254EFC | 368 | start | 00441330 |
| 2 | 002C00D4 | 160 | start | 00254EFC |
| 2 | 002C0294 | 48 | start | 00254EFC |
| 2 | 002DF790 | 124 | start | 0037AFFC |
| 2 | 004259EC | 24 | start | 00425BEC |
| 2 | 00425D24 | 1384 | start | 00488234 |
| 2 | 00428AB4 | 12 | start | 00488234 |
| 2 | 00441330 | 1508 | start | 00488234 |
| 2 | 0047353C | 488 | start | 004B9930 |
| 2 | 00487AFC | 260 | start | 00488234 |
| 2 | 00488234 | 2192 | start | 0047353C |
| 2 | 004B948C | 156 | start | 00441330 |
| 2 | 004B9930 | 40 | start | 0037AFFC |
| 2 | 005229AC | 60 | start | 00441330 |
| 2 | 0066C19C | 324 | start | 00425BEC |
| 2 | 0066C748 | 324 | start | 00440CE4 |
| 3 | 001787B4 | 296 | question | 001788EC |
| 3 | 001788DC | 16 | question | 0044121C |
| 3 | 001788EC | 508 | question | 001788DC |
| 3 | 00178AE8 | 108 | read | 00178CD8 |
| 3 | 00178B5C | 380 | read | 00440D04 |
| 3 | 00178CD8 | 128 | read | 0017988C |
| 3 | 00178DB0 | 400 | question | 001788EC |
| 3 | 00178F40 | 452 | question | 001788EC |
| 3 | 00179104 | 140 | read | 0017988C |
| 3 | 00179190 | 844 | read | 00179BC4 |
| 3 | 001794DC | 392 | read | 00179BC4 |
| 3 | 00179664 | 552 | read | 0017A190 |
| 3 | 0017988C | 824 | read | 00178DB0 |
| 3 | 00179BC4 | 1484 | question | 00178DB0 |
| 3 | 0017A190 | 872 | question | 00440C48 |
| 3 | 00429FCC | 152 | read | 00440E6C |
| 3 | 0042A064 | 192 | question | 00178F40 |
| 3 | 00584084 | 204 | read | 00179BC4 |
| 3 | 00584438 | 80 | read | 00179BC4 |
| 3 | 005844EC | 16 | read | 00179BC4 |
| 3 | 005847C0 | 28 | read | 00179BC4 |
| 3 | 005847DC | 16 | read | 00179BC4 |
| 3 | 005847EC | 28 | read | 00179BC4 |
| 4 | 0012C790 | 88 | question | 0012C85C |
| 4 | 0012F464 | 112 | question | 00440D04 |
| 4 | 0016656C | 180 | question | 004878F8 |
| 4 | 00166620 | 204 | question | 004412DC |
| 4 | 001B6B38 | 172 | question | 004412DC |
| 4 | 00231320 | 32 | question | 00487C78 |
| 4 | 00231340 | 132 | question | 00425BEC |
| 4 | 002313C4 | 24 | forced | 0012C85C |
| 4 | 0023248C | 112 | start | 004B98C8 |
| 4 | 00254E18 | 120 | forced | 0012C85C |
| 4 | 00254E90 | 60 | forced | 0012C85C |
| 4 | 00254ED8 | 36 | forced | 0012C85C |
| 4 | 0029733C | 136 | read | 004EC690 |
| 4 | 002C00A8 | 24 | question | 00254ED8 |
| 4 | 0041F7DC | 16 | question | 004B98C8 |
| 4 | 00425954 | 72 | question | 004258DC |
| 4 | 0042599C | 72 | question | 004258DC |
| 4 | 00425A04 | 48 | question | 004258DC |
| 4 | 00425A34 | 240 | question | 00425A04 |
| 4 | 00425B24 | 36 | question | 00425BEC |
| 4 | 00425B48 | 72 | question | 004258DC |
| 4 | 00425B94 | 24 | question | 0066C19C |
| 4 | 00425BAC | 32 | question | 00425B48 |
| 4 | 00425BCC | 32 | question | 00231320 |
| 4 | 00425BEC | 76 | question | 00487C78 |
| 4 | 00425C38 | 144 | question | 00487C78 |
| 4 | 004288B0 | 60 | read | 0048817C |
| 4 | 004288EC | 64 | question | 00440F34 |
| 4 | 0042892C | 28 | read | 0048817C |
| 4 | 00428948 | 32 | question | 0048817C |
| 4 | 00428968 | 12 | question | 0048817C |
| 4 | 00440C18 | 48 | question | 00440C48 |
| 4 | 00440C48 | 120 | question | 00473148 |
| 4 | 00440CC0 | 36 | question | 004878F8 |
| 4 | 00440CE4 | 28 | question | 00473468 |
| 4 | 00440D04 | 304 | question | 00440C48 |
| 4 | 00440E38 | 36 | question | 0012C85C |
| 4 | 00440E6C | 116 | question | 00440C48 |
| 4 | 00440EE8 | 12 | question | 0044121C |
| 4 | 00440F14 | 12 | question | 0066C748 |
| 4 | 00440F20 | 20 | question | 00440E6C |
| 4 | 00440F34 | 156 | question | 00440CE4 |
| 4 | 00440FD0 | 508 | question | 00440C48 |
| 4 | 004411D0 | 36 | question | 00440D04 |
| 4 | 004411F4 | 32 | question | 00440D04 |
| 4 | 0044121C | 92 | question | 002DF80C |
| 4 | 00441278 | 24 | question | 002DF710 |
| 4 | 00441298 | 68 | question | 0012C85C |
| 4 | 004412DC | 84 | question | 00441298 |
| 4 | 00473148 | 800 | question | 0012C85C |
| 4 | 00473468 | 92 | question | 0012C85C |
| 4 | 004877DC | 76 | question | 00473148 |
| 4 | 004878F8 | 56 | question | 0012C85C |
| 4 | 0048798C | 128 | question | 00473148 |
| 4 | 00487A0C | 104 | question | 0012C85C |
| 4 | 00487A74 | 20 | question | 0044121C |
| 4 | 00487A88 | 116 | question | 0012C85C |
| 4 | 00487C00 | 32 | question | 00473148 |
| 4 | 00487C64 | 20 | question | 00440D04 |
| 4 | 00487C78 | 348 | question | 00487C64 |
| 4 | 00487DD4 | 160 | question | 00440C48 |
| 4 | 00487E74 | 60 | question | 00487C00 |
| 4 | 00487EB0 | 40 | question | 00487A74 |
| 4 | 00487EE0 | 36 | question | 00473468 |
| 4 | 00487F04 | 48 | question | 0066C748 |
| 4 | 0048817C | 140 | question | 00440F34 |
| 4 | 004B9660 | 64 | question | 0048817C |
| 4 | 004B96A0 | 80 | question | 00487F04 |
| 4 | 004B98C8 | 104 | start | 0012E048 |
| 4 | 004EC690 | 168 | read | 00473468 |
| 4 | 004EC8E8 | 160 | read | 00487A88 |
| 4 | 00522828 | 124 | question | 0057CB54 |
| 4 | 005228A4 | 56 | question | 00440FD0 |
| 4 | 00524708 | 112 | question | 00440D04 |
| 4 | 00532C78 | 72 | question | 00473148 |
| 4 | 00533078 | 24 | question | 00254E18 |
| 4 | 005438EC | 48 | forced | 00254E18 |
| 4 | 005702A0 | 28 | question | 00487C78 |
| 4 | 00573C24 | 48 | question | 00440FD0 |
| 4 | 00573C5C | 48 | question | 00440FD0 |
| 4 | 0057CB54 | 60 | question | 00440D04 |
| 4 | 0057CB90 | 16 | question | 0044121C |
| 4 | 0057CBA0 | 40 | question | 00440FD0 |
| 4 | 0057CBC8 | 40 | question | 00440FD0 |
| 4 | 0066F3FC | 324 | question | 00473468 |
| 5 | 00102130 | 352 | question | 004C4218 |
| 5 | 0012C718 | 32 | question | 00254E18 |
| 5 | 001B6C2C | 184 | question | 002DF710 |
| 5 | 002DF63C | 60 | question | 0037B124 |
| 5 | 002DF678 | 96 | question | 0037B0AC |
| 5 | 002DF6D8 | 56 | question | 0037B054 |
| 5 | 002DF710 | 128 | question | 0037B2B8 |
| 5 | 002DF80C | 120 | question | 0037B254 |
| 5 | 002DF884 | 120 | question | 0037AF94 |
| 5 | 002DF94C | 120 | question | 0037AF34 |
| 5 | 002DF9C4 | 120 | question | 0037AF34 |
| 5 | 002DFA3C | 128 | forced | 0037B080 |
| 5 | 002DFABC | 120 | forced | 0037B1F4 |
| 5 | 0037AF34 | 96 | question | 0037AE48 |
| 5 | 0037AF94 | 48 | question | 0037AE48 |
| 5 | 0037AFC4 | 56 | question | 0037B2B8 |
| 5 | 0037B054 | 44 | question | 0037AE48 |
| 5 | 0037B0AC | 60 | forced | 0037AE48 |
| 5 | 0037B0E8 | 60 | question | 0037AE48 |
| 5 | 0037B124 | 80 | forced | 0037AE48 |
| 5 | 0037B174 | 76 | question | 0037AE48 |
| 5 | 0037B1C0 | 32 | question | 0037B254 |
| 5 | 0037B1E0 | 16 | question | 0037B054 |
| 5 | 0037B1F4 | 32 | forced | 0037B124 |
| 5 | 0037B214 | 16 | question | 0037AF94 |
| 5 | 0037B224 | 16 | forced | 0037B080 |
| 5 | 0037B234 | 32 | question | 0037AF34 |
| 5 | 0037B254 | 100 | question | 0037AE48 |
| 5 | 00440EF8 | 8 | question | 0037AFC4 |
| 5 | 004734C4 | 84 | question | 0037B124 |
| 5 | 004C4218 | 80 | question | 0037B174 |
| 5 | 005473D0 | 16 | question | 0037AF94 |
| 5 | 005473E0 | 24 | question | 0037B124 |
| 5 | 005473F8 | 12 | question | 0037B254 |
