# The game's clock

`src/platform/clock/` decides when the game runs a logic step (decision #812). The game reads its system tick from it
(`albw_ctr::installHost`), and its refresh hook counts both screens' vblanks (`src/app/main.cpp`). The game's own loop runs the
steps, one a frame, where it waits for the screens ("The frame's wait", below).

## What it does

    albw_clock::GameClock clock(albw_clock::clock_config_from_doc(settings_doc, &problems));   // settings.toml
    clock.set_refresh_hook([](uint64_t step) { /* send the 3DS refresh (vblank) signal */ });
    // each drawn frame:
    int owed = clock.begin_frame(host_monotonic_ns);
    while (clock.next_step()) { /* one logic step */ }
    if (!owed) { /* sleep 1 ms, do not spin */ }

- **Steps are exactly 1/60 s of game time.** Owed time is counted in units of 1/60 ns, so a step costs exactly
  1,000,000,000 units: the remainder carries over and nothing drifts. Over ten minutes every display tested (30, 60, 120,
  144, 240 Hz) runs exactly 36,000 steps, and at every drawn frame the steps run equal the whole steps in the elapsed
  time. The idea of an exact grid is albw-native's `native/platform/pacing.h` (GPL-2.0-or-later; its `pace_grid_ns`
  computes grid points by quotient and remainder). The arithmetic here is written for this project, since pacing.h's
  clock also does vsync locking and a late-start heuristic the game loop does not need; its notice and credit are in
  `THIRD-PARTY.md`.
- **A stall is capped.** One frame adds at most `stall_cap_ms` (default 250, so 15 steps) to what is owed; the rest of
  a longer stall is dropped, not made up. Exactly the cap is not a stall.
- **The refresh hook fires once per step**, inside `next_step()`, never in `begin_frame()` and never per drawn frame. A
  drawn frame with no step owed fires nothing. Step indices count from 1.
- **The 3DS tick is game time.** `tick()` is the tick origin plus `floor(steps * 268,111,856 / 60)`: 60 steps are
  exactly one second of ticks, and a step advances 4,468,530 or 4,468,531. Wall time never enters, so a stall, a
  pause or a 144 Hz display do not change what the game reads from `svcGetSystemTick` (the wrappers of
  `docs/platform-replacements.md`). Inside a step the tick includes that step.
- Time going backwards adds nothing.

## The frame's wait

The game's loop is the original's: it never returns, and once a frame it waits for the screens' refresh (0x00322880, over 0x0060188C;
`docs/native-objects.md`, "The end of a frame"). Our GPU driver (`src/platform/ctr/gpu_driver.h`) answers that wait with
`StepWait::wait_for_step` (`step_wait.h`):

1. the game's other threads run for the step's length of the game's own time (the kernel's virtual time; 60 steps are exactly a second);
2. while the clock owes no step, the host thread rests 1 ms at a time;
3. one step is taken: the hook pumps the input, counts both vblanks and updates the sound.

So the game takes one step a frame, whatever the display does. After a stall the steps owed (at most the cap) are taken without a rest
between them. Drawing apart from the steps, and skipping it while steps are owed, belong to the renderer, which does not exist yet:
until it does, every step draws. The host's clock, rest and threads are functions given to `StepWait`, so `clock_step_wait` runs with a made-up host.

## Evidence

| figure | value | source |
|---|---|---|
| system tick rate | 268,111,856 per second | albw-native `native/sdk/os.md` (GetSystemTick "scaled to 268,111,856 Hz", also the DSP frame arithmetic in `snd.md`); the Azahar emulator's `core_timing.h` has `BASE_CLOCK_RATE_ARM11 = 268111856` with the comment that the measured clock is 268,111,855.956 Hz |
| the game reads the tick | GetSystemTick wrapper 00115F28 and 13 game functions with it inline | `docs/platform-replacements.md` |
| hardware refresh rate | **about 59.83 Hz** (268,111,856 / 4,481,136 = 59.83122...) | Azahar `src/core/core_timing.h`: `SCREEN_REFRESH_RATE = BASE_CLOCK_RATE_ARM11 / 4481136`, read through a web fetch of the file. A Citra mirror's `gpu.h` snippet says 4,481,136 ARM11 cycles (2,240,568 timer cycles) per frame, measured on hardware; I could not open that file. It is an emulator's measured constant, not a Nintendo document. 3dbrew's GPU pages could not be read (HTTP 403). |
| 1/60 s | the step | decision #812 |

## 1/60 or the hardware's 59.83 Hz? (the lead's call; 1/60 is implemented)

|  | 1/60 s (implemented) | 59.8312 Hz (4,481,136 ARM11 cycles per step) |
|---|---|---|
| speed against the console | 0.28 % faster: the game runs 60 steps a second instead of 59.83, so a 1-hour play takes about 10 s less, and music and sound, if tied to the step, run 0.28 % fast against the DSP's own clock | exact: the original's pace |
| tick per step | 4,468,530.9333 (alternating 4,468,530 and 4,468,531) | exactly 4,481,136 ticks (the tick and the screen share the ARM11 clock) |
| a 60 Hz display | one step per refresh, locked | a step per refresh would slip: the host's refresh at 60 Hz is 0.28 % faster than the steps, so one drawn frame in about 360 (every 6 s) owes no step (a repeated frame, visible as a small stutter), unless the display runs at 59.83 Hz |
| a 120 or 144 Hz display | even and exact for 120, uneven for 144 either way | the same |
| tick arithmetic | `floor(steps * 268,111,856 / 60)`, never exact per step | an integer constant per step: simpler, and the tick and refresh signal agree exactly |
| timers inside the game | the original's 30 and 60 fps frame counts keep their ratios | same |
| what changes in the code | nothing (`kStepsPerSecond = 60`) | the step period becomes 4,481,136 / 268,111,856 s; the credit unit and `ticks_for_steps` change; the config could carry it |

**Why 1/60 is the default I would keep:** every step lands on a 60 Hz display's refresh without a periodic slip, and
the gap to the original is 0.28 percent in speed (60 / 59.8312 - 1), too small to hear in
music only if the DSP stays on its own clock (the mixer's 160-sample frames at 32,728.498 Hz, `docs/platform-replacements.md`
section 4). If the sound thread is paced from game steps instead of the audio device, the 0.28 percent shows as a small
pitch-free tempo drift against the audio clock: another reason the audio clock should pace the mixer, not the step.
