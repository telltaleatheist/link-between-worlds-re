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

The mixer, the ADPCM rule and the sound output are MIT-licensed so they can be shared with other 3DS rebuilds (ALBW-234),
and were written from these sources only.

| Short name | What | Used as |
|---|---|---|
| **game** | the game's own code in `code.bin`, read in the disassembly | the voice manager's rule (003DC3A8), the mix-level layout (00414038, 004138A8), the filter signs (the coefficient tables and 003DE458), the ADPCM rule (003DD64C), what nn::snd stores for rate and pitch (003E1224, 003DE4E4) |
| **Azahar** | the DSP high-level emulation, `src/audio_core/hle/` (GPL-3.0-or-later), read on 2026-12-16 | facts only (sizes, orders, the filter forms); nothing copied |
| **libctru** | the public 3DS homebrew library's headers | the frame rate (`ndsp`: the SoC clock 16,756,991 Hz over 512) |
| **ours** | choices of this mixer, where the game cannot say (the DSP is firmware) | each marked "ours" below |
| 3dbrew | the DSP pages | **not reachable**: the page answered HTTP 403 to an automated fetch (2026-12-16), so no rule here cites it |

### Where the files come from

| file | written from |
|---|---|
| `mixer/mixer.h`, `mixer/mixer.cpp` | the rules below and the tests in `tests/audio/mixer_tests.cpp` |
| `mixer/adpcm.h`, `mixer/adpcm.cpp` | the game's decoder, 003DD64C |
| `mixer/effects.h`, `mixer/effects.cpp` | the game's effect parameters and Azahar's described structure (the "Effects" section) |
| `audio_output.h`, `audio_output.cpp` | SDL3's audio stream API, `frame_queue.h`, the tests in `tests/audio/audio_tests.cpp` |

### Rules, each with its source

