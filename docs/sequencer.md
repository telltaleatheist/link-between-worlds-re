# The note-by-note sounds: sequences, instrument banks and the sequencer

Two thirds of the game's sounds (1,442 of 2,189) are not recordings: a **sequence** (CSEQ) is a list of commands, a **bank**
(CBNK) says which recorded wave each note uses, and the sequencer in the game's code turns the two into voices. This page has
the file layouts, the game's own functions each rule was read from (USA `code.bin`, addresses as in the rest of these notes),
and what is not checked. Code: `src/platform/audio/ctr_bank.*` (banks), `ctr_seq.*` (sequence files), `sequencer.*` (commands,
clock, voices, envelopes) and the player in `sound_player.*`. Tests: `tests/audio/sequencer_tests.cpp` (made-up banks and
sequences only; every expected number worked out by hand from this page).

How each statement was checked: **code** means read from the game's own code at the address given; **dump** means counted or
read from the player's own sound archive by a local check (counts only, never committed); **assumed** is a stand-in that is not
checked and is listed again under "Not checked".

## The sequence sound in the archive (CSAR info table, kind `0x2203`)

The detail `D` is at the entry plus the word at entry+`0x10` (dump; the loader in the game's code was not read, so the field
meanings below come from the values, not from code):

| At | What |
|---|---|
| D+0 | a reference (type `0x100`, offset `0x18`) to the bank table |
| D+8 | the tracks the sequence may open, one bit each (values 1, 3, 7, 15, 31 in the dump) |
| D+0xC | a constant, 3 in every entry (meaning not known) |
| D+0x10 | the start offset into the sequence's command data |
| D+0x14 | the priority (byte) and the release flag (byte) |
| D+0x18 | the bank table: a count (1, 2 or 3 in the dump; 1,194, 246 and 2 sounds) and one bank item id each |

The entry's file id (entry+0) is the CSEQ file. Every one of the 1,442 sequence sounds has at least one bank.

## CSEQ

