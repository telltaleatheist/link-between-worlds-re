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