| Rule | Value | Source |
|---|---|---|
| Frame | 160 stereo samples at 16,756,991 / 512 = 268,111,856 / 8192 = 32,728.498046875 Hz | libctru `ndsp` (the rate); Azahar `samples_per_frame = 160` |
| Voices | 24 | game: AllocVoice (003DB6DC jumps to 003DC3A8) counts the voices in use and compares with 0x18 (003DC3D8); Azahar `num_sources = 24` |
| Formats | PCM8 = 0, PCM16 = 1, ADPCM = 2; mono or stereo; length counted in samples (a stereo pair is one) | game (SetSampleFormat 003E147C, SetChannelCount 003E145C); Azahar |
| PCM8 | signed byte, shifted left 8 | Azahar codec (`<< 8`) |
| ADPCM frame | 8 bytes: header, then 14 four-bit codes, high nibble first, signed | game 003DD64C; Azahar |
| ADPCM header | low nibble = scale, high nibble = predictor (coefficient pair) | game 003DD64C (`and #0xF`, `lsr #4`) |
| ADPCM sample | `((code << (11 + scale)) + 0x400 + c[2p]*y1 + c[2p+1]*y2) >> 11`, clamped to 16 bits, the sum wrapping in 32 bits | game 003DD6E8..003DD72C (`rsb 17-scale`, `asr`, `add #0x400`, `smulbb/smlabb`, `asr #11`, clamp); Azahar (the same rounding) |
| ADPCM coefficients | 16 signed 16-bit numbers, 8 pairs | game (the pair pointer is `coefs + 4 * predictor`); Azahar |
| ADPCM state | y1, y2 carried across frames and buffers; a wave buffer's context (u16 header, s16 y1, s16 y2, the order 003DD64C writes it) restores them at the start and at every loop | game 003DD748..003DD75C; Azahar (loads on `adpcm_dirty`) |
| ADPCM stereo | not supported (silent) | Azahar asserts mono |
| Loop | the whole buffer repeats; no loop start field | Azahar (`RestartLoop` sets the sample to 0) |
| Queue | buffers play in order; Wait, Play, Done reported per buffer | game (AppendWaveBuffer 003E14A0 links them in order; the game polls each buffer's status byte); Azahar |
| Rate | step = rate / 32,728.498046875 x pitch | ours (see "Where the sources disagree") |
| Pitch | below 0 clamps to 0 | game 003DE4E4 (`vcmpe`, `vmovge`, literal 0.0) |
| Interpolation | None: the sample at or before the position; Linear: `a + (b - a) * frac`; Polyphase: a Catmull-Rom cubic over four samples | Azahar (None = zero-order hold, Linear = x1 + frac*(x2-x1)); the cubic is ours |
| Filter order | decode, interpolate, one-pole, biquad, volume, mix | Azahar |
| One-pole filter | `y = b0 x + a1 y1`, coefficients Q15, the a1 term added | Azahar (the form); game: the coefficients 003DE458 makes have a1 >= 0 and b0 + a1 = 32768, a gain of 1 at DC only when a1 y1 is added |
| Biquad | `y = b0 x + b1 x1 + b2 x2 + a1 y1 + a2 y2`, coefficients Q14, the a terms added | Azahar (the form); game: the low-pass table at 006BF08C, row 110, is (4, 8, 4, 32150, -15782). Added, the a terms give a gain of 1.0 at DC and a stable filter; subtracted, an unstable one. The biquad's enable is 003DE438 (bit 1 of +7), its coefficients 003E1634 |
| Mix levels | 12 floats (SetMixParam 003E0C30 copies them to the voice at +0x34): main, aux A, aux B, each front L, front R, rear L, rear R; default front L = front R = 1.0 | game: the builder 00414038 writes the main send (+0x44), aux A (+0x48) and aux B (+0x4C) to groups 0, 4 and 8, each from the pan curve 004138A8 (tables at 007164DC), whose left curve falls from 1.0 at pan -1 to 0 at +1 into index 0. That pan -1 is left is NintendoWare's convention: **not checked**. Azahar `gain[3][4]` |
| Main bus | L = volume x (frontL + rearL) x sample, R likewise | ours (the rear folded into stereo with ratio 1) |
| Clip | the sum times the master volume, rounded to nearest, clamped to -32768..32767 | ours (float, clamp); Azahar (fixed point, see below) |
| Voice limit | a priority of 0x8000 or more (compared unsigned) is refused. With 24 in use, the last voice of the priority list (the lowest priority, the oldest among equals) is refused if its priority is 0x7FFF or above the new one; otherwise it is freed (003DC834) and then its drop callback (+0x2C, with its argument +0x30) runs. The new voice takes the lowest free index and goes in the list before the first voice of its own or a lower priority | game 003DC3A8 (the bitmask at +0, the table at +0x15DC; the list head +4, tail +8; each voice's priority +0x20, links +0x24 and +0x28) |
| Predictor above 7 | masked to 0..7 | Azahar masks (`>> 4 & 7`); the game's decoder does not (FIX (A), `docs/fixes.md`) |

### Where the sources disagree (both written down, and which one is followed)

1. **Rate divisor.** Ours divides by 32,728.498046875 (the exact rate); Azahar's step is 1.0 at 32,728 (`native_sample_rate`
   is the integer). They differ by 15 ppm. The game's own code does not settle it: nn::snd stores the rate and the pitch for
   the DSP (003E1224, 003DE4E4 store them at `+0x20` and `+0x1C`), and the division happens in the DSP. **Followed:** the exact
   rate, our choice. `set_step` sets the step directly, so a divisor change touches one line.
2. **Polyphase.** Azahar uses 128-phase four-tap tables whose phase 0 is {6600, 19426, 6722, 3} / 32768, which smooths even at
   a whole position. **Followed:** our own stand-in, a Catmull-Rom cubic (exact at whole positions). The real tables are
   hardware behavior and are not copied here. Consequence: polyphase at pitch 1.0 is bit-exact here and is probably not on the
   real DSP.
3. **Arithmetic.** Azahar mixes in fixed point (Q15 gains, 32-bit accumulators, a 24-bit wrap before the 16-bit clamp) and
   ramps a changed gain over a frame. **Followed:** ours, float with one rounding and a clamp at the end (the lead's ruling,
   2026-12-20: our audio is play-identical by effect, and a rounding difference in a sample cannot be heard). Differences:
   under one sample step for ordinary levels, and a clamp instead of a wrap for sums past 24 bits.
4. **Rear channels.** Azahar adds the rear channels to the front scaled by a configurable ratio. **Followed:** ours, ratio 1.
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
- an ADPCM buffer that starts in the middle of a frame (a start offset is not part of nn::snd's wave buffer; the context's `pred_scale` would matter there);
- the gain ramp across a frame when levels change (Azahar ramps; here: none);
- the 64-buffer queue per voice (a limit of this mixer; the 3DS's own is not known).

### Effects: the DSP's delay and reverb, and the aux buses

**What the game does, from `code.bin`.** nw::snd's effect manager (the command handler 004100E4, whose jump table at 0040FAE4
sends type 0x31..0x36 to the effect functions) can set up five kinds of effect: a CPU-side list called from an aux callback
(0x31, 00418588), a CPU delay and a CPU reverb through nn::snd's `SetEffect` (0x32 at 00418320, 0x33 at 00418384; they end in
003E0B00 and 003E0B14), and a **DSP** delay and a **DSP** reverb (0x34 at 00418180, 0x35 at 00418250; they call the DSP
effect functions 003DB804/003DB9EC/003DB894 and 003DBD8C/003DBF3C). The effect factory is 00493800: its jump table at 00493828
maps kind 3 to the CPU reverb (003E099C), 4 to the CPU delay (003E00A8), 5 to the DSP reverb (003DC2BC) and 6 to the DSP delay
(003DBB54); kinds 1 and 2 build the generic CPU kind. **The factory has one caller, 0025B1B4** (reached from 0025B324, once, at
start-up), and it builds **kind 5 and kind 6 only**: a DSP reverb on aux bus 0 (`mov r1,#0` before 0048CD04) and a DSP delay on
aux bus 1 (`mov r1,#1`). No data word points at the factory or at 003E0B00/003E0B14, and nothing else calls them. So the
CPU-side effects exist in the code but this game never builds one: **the game's effects run in the DSP's firmware, not on the
CPU, and have to be reimplemented here** (the story's premise that they are CPU game code does not hold for this game).

**The two effects' parameters** (the values 0025B1B4 stores before calling the factory):

| | Reverb (bus 0) | Delay (bus 1) |
|---|---|---|
| times | early 5 ms, fused 1200 ms, pre-delay 15 ms | delay 260 ms (0x104) |
| levels | coloration 0.5, damping 0.75, early gain 0.8, fused gain 0.9 | feedback 0.6, damping 0.6 |
| other | filter sizes null (the defaults), high-pass off | surround on |
| memory | a 0x34800-byte work buffer is allocated (0025B360) and the SDK's size is checked against it | the same |

**What the DSP is told** (the SDK turns the floats into the integers the DSP gets, in 003DB9EC and 003DBF3C; read in the
disassembly): milliseconds become frames of 160 samples, `((ms * 1000) * 0xD6853CC1 >> 32) >> 12`, at least 1; the delay's
feedback is `trunc(g * 128)`, its damping `d` (capped at 0.95) becomes `a = trunc((1 - d) * 128)` and `b = trunc(d * 128)`; the
reverb's three filter sizes are divided by 160 into frames (defaults 0xBE0, 0xE60, 0x820 = 19, 23, 13 frames, data at 00716150),
the first two are comb lengths and the third the all-pass length, the comb feedbacks are `trunc(10^(-3 N / T60) * 128)` with
`N` the comb length in samples and `T60 = fused_ms * 0.001 * 32728`, the all-pass coefficient is `trunc(coloration * 128)`, the
early and fused gains `trunc(gain * 128)`, and a high-pass reverb sends `a = trunc((d - 1) * 128)`, `b = trunc(-d * 128)`.
Gains outside 0..1 are refused (003DB9EC, 003DBF3C), and a work buffer too small is refused.

**The firmware's algorithm is not in the code.** The structure and arithmetic used here are the DSP effects' as Azahar
describes them (read as a cross-check only, from `effects.cpp` and `shared_memory.h`; it says it follows the firmware's fixed-point
math): the delay computes `v = x - round7(d * g)`, `w = round7(v * a + f)`, `f = w * b`, stores `w`, and outputs `d`, the
signal delayed by N frames; the reverb feeds the input to an early line and a pre-delay line, writes `tail + round7(comb_i * c_i)`
into two comb lines, mixes `comb_0 - comb_1` with an all-pass, runs a one-pole `(q * a + f + 0x40) >> 7`, and outputs
`round7(L * fused_g + early * early_g)`; `round7(x) = (x + 0x40) >> 7`. The game's parameter encoding above lines up with those
fields one for one (two comb lengths, one all-pass length, three Q7 gains, `a` and `b`), which is the evidence the structure is
right. Both effects return **only the wet signal** and use channels 0 and 1 (the reverb), or 0 to 1 or 0 to 3 with surround (the
delay).

**Where the sources disagree.** albw-native's `fx.c` approximates both effects with floats and calls itself "not a bit-exact
port": it gives the delay a positive, damped feedback and the reverb three combs and two all-passes. Azahar's has a subtracted
feedback in the delay, two combs and one all-pass in the reverb. **Followed:** Azahar's structure, because the game's own
parameter encoding matches it (the third filter size is the all-pass, and only two comb feedbacks are computed, at 003DC0A4..).
albw-native's code is not used for the effects.

**Aux buses in the mixer.** The two buses carry four channels (front L, front R, rear L, rear R). A voice sends `volume x mix
level` of its sample to each bus (the second and third groups of four mix levels). A bus runs only while it has an effect or a
callback. Per frame: voices sum into the bus, the effect makes the wet signal, the callback (`set_aux_callback`, for game code
that works on a bus, in place) may change it, and it is added to the main mix (front L + rear L left, front R + rear R right)
times the return volume (`set_aux_return`; the game sets 1.0 through 003DE188). The order effect, then callback, then return is
our choice: the game builds no CPU-side effect, so its callback list stays empty and the order cannot change what it plays.
Azahar's order differs in a detail (its aux return lags two frames when the CPU's callback is enabled); not followed.

