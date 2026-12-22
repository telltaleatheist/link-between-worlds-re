# The title and file select's own scene

The scene after the first one is the title screen and the file select in one task, "TaskFileSelect" (made by
`0x00688340`, constructor `0x0029D43C`, 0x158 bytes). It is ported in `src/game/common/file_select.cpp`: the task, its
states, and the holder of its seven screens (`0x007142B0`), with the title's three screens ("The title's screens"). The
file select's four screens, the 3D logo, the camera and the place behind are functions of their own that are not ported,
listed at the end; the scene calls them through one table, `gFileSelectParts`.

## The scene itself

The states are at +0xBC, changed by `0x00661C18`. A frame (`0x0029B698`) looks at the buttons first, then steps the
logo, the state, and from state 1 on the camera and the place behind.

| state | name in the code | what happens | goes on when |
|---|---|---|---|
| 0 | cState_Stanby | nothing | no fader covers the screen (`0x00520A8C`) |
| 1 | cState_TriForce | BGM_TITLE starts over 60 frames; the 3D logo plays its opening, and once it says so (+0x195) the flat logo comes in | the flat logo is in place (`0x0054743C`), or a button |
| 2 | cState_Wait | the title and the "press a button" line play | a button |
| 3 | cState_LogoFadeOut | both logos and the line leave | the 3D logo is asleep |
| 4 | cState_FileSelect | the file select (`0x0029B930`, not ported) | |

- **What counts as a button:** A, B, X, Y and Start (mask 0x81B, bits 0x1, 0x2, 0x8, 0x10 and 0x800), or a touch
  (bit 1 of the pointer's flags), on the frame it goes down. The other bits do nothing.
- **A button in state 0 or 1 skips the opening**: the logo is moved to its end and the state is 2. A second one goes on.
- **While a fader runs (`0x00520B48`) buttons are not looked at**, in any state. The states go on.
- **State 1 can end by itself, state 2 can't.** Left alone, the title is ended by the place behind: when its camera's
  path is over, it asks for TaskMainGame (`0x0014AA1C`), and the scene is left like any other.
- **Leaving** (`0x0029B8D0`): the camera goes, the screen capture is dropped at once, and each of the file select's four
  screens that is not hidden is hidden at once (`0x001B6B38`).

The base class (`0x001E3228`) is the scenes that have a world: its prepare, enter, frame and exit call the scene's own
in between, and they make, step and drop the world.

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
The title does this for the file used last, as soon as the scene is prepared, so the place behind it can look as the
player left it.

- Nothing is handed out before the saves are read, with no StreetPass manager, or with no game object at `0x00709DF8`.
- **The place is checked first** (`0x00320B74`): kinds 0 to 0x1A but not 6, and a number under the kind's count of maps
  (`0x0070C8E0`). Any other becomes kind 2, number 0, "LocationName/loc_name_linkhouse". A file never played has kind 8,
  number 0 (`0x0054D224`); that passes.
- 20 bytes at +0x360 + 0xF0 of the slot are an order. If a number from 0 to 19 is missing they become 0 to 19 in order
  (`0x0051C84C`), and the byte after them is held under 5. That is only done in the main game (`0x0014A664`).

## Where it stops

In the program the scene stops in its constructor, at `0x0029C760`: the place behind it. Past that, the next stops are
`0x004C8C3C`, the first thing its base's prepare calls for the world, and in the scene's own prepare the file select's
screens and `0x0019CDBC`, StreetPass's part of a file handed out. The tests answer the calls below and go on past them.

| what | addresses |
|---|---|
| the file select's frame, file and guide screens | `0x0045E644`, `0x00475CC4`, `0x0045020C` |
| the list's buttons, `draw`, handlers and slots (docs/file-select.md) | `0x00474FCC`, `0x00481F98`, `0x00482360`, `0x00482800` and more |
| the 3D logo | `0x0025FCB4`, `0x0025F9FC`, `0x006600C4` |
| the place behind and the camera | `0x0029C760`, `0x0029C430`, `0x00122C78`, `0x00122E08`, `0x0029CC88` |
| the file select's steps | `0x0029B930` |
| the world | `0x004C8C3C`, `0x004EFB10`, `0x004EF418`; and the stops inside the making of the world (docs/world-frame.md) |
| a file handed out | `0x0019CDBC` (StreetPass), `0x00320DB0` (the file's name), `0x004C6A78` (StreetPass at play), `0x002554A0` (the flags in the main game) |
| never reached | `0x002DFC88` (the holder of the screens deleted) |

`startup_scene_change` has the title made by the task manager as the first scene goes (docs/first-scene.md, "The scene goes"), with
these answered.

Not checked: the file select's other screens and buttons, the logo and the place behind; the tests' stand-ins only record what they
are told. The world around the scene is the real one, made, compared and left. Nothing here has been drawn: the title's screens are compared by their memory, animations and panes.
