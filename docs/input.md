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