**Cannot be settled without hardware** (listed, not guessed): the firmware's exact arithmetic (Azahar leaves out a partial
product that the real chip also leaves out, for a negative coefficient, which shows only in a high-pass reverb; this mixer uses
the plain product); whether the third comb feedback exists (the game computes two); the DSP's behavior when a line is not yet
full; the delay's sign of feedback (the cross-check subtracts; albw-native adds; one line in `effects.cpp`); the high-pass
reverb's filter (only the `a`, `b` the game sends are known); how the real chip rounds the float-to-integer step.

**Stereo voices.** The game never gives the DSP a stereo voice. The one place it sets a voice's channel count is nw::snd's
wave setup, 00413DF8: it calls `SetChannelCount` (003E145C, at 00413E34) with the constant 1 for every voice, then sets the format
(003E147C at 00413E6C: PCM8, PCM16 or DSP-ADPCM from the wave's format byte), the sample rate (003E1224 at 00413E78) and the
interpolation type (003E15CC at 00413E9C: setting 0 gives none, 1 linear, anything else polyphase). So the mixer's stereo PCM
average and its silent stereo ADPCM are never reached by this game.

### Boundary: nn::snd voice functions to mixer calls

Addresses are the USA binary's, from `shared/platform_replacements.tsv`. "Voice" is the index `alloc_voice` returned.

| USA | nn::snd function | Mixer call |
|---|---|---|
| 003DB6DC (jumps to 003DC3A8) | AllocVoice(priority, dropCb, arg) | `alloc_voice(priority, on_drop, user)` (-1 where nn::snd returns null) |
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
| 003E11F0, 003DE458 | mono filter enable, cut-off | `set_mono_filter(voice, enable, b0, a1)`, the coefficients 003DE458 makes |
| 003DE438, 003E1634 | biquad enable, coefficients | `set_biquad(voice, enable, coef)` |
| 003DD770 | SetMasterVolume | `set_master_volume(volume)` |
| 00564678 | Voice::GetPlayPosition (outside the nn::snd range, read by the stream player) | `play_position(voice)` |
| 003E15B0, 003E1600 | voice flag bits | recorded only; no mixer call |
| 003DDB5C, 003DE2D0, 003DE120 | surround depth, output mode, GetSoundOutputMode | not the mixer (stereo output; the answer is a constant) |
| 003DE188 | SetAuxReturnVolume(bus, f32) | `set_aux_return(bus, volume)` |
| 003DE198, 003DD48C, 003DD77C | Register, Get and Clear AuxCallback | `set_aux_callback(bus, fn, user)` (the game builds no CPU effect, so its callback list stays empty) |
| 003DB804, 003DB9EC, 003DB894 | DSP FxDelay attach, SetParameters, enable | `set_aux_delay(bus, DelayParams)` |
| 003DBD8C, 003DBF3C, 003DBDE4 | DSP FxReverb attach, SetParameters, enable | `set_aux_reverb(bus, ReverbParams)` |
| 003DB920, 003DBE70, 003DBC38 | effect finalize, ClearEffect(bus) | `clear_aux_effect(bus)` |
| 003E0B00, 003E0B14, 003DFF78, 003E0828 and the CPU FxDelay / FxReverb group | CPU-side effects | not built by this game (above); no mixer call |
| 003DDB68, 003DD088, 003DD410, 003DD060, 003DC398 | the sound thread, its profiling and counters | not the mixer: the game loop calls `mix_frame` once per frame owed (`frames_owed_this_step`) |
| 003DD64C | the CPU-side ADPCM block decoder | stays decompiled; the mixer's `adpcm_sample` is the same rule |

The game's own sound files (the sound archive, waves and streams) and a by-name player that feeds this mixer: `docs/sound.md`.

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

## The game's filter and send arithmetic (ALBW-68)

What a sound's lowpass and sends reach the mixer through, from the game's code (all run against the original in Unicorn,
`tests/differential/test_seq_math.py`: `seq_lowpass_hz`, `seq_cos_turn`, `seq_mono_filter`, `seq_voice_filter`; the sends are
`game_mix_matrix`, `seq_mix_matrix`):

- **The voice apply `0x414730`** reads a flag word (`+0x20`): bit 3 sends the 12 mix levels (`0x414E2C` builds them with `0x414038`, then
  SetMixParam `0x3E0C30`), bit 4 the one-pole filter, bit 5 the biquad.
- **One-pole value to Hz `0x413810`**: the voice's value (`+0x38`, 1.0 = open): above 1.0 is 1.0, below 0 is 80 Hz, values under `0x3E0ADE7F`
  (about 0.1355) are 80 Hz, from 0.9 up (`0x3F666666`) the filter is off (16,000 Hz, `0x3E80`); between, `trunc((x - 0.1355) x 30)` indexes a
  23-entry table of u16 Hz at `0x6BB410`. At 16,000 Hz and up the filter is disabled.
- **Hz to coefficients `0x3DE458`**: angle = Hz x 0.008, as 256 steps to a turn; the cosine is `0x3E2230` (a 256-row table at `0x6A6D54` of
  `{sin, cos, dsin, dcos}`, the result `cos + frac x dcos`); `c = 2 - cos`, `n = sqrt(c c - 1) - c`; `a1 = -trunc(n x 32768)`,
  `b0 = trunc((n + 1) x 32768)`, both signed 16-bit (`y = b0 x + a1 y1`, Q15).
- **The biquad `0x414730` / `0x3DE438`**: the voice's type byte (`+0x22`, 1 to 5) picks an object from the table at `0x7164A4`; its virtual
  function (slot `+8`) turns the voice's value (0 to 1, 0 is off) into a row of five signed 16-bit coefficients (Q14): type 1 row
  `trunc(x x 111)` (table `0x6BF08C`, 112 rows), type 2 `trunc(x x 96)` (`0x6BF4EC`, 97), type 3 `trunc((2 - x) x x x 121)` (`0x6BF8B6`, 122),
  types 4 and 5 `trunc((2 - x) x x x 92)` (`0x6BFD7A`, `0x6C011C`, 93 rows each). These are the mixer's `set_biquad` coefficients as they are.
- **Voice setters**: `0x413ECC` (one-pole value to `+0x38`, flag 4), `0x414428` (biquad value clamped to 0..1 to `+0x3C`, type to `+0x22`, flag 5).
- **Effects the game starts with** (`0x25B1B4`): the reverb on bus 0 (early 5 ms, late 1,200 ms, pre-delay 15 ms, coloration 0.5, damping
  0.75, early gain 0.8, late gain 0.9, no high-pass) and the delay on bus 1 (260 ms, feedback 0.6, damping 0.6, surround on); both buses
  return at 1.0. `SoundPlayer` installs them. Master volume is 1.0 (`0x3DD770` at start-up); the output mode is the console's setting
  (`0x3DE120` reads byte `0x7A3AA9`), which the player takes as stereo.

The tables come from the player's own `code.bin` (`SoundTables::from_game_code`); nothing is committed.
