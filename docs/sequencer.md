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

Ticks per millisecond = timebase (default 48) x tempo (default 120) x ratio (1.0) x 1/60000, so at the defaults a tick is
10.4166 ms. The sequencer is run once per audio frame of 160 samples (4.889 ms); the carry between frames is kept as a number of
ticks owed. Per tick, every open track first runs its voices' length counters (`0x417614`: a note is released when its counter
reaches 0, unless the pedal is down or the region says to ignore note-off, `0x41D1FC`), then its commands (`0x416FB4`). The
budget arithmetic is mirrored, not bit-exact.

## The random generator (`0x4137E4`)

The game's own: `state = state x 0x0019660D + 0x3C6EF35F` (32 bits, wrapping), and the high 16 bits are returned. The state sits at
`0x7164D8`; **its starting value is not known** (not checked), so a sequence's first random numbers are not reproduced. Tests
seed it themselves.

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

## Voices

A note finds its region in the bank the track selects (bank select picks among the sound's banks), with the track's program, the
note's key and its velocity (the velocity scaled by the track's velocity range over 127). Its volume is velocity^2 x region volume
/ 127^3 (`0x56D75C`, constant `1/127^3`); its pan is (region pan + track pan - 64) / 63 (`0x56D6B0`); its envelope bytes come from
the region unless the track overrides them. Its priority is the sequence's priority plus the track's (`0x417710`). A tied or
mono note takes over the track's sounding voice instead of starting one (`0x417780`).

Through the mixer (`SoundPlayer`): each voice is one mixer voice per wave channel; the region's tune and the note's distance from
the root key set the pitch (assumed equal temperament, 2^(semitones/12)); pan is applied as left and right gains; volume is the
note's, the envelope's, the track's and the sound's. The mixer takes back its oldest voice when all 24 are used, so a sound that
needs more stops its oldest notes.

## What the local check found (dump, counts only)

All 1,442 sequence sounds run: 1,177 end on their own and 265 loop or reach the 10-second cap; 0 unknown opcodes, 0 runaway
ticks, 0 call overflows, 0 bad jumps, 0 non-finite voice parameters; 11,202 notes of which 12 had no region; at most 38 sequencer
voices at once (the mixer has 24). Through the player and mixer, headless: every sequence starts, none refused; 38 produce no
sound at all, for two reasons (counted): 36 sequences contain no note (5 end with their first command, 31 only rest or loop, 30 of
them until the 10-second cap, none opens another track), and 2 have notes but the sound entry's volume byte is 0. 199 reach full
scale at some sample, so the volume composition below is not settled.

## Not checked

- The starting value of the random state, and which track variables and condition flag start at what (assumed -1 and false).
- The pitch formula (assumed 2^(semitones/12)), the bend scale (assumed /127), the pan law and the mixer's gains, and how track
  and player volume combine with the note's (assumed squared, as the note's own velocity is). A track starts at full volume
  (assumed).
- Modulation (LFO), portamento, the pitch sweep's timing, the player's own volume (`0xC2`), `0xB4`, `0xB5`, `0xBD`, `0xBE`,
  `0xD6`..`0xDB`, `0xDD`, `0xDE`, `0xE0`, `0xE4` and the extensions `0xF0 0xA0`..`0xE6`: parsed and counted, not applied.
- The sequence sound's fields beyond what the values show (the constant 3, how the release flag is used) and the code that loads
  them.
- The tick clock's exact float arithmetic, and the sequence's end path (`0x41B8B4`).
- Whether the real sound chip's mixing matches ours for sequences (only waves were checked, `docs/sound.md`).

## FIX markers

Two hostile-file guards stand where the game's own code has none that was found (what the game does there was not read):
a variable-length number reads at most 8 bytes, and a cursor, jump, call or opened track that leaves the command data ends its track
(`FIX (A)`). Both are in `docs/fixes.md`.
