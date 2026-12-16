# Fixes: every place this port departs from the original game

Each change is marked `FIX (A)` (cannot run on a modern system), `FIX (B)` (breaks on modern systems without helpers) or `FIX (bug)` (a clear bug) at the code. The bug fixes sit behind one player option, off by default.

| Marker | Where (file, function) | Original address | What and why |
|---|---|---|---|
| FIX (A) | `src/platform/clock/game_clock.cpp`, `GameClock::begin_frame`, `next_step` | the engine's frame functions 004960AC, 00496238, 004966D4, 0049A944, 0049ABAC, 0049AD58 (tick and vblank waits) | Decision #812: logic steps are exactly 1/60 s of game time owed from the host's clock (stall capped at 0.25 s), the refresh signal once per step, the 3DS tick derived from game time. The console ran at its screen's 59.83 Hz; see `docs/clock.md`. Module only; not yet wired to the game. |
| FIX (A) | `src/platform/audio/mixer/adpcm.cpp`, `adpcm_sample` | 003DD64C (the game's own ADPCM block decoder) | The original indexes the 8 coefficient pairs with the whole high nibble of the frame header (0..15), so a header with 8..15 reads past the 16 coefficients into whatever follows. The mixer masks the predictor to 0..7, as the DSP's decoder does (Azahar's masks it the same way). Real data never has predictors above 7. |
