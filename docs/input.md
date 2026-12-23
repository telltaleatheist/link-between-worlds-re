# Controller and keyboard input

`src/platform/input/` turns SDL3 gamepads and the keyboard into the 3DS's pad state. The game reads it through its own
pad read (ALBW-240, "The pad read" below): `GameInputLibrary` (src/platform/input/game_input_library.h) answers the HID
layer's read with `PadInput::update()`, once each time the game reads the pad (once per refresh step, decision #812's
fixed 1/60 s step).

## API

    albw_input::PadInput in(albw_input::input_config_from_doc(settings_doc, &problems));   // settings.toml, docs/config.md
    in.scan_connected();                         // after SDL_Init(SDL_INIT_GAMEPAD)
    // each SDL event: in.handle_event(e);       // hot-plug (SDL_EVENT_GAMEPAD_ADDED / _REMOVED)
    albw_input::PadState s = in.update();        // once per step: held, pressed, released, cpad_x, cpad_y

The first connected pad plays; when it is unplugged the next one takes over. The keyboard always works, together with
the pad. `update()` takes an optional key array so tests need no keyboard.

## Where each value comes from

The module is MIT-licensed so it can be shared with other 3DS rebuilds (ALBW-234). It was written from the sources in
this table only; no other port's code was used.

| value | what we use | source |
|---|---|---|
| button word bits: A 0, B 1, Select 2, Start 3, D-pad right 4, left 5, up 6, down 7, R 8, L 9, X 10, Y 11, ZL 14, ZR 15, C-stick 24 to 27, Circle Pad right 28, left 29, up 30, down 31 | `hid_pad.h` | libctru's public `include/3ds/services/hid.h` (`KEY_A = BIT(0)` ... `KEY_CPAD_DOWN = BIT(31)`); it names no bits 12 and 13. 3dbrew's HID pages refused the fetch (HTTP 403). |
| three words per pad entry (held +0, pressed +4, released +8) and two signed 16-bit Circle Pad values (x +0xC, y +0xE) | `PadState` | the game's own pad reader, USA 003D3800 (from the player's `code.bin`): it reads the entry from the HID layer (003E5F2C), clamps the stick (003D4C40), then `held &= ~0x2000` (003D38A0), `pressed = held & ~previous` (003D38A8 to 003D38B4) and `released = previous & ~held` (003D38B8 to 003D38C0); the Circle Pad values are the signed halfwords at +0xE and +0xC (003D3864, 003D3874). |
| bit 13 is cleared | `kClearedBit`, never set | the same instruction, 003D38A0 |
| Circle Pad range: -154 to 154 on each axis, y up | `kCpadMax` | Azahar's HID service (`src/core/hle/service/hid/hid.cpp`, read for its facts only): `MAX_CIRCLEPAD_POS = 0x9A`, "the calibrated limit of the circle pad", measured with Input Redirector. The game itself never sees past 145: its pad reader's stick clamp holds the circle to 0x91 (below). |
| a direction bit when the position is more than 40 from the center, right or left within 60 degrees of the horizontal axis and up or down within 60 degrees of the vertical (a diagonal sets both) | `cpad_direction_bits`, `kCpadDirectionRadius` | Azahar's HID service: `CIRCLE_PAD_THRESHOLD_SQUARE = 40 * 40` and the tan 30 / tan 60 sectors of `GetStickDirectionState`. The HID system module sets these bits, not the game's code. Our compare is exact in integers (`3 y^2` against `x^2`). |
| the game's stick clamp | `albw::StickClamp` (src/game/sdk/pad_reader.h), the game's own code | the pad reader's constructor (003D5684) sets up the clamp (003D4CD4): the circle clamp's minimum 0x28 (40) and maximum 0x91 (145), a minimum of 0x24 (36) and maximum 0x91 for the cross, the mode byte 0 (+0xC), 0x8D (141) and the floats 1.5 and 141.0. The game's pad read applies it (003D4C40) and makes the stick from what it gives (003D49C4): "The pad read" below. |
| dead zone 15 percent, outer limit 95 percent, the round dead zone with the travel spread over the rest | `deadzone`, `outer`, `stick_to_cpad` | our comfort choices for modern sticks, not values the game uses (the game reads the raw numbers through its clamp); the round dead zone rescaled to the full range is the usual way to treat an analog stick. They are config keys for that reason. |
| trigger threshold 50 percent | `trigger_threshold` | our choice: half the trigger's travel presses ZL or ZR |
| face buttons by position (east is A) | defaults | the project goal: the right face button is the 3DS A, on a Switch Pro controller too. SDL3 names the positions `east south west north` independent of the letters printed. Not tried on a real Switch Pro in this story (the tests use SDL's virtual joystick). |
| keyboard defaults X Z S A, Q W E R, IJKL, arrows | defaults (`input_config.cpp`, not part of this module's MIT files) | albw-native `input.c`'s header comment, adapted |
| a key diagonal scaled to one direction's length | `update()` | ours: two keys would otherwise give a length of 218 against 154 |

### Where the module's files come from

| file | written from |
|---|---|
| `hid_pad.h` | libctru's hid.h (the bits), the game's 003D38A0 (bit 13), Azahar's HID service (the range and the direction rule) |
| `pad_input.h`, `pad_input.cpp` | this project's tests and the table above; SDL3's gamepad and keyboard API |
| `input_config.h`, `input_config.cpp`, `toml_lite.*`, `stick_repeat.*` | written for this project (the config format, the bindings, the menu's stick repeat) |

Not checked: whether the game reads ZL and ZR at all. Bits 14 and 15 are the New 3DS's extra shoulder buttons, and this game came out for the original 3DS. The default bindings stay as they are.

Both sticks are in `PadState` for the menu (`lstick_*`, `rstick_*`, -32767 to 32767), with `rstick_*` keyboard actions (default the keypad's 8, 2, 4, 6),
`stick_threshold`, `repeat_delay` and `repeat_interval` under `[gamepad]`, and `StickRepeat` (`stick_repeat.h`); docs/menu.md says how the menu uses them. They
are ours, not the game's.

Not in this story: touch (the touch screen becomes our menus, ALBW-14), the extra buttons (unbound), motion, rumble, hold-to-toggle.

## Tests

`tests/input/input_tests.cpp`, run headless (`SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy`; no window, no sound, SDL's
virtual joystick for the pad) through the ledger as `input_bit_layout`, `input_keyboard_buttons_and_edges`,
`input_keyboard_circle_pad`, `input_stick_scaling_and_dead_zone`, `input_gamepad_buttons_by_position`,
`input_gamepad_circle_pad`, `input_hot_plug_and_several_pads`, `input_config`, `input_both_sticks`, `input_stick_repeat` and `input_cpad_directions`. `tests/differential/test_input.py`
builds the program and registers them. Breaks tried (each failed the tests named, the restored code passed):
the ZL bit moved; pressed edge not derived; key diagonal not scaled; dead zone off; east mapped to south; stick y not
flipped; newest pad plays first; unplugged pad not forgotten; unknown keys not reported; default A changed; a bad number
accepted; trigger threshold ignored; an existing config file overwritten; the tan 60 boundary moved to tan 63.4 (ALBW-234: 1 of the 10 direction checks failed).

## The input task (ALBW-147)

The root task's prepare makes the input task first (at 0x004ECAF0, through the framework's slot +0x14, 0x0048E670, and
its slot +0x38, 0x0048E718). The request names the factory 0x006887A8 and the callback 0x0048D1EC, and leaves the
task's word null. The task is sead's ControllerMgr (vtable 0x006F5360, 0xDC bytes, "sead::ControllerMgr"), a calc task
(the 0x0048D088 task with one method tree node). Its instance is kept at 0x00714EE8. Ported in
src/game/sead/controller_mgr.h:

- **The constructor** (0x0048D41C) leaves the devices' list (+0xC0, offset 4) and the controllers' array (+0xD0) empty.
- **The prepare** (0x0048D288) with no parameter (the only request's) takes room for one controller from the current
  heap, then makes, each from the current heap:
  - the CTR device (0x0048BEE8, vtable 0x006F50AC, 0x1638 bytes, id 2), put in the devices' list. It starts nn::hid,
    builds the pad reader at +0x14, a touch panel reader inline at +0x54 and the accelerometer reader at +0x64, and
    keeps their addresses at +0x15BC, +0x15D0 and +0x15DC; it has no debug pad reader (+0x15F4 null). The statuses
    the readers fill each frame (+0x15C0 on) are left as memory had them.
  - the CTR controller (0x0048D77C over sead's Controller 0x00489C30 and ControllerBase 0x0048F99C, vtable 0x006F53C4,
    0x15C bytes, id 2), put in the array: 28 pad bits, the touch key at bit 15, and no stick directions in the pad bits
    (the CTR controller sets both sticks' start bits to -1). The pointer starts off the panel: the static initializer
    0x005EDD90 sets that pointer to -FLT_MAX twice (0x00714EC8) and its integers to INT_MIN twice (0x00714ED0).
  - the accelerometer addon (0x004983C0, vtable 0x006F6E50, 0x2C bytes), put in the controller's addons' list (+0x13C).
- With a parameter (the type 0x00727604: the most controllers at +0x04, a delegate at +0x08) it would take that much
  room and call the delegate with the task instead. No caller gives one.
- **The destructor** (0x0048D484) clears the instance when it is the task.

nn::hid's calls are on `albw::InputLibrary` (src/game/sdk/input_library.h, docs/fixes.md), which the platform layer
answers with the PadInput above; the pad reader the device builds at +0x14 is decompiled (below). The names are sead's (from sead's public decomp; not in this binary), matched by
layout.

### Each frame (ALBW-150)

The task's method (0x0048D210, slot +0x58, which the method tree calls each frame) runs each device's calc, then each
controller's. Ported in src/game/sead/controller_mgr.cpp:

- **The CTR device's calc** (0x0048BDDC) reads the pad (0x003D3800 into +0x15C0), the touch panel (0x003D48F4 into
  +0x15D4) and the accelerometer (0x003D4D38 into +0x15E0, then 0x003D4DFC turns it into g at +0x15E8), and sets bit 1,
  2 or 4 of +0x1634 for each read that gave something. The debug pad's read (bit 8) needs a reader the device's constructor doesn't make.
- **The controller's calc** (0x00489B3C) keeps what was held and whether the pointer was on, reads (slot +0x18), works
  out the derived bits (0x0048F7D4), runs the addons (an addon that answers true stops the idle count) and moves the
  idle count (the base's +0x108: up by one while 0x0048F330 finds nothing held, the pointer off and the sticks and
  triggers at 0; else back to 0). Then it runs the wrappers' calcs, given what was held before.
- **The CTR controller's read** (0x0048D4B4) finds the manager's device of kind 2 (0x0057E178, then a sead DynamicCast to
  the CTR device). When the pad read something, the 3DS's buttons become sead's pad bits (A 0, B 1, X 3, Y 4, the
  3DS's bit 12 bit 7, Start 11, Select 12, L 13, R 14, the d-pad up, down, left and right 16 to 19, and the Circle Pad's own
  directions (the 3DS's bits 30, 31, 29 and 28: up, down, left, right) 20 to 23). The Circle Pad's raw numbers become the
  left stick through nn::hid (0x003D566C), and the right stick and both triggers are set to 0. When the touch panel read
  something, its x and y become the pointer (0x0048F6C4), on while touched.
- **The derived bits** (0x0048F7D4): with a stick's start bit at 0 or more, its directions replace those four bits
  (0x0048F4E4). Then what was pressed and released since the last frame, the repeats (a bit held exactly its delay of
  frames repeats, then every `pulse` frames after; 30 and 1 by default; a pulse of 0 never repeats), the hold counts,
  the pointer's touched and released flags (2 and 4), and the pointer as integers (truncated, as the VFP converts).
- **The stick's directions** (0x0048F4E4): none below the release threshold (0.25), and below the hold threshold (0.5)
  only while one of the four was held. Otherwise the angle by sead's atan (0x004905E0, the table 0x006C53D8 read from
  the player's code.bin through albw::GameTables) picks one of eight 45-degree sectors: one direction near an axis, two
  near a diagonal. A stick at exactly 0, past thresholds of 0, gives right. No controller in this game uses it: the CTR
  controller turns both sticks' directions off (0x0048D77C), and the controller wrapper's base is built with them off
  (0x00498240).
- **The pointer** (0x0048F6C4): with a bound set (its corners ordered), a touch inside it (edges included) is made
  relative to the bound's corner and one outside turns the pointer off; with no bound (the default) it is taken as it
  is. The touch key's bit (15) is held while the pointer is on. Flag 8 asks for the pointer to be put off the panel when
  it is off.
- **The accelerometer addon's calc** (0x004982DC) copies the device's accelerations and raw numbers when its read gave
  something, and marks itself valid; it always answers false.

The compares are the VFP's (the helpers in src/crt/arm_arith.h), in the 3DS's float mode: a denormal stick counts as 0
for the idle count, as on the 3DS.

### Controller wrappers (ALBW-137)

src/game/sead/controller_wrapper.h. A wrapper is a controller base of its own (+0x10) that follows a controller: each
frame, after the controller's own work and its addons, the controller runs every wrapper in its second list (0x00489B3C,
slot +0x10 with the hold and pointer from before the frame).
- **sead::ControllerWrapperBase** (vtable 0x006F6E2C; 0x0049823C, destructor 0x00498290): a disposer that joins the heap
  holding it; its base has 28 pad bits, no stick directions and the touch key at bit 15; enabled (+0x144), following no
  controller (+0x140), its node at +0x148. Slot +0x14 (0x0048F3D8) makes the base idle (0x0048F3E0: nothing held,
  pressed, released or repeated, the hold counts cleared, the pointer off and invalid, sticks and triggers at 0); slot
  +0x18 (0x00498234) is the base's idle test. 0x004981A4 moves it from the controller it followed to another's list (at
  the end), copying that controller's repeat delays and pulses when asked.
- **sead::ControllerWrapper** (vtable 0x006F6980; 0x0049481C) adds a table at +0x170 giving, for each of its 28 bits, the
  controller's bit it reads. The table it copies (0x006A8A6C) holds each bit's own number, so the wrapper sees the
  controller's buttons as they are; ours fills it the same way.
- **Its calc** (0x004946A4): enabled and following a connected controller, it renumbers the controller's hold through the
  table, copies the sticks and triggers, sets its pointer from the controller's (the touch key held when its hold has bit
  15), and works its derived bits out from the controller's previous hold, renumbered the same way. Otherwise it makes
  itself idle. Then its idle count moves on or resets. A table entry of 32 or more names no bit (ARM's register shift).

Each wrapper's vtable ends at +0x20: the words after 0x006F6980 and 0x006F6E2C are the next classes' vtables
(0x006F69A4, whose destructor is 0x00494DFC; and the accelerometer addon's 0x006F6E50). The zeros inside them are slots
armcc's virtual function elimination removed.

### The game's input singleton (ALBW-137)

src/game/app/game_input.h. A 0xA80-byte singleton at 0x007124F0 (0x0019AB64), read in 342 places, that the root task's
prepare makes through 0x0014A6A4. Our name for it; the binary has none.
- Four wrappers of the game's own class (vtable 0x006E6E20, made by 0x0038F438: sead's ControllerWrapper with nothing
  added), registered with the input task's first controller, each repeating bits 16 to 23 after 20 frames every 6.
- A random generator (+0x660), seeded from the system tick (its constructor reads the tick; then the tick is read twice
  more, the second time inline with svc 0x28, and its low word reseeds it).
- The player's name (+0xA7C): a pointer to the UTF-16 text "Link" (0x006FC390, from the word at 0x007124F8) until
  0x0019AC24 sets another.
- Settings at +0x674 (0x355 bytes, 0x003E40F4) and a buffer of their size, aligned to 0x1000, made once by 0x0019ACC8 in
  the heap it is given. With the settings 0x0019ACC8 sets, the size (0x003E41D0) is 0x1000. Which library the settings
  and buffer are for is not checked: none of this code calls a library.
- Its destructor (0x0019ABC8) destroys the wrappers last first through the base's destructor (0x0049828C), whichever
  class they are.

### The pad read (ALBW-240)

nn::hid's pad reader, in src/game/sdk/pad_reader.h (the names are ours; nn::hid's are not in this binary). Each function
has one caller (a scan of code.bin for branches and words naming each).
- **The reader** (0x003D5684, 0x40 bytes at +0x14 of the CTR device) keeps the pad's device (0x003D55A8's answer,
  0x0079D098; its +0x04 is the HID layer's shared memory), the buttons held at the last read (+0x08), the clamp (+0x0C)
  and a byte saying the next read is the first (+0x30).
- **The clamp's set-up** (0x003D4CD4): a minimum and a maximum for each of three modes (40 and 145 for the circle, 36
  and 145 for the cross, 40 and 145 for the square), the mode 0 (the circle), the stick's travel 141, and the stick's
  calibration: a scale of 1.5, a radius of 141.0 and three zeros.
- **The read** (0x003D3800): nothing while the system's byte at 0x007258EB is 4 (0x003D5638 over 0x003CD750); the
  clamp's limits made sure of (0x003D4978: the circle's minimum at least 40, the cross's at least 36, every maximum at
  most 145); the HID layer's newest entry (0x003E5F2C, the platform's); nothing when it has none. Then the Circle Pad
  through the clamp (0x003D4C40), bit 13 cleared, and pressed (held now, not before) and released (before, not now)
  against the buttons of the last read; the first read takes its own buttons as the last, so nothing counts as pressed.
  When the bytes at 0x0071483A and 0x00714859 are set and not set (0x00102AA8, 0x0010939C), the whole status is
  cleared (0x003D5650). What the three bytes are is not checked; on the PC they are 0.
