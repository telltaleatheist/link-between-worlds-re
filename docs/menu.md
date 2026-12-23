# The one-screen menu

The 3DS has two screens; this game has one. What the touch screen showed is the menu: pages you flip through with L and R, drawn over the game.
This is the first version. It runs in the viewer (`albw_viewer --menu`, docs/viewer.md) with a stand-in dimmed color where the game view will be.
docs/game-menus.md maps the original's own code behind these pages, and says where it needs a touch.

## What you see

- **Closed:** the game view (for now a plain dark color) and a corner hint, "Select: menu".
- **Open:** a strip along the top names the pages, the current one underlined in yellow. Under it is the page, drawn from your own copy exactly as
  the touch screen showed it, centered at the largest whole-number size that fits. Its buttons and animations are as the game leaves them when the
  page opens (docs/touch-screen.md, "What a page shows when it opens").
- **Turning a page:** the old page slides out and the new one slides in. The slide is 8 steps (about an eighth of a second) unless the page list says otherwise.

## The controls

| What | Button |
|---|---|
| Open or close the menu | Select |
| Next or previous page (wrapping at the ends) | R / L, or the right stick left or right |
| Move between a page's buttons | D-pad, or the left stick |
| Press the highlighted button (for now it shows its name) | A |
| Close the menu | B |

The buttons are the ones in the settings file (docs/input.md): Select is whatever key or pad button you bound to "select". Start is left alone: it
does what it always did in the game.

**The sticks.** `PadState` carries both analog sticks (`lstick_*` and `rstick_*`, -32767 to 32767, y up) whatever the Circle Pad is mapped to; the
game never reads them. The same dead zone and outer limit as the Circle Pad apply (`deadzone` and `outer` under `[gamepad]`). On the keyboard, the
keys bound to `cpad_*` (the arrows) are the left stick, and `rstick_up`, `rstick_down`, `rstick_left` and `rstick_right` (default: the keypad's 8, 2, 4
and 6) are the right stick. In the menu a stick pushed `stick_threshold` percent (default 50) of its travel counts as a push, and a held stick repeats:
it waits `repeat_delay` steps (default 24, 0.4 s), then repeats every `repeat_interval` steps (default 6, 0.1 s). All three are under `[gamepad]` in the settings.

## Changing the pages

`shared/menu.toml` lists them. Each `[page.<name>]` gives the layout of the touch-screen page (docs/touch-screen.md names them) and the key in
`shared/strings.csv` of the word for the header. The pages are in the order of the file: move a table to move a page, delete one to drop it.
A page the player's copy has no layout for is left out, and the viewer says so. `slide_frames` under `[menu]` is the slide's length in steps,
0 to 60; 0 turns the page at once. `skip_page` and `skip_button` under `[menu]` set the skip prompt below.

The header words are ours and live in `strings.csv` (`menu.page.map`, `menu.page.items`, `menu.page.gear`, `menu.hint`), so a translation is a
spreadsheet column.

## How it is built

`src/platform/ui/menu` is the model: the page list, open or closed, the current page, the slide's progress. It knows nothing of pictures
(tests/ui/menu_tests.cpp). The viewer draws it: the header, the page at `largest_scale`, the slide as two copies of the page side by side
moved with the progress. The picture is 400 pixels wide (the top screen's width) and 260 tall: the header's 20 above the page's 240. Where the
real game view and the HUD go, and how the header sits over them, is for the stories that bring them.

## The skip prompt

The game offers to skip a cutscene with a button on the touch screen: the layout `Cm_SkipB` (docs/touch-screen.md, row 14) with one touch pane,
`B_SkipBtn_00`. From the game's code (USA `code.bin`; addresses are the code's):

- The page's controller is built at 0x00485A0C. It binds the layout's animations `In`, `Out`, `TouchOn` and `TouchDecide` (0x00485D70 to 0x00485D88) and the
  pane `B_SkipBtn_00` (0x00485D90), and it has four states: `cState_Wait`, `cState_BtnIn`, `cState_BtnWait` and `cState_BtnOut` (the table at 0x006A5894).
  Two places build it, at 0x005196B4 and 0x0051A878; what those two are (which cutscene managers): not traced.
- `Wait` (enter 0x004857A8, exec 0x004858B8) plays `In` and then waits for a press in an input word. It only goes on when the scene byte read by 0x004B083C is
  8 or 0x26 (what those scenes are: not traced). Which button the word holds (the exec tests 0x800 on one path and 0x881B on the other): not traced, so
  whether the game accepts a hardware button here at all is not known; the touch is what is traced.
- `BtnWait` (exec 0x00485648) asks the touch layer whether `B_SkipBtn_00` is touched (0x00522958 and 0x004077E4), plays `TouchOn` while it is, and on release
  plays `TouchDecide` and goes to `BtnOut`.
- `BtnOut` (exec 0x00485628) waits for that animation to end and calls 0x004B086C, which sets a byte (+0x2403) of the object the global at 0x00709DF8 points
  to and clears pending entries. What reads that byte and so skips the scene: not traced.

So the skip page is shown for a scene the game marks as skippable, the button is a touch of `B_SkipBtn_00`, and the result is that one flag. The prompt:
on this page the viewer draws "[X] Skip" in the bottom right corner (`menu.skip` in `strings.csv`; the button is `skip_button` in `menu.toml`, named as the
3DS button it stands for), and pressing that button shows the page's button's name, as A does. No game code acts on it yet. In the viewer, X and Y keep their
music jobs everywhere except on this page, where the skip button wins.

The map page has our own buttons, drawn under the map: the Maiamai markers, zoom, the Hyrule and Lorule switch and Irene's bell (docs/map.md; settings in the
`[map]` table of `menu.toml`). On that page the right stick pans a zoomed-in map instead of turning pages.

Not done yet: game state in the pages (the item grid shows the layout's placeholder icons), the corner "[X] to skip" prompt.
