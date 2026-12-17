# Third-party code and licenses

This project is licensed under the GNU General Public License, version 2 or (at your option) any later version (`LICENSE`).

## albw-decomp-ai (MIT)

The matched sources (`src/work*`), upstream's tools, its headers (`shared/include/`) and its data files (`functions.json`,
`funcs.json`, `shared/symbols.jsonl`) are the work of
[7akeem0/albw-decomp-ai](https://github.com/7akeem0/albw-decomp-ai) and its contributors, which is under the MIT
license. That code lives in `extern/albw-decomp-ai`, a git submodule pinned to one commit, and our builds compile it from
there (docs/upstream.md). Their notice is kept in full in `LICENSE-UPSTREAM-MIT` and covers that code, and it travels
with our source and our builds. MIT is compatible with the GPL, so the combined work is distributed under the GPL.

The projects this work learned from, and the people who made it possible, are in the README's credits.

## albw-native (GPL-2.0-or-later)

`shared/sdk_areas.tsv` is derived from `native/sdk_areas.json` in
[spacestate1/albw-native](https://github.com/spacestate1/albw-native), which is GPL-2.0-or-later (its README).
It lists which areas of the 3DS system library the game's functions belong to, and is used as evidence by
`tools/inventory.py`.

`src/crt/armcc_compat.h` maps the ARM Compiler's keywords and intrinsics to host equivalents. Its keyword mappings
(`__weak`, `__schedule_barrier`, `__value_in_regs`, `__softfp`, `__svc`, `__packed`, `__nop`, `__rev`, `__ldrex`,
`__strex`) follow `native/albw_native.h` in [spacestate1/albw-native](https://github.com/spacestate1/albw-native)
(GPL-2.0-or-later). The intrinsics that file does not have (`__usat`, `__uqsub8`, `__sqrtf`, `__current_pc`,
`__return_address`, `__memory_changed`) are written for this project.

`src/platform/input/` adapts parts of `native/platform/input.c` and `native/platform/platform.h` in
[spacestate1/albw-native](https://github.com/spacestate1/albw-native) (GPL-2.0-or-later): the stick-to-Circle-Pad
remap with its circular dead zone and outer limit (`stick_to_cpad`), the Circle Pad's range of 156 and digital
threshold of 40, the button bit layout (`hid_pad.h`) and the keyboard's default keys. The config format, the binding
code and the tests are written for this project.

`src/platform/clock/` uses the idea of an exact, drift-free time grid from `native/platform/pacing.h` in
[spacestate1/albw-native](https://github.com/spacestate1/albw-native) (GPL-2.0-or-later): grid points computed by
quotient and remainder instead of a rounded period. The code is written for this project.

`src/platform/audio/` follows the shape of `native/audio/output.c` in
[spacestate1/albw-native](https://github.com/spacestate1/albw-native) (GPL-2.0-or-later): an SDL3 audio stream whose
callback pulls the mixed frames and plays silence when none are ready, 32,728 Hz stereo converted by SDL, and a volume
and mute applied in the callback. The timing differs on purpose (game-time cadence and a non-blocking queue, where
albw-native paces its sound thread by the device), and the code is written for this project.

`src/platform/audio/mixer/` follows the structure of `native/audio/mixer.c` and the voice rules in `native/sdk/snd.md` and
`native/sdk/snd.c` in [spacestate1/albw-native](https://github.com/spacestate1/albw-native) (GPL-2.0-or-later): 24 voices
with a queue of wave buffers, a four-sample window for the resampler, nearest, linear and cubic interpolation, the voice
manager's priority rule, and the mix-level layout. The ADPCM rule is checked against the game's own decoder (USA 003DD64C).
Azahar's DSP emulation (GPL-3.0-or-later) was read as a cross-check only; none of its code or tables is used. The code is
written for this project.

`src/platform/audio/ctr_wave.*` reads CSTM streams with the layout that `native/audio/bcstm.c` in
[spacestate1/albw-native](https://github.com/spacestate1/albw-native) (GPL-2.0-or-later) uses (the block references, the stream
info, the per-channel DSP-ADPCM info, the block-interleaved sample data); the code is written for this project, and the CWAV, CWAR and
CSAR layouts were worked out from the player's own files (docs/sound.md).

`src/platform/gfx/texture/` follows `native/render/texdecode.c` in [spacestate1/albw-native](https://github.com/spacestate1/albw-native)
(GPL-2.0-or-later): the 8x8 Morton-tiled layout, the channel order of each PICA200 format, the bit-repeat widenings and the
ETC1 and ETC1A4 block rules. The Khronos ETC1 text was read for the block layout, and Azahar's texture decoder
(GPL-2.0-or-later) as a cross-check only; none of its code is used. The code is written for this project.

`src/platform/fs/sarc.*` follows `native/assets/sarc.c` in [spacestate1/albw-native](https://github.com/spacestate1/albw-native)
(GPL-2.0-or-later): the SARC section layout, the 0x3FFF file limit and the name hash. The public zeldamods `sarc.py` was read
for the byte-order mark and the attribute word. `yaz0.*` follows the game's own decompressor (USA 00115E38) and is written for
this project; the checks around it are ours.

`src/platform/assets/` follows `native/assets/bch.c` and `texture.c` in [spacestate1/albw-native](https://github.com/spacestate1/albw-native)
(GPL-2.0-or-later): the BCH header and relocation table, the texture record and its command registers, and the FLIM footer and
its format codes. The BFLIM loader rules and the code 0x13 reading are checked against the game's own code (USA 003FD738,
003E6600, 003E6680, the table at 006A8864). The code reads the file without changing it, which albw-native does not, and is written
for this project.

`src/platform/audio/ctr_bank.*`, `ctr_seq.*` and `sequencer.*` are written from the game's own code (USA addresses in `docs/sequencer.md`) and from
the player's own sound archive; no code from albw-native, albs or any other project is used in them.
