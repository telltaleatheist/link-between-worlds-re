# The game's own play screen, touch screen and menus

Written 2026-12-23 (ALBW-434) as a survey: nothing in it is ported unless it says so. The owner of the windows (G3), the play screen, its hearts and its keys (G1), "The touch button" and "The fissures' marks" (G5) are. It maps the original's code behind what a player sees in the main game: the hearts and
the rupees over the picture, the map, Items, Gear, pause, game over, and the small windows that come and go. How those pages look is in docs/touch-screen.md, docs/hud.md, docs/menu.md and docs/map.md;
the scene around them is in docs/world-frame.md, the file select in docs/file-select.md, the message window in docs/first-scene.md.

"**Ran**" means seen in the original, in the test harness. "**Read**" means read in the code and never seen running. Sizes are bytes of the original's code. A function is **open** when neither the main
branch nor a branch already accepted for it has it.

## In short

- **One object owns every window of the main game**: the one at `0x007142C8`. It makes about ten windows for as long as the scene lasts, others for each place, and keeps three slots that hold one of 27 small windows each.
- **Every one of the player's 147 layout files is accounted for.** 39 are parts of others. Of the 108 that stand alone, 102 are named by code and tied to a class. Six are named nowhere in the program:
  `Cm_AbtnIcon`, `Cm_StandardDecideBtn`, `Cm_StandardIconDecideBtn`, `Gm_Heart`, `Gm_PointingMarker` and `Gm_SelectItemEmptyBtn`.
- **Items, the bell's map, Pause and Gear's cells already work by buttons alone** (ran). Only opening Gear and the bell, the whole of the field map and the dungeon map, the pins and the skip button need a touch.
- **Four places need a position, not just a touch**: where the map is zoomed in, how far it is dragged, where a pin is let go, and the wheel of items on X and Y. The rest only ask "was this button touched".
- **Closing a menu writes little.** X and Y go to Link himself when Items closes. Pins stay in the window owner. Nothing in the runs wrote to the save data.
- **305,016 bytes in 1,294 functions, cut in 51 stories.** The first three give hearts, keys, the gauge and rupees; the first two of them are done.

## The owner of the windows

`0x0051CC00` (384 bytes) makes it, through `0x0051AA64`; the binary calls it "UIMgrGame". docs/world-frame.md has who calls it. All of this ran unless it says "read".

| when | function | what it does |
|---|---|---|
| the scene is made | `0x005191F4` | makes the windows that last: the base page (+0x80), two dimming screens (+0x84, +0x88), the play screen (+0xE4), Pause (+0xEC), Game over (+0xF0), the wipe (+0xF4), the mini-games' common text (+0x110), the duel's holder (+0x12C), the rupee count (+0x130) |
| a kind of place is made ready | `0x00519594` | the windows of that kind only: the shops', the mini-games', Mother Maiamai's (those were read) |
| a place is made ready | `0x0051A350` | the item frame, the item guide, the wheel of items; on a field the pins, their menu, the marks and the edge arrows; in a dungeon its name and floor; in a cutscene the skip button. Then the base page makes the map (`0x0043C870`) |
| each step | `0x0051C3C8` | the slots and the hiding of the play screen |
| a place is left | `0x00518D08`, `0x0051C900` | lets go of them, and of their archives |

**Which map there is** goes by the kind of place ([`0x00709DF8`]+0x18): the field map for kinds 0 to 5 and 0x16 to 0x1A, the dungeon map for 9 to 0x15, none for the others.

**What of the owner is ported** (G3: `src/game/common/play_ui.h`, `Object007142C8` in `world_objects.h`): how it is made, the lasting windows made in their order, its step and the question when the play screen hides. The play screen, the two dimming screens, the mini-games' common text, the duel's holder and the rupee count are made for real. The base page (`0x0043E278`), Pause (`0x00442EAC`), Game over (`0x0046C0FC`), the wipe (`0x00462CB0`) and the rupee count's parts (`0x004B92E4`, in no story below) are a table of makers, `gPlayUiParts`, that stop at their addresses until they are ported; the rupee count's states for the item screen (`0x001E3270`, `0x001E3304`, `0x001E3338`, `0x001E3688`) stop too. `0x00518CCC` of G3's row is the stage's and is not part of this.

**Making them** (`0x005191F4`): nothing is made while the engine's +0x25 is set, the duel's holder apart. Otherwise the game's layouts' archive (8) is loaded, a frame heap ("UIMgrGame") takes what is left of the current heap, the slots' shared message heap (0x11800 bytes) is made, then the windows, each put in the interface's list of nodes; at the end the frame heap is cut down to what was taken.

