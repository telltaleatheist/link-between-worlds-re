# The title screen and the file select: what the scene after the first one does

Written 2026-12-22, at a9f0b34b (ALBW-336), as a survey: nothing here is ported unless it says so. The scene is
"TaskFileSelect" (factory `0x00688340`, constructor `0x0029D43C`, 0x158 bytes, vtable `0x006DAA14`). It is the title
screen and the file select in one. The first scene asks for it (docs/first-scene.md), and it asks for "TaskMainGame"
(factory `0x00688254`).

"Ran" means seen in the original, in the test harness, on saves the runs made themselves. "Read" means read in the code
and never seen running. A calc is one step of the game, 1/60 s.

## In short

- **The title and the file select come apart cleanly.** Seven menu screens hang on one object (`0x007142B0`). The
  title's leave as the file select's come. Both can be ported and seen without the room behind them.
- **The room behind is the big part.** It is a real place, loaded by the stage loader and full of working actors: about
  345 KB of what ran and has no story is its actors and the world's own frame. What this scene needs besides is
  about 109 KB, a quarter of it the code that makes and plays any animated model.
- **A title left alone starts the game by itself.** After 53 seconds without a button the scene asks for TaskMainGame at
  a fixed place (kind 8, number 9), with no file chosen. Ran. What is shown there was not looked at.
- **Deleting a file takes three buttons held for three seconds**: X, L and R together. Ran.
- **A new file asks "normal or hard" only once a byte of the common save is set** (+0x4BE0 of the save object). Ran, with
  the byte set by hand.
- **The name is typed on the 3DS's own keyboard**, which we have to replace.

## The scene, state by state

The states sit at +0xBC of the task, the state number at +0xC0; `0x00661C18` changes it.

| state | name in the code | what happens | goes on when | seen |
|---|---|---|---|---|
| 0 | cState_Stanby | nothing | the fader is done (`0x00520A8C`) | ran |
| 1 | cState_TriForce | the title music starts (BGM_TITLE); the 3D logo plays its opening | the logo screen's opening is over (`0x0054743C`), 469 calcs; or a button is pressed (read) | ran |
| 2 | cState_Wait | the title waits; the "press a button" line comes in | any of A, B, X, Y, Start or a touch (mask 0x81B, `0x0029B6CC`) | ran with A and B; the others read |
| 3 | cState_LogoFadeOut | the logo leaves | the logo is gone, 10 calcs | ran |
| 4 | cState_FileSelect | the file select, in the steps below | the main game is asked for | ran |

State 4 has steps of its own, at +0xF0:

| step | what happens | seen |
|---|---|---|
| 0 | the title's screens are sent away and the file select's called (`0x0012C738`) | ran |
| 1 | waits for a file. The room behind follows the file that was opened, not the cursor. When one is chosen its slot becomes the current one (`0x004C38B0`). A file that was never played goes to step 2, a played one straight to 4 | ran, both |
| 2 | the save is written (`0x004C3F88`) | ran |
| 3 | waits for the Save thread | ran |
| 4 | waits until the room behind is at rest, then asks for TaskMainGame (`0x0014AA1C`), with fader 5 for a new file and 0 for a played one | ran, both |
| 5 | nothing more to do | ran |

A file counts as never played while its first two words are 8 and 0 (`0x0054D224`): the kind and number of the place a
new game starts in.

## The seven screens

Each is a menu node with one layout, made in the scene's prepare (`0x0029D1F4`, which calls `0x002DFDA8`). "Needs" says which
half of the scene has to have it.

| at | constructor | layout | on | what it is | needs |
|---|---|---|---|---|---|
| +0x14 | `0x00487038` | `Mn_TitleT` | top | the title's black, and the copyright line | title |
| +0x18 | `0x00489264` | `Mn_TitleLogoT` | top | the logo's flat part; its opening times state 1 | title |
| +0x2C | `0x00486EE8` | `Mn_TitleB` | touch | the backdrop and the "press a button" line | title |
| +0x1C | `0x0045E644` | `Mn_FileSelectT` | top | the file pointed at: its number, rupees, sword, tunic, shield and the place it was saved in, and a notice about the hard mode (below) | file select |
| +0x20 | `0x00475CC4` | `Mn_KeyBoardGuideT` | top | the guide shown while the name is typed | file select |
| +0x24 | `0x0045BB5C` | `Mn_FileSelectB` | touch | the three files and every button and question | file select |
| +0x28 | `0x0045020C` | `Cm_SelectFrame` | touch | the frame around what is selected | file select |

Seen, in calcs after the button: +0x14 is gone at 12, +0x2C at 13 and the logo's +0x18 at 28; +0x1C and +0x24 start to come at
12 and are in place at 13, and the frame, +0x28, at 26. +0x20 comes only just before the keyboard.

Besides the screens, the title has a 3D logo (0x198 bytes, `0x0025FCB4`, at +0xEC) with three states of its own
(cState_Sleep, cState_Playing, cState_Wait), and a camera model at +0xF8. Both are loaded from "World" through
`0x00504D48`. ALBW-319 ported a title logo's coming and going: this scene calls its `0x0012C718` to send the screens
away and nothing else of it.

## The file select, state by state

The screen `Mn_FileSelectB` has 30 states of its own (+0x17C, the number at +0x180), its headline 3 and each of the three
file buttons 17.

| states | what the player sees | seen |
|---|---|---|
| Wait | three files to choose from | ran, by buttons and by touch |
| ButtonDecideToSelected, AnimToSelected | the chosen file opens. An empty slot goes on to ModeSelect when hard mode is open, else to NewSelected; a slot with a name goes to CntSelected | ran |
| ModeSelect, ModeSelected | normal or hard | ran; hard itself chosen only read |
| NewSelected | set a name, start, back. The name button calls the keyboard | ran |
| CntSelected | start, copy, delete, back | ran |
| AnimToWait | back to the three files | ran |
| End | the file is taken; the music stops | ran |
| AnimToDelete, DeleteWait, DeleteCommandDecide, DeleteDecide, Deleting, DeleteFinish, DeleteFinishToWait | delete: X, L and R held for 0xB4 calcs, the slot emptied, the save written, a message | ran |
| DeleteCancel | back from delete | ran |
| StartCopyChoice, CopyChoice, ButtonDecideToStartCopy, StartCopy, CopyWait, CopyDecide, Copying, CopyFinish, EndCopy | copy: where to, are you sure, written, a message | ran |
| CopyCancel | back from copy | ran |
| StartCopyFull, CopyFull, EndCopyFull | no empty slot to copy to | ran |

With one empty slot the copy skips the question where to (`0x00458874`): run in our tests ("Copy").

**What it does to the save.** Starting a new file writes the slot. A copy writes the other slot. A delete makes the slot anew
(`0x004C3824`), writes it, and **also calls the StreetPass service** (`0x001520C4`), which matters to ALBW-335. The name is
at +0xD60 of the slot; an empty one there is what makes a slot "empty" for the copy.

**The words** come from the layouts' own message files (`Mn_FileSelectB`, `Mn_FileSelectT`, `Mn_KeyBoardGuideT`,
`Mn_TitleB`, `Mn_TitleT`), by the text boxes' names, and the headline by one of the labels `HeadLineText_00` to `_09`.
`NewFile_00` names an empty slot and `cmn_initial_playername` (Common) gives the name a new file starts with.

**The keyboard.** The name button sets a request on the input object (`0x0019AC24`); after the frame `0x0032274C` sees it,
hands the screens
to the console's keyboard (`0x0019AAFC`) and takes them back after. The answer is the text and a
cancel mark (+0x7B8). Both answers ran, given by the harness; the keyboard and those two functions' own code did not.

## The list's screen

`Mn_FileSelectB` is ported (`src/game/common/file_select_list.*`): the constructor `0x0045BB5C`, the set-up of its two
state machines `0x0066D614` and their change of state `0x0066D544`. Test: `file_list` (`tests/differential/test_file_select.py`).

The object is 0x238 bytes (vtable `0x006F205C`):

| at | what |
|---|---|
| +0x74 | 11 icons, each its own animation of `Mn_FileSelectB` (the sages' and the emblem's) |
| +0xF8, +0x158 | 6 and 3 more animations |
| +0x140, +0x14C | the headline's coming and its text |
| +0x17C | the screen's state machine, 30 states (table `0x006A5A34`); only Wait has a leaving handler (`0x0045737C`) |
| +0x1A0 | the headline's, 3 states: HeadLineWait, HeadLineOut, HeadLineIn |
| +0x1C4 | OK, Copy, Delete, NormalMode, HardMode, SetName |
| +0x1DC, +0x1E0 | Start, Back |
| +0x1E4 | the three files |
| +0x1F0, +0x200, +0x208 | the headline, "file full" and "delete" texts, each a text of 0x400 bytes linked to its text box |

No state is set when it is made. `startShown` (`0x00456D70`) sets the first ones, when the list is called. The three files' buttons
and the other eight are the real ones. Ported besides: the states Wait, ButtonDecideToSelected, AnimToSelected, NewSelected,
CntSelected, AnimToWait and End, the choice of mode, delete, copy, all of the headline's three, `draw`, `startShown`, `shown` and `hide`.

`0x00576194`, listed under F1 below, is not a change of state: it is the list's type check (its slot +0x00), which C++'s own
type information replaces.

## The file buttons and the frame

Ported in `src/game/common/file_select_button.*`. Tests: `file_button_made`, `file_button_states`, `file_frame`, and `file_list` for
the list with its real file buttons (`tests/differential/test_file_select.py`).

**A file's button** (`0x00474FCC`, 0x104 bytes, vtable `0x006F327C`, layout `Mn_FileSelectBtn`) is made of three things: a node with
14 animations, an input object that says whether a finger is on it, and a second node for what it shows of its file.

| at | what |
|---|---|
| +0x38, +0xC4 | up to 32 other nodes that come and go with the button, and whether they are in now |
| +0xC8 | its state machine, 17 states (table `0x006A5A34`), none with a leaving handler |
| +0xEC | the animation its state plays |
| +0xF8 | which file, 0 to 2 |
| +0xFC | what it shows of its file |
| +0x100 | a file was just copied here, and what the button shows is still the old one |

**What it shows of its file** (`0x0047FE9C`, 0x15C bytes, vtable `0x006F379C`) is a part of the button's own layout, `L_FileStateOne_00`,
with 27 animations: the number, 20 hearts, the hard mode's mark, and the ones for a change. The constructor reads nothing from the
save. `0x0047F9CC` (F7) does that.

The states, by their names in the code. A button "goes on" by itself when its animation has ended; the others wait for the list.
What each looks like is taken from its animations' names, not from a picture.

| state | what the button does | goes on to |
|---|---|---|
| Wait | waits. A finger on it lights it up, puts the frame around it and has the top screen show its file; letting go chooses it; sliding off puts it out | Decide |
| KeyOn | lit up by the buttons instead of a finger | |
| Decide, Selected | flashes, then stays chosen | Selected |
| Cancel | goes back | Wait |
| DeleteDecide | what it shows of its file starts to pulse: "this one?" | |
| DeleteFinish | the file goes, and the hard mode's mark with it; on its eighth frame the button reads the file again | |
| DeleteToWait | goes back | Wait |
| CopyMaster, CopyCancel | the file to copy from; and not after all | Selected (from CopyCancel) |
| CopyChoice, KeyOnCopy | a place to copy to, by finger and by the buttons | CopyChoiced |
| CopyChoiced, CopyDest | that place chosen | CopyDest |
| CopyDecide | what it shows starts to pulse | |
| CopyFinish | the copy appears, with the hard mode's mark if the file has it (+0xD76 of the file); on its eighth frame the button reads the file again | |
| CopyToWait | goes back, first reading the file if CopyFinish was left before its eighth frame | Wait |

