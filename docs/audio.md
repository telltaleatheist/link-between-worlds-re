# Sound out of the speakers

`src/platform/audio/` is the output end of sound. The mixer that makes the frames (voices, ADPCM, interpolation) is the next
story; this module takes its finished frames, plays them, and tells the game's sound library how many frames it owes after
each logic step. Not called by the game yet.

    albw_audio::AudioOutput out(albw_audio::audio_config_from_doc(settings_doc, &problems));   // [audio] in settings.toml
    out.open();                                   // after SDL_Init(SDL_INIT_AUDIO); false means no device, the rest still works
    // once per logic step, from the clock's refresh hook:
    for (int i = out.frames_owed_this_step(); i > 0; i--) { /* mix one frame */ out.submit_frame(lr); }

## The numbers

| figure | value | source |
|---|---|---|
| DSP frame | 160 stereo samples | `docs/platform-replacements.md` section 4 (the SDK's sound thread waits once per frame); albw-native `native/sdk/snd.md` "Timing model" |
| DSP sample rate | 268,111,856 / 8192 = 32,728.498046875 Hz | the same two; the tick rate is `docs/clock.md` |
| frame length, rate | 4.8887 ms, 204.55 frames a second | derived: 160 / 32,728.498 and 32,728.498 / 160 |
| per logic step (1/60 s) | 3.409 frames: 3 or 4 | 268,111,856 / (8192 x 160 x 60) |
| rate given to SDL | 32,728 Hz, 16-bit stereo | SDL takes an integer; it is 0.0015 % below the DSP's, and SDL converts to the device's rate |

## The cadence is game time

`frames_owed_this_step()` is called once per logic step and returns `floor(N x 268,111,856 / 78,643,200)` minus the same
for N-1 (`dsp_frames_total`, in quotient and remainder, so it cannot drift or overflow). After 4,915,200 steps (22.75 hours)
the count is exactly 16,756,991 frames; the arithmetic is the clock's (`docs/clock.md`): a step is exactly 1/60 s of game
time, so a stall (capped at 15 steps), a 144 Hz screen or the device's own clock change nothing about when the sound
library sees its "frame done" signals. This differs from albw-native, whose sound thread waits on its device's clock; that
makes the game's sound logic follow the device, which decision #812's game time forbids.

## The buffer policy, and why

The game thread produces frames at game-time cadence; the device consumes at its own clock. The queue between them absorbs the
difference.

- **Target (default 50 ms, `target_ms`).** Playing starts only once this much sound is queued, and starts again only after
  the queue has run dry and refilled to it. Starting on the first frame would put the device one frame from running dry, so
  the first jitter becomes a stutter; re-priming after a dry spell avoids a string of stutters while the queue refills one
  frame at a time. While waiting the output is silence, counted as `priming_samples`, not as an underrun.
- **Underrun: silence.** When playing runs dry, the rest of the device's request is silence, one `underrun` is counted
  and `silent_samples` grows. Silence, not a repeat of the last frame: a repeated 4.9 ms loop buzzes, silence is a click at
  worst.
- **Overflow: drop the oldest whole frames (default ceiling 250 ms, `max_ms`).** Past the ceiling the oldest frame (what is
  left of it, if the device was partway through) is dropped and counted in `dropped_frames`. Oldest, not newest, so the
  latency is bounded and what plays is recent; whole frames, so the cut falls on a frame the mixer produced.
- **Never block the game thread.** `submit_frame` takes a lock the device thread holds only for the copy of one callback's
  worth of samples, drops when full, and with no device only counts. A stuck or missing device cannot stall the game.
  albw-native blocks its sound thread instead, to run it at the device's rate.
- **Volume and mute** are applied to the samples as they leave the queue (volume as percent of amplitude, linear, rounded,
  saturating; mute zeroes them), so a change is heard within one device request and the queued frames are untouched.

**Why not resample to the device clock** (continuously speed up or slow down the stream so the queue never drifts): it
changes the sound's pitch by the difference, and it ties the sound to the device's clock, which is the coupling the game-time
cadence avoids. Dropping and silence cost a rare, small glitch and keep the sound logic exact.

## Is drift correction needed? (for the lead; not added)

The game-time cadence and the device clock are two clocks, so the queue level wanders by their difference. A typical sound
chip is within about 50 to 500 ppm of nominal (**not measured here**; the dummy driver has no real clock). At 200 ppm the
level moves 0.2 ms every second, 12 ms a minute: from a 50 ms target a fast device runs dry in about 4 minutes (a gap, then
re-priming), and a slow device reaches a 250 ms ceiling in about 17 minutes (a dropped frame). That is a glitch every few
minutes in a long session, which I think is worth fixing but not worth fixing blind. My suggestion is a follow-up story:
first ship the counters (`underruns`, `dropped_frames`, the queue level are already exposed) and read them from real play on
several real machines; if they show steady drift, nudge SDL's stream frequency ratio (`SDL_SetAudioStreamFrequencyRatio`) by a
fraction of a percent, in proportion to the queue's distance from the target. 0.1 % is about 1.7 cents of pitch, far below
what is heard.

## The mixer: the DSP's job in our code (`src/platform/audio/mixer/`)

The 3DS's DSP is firmware, not code in `code.bin`, so its job is reimplemented, not ported. The game's sound library (nw::snd)
talks to it through nn::snd; the mixer is what answers. `Mixer::mix_frame(int16_t out[320])` returns one 160-pair stereo frame,
ready for `AudioOutput::submit_frame`. Not called by the game yet. Tests: `tests/audio/mixer_tests.cpp`, every expected value
worked out by hand from the rules below.

### Sources, and what each was used for

| Short name | What | Used as |
|---|---|---|
| **game** | the game's own code in `code.bin`, read in the disassembly | evidence for the ADPCM rule (USA 003DD64C) and for what nn::snd stores for rate and pitch (003E1224, 003DE4E4) |
| **albw-native** | `native/audio/mixer.c`, `native/sdk/snd.md`, `native/sdk/snd.c` (GPL-2.0-or-later) | the structure and the voice rules, taken and adapted, credited in `THIRD-PARTY.md` |
| **Azahar** | the DSP high-level emulation, `src/audio_core/hle/` (GPL-3.0-or-later), read on 2026-12-16 | cross-check only; nothing copied |
| 3dbrew | the DSP pages | **not reachable**: the page answered HTTP 403 to an automated fetch (2026-12-16), so no rule here cites it |

### Rules, each with its source

| Rule | Value | Source |
|---|---|---|
| Frame | 160 stereo samples at 268,111,856 / 8192 = 32,728.498046875 Hz | albw-native audio.h; Azahar `samples_per_frame = 160`, `native_sample_rate = 32728` |
| Voices | 24 | albw-native; Azahar `num_sources = 24` |
| Formats | PCM8 = 0, PCM16 = 1, ADPCM = 2; mono or stereo; length counted in samples (a stereo pair is one) | albw-native snd.c 003E147C; Azahar |
| PCM8 | signed byte, shifted left 8 | Azahar codec (`<< 8`); albw-native (`* 256`) |
| ADPCM frame | 8 bytes: header, then 14 four-bit codes, high nibble first, signed | game 003DD64C; Azahar |
| ADPCM header | low nibble = scale, high nibble = predictor (coefficient pair) | game 003DD64C (`and #0xF`, `lsr #4`) |
| ADPCM sample | `((code << (11 + scale)) + 0x400 + c[2p]*y1 + c[2p+1]*y2) >> 11`, clamped to 16 bits, the sum wrapping in 32 bits | game 003DD6E8..003DD72C (`rsb 17-scale`, `asr`, `add #0x400`, `smulbb/smlabb`, `asr #11`, clamp); Azahar (the same rounding) |
| ADPCM coefficients | 16 signed 16-bit numbers, 8 pairs | game (the pair pointer is `coefs + 4 * predictor`); albw-native; Azahar |
| ADPCM state | y1, y2 carried across frames and buffers; a wave buffer's context (u16 header, s16 y1, s16 y2, the order 003DD64C writes it) restores them at the start and at every loop | game 003DD748..003DD75C; albw-native; Azahar (loads on `adpcm_dirty`) |
| ADPCM stereo | not supported (silent) | Azahar asserts mono |
| Loop | the whole buffer repeats; no loop start field | Azahar (`RestartLoop` sets the sample to 0); albw-native |
| Queue | buffers play in order; Wait, Play, Done reported per buffer | albw-native snd.c 003E14A0; Azahar |
| Rate | one input sample per output sample is the base; step = rate / 32,728.498046875 x pitch | albw-native (see "Where the sources disagree") |
| Pitch | below 0 clamps to 0 | game 003DE4E4 (`vcmpe`, `vmovge`, literal 0.0) |
| Interpolation | None: the sample at or before the position; Linear: `a + (b - a) * frac`; Polyphase: a 4-tap filter | albw-native; Azahar (None = zero-order hold, Linear = x1 + frac*(x2-x1)) |
| Filter order | decode, interpolate, filters, gain, mix | albw-native; Azahar |
| One-pole filter | `y = b0 x + a1 y1`, coefficients Q15 | Azahar; albw-native (cut-off formula) |
| Biquad | `y = b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2`, coefficients Q14, the denominator terms added | Azahar; albw-native ("the SDK passes a1/a2 already negated") |
| Mix levels | 12 floats: main, aux A, aux B, each front L, front R, rear L, rear R; default front L = front R = 1.0 | albw-native snd.c 003E0C30; Azahar `gain[3][4]` |
| Main bus | L = volume x (frontL + rearL) x sample, R likewise | albw-native (rear folded into stereo with ratio 1) |
| Clip | the sum times the master volume, rounded to nearest, clamped to -32768..32767 | albw-native (float, clamp); Azahar (fixed point, see below) |
| Voice limit | the lowest priority, oldest among equals, is dropped if the new priority is not lower and it is not 0x7FFF; its drop callback runs; new priorities are 0..0x7FFF | albw-native snd.c 003DB6DC |
| Predictor above 7 | masked to 0..7 | Azahar masks (`>> 4 & 7`); the game's decoder does not (FIX (A), `docs/fixes.md`) |

### Where the sources disagree (both written down, and which one is followed)

1. **Rate divisor.** albw-native divides by 32,728.498046875 (the exact rate); Azahar's step is 1.0 at 32,728 (`native_sample_rate`
   is the integer). They differ by 15 ppm. The game's own code does not settle it: nn::snd stores the rate and the pitch for
   the DSP (003E1224, 003DE4E4 store them at `+0x20` and `+0x1C`), and the division happens in the DSP. **Followed:** albw-native.
   `set_step` sets the step directly, so a divisor change touches one line.