A 0x40-byte header (`CSEQ`, byte-order mark `FEFF`), a block count (u16 at `0x10`) and 12-byte block references from `0x14`
(type u16, pad, offset u32, size u32). Block `0x5000` is `DATA` (a size, then the commands from +8; every offset inside the
commands and the label table counts from the start of those commands). Block `0x5001` is `LABL`: a count, then references
(`0x5100`, offset from the block's payload) to records of `0x1F00`, pad, the code offset (u32), a name length including the NUL
(u32) and the name. 31 files, all read (dump). Counts, offsets and name lengths are range-checked; a damaged file is refused.

## CBNK

A 0x20-byte header, one block (`0x5800`, `INFO`). The payload has two references: `0x100` to the **wave table** (a count, then
rows of a wave archive item id and a wave index in it; index `0xFFFFFFFF` means no wave) and `0x101` to the **program table** (a
count, then 8-byte entries: type `0x5900` an instrument, `0x5903` an empty program with offset `0xFFFFFFFF`; offsets are from the
table). 43 files, all read (dump).

An instrument is two **selectors** deep, key then velocity (code `0x56A6FC` finds the region, `0x56ED08` follows the key selector,
`0x56EFDC` the velocity one, `0x56EDBC` the program table). A selector's reference has three kinds: `0x6000` direct (one child),
`0x6001` range (a count, that many upper-bound bytes padded to four, then one reference per range; the first upper bound at or
above the value wins) and `0x6002` index (a minimum and a maximum byte, then one reference per value). The velocity selector's
children are regions.

A **region** (`0x56D40C`) is a wave-table row, a presence mask, and then one word per set bit in order (a field's word is the one
after the mask plus the number of set bits up to and including its own bit):

| Field (bit) | What | Default when absent |
|---|---|---|
| 0 | root key | 60 |
| 1 | volume | 127 |
| 2 | pan | 64 |
| 3 | tune (a float ratio) | 1.0 |
| 4 | three bytes: the ignore-note-off flag, two more kept whole | 0 |
| 9 | an offset to a reference whose offset leads to five bytes: attack, decay, sustain, hold, release | all 0 (the five bytes at `0x725790`) |

651 programs have a region; 166,656 key and velocity combinations were probed and none names a missing wave (dump).

## The command stream

One command is read by the parser at `0x56E5D0` and run by the executor at `0x56D830` (jump tables at `0x56D96C` and `0x56D9AC`;
`0x56D8E0` is the default that does nothing).

**Prefixes** (parser): `0xA2` runs the next command only if the track's condition flag is set; `0xA3`, `0xA4`, `0xA5` give the
command's extra argument (the sweep time) as a 16-bit value, a random value or a variable; `0xA0` and `0xA1` give the main
argument as a random value or a variable.

**Argument types** (`0x56EB4C`): 1 a byte; 2 a big-endian 16-bit value; 3 a variable-length number (seven bits a byte, high first,
the top bit continues); 4 a random value (minimum and maximum as big-endian signed 16-bit, result = minimum +
((maximum - minimum + 1) x draw >> 16)); 5 a variable.

**Variables**: a variable number below 16 is the player's (`0x41B9E0`), 16 to 31 are shared by all sequences (`0x7A3DC4`), 32 to
47 belong to the track (`0x417118`); anything higher is ignored. All are signed 16-bit and start at -1 (player's, from the player
init `0x41B590`; the others: assumed).

**Notes** (a first byte below `0x80`): key, velocity, then the length (type 3 unless a prefix says otherwise). The key is the
track's transpose plus the byte, clamped 0 to 127. With note-wait on (the default) the track waits for the length; a length of 0
makes it wait until the note's voices have ended.

| Byte | What |
|---|---|
| `0x80` | wait (ticks) |
| `0x81` | program change |
| `0x88` | open a track: a track number and a 24-bit offset (only the tracks the sound allows) |
| `0x89`, `0x8A` | jump, call (24-bit offsets); `0xFD` returns (dropping loops above the call) |
| `0xD4`, `0xFC` | loop start (a count; 0 loops for ever) and end |
| `0xFF` | end of the track, which releases its voices (`0x4176AC`) |
| `0xFE` | skip two bytes |
| `0xB0` | timebase (a byte, zero allowed: the clock then stops) |
| `0xB2`, `0xC8` | mono, tie |
| `0xB3` | velocity range |
| `0xB6` | bank select |
| `0xC0`, `0xC1`, `0xD5`, `0xC4` | sweeps of pan (value - 0x40), volume, second volume and bend, over a time given by the extra argument |
| `0xC3`, `0xC5` | transpose (signed), bend range |
| `0xC6`, `0xC7` | track priority, note-wait |
| `0xC9`..`0xCF` | portamento key, LFO depth (x 1/128), LFO speed (x 0.390625), LFO type and range, portamento on and time |
| `0xD0`..`0xD3` | attack, decay, sustain, release overrides (`0xFF` = none; `0xFB` clears all four) |
| `0xDC` | initial pan (value - 0x40) |
| `0xDF` | pedal: notes are not released at their length while it is 0x40 or more |
| `0xE1` | tempo, clamped 0 to 1023 |
| `0xE3` | pitch sweep (a signed 16-bit value over 64, in semitones) |
| `0xF0 0x80`..`0x8B` | variable: set, add, subtract, multiply, divide, shift (a negative value shifts right), random, and, or, xor, not, remainder (a zero divisor does nothing) |
| `0xF0 0x90`..`0x95` | compare a variable with a value and set the condition flag: equal, greater or equal, greater, less or equal, less, not equal |

A track keeps a call and loop stack of 10 (`0x56DF4C`: a call or loop past 10 is ignored, as the game does) and runs at most
10,000 commands in a tick (`0x417084`). 107 distinct opcodes are used by the game's 1,442 sequence sounds (dump).

## The clock (`0x41B66C`, player init `0x41B590`)

Ticks per millisecond = (timebase byte x tempo, 16 bits, x ratio) x 1/60000 (`0x378BCF65`); the player starts at timebase 48 (`0x30`),
tempo 120 (`0x78`), ratio 1.0. The first rate of a frame is `(n x ratio) x 1/60000`, the one re-read after each tick is
`(n x 1/60000) x ratio` (different float roundings, both reproduced); a rate of 0.0 stops the frame's ticks and leaves the carry.
The frame pays out a budget of 1,310,720,000 (`0x41B6B8`): the carry owes `trunc_u64((carry x 268111856.0) / rate)` of it
(`0x6920B0` is the float to unsigned 64-bit truncation), and each tick costs `trunc_u64(268111856.0 / rate)`; what is left of the last
tick's cost becomes the next carry, `(float)(cost - budget) x rate x 3.7297867e-09` (`0x3180278D`). A tick is: the player's volume
sweep steps, then for each of the 16 tracks its channels' length counters (`0x417614`) and its commands (`0x416FB4`); when no track
is left the player finishes at once (`0x41B8B4`). `game_clock_frame` in `seq_math.h` is that loop, differential-tested against the
original's code in Unicorn (`tests/differential/test_seq_math.py`, `seq_tick_clock`; the two per-track calls are replaced by
stand-ins that count the ticks).

## The random generator (`0x4137E4`)

The game's own: `state = state x 0x0019660D + 0x3C6EF35F` (32 bits, wrapping), and the high 16 bits are returned. The state is the
data word at `0x7164D8`, initialized to `0x12345678` (read from the data segment); only this function touches it, and it is shared
by every sequence and by the oscillators' random curve. Differential-tested through the oscillator's random curve (`seq_lfo_value`).

