# The title and file select's own scene

The scene after the first one is the title screen and the file select in one task, "TaskFileSelect" (made by
`0x00688340`, constructor `0x0029D43C`, 0x158 bytes). It is ported in `src/game/common/file_select.cpp`: the task, its
states, and the holder of its seven screens (`0x007142B0`), with the title's three screens ("The title's screens"); and in
`file_select_room.cpp` which room is behind it and when it changes ("The room behind"). The file select's four screens, the 3D
logo and the camera of the room behind are functions of their own that are not ported, listed at the end; the scene calls them
through one table, `gFileSelectParts`.

## The scene itself

The states are at +0xBC, changed by `0x00661C18`. A frame (`0x0029B698`) looks at the buttons first, then steps the
logo, the state, and from state 1 on the camera and the room behind.

| state | name in the code | what happens | goes on when |
|---|---|---|---|
| 0 | cState_Stanby | nothing | no fader covers the screen (`0x00520A8C`) |
| 1 | cState_TriForce | BGM_TITLE starts over 60 frames; the 3D logo plays its opening, and once it says so (+0x195) the flat logo comes in | the flat logo is in place (`0x0054743C`), or a button |
| 2 | cState_Wait | the title and the "press a button" line play | a button |
| 3 | cState_LogoFadeOut | both logos and the line leave | the 3D logo is asleep |
| 4 | cState_FileSelect | the file select (`0x0029CC88`, not ported) | |

