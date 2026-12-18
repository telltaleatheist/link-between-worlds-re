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

| value | what we use | evidence |
|---|---|---|
| button word bits: A 0, B 1, Select 2, Start 3, D-pad right 4, left 5, up 6, down 7, R 8, L 9, X 10, Y 11, ZL 14, ZR 15, Circle Pad right 28, left 29, up 30, down 31 | `hid_pad.h` | albw-native `native/platform/platform.h` (the `KEY_*` bits, lines 15 to 19), GPL-2.0-or-later. **Not cross-checked against 3dbrew**: its HID page could not be fetched (HTTP 403). |
| three words per pad entry (held +0, pressed +4, released +8) and two signed 16-bit Circle Pad values (x +0xC, y +0xE) | `PadState` | the game's own pad reader, USA 003D3800 (from the player's `code.bin`): it reads the entry from the HID layer (003E5F2C), then `held &= ~0x2000` (003D38A0), `pressed = held & ~previous` (003D38A8 to 003D38B4) and `released = previous & ~held` (003D38B8 to 003D38C0); the Circle Pad values are the signed halfwords at +0xE and +0xC (003D3864, 003D3874). |
| bit 13 is cleared | `kClearedBit`, never set | the same instruction, 003D38A0 |
| Circle Pad range: -156 to 156 on each axis, y up | `kCpadMax` | albw-native `native/platform/input.c`, `CPAD_MAX 156` (line 19) and the y flip in `in_read_stick`. The game's own calibration code (003D4978 clamps some parameters to 0x28, 0x24 and 0x91) was seen but not read in depth, so the range is **not confirmed from the game**. |
| digital direction bits set when an axis passes 40 | `kCpadDigitalThreshold` | albw-native `input.c`, line 961 to 962 |
| dead zone 15 percent, outer limit 95 percent, the circular remap | `deadzone`, `outer`, `stick_to_cpad` | albw-native `input.c` defaults and `in_read_stick`, adapted. **These are our comfort choices, not values the game uses**: the game reads the raw numbers, and a real Circle Pad has its own noise. They are config keys for that reason. |
| face buttons by position (east is A) | defaults | the project goal: the right face button is the 3DS A, on a Switch Pro controller too. SDL3 names the positions `east south west north` independent of the letters printed. Not tried on a real Switch Pro in this story (the tests use SDL's virtual joystick). |
| keyboard defaults X Z S A, Q W E R, IJKL, arrows | defaults | albw-native `input.c` header comment, adapted |
| a key diagonal scaled to one direction's length | `update()` | ours: two keys would otherwise give a length of 220 against 156 |

Not checked: whether the game reads ZL and ZR at all. Bits 14 and 15 are the New 3DS's extra shoulder buttons, and this game came out for the original 3DS. The default bindings stay as they are.

Both sticks are in `PadState` for the menu (`lstick_*`, `rstick_*`, -32767 to 32767), with `rstick_*` keyboard actions (default the keypad's 8, 2, 4, 6),
`stick_threshold`, `repeat_delay` and `repeat_interval` under `[gamepad]`, and `StickRepeat` (`stick_repeat.h`); docs/menu.md says how the menu uses them. They
are ours, not the game's.

Not in this story: touch (the touch screen becomes our menus, ALBW-14), the extra buttons (unbound), motion, rumble, hold-to-toggle.

## Tests

`tests/input/input_tests.cpp`, run headless (`SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy`; no window, no sound, SDL's
virtual joystick for the pad) through the ledger as `input_bit_layout`, `input_keyboard_buttons_and_edges`,
`input_keyboard_circle_pad`, `input_stick_scaling_and_dead_zone`, `input_gamepad_buttons_by_position`,
`input_gamepad_circle_pad`, `input_hot_plug_and_several_pads`, `input_config`, `input_both_sticks` and `input_stick_repeat`. `tests/differential/test_input.py`
builds the program and registers them. Breaks tried (each failed the tests named, the restored code passed):
the ZL bit moved; pressed edge not derived; key diagonal not scaled; dead zone off; east mapped to south; stick y not
flipped; newest pad plays first; unplugged pad not forgotten; unknown keys not reported; default A changed; a bad number
accepted; trigger threshold ignored; an existing config file overwritten.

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

### Not ported yet

The per-frame half: the task's calc (0x0048D210), the device's reads (0x0048BDDC), the controller's calc (0x00489B3C,
0x0048D4B4, 0x0048F7D4), the stick's directions (0x0048F4E4, with the atan table at 0x006C53D8 through 0x004905E0),
the pointer (0x0048F6C4), the idle count (0x0048F338), the addon's calc (0x004982DC), and the calc task's slots
(0x0048CF74, 0x0048D008, 0x0048D01C, 0x00109630). Also the teardown: the controller's destructor (0x0048A134) and the
device's (0x0048BFBC). Nothing in the start-up reaches the teardown.

### Tests

startup_input_prepare (tests/objects/startup_inputprep.py and inputprep_image.h): after main, the factory, the callback
and the prepare run as the request runs them, with nn::hid's four calls hooked and compared in order. Every block made
is compared byte for byte, with the instance word, in heaps of every size around what they need (each stop compared
with the original's fault); the destructor is compared after one task and after two. The original's side runs the
static initializer 0x005EDD90 first, as the 3DS's start-up does before main. Branches no case reaches are listed with
their reasons in tests/differential/test_startup.py (INPUT_WAIVE).
