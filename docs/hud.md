# Our HUD

The 3DS drew the game on the top screen and its second screen held the items and menus. This game has one screen; the touch screen is the menu (docs/menu.md)
and this is the HUD over the game: hearts, the rupee counter, the energy gauge and the X and Y items, all from the game's own layouts in your copy. It runs in
the viewer for now (`albw_viewer --hud`, docs/viewer.md) on stand-in values; the game fills them later. Presentation only: nothing here is the game's logic.
docs/game-menus.md maps the original's own code for it.

## The art, element by element

Every layout below is in `Lyt_Game.arc` (the item icon part in `Lyt_Common.arc`) and is read from the player's copy at run time. Layout coordinates are pixels from
the layout's center, y up. "Checked" means looked at in the layout dump and in a picture drawn from it; no code address settles any row (see "Not traced").

| Element | Layout and parts | What we found |
|---|---|---|
| Hearts, the positions | `Gm_MainGameSceneT` (400 by 240) holds `L_Heart_00` to `L_Heart_18`, each the part `Gm_HeartInactive` (16 by 16), and `L_Heart_19`, the part `Gm_HeartActive` (32 by 40). 20 positions in two rows of ten, 14 apart: x from -154, y -107 for the first row and -121 for the second. | The code builds the pane names with `L_Heart_%02d` and `P_Heart_%02d` (strings at file offsets 0x340870, 0x364C58 and 0x36F7E8 of code.bin), so it walks the hearts by number. |
| A full or empty heart | `Gm_HeartInactive`, animation `State` (1 frame): frame 0 is the dark empty heart, the last frame the red full one. | Checked, drawn at both frames. |
| A heart with quarters | `Gm_HeartActive` (a 32 by 32 frame around an 18 by 18 heart), animations `Life0-1`, `Life1-0`, `Life1-2`, `Life2-1`, `Life2-3`, `Life3-2`, `Life3-4`, `Life4-3` (3 or 4 frames each). They swap the heart's mask: the last frame of `Life0-1` is empty, of `Life1-2` one quarter red, `Life2-3` half, `Life3-4` three quarters. `Life3-4` frame 0 is full. | Checked, drawn at each frame. The names are in code.bin at file offsets 0x4B91A8 to 0x4B91E4. We take a quarter count N from the animation that ends on N, and draw it with the 18 by 18 look; which of the paired animations the game plays for damage and which for healing is not traced. |
| Rupee counter | `Gm_RupeeT` (400 by 240): branch `N_Rupee_00` holds the frame `P_Frame_00`, the icon `P_RupeeIcn_00` and `P_RupeeIcn_01`, and `L_Num_00`, the part `Gm_RupeeNum`. The other branches (`N_KimoB_00`, `N_KimoY_00`, `N_KimoP_00`, `N_Kinsuta_00`, `N_GameCoin_00`) are other counters and are left out. | Checked. The layout puts the panel against the screen's top right corner for its slide in; we move `N_Pos_00` and `N_InOut_00` to the layout's center and draw the 98 by 31 pixels it covers (measured from a picture). |
| Rupee digits | `Gm_RupeeNum`: four digit panes `P_Num_00` to `P_Num_03` (ones place first), one group each (`G_Num_00` to `G_Num_03`), one texture strip `RP_Num_01`. Animations `Wait0` to `Wait9` rest a digit group on that numeral; `To0` to `To9` roll to it (5 frames). | Checked: `Wait<d>` on a group shows `<d>` on that pane. The wallet's top is 9999 (docs/saves.md: the add clamps at 0x270F), which the four places hold. |
| Energy gauge | `Gm_HangonGauge` (the gauge, 32 by 92) and `Gm_HangonGaugeL` (the larger one, 32 by 100, with the power-up windows). Animation `Progress` (100 frames, 150 for the large one): frame 0 is full, the last frame empty. | Checked, drawn at frames 0, 25, 50, 75 and 100. In the 3DS layout the gauge sits at the left, x -180, y -73 (`L_HangonGauge_00`, `L_HangonGaugeL_00` in `Gm_MainGameSceneT`). Which of the two the game uses and when is not traced; our state has a switch. |
| The X and Y items | `Gm_SelectItemRootBtn`, the button of the items page: a round slot `P_Btn_00`, the badge `P_BtnIcon_00` (texture `ISS_XbtnIcon_00`, `ISS_YbtnIcon_00` for Y) and `L_Item_00`, the part `Cm_ItemIcon` whose picture is the item's `II_*` texture. Drawn in its `Normal` state. | Checked. **The 3DS top screen did not show the X and Y items: they were buttons on the touch screen. These slots reuse the items page's button art; they are ours.** |

Not in the HUD yet: the A button (`Gm_DoButton`, with "Pick up" and the like), the small keys (`Gm_Key`, `L_Key_00` to `L_Key_04`), the timers, the item select column
(`Gm_MainSystemItemT`).

## Where it is drawn

Each element is its layout posed for the values, drawn by the layout renderer at a whole-number scale and put at the place `shared/hud.toml` gives: an anchor corner,
a gap from its two edges, a scale and an on/off switch per element. The defaults follow the brief: hearts top left, the rupees under them, the gauge beside the hearts,
the X and Y slots top right. The 3DS put the hearts at the bottom left; that is not kept. Under the menu the HUD is hidden (`under_menu = "hide"`) or drawn at
`dim_percent` (`"dim"`). Text for the HUD is none: the counter is the game's own digit strip.

## What feeds it

`HudState` (src/platform/ui/hud.h) is the whole interface: `max_hearts`, `quarters`, `rupees`, `energy`, `energy_max`, `gauge_large`, `x_item`, `y_item`.
Where the save has a field its meaning is the save's (docs/saves.md, "What a slot holds"): life is the byte at player block +0 in quarter hearts, the maximum is the byte
at +1 (a heart container is four of it; the file select counts `byte >> 2` hearts, up to 20), rupees are the 16-bit value at +0xCE (at most 9999) and the equipped slots
the signed bytes at +0xC8 (X) and +0xC9 (Y), -1 for none, below 0x18. The energy gauge's value is not in `save_progress` and is not traced. The pieces:

- Hearts: position `i` is full when life reaches `4 * (i + 1)`, empty when it does not pass `4 * i`, else it holds the quarters over.
- Rupees: the value held to 0 to 9999, four places, ones first.
- Gauge: `energy * 1000 / energy_max`, and the `Progress` frame is `frames * (1000 - fill) / 1000`.

## Not traced (nothing here is claimed about the game's code)

- The controllers that choose these animations: which `Life` animation the game plays when life drops or rises, when the heart effects (`Gm_HeartEffects`, `FullEffects`) play,
  how the digits roll (`To<d>`), and when the gauge appears (`Gm_HangonGauge_In`, `AppearHangonGauge` in `Gm_MainGameSceneT`). The animation names are in code.bin as plain strings but no
  pointer to them was found by scanning the file for their addresses: the names are built into objects by start-up code.
- What the 3DS drew in the rupee counter's blank places: the layout is built for four digits, so we draw four (`leading_zeros` in the file turns it off).
- Which equipped slot is which item: the item icons in `shared/hud.toml` are stand-ins for slots 0 to 9.
- The placement of the partly filled heart: `Gm_MainGameSceneT` puts one `Gm_HeartActive` at position 19; we draw the partial heart at its own position with the same art.