## The envelope (`0x40E2D0` set up, `0x40E3AC` step; setters `0x40E554`, `0x40E4BC`, `0x40E4DC`, `0x40E318`)

Five states: attack, hold, decay, sustain, release. The value is in tenths of a decibel, starting at -904. Each audio frame steps
it five ticks (`0x41D0E8`); the voice's loudness is its value x 0.1 dB (`0x56A148`; an attack of rate 0.0 is full level), clamped
to -90.4 .. +6 dB, as a table of 10^(dB/20) (`0x413ADC`, table `0x6BB870`; ours computes it and differs from the table by at most
4.5e-6, relative).
- Attack: the value is multiplied by the attack table's entry each tick; when its float bits fall below `0xBD000000` it becomes 0
  and the hold begins. Index 127 has rate 0.0: instant.
- Hold: ((hold + 1)^2 masked to 18 bits) / 4 ticks.
- Decay: the value falls by the decay rate each tick until it is below the sustain level (a table of 128), then the sustain.
- Release: the value falls by the release rate each tick; the voice ends below -904.
- Decay and release rate by index: 127 gives 65535, 126 gives 24, below 50 it is (1 + 2i)/128 x 0.2, otherwise 60/(126 - i) x 0.2.

The attack table (`0x6C05C4`, 128 floats) is ((255 - i)/256)^(1/5) for i below 109 (worst relative difference 6.6e-8, dump); 109
to 126 follow a list of 18 integers in the code that is **not** reproduced here (ours uses an approximation that differs by
more than 0.1% in 17 of those 18 entries). The sustain table (`0x6C04C4`, 16-bit) is -723 + i for i below 3 and
round(400 x log10(i/127)) above (all 128 entries match, dump). `SeqTables::from_game_code` reads both tables from the player's
own `code.bin` at run time; nothing from the game is committed.

## Voices: from the track to the mixer (every formula differential-tested, `tests/differential/test_seq_math.py`)

**A note** (`0x417710`): the velocity is scaled by the track's velocity range over 127 (signed divide); a new voice's volume is
`float(vel^2 x region volume) x 4.8819e-07` (`0x35030C28`, one over 127 cubed, `0x56D6B0`), a tied or retriggered voice's is
`(vel x 1/127)^2`; its pan is `float(region pan + the track's note pan - 64) x 1/63`; the envelope bytes come from the region unless the
track overrides them; its priority is the sequence's plus the track's. It also starts the pitch offset (`0x4178FC`..`0x417988`,
`0x41CACC`): the track's pitch-sweep value (`0xE3`, 1/64 semitone a unit), plus, with portamento on, the distance from the last
note's key (`0xC9` sets that key, the default is 60). With a glide time (`0xCF`) the offset runs out over `5 x ((|offset| x time^2) >> 5)`
milliseconds, five a frame (`0x41D0B0`); without one it runs out over the note's own length, a tick at a time (`0x41CA24`), and a note
with no length hears none of it.

