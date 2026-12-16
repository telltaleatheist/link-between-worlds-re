# Fixes: every place this port departs from the original game

Each change is marked `FIX (A)` (cannot run on a modern system), `FIX (B)` (breaks on modern systems without helpers) or `FIX (bug)` (a clear bug) at the code. The bug fixes sit behind one player option, off by default.

| Marker | Where (file, function) | Original address | What and why |
|---|---|---|---|
| FIX (A) | `src/platform/clock/game_clock.cpp`, `GameClock::begin_frame`, `next_step` | the engine's frame functions 004960AC, 00496238, 004966D4, 0049A944, 0049ABAC, 0049AD58 (tick and vblank waits) | Decision #812: logic steps are exactly 1/60 s of game time owed from the host's clock (stall capped at 0.25 s), the refresh signal once per step, the 3DS tick derived from game time. The console ran at its screen's 59.83 Hz; see `docs/clock.md`. Module only; not yet wired to the game. |
