# Discoveries: what I find in the game's code

Hidden mechanics, quirks, bugs, cut or unused content and developer leftovers, in plain words for players. Newest at the bottom.

| Date found | Where in the code | What it is |
|---|---|---|
| 2026-12-16 | `0025B1B4` builds the effects; the factory is `00493800` | **The sound engine carries echo effects the game never uses.** Nintendo's sound library can run a reverb and a delay on the main processor as well as on the sound chip. This game sets up only the two on the sound chip, once, when it starts: a long reverb (1.2 seconds) and a delay (0.26 seconds). Nothing in the code builds the processor-side versions. |
| 2026-12-16 | `003DD64C` (the game's own ADPCM sound decoder) | **A sound block with a "predictor" of 8 to 15 would make the game read outside its table.** Each little block of compressed sound starts with a number that picks one of 8 pairs of filter values. The game's decoder uses all 16 values that fit in the field, so 8 to 15 would read whatever happens to sit after the table. The real sound chip uses only 0 to 7. The game's own sounds never have one, so you never hear it. |
| 2026-12-16 | `00413DF8` (where the game sets up a sound voice), `003E145C` | **Every sound in the game is mono.** When the game sets up a voice it always asks for one channel. It never makes a stereo voice, so any stereo you hear comes from how loudly each sound is sent to the left and right. |