**A track's push** (`0x417200`, once a frame, and once more when the track closes): volume `= track factor x player factor x
(float(A x B x P) x 1/127^3)^2` where A, B are the track's two volume sweeps (`0xC1`, `0xD5`) and P the player's (`0xC2`); bend `=
(sweep / 128) x bend range` semitones; pan `= track + player + clamp(sweep/63, -1, 1) x ranges`; the lowpass, surround and send bytes
(defaults `0x417B04`, player `0x41B590`). Each of the track's four oscillators' settings is copied to its channels every frame.

**A voice's frame** (`0x41CE60`, in the game's order): the fade (always 255) times note volume times the push's volume; a released
voice whose envelope is below -90.4 dB (bits above `0xC2B4CCCD`) is freed first; pitch semitones `= portamento + (key - root key) +
bend + the pitch oscillators`, the rate `0x4139B0((int)(semitones x 256))` (`2^(x/3072)` built by repeated doubling and the game's two
tables, with the CPU's denormal flush), times the region's tune and the push's rate multiplier; pan = the note's plus the push's plus the
pan oscillators; then portamento, oscillators and envelope step (five), and the volume is multiplied by the decibel table at the
envelope (`0x413ADC`: clamp to -90.4..6.0, index `(int)(dB x 10) + 904` into the table at `0x6BB870`, read from the player's code, not a
formula: a pure power differs by up to 4.4e-6) and by the table at six decibels per unit of each volume oscillator.

**The oscillators** (`0x41D66C` start, `0x41D698` step in milliseconds, `0x56F090` value): depth, speed (cycles a second), delay
(5 ms a unit), range, curve (0 sine by the game's own table, 1 triangle, 2 ramp, 3 square, 4 random, held until the phase wraps),
phase, type (0 pitch, 1 volume, 2 pan). Track commands: `0xCA` depth (1/128), `0xCB` speed (x 0.390625), `0xE4` alternate speed (100 /
value), `0xCD` range, `0xE0` delay, `0xBE` curve, `0xBD` phase, `0xCC` type for oscillator 0 and `0xF0 0xA0`..`0xB1`, `0xE1`..`0xE6` for
1 to 3.

**The mix** (`0x414038`, with `0x4138A8` the pan curve and `0x413BA4` the rear curve): the pan curve byte (0..8, `0x4140E4`) picks
one of three curves (square root, cosine, linear: tables at `0x6BC784`, `0x6BCF8C`, `0x6BD794`, read from the player's code), whether it
is divided by its middle, and whether pans are limited to -1..1. A mono voice at the middle gets 0.7071 on each side. The left gain is the
curve at the pan, the right is the curve at minus the pan, each times the rear gain (1.0 in stereo), the main send and the voice's volume.
Mono and surround output modes are implemented and tested against the original; the game's output mode is not read (stereo is used).

## What the local check found (dump, counts only)

Headless, every sequence, wave and stream sound played through the player and mixer for up to 10 s, counting only. Before this story
(assumed formulas) and after (the game's own):

| | before | after |
|---|---|---|
| sequence sounds started / refused | 1,442 / 0 | 1,442 / 0 |
| ended on their own / looping or capped | 1,177 / 265 | 1,177 / 265 |
| sequences with a clipped sample | 199 (70,247 samples) | 60 (6,837 samples) |
| silent sequences | 38 | 39 |
| wave sounds with a clipped sample | 48 (13,100 samples) | 1 (612 samples) |
| stream sounds with a clipped sample | 25 (4,524 samples) | 25 (4,524 samples) |

The one more silent sequence (1,098) listens to variables that earlier sequences leave behind, and the new random seed leaves them
different in this order of play: alone it is silent both before and after. Of the 39, 36 contain no note and 2 have notes but a sound
volume byte of 0 (not checked whether that is meant). Streams are unchanged: stereo streams keep each side at full level, and the
sound tables and the routing of the 4, 6 and 8 channel streams (22 of the 142) were then not found in the game's code; they are read
now (`docs/sound.md`): the 17 streams of two mono tracks play in the middle, which takes stream clipping from 25 sounds (4,524 samples)
to 20 (3,047).

## Not checked

- The stream sounds' routing is read (`docs/sound.md`, the section on stream tracks); the code that fills the track records from the
  archive's entry was not read.
- How the sound entry's volume (0..127) and the player's volume (`0x41712C` stores the player's factor, reached through a virtual table at
  `0x6BB380`) combine; the entry volume is still applied as `volume / 127` at the end, and whether the 2 sequences with volume 0 are meant
  to be silent.
- The output mode byte `0x7A3AA9` (the console's setting; stereo is used), the pan curve's second voice byte `+0x23` (assumed 0) and a
  track's pan curve byte (assumed 0).
- The fade sweep's other direction (track byte `+0x7B`), the surround sweep command, the track's `0xD8` and `0xB5` values, the track
  factors `+0x08`, `+0x0C`, `+0x18` (their commands were not found; the defaults 1.0 are used), and which variables start at what (assumed -1).
- Whether the real sound chip's mixing matches ours for sequences (only waves were checked, `docs/sound.md`).
- `0xD6`, `0xDD`, `0xDE` and the surround commands other than `0xD7`: parsed and counted, not applied.

## FIX markers

Three guards stand where the game's own code has none that was found (what the game does there was not read): a variable-length
number reads at most 8 bytes, and a cursor, jump, call or opened track that leaves the command data ends its track (`FIX (A)`); and, in
`seq_math`, the float to 64-bit conversion reports an error as 0 and the triangle curve's table index is held to 0..4 (`FIX (A)`).
All are in `docs/fixes.md`.

## Sends, lowpass and biquad (ALBW-68)

The executor (`0x56D830`) stores these in the track: `0xB4` biquad type (`+0xFE`), `0xB5` biquad value (the argument x 1/127, `+0x108`), `0xD7` the
surround pan sweep, `0xD8` the one-pole value (`(argument - 0x40) / 64`, `+0x104`), `0xD9` send A (`+0x100`), `0xDA` send B (`+0x101`),
`0xDB` the main send (`+0xFF`). The push (`0x417200`) hands them to the voice, which applies them as in `docs/audio.md`. A voice's one-pole value
is the pushed `f148 + 1.0`; its biquad value is held between 0 and 1. The opcode numbers were read from the jump table at `0x56D9AC` (index =
opcode - `0xCD`) and the handlers' stores; the names are not from the SDK.
