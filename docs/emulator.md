# The emulator reference (tests only)

A 3DS emulator runs the player's own dump so a test can compare our start-up with the game's own, whole, not one
function at a time. It is never part of the game (the playbook's section 1). Nothing it saves goes into git: dumps of
memory are the game's bytes.

## What it is

- **Azahar 2127.1** (GPL-2.0-or-later, github.com/azahar-emu/azahar), built from its unified source with the Qt
  frontend, `ENABLE_BUILTIN_KEYBLOB=OFF` (no console keys: the dump is decrypted), and the local changes in
  `tools/emu_azahar.patch`:
  - offscreen runs (`QT_QPA_PLATFORM=offscreen`) make no Metal layer and paint nothing;
  - a **reset** request (type 82) on its scripting server: the emulated 3DS powers off and on, in the same running
    program, so no window ever opens again;
  - with `ALBW_EMU_GDB_WAIT` set, **every boot waits for the debugger**, so breakpoints go in before the game's first
    instruction;
  - **screenshots with the software renderer**: the scripting server's TakeScreenshot (type 5) answers with a PNG of
    the top screen, or the bottom one with flag 1, as the renderer last drew it; ReadScreenshot (type 6) reads it back;
  - with `ALBW_EMU_KEYBOARD_TEXT` set, **the system keyboard answers at once** with that text and OK (offscreen its
    dialog can't be seen or answered, and the game waits on it forever);
  - `ALBW_EMU_SW_THREADS=N`: the software renderer's worker count; with 1 the scanlines are drawn in place, without
    handing each one to another thread (with the default 20 workers that hand-over took most of the time);
  - `ALBW_EMU_DRAW_EVERY=N` (3 or more): only two frames in N are drawn, and the screens are taken from the second, so
    a screenshot still shows a whole frame. Triangles are dropped in the other frames; the game's own work (its CPU,
    its GPU commands, its timing) is unchanged.
- Its settings (in its own home folder, `<home>/Library/Application Support/Azahar/config/qt-config.ini`): software
  renderer (`graphics_api=0`, the GPU stays free), the null audio sink and volume 0, the GDB stub on 24689, the
  scripting server on (UDP 45987), deterministic asynchronous operations, and a fixed clock.

## Running it

`tools/emu_probe.py`, with on the command:

- `ALBW_EMU`: the built `azahar` executable;
- `ALBW_EMU_HOME`: a scratch folder that is the emulator's home (its settings, saves and logs), never a real one;
- `ALBW_DUMP`: the player's decrypted `.3ds`, read only;
- `QT_PLUGIN_PATH`: the Qt plugins of the Qt it was built with (for the offscreen platform).

```
emu_probe.py serve                       # start it, offscreen, and leave it running
emu_probe.py run --attach --break 0x004ECA48 --dump 0x14000000:0x10000 --out <scratch>
emu_probe.py stop
```

`run --attach` resets the running emulator (except right after `serve`, when it already waits at its first boot),
sets the breakpoints, runs to each stop, and saves the registers (`report.json`) and the memory ranges asked for.
Without `--attach` it starts and stops an emulator of its own. `--window` shows the emulator's window instead (not
during streams).

The probe sets `ALBW_EMU_KEYBOARD_TEXT=Link` and `ALBW_EMU_SW_THREADS=1` unless they are set already;
`ALBW_EMU_DRAW_EVERY` is left to the command (60 for driving the game, unset for frame comparisons).

## Input and screenshots

```
emu_probe.py shot --name now --out <scratch>     # <scratch>/now_top.png and now_bottom.png, of the running game
emu_probe.py run --attach --script drive.txt --out <scratch>
```

A drive script has one step a line (`#` starts a comment):

```
wait 50          # let the game run 50 s
tap A 0.4        # hold A (or DOWN, START, A+B ...) for 0.4 s, then release; 0.15 s without a time
pad 1 0 1.5      # hold the circle pad right (x, y from -1 to 1, y up) for 1.5 s; Link walks with it, not the D-pad
shot title       # both screens, as <out>/<step>_title_top.png and _bottom.png
```

