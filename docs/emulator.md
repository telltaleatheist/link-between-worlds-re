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

### When it ends

No emulator outlives its use. Azahar ignores SIGTERM, so every ending is SIGTERM, 5 seconds, then SIGKILL, and it waits
until the process is gone.

- `emu_probe.py stop` ends the one `serve` started. `serve` writes `<home>/emulator.pid`: the PID with the process's
  start time and command line. `stop` signals the PID only while all three still match, so a PID that another program
  has since been given is refused, and so is a file without them. One home holds one running emulator.
  `serve` records the process once its command line is the emulator's own: not the shell's that starts it, nor the bare
  name in parentheses ps shows while a process changes programs. One that is not there after 10 seconds is ended.
- A run without `--attach` ends its own emulator however the run ends: at its end, on an error, on Ctrl-C or SIGTERM.
  If the run itself is killed outright, the emulator's watcher ends it about 10 seconds later.
- **A served emulator ends by itself after 30 minutes unused**: `idle_minutes` in `tools/emu_probe.toml`, or
  `serve --idle-minutes N` for one emulator. `serve` leaves a small watcher process beside it (`emu_probe.py watch`; its
  last words are in `<home>/watch.log`), which quits when the emulator ends.

The emulator is in use, and the idle time starts again, while any of these holds:

- **A debugger is connected**: the system lists an established TCP connection to the emulator's debugger port. A
  session sitting at a breakpoint sends nothing for hours, but its connection stays, so it is never ended.
- **A scripting request or a debugger came since the last look.** The system counts the bytes each socket has received
  (`rxbytes` in `netstat -anv`), and a request to the scripting port always raises the count, whoever sent it. A debugger that
  came and went between two looks (at most 10 seconds apart) is still seen: its closed connection stays listed for 30.
- **A run of `emu_probe.py run` is using it**: it holds a lock on `<home>/emulator.lock` for as long as it lives (a drive
  script may `wait` longer than the idle time with nothing sent). The watcher ends an emulator only while it holds that
  lock alone, so no run attaches in between.

These come from the system and not from what our tools say they did, so another debugger or script counts too. CPU use
says nothing: a forgotten game runs at full speed. What can't be seen is left alone: with `--window` someone may be
playing, so that emulator has no idle time, and where `netstat` doesn't show the counts (anything but macOS), `serve` says that the
emulator will not end by itself.

### Two at once

The scripting port is fixed in the emulator (UDP 45987), and only one process can hold it. A second emulator starts and
runs all the same, but without scripting, so what is sent to the port reaches the first. `emu_probe.py` therefore looks in
the system's socket list (`netstat -anv`) for the process that holds the port, and goes on only when it is the emulator
of its own home (`<home>/emulator.pid`) or nobody:

- `run --attach`: before anything else, before each further reset (a reset frees the port for a moment), and once the
  debugger is connected, before its first packet;
- `run` without `--attach`: before it starts its emulator, and once the debugger is connected;
- `shot`: before it asks. It needs `ALBW_EMU_HOME` (or `--home`) to know which emulator is meant.

When another process holds the port, it stops, names that PID and sends nothing. So two emulators can run side by side,
but only the one with the port can be used by `run` and `shot`. Give each its own `--port` for the debugger. Where the
list can't be read (anything but macOS), it says so once and goes on unchecked. It looks when a run starts, not at each
button press: if the emulator ends in the middle of a run and another takes the port, the rest of the presses go there.

The probe sets `ALBW_EMU_KEYBOARD_TEXT=Link` and `ALBW_EMU_SW_THREADS=1` unless they are set already;
`ALBW_EMU_DRAW_EVERY` is left to the command (60 for driving the game, unset for frame comparisons).

## Input and screenshots

```
emu_probe.py shot --name now --out <scratch>     # <scratch>/now_top.png and now_bottom.png, of this home's emulator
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
- **As the child of a running program**: Azahar takes a living parent for a terminal (`getppid() != 1`, its
  `apple_utils.cpp`), opens a warning dialog before the game starts and waits on it; offscreen nobody can answer, and
  the debugger's port never opens. `emu_probe.py` therefore starts it through a shell that ends at once. Before that
  every run with an emulator of its own hung here, and probably so did the starts from a background task in ALBW-219.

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
- 2026-12-22 (ALBW-188), with `ps` before and after: `stop`, a run's own end, SIGTERM and SIGKILL to a run, and the
  idle time (12 s for the check) each ended the emulator. In use for longer than that idle time it stayed: 30 s at a
  breakpoint, 24 s of a request every 4 s, and a 30 s `wait` of an attached run. `stop` refused a PID file naming another
  program. `tools/test_emu_probe.py` has the parts that need no emulator.
- 2026-12-22 (ALBW-304), two emulators served side by side, each with its own home and debugger port: the first held UDP
  45987 and the second logged "Error starting UDP server". `shot` and `run --attach` on the second and a `run` of a third
  home each stopped and named the first's PID; the first had received 0 bytes by then, and the third started no emulator.
  Two runs on the first, the second of them after a reset, reached 0x004ECA48, and it still held the port. `stop` ended
  both.

## Limits

- An emulator is not a 3DS. Its kernel and system services are high-level replacements, so system facts (the
  kernel's checks, result codes, timing) still need hardware: Luma3DS's debugger on the owner's 3DS is the final word.
- Offscreen the picture comes only from the screenshot request. It is taken on the emulation thread, so a game
  stopped at a breakpoint should answer none (read from rpc_server.cpp; not tried).
- Frames for the renderer's comparisons need every frame drawn (`ALBW_EMU_DRAW_EVERY` unset), at 1 to 3 frames a
  second.
- In a window, Azahar's own reset can paint while the GPU is remade (a crash seen offscreen before the change above).
