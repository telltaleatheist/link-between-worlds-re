# The one-screen menu

The 3DS has two screens; this game has one. What the touch screen showed is the menu: pages you flip through with L and R, drawn over the game.
This is the first version. It runs in the viewer (`albw_viewer --menu`, docs/viewer.md) with a stand-in dimmed color where the game view will be.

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
| Next or previous page (wrapping at the ends) | R / L |
| Move between a page's buttons | D-pad |
| Press the highlighted button (for now it shows its name) | A |
| Close the menu | B |

The buttons are the ones in the settings file (docs/input.md): Select is whatever key or pad button you bound to "select". Left and right on the
right stick as page turns, and the left stick moving the highlight, wait for the stick reading the viewer does not have yet: not done.
Start is left alone: it does what it always did in the game.

## Changing the pages

`shared/menu.toml` lists them. Each `[page.<name>]` gives the layout of the touch-screen page (docs/touch-screen.md names them) and the key in
`shared/strings.csv` of the word for the header. The pages are in the order of the file: move a table to move a page, delete one to drop it.
A page the player's copy has no layout for is left out, and the viewer says so. `slide_frames` under `[menu]` is the slide's length in steps,
0 to 60; 0 turns the page at once.

The header words are ours and live in `strings.csv` (`menu.page.map`, `menu.page.items`, `menu.page.gear`, `menu.hint`), so a translation is a
spreadsheet column.

## How it is built

`src/platform/ui/menu` is the model: the page list, open or closed, the current page, the slide's progress. It knows nothing of pictures
(tests/ui/menu_tests.cpp). The viewer draws it: the header, the page at `largest_scale`, the slide as two copies of the page side by side
moved with the progress. The picture is 400 pixels wide (the top screen's width) and 260 tall: the header's 20 above the page's 240. Where the
real game view and the HUD go, and how the header sits over them, is for the stories that bring them.

Not done yet: the map page's own buttons (the Maiamai map, zoom, Irene's bell do nothing), game state in the pages (the item grid shows the
layout's placeholder icons), the corner "[X] to skip" prompt.