**The frame** (`0x0045020C`, 0x80 bytes, vtable `0x006F1CE0`, layout `Cm_SelectFrame`) has three animations: in, out and wait. `0x00450178`
puts it around a pane: the frame's cursor gets the pane's size, and its layout goes where that pane is on the screen.

**Coming in and hiding.** Told to come in (`0x0047F9B0`), a button plays its way in, puts its other nodes under the node it is under
itself, and has what it shows read from its file. Told to hide (`0x001B6D8C`), it takes them out again (`0x004B9528`). A node taken
out is no longer drawn, and its input object no longer hears of a finger. Test: `file_button_others`.

**A stop**: what a button shows read from its file (`0x0047F9CC`). The tests answer it on both sides with a note of what it was given.

## What the top screen shows of a file

Ported in `src/game/common/file_select_info.*`. Tests: `file_info_made`, `file_info_states`, `file_info_shows`, `file_info_parts`
(`tests/differential/test_file_info.py`), on saves the tests make up.

The screen (`0x0045E644`, 0x16C bytes, vtable `0x006F20C0`, layout `Mn_FileSelectT`) shows the file a finger is on. The buttons tell it
which (`0x0045E4AC`), and that a file is gone (`0x0045E5C4`).

**What it reads from the file** (`0x0045DCB0`; offsets from the start of the file's `Save_N.bin`, docs/saves.md):

| shown | from | how |
|---|---|---|
| the file's number | which file it is, and the byte at 0xD76 | 1 to 3, by the message `T_FileNumber_00`, or `T_FileNumber_Hard_00` when the byte is not 0 |
| sword | the byte at 0xC8 | 2, 3, 4 and 5 are the four pictures; more is the fourth; 0 and 1 show no sword |
| tunic | the byte at 0xE7 | 2, 3 and 4 are the three pictures; more is the third; less is the first. There is always one |
| shield | the byte at 0xC9 | 2 and 3 are the two pictures; more is the second; 0 and 1 show no shield |
| rupees | the 16 bits at 0x18E | as they are, by the message `T_Rupee_00`. Nothing here holds them to 9999 |
| the save point's picture | the word at 0x00, the kind of place | the first picture for kinds 0, 2, 4, 9, 10, 11, 12, 18 and 22 and for a file never played (kind 8, number 0); the second for all others |
| the place's name | the text at 0x0C, "file/label" | the message of that name (`0x005823E0`), its tags left out, at most 31 characters. An empty text hides the name; one that names no message leaves the last one shown |

There is no play time on this screen, and no name or hearts: those are on the file's button. An empty file (kind 8, number 0, and no
name at 0xD60) is never shown: the plate goes away.

A place's name is put in its box one character too long: the count of characters includes the 0 at the end. What drawing that 0 does was not checked.

**Its three state machines** (table `0x006A5E3C`; none has a leaving handler):

| machine | state | what happens | goes on to |
|---|---|---|---|
| +0x74, the change of file | Wait | | |
| | ChangeStart | the change's animation starts | ChangeEnd, after 4 frames |
| | ChangeEnd | the file is read, and the animation goes on from its fourth frame | Wait, when it ends |
| +0x98, in and out | OutWait | out of sight | |
| | In | the plate comes in | InWait |
| | InWait | in place | |
| | Out | the plate leaves | OutWait |
| +0xBC, the notice | ScrollWait | the notice fades in and stands still | Scroll, after 160 frames |
| | Scroll | it moves to the left by 1 a frame. Once it has gone its own width, it starts again 32 to the right of where it stood | |
| | ScrollOut | it fades out | ScrollNone |
| | ScrollNone | none is shown | |

Another file pointed at while the plate is in goes through ChangeStart. One pointed at before the change is read (ChangeStart) is just
noted, and is the one read. One pointed at after that (ChangeEnd) is read at once, the animation going back to its fourth frame.
Told the same file again while it is in place, the screen does nothing, even if the plate has left since (`0x0045E4C0`). It starts out with
the first file. Whether that can be seen in play was not checked.

**The notice** about the hard mode comes while the hard mode is open (the byte at 8 of the common save) and none of the three files is in
it (0xD76 of each). It is in the layout twice, the second copy placed behind the first by the width of the text (`0x00569310` measures it),
so that one follows the other.