- **What counts as a button:** A, B, X, Y and Start (mask 0x81B, bits 0x1, 0x2, 0x8, 0x10 and 0x800), or a touch
  (bit 1 of the pointer's flags), on the frame it goes down. The other bits do nothing.
- **A button in state 0 or 1 skips the opening**: the logo is moved to its end and the state is 2. A second one goes on.
- **While a fader runs (`0x00520B48`) buttons are not looked at**, in any state. The states go on.
- **State 1 can end by itself, state 2 can't.** Left alone, the title is ended by the room behind: when its camera's
  path is over, it asks for TaskMainGame (`0x0014AA1C`), and the scene is left like any other.
- **Leaving** (`0x0029B8D0`): the camera goes, the screen capture is dropped at once, and each of the file select's four
  screens that is not hidden is hidden at once (`0x001B6B38`).

The base class (`0x001E3228`) is the scenes that have a world: its prepare, enter, frame and exit call the scene's own
in between, and they make, step and drop the world. This scene's own enter (`0x0029B930`) puts Link out of the way, gives the
flags of the room shown, has the scene told as events start and end, and starts the camera's tour (`0x0029B9CC`; docs/file-select.md, "The camera's tours").

## The room behind

The part at +0x138 of the scene (0xFC bytes, made by `0x0029C760`; `src/game/common/file_select_room.cpp`) says which room is behind
the title and the files, asks for it and changes it. The scene steps it after its own state, from state 1 on.

| state | name in the code | what happens | goes on when |
|---|---|---|---|
| 0 | cState_Sleep | nothing | the scene is past its state 0 |
| 1 | cState_Wait | the camera tours the room | the tour is over (below) |
| 2 | cState_FadeOut | the next room is picked; the screen's picture is taken and laid over it | the state's fourth frame: the new room's flags are given, then Change |
| 3 | cState_FadeOut2 | the picture alone, the room as it is | the fourth frame, then Change. Nothing found enters it |
| 4 | cState_Change | the room is asked for (the scene's +0x144) | three frames, and the world is not on its way any more (+0x60 of `0x00709DF8`): the camera starts anew and the picture fades, unless a file is chosen (step 4 on); then Wait |
| 5 | cState_PreFileChange | a gray cover (0.91 of white) comes in over the top screen in 20 frames. The file select's own frame enters it (`0x0029CC88`) | the cover is all in, before its last frame of holding: it is held there and the flags are given, then FileChange |
| 6 | cState_FileChange | the room is asked for | as Change, but it is the cover that is let go; the rooms shown so far are forgotten but for this one |

**The end of the tour** (`0x0029C5C8`), when the camera is at the end of its path or past it:

- with a file chosen (the scene's step 4 on) the same tour starts again;
- with the files on the screen another room is picked;
- on the title, the main game is asked for at kind 8, number 9, with the black fader, which goes out over 120 frames this once
  instead of 30. The tour starts again when that was taken, so the camera does not stand still while the screen goes black.

**The pick** (`0x0029C0B8`). Six lists of rooms, one for each part of the story: the latest of five event flags the chosen file has
says which. The table at `0x006A4A88` has the counts and flags (read from code.bin); the rooms are written by the static
initializer `0x005CAAD4`. They are fewer than the 27 rooms with flags of their own (docs/stages.md): kinds and numbers in hex.

| from the event flag | rooms (kind, number) |
|---|---|
| the start | 0,11 0,1A |
| 0x69 | 0,11 0,1A 0,14 |
| 0xD2 | 0,11 0,1A |
| 0x134 | 0,11 0,18 0,14 0,F |
| 0x19A | 0,11 0,18 0,14 0,D 0,1 0,6 0,F |
| 0x1FE | 0,11 1,11 0,18 0,14 0,D 0,1 0,6 0,F |

A room is drawn, and turned down when it is among the last ten shown. The game numbers the rooms in a ring and takes the drawn number
out before it draws again, as if to never draw one twice. But it uses the drawn place itself as the room's, not the number that
lies there, so each room turned down leaves the *last* of the list out of the next draw instead. A room late in the list can
only come early in the draw, and the draw can run out with a room not shown yet. When it runs out, all that were shown are
forgotten and any room but the present one is drawn. Ours does the same.

**Link** is put at (1000, 1000, 1000) as the scene and state 1 are entered (`0x001DBE44`), far from any room, and the lights that
follow him are moved along (`0x003879AC`).

## The title's screens

Three nodes of the interface, each with one layout from Lyt_Menu (`src/game/common/layout_holder.cpp`). Their
animations, as each constructor hands them out:

| screen | made by | comes in | while there | leaves |
|---|---|---|---|---|
| Mn_TitleT, the black and the copyright line | `0x00487038` | `Out` of G_BGBlack_00 held at its end (`0x00487030`) | `In` of G_Copyright_00 once the title waits | `Out` of G_Copyright_00 |
| Mn_TitleLogoT, the flat logo | `0x00489264` | `InTitle` | then `InTriForce`, its flash, with a sound | `Out`, when told: nothing ported tells it |
| Mn_TitleB, the backdrop and "press a button" | `0x00486EE8` | held at the start of `In` | `In`, and `Wait` looping | `In` backward, `Wait` stopped |

- Mn_TitleT's first animation, `In` of G_BGBlack_00, is the node's way in by the base class, but the class's own start
  only holds the black's `Out`, so coming in never plays it. A node sent back the way it came would, backward.
- Mn_TitleB's `Out` is bound and handed to nothing: the constructor gives the node no way out, and the line leaves by
  playing `In` backward (`0x002DFC2C`).
- The logo layout has a pane `N_JP_00`, which the constructor hides.
- Each screen's slot +0x00 is sead's type check (`0x0057C940`, `0x0057D058`, `0x0057C8E0`), C++'s own here.
- Making Mn_TitleT or Mn_TitleB takes over 0x1800 bytes of the heap, of which they keep under 0x1000 (their text boxes).

## A file handed out

A save slot is not what the game plays from: `0x004C3A70` copies its parts to the objects that keep them while playing.
The title does this for the file used last, as soon as the scene is prepared, so the room behind it can look as the
player left it.

- Nothing is handed out before the saves are read, with no StreetPass manager, or with no game object at `0x00709DF8`.
- **The place is checked first** (`0x00320B74`): kinds 0 to 0x1A but not 6, and a number under the kind's count of maps
  (`0x0070C8E0`). Any other becomes kind 2, number 0, "LocationName/loc_name_linkhouse". A file never played has kind 8,
  number 0 (`0x0054D224`); that passes.
- 20 bytes at +0x360 + 0xF0 of the slot are an order. If a number from 0 to 19 is missing they become 0 to 19 in order
  (`0x0051C84C`), and the byte after them is held under 5. That is only done in the main game (`0x0014A664`).

## Where it stops

The scene is made whole. Its first stop, and the program's (run on the dump, hidden, after 182 steps), is after Link is made (docs/link.md), inside the world's making: the first
sounds asked for by a name, `0x0010F9AC` (what the actors' own files say, `0x00324AC4`, is ported: docs/stages.md, "The player's profiles"; so are the lights, `0x00271494`: docs/lighting-setup.md, "A place's light"; the collision's loader, docs/collision.md; and Link himself, whole); past it, in the scene's own prepare, the file select's screens and `0x0019CDBC`, StreetPass's part of a file handed out.
The tests answer the calls below and go on past them.

| what | addresses |
|---|---|
| the file select's guide screen | `0x00475CC4` |
| what a press in the list does (docs/file-select.md) | `0x004576CC` and more |
| the 3D logo | `0x0025FCB4`, `0x0025F9FC`, `0x006600C4` |
| the world | `0x004EF418`; and the stops inside the making of the world (docs/world-frame.md) |
| a file handed out | `0x004C6A78` (StreetPass at play), `0x002554A0` (the flags in the main game) |
| the main game asked for | its task, factory `0x00688254` |

`startup_scene_change` has the title made by the task manager as the first scene goes (docs/first-scene.md, "The scene goes"), with
these answered.

The scene's other tests answer the camera's three functions too (`0x0029B9CC`, `0x00122C78`, `0x00122E08`); `title_tour` runs them, each tour to its end, and the title left alone
from its start until it asks for the main game. `camera_tour` runs the camera by itself.

Not checked: the file select's other screens and buttons, and the logo; the tests' stand-ins only record what they
are told, and `title_room` sets the camera's path and the world's way by hand. The world around the scene is the real one, made, compared and left. Nothing here has been drawn: the title's screens are compared by their memory, animations and panes.