- **The circle** (0x003E5C7C, mode 0): inside 40 the Circle Pad is the center; past it, it is moved 40 toward the
  center along its direction, and held at 145 - 40 = 105 from it. The length is an integer square root of the length
  squared times 0x4000 (Newton's steps from a power of two), and the parts are cut to 16 bits. A Circle Pad 362 or more
  from the center (the HID layer never gives one) wraps that number, and the divides by 0 give 0.
- **The cross** (0x003E5B78, mode 1): each axis moved 36 toward 0 (0 inside it), then held inside a circle of 109.
- **The square** (0x003E5D60, mode 2): nothing inside a square of 36 a side (or a circle of 40, whichever is nearer
  along the direction); past it the Circle Pad is spread from the square's edge to the maximum over 0 to the maximum
  less 40, in floats. Its minimum is not read.
- **The stick** (0x003D49C4, through 0x003D566C from the controller's read): the clamped Circle Pad's direction times a
  length the reader works out with a learned radius. Inside the stick's travel (141 - 40 = 101 for the circle) the
  length is the Circle Pad's over the travel, times the radius over the travel times the scale 1.5 (151.5); at or past
  the travel it is the radius over 151.5. The radius stays between 101 and 151.5 (it starts at 141) and moves each frame
  by a speed times the clamp's span over 145 (0.72 for the circle): at or past the travel the speed is the largest change
  of length since the Circle Pad got there, at least 1, so the radius grows; inside it the speed is at most -1, so the
  radius shrinks back to 101. So a part push reads as its length over 151.5 (60 past the minimum: 0.40), a full push
  made quickly reads 1 at once, and one made slowly gets to 1 over up to about 70 frames (worked out by running the
  ported code, which the tests compare with the original's). The stick is never longer than 1.
- A mode above 2 leaves the Circle Pad as it is, and the stick is then made from registers' leftovers; ours takes 0 for
  them. The set-up's mode is 0; whether anything else ever sets the mode is not checked.

On the PC the HID layer's entry is PadInput's state (src/platform/input/game_input_library.h): its buttons and its
Circle Pad from -154 to 154, which the game's own clamp then holds inside 105, as on the 3DS. The touch panel's read
gives an untouched panel and the accelerometer's gives nothing.

### The menus' input

Every frame the render task's calc ends with `0x004AB57C`: the first two wrappers follow the controller or let go of it, the
open menu reads its buttons, touch and cursor (`0x00166720`), the interface's nodes step, and the third wrapper follows.
Ours: `src/game/common/ui_input.cpp`, and `GameInput::follow` and `step` in `src/game/app/game_input.cpp`.

**Who listens.** The open menus are a stack (at `0x0070B850`), and only the one on top listens. Each of its buttons is an
input object: the buttons of the controller that press it when it is selected, shortcut buttons that press it at any time,
a pane to touch, and a level, its place in the menu's grid.

**One frame of the menu on top.** The first of these to answer is what the player used:

1. A shortcut button, looked for only while the menu's wrapper follows a controller. The button it belongs to is selected too.
2. The selected button's own buttons.
3. Touch, when the menu takes it (+0x68 has 4).

If something with a level was used, the cursor goes there: the level divided by the number of columns is the row, what is
left over the column. If not, the directions move the cursor. Then the button whose level is row times columns plus column is
selected, if it is fully shown and not disabled, and every other one is not. So the cursor can stand on a place where
nothing is selected: it doesn't step over a missing or disabled button.

**How the cursor chooses the next button** (`0x001684B8`). It knows nothing of where the buttons are on the screen. It has a
number of columns and rows, a place to start, and a rule for each axis's edges:

| Rule | At the edge |
|---|---|
| 0 | goes round to the other end of the same row or column |
| 1 | stays |
| 2 | goes round, and moves one along the other axis too, whose own rule holds at its edge |

- Only one direction counts a frame: left before right, right before up, up before down. The circle pad's directions and the
  cross's are the same to it.
- Up adds a row and down takes one away, so row 0 is the lowest.
- A direction held repeats only when the cursor's flag 1 is set.
- With rule 2, going forward off the end of a row counts the other axis as past its end one place too early: on coming to
  its last row, not on leaving it. With rule 0 or 2 there it goes straight back to row 0. Backward it is right. Any other
  number for a rule leaves the place outside the grid. Both are kept as they are.

**Touch** (`0x002BFF00`). It starts only when a touch begins on the pane, its edges included; sliding onto a button does
nothing. While it lasts the button counts its frames. It ends as "let go" when the pen is lifted, or "slid off" when it leaves the
pane, each told for one frame. A button that isn't fully shown forgets its touch.

**Letting go of the controller** (`0x0019ADE8`). A wrapper stops following while a fader works; while the object at
`0x0070B728` has one at +0x44 (not the second wrapper); or while the engine singleton's +0x22 is set (the first two). What it held is then cleared. In those of
Link's states with flag 0x4000 only the stick is, so a held button is still held afterward. A menu on top with flag
0x100 starts over then: its buttons forget everything and the cursor goes to its start. The fourth wrapper always follows. A count at
the input singleton's +0x650 keeps a wrapper as it is for as many frames.

A menu without flag 0x80 has its own way of reading input (slot +0x48, `0x004B9704`), which is not ported. startup_calc_input
compares all of this with the original's: every rule on both axes from every place of seven grids and from outside them, each
direction, held and repeated; touch in, out, slid off and let go; none, one and many buttons.

### Not ported yet

The calc task's other slots (0x0048CF74, 0x0048D008, 0x0048D01C, 0x00109630), and the teardown: the controller's
destructor (0x0048A134) and the device's (0x0048BFBC). Nothing in the start-up reaches the teardown. The input
singleton's other functions (0x0019AC24, and those after 0x0019AD50, which is ported) and the other maker of wrappers (0x004A0B4C).

### Tests

startup_input_prepare (tests/objects/startup_inputprep.py and inputprep_image.h): after main, the factory, the callback
and the prepare run as the request runs them, with nn::hid's three calls hooked and compared in order (the pad reader's
constructor runs as it is). Every block made
is compared byte for byte, with the instance word, in heaps of every size around what they need (each stop compared
with the original's fault); the destructor is compared after one task and after two. The original's side runs the
static initializer 0x005EDD90 first, as the 3DS's start-up does before main. Branches no case reaches are listed with
their reasons in tests/differential/test_startup.py (INPUT_WAIVE).

startup_input_frame (the same files): the task's method over frames after the prepare, with nn::hid's five reads hooked
(the pad's at the HID layer, 0x003E5F2C) and answering the same on both sides, compared in order; every byte of every
block written since the prepare compared after each step. The cases draw each read alone and together, every button
bit, the idle count's resets (a stick just past the clamp's minimum, NaN from a clamp whose radius is NaN), the repeats at the default and other delays and pulses, the pointer's bound (inside, its edges,
outside, an empty bound, NaN in it) and flag 8. The stick's directions run through 0x0048F7D4 with the start bits the
base's constructor gives (20 and 24): the eight sectors' middles and both sides of each edge, the thresholds with and
without a direction held, a stick at 0, NaN, infinities and -0. sead's atan runs alone on tangents from 0 to 1, NaN and
denormals. Branches no case reaches are listed with their reasons (INPUT_FRAME_WAIVE).
One case makes the game's input singleton first, so the controller's wrapper loop runs.

startup_game_input (the same files): the game's input singleton made, its buffer, its wrappers each frame (renumbered
holds, sticks, the pointer and touch key, repeats, idle), disabled and enabled again, registered again with and without
the repeats copied, and destroyed; the settings' size on settings its one caller never gives. Every block compared byte
for byte, with the singleton's two words. Branches no case reaches are listed with their reasons (GAME_INPUT_WAIVE).

startup_pad_read (the same files): the pad read over frames after the prepare: the HID layer with no entry, none and
more than one; the system's three bytes; the first read, bit 13 and the edges; the circle along the axes, the
diagonals and between, at the minimum's edge, inside, past the maximum and where its square root wraps (lengths up to
32767, and -32768 on both axes); the stick's calibration pushed out slowly, held at the edge, let back, pushed out fast
and wobbling about the travel; the cross and the square over the same points; the clamp's limits raised and lowered
('iclamp' sets the clamp as a game that changed it would leave it); and the calibration's other ways (a scale of 1 or
less, negative, NaN; speeds about 1 and -1; NaN radius; travels past and below the clamp's). Every block compared byte
for byte after each step; every instruction and both ways of every condition but those listed with their reasons
(PAD_READ_WAIVE: a mode above 2, and the square roots' test of a value of 1). Breaks tried: bit 13's mask moved, the
stick's inward speed made -2, the square's cap of 1600 compared as 1700 (caught once the cases had points 27 and 28
degrees off the axis, where the cap matters by less than 100); each failed the test and the restored code passed. The
circle's two edge compares made strict are equivalent: at exactly 40 and exactly 145 from the center both ways give the
same numbers.
