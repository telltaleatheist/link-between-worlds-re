# Controller and keyboard input

`src/platform/input/` turns SDL3 gamepads and the keyboard into the 3DS's pad state. It is self-contained and not yet
called by the game: the game's HID boundary functions (the `hid` rows of `docs/platform-replacements.md`) will call
`PadInput::update()` once per refresh step (decision #812's fixed 1/60 s step).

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
| the game's stick clamp | applied by readPad, not yet ported | the pad reader's constructor (003D5684) sets up the clamp (003D4CD4): the circle clamp's minimum 0x28 (40) and maximum 0x91 (145), a minimum of 0x24 (36) and maximum 0x91 for another mode, the mode byte 0 (+0xC), 0x8D (141) and the floats 1.5 and 141.0. The clamp runs inside the game's pad read (003D4C40), which is still a stand-in (`albw::InputLibrary::readPad`); whoever ports that read applies these values there, as the game does. |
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
answers with the PadInput above. The names are sead's (from sead's public decomp; not in this binary), matched by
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

### Not ported yet

The calc task's other slots (0x0048CF74, 0x0048D008, 0x0048D01C, 0x00109630), and the teardown: the controller's
destructor (0x0048A134) and the device's (0x0048BFBC). Nothing in the start-up reaches the teardown. The input
singleton's other functions (0x0019AC24, 0x0019AD50 onwards) and the other maker of wrappers (0x004A0B4C).

### Tests

startup_input_prepare (tests/objects/startup_inputprep.py and inputprep_image.h): after main, the factory, the callback
and the prepare run as the request runs them, with nn::hid's four calls hooked and compared in order. Every block made
is compared byte for byte, with the instance word, in heaps of every size around what they need (each stop compared
with the original's fault); the destructor is compared after one task and after two. The original's side runs the
static initializer 0x005EDD90 first, as the 3DS's start-up does before main. Branches no case reaches are listed with
their reasons in tests/differential/test_startup.py (INPUT_WAIVE).

startup_input_frame (the same files): the task's method over frames after the prepare, with nn::hid's six reads hooked
and answering the same on both sides, compared in order; every byte of every block written since the prepare compared
after each step. The cases draw each read alone and together, every button bit, the idle count's resets (a denormal
stick, NaN, -0), the repeats at the default and other delays and pulses, the pointer's bound (inside, its edges,
outside, an empty bound, NaN in it) and flag 8. The stick's directions run through 0x0048F7D4 with the start bits the
base's constructor gives (20 and 24): the eight sectors' middles and both sides of each edge, the thresholds with and
without a direction held, a stick at 0, NaN, infinities and -0. sead's atan runs alone on tangents from 0 to 1, NaN and
denormals. Branches no case reaches are listed with their reasons (INPUT_FRAME_WAIVE).
One case makes the game's input singleton first, so the controller's wrapper loop runs.

startup_game_input (the same files): the game's input singleton made, its buffer, its wrappers each frame (renumbered
holds, sticks, the pointer and touch key, repeats, idle), disabled and enabled again, registered again with and without
the repeats copied, and destroyed; the settings' size on settings its one caller never gives. Every block compared byte
for byte, with the singleton's two words. Branches no case reaches are listed with their reasons (GAME_INPUT_WAIVE).
