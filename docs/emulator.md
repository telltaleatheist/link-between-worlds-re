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
    instruction.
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

## Checked

- 2026-12-18: three runs to 0x004ECA48 on one emulator with resets between: every stop on thread 5 (the Prepare
  Thread) with lr 0x0049E438, inside the task manager's body 0x0049E3C8, as ALBW-127 and ALBW-144 found; the registers
  equal across the three runs; no crash.
- The 64 KB at 0x14000000 match across runs except 16 bytes at 0x140002B4: sead::Random's state, seeded from the
  system tick (note #851), still differs with deterministic operations and a fixed clock. A test masks it or writes
  the seed through the stub before the seeding call. Why the tick differs: not checked.

## Limits

- An emulator is not a 3DS. Its kernel and system services are high-level replacements, so system facts (the
  kernel's checks, result codes, timing) still need hardware: Luma3DS's debugger on Owen's 3DS is the final word.
- Offscreen there is no picture. Frames for the renderer's comparisons need the window, or the scripting server's
  screenshot request (not tried).
- In a window, Azahar's own reset can paint while the GPU is remade (a crash seen offscreen before the change above).