2. **Polyphase.** albw-native stands in a cubic Hermite (exact at whole positions). Azahar uses 128-phase four-tap tables
   whose phase 0 is {6600, 19426, 6722, 3} / 32768, which smooths even at a whole position. **Followed:** albw-native's
   stand-in (Catmull-Rom). The real tables are hardware behavior and are not copied here. Consequence: polyphase at pitch 1.0
   is bit-exact here and is probably not on the real DSP.
3. **Arithmetic.** Azahar mixes in fixed point (Q15 gains, 32-bit accumulators, a 24-bit wrap before the 16-bit clamp) and
   ramps a changed gain over a frame; albw-native mixes in float and clamps. **Followed:** albw-native. Differences: under one
   sample step for ordinary levels, and a wrap instead of a clamp for sums past 24 bits.
4. **Rear channels.** Azahar adds the rear channels to the front scaled by a configurable ratio; albw-native adds them with
   ratio 1. **Followed:** albw-native (ratio 1).
5. **When a buffer's id changes.** Azahar's header comment says the current buffer id updates when a buffer finishes; its code
   updates it when the next one starts. **Followed:** neither is needed here: Done arrives when the playhead has passed the
   buffer's last sample, in the frame of that sample.

### Frame timing of the flags

A buffer is **Play** in the frame in which its first sample reaches the playhead and **Done** in the frame in which the playhead
has moved past its last sample. A buffer of exactly 160 samples at step 1.0 is Done in the frame it plays in; 161 samples, in the
next. A looping buffer is never Done. Stop makes every queued buffer Done, once, and resets the position. Pause keeps both.