**Not this screen's**, though the survey below lists them under F6: `0x00569310` (a text box's text measured) and `0x00691454` (the text
writer's part of that) are the text code's, ported with it here. `0x00576338` is the screen's type check, replaced by C++'s own type
information.

## How the list comes in

Ported in `src/game/common/file_select_list.*` and `file_select.cpp`. Tests: `file_way_scene`, `file_way_list` and `file_way_parts`
(`tests/differential/test_file_way.py`).

**What the player sees.** A button is pressed on the title and the logo leaves. Then the title's screens go and the list comes: the
three files come in, the frame goes around the file that was used last, and the headline fades in above them. From then on the
list listens.

**What happens, in order.** When the logo is gone, state 4's step 0 (`0x0012C738`) sends the title's screens away and calls the list
and the top screen's. On the list's own first frame (`0x00456D70`):

1. its machine goes to Wait, where the three files start to listen to a finger;
2. the headline is set to `HeadLineText_00` and starts to come in;
3. the files are told to come in, and the cursor goes to the file used last (+0x04 of the common save);
4. the buttons and the files are put under the list, and the list is put on top of the open menus (`0x0016656C`), which take input again;
5. the texts "file full" and "delete" are read.

Each calc after that the list's machine is stepped first and the headline's second (`0x00456C90`).

**Standing still.** Down and up go around at both ends. With both pressed in one calc, down is done and then up. A opens the file under
the cursor, after its light is on. A finger on a file takes over at once: the buttons are not heard until it slides off, and letting go
opens the file without waiting for the light. If more than one file is touched the last one counts.

**The headline** changes by fading. Told to change while it stands, it fades out, takes the new message and fades in; told while it is
coming in, it takes the new one at once and starts again; on its way out it only remembers the new one. One message,
`HeadLineText_04`, is given two numbers: the file copied and where to.

**A file opens.** The headline becomes `HeadLineText_01`, or `_10` for an empty file when hard mode is open. A file that was
played or named shows its icons: the sages found, or the three emblems as long as no sage is. An empty one shows neither.

**The room behind** follows the file that was opened (+0x214), not the cursor. With none opened it stays.

**A name given to a file** (`0x002939A4`) is cut to ten letters. An empty name changes nothing: the file keeps the one it has.

**The music.** Once the title's music is 600,000 samples in or more (`0x005403CC`; samples as in docs/sound.md, "Where a
stream is"), any step but 4 and 5 changes it to BGM_SELECT over 120 frames (`0x0029CCD4`). At the 32,728 samples a second
of the player's file that is 18.3 seconds. Its loop starts at sample 788,480, so once it has got there it stays past the
limit: whoever comes to the file select later than that hears the music change at once. Not timed on a 3DS.

**The drawing** (`0x0045B450`). Before it draws, the list looks at where the headline's window is. With the window visible and its corner
left of -160, at 0 or right of it, or above 120, nothing of the list is drawn at all.

## From a picked file

Ported in `src/game/common/file_select_list.*`. Tests: `file_open_scene`, `file_open_list_*` and `file_open_parts`
(`tests/differential/test_file_open.py`).

**It opens.** Once the list's animation and the file's own are both over (`0x00459AF0`), a file that was played or has a name shows
start, back, copy and delete. An empty one asks for its name, or first for normal or hard mode when hard mode is open ("The choice of
mode", below).

**The cursor** starts on start for a file with a name, and on the name for a new one. Going to a button (`0x004576CC`) puts the frame around
it and starts its waiting animation, with a sound when a direction button brought it there. In a file with a name each direction has its
own target from each button (table `0x006A5DB0`):

| from | up | down | left | right |
|---|---|---|---|---|
| start | copy | copy | start | start |
| back | start | start | delete | copy |
| copy | start | start | back | delete |
| delete | start | start | copy | back |

In a new file up and down go through name, start and back, around at both ends. With several directions held in one calc each is obeyed in
turn: down, up, right, left.

**Start.** A or a finger presses it. When its animation is over the list goes to End (`0x00457080`): the start sound plays, the music goes
over 15 frames, and the list leaves the open menus. From then on the scene knows which file was taken. A new file is given its name just
before (`0x002939A4`), and its hard mode mark (`0x002937AC`) if that was chosen. The mark is set only while the common save has hard
mode open.

**Back.** B presses it from any button, a finger does too. The buttons leave, the file's button closes, the headline goes back to
`HeadLineText_00` and the frame leaves until the files stand still again (`0x00459BCC`, `0x0045792C`). Then the list listens as it did
before. A name that was typed is dropped: the file gets its "new file" text back and stays empty.

**Copy** and **delete** are below ("Copy", "Delete"). Copy counts the empty files besides this one: with two it asks which, with one it goes
there, with none it says so.

**A new file's name** begins as the game's own, the message `cmn_initial_playername` of "Common" ("?" if it isn't there). Pressing the name brings a guide over the
screen; once the guide stands, the 3DS's keyboard is asked for with the name so far in it. When the keyboard has closed and the name's button
is at rest, the guide goes and the buttons answer again. Canceled, the name stays as it was. Text typed becomes the name at once, but
goes into the file only with start.

**The list hidden** (`0x0045B640`): the files, the six choices, start and back are hidden at once if they aren't yet, all of them are
taken from under the list, the open menus take input again, and the list leaves them if it is on top.

**Stops**, by address: a name put on a file's button (`0x0047FD30`), its "new file" text put there again (`0x0047FE10`), and the keyboard asked
for (`0x0019AC24`). The tests answer all three on both sides, with a name typed, an empty one and a canceled one.

## The choice of mode

Ported in `src/game/common/file_select_list.cpp`. Tests: `file_delete_scene` and `file_delete_list_*`
(`tests/differential/test_file_delete.py`).

An empty file opened while hard mode is open asks first (`0x0045A1E4`): NormalMode, HardMode and back come in, with the cursor on
NormalMode. Down goes from normal to hard to back and around, up the other way. A presses what is under the cursor; B goes to back and
presses it. The list's frame (`0x00458460`) looks at what has been pressed in this order: normal, hard, back.

- **Normal or hard** (`SE_S_DECIDE_S`): the two buttons are sent away (`0x0045A89C`), the headline changes to `HeadLineText_01`, and once
  they are gone the new file asks for its name. Hard also brings the hard mode's mark onto the file's button and remembers it (+0x234);
  the file gets the mark when start is pressed.
- **Back** (`SE_S_BACK`): to the three files.

## Delete

Ported in `src/game/common/file_select_list.cpp` and `src/game/app/save_handout.cpp`. Tests:
`file_delete_scene`, `file_delete_list_*`, `file_delete_parts` (`tests/differential/test_file_delete.py`) and `startup_save_delete`.

| state | what happens | goes on when |
|---|---|---|
| AnimToDelete (`0x0045A570`) | the headline is `HeadLineText_07`; start, copy and delete leave, back stays; three checks, for X, L and R, are put at their beginning | their animations are over |
| DeleteWait (`0x004580FC`) | the cursor is on back | the three have been held for 180 steps, or back is pressed |
| DeleteCommandDecide (`0x0045B384`) | the checks' own "done" animation | it is over |
| DeleteDecide (`0x0045A7A4`) | the headline is `HeadLineText_08`, the file's button pulses | the button's animation is over and the save data can take a delete |
| Deleting (`0x0045969C`) | nothing: the Save thread writes | the save data's status is 0 or 1 again |
| DeleteFinish (`0x0045A808`) | the headline is `HeadLineText_09`, the file goes from its button, OK comes in | OK is pressed |
| DeleteFinishToWait (`0x0045B224`) | the headline is `HeadLineText_00`, what delete showed leaves, the file's button goes back to waiting | every animation is over and the button waits |
| DeleteCancel (`0x0045A6E4`) | back: what the opened file showed returns | then the list is CntSelected again |

**The three held.** Each step, for each of X, L and R in turn: a button pressed now puts its check on; a button held whose check is on
and past its first frame counts, and asks for its sound (`SE_S_FILE_DELETE_X`, the archive's next two ids for L and R) to keep playing;
a button let go takes its check off, when that check was past its first frame. A step in which any of the three does not count sets the
count back to 0. At 180 (`0x004580FC`, compared unsigned, 180 or more) the delete is on, with `SE_S_FILE_DELETE`. So a button held since before the screen
came counts only once it is let go and pressed again. Any other button held makes no difference. A and B are obeyed before the three are
looked at: A presses what is under the cursor (back), B goes to back and presses it, and the count is left as it was in that step. While the
list is not hearing the console's buttons (+0x224), neither A, B nor the three are looked at, and the count stays where it is.

**The delete** (`0x004C3824`) is asked for each step until it is taken: it is refused with no Save thread, before the saves are read, or
while the status is above 1. Then:

1. the slot is made a new game's (`0x00293AE4`). Unless another slot has the same id, StreetPass is told to drop what this file sent
   (`0x001520C4`). A new id is drawn: not 0xDEAD and not another slot's; its old one may come again. The three parts are made new with
   their checksums, the byte at +0x1600 is set, and bit 3 of the slot's word at +0x440C;
2. it is made the current slot, all three parts are marked to be written, the status becomes 7, and +0x9C4 is set, so the common file is
   rewritten without this slot as the last one used.

The Save thread then writes the slot whole (0x1604 bytes in one write) and the common file (docs/saves.md).

**When the write fails.** The list only waits for the status. The Save thread does not look at what its writes give back. If the slot's
file does not open it makes it and opens it again. A commit refused with one of the results it tolerates (descriptions 0x64 to 0xB3) leaves
the thread's work to be run again, but the status goes to "done" all the same, so the screen says the file is deleted. Any other commit
failure is the console's fatal error.

**OK** (`0x00459504`). While the menus are not taking input and OK has not been pressed, they are told to again; A is heard once the
file's button has finished changing. There is no B here.

**A played file with no name** (`0x00320DB0`, run when the file is handed to the game): it is given the name a new file starts with
(`0x005278B4`: the message `cmn_initial_playername`, "Link" with none), ten characters at most.

## Copy

Ported in `src/game/common/file_select_list.cpp` and `src/game/app/save_handout.cpp`. Tests: `file_copy_scene_*`, `file_copy_flow_*`,
`file_copy_list_*`, `file_copy_parts` (`tests/differential/test_file_copy.py`) and `startup_save_copy`.

Only a file with a name has the button. A file with a name is never a place to copy to: an empty one has no name and was never
played. So the game never copies over a file through these screens.

| state | what happens | goes on when |
|---|---|---|
| StartCopyFull (`0x0045A918`) | no empty file: `HeadLineText_02`; what the opened file shows of itself is hidden, start, back, copy and delete leave, OK comes in | the two animations are over |
| CopyFull (`0x00459634`) | the cursor is on OK; there is no B | OK is pressed |
| EndCopyFull (`0x0045A324`) | `HeadLineText_01` | over; then the list is CntSelected again |
| StartCopyChoice (`0x0045AEF0`) | two empty files: `HeadLineText_03`; their buttons move to the panes `N_CopyFileOne_00` and `N_CopyFileTwo_00` and come in; start, copy and delete leave, back stays | the headline and the animation are over |
| CopyChoice (`0x00459E48`) | the cursor is on the first place; it goes up and down between the two places and back | a finger lets go of a place, or A is pressed; B or back leaves |
| ButtonDecideToStartCopy (`0x0045B400`) | after A only: the place lights up | its animation is over |
| StartCopy (`0x0045972C`) | `HeadLineText_04`, given the two files' numbers; OK comes in. After a choice the other place leaves and the chosen one then moves to the first pane; straight from the opened file, the only empty one comes to that pane | the frame is away and the place in place |
| CopyWait (`0x00459668`) | OK or back, left and right between them; the cursor is on OK | one is pressed; B is back |
| CopyDecide (`0x00459ECC`) | `HeadLineText_05`, the place pulses | the save data takes the copy |
| Copying (`0x00458AFC`) | nothing | the status is 0 or 1 and more than 30 steps have gone by |
| CopyFinish (`0x00459F54`) | `HeadLineText_06`; the file copied leaves, the copy appears, OK comes in | OK is pressed |
| EndCopy (`0x00458B00`) | `HeadLineText_00`; the three buttons go back to their own panes | every animation is over and the place's button waits; then the list is Wait |
| CopyCancel (`0x00459CD0`) | back, from CopyChoice or CopyWait: `HeadLineText_01`, the places leave, the buttons go home | then the list is CntSelected again |

**The copy** (`0x004C3798`) is taken in the same cases as a delete ("Delete"). It copies the file's three parts (0xE00 bytes, the
0x600 at +0xE00 with the received Shadow Links, the 0x200 at +0x1400), checksums and all, over the other slot (`0x002937C4`). The
four bytes from +0x1600, in no part, stay as the other slot had them. The copy is made the current slot, all its parts marked to
be written and the status 7, and +0x9C4 set, so the common file is rewritten without it as the last one used. No StreetPass
function is called.

**Its number.** A file's number on the screen is its slot's place, so the copy has another one. The 16 bits at +0x260, the id a
new game draws, are copied with the rest: the two files have the same one, and deleting either then leaves what was waiting to be
sent (docs/streetpass.md).

**Whether the write worked is not looked at**, as with a delete: Copying waits only for the status, and the screen then says the
file is copied ("When the write fails", below). `startup_save_copy` runs the write failing each way.

## To the game

Ported in `TaskFileSelect::fileSelect` (`0x0029CC88`) and the files named below. Tests: `file_start_scene_*` and `file_start_parts`
(`tests/differential/test_file_start.py`).

**The file is taken** (`0x0029CD88`) in the calc that finds the list gone. It is made the current one (`0x004C38B0`), its mark
"never written by the game" (+0x1600) is cleared, and the engine is told where the file is: the kind of place, its number, and
its third word's low half with its sign. Then:

- **A file never played** (a new one, or one only named): the screen goes black with the black fader (5), slowly: 40 calcs out, 2
  held, 90 in.
- **A played file:** the loading fader (0) goes out, with the picture of the place saved in (`0x0043BC3C`).

A fader that can't start, because a fade is on already, is left as it was.

**A new file is written first** (steps 2 and 3). The scene asks for the current slot's write (`0x004C3F88`) until it is taken: not
while the game is closing, without a Save thread or the saves read, or with another of Save's works on (a status over 1). The
slot's checksum is worked out again and stored; only if it changed is the slot marked for writing and the status set to 7. A slot
marked at +0x1600 is left alone and counts as done. Then the scene waits for the status to be 0 or 1. A played file skips both
steps: nothing is written.

**The main game** (step 4) is asked for once the room behind is at rest: the task of the factory at `0x00688254`, with the fader
chosen above (`0x0014AA1C`). As it is taken, a new game's black fader is given quicker times for its way back: 30, 2, 30. The
scene then stays as it is (step 5) while its fader takes it away. As its heap goes, the holder of the screens lets Lyt_Menu's
archive go (`0x002DFC88`, `0x002DFF3C`).

**As a file is made the current one** its slot is handed out (`0x004C3A70`, docs/saves.md). Two parts of that were stops on the
way of a start:

- A played file with no name is given one (`0x00320DB0`; "Delete" above).
- The Shadow Links the file has received are given to StreetPass (`0x0019CDBC`, docs/streetpass.md).

**Where ours stops next:** the main game's task, factory `0x00688254`.

## The other buttons

Ported in `src/game/common/file_select_button.*` over `src/game/common/ui_push_button.*`. Tests: `file_choice_made`,
`file_choice_states`, `file_choice_sound`, and `file_list` for the eight of them in the list.

The list has six **choices** (OK, Copy, Delete, NormalMode, HardMode, SetName: `0x00482360`, vtable `0x006F3B54`), a **start** button
(`0x00482800`, vtable `0x006F3B98`) and a **back** button (`0x00481F98`, vtable `0x006F3B10`). Start and back are the same code twice, so
we have it once. Each is 0xAC bytes and is a part of the list's own layout. All are made from one general button of 0x90 bytes
(`0x0012CE90`, vtable `0x006C632C`), which screens that are not ported use too.

| at | what |
|---|---|
| +0x20, +0x2C | its way in and out |
| +0x38, +0x44 | the touch's light, put out and put on: the same animation held at its start or its end |
| +0x50, +0x5C | lit up, and pressed |
| +0x68 | the state machine, 3 states (table `0x0069C50C`), none with a leaving handler |
| +0x8C | it has been pressed |
| +0x90 | its waiting animation, begun when the list puts the cursor on it |
| +0xA8 | the list chose it with the console's buttons |
| +0xA9, +0xAA | a choice's only: it was pressed in this frame; its animation ended in this frame |

| state | what the button does | goes on to |
|---|---|---|
| Stanby | waits. A finger on it, or the list marking it as the one selected, lights it up | Select |
| Select | lit up. Letting go, or the list's own press, presses it; a finger slid off, or the mark taken away, puts it out | Decide, or Stanby |
| Decide | plays its animation | see below |

**What a press does.** On the frame it is pressed the button stops listening to fingers. When its animation has ended, start and back
go away by themselves. A choice stays: it goes back to Stanby, listens again, and says for one frame that it is over, which is what
the list waits for. Chosen with the console's buttons (+0xA8), a button in Stanby whose light has gone out presses itself.

**The animations' names.** All eight have In, TouchOn, KeyOn, Out, InWait, Wait and OutWait. Pressed, start, back and SetName play
"Decide" and the other choices play "DecideOut". The constructor picks by comparing the part's name with `L_SetName_00`.

**The button's own last step is never reached.** The general button's Decide goes to Stanby and tells the node to go once the animation
has ended (`0x0012CAB8`). These eight look for that end first and never let it run. It is ported all the same, and tested by calling
it by itself.

**Sounds.** A finger just on a waiting button plays `SE_S_SELECT` (`0x00533078`). Lit up and pressed, a button asks only for a sound of its
own (`0x00532F70`; docs/sound.md, "A button's own sound"). The cartridge has none for these layouts, so both are silent here.

**Not these buttons'**, though the survey below lists them under F3: `0x0012F464` is a slot of the game's text box (ported, docs/text.md) and
`0x0042A064` is called by the message text's code; `0x001788DC` gives a message text the message to write and runs on into `0x001788EC`; `0x0051E5AC` and `0x0056956C` are type getters; and
`0x004801E0`, `0x0048032C`, `0x0048034C`, `0x0048039C`, `0x00482D70`, `0x00483064`, `0x004836BC` and `0x00523800` are the states of three other
screens, and none of them ran.

## The room behind

Ported since: docs/title-scene.md, "The room behind", has the states and the pick in full; the tour is below, "The camera's tours".

The part at +0x138 (0xFC bytes, `0x0029C760`) picks the place, asks for it and changes it. Its states: Sleep, Wait, FadeOut,
FadeOut2, Change, PreFileChange, FileChange.

- **At the start** it is the place of the last used file, or Hyrule's room 0x11 for a file never played.
- **On the title** a camera tours it. When the tour ends (3,175 calcs after the fade opens) the scene asks for the main game,
  as above.
- **In the file select** the end of the tour brings another place, drawn at random from one of six short lists, by how
  far the story is, one not shown lately (`0x0029C0B8`). Ran once.
- **When a file is opened** the room changes to that file's place. Ran, with two files never played.

Which flags the place is shown with is ported (docs/stages.md, "The place behind the file select").

### The camera's tours

`src/game/common/file_select_camera.cpp`. The camera (0x98 bytes, at the scene's +0xF4) plays one animation of
`TitleCamera.bch`, which has seven, all going round:

| number in the scene (+0x141) | animation | frames | for which part of the field's map |
|---|---|---|---|
| 0 | Small_Normal | 1,920 | every other part |
| 1 | Large_Normal | 2,760 | 0x13 in the light world; 0, 0x11, 0x1E and 0x22 |
| 2 | Large_Mountain | 2,400 | 2 and 3, in the light world |
| 3 | Small_Ice | 1,920 | 4 |
| 4 | Large_Town | 3,200 | 0xF |
| 5 | Large_Yami | 2,760 | 0x13 in the dark world |
| 6 | Large_Mountain_death | 2,400 | 2 and 3, in the dark world |

- **Started** (`0x0029B9CC`): the stage's first entrance falls in one of the 8 by 8 squares of the field's map, 32 across, and the
  table at `0x0069E0B8` says which part that square is of. The dark world is the room's kind 1. The tour is told from
  the place of the first actor of the kind 0x15B (the field's map) whose +0x564 is 0, or from 0, 0, 0 with none. The camera is held
  (+0x94) until the scene's wait lets it go.
- **What an animation tells** (`0x00122688`): all seven are told the second way of docs/animations.md, "How a camera's
  animation is read", by curves for x and z alone. The height, the turn and the field of view stay the still camera's of
  the same number: the tours slide over the room and never turn.
- **A frame** (`0x00122C78`): the first frame lays a view of one place over the play camera's (docs/stages.md, "The play camera, ported");
  each later one goes on by +0x90 frames (1, or 15 to go by), and moves that view.
- **Let go of** (`0x00122E08`): the view goes, and the animation with it.

An event running at the title (`0x0070A210`) moves what is looked at by its +0x23C8. Nothing here writes those numbers.

## What the one-screen design changes here

Named, not decided.

- **The title** has three layouts over two screens: two on top, and the backdrop with its button line on the touch screen.
- **The file select is on both screens at once.** The list and the buttons are on the touch screen; what is in the chosen
  file, and the room behind, are on the top one.
- **The keyboard** is the console's. Ours has to work from a controller and from a real keyboard, and give the same two
  answers: a text, or cancelled.
- **Delete's X, L and R** are three buttons at once, and the screen shows them by picture.
- **Touch**: every file and button can be touched, so a mouse could do the same.

## The stories proposed

In porting order. Bytes are the original's code. They count functions with no story that ran in a run, and those of the
scene's own classes that did not run. Shared code that already has a story is left out.

| story | what it is | bytes | fns | for players | the test that reaches it | needs |
|---|---|---|---|---|---|---|
| T1 | The scene itself: made, prepared, its five states, and the seven screens' holder | 6,532 | 37 | the title is there after the start-up, takes a button and hands over | the scene run on after the first one, compared calc by calc; the room and the 3D logo answered as stops | the first scene (ported) |
| T2 | The title's three screens | 1,656 | 7 | the title's picture, the copyright line and "press a button" | the same run with the screens' layouts compared | T1 |
| F1 | The file select's screen made | 8,176 | 2 | the three files and every button are there | the scene's prepare, the layout and every part compared | T1 |
| F2 | The three file buttons and the frame | 5,308 | 33 | the files light up, open and close | each button's 17 states forced in turn, then the scene | F1 |
| F3 | The other buttons: start, back, copy, delete, normal and hard | 5,456 | 27 | buttons answer to a press and a touch | the same, by buttons and by touch | F2 |
| F4 (ported) | The screen's own frame, its headline and the way in | 7,304 | 39 | the list comes in and says what to do | the scene from the button to the list | F3 |
| F5 (ported) | Choosing: a file opened, a new one, the mode, start and back | 4,632 | 15 | pick a file and begin, or go back | runs with an empty, a named and a played slot, hard mode open and not | F4 |
| F6 (ported, ALBW-403) | The chosen file on the top screen | 7,528 | 29 | you see how far each file is | slots drawn with every sword, tunic, shield, place and rupee count | F1 |
| F7 | The hearts, the name, and typing it | 3,864 | 13 | a file gets its name | names of every length, typed and cancelled; hearts from 3 to 20 | F5, F6 |
| F8 | Copy | 7,708 | 28 | copy a file to another slot | copies with no, one and two free slots, cancelled at each step | F5 |
| F9 (ported, ALBW-442) | Delete and the choice of mode | 4,368 | 24 | delete a file; choose hard mode | X, L and R held for 179 and 180 calcs, one let go; the StreetPass call answered | F5, ALBW-335 |
| F10 (ported, ALBW-437) | From the file to the game | 2,884 | 11 | the game starts with your file | both ways to the main game, and the save's bytes compared | F5 |
| M1 | A model made with its animations, 1 of 2: the maker the logo uses | 2,324 | 11 | things that move in 3D can be made | direct calls on the logo's and the camera's own files | K6, K7 |
| M2 (in part: 16 of its functions, 4,144 bytes, are ported: they start a thing's effect links, docs/effects.md, "The links") | A model made with its animations, 2 of 2: the set of clips | 7,696 | 33 | the same | the same | M1 |
| M3 | The curves an animation is made of, 1 of 2 | 6,732 | 11 | the logo and everything else moves as on the 3DS | each evaluator called on the clips of the player's copy and on made-up ones | K18, K19 |
| M4 | The curves an animation is made of, 2 of 2 | 7,916 | 6 | the same | the same | M3 |
| T3 | The 3D logo and the opening's camera | 6,528 | 21 | the logo's opening, and it leaving | the scene from calc 429 to 1100 with A pressed | T1, M1 to M4 |
| P1 (ported, ALBW-382) | The room behind: which one, and when it changes | 4,348 | 23 | the place you saved in is behind your file | the part's seven states with the loader answered; the random draw with a fixed seed | T1, L8, L10 |
| P2 (ported, ALBW-401) | The room's camera tour, and its end | 7,964 | 22 | the camera moves through the room; an untouched title goes on by itself | the tour run whole, and the title left for 3,176 calcs | P1 |
| **all** | | **108,924** | **392** | | | |

**The order.** T1 and T2 put a title on the screen that takes a button. F1 to F10 then make the file select work, on black. M1 to
M4 and T3 add the 3D logo; M1 to M4 serve every animated model in the game, not only this scene. Link's own stories meet 20 functions of M1, M2, M3
and T3 as well (docs/link.md, "Making Link"): whoever comes first ports them. P1 and P2 wait for the
stage loader and are of little use before the actors.

**Left out, with why:**

- **The actors and the world's own frame**: about 345 KB ran with no story. The actors of the rooms shown are the
  enemies', people's and objects' work (docs/stages.md, "The game's stage loader"). The world's own functions around the loader
  (`0x004EFB10`, `0x004EEFA0` and what they call) are in docs/world-frame.md.
- **The scene's end** (the last table, "end"): what tears the place down, mostly small destructors. It is in
  docs/world-frame.md. With no room behind there is nothing to tear down.
  What the first scene's end shares with it (the StreetPass object, its box and thread, a node of the interface) is ported: docs/first-scene.md,
  "The scene goes".
- **Shared** (the last table, "shared"): small functions of the C++ runtime, containers and layout drawing that several stories
  meet first. Each goes with the story that needs it.
- **What the main game does after it is asked for**: 145 KB ran only then. It is the next survey.

## How it was measured

The original ran in the test harness from the start of the program, through the first scene into this one. Every block and every call
was recorded from the factory on; the first scene and the start-up are kept apart. Twenty runs:

- **the title** left alone (two runs, 1,300 and 4,000 calcs), left with A, and with B;
- **an empty slot**: named, the name cancelled, started, gone back from; with hard mode open, and closed;
- **a named slot never played, and a played one**: started, copied, the copy cancelled, deleted, the delete cancelled;
- **three played slots**: the copy refused;
- **the file select kept open** to calc 4,000, with A pressed every 90 calcs.

The saves were made by the runs themselves. A played slot is one of those with its first two words changed in memory. The sound's
calls, the keyboard, StreetPass and the save archive were answered by the harness.

What ran before the scene was left: 857 KB in 3,290 functions. 280 KB of it is ported, 89 KB is in stories K2 to K19 and L6 to
L10, and 488 KB in 1,654 functions has no story.

## Not checked

- What did not run, though it belongs to the scene: two of the file buttons' states, some slots of the screens' classes
  (their destructors), and the pause (`0x00109630`). They have "-" in the table.
- Hard mode chosen by its own button.
- X, Y and Start on the title, and touch there: the mask was read, not tried.
- A slot with real progress: every run's slots were empty but for the name and the place, so the top screen's equipment was
  drawn for a file that has none.
- What the main game shows when the title starts it by itself.
- Real saves, and a real console.

## The functions

"Ran" is where: `title` when it ran with the title left alone, `files` when only after a button, `-` when never. "From" is one function
that called it. "end" is the scene's end and "shared" is as above.

| story | address | bytes | ran | from |
|---|---|---|---|---|
| T1 | 00109630 | 104 | - |  |
| T1 | 0012E60C | 224 | title | `0x0029B8D0` |
| T1 | 001726E0 | 36 | title | `0x004C3A70` |
| T1 | 001B6B38 | 172 | files | `0x002DFD00` |
| T1 | 001DBC94 | 8 | title | `0x004C3A70` |
| T1 | 001E30E0 | 84 | title | `0x0025D92C` |
| T1 | 001E3228 | 68 | title | `0x0029D43C` |
| T1 | 0029B698 | 568 | title | `0x00490BD8` |
| T1 | 0029B8D0 | 96 | title | `0x0025D92C` |
| T1 | 0029B99C | 48 | title | `0x0029B698` |
| T1 | 0029CBF8 | 64 | title | `0x0029CC38` |
| T1 | 0029CC38 | 80 | title | `0x0029B698` |
| T1 | 0029D0E0 | 36 | files | `0x0029B698` |
| T1 | 0029D104 | 96 | title | `0x0029B99C` |
| T1 | 0029D164 | 80 | title | `0x004CDBEC` |
| T1 | 0029D1C0 | 52 | files | `0x0029B698` |
| T1 | 0029D1F4 | 580 | title | `0x004EE6C8` |
| T1 | 0029D43C | 1364 | title | `0x0057D87C` |
| T1 | 0029D990 | 108 | title | `0x0049B044` |
| T1 | 002DFB68 | 16 | title | `0x0029CC38` |
| T1 | 002DFB9C | 144 | title | `0x0029D1F4` |
| T1 | 002DFC2C | 92 | files | `0x0029B698` |
| T1 | 002DFD00 | 168 | title | `0x0029B8D0` |
| T1 | 002DFDA8 | 280 | title | `0x0029D1F4` |
| T1 | 002DFEC0 | 124 | title | `0x0029CBF8` |
| T1 | 00320B74 | 388 | title | `0x004C3A70` |
| T1 | 0048D008 | 16 | title | `0x0048CF74` |
| T1 | 0048D01C | 104 | title | `0x0049F7D4` |
| T1 | 00490A18 | 160 | title | `0x0048CF74` |
| T1 | 004AD758 | 36 | title | `0x004C3A70` |
| T1 | 004C38B0 | 100 | title | `0x0029CC88` |
| T1 | 004C3DF4 | 80 | title | `0x0029D1F4` |
| T1 | 0051C84C | 132 | title | `0x004C3A70` |
| T1 | 005412FC | 420 | - |  |
| T1 | 0054743C | 24 | title | `0x0029CC38` |
| T1 | 00661C18 | 324 | title | `0x0029B698` |
| T1 | 00688340 | 56 | title |  |
| T2 | 002DFFC0 | 52 | title | `0x00100118` |
| T2 | 00486EE8 | 328 | title | `0x002DFDA8` |
| T2 | 00487038 | 600 | title | `0x002DFDA8` |
| T2 | 00489264 | 388 | title | `0x002DFDA8` |
| T2 | 0057C8E0 | 96 | - |  |
| T2 | 0057C940 | 96 | - |  |
| T2 | 0057D058 | 96 | - |  |
| F1 | 0045BB5C | 7756 | title | `0x002DFDA8` |
| F1 | 00576194 | 420 | - |  |
| F2 | 00450158 | 32 | files | `0x0012C85C` |
| F2 | 00450178 | 8 | files | `0x004576CC` |
| F2 | 00450180 | 140 | files |  |
| F2 | 0045020C | 312 | title | `0x002DFDA8` |
| F2 | 0047481C | 120 | files | `0x0012C85C` |
| F2 | 00474894 | 4 | files | `0x0012C85C` |
| F2 | 00474898 | 40 | files | `0x0047481C` |
| F2 | 004748C0 | 40 | files | `0x0047481C` |
| F2 | 004748EC | 28 | title | `0x00457974` |
| F2 | 0047490C | 36 | files | `0x0045B3D8` |
| F2 | 00474934 | 40 | files | `0x0047481C` |
| F2 | 0047495C | 196 | files | `0x0047481C` |
| F2 | 00474A24 | 44 | files | `0x0047481C` |
| F2 | 00474A54 | 40 | files | `0x0047481C` |
| F2 | 00474A7C | 36 | files | `0x00459BCC` |
| F2 | 00474AA0 | 36 | files | `0x0045AB40` |
| F2 | 00474AC4 | 40 | files | `0x0047481C` |
| F2 | 00474AF0 | 28 | files | `0x0047481C` |
| F2 | 00474B0C | 40 | files | `0x0047481C` |
| F2 | 00474B34 | 36 | files | `0x00474AC4` |
| F2 | 00474B5C | 36 | files | `0x0045B400` |
| F2 | 00474B80 | 36 | files | `0x00459CD0` |
| F2 | 00474BA4 | 28 | files | `0x0045AEF0` |
| F2 | 00474BC0 | 76 | files | `0x00459ECC` |
| F2 | 00474C0C | 212 | files | `0x00459F54` |
| F2 | 00474CE0 | 36 | files | `0x0045AEF0` |
| F2 | 00474D04 | 84 | files | `0x00458B00` |
| F2 | 00474D58 | 36 | files | `0x0045972C` |
| F2 | 00474D7C | 116 | files | `0x0045A7A4` |
| F2 | 00474DF0 | 156 | files | `0x0045A808` |
| F2 | 00474E8C | 36 | files | `0x0045B224` |
| F2 | 00474EB0 | 284 | files | `0x0047481C` |
| F2 | 00474FCC | 2876 | title | `0x0045BB5C` |
| F3 | 0012CBA4 | 32 | title | `0x00481F98` |
| F3 | 0012CC9C | 24 | title | `0x0012CE68` |
| F3 | 0012CE90 | 764 | title | `0x0044BB94` |
| F3 | 0012F464 | 112 | title | `0x0043C2C8` |
| F3 | 0014CFF0 | 60 | title | `0x0044BB94` |
| F3 | 0014D0F4 | 64 | title | `0x0044BB94` |
| F3 | 001788DC | 16 | files | `0x0043C2C8` |
| F3 | 003931EC | 132 | title | `0x0060C57C` |
| F3 | 0042A064 | 192 | files | `0x0043C2C8` |
| F3 | 004801E0 | 184 | - |  |
| F3 | 0048032C | 32 | - |  |
| F3 | 0048034C | 80 | - |  |
| F3 | 0048039C | 232 | - |  |
| F3 | 00481F98 | 640 | title | `0x0045BB5C` |
| F3 | 00482218 | 328 | files | `0x0012C85C` |
| F3 | 00482360 | 832 | title | `0x0045BB5C` |
| F3 | 004826A0 | 256 | files | `0x0012C85C` |
| F3 | 004827A0 | 96 | files | `0x0012C85C` |
| F3 | 00482800 | 640 | title | `0x0045BB5C` |
| F3 | 00482D70 | 52 | - |  |
| F3 | 00483064 | 32 | - |  |
| F3 | 004836BC | 28 | - |  |
| F3 | 0051E5AC | 12 | title | `0x001673D0` |
| F3 | 00523800 | 72 | - |  |
| F3 | 0056956C | 12 | title | `0x001673D0` |
| F3 | 00656CA4 | 324 | title | `0x0012CAD8` |
| F3 | 0066E58C | 208 | title | `0x00458B00` |
| F4 | 0012CE34 | 52 | files | `0x0012C85C` |
| F4 | 0016656C | 180 | files | `0x001B6A48` |
| F4 | 001B6C2C | 184 | files | `0x00458E18` |
| F4 | 001B6D8C | 84 | files | `0x0012C85C` |
| F4 | 002316CC | 168 | title | `0x0031B6A0` |
| F4 | 0023194C | 72 | files | `0x004576CC` |
| F4 | 002939A4 | 320 | files | `0x00458E18` |
| F4 | 002DFB38 | 48 | files | `0x004570F0` |
| F4 | 002DFB78 | 36 | files | `0x00456D70` |
| F4 | 002DFCD8 | 20 | files | `0x00458E18` |
| F4 | 002DFCEC | 20 | files | `0x00458E18` |
| F4 | 00320D78 | 56 | files | `0x002939A4` |
| F4 | 0041F7DC | 16 | title | `0x0012D9A8` |
| F4 | 00429F14 | 60 | title | `0x0049F434` |
| F4 | 004371D8 | 108 | files | `0x0067F3A8` |
| F4 | 00456C90 | 224 | files | `0x0012C85C` |
| F4 | 00456D70 | 608 | files | `0x0012C85C` |
| F4 | 0045737C | 196 | files | `0x0045B84C` |
| F4 | 00457440 | 208 | files | `0x00456D70` |
| F4 | 00457510 | 132 | files | `0x004570F0` |
| F4 | 0045918C | 244 | files | `0x004570F0` |
| F4 | 00459388 | 180 | files | `0x00456C90` |
| F4 | 00459A84 | 108 | files | `0x00456D70` |
| F4 | 0045A090 | 340 | files | `0x00456D70` |
| F4 | 0045AB40 | 904 | files | `0x0045B1DC` |
| F4 | 0045B1DC | 72 | files | `0x00456C90` |
| F4 | 0045B3D8 | 40 | files | `0x0045B84C` |
| F4 | 0045B450 | 496 | title | `0x0012EA48` |
| F4 | 0045B84C | 784 | files | `0x00456C90` |
| F3 | 004B9528 | 144 | files | `0x001B6D8C` |
| F4 | 005228A4 | 56 | files | `0x0045B640` |
| F4 | 00532C2C | 76 | files | `0x004580FC` |
| F4 | 00547454 | 44 | files | `0x0045918C` |
| F4 | 00547480 | 40 | files | `0x00458E18` |
| F4 | 005691C8 | 12 | title | `0x0045B450` |
| F4 | 0056921C | 12 | title | `0x001673D0` |
| F4 | 00583794 | 376 | title | `0x0047152C` |
| F4 | 0066D544 | 208 | files | `0x00456D70` |
| F4 | 0066D614 | 376 | title | `0x0045BB5C` |
| F5 | 00457080 | 112 | files | `0x00458694` |
| F8 | 004571B0 | 416 | files | `0x00456C90` |
| F5 | 004576CC | 608 | files | `0x00456FD0` |
| F5 | 0045792C | 72 | files | `0x00456C90` |
| F5 | 00458438 | 40 | files | `0x00456C90` |
| F5 | 00458694 | 936 | files | `0x00456C90` |
| F5 | 00458AD4 | 40 | files | `0x00456C90` |
| F5 | 00458E18 | 884 | files | `0x00456C90` |
| F5 | 00459280 | 264 | files | `0x0045737C` |
| F5 | 004596A0 | 140 | files | `0x00456C90` |
| F5 | 00459AF0 | 220 | files | `0x00456C90` |
| F5 | 00459BCC | 260 | files | `0x00458460` |
| F8 | 00459ECC | 136 | files | `0x004571B0` |
| F5 | 0045A264 | 192 | files | `0x00457974` |
| F5 | 0045A3E4 | 16 | files | `0x00458B00` |
| F5 | 0045A3F4 | 324 | files | `0x004596A0` |
| F5 | 0045B640 | 524 | files | `0x001B6B38` |
| F6 | 0045D9A8 | 520 | files | `0x0012C85C` |
| F6 | 0045DBB0 | 72 | files | `0x0012C85C` |
| F6 | 0045DBFC | 56 | files | `0x0045E4B4` |
| F6 | 0045DC34 | 124 | files | `0x0045D9A8` |
| F6 | 0045DCB0 | 1432 | files | `0x0045E4B4` |
| F6 | 0045E248 | 60 | files | `0x0045E5CC` |
| F6 | 0045E28C | 40 | - |  |
| F6 | 0045E2B4 | 40 | - |  |
| F6 | 0045E2E8 | 32 | files | `0x0045D9A8` |
| F6 | 0045E308 | 32 | - |  |
| F6 | 0045E328 | 24 | title | `0x0045E618` |
| F6 | 0045E340 | 152 | files | `0x0045DBB0` |
| F6 | 0045E3D8 | 48 | - |  |
| F6 | 0045E408 | 28 | - |  |
| F6 | 0045E424 | 20 | title | `0x0045E644` |
| F6 | 0045E438 | 100 | files | `0x0045D9A8` |
| F6 | 0045E49C | 16 | - |  |
| F6 | 0045E4AC | 8 | files | `0x00459A84` |
| F6 | 0045E4B4 | 272 | files |  |
| F6 | 0045E5C4 | 8 | files | `0x00474DF0` |
| F6 | 0045E5CC | 36 | files |  |
| F6 | 0045E5F0 | 40 | files | `0x0045D9A8` |
| F6 | 0045E618 | 40 | files | `0x0045D9A8` |
| F6 | 0045E644 | 2768 | title | `0x002DFDA8` |
| F6 | 00569310 | 400 | files | `0x0045DBB0` |
| F6 | 00576338 | 420 | - |  |
| F6 | 0066D78C | 324 | title | `0x0045D9A8` |
| F6 | 0066D8D0 | 344 | title | `0x0045E644` |
| F6 | 00691454 | 72 | files | `0x00569310` |
| F7 | 0019AAFC | 104 | - |  |
| F7 | 0019AC24 | 164 | files | `0x00458E18` |
| F7 | 0032274C | 308 | title | `0x0032259C` |
| F7 | 00322BF0 | 260 | - |  |
| F7 | 00475C24 | 156 | files | `0x0012C85C` |
| F7 | 00475CC0 | 4 | files | `0x0012C85C` |
| F7 | 00475CC4 | 352 | title | `0x002DFDA8` |
| F7 | 0047F9B0 | 28 | files | `0x0012C85C` |
| F7 | 0047F9CC | 868 | files | `0x0047481C` |
| F7 | 0047FD30 | 224 | files | `0x00458E18` |
| F7 | 0047FE10 | 140 | files | `0x00458E18` |
| F7 | 0047FE9C | 836 | title | `0x00474FCC` |
| F7 | 0057993C | 420 | - |  |
| F8 | 002937C4 | 120 | files | `0x004C3798` |
| F8 | 00456FD0 | 56 | files | `0x00456C90` |
| F8 | 00457008 | 120 | files | `0x00456C90` |
| F8 | 004570F0 | 192 | files | `0x00456C90` |
| F8 | 00457594 | 312 | files | `0x00456C90` |
| F8 | 00457974 | 540 | files | `0x00456C90` |
| F8 | 00457B90 | 1016 | files | `0x00456C90` |
| F8 | 00457F88 | 56 | files | `0x00456C90` |
| F8 | 00457FC0 | 316 | files | `0x00456C90` |
| F8 | 00458A3C | 152 | files | `0x00456C90` |
| F8 | 00458B00 | 792 | files | `0x00457FC0` |
| F8 | 00459634 | 52 | files | `0x00459A4C` |
| F8 | 00459668 | 52 | files | `0x00457594` |
| F8 | 0045972C | 800 | files | `0x0045B33C` |
| F8 | 00459A4C | 56 | files | `0x00456C90` |
| F8 | 00459CD0 | 376 | files | `0x004571B0` |
| F8 | 00459E48 | 132 | files | `0x0045A538` |
| F8 | 00459F54 | 256 | files | `0x00456FD0` |
| F8 | 0045A324 | 192 | files | `0x004570F0` |
| F8 | 0045A538 | 56 | files | `0x00456C90` |
| F8 | 0045A918 | 432 | files | `0x00458694` |
| F8 | 0045AEF0 | 748 | files | `0x00458694` |
| F8 | 0045B33C | 72 | files | `0x00456C90` |
| F8 | 0045B400 | 76 | files | `0x00457B90` |
| F8 | 004C3798 | 140 | files | `0x00457F88` |
| F8 | 00547404 | 44 | files | `0x00457594` |
| F9 | 001520C4 | 8 | files | `0x00293AE4` |
| F9 | 00293AE4 | 320 | files | `0x004C3824` |
| F9 | 00320DB0 | 208 | files | `0x004C3A70` |
| F9 | 00457350 | 44 | files | `0x00456C90` |
| F9 | 004580FC | 828 | files | `0x00456C90` |
| F9 | 00458460 | 564 | files | `0x00456C90` |
| F9 | 0045943C | 56 | files | `0x00456C90` |
| F9 | 00459474 | 56 | files | `0x00456C90` |
| F9 | 004594AC | 88 | files | `0x00456C90` |
| F9 | 00459504 | 300 | files | `0x00456C90` |
| F9 | 0045A054 | 60 | files | `0x0045943C` |
| F9 | 0045A1E4 | 128 | files | `0x00459AF0` |
| F9 | 0045A570 | 372 | files | `0x00458694` |
| F9 | 0045A6E4 | 192 | files | `0x004580FC` |
| F9 | 0045A7A4 | 100 | files | `0x0045AEC8` |
| F9 | 0045A808 | 144 | files | `0x00457350` |
| F9 | 0045A89C | 124 | files | `0x00458460` |
| F9 | 0045AAC8 | 120 | files | `0x00456C90` |
| F9 | 0045AEC8 | 40 | files | `0x00456C90` |
| F9 | 0045B224 | 280 | files | `0x00459504` |
| F9 | 0045B384 | 84 | files | `0x004580FC` |
| F9 | 004C3824 | 140 | files | `0x004594AC` |
| F9 | 00532B54 | 68 | files | `0x004596A0` |
| F9 | 00587B7C | 44 | files | `0x004580FC` |
| F10 | 0012C738 | 88 | files | `0x0029CC88` |
| F10 | 0014AA1C | 464 | title | `0x0029C5C8` |
| F10 | 0019CDBC | 148 | title | `0x0029BD88` |
| F10 | 0029CC88 | 1108 | files | `0x0029B698` |
| F10 | 0043BC3C | 208 | files | `0x0029CC88` |
| F10 | 0043BD0C | 160 | files | `0x0029CC88` |
| F10 | 004C3A70 | 328 | title | `0x0029CC88` |
| F10 | 004C3F88 | 180 | files | `0x0029CC88` |
| F10 | 005394DC | 180 | title | `0x0029C5C8` |
| F10 | 00547430 | 12 | files | `0x0029CC88` |
| F10 | 00576158 | 8 | files | `0x0029CC88` |
| M1 | 00169608 | 112 | title | `0x001C57A0` |
| M1 | 00169688 | 112 | title | `0x001C57A0` |
| M1 | 0025F4BC | 688 | title | `0x0025EE50` |
| M1 | 002C2D00 | 648 | title | `0x0014DF18` |
| M1 | 002C4098 | 60 | title | `0x002C2D00` |
| M1 | 002C41BC | 144 | title | `0x001E4C74` |
| M1 | 004D01E0 | 60 | title | `0x0025EE50` |
| M1 | 00522E7C | 200 | title | `0x002C2D00` |
| M1 | 00533304 | 252 | title | `0x00169608` |
| M1 | 00543FE4 | 32 | title | `0x002C40E4` |
| M1 | 00544088 | 16 | title | `0x002C40E4` |
| M2 | 003525AC | 860 | title | `0x001DBEE4` |
| M2 | 003529A0 | 32 | title | `0x001DBEE4` |
| M2 | 004331F4 | 992 | title | `0x0049A778` |
| M2 | 004335D4 | 176 | title | `0x0049A778` |
| M2 | 004A19EC | 232 | title | `0x004A1BFC` |
| M2 | 004A1BFC | 204 | title | `0x003525AC` |
| M2 | 004A1D58 | 456 | title | `0x003525AC` |
| M2 | 004A20EC | 32 | title | `0x003529A0` |
| M2 | 004A210C | 224 | title | `0x004A3968` |
| M2 | 004A21F8 | 976 | title | `0x004A1BFC` |
| M2 | 004A25C8 | 28 | title | `0x004A27A4` |
| M2 | 004A2754 | 80 | title | `0x004A1BFC` |
| M2 | 004A27A4 | 132 | title | `0x004A3968` |
| M2 | 004A3954 | 20 | title | `0x004A21F8` |
| M2 | 004A3968 | 348 | title | `0x003525AC` |
| M2 | 004A6528 | 64 | title | `0x003525AC` |
| M2 | 004A6848 | 32 | title | `0x003525AC` |
| M2 | 004A6868 | 212 | title | `0x004A72F4` |
| M2 | 004A693C | 548 | title | `0x004A6528` |
| M2 | 004A6C10 | 40 | title | `0x004A6528` |
| M2 | 004A6C38 | 24 | title | `0x004A6D68` |
| M2 | 004A6D68 | 120 | title | `0x004A72F4` |
| M2 | 004A72F4 | 396 | title | `0x003525AC` |
| M2 | 005229E8 | 64 | title | `0x003525AC` |
| M2 | 005648EC | 28 | title | `0x004A21F8` |
| M2 | 00564908 | 116 | title | `0x004A21F8` |
| M2 | 005709E8 | 340 | title | `0x001E1EDC` |
| M2 | 00581048 | 92 | title | `0x004A21F8` |
| M2 | 005810A4 | 324 | title | `0x003525AC` |
| M2 | 005817F0 | 96 | title | `0x004A693C` |
| M2 | 00581850 | 212 | title | `0x00150E40` |
| M2 | 00581924 | 164 | title | `0x004A693C` |
| M2 | 00689510 | 32 | title | `0x0049A778` |
| M3 | 002CB758 | 240 | title | `0x006776F8` |
| M3 | 003790A0 | 2576 | title | `0x006776F8` |
| M3 | 004D7EB0 | 192 | title | `0x001E3FD8` |
| M3 | 00679AEC | 548 | title | `0x005670D8` |
| M3 | 00679D10 | 492 | title | `0x005670D8` |
| M3 | 00679EFC | 548 | title | `0x005670D8` |
| M3 | 0067A334 | 476 | title | `0x005670D8` |
| M3 | 0067BD88 | 484 | title | `0x005670D8` |
| M3 | 0067BF6C | 316 | title | `0x005670D8` |
| M3 | 0067C0A8 | 544 | title | `0x005670D8` |
| M3 | 0067C4C0 | 316 | title | `0x005670D8` |
| M4 | 0067C5FC | 1508 | title | `0x005670D8` |
| M4 | 0067CBE0 | 1024 | title | `0x005670D8` |
| M4 | 0067D700 | 1504 | title | `0x005670D8` |
| M4 | 0067DCE0 | 1136 | title | `0x005670D8` |
| M4 | 0067E1FC | 1612 | title | `0x005670D8` |
| M4 | 0067EF3C | 1132 | title | `0x005670D8` |
| T3 | 0016898C | 980 | title | `0x001C51C8` |
| T3 | 001E8268 | 8 | title | `0x00122C78` |
| T3 | 0025EE50 | 1284 | title | `0x0029D1F4` |
| T3 | 0025F354 | 32 | files | `0x0025FBA4` |
| T3 | 0025F374 | 160 | title | `0x0025FBA4` |
| T3 | 0025F414 | 168 | title | `0x0029CC38` |
| T3 | 0025F76C | 40 | title | `0x0025EE50` |
| T3 | 0025F794 | 520 | title | `0x0025EE50` |
| T3 | 0025F9AC | 80 | title | `0x0029D104` |
| T3 | 0025F9FC | 424 | title | `0x0029CC38` |
| T3 | 0025FBA4 | 268 | title | `0x0029B698` |
| T3 | 0025FCB4 | 1376 | title | `0x0029D1F4` |
| T3 | 003529C0 | 104 | title | `0x00150E40` |
| T3 | 0048C1F8 | 52 | - |  |
| T3 | 0048C650 | 40 | - |  |
| T3 | 0048C678 | 40 | - |  |
| T3 | 00544010 | 120 | title | `0x004A1D58` |
| T3 | 00564A78 | 68 | title | `0x001CB93C` |
| T3 | 0057DC00 | 180 | - |  |
| T3 | 0057DCCC | 260 | files | `0x00496ABC` |
| T3 | 006600C4 | 324 | title | `0x0025EE50` |
| P1 | 0012E708 | 60 | files | `0x0029C0B8` |
| P1 | 0012E794 | 40 | title | `0x0029BD08` |
| P1 | 001DBE44 | 8 | title | `0x0029B930` |
| P1 | 0029B930 | 108 | title | `0x0049DA04` |
| P1 | 0029BCE4 | 36 | title | `0x0029B698` |
| P1 | 0029BD08 | 128 | files | `0x0029B698` |
| P1 | 0029BF74 | 52 | files | `0x0029B698` |
| P1 | 0029BFA8 | 32 | - |  |
| P1 | 0029BFC8 | 64 | title | `0x0029BCE4` |
| P1 | 0029C008 | 160 | files | `0x0029B698` |
| P1 | 0029C0A8 | 16 | files | `0x0029BF74` |
| P1 | 0029C0B8 | 780 | files | `0x0029C5C8` |
| P1 | 0029C3C4 | 20 | - |  |
| P1 | 0029C3D8 | 72 | files | `0x0029B698` |
| P1 | 0029C420 | 16 | files | `0x0029C3D8` |
| P1 | 0029C430 | 356 | title | `0x0029D1F4` |
| P1 | 0029C594 | 52 | files | `0x0029CC88` |
| P1 | 0029C5C8 | 408 | title | `0x0029B698` |
| P1 | 0029C760 | 1176 | title | `0x0029D43C` |
| P1 | 0036720C | 280 | files | `0x0029C594` |
| P1 | 003673F4 | 116 | title | `0x00186CB4` |
| P1 | 0051D5CC | 44 | title | `0x0029C5C8` |
| P1 | 0066BD18 | 324 | title | `0x0029BCE4` |
| P2 | 00120FBC | 816 | title | `0x00122C78` |
| P2 | 001212EC | 520 | title | `0x00122E08` |
| P2 | 001224C8 | 192 | title | `0x0029B9CC` |
| P2 | 00122688 | 1464 | title | `0x00122C78` |
| P2 | 00122C78 | 328 | title | `0x0029B698` |
| P2 | 00122E08 | 92 | title | `0x0029B8D0` |
| P2 | 001E804C | 348 | title | `0x00120FBC` |
| P2 | 001E8660 | 844 | title | `0x001212EC` |
| P2 | 00231340 | 132 | title | `0x001B6A48` |
| P2 | 0029B9CC | 792 | title | `0x0029B930` |
| P2 | 002DEE24 | 212 | files | `0x004EAD1C` |
| P2 | 002E1A5C | 268 | title | `0x001E804C` |
| P2 | 002E1B70 | 68 | title | `0x00122E08` |
| P2 | 0034F534 | 132 | title | `0x001E8660` |
| P2 | 003AAA34 | 212 | title | `0x0052FCA4` |
| P2 | 004AC854 | 48 | title | `0x0029B9CC` |
| P2 | 00530780 | 196 | title | `0x001212EC` |
| P2 | 00553BA4 | 340 | title | `0x003AAA34` |
| P2 | 005670A0 | 56 | title | `0x0069021C` |
| P2 | 00584FD0 | 260 | title | `0x0029B9CC` |
| P2 | 0067B458 | 256 | title | `0x0069021C` |
| P2 | 00690C88 | 388 | title | `0x00122688` |
| shared | 00100110 | 8 | title | `0x00100118` |
| shared | 001001D8 | 8 | title | `0x0030036C` |
| shared | 001001E0 | 108 | title | `0x0030036C` |
| shared | 001002F4 | 10 | title | `0x0030036C` |
| shared | 0010032E | 18 | title | `0x00100186` |
| shared | 0010051C | 22 | title | `0x0030036C` |
| shared | 00100542 | 10 | title | `0x0030036C` |
| shared | 0010BEB4 | 16 | title | `0x0025F9FC` |
| shared | 00152078 | 56 | title | `0x001212EC` |
| shared | 001520B0 | 20 | title | `0x00100118` |
| shared | 00166C20 | 1216 | title | `0x00199554` |
| shared | 001FE4E0 | 52 | title | `0x00100118` |
| shared | 001FE81C | 24 | title | `0x00100118` |
| shared | 00231994 | 36 | title | `0x00100118` |
| shared | 00235DC8 | 268 | title | `0x00100118` |
| shared | 0027BF34 | 72 | files | `0x00100118` |
| shared | 00300076 | 22 | title | `0x001001E0` |
| shared | 003000A4 | 44 | title | `0x001001E0` |
| shared | 003000D0 | 176 | title | `0x001001E0` |
| shared | 00300E40 | 10 | title | `0x0030036C` |
| shared | 003441D8 | 24 | title | `0x00100118` |
| shared | 00371554 | 52 | title | `0x00100118` |
| shared | 0038793C | 20 | title | `0x00100118` |
| shared | 003A55E8 | 192 | title | `0x00100118` |
| shared | 00401160 | 724 | title | `0x00400AB4` |
| shared | 00403154 | 412 | files | `0x00400748` |
| shared | 00403534 | 352 | files | `0x00400748` |
| shared | 00436438 | 12 | title | `0x00100118` |
| shared | 00436444 | 108 | title | `0x00100118` |
| shared | 004A1D4C | 12 | title | `0x00100118` |
| shared | 004BA630 | 140 | files | `0x00100118` |
| shared | 004D5F10 | 196 | title | `0x00100118` |
| shared | 004D74E0 | 88 | title | `0x00100118` |
| shared | 004EDC9C | 100 | title | `0x00135C24` |
| shared | 004EE484 | 188 | title | `0x00135C24` |
| shared | 006874EC | 24 | title | `0x00100118` |
| shared | 00688B2C | 120 | title | `0x00100118` |
| shared | 0068A694 | 44 | title | `0x00100118` |
| shared | 0068B1E4 | 28 | title | `0x00100118` |
| shared | 0068B430 | 44 | title | `0x00100118` |
| shared | 0068C510 | 44 | title | `0x00100118` |
| shared | 0068C53C | 20 | title | `0x00100118` |
| end | 00100950 | 36 | title | `0x0027735C` |
| end | 0010BB50 | 324 | title | `0x0025B398` |
| end | 0010E74C | 924 | title | `0x00178AE8` |
| end | 001223BC | 40 | title | `0x0049B044` |
| end | 0012ED38 | 92 | title | `0x004B9AA0` |
| end | 0013636C | 80 | title | `0x004C4674` |
| end | 0013C4EC | 124 | title | `0x004C4674` |
| end | 00149D44 | 76 | title | `0x004E9584` |
| end | 0014A0E8 | 12 | title | `0x001DEA54` |
| end | 0014A0FC | 40 | title | `0x004E9584` |
| end | 0014AC28 | 28 | title | `0x004EFCE8` |
| end | 0014AFE8 | 36 | files | `0x004EF418` |
| end | 0014B08C | 52 | title | `0x0049DA04` |
| end | 0014B0C0 | 16 | title | `0x0049DA04` |
| end | 001510A4 | 124 | title | `0x004C4674` |
| end | 00152CB4 | 32 | title | `0x0049B044` |
| end | 00166460 | 40 | title | `0x0049B044` |
| end | 00166620 | 204 | title | `0x00457080` |
| end | 0016C710 | 672 | title | `0x002738C0` |
| end | 0016F13C | 104 | title | `0x00100950` |
| end | 0016F24C | 4 | title | `0x004C4674` |
| end | 0017234C | 52 | title | `0x0049B044` |
| end | 001873A8 | 180 | title | `0x004C4674` |
| end | 0019A248 | 148 | title | `0x002975CC` |
| end | 001B6904 | 40 | title | `0x0049B044` |
| end | 001B7980 | 104 | title | `0x0016C710` |
| end | 001B966C | 24 | title | `0x004EFCE8` |
| end | 001BAAF4 | 412 | title | `0x004AB5F8` |
| end | 001BC07C | 320 | title | `0x001BAAF4` |
| end | 001C433C | 76 | title | `0x004C4674` |
| end | 001CA008 | 76 | title | `0x004C4674` |
| end | 001CC1A4 | 124 | title | `0x004C4674` |
| end | 001D9C4C | 4 | title | `0x004C4674` |
| end | 001DB518 | 8 | title | `0x004EE5AC` |
| end | 001DB544 | 112 | title | `0x0052FD7C` |
| end | 001DF43C | 60 | title | `0x004C4674` |
| end | 001E252C | 64 | title | `0x00518BCC` |
| end | 001E3134 | 52 | title | `0x0029B930` |
| end | 001E41C4 | 340 | title | `0x005348E4` |
| end | 001E5578 | 340 | title | `0x005854D0` |
| end | 001E5B00 | 44 | title | `0x004C5C80` |
| end | 001E76EC | 112 | title | `0x004C4674` |
| end | 001E89AC | 196 | title | `0x001E81A8` |
| end | 001E8E48 | 40 | title | `0x0049B044` |
| end | 002305D8 | 56 | title | `0x0049B044` |
| end | 002312F4 | 40 | title | `0x0013C4EC` |
| end | 0023F714 | 40 | title | `0x004C4674` |
| end | 00245B38 | 176 | title | `0x004C4674` |
| end | 0024673C | 164 | title | `0x004C4674` |
| end | 002570F0 | 56 | title | `0x00149D44` |
| end | 002591B4 | 96 | title | `0x004E9584` |
| end | 00259214 | 240 | title | `0x004E977C` |
| end | 00259304 | 76 | title | `0x004E985C` |
| end | 00259938 | 108 | title | `0x0049DA04` |
| end | 00260DFC | 52 | title | `0x0049B044` |
| end | 0026110C | 76 | title | `0x004EFCE8` |
| end | 002611B8 | 4 | title | `0x004C4674` |
| end | 00261330 | 76 | title | `0x004C4674` |
| end | 00261574 | 64 | title | `0x002E1A5C` |
| end | 002700A8 | 108 | title | `0x004EE5AC` |
| end | 00271360 | 60 | title | `0x004EE5AC` |
| end | 002738B0 | 16 | title | `0x004EFCA0` |
| end | 002738C0 | 52 | title | `0x004EFCE8` |
| end | 0027735C | 88 | title | `0x0049B044` |
| end | 00281774 | 4 | title | `0x004C4674` |
| end | 0028D570 | 16 | title | `0x0049B044` |
| end | 0028F7B0 | 8 | title | `0x001DB8E0` |
| end | 00292528 | 8 | files | `0x004EF418` |
| end | 00292770 | 48 | title | `0x004EFCA0` |
| end | 00293388 | 36 | title | `0x0052FD7C` |
| end | 00293774 | 56 | title | `0x0049B044` |
| end | 0029753C | 56 | title | `0x004E9584` |
| end | 002975CC | 68 | title | `0x00297780` |
| end | 00297780 | 72 | title | `0x004E985C` |
| end | 00297A7C | 92 | title | `0x0049B044` |
| end | 0029EE14 | 80 | title | `0x004C4674` |
| end | 0029F1EC | 4 | title | `0x004C4674` |
| end | 0029FB90 | 52 | title | `0x0049B044` |
| end | 002BE9FC | 4 | title | `0x0049B044` |
| end | 002BEA00 | 32 | title | `0x0049B044` |
| end | 002C3B08 | 104 | title | `0x0049B044` |
| end | 002C40D4 | 4 | title | `0x0049B044` |
| end | 002C8C10 | 44 | title | `0x004C4674` |
| end | 002CA928 | 40 | title | `0x004C4674` |
| end | 002CB15C | 72 | title | `0x0049B044` |
| end | 002D13A0 | 4 | title | `0x0049B044` |
| end | 002D4184 | 4 | title | `0x0049B044` |
| end | 002DFC88 | 80 | title | `0x0049B044` |
| end | 002DFF3C | 48 | title | `0x002DFC88` |
| end | 002E2F20 | 88 | title | `0x004EE5AC` |
| end | 002E4324 | 124 | title | `0x001E30E0` |
| end | 002FCDDC | 4 | title | `0x0049B044` |
| end | 002FE07C | 40 | title | `0x0049B044` |
| end | 00300548 | 80 | title | `0x0049B044` |
| end | 0030D010 | 272 | title | `0x002305D8` |
| end | 0030DF20 | 128 | title | `0x0030E0F0` |
| end | 0030E0F0 | 48 | title | `0x00503368` |
| end | 0031E548 | 4 | title | `0x0049B044` |
| end | 00320D34 | 20 | title | `0x001E30E0` |
| end | 00328178 | 52 | title | `0x0049B044` |
| end | 003301E0 | 88 | title | `0x0049B044` |
| end | 003320CC | 40 | title | `0x004C4674` |
| end | 00334DAC | 4 | title | `0x004C4674` |
| end | 003446B0 | 4 | title | `0x0049B044` |
| end | 00346B20 | 4 | title | `0x0049B044` |
| end | 0034CC3C | 4 | title | `0x004C4674` |
| end | 00351BEC | 4 | title | `0x001E89AC` |
| end | 00351D3C | 4 | title | `0x0049B044` |
| end | 00352A28 | 228 | title | `0x001510A4` |
| end | 0035AC64 | 40 | title | `0x004C4674` |
| end | 0035D6D0 | 44 | title | `0x0013C4EC` |
| end | 003615A4 | 52 | title | `0x0049B044` |
| end | 00362808 | 40 | title | `0x0049B044` |
| end | 0036746C | 96 | title | `0x001873A8` |
| end | 0036D0E0 | 32 | title | `0x0013C4EC` |
| end | 00387950 | 88 | title | `0x0049B044` |
| end | 003AE7C4 | 48 | title | `0x004EE5AC` |
| end | 003CD868 | 120 | title | `0x00676328` |
| end | 003D0E10 | 188 | title | `0x003D0FA4` |
| end | 003D0FA4 | 36 | title | `0x00152CB4` |
| end | 003F7C78 | 76 | title | `0x002E4324` |
| end | 004091F8 | 8 | title | `0x004E9584` |
| end | 0041E178 | 76 | title | `0x004EB9F4` |
| end | 0048B7E4 | 48 | title | `0x0049DA04` |
| end | 0048D1AC | 4 | title | `0x0049B044` |
| end | 0048FBB0 | 4 | title | `0x0025C204` |
| end | 0049F7B8 | 28 | files | `0x00518B3C` |
| end | 0049F8F0 | 48 | files | `0x00518B3C` |
| end | 0049FAD8 | 136 | title | `0x0049B044` |
| end | 004A0188 | 140 | title | `0x004A0D58` |
| end | 004A0570 | 48 | title | `0x0049B044` |
| end | 004A151C | 4 | title | `0x0049B044` |
| end | 004A1AD4 | 12 | title | `0x004A1B00` |
| end | 004A1B00 | 156 | title | `0x00352A28` |
| end | 004A1FCC | 232 | title | `0x00352A28` |
| end | 004A2650 | 8 | title | `0x004C8C3C` |
| end | 004A26A8 | 8 | title | `0x0025D92C` |
| end | 004A3AC4 | 80 | title | `0x00352A28` |
| end | 004A6CCC | 8 | title | `0x004C8C3C` |
| end | 004A7480 | 88 | title | `0x00352A28` |
| end | 004A99AC | 80 | title | `0x0049B044` |
| end | 004AB5F8 | 176 | title | `0x004EE5AC` |
| end | 004ACDC0 | 52 | title | `0x0049B044` |
| end | 004AD918 | 208 | title | `0x004EFCE8` |
| end | 004ADDA8 | 308 | title | `0x004EE5AC` |
| end | 004B9AA0 | 84 | title | `0x0049B044` |
| end | 004C22AC | 124 | title | `0x004C4674` |
| end | 004C4364 | 124 | title | `0x004EE5AC` |
| end | 004C45C4 | 176 | title | `0x004C4364` |
| end | 004C4870 | 20 | title | `0x0052FD7C` |
| end | 004C4D24 | 72 | title | `0x0049B044` |
| end | 004C5030 | 44 | title | `0x0013C4EC` |
| end | 004C5080 | 128 | title | `0x004C45C4` |
| end | 004C5AF0 | 60 | title | `0x004EFCE8` |
| end | 004C5C80 | 168 | title | `0x004C4D24` |
| end | 004C5D7C | 4 | title | `0x004C4674` |
| end | 004C8C3C | 428 | title | `0x001E316C` |
| end | 004C90A4 | 40 | title | `0x0025D92C` |
| end | 004C90CC | 28 | title | `0x004EFCE8` |
| end | 004CD40C | 80 | title | `0x0049B044` |
| end | 004CD4CC | 4 | title | `0x004CD40C` |
| end | 004CD4D0 | 4 | title | `0x004EE5AC` |
| end | 004CD4D4 | 404 | title | `0x004EFCE8` |
| end | 004CD668 | 60 | title | `0x005027C4` |
| end | 004CD8BC | 164 | title | `0x0049B044` |
| end | 004CDA94 | 152 | title | `0x0029B930` |
| end | 004CDB2C | 192 | title | `0x002FD11C` |
| end | 004CDDEC | 340 | files | `0x00290EA8` |
| end | 004CE004 | 4 | title | `0x004EFCE8` |
| end | 004D0A5C | 4 | title | `0x0049B044` |
| end | 004D1448 | 116 | title | `0x0052FD7C` |
| end | 004D2CD0 | 84 | title | `0x004C4674` |
| end | 004D463C | 80 | title | `0x004C4674` |
| end | 004D6A6C | 40 | title | `0x004C4674` |
| end | 004D7DE4 | 40 | title | `0x004C4674` |
| end | 004E9584 | 504 | title | `0x0049DA04` |
| end | 004E977C | 64 | title | `0x004EE5AC` |
| end | 004E985C | 364 | title | `0x0049DA04` |
| end | 004EAD1C | 160 | files | `0x004EF418` |
| end | 004EC784 | 356 | title | `0x004EFCE8` |
| end | 004EC9F4 | 4 | title | `0x004C4674` |
| end | 004ECDE8 | 172 | title | `0x004D1448` |
| end | 004ED124 | 104 | title | `0x004C4674` |
| end | 004ED47C | 52 | title | `0x0049B044` |
| end | 004EDD04 | 72 | title | `0x0013636C` |
| end | 004EE540 | 108 | title | `0x0013C4EC` |
| end | 004EE5AC | 284 | title | `0x0014B08C` |
| end | 004EE86C | 112 | title | `0x004EE8DC` |
| end | 004EEFA0 | 100 | title | `0x001E316C` |
| end | 004EF258 | 140 | title | `0x0049B044` |
| end | 004EF418 | 528 | files | `0x0029D164` |
| end | 004EFCA0 | 72 | title | `0x001E30E0` |
| end | 004EFCE8 | 364 | title | `0x00518BCC` |
| end | 004EFE54 | 420 | title | `0x004EEFA0` |
| end | 005027C4 | 56 | title | `0x0013636C` |
| end | 00502F8C | 108 | title | `0x0049B044` |
| end | 00503368 | 32 | title | `0x0013C4EC` |
| end | 00503970 | 284 | title | `0x002DFF3C` |
| end | 005044B8 | 84 | title | `0x0027170C` |
| end | 00506748 | 80 | title | `0x004C4674` |
| end | 0050D47C | 4 | title | `0x0049B044` |
| end | 00518454 | 52 | title | `0x0049B044` |
| end | 00518488 | 8 | title | `0x004EFCA0` |
| end | 00518B3C | 128 | files | `0x004EF418` |
| end | 00518BCC | 96 | title | `0x0049DA04` |
| end | 00518C2C | 40 | title | `0x0049DA04` |
| end | 00518D04 | 4 | title | `0x0049B044` |
| end | 00518D08 | 628 | title | `0x004EE5AC` |
| end | 0051B620 | 80 | title | `0x0049B044` |
| end | 0051C60C | 48 | title | `0x004EFCA0` |
| end | 0051C900 | 768 | title | `0x004EFCE8` |
| end | 0051FC24 | 580 | title | `0x004ECDE8` |
| end | 005212CC | 180 | title | `0x004ECDE8` |
| end | 0052310C | 340 | title | `0x004ECDE8` |
| end | 0052582C | 580 | title | `0x004ECDE8` |
| end | 0052BC90 | 420 | title | `0x004ECDE8` |
| end | 0052C838 | 580 | title | `0x004ECDE8` |
| end | 0052DE50 | 260 | title | `0x004ECDE8` |
| end | 00530438 | 420 | title | `0x004ECDE8` |
| end | 0053084C | 16 | title | `0x00120FBC` |
| end | 005348E4 | 184 | title | `0x001BFB0C` |
| end | 00537F50 | 4 | files | `0x004EAD1C` |
| end | 00539AD0 | 260 | title | `0x004ECDE8` |
| end | 00539D74 | 420 | title | `0x004ECDE8` |
| end | 0053C230 | 260 | title | `0x004ECDE8` |
| end | 0053FD24 | 12 | files | `0x004EF418` |
| end | 00541984 | 340 | title | `0x004ECDE8` |
| end | 005448FC | 260 | title | `0x004ECDE8` |
| end | 00544E4C | 420 | title | `0x004ECDE8` |
| end | 00550F00 | 420 | title | `0x004ECDE8` |
| end | 00551718 | 260 | title | `0x004ECDE8` |
| end | 00555534 | 184 | title | `0x004ECDE8` |
| end | 005809E4 | 8 | title | `0x004A0D58` |
| end | 00580A18 | 32 | title | `0x0010EF18` |
| end | 00583C4C | 580 | title | `0x004ECDE8` |
| end | 00584214 | 340 | title | `0x004ECDE8` |
| end | 005854D0 | 184 | title | `0x004ECDE8` |
| end | 00585830 | 420 | title | `0x004ECDE8` |
| end | 005859D4 | 420 | title | `0x004ECDE8` |
| end | 00588AE0 | 260 | title | `0x004ECDE8` |
| end | 0058BE04 | 184 | title | `0x004ECDE8` |
| end | 0058E8D8 | 64 | title | `0x0049B044` |
| end | 0058E950 | 16 | title | `0x0049B044` |
| end | 0058E960 | 40 | title | `0x0049B044` |
| end | 0058EBC4 | 8 | title | `0x0049B044` |
| end | 0058EC0C | 24 | title | `0x0049B044` |
| end | 0058EC24 | 8 | title | `0x0049B044` |
| end | 0058EDD0 | 8 | title | `0x0049B044` |
| end | 0058EEE8 | 8 | title | `0x0049B044` |
| end | 0058EEF0 | 8 | title | `0x0049B044` |
| end | 0058EF6C | 8 | title | `0x0049B044` |
| end | 0058F214 | 80 | title | `0x004ECDE8` |
| end | 0058FA08 | 68 | title | `0x001BAAF4` |
| end | 0058FA5C | 68 | title | `0x0012F4D4` |
| end | 006880E4 | 124 | title | `0x004ADDA8` |
| end | 00688160 | 124 | title | `0x001BAAF4` |
| end | 0068BAD4 | 80 | title | `0x00297780` |