Buttons go in through the scripting server's SetInput (type 11), held until the next request, so the emulator's
window never needs a key. With no `--break` the debugger lets go and the script plays to its end; with breaks it
plays from the first continue while the stops are taken, and `--hits`/`--wait` count after it ends. `--tap` and
`--every` tap blindly instead.

Times are the computer's, not the game's: a tap shorter than a frame is lost. Check how fast the game runs with
GetPerfStats (type 7: the game's frames a second and the speed against a real 3DS). With the software renderer
drawing every frame the game ran at 1 to 3 frames a second (0.3 to 0.7 s a frame in the renderer); with
`ALBW_EMU_SW_THREADS=1` and `ALBW_EMU_DRAW_EVERY=60` it runs fast enough to drive (see Checked).

### From boot to Link in his house

`tools/emu_drive/to-gameplay.txt` plays this (about 5 minutes). The emulator's own save (in its scratch home) holds file 1, "Link", at the start of the game. With
`ALBW_EMU_DRAW_EVERY=60`: the title by about 50 s; A opens the file screen; Start or A on file 1 opens "Start with
this file?" (Start was ignored once, so the script presses both); A on Begin (once it's lit) starts the opening (the Triforce, then the dream), which
needs nothing pressed; Gulley's lines are each answered with A; Link is controllable in his house by about 4 minutes.
What doesn't work:

- **A too early** on the title is ignored: the title takes input only once its logo is in.
- **The keyboard**: A on a file's name opens the system keyboard. Offscreen it froze the game until the keyboard
  change above.
- **The HOME menu**: blind A and Start taps once made the system try to start the HOME menu (about 90 s in), which
  isn't installed, and the emulator hung. Drive with screenshots, not blind taps.
- **The GPU renderer**: Vulkan has no surface offscreen and hangs. Software rendering only (`graphics_api=0`).
- **Started from a background task** (an agent's background shell, through emu_probe's `start_emulator`), the emulator
  hung before its debugger listened, with empty logs, three times of three (ALBW-219). Start it from a foreground
  command, detached with `&`; it listens within seconds, and a probe can then attach (`--attach`) from the background.

## Running beside other work

The emulator always runs offscreen (`QT_QPA_PLATFORM=offscreen`: no window, nothing can take focus), with the null
audio sink at volume 0 (no sound), and on the software renderer (the GPU stays free), so it may run while the
computer is in use for anything else, streams included. `--window` is the exception, and is never used during a
stream.

## Checked

- 2026-12-18: three runs to 0x004ECA48 on one emulator with resets between: every stop on thread 5 (the Prepare
  Thread) with lr 0x0049E438, inside the task manager's body 0x0049E3C8, as ALBW-127 and ALBW-144 found; the registers
  equal across the three runs; no crash.
- The 64 KB at 0x14000000 match across runs except 16 bytes at 0x140002B4: sead::Random's state, seeded from the
  system tick (note #851), still differs with deterministic operations and a fixed clock. A test masks it or writes
  the seed through the stub before the seeding call. Why the tick differs: not checked.
- 2026-12-18 (ALBW-160): `tools/emu_drive/to-gameplay.txt` played twice, each from a newly started emulator, with
  `ALBW_EMU_SW_THREADS=1` and `ALBW_EMU_DRAW_EVERY=60`: both reached Link by his bed with the hearts and the map up,
  and both walked him down to the door and then right to the wall, the screenshots matching step for step (his last
  position a few pixels apart: the taps land on whichever frame the computer's clock gives them). With every frame
  drawn the game ran at 1 frame a second in the dream (GetPerfStats); with one frame in 15 drawn, 16 a second.

## Limits

- An emulator is not a 3DS. Its kernel and system services are high-level replacements, so system facts (the
  kernel's checks, result codes, timing) still need hardware: Luma3DS's debugger on the owner's 3DS is the final word.
- Offscreen the picture comes only from the screenshot request. It is taken on the emulation thread, so a game
  stopped at a breakpoint should answer none (read from rpc_server.cpp; not tried).
- Frames for the renderer's comparisons need every frame drawn (`ALBW_EMU_DRAW_EVERY` unset), at 1 to 3 frames a
  second.
- In a window, Azahar's own reset can paint while the GPU is remade (a crash seen offscreen before the change above).