### Cannot be settled without hardware (listed, not guessed)

- the real polyphase filter and whether the real DSP smooths at pitch 1.0 (2 above);
- the exact rate divisor (1 above);
- the DSP's integer rounding at each stage (here: float, one rounding at the end);
- how the DSP handles a stereo PCM voice (here: the average of the pair; nw::snd only creates mono voices);
- the one-pole filter's cut-off to coefficient mapping (albw-native's formula: pole `a = c - sqrt(c^2 - 1)`, `c = 2 - cos(2 pi f / rate)`, `b0 = 1 - a`; the SDK function 003DE458 was not read);
- an ADPCM buffer that starts in the middle of a frame (a start offset is not part of nn::snd's wave buffer; the context's `pred_scale` would matter there);
- the gain ramp across a frame when levels change (Azahar ramps; albw-native does not; here: none);
- the 64-buffer queue per voice (a limit of this mixer; the 3DS's own is not known).

### Effects: not yet

The DSP's effects (reverb, delay) and the aux buses are used by the game: nn::snd has FxReverb and FxDelay objects and aux
callbacks (the rows below marked "not the mixer"; albw-native's `fx.c` approximates them and says so). They are not in this
story. The mixer stores the aux mix levels (the second and third groups of four) and does not use them: the main output is
what the frame carries.

### Boundary: nn::snd voice functions to mixer calls

Addresses are the USA binary's, from `shared/platform_replacements.tsv`. "Voice" is the index `alloc_voice` returned.

| USA | nn::snd function | Mixer call |
|---|---|---|
| 003DB6DC | AllocVoice(priority, dropCb, arg) | `alloc_voice(priority, on_drop, user)` (-1 where nn::snd returns null) |
| 003E0AF0 | FreeVoice | `free_voice(voice)` |
| 003E16D4 | Voice::SetState (0 play, 1 stop, 2 pause) | `set_state(voice, State)` |
| 003E14A0 | Voice::AppendWaveBuffer | `append(voice, WaveBuffer)`; the status byte the game polls is written from the event callback (Wait, Play, Done) |
| 003E11D0 | Voice::SetAdpcmParam (16 coefficients) | `set_adpcm_coefs(voice, coefs)` |
| 003E1224 | SetSampleRate | `set_rate(voice, hz)` |
| 003E145C | SetChannelCount | `set_channels(voice, n)` |
| 003E147C | SetSampleFormat | `set_format(voice, Format)` |
| 003E15CC | SetInterpolationType (0 polyphase, 1 linear, 2 none) | `set_interpolation(voice, Interp)` |
| 003DE4E4 | SetPitch | `set_pitch(voice, pitch)` |
| 003E176C | SetVolume | `set_volume(voice, volume)` |
| 003E0C30 | SetMixParam (12 floats) | `set_mix(voice, gains)` |
| 003DE404 | SetPriority | not in the mixer yet: the wiring keeps the priority; `alloc_voice` takes it once |
| 003E11F0, 003DE458 | mono filter enable, cut-off | `set_mono_filter(voice, enable, b0, a1)` with `mono_filter_for_cutoff` |
| 003E1634, 003DE438 | biquad enable, coefficients | `set_biquad(voice, enable, coef)` |
| 003DD770 | SetMasterVolume | `set_master_volume(volume)` |
| 00564678 | Voice::GetPlayPosition (outside the nn::snd range, read by the stream player) | `play_position(voice)` |
| 003E15B0, 003E1600 | voice flag bits | recorded only; no mixer call |
| 003DDB5C, 003DE2D0, 003DE120 | surround depth, output mode, GetSoundOutputMode | not the mixer (stereo output; the answer is a constant) |
| 003DE188, 003DE198, 003DD48C, 003DD77C | aux return volume and aux callbacks | not yet (effects) |
| 003DBC38, 003DB6FC.., 003DBC50.., 003E0B00, 003E0B14 and the FxDelay / FxReverb group | effects | not yet (effects) |
| 003DDB68, 003DD088, 003DD410, 003DD060, 003DC398 | the sound thread, its profiling and counters | not the mixer: the game loop calls `mix_frame` once per frame owed (`frames_owed_this_step`) |
| 003DD64C | the CPU-side ADPCM block decoder | stays decompiled; the mixer's `adpcm_sample` is the same rule |

## Settings: `[audio]` in settings.toml (`docs/config.md`)

| key | meaning | default |
|---|---|---|
| `volume` | percent of full amplitude, 0 to 100 | 100 |
| `mute` | `true` silences the game without changing the volume | `false` |
| `target_ms` | sound kept ready, 10 to 1000 | 50 |
| `max_ms` | the ceiling, 20 to 5000 and at least `target_ms` + 20 | 250 |

## Tests never play out loud

The test program refuses to open a device unless `SDL_AUDIO_DRIVER` is `dummy` and checks that SDL chose it; the test runner
sets it. The policy and cadence are tested without SDL at all (`FrameQueue`, `dsp_frames_total`); one test runs the real
stream on the dummy driver.