**Each step** (`0x0051C3C8`, nothing while the engine's +0x25 is set): the rupee count's step; the play screen is asked out or back in; the first dimming screen is asked in while any of 0x238 of +0x33E is on, unless +0x118 is set; the bits 0x24 are cleared.

**When the play screen hides** (`0x0058DDB0`), asked in this order, the first yes ending it: one of the bits 0x107 of +0x33E; a window of the first slot is up, unless its +0x88 is 2; the room is of kind 8 or 0x26; Game over's +0xC5; the duel's window is up; +0x114 is not null; the race on (+0x70 of the object at `0x0070D858`, docs/world-frame.md) is kind 0, or kind 5 while its signed byte +0x2E2 is not above +0x2E3 (with no race, kind 9, it stays). That last question was read, and compared with the original on made-up values; it was not seen in play.

### Three slots, one window at a time each

Asking a slot for another kind closes the one that is there. Each has a table of makers.

| slot | table | the kinds |
|---|---|---|
| +0x20 | `0x007142E0`, 17 | 0 the normal message window; 1 Zelda's; 2 and 3 the dark ones of Lorule; 4 one without a name of its own here; 5 Shadow Link's; 6 the hint ghost's; 7 the great fairy's; 8 not looked at; 9 the system's, with the save icon; 10 to 12 signs; 13 to 15 what you got, in gold, silver and bronze; 16 the story's card |
| +0x54 | `0x00714368`, 6 | 0 the shop's lesson, 1 the rental shop's, 2 the bell's choices, 3 Gear, 4 the Maiamai map of Hyrule, 5 the one of Lorule |
| +0x70 | `0x00714398`, 4 | texts on the top screen: 0 an item's, 1 the slide bar's lesson, 2 a piece of gear's, 3 the bell's places |

### How a window lives

Every window is a node (docs/first-scene.md): state 0 hidden, 1 coming in, 3 shown, 4 going out, and the next state asked for beside it. The open menus stand in a stack (`0x0070B850`), and only the top one gets buttons. A touch
goes to the smallest order number under the finger. A button that can be touched has the states Idle, Push, Pop and Invalid (`0x0028BE38`, table `0x006DB9F0`). It may also have a **shortcut**: a pad button that does the same.
The page's code only looks at two bytes of it: pushed (+0x5E) and done (+0x5F).

### The touch button

Ported (`src/game/common/ui_touch_button.h`). Three classes, each made from a node with an input object (docs/file-select.md):

| class | table | what it is |
|---|---|---|
| the touch button, `0x002BF520` | `0x006DB9F0` | the machine alone. How it looks is left to six slots, +0x40 to +0x54. The dungeon map's arrows (`0x00484238`) are made straight from it |
| the menus' button, `0x0028BE38` | `0x006DA3C4` | that, with a layout: a part of its page's. Items, Gear, the bell, the bell's OK, Cancel and Back, and the pages' Close are this |
| the one turned on and off, `0x002BFBF0` | `0x006DBA50` | a machine of its own with the same four states. The map's glass (`0x004729B8`) and the Maiamai map's switch (`0x0047EA88`) are made from it |

**The menus' button** has three animations: TouchOnOff (0), TouchDecide (1) and Disable (2).

| state | what it does | next |
|---|---|---|
| Idle | TouchOnOff at its start. It can be touched, if +0x5C says so | touched, and for the first frame: Push. By its pad button: it stays (below). Neither while its animation goes on |
| Push | TouchOnOff forward | let go of on it, or its pad button: Pop, as a decision. No longer touched: Pop, as nothing. Either waits for the animation |
| Pop | a decision: `SE_S_DECIDE`, **pushed**, and TouchDecide. Nothing: `SE_S_CANCEL`, and TouchOnOff played back. It can't be touched | the animation over: Idle, and after a decision **done** |
| Invalid | Disable. It can't be touched | none by itself |

**The two bytes last one step.** Each step of the button clears pushed (+0x5E) and done (+0x5F) before anything else, so a page must look at them after the button's step and before the next one. A touch gives pushed first, and done
when the animation ends. The other bytes: +0x5C it may be touched, +0x5D it was let go of on it.

**To press it without a touch:**

- **Its shortcut, as the original does.** +0x6C holds the console's buttons that press it. It is copied to the input object's +0x10 when the button comes in (slot +0x14, `0x0028BC54`), and taken away when it is hidden. The menus' step then sets
  flag 4 in the input object (+0x16) whenever one of those is newly pressed. The button must be in Idle with its animation over, and its node shown.
- **By hand:** set flag 4 (`UiInput::kActive`) of its input object **after** the menus' step (`0x00166720`), which clears it in each frame, and before the button's own step. That is all the shortcut does.
- **What happens then:** in that one step pushed and done are both 1 and `SE_S_DECIDE` plays. The state stays Idle and nothing moves in the picture. To show the press as well, a page would have to play it.
- **Asking for a state** (`changeState`) is not a press: Pop entered with +0x5D at 0 is the one that comes to nothing.
- A button that can't be touched (+0x5C at 0) still answers its shortcut in Idle. In Invalid it answers nothing.

**To let it be touched or not:** `0x002BEE80` and `0x002BEE00`. The second leaves one in Invalid as it is; `0x002BF3B0` doesn't. An arrow of the dungeon map that is hidden stays so until it is let again (`0x002BEDE8`).

**The one turned on and off** has +0x5D for on, and its slots come in pairs, for off and for on. Its pushed (+0x5E) is not a page's: it says the finger was let go of on it, and it stays until Idle.
Its done (+0x5F) comes for one step when that press starts to show, and `on` changes only when the animation is over. It makes no sound itself.
**It doesn't answer flag 4**, so it has no shortcut that works. A page of ours sets it with `0x002BF8D4` (on) or `0x002BF950` (off): it changes at once, without done.
To have the whole press, its input object needs flag 8 with +0x08 at 0 in one step, then flag 0x10.

Tested on made-up slots over `Gm_CategoryBtn`, and on the player's `Gm_MainSystemBaseB` (Items, the bell) and `Gm_WarpChoices` (OK).

### The fissures' marks

Ported but for its making and its drawing (`src/game/common/fissure_marks.h`). The survey took this for a cursor. It is what draws the fissures on the field map: one object of 0x2A0C bytes (table `0x006DBAC0`), made by the base page at
`0x0043CC1C` and kept at its +0x15C. **The cursor over cells is another class**, and it was ported with the file select (docs/file-select.md).

- It holds up to 116 marks in two sizes, 8 by 8 and 8 by 16, drawn with `SlitS.tga` and `SlitL.tga` of `World/Layout/Field.ctpk`.
- `0x002C0CF4` puts a mark down at a place, `0x002C0AEC` takes all away. `0x002C0B34` writes them in the set of meshes that is not being drawn and turns to it. A mesh has room for 29 of its size; more are left out.
- Its step (`0x002C0938`) moves a phase on by 0.003 and makes the color from it: three sines, a third of a turn apart, so it goes round the rainbow in 667 steps.
- `0x002C0AB4` sets how much of each size shows: 1 the small ones alone, 0 the large.
- Left: the constructor `0x002C0FA4` and the set-up `0x002C02C4` (G8), and the drawing `0x002C0E38`, which no story here had. It belongs with them.

## The windows

"Table" is the class's table of virtual functions. "Shows" says when it is up.

| window | layout | made by | table | shows |
|---|---|---|---|---|
| play screen | `Gm_MainGameSceneT` | `0x00440404` | `0x006F16F4` | in play; hides as said above (ran) |
| rupee count | `Gm_RupeeT` | `0x001E38D4` | not looked up | comes in when rupees change: Idle, ItemIn, ItemOut (read) |
| base page | `Gm_MainSystemBaseB` | `0x0043E278` | `0x006F1690` | always, on the touch screen (ran) |
| Items | `Gm_MainSystemItemB` | `0x0047C084` | `0x006F3468` | in the base page's Item (ran) |
| its frame, balloon and text | `Gm_ItemSelectFrame`, `Gm_ItemSelectBaloonB`, `Gm_ItemSelectTextB` | `0x00481A18`, `0x00472C94`, `0x00475B28` | `0x006F3A64`, `0x006F2E50`, `0x006F32C0` | with Items (the frame ran) |
| item guide | `Gm_SelectGuideT` | `0x004445BC` | `0x006F1920` | top screen, with Items (ran) |
| item text | `Gm_MainSystemItemTutorialT` | `0x004864E8` | `0x006F3E24` | top screen, with Items (ran) |
| wheel of items | `Gm_MainSystemItemT` | `0x0046081C` | `0x006F21E0` | top screen, while X or Y is touched in play (made in the runs; its turning read) |
| Items' lessons | `Gm_ExplainItemSetB`, `Gm_ExplainItemMaskB` | `0x0044F7D0`, `0x004873FC` | `0x006F1B5C`, `0x006F40D4` | the first time (made in the runs, showing read) |
| Gear | `Gm_MainSystemCollectB`, `Gm_MainSystemCollectContentsB` | `0x00437E0C`, `0x004639BC` | `0x006F0FB8`, `0x006F252C` | in the base page's Collect (ran) |
| Gear's text | `Gm_MainSystemCollectTutorialT` | `0x004382D4` | `0x006F101C` | top screen, when a cell is picked (ran) |
| Pause | `Gm_PauseT` | `0x00442EAC` | `0x006F1858` | Start (ran) |
| Game over | `Gm_GameOverT` | `0x0046C0FC` | `0x006F2728` | when Link dies (read) |
| field map | `Gm_FieldMap` | `0x0044BB94` | `0x006F1A4C` | on a field, but not with Items or Gear (ran) |
| map switch | `Gm_MapSwitch` | `0x0046A304` | `0x006F26A0` | on the field map, once both worlds are known (ran with every story flag on) |
| pins | `Gm_Pin` x3 | `0x0044E87C` | `0x006F1A90` | with the whole map (ran) |
| stuck pins | `Gm_PinSticked` x20 | `0x00456468` | `0x006F2018` | where they were stuck (ran) |
| pin menu | `Gm_PinMenuWindow` | `0x00472090` | `0x006F2D7C` | a touch on a stuck pin (ran) |
| marks | `Gm_LinkChecker`, `Gm_DestinationIcon` x8, `Gm_RaceGoalIcon` | `0x004552E0`, `0x00481E90`, `0x00454A60` | `0x006F1FB0`, `0x006F3AA8`, `0x006F1F48` | on the field map (made in the runs) |
| edge arrows | `Gm_AreaMapArrow` x4 | `0x0048155C` | `0x006F399C` | close up, where the map goes on (ran) |
| Maiamai map | `Gm_KMapLight`, `Gm_KMapDark` | `0x0046E814`, `0x00461310` | not looked up | the Maiamai button of the map (Hyrule's ran) |
| the bell's choices | `Gm_WarpChoices` | `0x0043A908` | `0x006F1500` | the bell, outdoors (ran) |
| its places | `Gm_WarpBtnL` or `Gm_WarpBtnD` x13, `Gm_WarpIconL` or `Gm_WarpIconD` x13, `Gm_WarpBalloon` x2 | `0x00461E18`, `0x0043A908`, `0x0047D690` | `0x006F2484`, `0x006F1DBC`, `0x006F34EC` | with it (ran) |
| its places above | `Gm_SelectWarpPointT` | `0x004530E4` | `0x006F1E00` | top screen, with it (ran) |
| dungeon map | `Gm_MainSystemDungeonMapB` | `0x00468DB8` | `0x006F2618` | in a dungeon (ran) |
| its floors and icons | `Gm_FloorButton` x4, `Gm_FloorButtonBright`, `Gm_DungeonIconB` | `0x004764BC`, `0x00482A80`, `0x00469C44` | `0x006F3424`, `0x006F3BDC`, `0x006F265C` | with it (ran) |
| dungeon's name, floor | `Gm_DungeonNameT`, `Gm_FloorNumberT` | `0x0043BA8C`, `0x00474334` | `0x006F15C8`, `0x006F31B0` | top screen, on the way in (made in the runs) |
| skip | `Cm_SkipB` | `0x00485A0C` | `0x006F3DC0` | a cutscene (read) |
| the demo's A button | `Gm_DemoAButton` | `0x0047152C` | `0x006F2D18` | a cutscene's place (read) |
| timers | `Gm_AnalogTimerT`, `Gm_DigitalTimerT`, `Gm_TimeUpT` | `0x00480498`, `0x00481858`, `0x00453A7C` | `0x006F37E0`, `0x006F3A00`, `0x006F1E64` | races and mini-games (read) |
| results | `Gm_GiriGiriResultT` | `0x00483908` | `0x006F3C34` | after them (read) |
| Octoball Derby | `Gm_StadiumT`, `Gm_StadiumB` | `0x0046D150`, `0x0046CAF8` | `0x006F27F0`, `0x006F278C` | there (read) |
| counter | `Gm_SellKimoT` | `0x004512A8` | `0x006F1D58` | where something is sold by number; which shop is not checked (read) |
| Mother Maiamai | `Gm_SelectPowerUpT`, `Gm_MaskKinstaBtn` | `0x0046E07C`, `0x00438AC0` | `0x006F2854`, `0x006F149C` | there (read) |
| shop lessons | `Gm_ShopTutorialB`, `Gm_RentalShopTutorialB` | `0x00486984`, `0x00488DC8` | `0x006F3E88`, `0x006F4208` | Ravio's shop (read) |

**Not in the table:** the message windows (docs/first-scene.md has the first; names in `0x00713DB8` to `0x00713DDC`, signs `0x00713D80` to `0x00713D88`, what you got `0x00713C60` to `0x00713C68`), the StreetPass duel's
(`Gm_SRC...`, `Gm_CongratulationWindowT`), the credits', and the title's and file select's.

### The play screen

**A player sees** hearts, the energy gauge, small keys, X and Y, and rupees. There is nothing to press.

**All of the screen is ported** (G1 and G2: `src/game/common/play_screen.h`, `heart_row.h`, `energy_gauge.h`, `action_prompt.h`), and what follows was compared with the original on the player's own layouts.

It has no states of its own, and three of its pieces do: the heart that fills Wait, Down, Up; the energy gauge Plus, DownLoop, DownOnce, Minus, EventStart, MaskWait; the A button's prompt Invalid, Validate, Valid, Invalidate.
The rupee count is a window of its own (`0x001E38D4`, G3).
**It reads** Link (`0x0070FB60`) at each step and writes nothing back: his life and the most it can be (Player +0x598 and +0x599, four to a heart), two counts of keys (+0x431 and +0x430), and how good his item 0x26 is, which picks the larger gauge.
That the keys are the small keys is our reading of the layout; what tells the two kinds apart in play is not checked.

#### How the hearts move

There are twenty places in two rows of ten. **Nineteen hearts only ever show full or empty, and one, the one that beats, is moved to wherever life stands.** It alone can show quarters.

- **Life changes a quarter at a time.** When what the row shows isn't Link's life, the beating heart plays a short animation from one quarter to the next (`Life2-3` and so on; up, they are played backward), then looks again. More than a heart
  behind on the way up, it goes twice as fast until it has caught up. On the way down the speed is always the same.
- **At the end of a heart it moves on.** It stops beating (`SetInactive`), a still heart takes its place, full on the way up and empty on the way down, and it appears at the next place, empty or full, and beats again (`SetActive`). At no life it stays
  on the first heart, still.
- **Every quarter gained asks for a sound**, `SE_S_HEART_RECOVER`; it starts for the first and then for each fourth.
- **A new heart container** first fills all of Link's hearts, one after another. Then the beating heart comes in at the new place (`In`) with that sound, and a flash (`FullEffects`) plays there. A heart filled up while the row is still short of what Link can have flashes too. Three flashes can play at once; a fourth is left out.
- **The second row:** with more than ten hearts the whole row stands higher (`Position`). On the way from the tenth heart to the eleventh it slides there, and nothing else changes meanwhile.
- **As the screen comes in** all of it is set at once, with no animation.

**Drawing.** The still hearts are drawn together: each step the full ones and the empty ones are put in two lists (`PartsBatch`), and the first of each list draws for the rest. How that
is drawn is in docs/startup-world.md, "Parts drawn together". The filling heart isn't in either list: it is drawn like any other part.

#### How the keys move

Five places, filled from the first: the keys of +0x431, then those of +0x430, which have another look (`Switch` at its end or its start). A key that comes plays `In` behind those that are there; one that goes plays `Out`, the last of its kind first, and once
it is gone the key after it takes its place at once. As the screen comes in they are set with no animation. **With more than five of the first kind it then shows one**; the other kind is cut to what room is left. No more than five can be shown either way.

#### The rest of the screen

- **The gauge that comes in** is the larger one when Link's item 0x26 has a level above 0. The first time it does, everything else goes dark (`InOutMask`), the gauge comes in with `SE_S_GAUGE_POWER_UP`, it gets light again, and the gauge's event ends. Two rooms show no gauge: number 0x2A of kind 0 and number 9 of kind 5.
- **The first gauge** is brought by an actor's event (`0x0036D994`): the row makes room for it (`AppearHangonGauge`), it is pointed at (`InOutMask`, `InOutArrow`, `LoopArrow`), and both go away again. With the event flag 0xEC set the room is there from the start.
- **While the item guide is over the picture** (+0xF8 of the window owner, coming in or in place) all of it stands higher (`Up`, `Down`), and turns round halfway when the guide goes early.

#### The energy gauge

There are two: the one Link starts with and the larger one. Each has a bar, a trail behind it that shows what was just used, and six states. Each step it asks how full Link's energy is, as a share from 0 to 1: the number at +0x10 of
his Player's +0x5F8 part over 600, or over 900 when that part's +0x38 is set (`0x00546258`). The bar is the frame `(1 - share) * length` of `Progress`, on the group `G_Bar_00`; the trail is the same animation on `G_FollowInd_00`.

- **A fall of 0.01 of the bar or less** (energy going on being used) makes it flash for as long as it goes on (`ColorConsume_Loop`, `Consume_Loop`; DownLoop). The trail stays where the bar is.
- **A larger fall** (something used at once) flashes once (`ColorConsume`, `Consume`; DownOnce), and the trail stays where the bar was. From the 42nd step after the last use the trail closes on the bar, reaching it over 19 steps.
- **Below 0, or no number**, the gauge warns (`OnOffCaution`, `Caution`; Minus) until the share is 0 or more, when `OnOffCaution` plays backward. A fall is what takes it there; only setting it at once goes there with no flash first.
- **Not enough for something**: the screen plays `ColorFarlire` and `Failure` on it.
- **The first time the larger one comes** it waits in EventStart, listening to the events, asks for its event until that is taken, and then stays in MaskWait while the screen shows it off.

#### The A button's prompt

A word beside the button. What Link can do where he stands is a number, 0 to 27, in his state machine at +0x20 (`0x00556A74`; his states set it, `0x00710E10`'s flags go with it). The word for number `k` is the text whose label is the row `k` of
the table at `0x00710E10` (12 bytes a row), in the messages' file `Action`; the labels are put there as the program starts (`0x005EE8B4`). Number 0 has no label and no prompt.

| numbers | label | numbers | label |
|---|---|---|---|
| 1 to 3 | `cmn_action_open` | 15 | `cmn_action_grasp` |
| 4 to 6, 20 | `cmn_action_hold` | 16, 17 | `cmn_action_touch` |
| 7 | `cmn_action_throw` | 18 | `cmn_action_pullup` |
| 8 | `cmn_action_enter` | 19 | `cmn_action_pullgrasp` |
| 9 | `cmn_action_leave` | 21, 22 | `cmn_action_takealong` |
| 10 | `cmn_action_swim` | 23 | `cmn_action_keepwait` |
| 11 | `cmn_action_talk` | 24 | `cmn_action_get` |
| 12 | `cmn_action_read` | 25 | `cmn_action_swing` |
| 13 | `cmn_action_look` | 26 | `cmn_action_getpouch` |
| 14, 27 | `cmn_action_check` | | |

The prompt comes and goes by `Invalid`, played backward and forward. While it is there a new number plays `ChangeAction`, and the new word is put in at its sixth frame. While the item guide is over the picture it stays away. Moved aside
it plays `PositionIn`, and coming back `PositionDecide`.

#### What a HUD of ours reads to draw the same gauge and prompt

| to draw | read | it changes |
|---|---|---|
| which gauge | the screen's `gauge`; its two are in `gauges` | as the screen comes in, and when the larger one arrives |
| whether there is one | `follows` | as it comes in: set with the event flag 0xEC, or for the larger one's first time |
| how full | `now`, held within 0 and 1; `frames` is the bar's length | each step |
| the trail | the frame of `follow` | while something was used (`wait` other than -1) |
| what it is doing | `machine.current`; `color` and `action` (their animation says whether something was used or refused), `caution` | each step |
| the word | `prompt->kind`, its label `ActionPrompt::label(kind)`; `prompt->text` holds it as read | as the prompt comes, and at frame 6 of a change |
| whether it shows | `prompt->machine.current` (not Invalid) and the frame of `invalid` | each step |
| aside | `prompt->flags & kAside` | as the screen asks |

#### What a HUD of ours reads to draw the same hearts

Everything is in the screen's `hearts` (`HeartRow`), good after each step:

| to draw | read | it changes |
|---|---|---|
| how many places there are | `shownMax / 4`, not Link's own: a new heart counts once it has filled up to it | as the screen comes in, and as a new heart arrives |
| which place beats | `at` | as `arrive` runs |
| how full that one is | `filling->quarters`, and while a quarter moves `filling->life`: its animation and frame | as the quarter's animation ends |
| the others | place `i` before `at` is full, after it empty: `StillHeart::full`, and where each stands is its root pane's place | as `arrive` runs, or all at once in `setAll` |
| the beat | `filling->beat`, the frame of `WaitActive`; `filling->change` while it starts or stops | each step |
| a flash | `flashes[0]` to `[2]`: `flash.playing()`, its frame, and the root pane's place | from `flash` until the animation ends |
| whether the row is up | `kMovedUp`; the way there is the frame of `move` | as the screen comes in, and on the way to the eleventh heart |

For the keys: `keys[i]->kind`, and `inOut` and `look` for their frames; the order in the row is the panes' under `row`, not the array's. The hearts and keys don't move while the larger gauge is being shown for the first time (`powerUp` other than -1).
**When all of it hides** is asked outside of it (`0x0058DDB0`, G3).

### The base page

**A player sees** the frame round every page, with Items, Gear, the bell, and the X and Y buttons. Its two machines:

- **Normal, Warp, WarpPointAdd, Collect, Item, ItemViewer**: which page is up. All but WarpPointAdd and ItemViewer ran.
- **the steps** cStep_Map, Tutorial, BellGet, BellOpen, TutorialKinsta, ItemOpen, ItemSelect, ItemClose, WarpOpen, WarpClose, CollectOpen, CollectWait, CollectClose. The four of Tutorial and Bell were read, the others ran.

`0x002BEEA8`, the step of cStep_Map, is where a page is opened. It looks at the "done" byte of three buttons, asks whether it may (`0x0058D888`, then one more question for each page), and changes the state. **Our Select menu can
set those bytes, or ask for the state itself.** Items and Gear pause the game (`0x0014AE1C`) and lower the sound (`0x004EC738`); leaving undoes both.
Bit 0 of +0x176, with the bell owned (item 0xF), decides whether the bell's button is there. BellOpen widens the row to three over 60 frames (read).

### Items

**A player** moves a pointer over 20 cells and gives an item to X or Y.

1. Select, or a touch on Items. After 6 frames the page takes input: Idle to Select, and cStep_None to Choice.
2. **The d-pad moves the pointer. X or Y gives that button the item**: Choice, DropXY, SetItem, EndDrop, Choice. No touch is needed. (All ran.)
3. A drag by touch: Choice, Drag, then DropXY on a button or Drop on a cell. (Ran.)
4. A or B closes it.

**It reads** each item's level (Player +0x434 + 4 times the item's number, `0x0055696C`). **It writes** the two items to Link when the page closes, not before: `0x004797BC` calls `0x003616D4`, which sets his slots at +0x694 (12 bytes each: 1 is Y, 2 is X).
It also sets story flag 0x6D the first time, and hands the wheel its list of items (`0x0047B5E4`). (The writing was read; the page's own X and Y were seen to change.)

#### The item's picture

Ported (`src/game/common/ui_item_icon.h`). A cell and the dragged picture each hold one: the layout part `Cm_ItemIcon` with its OnOff animation, and an Item animation that is never played, only held at a frame.

- `0x0031B6A0` takes the item's number and Link's level of it. The item picks which of 32 rows of pictures (`0x0031BC9C`) and the level which picture of the row, so an item can look different at each level.
  At level 0 the picture is hidden. Which level a rented item and a bought one have is not checked: nothing here asks whether an item is rented.
- The five bottles (items 0x12 to 0x16) go by what is in them (`0x00537C00`): 14 things, each with its picture.
- `0x0031BEC0` puts it in its "on" look or out of it: the chosen cell's, and the dragged picture as it comes in.
- **No texts.** Nothing here shows one.

#### A cell and the dragged picture

Ported (`src/game/common/ui_item_cell.h`). **Neither reads Link.** The page writes them: a cell's item (+0xE0), whether Link lacks it (+0xE1, asked of `0x00427688`) and whether the pointer is on it (+0xE3); the picture's item (+0xB4) and
the place it flies back to (+0xAC, +0xB0: the cell's own). The page calls `0x0031B6A0` on the picture inside each.

| a cell's state | what it does | next |
|---|---|---|
| Idle | the lit or unlit look, by +0xE3 | a touch: Push |
| Push | nothing to see | no longer touched: Idle |
| Off | the animation Out | over: Hide |
| Hide | the animation Empty | none by itself |
| On | the animation In, not for the chosen one | over: Idle |

| the picture's state | what it does | next |
|---|---|---|
| Idle | hidden | none by itself |
| Pick | shown at the cell, TouchOnOff played; while the screen is held it goes a quarter of the way to the finger each step, at least 1 and at most 32 | the animation over: Drag |
| Drag | the animation Drag; under the finger | none by itself |
| Drop | the animation Drag; flies back to its cell, 0.4 of the way each step, at least 1 and at most 32 | there: End |
| End | nothing | none by itself |

`0x00421E00` makes two cells change places: their positions and their places in the drawing order.

**Without a touch** (decision: our menus are paged with a controller). A cell is chosen as the d-pad does it: the page sets +0xE3 and asks for the state (`changeState`); Push only says a finger is on it, and nothing needs it. An item goes
to X or Y by the pad's X and Y, with no dragged picture to steer (the page's steps Choice, DropXY, SetItem, EndDrop). Picking up and dragging are the finger's alone: a page of ours that wants the picture to fly from a cell to a
button by pad asks the picture for Drop with a target of its own, as `changeState(Drop)` after writing +0xAC and +0xB0 and placing its root; Pick and Drag follow `GameInput`'s finger and stay where they are without one.
Putting cells in another order is the drag's only other use, and a page of ours can call `0x00421E00` (`ItemCell::swap`) for two cells itself.

X takes an item once item 0x27 is owned and Y once 0xC is (`0x00477EF0`, read). If the other button already has the item, the two swap (`0x00477584`, read).

#### The X and Y buttons

Ported (`src/game/common/ui_item_slot.h`), X on the part `L_Xbtn_00` of the page's layout, Y on `L_Ybtn_00`. **A slot reads nothing of Link and writes nothing of him.** It reads the story flag 0x383 (from which the
wheel opens from this page: `Normal` or `ShortCut` look) and two bytes of the page (+0xD0, +0x30C: the wheel is not to be opened). The page writes its item (+0xE4, -1 for none) and calls `0x0031B6A0` on the picture
inside it (+0x60), and changes its state. It shows no count of bombs or arrows and no text: its builder makes no such thing.

| state | what it does | next |
|---|---|---|
| OffIdle | waits for a finger | a fresh touch, when the wheel may open: BarIn |
| BarIn | the item frame is shown beside the button | finger still near: stays; further than half the button's height and 1: BarTap; let go: BarDecide |
| BarTap | the wheel turns a step; after 30 frames it runs on while the finger is 12 or more above or below | let go: BarDecide |
| BarDecide | the wheel stays up | a touch on the frame: BarWait; a touch right of x 98: BarTap |
| Slot | the wheel turns by the pad while R is held | R let go, or another menu on top: BarWait |
| BarWait | nothing | by the page |
| BarOut | the frame goes | animation over: OffIdle |
| PushOn | `TouchDecideDefault` | over: OnIdle |
| OnIdle | `Select` or `SelectEmpty`; takes a touch | a fresh touch, with an item: OnPush |
| OnPush | nothing to see | let go: OnIdle |
| Hide | the item's picture hidden; shown again on leaving | by the page |
| Set | the animation as an item arrives, cut short on leaving | over: OnIdle |
| Disable | greyed; no touch, +0xF7 cleared | by the page |
| Open | the button comes into use | over: +0xF7 set, OffIdle |
| Change | the look changes to the short cut's | over: OffIdle |

The item itself makes no difference to a slot: every item, and none, goes through the same states. What cannot be used is the button: the page puts X in Disable until item 0x27 is owned, and Y until 0xC is (`0x0047B448`, `0x0047B470`, read).

**Without a touch** (decision: our menus are paged with a controller). Putting an item on a button is the page's and takes no touch (above). On a slot itself the page's calls are `changeState`: Set, Hide, Disable, Open, Change,
and OnIdle for a button chosen. The wheel by pad is the state **Slot**, which is written and complete: **no call in the game asks for it** (every call of the slots' `changeState`, `0x0066BFFC`, was read: none passes 4, and none 7,
PushOn). A page of ours reaches it with `changeState(Slot)` while R is held, the frame shown first (BarIn does that for a finger, `0x0051B2AC`); X's slot then turns the wheel with X (up) and A (down), Y's with Y (up) and B (down),
a step a press and on while held. R let go leaves for BarWait, from which the page sends BarOut.

**The slide bar** at the page's left (`0x00425388`; Invalid, Open, Idle, Push, Move, Reset, Demo) sets how many rows of the page the wheel turns through. **The wheel** (`0x0046081C`; Hold, Up, Down, Decide) comes up on the top screen when X or Y
is held by touch in play, and turns when the finger moves 12 pixels up or down. (Read.)

### Gear

**A player sees** 26 cells: what Link wears and carries, and counters. Opened by a touch on Gear only; no button is tied to it (ran). The frame is there at once; the contents load on a thread of their own, and B closes the page only
once they are in (`0x00437A78`, read). The d-pad moves by a table of neighbors (`0x006A54F8`); each cell brings its text on the top screen (ran). It reads item levels and counters of Link. Of the calls its own code makes to Link's object, none was found that writes.

### Pause

Start pauses and dims the touch screen; Up, Down, A, B (ran). The second choice asks again: SelectCnt, SelectEnd, BtnOutEnd, BtnInEnd, SelectCancel or SelectOK, BtnOutCancel, BtnIn. B leaves. Saying yes starts a fade and tells the engine to
leave the scene (`0x00442C8C`, read). **It has no touch at all.**

### Game over

15 states, all read: Wait, BtnIn, SelectCnt, SelectEnd, BtnOutCnt, RentItemBack (what Ravio takes back), BtnInCnt, SelectDungeon, SelectHome, BtnOutEnd, BtnInEnd, SelectOK, SelectCancel, BtnOutCancel, End. The question differs in a dungeon (kinds 9 to 0x15).
Up, Down, A and B; no touch. It shares its buttons with Pause.

### The field map

**A player sees** the whole map or a piece of it close up. States: Field (whole), AreaAnim, Area (close), FieldAnim, PrepareKinsta, StartKinsta, Kinsta, EndKinsta, SwitchWarp, Warp, EndWarpReq, EndWarp. All ran but the last two.

- **Zoom:** the button with the glass goes from close to whole in 25 frames. A touch on the whole map zooms in **there**.
- **Moving it:** only close up, by dragging. Letting go lets it slide on, at most 16 a step, and stop at 164 from the middle.
- **The other world:** the switch shows it while held.
- **Maiamai:** its button brings the region map with the numbers; the pins hide. docs/map.md has the numbers.
- **Two story flags** decide what is there: 0x3B6 the Maiamai button, 0x20A the switch (`0x0044BB94`, read; both came up with every flag set).

**None of its code reads the pad**: of the 39 functions that read the controller, among the 1,528 decompiled for this survey, none lies between `0x004458B4` and `0x0044BB94`. The dungeon map has none either.

### Pins

Three pins in a box; 20 can be stuck. A pin's states: Invalid, Move, MoveCancelBase, MoveCancelMap, Stick, TouchOnL, TouchReleaseL, TouchOnS, TouchReleaseS, PopMenu, BackStart, BackMove, BackBase. A stuck one: Invalid, Stick, StandS, StandL, SwitchToL, SwitchToS.

**Where they are kept:** in the window owner, 6 bytes a pin (x and y as 16-bit numbers, then its color): 20 for one world at +0x136, 20 for the other at +0x1AE (`0x00446828` to `0x0058FB88`, read). How they get from there into the save was not found.
The pin menu recolors a pin in three ways or throws it away; a touch outside, or any pad button, closes it.

### The bell

A touch on the bell. Indoors Link's own event goes to Miss and the page closes at once. Outdoors (ran, both):

1. The map switches to the bell's view, and the places visited come in: 13 at most, each with a button and an icon.
2. **The d-pad goes from place to place, A takes one**: Wait, Selected, Pushed, Decided. B goes back.
3. Link's event (`0x006D3A4C`; Wait, UI, SwingBell, Warp, TakeOff, End, Miss) goes from UI to SwingBell. After 121 frames Irene's words come up.

**It reads** the world's list of weather vanes (`0x0070C8E0`), those with bit 0x200000. AddPoint, a new vane being added, was read.

### The dungeon map

The floor's plan, up to four floor buttons and two arrows for more floors. A floor's button: CheckOff, CheckOnAnim, CheckOn, CheckOffAnim (ran, with the icons going out and in as the floor changes). It reads the dungeon's chests, keys and doors.

### The skip button

Only in cutscenes. Start brings it up; other presses are looked at only in the scene the binary calls Demo10 (`0x004858B8`, read). **Once it is up it takes a touch**: the finger must be let go on it (`0x00485648`). No button does it. docs/menu.md says what ours does.

## For our one screen

### Logic and drawing

In every window looked at, the logic and the drawing meet at the layout only. The states set an animation going, show or hide a pane, or change a text. The drawing walks the layout afterwards. So **our pages can keep the original's states and put another layout, or none, under them**, with three cautions:

- **States wait for animations.** Items will not take input until its opening has played. A page of ours must run the animation's clock, drawn or not.
- **Places are read off panes.** The bell orders its 13 places, and the pins find their base, from positions in the layout (320 by 240). The layout must be loaded even when it isn't drawn.
- **The top screen's half is a window of its own** (the item's text, the gear's, the bell's places), so it can be moved or left out by itself.

### Every place a touch is asked for

| page | what is touched | what it does | by a button today | for a button or cursor of ours |
|---|---|---|---|---|
| base | Items | opens Items | Select (shortcut 0x1000) | nothing to do |
| base | Gear | opens Gear | none | give it a shortcut, or ask for state 3 |
| base | the bell | opens the bell | none | the same, state 1 |
| base | X, Y | the wheel of items | none found that starts it | **position**: 12 pixels up or down; feed `0x0045F6B0` its three answers |
| Items | a cell | picks it up | d-pad | nothing to do |
| Items | X, Y | picks up what is on it | not needed | nothing to do |
| Items | a drag | drops it on X, Y or a cell | X, Y; none for a cell | **position**; needed only to put the cells in another order |
| Items | the slide bar | how many rows the wheel has | none | **position**: answer the row's number |
| Items, Gear, bell | Close or Back | closes | B | nothing to do |
| Gear | a cell | picks it | d-pad | nothing to do |
| field map | glass, Maiamai, switch | as said above | none | set the button's "done"; the switch must be held |
| field map | the whole map | zooms in there | none | **position**: a cursor, or Link's own place |
| field map | a drag, close up | moves it | none | **position**: give `0x00448A94` a speed instead, as from the stick |
| field map | a pin | takes it, drags it, sticks it | none | **position**: a cursor that holds the pin |
| field map | a stuck pin | opens its menu | none | **position**: a cursor on it (`0x004077E4`) |
| pin menu | three colors, delete, outside | as it says | a pad button closes it | a list with a cursor; "outside" is **position** |
| bell | a place | picks it | d-pad and A | nothing to do |
| dungeon map | four floors, two arrows | shows that floor | none | Up and Down |
| cutscene | skip | skips | Start only brings it up | our own prompt |

**How it was counted:** the finger's position is asked for in 11 places, all in these windows (`0x00522958`); "is the finger on this pane" in 16 (`0x004077E4`), 12 of them in these windows and one in the button that all of them share.

**Pages of ours next to these.** Paging left and right is ours to add: the original has no way from Items to Gear but through the map.

## The stories proposed

In the order that gives a player something soonest. "Ran" is how much of it ran in the runs of this survey; a story where it is small needs a test that reaches the rest.

| story | what it is | bytes | fns | ran | the test that tells | needs |
|---|---|---|---|---|---|---|
| G1 | **Ported.** The play screen itself: hearts whole, small keys, and when it comes and goes | 13,736 | 70 | all | `0x00440404` built, then 60 steps with life, hearts, keys changed; every pane compared | nothing |
| G2 | **Ported.** The energy gauge, and the prompt that says what the A button does | 7,240 | 34 | 5,552 | each made on the player's file, the gauge stepped through drawn energy, up and down, the prompt through its four states and each action's text; `play_screen_gauge`, `play_screen_prompt` | G1 |
| G3 | The windows that live as long as the scene, their step, and when the HUD hides (**ported**, but `0x00518CCC`) | 4,848 | 18 | 4,596 | `0x005191F4` with the windows answered, their order compared; `0x0058DDB0` for each thing it asks | G1 |
| G4 | A place made ready or left: which windows it gets | 4,656 | 6 | 4,656 | the two and the end for each kind of place 0 to 0x26, the calls compared | G3 |
| G5 | The touch button, the button turned on and off, and the fissures' marks (**ported**) | 5,388 | 40 | 4,900 | each button through its states, by touch and by button, on a made-up layout | nothing |
| G6 | The touch screen's base page, made | 4,940 | 1 | 4,940 | `0x0043E278` on the player's file; the object compared | G5 |
| G7 | The base page: Map, Items, Gear and Warp opened and closed | 4,632 | 43 | 4,056 | the machine through every step, the pages answered; then Select, Items, B in the start-up driver | G6 |
| G8 | The base page: which map it makes, the first-time lessons, and what others ask of it | 7,592 | 46 | 4,724 | `0x0043C870` for each kind of place; the questions one by one | G7 |
| G9 | **Ported.** Items: a cell, and the picture that is dragged | 5,052 | 23 | 4,220 | a cell and the picture through their states | G5 |
| G10 | **Ported.** Items: the X and Y buttons | 6,384 | 29 | 4,412 | the 15 states, by touch and by button | G5 |
| G11 | Items: the page, made | 5,336 | 3 | 5,304 | `0x0047C084` on the player's file; the object compared | G9, G10 |
| G12 | Items: the pointer moves, X or Y takes the item | 7,300 | 27 | 6,540 | the machine from Choice to EndDrop with X and Y; Link's slots compared | G11 |
| G13 | Items: opening, closing, and which cells are filled | 6,096 | 21 | 5,540 | each item owned or not, both bottles and arrows counted; the list for the wheel compared | G12 |
| G14 | Items: the frame, the guide on the top screen and its texts | 5,788 | 23 | 5,480 | each made on the player's files, shown and hidden | G11 |
| G15 | Gear: the page and its 26 cells | 7,732 | 21 | 7,732 | each cell reached from each other by the d-pad; what it shows for each state of what Link has | G7 |
| G16 | Gear: the text on the top screen, and the slot the page stands in | 1,712 | 6 | 1,712 | the text for each cell; then the page opened and closed in the start-up driver | G15 |
| G17 | Pause: its two choices and the question after the second | 7,848 | 24 | 6,956 | the nine states with Up, Down, A, B and Start | G3 |
| G18 | The three one-at-a-time window slots, and their makers | 6,340 | 55 | 3,648 | each of the 27 kinds asked for over each other, the makers answered | G3 |
| G19 | Game over: the window and its first question | 5,752 | 19 | 2,912 | the first states, in and out of a dungeon, with and without rented items | G17 |
| G20 | Game over: the second question and what each answer does | 3,144 | 19 | 0 | each answer, the calls compared | G19 |
| G21 | Field map: the page and its picture | 6,452 | 4 | 6,452 | `0x0044BB94` for Hyrule and Lorule on the player's files | G8 |
| G22 | Field map: whole map and close up | 6,820 | 24 | 6,540 | the four states, touched at places all over the map | G21 |
| G23 | Field map: moving it, the edge arrows, and a look at the other world | 8,000 | 28 | 7,732 | drags of drawn lengths and directions; the switch held and let go | G22 |
| G24 | Field map: what is marked on it | 6,540 | 18 | 6,004 | the marks for drawn story flags and places | G21 |
| G25 | Field map: where to go next, and the race's goal | 4,352 | 26 | 3,740 | each of the eight marks shown or not by its flag | G24 |
| G26 | Pins: taken, dragged, stuck and taken back | 7,720 | 30 | 6,084 | a pin through its states with a touch that moves; the 20 places compared | G22 |
| G27 | Pins: a stuck pin, and the Maiamai map's button | 7,364 | 39 | 6,464 | a pin through its states at both sizes | G26 |
| G28 | Pins: the menu that recolors one or throws it away | 5,268 | 17 | 4,920 | each of its four buttons, a touch outside, a button | G27 |
| G29 | The Maiamai map, both worlds | 6,520 | 29 | 3,672 | the four states; the numbers for drawn counts of the found | G22, G18 |
| G30 | Bell: the places to choose from, made | 6,056 | 7 | 5,084 | `0x0043A908` with drawn weather vanes found; the order of the places compared | G22, G18 |
| G31 | Bell: moving between places and choosing one | 5,704 | 18 | 4,500 | each direction from each place; A, B and a touch | G30 |
| G32 | Bell: a place's button and its name balloon | 5,108 | 22 | 5,024 | the six states | G30 |
| G33 | Bell: the places on the top screen | 7,324 | 25 | 5,820 | the six states, scrolled both ways | G30 |
| G34 | The skip button, and the top screen's warp icons | 4,408 | 23 | 1,508 | the skip button in a cutscene, and in one that may not be skipped | G3; G33 for the icons |
| G35 | Dungeon map: the page and its pictures | 6,268 | 10 | 6,004 | `0x00468DB8` for each of the 13 kinds of dungeon | G8 |
| G36 | Dungeon map: floors by button and by itself as Link climbs | 6,808 | 20 | 4,896 | each floor asked for from each other, with four buttons and more floors than buttons | G35 |
| G37 | Dungeon map: where Link, the chests and the doors are | 5,636 | 10 | 5,636 | the icons for drawn chests, keys and places | G35 |
| G38 | Dungeon map: a floor's button and an icon | 6,564 | 24 | 5,964 | the four states of a floor's button; each icon | G35 |
| G39 | The wheel of items on the top screen while you play | 7,800 | 25 | 3,036 | the four states, turned both ways, with 0 to 20 items | G10 |
| G40 | Items: dragging by touch, and the slide bar | 6,168 | 22 | 4,684 | a drag to X, to Y, to a cell and to nowhere | G12 |
| G41 | Items: an item got or lost while the page is up, and X or Y asked for by the wheel | 5,120 | 34 | 676 | each item got; the states SlotSelectX to SlotCancel | G12, G39 |
| G42 | Names and one-line texts: the dungeon's name, its floor, the shops' lessons | 5,600 | 25 | 2,268 | each shown and gone on the player's files | G4 |
| G43 | The kinds of message box that are left | 3,656 | 21 | 788 | each made and shown with one text | G18 |
| G44 | Explanations of an item and of the Maiamai mask, and the epilogue's window | 6,548 | 15 | 3,972 | each made, shown and closed | G8 |
| G45 | Mother Maiamai: which item gets stronger | 7,048 | 23 | 1,412 | the choice moved over drawn items; what is written to Link | G10 |
| G46 | Selling at a counter: the window named SellKimo | 6,188 | 20 | 0 | the amount turned up and down, sold and left | G3 |
| G47 | The timers | 3,716 | 17 | 1,216 | both counted down and up; the time's end | G4 |
| G48 | The result of a race or a game | 5,256 | 17 | 0 | each result with drawn times and scores | G47 |
| G49 | Octoball Derby's two windows | 3,300 | 16 | 0 | each score and what it pays | G2 |
| G50 | What the rest of the game asks the windows | 7,392 | 98 | 3,068 | each question with the windows there, not there, coming and going | G4 |
| G51 | The one-line questions | 2,796 | 59 | 1,752 | the same | G4 |
| **all** | | **305,016** | **1,294** | **220,532** | | |

**What each step gives the player:**

- **After G1 to G3**: hearts, keys, the gauge, the A button's prompt and rupees over the game, once the layouts' drawing can draw the hearts (above, "Drawing").
- **After G13**: Select opens Items, and X and Y get their items. G12 is the one that makes the game playable with more than a sword.
- **After G20**: Gear, Pause and Game over.
- **After G24**: the map. Pins, the Maiamai map and the bell stand on it, and need not wait for each other.
- **G34 to G38**: skipping, and dungeons. G35 and G36 can come before the field map's stories, if dungeons are played first.
- **G45 to G49**: each belongs to one shop or game, and can wait until that place is.
- **G50 and G51** are small answers the rest of the game asks for. Take each when its asker is ported.

### What can start at once

**G5** needs nothing; G1 is done. **G2 and G3** follow G1; **G9 and G10** follow G5, and can go side by side. G6 and G11 are nearly one constructor each, and a constructor sets fields that later stories read: name them all the first time.

**Where they meet others' work.** G1's hearts and G10's items read the Link of docs/link.md (H1). G3 and G4 stand in docs/world-frame.md as what the world calls. Link's side of the bell is H5 there. Parts of G47 and G48 are listed in docs/file-select.md too: whoever comes first ports them.
Two small functions are at work already and in no story here: `0x0043D874` and `0x0051B20C` (ALBW-432).

## Left out, with why

| what | bytes | fns | why |
|---|---|---|---|
| the StreetPass duel's windows | 33,300 | 117 | its own feature; docs/streetpass.md |
| the file select's | 17,000 | 60 | docs/file-select.md |
| the credits' windows | 6,552 | 32 | come with the credits |
| run-time type questions | 42,560 | 115 | one line each in ours: the class says what it is |
| a machine's change of state | 13,032 | 42 | the same code once per class; ours is one template (`state_mgr.h`) |
| four pieces near the windows, `0x00437560` to `0x00437988` | 1,096 | 4 | Three are called from elsewhere in the world or by a table; not a window's |
| a small class, table `0x006F0B80` | 1,336 | 7 | nothing found that makes it |

Shared code that the windows reach further down (sounds, effects, actors' models) isn't counted: other surveys have it.

## How it was measured

- **The files:** every layout in the player's copy, each looked up by name in the program, then tied to the constructor that names it. The windows were also followed from the other end, from the scene's own steps. Both ways meet but for the six named above.
- **The runs:** twelve of the original from the start of the program, headless, on a made-up save with items filled in: eight indoors (Items, Gear, Pause, map, pins, bell), two on another field with every story flag set (Maiamai map, map switch, the bell's warp), and two short ones in a dungeon; each at most 2,100 frames. Two were run again to watch the save.
  Every state change, window, layout and sound was noted.
- **The save:** three of the runs watched every read and write of the save data from frame 880 on. There was one read, of a status word, and no write.
- **The code:** 1,528 functions decompiled; the key ones read, the rest searched. A function belongs to the window whose constructor it stands next to, which the calls bear out.

## Not checked

- Game over, the skip button, the timers, the results, the shops' and Mother Maiamai's windows never ran.
- Lorule's Maiamai map, Lorule's bell and a dungeon with more than four floors.
- How pins, and the two items, get into the save.
- What the numbers of the story flags mean beyond what is said here. The kinds 4 and 8 of the first slot.
- A second opening of Gear: the harness stops at its second loading thread. That is the harness's limit; the game was not seen to fail.
- The wheel of items turning, and whether a pad button can start it.
- Whether a real console shows any of it otherwise.

## The functions

Address and size, by story. A minus after the size: it didn't run.

| story | functions |
|---|---|
| G1 | 0043F5C4 420, 0043F768 412, 0043F904 576, 0043FB44 164, 0043FBE8 112, 0043FC58 28, 0043FC74 1072, 004400A4 128, 00440124 56, 0044015C 108, 004401C8 400, 00440358 20, 0044036C 28, 00440388 124, 00440404 2068, 00389F74 864, 0038A2D4 500, 0038A4C8 248, 0038A5C0 92, 0038A61C 88, 0038A674 484, 0038A858 4, 0038A85C 48, 0038A88C 96, 0038A8EC 60, 0038A928 32, 0038A948 288, 0038AA68 140, 0038AAF4 716, 004A4860 168, 004A4908 120, 004A4980 140, 004A4A0C 184, 004A4AC4 28, 004A4AE0 88, 004A4B38 4, 004A4B3C 52, 004A4B70 52, 004A4BA4 48, 004A4BD4 1300, 004A50E8 180, 004A519C 52, 004A51D0 44, 004A51FC 64, 004A523C 84, 002326C0 144, 00232750 108, 002327BC 92, 00232818 116, 0026E6DC 248, 001B692C 284, 001B6A48 100, 001B6AAC 80, 00231774 76, 00581314 16, 0025B8FC 8, 0025B904 108, 00231488 56, 003FFE34 56, 004CD6A4 72, 005568A4 12, 00556984 12, 005569F8 12, 00273ABC 32, 00273ADC 24, 00273AF4 4, 00273AF8 24, 0053ADFC 28, 0053AE18 28, 0053AE34 12 |
| G2 | 0031C064 84, 0031C0B8 88-, 0031C110 484, 0031C2F4 176, 0031C3A4 188, 0031C460 4-, 0031C464 76-, 0031C4B0 216-, 0031C588 4-, 0031C58C 4-, 0031C590 84-, 0031C5E4 4-, 0031C5E8 76-, 0031C634 192-, 0031C6F4 56-, 0031C72C 20-, 0031C740 20-, 0031C754 128, 0031C7D4 2208, 004CD878 68-, 00199088 240-, 00199178 120, 001991F0 112, 00199260 60, 0019929C 288-, 001993BC 40-, 001993E4 40-, 0019940C 40, 00199434 4-, 00199438 80-, 00199488 36, 001994AC 84, 00199500 84-, 00199554 1832 |
| G3 | 0014D78C 104, 001E3294 112, 001E3704 460, 001E38D0 4, 001E38D4 1460, 0043B484 52-, 0043B4B8 56-, 0043B4F0 220, 0044F2BC 144-, 0044F34C 252, 00486E00 40, 00486E28 192, 00518CCC 56, 005191F4 624, 0051AA64 108, 0051C3C8 356, 0051CC00 384, 0058DDB0 224 |
| G4 | 00518D04 4, 00518D08 628, 00519594 1464, 0051A350 1552, 0051C900 768, 0051CD84 240 |
| G5 | 0014D02C 200, 0028BE38 308, 002BEA20 132, 002BED28 188, 002BEDE8 24-, 002BEE00 56, 002BEE38 48, 002BEE68 12, 002BEE80 40-, 002BF2F0 36, 002BF318 64, 002BF358 88-, 002BF3B0 44-, 002BF3DC 16, 002BF3EC 44-, 002BF418 164, 002BF4BC 100, 002BF520 784, 002BF830 4, 002BF834 128, 002BF8B4 32-, 002BF8D4 52, 002BF908 44, 002BF934 28, 002BF950 56, 002BF98C 136, 002BFA1C 68, 002BFA60 32, 002BFA98 36-, 002BFAC8 80-, 002BFB18 44, 002BFB44 76, 002BFB90 96, 002BFBF0 784, 002C0044 100-, 002C00C0 20, 002C0938 380, 002C0AEC 72, 002C0B34 448, 002C0CF4 324. Found on the way and ported with them: 0028BC54 32, 0028BC74 60, 0028BCB0 56, 0028BCE8 148, 0028BD7C 60, 0028BDB8 68, 0028BDFC 60, 001B6BE4 32, 001B6D20 32, 00231488 52, 00112EA0 152 |
| G6 | 0043E278 4940 |
| G7 | 002BECAC 48, 002BECDC 36, 002BED00 40, 002BEEA8 1044, 002BF2BC 40, 0043C408 16, 0043C4FC 36, 0043C520 312, 0043C684 16, 0043CE2C 304, 0043CF5C 76-, 0043CFA8 84, 0043CFFC 220, 0043D0D8 44, 0043D104 56, 0043D13C 80-, 0043D18C 72, 0043D1D4 172, 0043D2B8 40, 0043D2E0 48, 0043D388 172, 0043D434 64, 0043D474 20, 0043D488 108, 0043D560 108, 0043D5CC 84-, 0043D620 20-, 0043D634 44-, 0043D660 68, 0043D6A4 48, 0043D6D4 104, 0043D73C 80, 0043D78C 96, 0043D9B4 56, 0043DA18 88-, 0043DBD8 80, 0043DD2C 60, 0043DD68 112-, 0043DDD8 72-, 0043DE20 16, 0043E11C 316, 0043E258 16, 0043E268 16 |
| G8 | 002C02C4 1652, 002C0FA4 580, 0043BFD4 284-, 0043C0F0 68-, 0043C134 296, 0043C25C 72-, 0043C2A4 36, 0043C2C8 300, 0043C3F4 20-, 0043C418 72-, 0043C460 44-, 0043C48C 112-, 0043C658 44-, 0043C694 36-, 0043C6B8 44-, 0043C6E4 308, 0043C818 88, 0043C870 1464, 0043CE28 4-, 0043D280 56-, 0043D310 44-, 0043D33C 52-, 0043D370 24-, 0043D4F4 108-, 0043D7EC 68-, 0043D830 68-, 0043D898 108-, 0043D904 64-, 0043D944 112-, 0043D9EC 44-, 0043DA74 92-, 0043DAE0 16-, 0043DAF0 108-, 0043DB5C 32-, 0043DB7C 52-, 0043DBB0 20-, 0043DC28 100-, 0043DC90 68-, 0043DCD4 84-, 0043DE30 84-, 0043DE84 68-, 0043DEC8 60-, 0043DF04 60-, 0043DF40 68-, 0043DF84 296-, 0043E0AC 112-. Found since: 002C0E38 360, the drawing of the fissures' marks |
| G9 | 00421D88 120, 00421E00 752-, 004220F0 28, 0042210C 56, 00422144 52, 00422178 44-, 004221A4 36, 004221C8 36, 004221F0 40, 00422218 40, 00422244 48, 00422274 36-, 00422298 1572, 004228BC 120, 00422934 28, 00422954 36, 00422978 36, 0042299C 28, 004229B8 140, 00422A48 108, 00422AB4 212, 00422B8C 312, 00422CC4 1172 |
| G10 | 004233C0 192-, 00423480 120, 004234F8 40-, 00423520 356-, 00423684 40-, 004236AC 60, 004236E8 36-, 0042370C 40-, 0042373C 48, 0042376C 36, 00423790 172, 0042383C 44, 00423868 88, 004238C0 116-, 00423934 36-, 00423958 152-, 004239F0 184-, 00423AA8 60-, 00423AE4 248-, 00423BDC 36-, 00423C00 116, 00423C78 36-, 00423CA0 92, 00423CFC 176, 00423DAC 40-, 00423DD4 40, 00423E00 48-, 00423E30 312-, 00423F68 3420 |
| G11 | 00475B08 32-, 00475B28 252, 0047C084 5052 |
| G12 | 00477088 1228, 00477554 48-, 00477584 512, 00477784 40-, 004777AC 284, 004778C8 1052, 00477CE4 432, 00477E98 56, 00477ED0 28, 00477EF0 188-, 00477FAC 40, 00477FD4 88, 004781B0 32, 004781D0 32-, 004788A0 40, 004788CC 48-, 004788FC 44-, 00478CB8 260, 00479548 332, 00479918 216, 00479A74 460, 00479C44 480, 00479FE4 168, 0047A260 552, 0047A8C4 280, 0047BF1C 116-, 0047BF90 244- |
| G13 | 00476C08 152-, 00476CA0 156-, 00476FA0 132, 00477024 100, 00478068 308, 0047819C 20, 00478DBC 48, 00478DEC 28-, 00478E08 168-, 00479214 484, 00479404 324, 004797BC 348, 0047A9DC 1112, 0047AE34 32, 0047AE54 32, 0047AE74 200, 0047AF3C 32, 0047AF5C 1376, 0047B5B0 52-, 0047B5E4 664, 0047BDD0 328 |
| G14 | 004440F0 112, 00444160 32, 00444180 100, 004441E4 4, 004441E8 936, 00444590 44, 004445BC 624, 00472B60 24-, 00472B78 36-, 00472B9C 36-, 00472BC0 36-, 00472BE4 136-, 00472C6C 40-, 00472C94 456, 004819F8 32, 00481A18 1144, 00486004 244, 004860F8 228, 004861DC 100, 00486240 4, 00486244 672, 004864E4 4, 004864E8 744 |
| G15 | 004262AC 784, 004265BC 544, 00437A78 460, 00437C44 48, 00437C74 168, 00437D1C 52, 00437D50 188, 00437E0C 360, 00462E04 648, 0046308C 2196, 00463920 156, 004639BC 376, 00463B34 52, 00463B68 48, 00463B98 208, 00463C68 336, 00463DB8 176, 00463E68 48, 00463E98 312, 00463FD0 24, 00463FE8 548 |
| G16 | 0025D4F4 164, 00437F74 28, 00437F90 232, 00438078 600, 004382D0 4, 004382D4 684 |
| G17 | 00441914 8-, 00441934 468, 00441B08 40, 00441B30 120, 00441BA8 288, 00441CC8 304, 00441DFC 72, 00441E44 744-, 0044212C 40, 00442154 400, 004422E4 316, 00442420 404, 004425B4 72, 004425FC 400, 0044278C 140-, 00442818 304, 00442948 276, 00442A5C 140, 00442AE8 140, 00442B74 136, 00442BFC 140, 00442C8C 320, 00442DCC 224, 00442EAC 2352 |
| G18 | 00518F7C 20, 00518F90 20-, 00518FA4 224, 00519084 20-, 00519098 20, 005190AC 28-, 005190C8 260, 00519B4C 64-, 00519B8C 428, 00519D38 20-, 00519D4C 40-, 00519D74 252, 00519E70 1204, 0051AAD0 20-, 0051AAE4 20-, 0051AAF8 132, 0051AB7C 24, 0051AB94 32, 0051ABB4 20-, 0051ABC8 28-, 0051ABE4 72, 0051AC2C 20-, 0051AC40 20, 0051AC54 92-, 0051ACB0 20-, 0051ACC4 76, 0051AD10 20, 0051AD24 20-, 0051AD38 156, 00680974 96, 006809D4 96, 00680A34 124-, 00680AB0 124-, 00680B2C 124-, 00680BA8 96, 00680C08 124-, 00680C84 96, 00680CE4 96-, 00680D44 124-, 00680DC0 96-, 00680E20 96, 00680E80 96-, 00680EE0 184-, 00680F98 184-, 00681050 180-, 00681104 96-, 00681164 132-, 006811E8 96-, 00681248 96-, 006812A8 96-, 00681308 132, 0068138C 96, 006813EC 96-, 0068144C 96-, 006814AC 96- |
| G19 | 0046A7AC 192-, 0046A86C 468, 0046AA40 84-, 0046AA94 120-, 0046AB0C 56-, 0046AB44 268-, 0046AC50 136-, 0046ACD8 88-, 0046AD30 20-, 0046AD44 84-, 0046AD98 40-, 0046ADCC 424-, 0046B010 240-, 0046B100 448-, 0046BBDC 140-, 0046BC68 140-, 0046BCF4 308-, 0046C0C8 52-, 0046C0FC 2444 |
| G20 | 0046AF74 84-, 0046AFC8 72-, 0046B2C0 288-, 0046B3E0 372-, 0046B554 8-, 0046B55C 20-, 0046B570 72-, 0046B5B8 296-, 0046B6E0 380-, 0046B85C 140-, 0046B8E8 224-, 0046B9C8 284-, 0046BAE4 228-, 0046BBC8 20-, 0046BE28 140-, 0046BEB4 60-, 0046BEFC 140-, 0046BF88 140-, 0046C018 176- |
| G21 | 00446EAC 1252, 0044AF94 84, 0044BB74 32, 0044BB94 5084 |
| G22 | 004458B4 948, 00446254 176, 00446304 868, 00446D0C 224, 00447B00 296, 00447C28 508, 00448354 84, 004483A8 312, 00448700 336, 004490FC 712, 00449680 896, 0044A108 144-, 0044A198 160, 004726DC 52, 00472710 52, 00472744 116, 004727B8 120, 00472830 68-, 00472874 68, 004728B8 68-, 004728FC 60, 00472938 68, 0047297C 60, 004729B8 424 |
| G23 | 00446980 232, 00446A68 232, 00446B50 16, 004478BC 192, 00448138 268-, 004484E0 544, 00448A94 532, 00449B1C 292, 00449C40 312, 0044A374 1060, 0044A798 608, 0044AEC8 200, 0044B0E0 388, 0044B758 1052, 0046A084 120, 0046A0FC 28, 0046A118 40, 0046A140 36, 0046A168 72, 0046A1B0 36, 0046A1D4 92, 0046A230 44, 0046A25C 84, 0046A2B0 36, 0046A2D4 48, 0046A304 1192, 00481500 92, 0048155C 152 |
| G24 | 00445C68 628, 00445EDC 232-, 00445FC4 288, 004460E4 8, 004460EC 360, 00446668 444, 00446824 4-, 00446828 344, 00446DEC 192, 00447390 992, 00447A40 192, 00447E28 784, 00448FD0 244, 00449FD0 312, 0044AFE8 248, 0044B264 412, 0044B400 556, 0044B62C 300- |
| G25 | 004490C4 56, 0044A2D8 156, 00454A60 240, 00454B50 68, 00454B94 164, 00454C38 72, 00454C80 56, 00454CB8 924, 00455054 112-, 004550C4 116, 00455138 56, 004552E0 644, 00455564 188, 00455620 148, 004556B4 116, 00455728 120, 004744C4 76, 00474510 152, 004745A8 32-, 004745C8 24, 004745E0 328-, 00474728 88-, 00474780 52-, 004747B4 4, 004747B8 96, 00481E90 264 |
| G26 | 0044D490 436, 0044D644 284-, 0044D760 280, 0044D878 40-, 0044D8A0 308, 0044D9D4 112, 0044DA44 148, 0044DAD8 36, 0044DAFC 56, 0044DB34 60, 0044DB70 188, 0044DC2C 152-, 0044DCC4 120-, 0044DD3C 196-, 0044DE00 196, 0044DEC4 76-, 0044DF10 116-, 0044DF84 64-, 0044DFC4 64, 0044E004 80-, 0044E054 156-, 0044E0F0 60-, 0044E12C 60, 0044E168 292-, 0044E28C 500, 0044E480 120, 0044E4F8 152, 0044E590 124, 0044E60C 624, 0044E87C 2620 |
| G27 | 004557A0 120, 00455818 164, 004558BC 352, 00455A1C 160-, 00455ABC 160, 00455B5C 76, 00455BA8 216, 00455C80 60-, 00455CC0 808, 00455FE8 60-, 00456024 96, 00456084 40-, 004560AC 40-, 004560D4 100, 0045613C 112, 004561AC 108-, 00456218 108-, 00456284 68, 004562C8 140, 00456354 124, 004563D0 152, 00456468 2088, 0047E7C8 32, 0047E7E8 32, 0047E808 36, 0047E82C 36, 0047E850 116, 0047E8C4 156, 0047E960 52-, 0047E994 52, 0047E9C8 52-, 0047E9FC 44, 0047EA28 52, 0047EA5C 44, 0047EA88 372, 0047EBFC 32-, 0047EC1C 164-, 0047ECC0 24-, 0047ECD8 716 |
| G28 | 0044CF70 176, 0044D020 40, 0044D048 164, 0044D0EC 128, 0044D16C 128, 0044D1F0 32, 0044D214 288, 0044D334 168-, 0044D3DC 180-, 00471760 488, 00471948 1460, 00471EFC 40, 00471F24 148, 00471FB8 40, 00471FE0 76, 0047202C 100, 00472090 1612 |
| G29 | 00446B60 236, 00446C4C 192-, 00447770 332-, 0044797C 56-, 004479B4 140-, 00448244 272, 00448850 48-, 00448880 76, 00448DA8 136, 00448E30 156-, 00448ECC 260-, 004493C4 252-, 004494C0 448, 00449A00 284, 0044A238 160, 0044A9F8 136-, 0044AA80 104-, 0044AAE8 636, 0044AD64 184-, 0044AE1C 172-, 00460FE8 36, 0046100C 60, 00461048 88, 004610A0 468, 00461274 156, 00461310 612-, 00461574 96-, 004615D4 108-, 0046E814 616 |
| G30 | 0043A1F8 84-, 0043A24C 632-, 0043A4C4 1092, 0043A908 2940, 004488CC 456, 00448CA8 256-, 00449D7C 596 |
| G31 | 00438B94 120, 00438C0C 108, 00438C78 288, 00438D98 116, 00438E0C 248-, 00438F04 252-, 00439004 60, 00439040 312, 00439178 272, 0043928C 272, 0043939C 1732, 00439A70 56, 00439AA8 444-, 00439C64 40, 00439C90 20-, 00439CA4 224, 00439D84 240-, 00439E74 900 |
| G32 | 00461640 40, 00461668 120, 004616E0 88, 00461738 36, 0046175C 216, 00461834 40, 0046185C 84, 004618B0 348, 00461A0C 152, 00461AA4 88, 00461AFC 68, 00461B40 44, 00461B6C 76, 00461BB8 100, 00461C1C 104, 00461C84 84-, 00461CD8 320, 00461E18 1840, 0047D440 32, 0047D460 32, 0047D480 528, 0047D690 668 |
| G33 | 00451C20 60-, 00451C5C 836-, 00451FA0 80-, 00451FF0 148, 00452084 36, 004520A8 120, 00452124 72, 0045216C 40-, 00452194 372, 00452308 8, 00452310 40-, 00452338 36, 0045235C 156, 004523F8 844, 00452744 320-, 00452884 156, 00452920 60-, 0045295C 68-, 004529A0 384, 00452B20 384, 00452CA0 20, 00452CB4 568, 00452EEC 428, 00453098 76, 004530E4 2012 |
| G34 | 0048554C 40-, 00485574 120-, 004855EC 60-, 00485628 32-, 00485648 256-, 00485748 96-, 004857A8 36-, 004857CC 32-, 004857EC 128-, 0048586C 28-, 00485888 48-, 004858B8 340-, 00485A0C 1528-, 004893E8 120, 00489460 28, 0048947C 40, 004894A4 144, 00489534 104-, 0048959C 52, 004895D0 60, 0048960C 60, 00489648 52-, 00489680 1004 |
| G35 | 00464DC4 56-, 00464DFC 64, 00464E3C 300, 00464F68 8, 00466004 2836, 00466FE0 228, 0046769C 104-, 00467704 104-, 004683CC 228, 00468DB8 2340 |
| G36 | 004650B4 216, 004653D0 472-, 004655A8 72-, 004655F0 860, 00465A64 28, 00465A80 1376, 00465FE0 36, 00466B18 32, 00466B38 192, 00466BF8 72-, 004671E4 484, 004673C8 128-, 00467448 408-, 004675E0 188, 0046776C 404, 00467900 460, 00467ACC 24-, 00467AE4 736-, 00467DC4 384, 00467F44 236 |
| G37 | 00464F70 324, 0046518C 400, 0046531C 180, 0046594C 280, 00466C40 928, 004670C4 288, 00468030 924, 004684B0 880, 00468820 1340, 00468D5C 92 |
| G38 | 002BEAA4 520-, 004696DC 92, 00469738 60, 00469774 184, 0046982C 76, 00469878 644, 00469AFC 24-, 00469B14 140, 00469BA0 164, 00469C44 1088, 00475F00 120, 00475F78 92, 00475FDC 156, 00476078 116, 004760EC 76, 00476138 72, 00476180 120, 004761F8 152, 00476290 52, 004762C4 448, 00476484 56-, 004764BC 1764, 00482A80 268, 00580A38 80 |
| G39 | 00423158 616, 0045F114 32-, 0045F134 44-, 0045F160 24-, 0045F178 120-, 0045F1F0 212-, 0045F574 160-, 0045F614 124-, 0045F690 32-, 0045F6B0 72-, 0045F6F8 116-, 0045F76C 328-, 0045F8B8 388-, 0045FA3C 388-, 0045FBD0 212-, 0045FCA4 64-, 0045FCE4 268-, 0045FDF0 28-, 0045FE0C 456-, 0045FFD4 424, 0046017C 32-, 0046019C 952-, 00460554 444-, 00460710 268-, 0046081C 1996 |
| G40 | 00424CC4 156-, 00424D60 120, 00424DD8 56, 00424E14 132-, 00424E98 88-, 00424EF0 60-, 00424F2C 40-, 00424F54 88-, 00424FAC 16-, 00424FBC 40-, 00424FE4 44-, 00425010 68, 00425054 360-, 004251BC 48-, 004251EC 336-, 0042533C 40-, 00425364 36-, 00425388 1364, 004781F0 712, 004784B8 1000, 0047B87C 376, 0047B9F4 988 |
| G41 | 00476D3C 612, 0047802C 60-, 00478928 8-, 00478930 120-, 004789A8 8-, 004789B0 72-, 004789F8 8-, 00478A00 108-, 00478A6C 588-, 00478EB0 868-, 004793F8 12-, 00479694 296-, 004799F0 132-, 00479E24 80-, 00479E74 40-, 00479E9C 64, 00479EDC 192-, 00479F9C 72-, 0047A098 200-, 0047A160 128-, 0047A1E0 128-, 0047A488 8-, 0047A490 68-, 0047A4D4 8-, 0047A4DC 32-, 0047A4FC 184-, 0047A5B4 96-, 0047A614 136-, 0047A69C 136-, 0047A724 8-, 0047A72C 280-, 0047A844 8-, 0047A84C 120-, 0047B4C0 240- |
| G42 | 0043B5CC 24, 0043B5E4 48, 0043B614 44, 0043B640 880, 0043B9B0 188, 0043BA6C 32, 0043BA8C 400, 004714D8 52-, 0047150C 32-, 0047152C 564-, 00472E5C 4-, 00472E60 4-, 00472E64 4-, 00472E68 520-, 0047409C 24-, 004740B4 120-, 00474138 232-, 00474220 252, 0047431C 24-, 00474334 400, 004867D0 40-, 004867F8 396-, 00486984 628-, 00488DA0 40-, 00488DC8 648- |
| G43 | 0044F2B8 4-, 0045F2C4 52-, 0045F2F8 636-, 0046EA7C 216-, 0046EB54 44, 0046EB80 80, 00473070 216-, 00475E24 220-, 00486BF8 100-, 00486C5C 88-, 00486CB4 296-, 00486DDC 36, 004877CC 16-, 00487F34 444, 004880F0 140, 00488208 44, 00488AC4 8-, 00488ACC 24-, 00488AE4 304-, 00488C14 396-, 00489050 292- |
| G44 | 0043898C 308-, 00438AC0 212-, 0044F448 32-, 0044F4B0 508-, 0044F6AC 260, 0044F7B0 32-, 0044F7D0 2388, 00484F7C 76-, 00484FC8 120-, 00485050 4-, 00485058 44-, 00485084 1224-, 00487290 348, 004873EC 16-, 004873FC 976 |
| G45 | 004219B0 136-, 00421A38 132-, 00421ABC 348-, 00421C30 144-, 00421CC0 8-, 00421CC8 76-, 00421D14 16-, 00421D24 100-, 004267DC 1412, 00426D60 412-, 0046D76C 128-, 0046D7EC 28-, 0046D808 272-, 0046D918 24-, 0046D930 84-, 0046D984 332-, 0046DAD0 276-, 0046DBE4 84-, 0046DC38 84-, 0046DC8C 564-, 0046DEC0 36-, 0046DEE4 408-, 0046E07C 1944- |
| G46 | 00450344 40-, 0045036C 92-, 004503C8 868-, 0045072C 156-, 004507C8 464-, 004509AC 84-, 00450A00 196-, 00450AC4 412-, 00450C60 476-, 00450E3C 124-, 00450EB8 124-, 00450F34 284-, 00451050 76-, 0045109C 128-, 0045111C 60-, 00451158 80-, 004511A8 56-, 004511E0 56-, 00451218 144-, 004512A8 2268- |
| G47 | 004538C0 144-, 00453950 204-, 00453A1C 24-, 00453A34 72-, 00453A7C 332-, 004801E0 184-, 00480298 120-, 00480310 28-, 0048032C 32-, 0048034C 80-, 0048039C 232-, 00480484 20-, 00480498 1216, 004815F4 192-, 004816B4 348-, 00481810 72-, 00481858 416- |
| G48 | 00482B8C 100-, 00482BF0 384-, 00482D70 52-, 00482DA4 120-, 00482E1C 100-, 00482E80 452-, 00483044 32-, 00483064 32-, 00483084 1420-, 00483614 132-, 00483698 36-, 004836BC 28-, 004836E8 32-, 00483708 20-, 0048371C 472-, 004838F4 16-, 00483908 1828- |
| G49 | 0046CA88 112-, 0046CAF8 220-, 0046CBD4 120-, 0046CC4C 228-, 0046CD30 20-, 0046CD44 80-, 0046CD94 64-, 0046CDD4 20-, 0046CDE8 40-, 0046CE10 60-, 0046CE4C 64-, 0046CE8C 40-, 0046CEB4 340-, 0046D008 108-, 0046D074 220-, 0046D150 1564- |
| G50 | 005191CC 40, 00519464 116, 005194D8 28-, 005194F4 80, 00519544 60, 00519580 20-, 0051A324 44-, 0051A960 20, 0051A974 20-, 0051A988 132, 0051AA20 36, 0051AA44 32-, 0051ADD4 108, 0051AE40 28-, 0051AE5C 44-, 0051AE88 28, 0051AEA4 148, 0051AF38 308, 0051B06C 72-, 0051B0B4 20, 0051B0C8 264-, 0051B1E4 20-, 0051B1F8 20-, 0051B220 32-, 0051B240 108, 0051B2AC 44-, 0051B2D8 216-, 0051B3B0 20-, 0051B3C4 44-, 0051B3F0 20-, 0051B404 124-, 0051B480 20-, 0051B494 144-, 0051B524 160, 0051B5C4 44, 0051B5F0 48, 0051B620 80, 0051B670 40, 0051B698 56, 0051B6D0 20-, 0051B6E4 40-, 0051B70C 100-, 0051B770 20-, 0051B784 20-, 0051B798 44-, 0051B7C4 20-, 0051B7D8 156-, 0051B874 20-, 0051B888 20-, 0051B89C 20-, 0051B8B0 20, 0051B8C4 392, 0051BA4C 84-, 0051BAA0 76, 0051BAEC 80-, 0051BB3C 20-, 0051BB50 36-, 0051BB74 148-, 0051BC08 72, 0051BC50 20-, 0051BC64 240, 0051BD54 20, 0051BD68 136-, 0051BDF0 100-, 0051BE54 44-, 0051BE80 20-, 0051BE94 132, 0051BF44 116, 0051BFB8 20-, 0051BFCC 80-, 0051C01C 24-, 0051C034 20-, 0051C048 56-, 0051C080 16-, 0051C090 52-, 0051C0C4 152-, 0051C15C 188-, 0051C218 20, 0051C22C 20-, 0051C240 52-, 0051C274 80, 0051C2C4 44-, 0051C2F0 20-, 0051C304 20-, 0051C318 20-, 0051C32C 20-, 0051C340 56, 0051C378 20-, 0051C38C 20, 0051C3A0 20-, 0051C3B4 20-, 0051C52C 32-, 0051C54C 192, 0051C63C 528-, 0051C8D0 48-, 0051CE74 20-, 0051CE88 224-, 0051CF68 184- |
| G51 | 0058D6C0 16-, 0058D6D0 84, 0058D724 68, 0058D768 44, 0058D794 36-, 0058D7B8 20-, 0058D7CC 60, 0058D808 56, 0058D840 32, 0058D860 20-, 0058D874 20-, 0058D888 44, 0058D8B4 20-, 0058D8C8 40, 0058D8F0 28, 0058D90C 72-, 0058D954 96, 0058D9B4 44-, 0058D9E0 36, 0058DA04 32-, 0058DA24 44, 0058DA50 44-, 0058DA7C 64, 0058DABC 60, 0058DAF8 28, 0058DB14 96, 0058DB74 20, 0058DB88 28-, 0058DBA4 108, 0058DC10 20-, 0058DC24 28, 0058DC40 20-, 0058DC54 56, 0058DC8C 44-, 0058DCE4 44-, 0058DD10 140, 0058DD9C 20-, 0058DE90 20, 0058DEA4 20, 0058DEB8 60, 0058DEF4 188, 0058DFB0 44-, 0058DFDC 20-, 0058DFF0 88-, 0058E048 96, 0058E0A8 44-, 0058E0D4 52, 0058E108 44-, 0058E134 20-, 0058E148 20-, 0058E15C 56-, 0058E194 20-, 0058E1A8 84, 0058E1FC 24-, 0058E214 24-, 0058E22C 24-, 0058E244 20-, 0058E258 20-, 0058E26C 76- |
