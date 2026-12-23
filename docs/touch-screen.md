# What is on the touch screen

A catalog of every page and state the game's bottom screen can show, made from the layout files in the player's own dump,
for the one-screen design (ALBW-14): which pages become paged menus, which pieces become HUD, which are prompts, and which
are not needed. Names, counts and pane structure only: no textures, no message text. Read by `tools/layout.py`
(tests: `layout_*`, `anim_*`); the survey itself is a local run and is not committed. The code behind the pages, and which class each
layout belongs to, is in docs/game-menus.md.

## How the layouts were read

- The dump has **147 layout files** (`.bflyt`, magic `FLYT`: 146 of version 0x03000000, one of 0x02020000) and **907 layout
  animations** (`.bflan`), all in the 16 `Lyt_*.arc` archives under `/Archive`. Every one of the 1,054 reads without error.
  The checks that say the reader is right, over the whole dump: every layout's own name equals its file name; every one of
  its 270 part references (`prt1`) names a layout that exists; every group names panes that exist; every text box's label
  is a plain identifier; every texture name ends in `.bflim`; the only font any layout names is `MessageFont.bffnt` (82
  layouts; 65 name none).
- The game's own loader at 00404664 takes `FLYT` with version 0x03000000 (the `ldr r1, =54594C46 / mov r2, #0x3000000 /
  bl 003E6600` at 00404680 to 00404690) and walks blocks by the sizes at +4. The one version-0x02020000 file (`Gm_Heart`)
  would fail that check; no code in code.bin names it (0 references). Whether it is ever loaded: not checked.
- The game names layouts with the format strings `%s.bflyt` (at 006A8844, referenced at 00404378 and 00404510; another copy
  at 00167714, referenced at 001674DC) and `%s_%s.bflan` (at 00166FD0 and 006A8838), and the archives with `/Archive` and
  `%s.arc` (at 00503E3C and 00503E48; 00503D30 refers to the first). The 16 archive names are registered in one table at
  0074F5C0 by the static initializer at 005A123C.
- 102 of the 147 layout names are found as strings in code.bin (for example the page layouts at 005F278C `Gm_SRCMainSystemBaseB`,
  005F2B20 `Gm_StadiumB`; 005E3A2B `MainSystemDungeonMapB`, 005E3EAB `MainSystemCollectContentsB`). They sit in static
  initializers that register pages (for example 005E3958 for the dungeon map). Which screen a page draws to is **not read
  from code**; it is decided as below.

## Which screen a layout belongs to

A layout declares its own screen size (the `lyt1` block): **400x240 is the top screen, 320x240 the bottom screen.** Of the
147: 91 are 400 wide and 56 are 320 wide. The rule that holds for every layout:

- A layout no other layout uses as a part (a stand-alone page, 108 of them) belongs to the screen of its size: 64 top, 44
  bottom.
- A part (39 layouts used by other layouts) is drawn inside its parent and belongs to the parent's screen, whatever its own
  size says. Eight parts disagree with their parent: `Gm_CategoryBtn`, `Gm_CategoryIconBtn`, `Gm_CollectItemBtn`,
  `Gm_SelectItemBtn`, `Gm_SelectItemRootBtn` and `Gm_SelectItemSlideBtn` are 400 wide but sit in bottom pages, and `Gm_Key` and
  `Gm_HeartEffects` are 320 wide but sit in the top HUD. Four parts are used by both screens (`Cm_ItemIcon`, `Gm_RupeeNum`,
  `Gm_HeartActive`, `Gm_HeartInactive`).
- The file names agree: of the 80 that end in `T` or `B`, 57 `T`s are 400 and 22 `B`s are 320. The one exception,
  `Gm_SRCListArrowB`, is the lower arrow of a list (`T` and `B` are Top and Bottom of the arrow there, not the screen).
- A Link Between Screens' own text says the same for the pages it names: `Gm_StadiumB` is the only Octoball Derby layout
  on the touch screen, `Gm_MainSystemDungeonMapB` is the dungeon map, `Gm_WarpBtnD` and `Gm_WarpBtnL` are the weathervane
  map's buttons.

## How a bottom page is built

Each page is a layout of panes (`pan1` plain, `pic1` picture, `txt1` text box, `wnd1` window, `bnd1` bounding box, `prt1` part)
in a tree, plus groups the animations act on. **A touch target is a bounding box (`bnd1`), always named `B_...`.** Buttons
are parts (`prt1`, named `L_...`) that reuse a small layout holding one `B_Btn_00`, so a button's target is written
`L_Item_00/B_Btn_00` here: the part's name, then the box inside it. A text box (`txt1`) carries a label, not the message: the
words come from the game's message files, and the label names where they go.

## The catalog

Design verdicts follow the design note (Link's Awakening-style paged menus; Select opens them; Start does what it always
did; a corner "skip" prompt). **Menu page** = a page in the paged menu. **HUD** = drawn over the game. **Prompt** = shown for
a moment, with its own input. **Not needed** = nothing the one-screen game has to show.

| # | Page or state | Layouts (archive) | What it shows | Touch targets | Textures (names, main families) | One-screen design |
|---|---|---|---|---|---|---|
| 1 | **The frame in play** (always up with the map or a menu) | `Gm_MainSystemBaseB` (Lyt_Game); parts `Gm_CategoryBtn` x3, `Gm_CategoryIconBtn` | the wood frame; the B-button slot with the sword, the master sword's three levels and the swim icon; the rupee count; four buttons | `L_Warp_00/B_Btn_00` (Irene's bell), `L_Collect_00/B_Btn_00` (Gear), `L_Item_00/B_Btn_00` and `L_Item_01/B_Btn_00` (Items) | `Cmn_CategoryBase`, `Cmn_CategoryBtnOff`, `Wood_01`, `Wood128_02`, `ISS_BbtnBase_00`, `ISS_BbtnIcon_00`, `II_MKen32_00` to `_02`, `II_SwordA32_00`, `II_Rupy_00`, `II_Warp32_01`, `II_Kinshi32_00`, `CIS_Mizukaki_00` | split: the B slot and the rupee count are HUD; the four buttons become the menu's page tabs (Select opens them) |
| 2 | **Field map** | `Gm_FieldMap` (Lyt_Field); parts `Gm_MapSwitch`; pieces `Gm_Pin`, `Gm_PinSticked`, `Gm_LinkChecker`, `Gm_DestinationIcon`, `Gm_RaceGoalIcon`, `Gm_AreaMapArrow`, `Gm_PointingMarker` (Lyt_Game) | the world map, which scrolls; a switch between two maps; Link's marker; the pin stock; the destination and race-goal marks; an arrow on each edge that scrolls the map | `B_AreaMap_00` (drag the map), `B_PinUsableArea_00` (place a pin), `B_StateBase_00` (the pin stock), `B_BtnScope_00` (zoom), `B_BtnKinSta_00` (the Maiamai view), `L_MapSwitch_00/B_MapSwitch_00` (switch map); pins: `B_StateStick_00`, `B_PinL_00`, `B_PinS_00` | `FieldMapBase_00`, `_01`, `_03`, `_04`, `DummyMapTexture`, `MapScopeBright`, `MapScopePlus`, `MapSwitch_00` to `_02`, `PinShadow`, `PinStickedBase`, `PinInvalid_00`, `PinAlpha`, `PinBB`, `PinBright`, `LinkChecker_00`, `LinkChecker_01`, `DestinationIcon`, `RaceGoalIcon`, `AreaMapArrow`, `PointingMarkerL_00`, `_01`, `PointingMarkerS_00`, `_01` | menu page "Map" (first page). Zoom and the switch become buttons; scrolling is the stick; the marker for the pointer is not needed with a controller |
| 3 | **Pin menu** (a pin was placed or picked) | `Gm_PinMenuWindow` (Lyt_Field) | a balloon over the pin: pin colors red, blue, yellow, and delete | `B_BrightR_00`, `B_BrightB_00`, `B_BrightY_00`, `B_PinBtnDelete_00` | `PinBalloonBaseB_00`, `_01`, `PinBalloonBright`, `PinBalloonDeleteOff00`, `PinBalloonRed01` | prompt on the map page (a small popup at the cursor) |
| 4 | **Maiamai view of the map** | the field map's own groups `G_BtnKinsta_00`, `G_IconKinsta_00`; `Gm_MaskKinstaBtn` (Lyt_PowerUp) | how many Maiamai are left in each region, over the kingdom maps of row 6; no single one is marked (docs/map.md) | `B_BtnKinSta_00` (the button; inside `Gm_FieldMap`) | `KinstaBackIcon`, `KinstaIcon`, `BtnKMap_00`, `BtnKMap_00S`, `BtnExtension00`, `BtnExtensionS`, `MaskKinsta` | a button on the map page. "Kinsta" is the game's own name for the Maiamai (the actor `ObjKinSta`) |
| 5 | **Dungeon map** | `Gm_MainSystemDungeonMapB` (Lyt_Dungeon); parts `Gm_FloorButton` x4, `Gm_UpButton`, `Gm_DownButton`; icons `Gm_DungeonIconB` | the dungeon's floor plan in a stone frame, the dungeon name, the floor buttons and an up and a down arrow; icons for stairs, valves, a propeller, a warp point, the entrance and Link | `L_FloorButton_00/B_FloorButton_00` to `_03`, `L_UpButton_00/B_UpButton_00`, `L_DownButton_00/B_DownButton_00`, `B_MemoArea_00` (named for a memo area; what it does: not checked) | `DungeonMapBase_00`, `DungeonMapOutLineB`, `DungeonMapOutLineR`, `FloorBtnBase`, `FloorBtnBright`, `FloorBtnCheckOff`, `FloorBtnNormalOff`, `FloorBtnAlpha`, `ArrowUpBase`, `ArrowDownBase`, `DMBtnMask_00`, `DMBtnMask_01`, `MapIcon32Boss`, `MapIcon32LinkG` | menu page "Map" in a dungeon (replaces the field map): floors on shoulder buttons or up/down |
| 6 | **Kingdom maps** | `Gm_KMapLight` (Lyt_Light), `Gm_KMapDark` (Lyt_Dark) | a picture per region with a label each (9 in Hyrule, 7 in Lorule) | none | `KMapLight_00` to `_07`, `KMapDark_00`, `_02`, `_03`, `_04`, `_06` | the Maiamai view of row 4 (docs/map.md): each label is a region's count |
| 7 | **Irene's weathervane map** | `Gm_WarpBtnL`, `Gm_WarpIconL` (Lyt_Light); `Gm_WarpBtnD`, `Gm_WarpIconD` (Lyt_Dark); `Gm_WarpBalloon`, `Gm_WarpChoices` (Lyt_Field) | the map with a button on each weathervane that has been visited, new and already-visited marks, a balloon with the place's name, then OK, Cancel and Back | `B_WarpBtn_00` (one per weathervane); `L_BtnOK_00/B_Btn_00`, `L_BtnCancel_00/B_Btn_00`, `L_BtnBack_00/B_Btn_00` | `WarpBtnD_00`, `WarpBtnD_03`, `WarpIconDNew_00`, `WarpIconDNewF_00`, `WarpBalloonLT`, `WarpBalloonRT`, `Cmn_CategoryBtnOff` | menu page "Warp" (opened by the bell, as the base frame's bell button does); the OK/Cancel is a prompt |
| 8 | **Items** | `Gm_MainSystemItemB` (Lyt_Game); parts `Gm_SelectItemBtn` x22, `Gm_SelectItemRootBtn` x2, `Gm_SelectItemSlideBtn`; pieces `Gm_ItemSelectFrame`, `Gm_ItemSelectBaloonB`, `Gm_ItemSelectTextB` | a scrolling window of 20 item slots, a scroll bar, the X and Y shortcut buttons, a cursor, a description strip, and a "Decide" balloon | `L_ItemPanel_00/B_Btn_00` to `L_ItemPanel_19/B_Btn_00`, `L_SlideBtn_00/B_Btn_00`, `L_Xbtn_00/B_Btn_00` and `/B_Btn_01`, `L_Ybtn_00/B_Btn_00` and `/B_Btn_01`, `L_Drag_00/B_Btn_00`, `L_Drag_01/B_Btn_00`, `L_Close_00/B_Btn_00`; the balloon `B_Decide_00` | `ISS_ItemBtnOff01`, `ISS_ItemBtnOn01`, `ISS_RootBtnOnOff`, `ISS_BbtnCursor_03`, `_04`, `ISS_OkiniFrame_00`, `ISS_OkiniMeterBtn_00`, `ISS_OkiniMeterMemori_00`, `ISS_SCFrameBase_02`, `_03`, `ISS_SCScroll*`, `ISS_WindowFrame*`, `ISS_XbtnIcon_00` to `_02`, `ISS_YbtnIcon_00`, `_01`, `ISS_SCBtnDecide_00`, `ISS_CursorBase_00`, `_01`, `_04`, `ISS_Cursor_00`, `ISS_CursorPushX_00`, `ISS_CursorPushY_00` | menu page "Items": a grid with a cursor; drag-to-assign becomes select then press X or Y |
| 9 | **Items: first-time tutorial** | `Gm_ExplainItemMaskB`, `Gm_ExplainItemSetB` (Lyt_Game) | dimming masks over the Y button, X and Y, the item, the bell-less item and the scroll handle, with two balloons ("drag", "drop") | none | `ISS_OkiniMeterBtnMask_00`, `ISS_RootBtnMask_00`, `ISS_TutorialFukidashi_00` to `_02`, `AI_Attention_00`, `AI_Attention_02` | not needed (the drag it teaches is gone with a controller); keep the plain item-change hint as a prompt |
| 10 | **Gear** | `Gm_MainSystemCollectB` (Lyt_Game), `Gm_MainSystemCollectContentsB` (Lyt_Collect); part `Gm_CollectItemBtn` x26 | 26 slots, each a piece of gear or a counter, in the same wood frame | `L_Close_00/B_Btn_00`; each slot `L_<name>_00/B_Btn_00` for `Sword`, `Clothes`, `Shield`, `Bracelet`, `Glove`, `Boots`, `Mizukaki`, `Bee`, `Torisetsu`, `PendantR`, `PendantB`, `PendantG`, `Kjy`, `Zor`, `Grn`, `Inp`, `Mpl`, `Rcy`, `Sis`, `Heart`, `Rupee`, `Kinsuta`, `KimoB`, `KimoY`, `KimoP`, `Kouseki`; counters are text labels `T_Rupee_00`, `T_Kinsuta_00`, `T_KimoB_00`, `T_KimoY_00`, `T_KimoP_00`, `T_Kouseki_00` | `CIS_Base_00`, `CIS_Sword_00`, `CIS_PowerUpSword_00`, `Wood_01`, `FR_DecoFrameBase32_01`, `FR_DecoFrameLB64_02`, `FR_DecoFrameLT64_02`, `PT_JamiJami32_02`, `CIS_BaseBokashi_00` | menu page "Gear": a grid; what touching a slot does is code, not layout: not checked |
| 11 | **Shop explanation** | `Gm_ShopTutorialB` (Lyt_Game), `Gm_RentalShopTutorialB` (Lyt_Rental) | a paper card with an item picture, its name and its text, with one looping animation per item (about 25 in the shop card) | none | `ST_PaperBG`, `ST_PaperCorner`, `ST_FontNormal`, `FR_DecoKado32_00`, `FR_IndexFrameL_02`, `IG_WindowBokashi_00`, `Wood_01`, `ST_Bom_01`, `ST_Hmr_00`, `CIS_Shield_00` | prompt (an info card beside the item for sale). There is **no bottom-screen shop list**: of the 56 bottom-sized layouts none, by its pane names, is a list of wares; where the wares are shown: not checked |
| 12 | **Shadow Link battle** (the StreetPass duel; the `SRC` layouts) | `Gm_SRCMainSystemBaseB` (Lyt_Versus), `Gm_SRCSettingB`, `Gm_SRCShadowLinkInfoB` (Lyt_Game) | the duel's frame: the opponent's name and medals, a row of 19 inactive heart slots and one active heart, the rupee count, the item icons (7 parts), with four level animations (`Lv1` to `Lv4`) | none | `SRC_KenshouBase_00`, `SRC_Medal32_00`, `SRC_MedalNum_00`, `SRC_Heart_00`, `SRC_WinFrame_00` to `_04`, `SRC_FrameLight_00`, `SRC_SoubiBase_00`, `SRC_SoubiItemBase_00`, `SRC_SoubiSubBase_00`, `SRC_Otachidai_00`, `HeartFrameL`, `HeartHL`, `HeartInactiveBlank`, `Heart_00`, `Heart_01` | HUD (hearts, rupees, items are the game's HUD) plus a prompt for the opponent's info |
| 13 | **Octoball Derby** | `Gm_StadiumB` (Lyt_Stadium) | a wood card with a window and a caption saying what the stick does | none | `SlidePadCaption`, `DialogWindow_00` to `_03`, `Wood_01` | prompt (a corner hint for the first seconds of a turn at bat) |
| 14 | **Cutscene skip** | `Cm_SkipB` (Lyt_Demo) | a plain backdrop and a Skip button | `B_SkipBtn_00` | `SkipBtnOffL`, `SkipBtnOffR`, `SkipBtnOn`, `8x8White_00` | prompt: the corner "skip" prompt in the design note; Start skips |
| 15 | **Title** | `Mn_TitleB` (Lyt_Menu) | the title's backdrop and a "press a button" line | none | `FileSelectBG` | not needed (the title is a full-screen of its own) |
| 16 | **Story told in paintings** | `Mn_StoryDemoB` (Lyt_Menu) | one text card under the painting on the top screen | none | `FS_DemoBase_00` | prompt: the text goes with the painting, in the middle of the view |
| 17 | **File select** | `Mn_FileSelectB`, `Mn_FileSelectBtn`, `Mn_FileState`, `Mn_FileMenuBtn`, `Mn_FileStartBtn`, `Mn_FileBackBtn`, `Mn_FileHardModeBtn` (Lyt_Menu) | three file plates with number, hearts (20 slots), the Hero Mode mark and the file's progress icons (seven sage icons and three emblems); the Copy, Delete, Start, Back, name, normal and hard mode, and OK buttons; delete's three-command confirm; a "files full" notice | `B_FileOne_00` (each plate); `L_Copy_00/B_FileMenuBtn_00`, `L_Delete_00/B_FileMenuBtn_00`, `L_Start_00/B_FileStartBtn_00`, `L_Back_00/B_BackBtn_00`, `L_SetName_00/B_FileMenuBtn_00`, `L_NormalMode_00/B_FileMenuBtn_00`, `L_HardMode_00/B_FileHardModeBtn_00`, `L_OK_00/B_FileMenuBtn_00` | `FileBtn_01`, `FileBtnB_00`, `FileBtnC_00`, `FileBtnT_00`, `FileHeart00`, `FileNumberBase`, `FileNumberBaseHard`, `FileNumberOne`, `FileMenuBtnC00`, `FileMenuBtnOff00`, `FileMenuBtnHardC00`, `BackBtnOff`, `DeleteCommandL`, `DeleteCommandR`, `DeleteCommandX`, `FileHeadLine_00` to `_02`, `CIS_Pendant_00` to `_02` | a full screen of its own (the file select, drawn as a page in the middle of the window) |
| 18 | **Name entry** | none in the layouts | `Mn_KeyBoardGuideT` (top) is the only layout that mentions it | not in any bottom layout | | the keyboard itself is not in a layout; whether the game uses a system keyboard for it: not checked. Needs an on-screen text entry of our own |
| 19 | **Generic pieces** | `Cm_ScreenB`, `Cm_HomeBtnB`, `Cm_AbtnIcon`, `Cm_SelectFrame` (Lyt_Common) | a full-screen fade, the "HOME menu not available" sign, an A-button icon with a flash, the file select's cursor | none | `8x8White_00`, `HomeNixSign_NW4C`, `BI_AbtnIcon_00`, `BI_AbtnIconFlash_00`, `FileSelectCursor`, `FileSelectCursor_01` | not needed (the fade is the menu's own; the HOME sign has nothing to guard) |

Counts: the 44 stand-alone bottom layouts are covered by rows 1 to 19 as the pages and pieces named above; the other 12
bottom-sized layouts are parts (`Gm_UpButton`, `Gm_DownButton`, `Gm_FloorButton`, `Gm_MapSwitch`, `Mn_FileBackBtn`,
`Mn_FileHardModeBtn`, `Mn_FileMenuBtn`, `Mn_FileStartBtn`, `Mn_FileState`, `Gm_HeartEffects`, `Gm_HeartInactive`, `Gm_Key`) named
in the rows (the last three are pieces of the top screen's HUD). The 44 stand-alone bottom layouts hold **95 touch-target boxes** between them (counting every instance of a part, so the item grid's 20 slots and the gear page's 26 each count). The 91 top layouts (message windows, the HUD's hearts and rupees, titles, the credits, minigame results, the
`Lyt_Obaba` pages) are the top screen's, and are not in this catalog.

## Against A Link Between Screens

Its `screen.cpp` tells the touch screen's frame from the textures it draws (a hash of each texture's content) and keeps
six frames (`None`, `Play`, `Title`, `Menu`, `Story`, `Game`). It names twelve situations: play (the map scroll, rupees, pins,
zoom, the B slot, the Gear and Items buttons), the dungeon map, Items, Gear, the weathervane map, the cutscene Skip button,
the file select (its list and its other screens), the title, the story card, Octoball Derby's card, the cucco minigame's
black cover, and the bell moved beside the screen.

- **We agree on:** rows 1, 2, 5, 7, 8, 10, 13, 14, 15, 16 and 17.
- **They treat as one "Menu" what we list apart:** the pin menu (3), the Maiamai view (4), the kingdom maps (6), the
  weathervane's OK, Cancel and Back (7), the Items tutorial (9), the shop explanation (11) and the Shadow Link battle (12).
  Their code says nothing of the Shadow Link pages, the kingdom maps or the pin menu (a search of their `native/runtime/albw` for those words: none), mentions the shops only in a comment (`screen.cpp` line 925) and "Maiamai" only as a save-field offset.
- **They see that we cannot from files:** the cucco minigame's black cover (a screen painted over in solid black: no layout is named for it; not checked here) and the bell moved beside the screen (a presentation choice of theirs).
- **We have that they cannot:** the structure of each page: every touch target by pane name (95 boxes across the 44 stand-alone bottom layouts), the
  groups and animation names, the 20 item slots and the 26 gear slots, and which layouts are top and bottom.

## The text on the pages (ALBW-85)

**How a text box gets its words.** A text box (`txt1`) names a message label (its own name field). The labels are looked up in the page's message file:

- The message files of a language are in `<region>_<language>/<Set>.szs` (`LanguageBoot.szs` for the set `Boot`), under the names `<region>_<language>/<layout>.msbt`:
  the archives keep no names, and the SARC hash (key 0x65) of that name matches the file for **97 of the 97** layouts of `Boot` (checked against `US_English/LanguageBoot.szs`).
- Which layouts a set holds is in `/World/Byaml/Message.byaml`: a hash of set name to a list of layout names (39 sets: `Boot` 97 layouts, the scene sets
  `FieldLight`, `FieldDark`, `CaveLight`, ... and test sets). The game's loader for a set is at 0x004ADFE4 (the one caller, 0x004EEEF4, passes the set's name);
  0x004AE4E0 (ported, docs/messages.md) walks the set's list and builds each file's name with the format `%s.msbt` (0x004AE7DC, its other copy 0x004AE4D8
  is used by 0x004AE144), opening it through 0x004AF2A0 and keeping the file in a map by name at offset 0x4C of the message manager. (The event system's flow files
  use `%s.msbf`, 0x0030A1CC, 0x0069E940.) The viewer finds a layout's set in that file with the game's BYAML reader (`src/apps/viewer/message_sets.h`): `Boot` and the
  64 room kinds' names are asked for, the first by name that lists the layout taken.
- A box inside a part (a button) is found as the parts' names joined by `_`, then the box's label: `L_Btn_00` + `_` + `T_Name_00`. When that is not a label of
  the file, the plain label is tried; and a part's own layout name is tried as a second file.
- The game's own lookup of a box's words is `0x00167E48` (docs/text.md, "Where a box's words come from"), through the message manager's
  `0x005826A4`. It has no second try: the file is the layout's, the label the box's text ID. The library's find by label, `0x0011EBA8`, is reached from
  the end of `0x0011EB7C`, which runs into it. (0x0011E898 and 0x0011EAA4 are the event system's, for its flow files.)
  The viewer's rule above was checked against the data instead: the English pages show their words (Collect, OK, ...).

**The font** is `MessageFont.bffnt`. The game's font table at 0x0013B020 registers `MessageFont.bffnt` and `HyliaFont.bffnt` (names at 0x0013B3D4 and 0x0013B3E8) with the
path format `%s/Font` (0x0013B40C). The boot archive's two fonts are hash-named, and the hash of `US/Font/MessageFont.bffnt` is the larger font's (274,400 bytes,
686 glyphs) and of `US/Font/HyliaFont.bffnt` the smaller (24,888 bytes, capitals only). So `MessageFont` is the large one. Every text box of the 82 layouts
that name a font names `MessageFont.bffnt`.

**Control codes** (what `message_display_text` does with the tags found in `LanguageBoot`, read off the messages that hold them, not off the game's code):

| tag | seen in | shown as |
|---|---|---|
| 0.3 (parameter 9, 10, 11 or 0xFFFF) | a word set in a color; 0xFFFF ends it | the color of that number (docs/messages.md, "Colors"): the viewer shows the words in it |
| 0.2 (parameter 100) | text size | nothing |
| 1.2, 1.3 | a player name, a user name | `{1.2}`, `{1.3}` |
| 1.0, 1.4, 1.10 | a name, an item name, a medal count | `{1.0}`, `{1.4}`, `{1.10}` |
| 1.5 | a rupee count | `{1.5}` |
| 2.0, 2.1, 2.2 | a sage, a place, a name from a table (first parameter byte is its id) | `{2.1:13}` |
| 1.1, 1.6 to 1.9, 1.12 to 1.17 | choice, wait, pause, coloring and sound marks | nothing |

**Counts on the 44 pages (English, the pages after their open animation, headless, local only):** 75 text boxes are drawn.
19 show a message's words; 17 show a marker for a value game code fills in (14 of them nothing but the marker, 3 text beside one); 21 have a message with no text in it
(game code fills the box in; the two dungeon-map pages `Gm_KMapDark` and `Gm_KMapLight` hold 16 of them); 18 keep the layout's own default text (13 have no label
at all, 5 have a label with no message in the page's file).

Per page, the boxes that are not the plain words: markers on `Gm_MainSystemBaseB` (1), `Gm_MainSystemCollectContentsB` (6), `Gm_SRCMainSystemBaseB` (4),
`Gm_SRCSettingB` (3), `Gm_SRCShadowLinkInfoB` (3); empty messages on `Gm_ExplainItemSetB` (1), `Gm_KMapDark` (7), `Gm_KMapLight` (9), `Gm_ShopTutorialB` (2),
`Mn_FileSelectB` (1), `Mn_StoryDemoB` (1); default text kept on `Gm_MainSystemBaseB` (3), `Gm_MainSystemCollectB` (1), `Gm_MainSystemDungeonMapB` (5: it has no
message file; its set is not in `Message.byaml`), `Gm_MainSystemItemB` (1), `Gm_RentalShopTutorialB` (2: labels with no message, the layout is in no set),
`Gm_WarpChoices` (3), `Mn_FileSelectB` (2), `Mn_FileSelectBtn` (1). The viewer prints these with `--pages` (docs/viewer.md).

## What a page shows when it opens (ALBW-86)

A page's layout holds every state of a button at once (the Collect bar and both item buttons at the same place, every sage icon on top of
the next). The game's code shows one by running animations when the page's controller is built and when its first state is entered:
each call binds a layout animation to one group of the page's panes and plays it forward (it ends on its last frame), holds its frame 0,
holds its last frame, or plays it backward. The helpers are 0x002317C0 (play by mode; its float is a rate in frames per step, not a
frame), 0x002313DC (hold frame 0), 0x00231524 (hold the last frame), 0x00231448 and 0x00231488. A group is the layout's own list of panes
(LayoutGroup); an animation bound to it moves those panes and everything below them, and the materials they use, and nothing else.

`shared/page_states.toml` is the table: one row per call, with the address of the call, the page, the animation, the group and which end
it rests on. `src/platform/ui/page_states` reads it; the viewer rests each row's animation on that frame after the by-name rule has
played the page's open animation. A page marked `complete = true` skips the by-name rule: its rows are the whole state. Where the code
chooses by a fact about the save, the row carries `when`, a list of named conditions (each defined once at the top of the file with the
address of its getter). The viewer has no save, so each condition has a `viewer_value`: true for a player who has everything, except where
true would hide something (the B-slot icon's "value 41 or more" is false so the icon shows).

Traced (USA code.bin; every address is in the table): the base page (Item_01 slid out of the way by the constructor at 0x0043ED6C; the
B-slot icon scale-in or scale-out chosen at 0x0043F904), the field map (0x0044C360), the items page (0x0047C5FC), the file select's eleven
icon groups (0x0045CA48) and a file select button's Wait state (0x00474904). Rendering the 44 pages before and after changes two: the base
page (the Item_01 button no longer shows over the Collect bar) and the items page (the slide panel rests on frame 0). The others render
as before.

Where a getter plainly reads a save field, so the later menu story can wire it: not matched to any save_progress field in this story (the
two B-icon getters are not traced far enough to say); nothing is wired to a save.

Not traced, so left as the layouts have them: which one of the five B-slot icons shows; the file select's prompt panes that overlap (no
animation at its Wait state hides them, and the search above found no visibility call); the field map's second hold at 0x0044C39C; the Pin menu,
dungeon map, warp, skip and gear pages and the other pages not named above.

Colored words: the message tag 0.3 with parameters 9, 10 and 11 (a 0xFFFF parameter ends the run) is the game's color tag; the colors are the
message project file's list (docs/messages.md, "Colors"), and the viewer draws those words in them. None of the 44 bottom pages holds a colored message
(counted with `--pages`, the `colored` column); colored words are in dialogue. The rule that the color replaces the box's own red, green and blue and keeps
its alpha is **ours, not traced** in the game's drawing code.

File select's prompts: the layout `Mn_FileSelectB` has all of its prompt panes visible at once (the three text boxes `T_HeadLineText_00`, `T_FileFull_00` and
`T_Delete_00`, the six menu buttons `L_OK_00`, `L_Copy_00`, `L_Delete_00`, `L_NormalMode_00`, `L_HardMode_00` and `L_SetName_00`, `L_Start_00`, `L_Back_00` and
`N_DeleteCommand_00`), and the game shows one set at a time. **Not traced**: the code that hides the others. Searched (2026-12-16): the controller's
constructor (`0x0045BB5C`), its 22 states' 67 handlers (the table at `0x006A5B4C`, from `0x00456FD0` to `0x0045B84C`) decompiled and read for a visibility or
flag write (none), the layout library for a function that sets and clears bit 0 of a pane's flag byte (none with that shape; the matches are the
Maiamai, player and sound code's own flags), and `0x004576CC` (it looks like a prompt switch with eight cases, but it is the button highlight: it moves the
select frame and plays the select sound). The buttons and text boxes are objects of their own (`0x00482360`, `0x00482800`, `0x00474FCC`) that play
animations in their part layouts; whether those animations hide them was not read to the end. So no pane-visibility rows are in `page_states.toml`.

## Not settled

- Which of a page's text is which in the game's own code (the lookup of a label): see "The text on the pages".
- The layout loader 00404664's part for materials and text is not read; the material and text-box layouts in
  `tools/layout.py` are worked out from the files and checked across all 147 (the part and group references all resolve), not
  from the loader.
- Which page opens when, and by which button, is game logic and is not in the layouts.
- `Gm_Heart` (version 0x02020000) is probably never loaded: nothing names it and the loader's header check would refuse it.
  Not checked in play.
- What a gear slot or an item slot does when touched: code, not layout.

## How a rectangle is worked out (the runtime reader)

`src/platform/assets/layout` reads a layout at run time from the player's own files and gives every pane's rectangle in the
layout's own pixels (x right, y down, the top-left corner is 0,0; a bottom page is 320x240). The rules were read off the dump's files
and checked on the Items page, where the 20 slots come out as a 5x4 grid of 44x42 boxes inside the window pane and the screen; the
code is in `src/platform/assets/layout.h`.

- **Origin byte.** Bits 0-1 are the pane's own horizontal anchor (0 center, 1 left, 2 right), bits 2-3 its vertical anchor (0
  center, 1 top, 2 bottom). The values in the dump are 0, 1, 2, 4, 5, 6, 8, 9 and 10, so the parent-anchor bits (4-7) are never set; the
  reader counts them and does not apply them. (`tools/layout.py` keeps the raw byte and its docstring's "origin % 3, origin / 3" is not
  the rule: 4 is "center, top", which puts `P_BaseT_00` at the top of its page.)
- **Position.** A pane's translate is where its anchor point sits, measured from its parent's anchor point (not the parent's
  center), y up. The layout's root pane is at the middle of the screen. A child's translate and size are multiplied by the product of
  its ancestors' scales.
- **Parts.** A part pane (`prt1`) is expanded as a pane whose children are the referenced layout's panes below its `RootPane`, from the
  part pane's anchor point, scaled by the part's scale and its magnify (1,1 in all 270 parts of the dump). The referenced layout's own
  size (400x240 for the button layouts) is not used.
- **Overrides.** A part lists named panes inside it, each with a flags byte and a 52-byte block of 13 floats (offset from the `prt1`
  block's start). Bit 3 of the second flag byte (0x08) replaces the pane's translate (floats 2 to 4), 0x10 its size (10 and 11), 0x20
  its scale (8 and 9). The dump's flag values are 0x01 (no block), 0x08, 0x10, 0x20, 0x80 and 0x88; 0x01 and 0x80 are not applied.
  The reader applies 52 overrides across the 44 bottom pages; which panes they name is not listed here. The pane blocks stored
  after the properties (new materials, text) change what is drawn, not where, and are not read.
- **Not applied:** rotation (no bounding box in the dump has one, and the reader says if one does); a layout's own `lyt1` origin byte.
- **What it cannot know:** a layout's base state. `Gm_FieldMap`'s zoom and Maiamai buttons sit left of the screen's edge in the
  file (their animations slide them in); the reader gives the file's positions. Posing the panes with an animation first is
  `layout_anim` (below).

## How the d-pad moves between targets

`src/platform/ui/focus_nav` gives each touch target its up, down, left and right neighbor. The rule is directional focus search by
weighted distance, the scheme of Android's `FocusFinder` (a candidate must lie in the direction; the smallest weighted distance wins)
and the CSS Spatial Navigation draft's nearest-candidate rule, done on the targets' centers: the candidate's center must be ahead (its
distance along the direction above 0) and inside a cone (60 degrees either side by default); its score is the center distance plus
twice its distance across the direction; ties go to the smaller cross distance, then the lower index; a hidden or disabled target is
neither a start nor a candidate; wrapping is optional per page and goes to the best aligned target at the far side. Centers are used
instead of edges because the pages mix 44-pixel slots with 320-pixel bars: a bar's center sits above or below every slot beside it.

## Layout animations (the runtime reader)

`src/platform/assets/layout_anim` reads the touch screen's animation files (`.bflan`, 907 of them, all read without refusal) and poses
a layout's panes with them; `src/platform/ui/page_targets` places the posed page and gives its Bounding panes as navigation targets.
The file's framing is the layout's. The page block (`pai1`) holds the frame size, a flags word whose bit 0 is "loops" (78 files, among them `*_Loop` and `*_Wait` ones; read from the names, not from the game's code; the
rest hold at the end), and a table of targets, each a pane or a material with up to a few tags. The tags that matter here:

| Tag | Targets | Curve |
|---|---|---|
| `FLPA` | pane transform: 0-2 translate x y z, 3-5 rotate x y z, 6-7 scale x y, 8-9 size width height | Hermite |
| `FLVI` | visibility (0), non-zero shows | step |
| `FLVC` | vertex colors 0-15, and pane alpha as target 16 (0 to 255) | Hermite |
| `FLMC`, `FLTS`, `FLTP`, `FLFS`, `FLAC` | material color, texture transform, texture pattern, font shadow bytes, alpha reference | applied by `apply_anim` (docs/layout-raster.md) |

A curve has one type byte; the files use only 1 (step: FLVI and FLTP) and 2 (Hermite: everything else). There is no separate "linear"
type: a straight slide is a Hermite curve whose slopes are the chord (the field map's -162 to -208 over 20 frames carries -2.3 per frame
at both ends). A Hermite key is a frame, a value and a slope in value per frame; a step key is a frame and a 16-bit value.

**Evaluation is the game's own** (the tiebreak the story asked for), found in the animation tag walker at `0x003FE8C8` (it dispatches
on the tag's four letters): the Hermite
search and blend is `0x003FF720` and the step search is the loop at `0x003FEB54`. Read from that code: a curve with one key, or a
frame at or before the first key, gives the first value; at or after the last key, the last value; otherwise a binary search finds the
bracketing keys (a frame equal to a key's frame falls in the earlier gap); a frame within 0.001 of the upper key gives that key's value
(or the next key's when two keys share a frame, which is how a jump is stored); a step curve gives the lower key's value; a Hermite curve
blends with the basis `h0 = 2t^3 - 3t^2 + 1`, `h1 = -2t^3 + 3t^2`, `h2 = t^3 - 2t^2 + t`, `h3 = t^3 - t^2`, as
`h0*v0 + h1*v1 + dt*(h2*s0 + h3*s1)`; the constants (1, 2, 3, -2) are the words at `0x003FF888`-`0x003FF894` and the 0.001 at
`0x003FF880`. The reader works the basis in the same order as the VFP code so the rounding is the same. Not checked: the code that
moves the playing frame forward and decides when a looping animation wraps (our rule is the file's flag: wrap at the frame size).

**Key frames are the animation's own time.** Each file also has a `pat1` block with a start and end frame; in the 907 files these name a
stretch of a longer timeline and are not used. Many files have keys outside
`0..frame size` (1,124 curves have a key past the frame size, 1,077 have a negative frame) and they are evaluated as written.

**Which animation is a page's open state.** From the code: not found. The field map's controller (`0x0044C460`-`0x0044E87C`) is a state
machine that registers its animations by name and index in `0x0044BB94` (`InBtnScope` is index 4 and `OutBtnScope` index 5) and starts
them through the play helper `0x002317C0` from several states, but which call is "the page opened" was not traced to the end. So the
choice is **by name**: an animation of the page whose name after `<page>_` is `In` or `In` followed by a capital letter or digit
(`In`, `In2Btn`, `InBtnScope`, `InIcon`), and not `InOut...`. Pages with one clear in-animation (the field map's `InBtnScope`, the
base page's `In`/`In2Btn`/`InIcon`, the items page's `InBtn`) are right by this rule; the rule also takes sub-state animations that are
not a page opening (`Mn_FileSelectB`'s `InDelete` and `InFileFull`, `Gm_PinMenuWindow`'s `InBalloon`, `Gm_WarpBtnL`'s `InShine`), so a
page's choice is a list that someone checks when the page is wired in. Where a page has several, they are all applied, at the largest
frame size among them, each held at its own end.

**Local check** (a survey over the dump, not committed): of the 44 bottom pages, 32 have an open animation by this rule; 112 panes of
those are posed and every animation target name is a pane of its page (none unmatched). Only one page's numbers change from the base
state to the open state: `Gm_FieldMap` goes from 1 target wholly off-screen to 0; its two buttons land at x -4..50, y 0..52
(`B_BtnScope_00`) and x -7..40, y 55..99 (`B_BtnKinSta_00`) in screen pixels, from x -50..4, y -46..6 and x -55..-8, y 55..99 in the
base state: on screen, though the left 4 and 7 pixels still lie past the edge. Across all pages, off-screen targets go from 1 to 0,
unreachable stay at 4 and non-returning pairs at 28 (no animation changed a page's navigation but the field map's, which only moved a
target onto the screen).
