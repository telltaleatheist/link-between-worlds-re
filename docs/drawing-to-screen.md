# From the game's drawing to the screen

The game's drawing code is ported. It ends in words for the 3DS's GPU, written into memory, and the program drops them
(src/platform/ctr/gpu_driver.h): nothing makes a picture of them yet. This is a survey of the ways to do that, measured on 2026-12-22 on
the ported code, with one recommendation. Of it, story 1 below is built (docs/renderer.md).

## The choice, in half a page

**What there is to decide.** Our renderer has to be told what to draw. It can be told in one of two places:

- **A, by the game's code.** Where the game's code says "blend like this", "this texture", "draw this shape", it also tells our renderer,
  in our renderer's own terms. The renderer never sees the 3DS's words.
- **B, by the 3DS's words.** The game's code is left alone, and our renderer reads the words back, one register of the 3DS's GPU after
  another, and does what that GPU would have done.

**B is less work, and it is emulation.** It needs one reader and no change to the game's code. But that reader is the front half of an
emulated 3DS GPU: it keeps the GPU's registers and carries out its commands, as an emulator does. It would not emulate the processor or the
timing. That is a smaller emulation, not a different thing, and the project's rule is that we don't emulate.

**A costs more than was thought.** docs/platform-replacements.md expected one change for each of the 3DS library's state builders. There
are 33 of those, but the game's own code also writes words by itself in 64 more functions, so A touches 97. Most of the changes are a line
or two. The danger is forgetting one, which would show as a wrong color or a missing shape somewhere in the game.

**Recommendation: A in the game, and a reader of the words in the tests only.** The game's code keeps writing its words, which the tests
already compare with the original's. Each test that records a drawing then also reads its words and checks that our renderer was told
the same thing. A forgotten line fails a test, naming the draw and the setting. So the game holds no emulation, and B's one real advantage,
that nothing can be missed, is kept.

A also gives us what B can't: the renderer knows which model a draw belongs to. Smooth in-between frames, a picture for each eye and
replacement textures all need that. And it has been done before: albw-native draws the same game this way
(docs/albw-native-survey.md, `render/`: "no PICA200 command word is ever decoded").

**The size:** about 50 points in 9 stories (below). The first picture, the first scene's messages on the screen, comes after the first
three, about 21 points, and doesn't wait for the title or the world.

## Every place that hands something to the GPU

Counted from the ported code: every function that writes a GPU word, calls a list of them, or adds a record to the GPU's queue. The
effects still being ported (ALBW-372 to 374) and the captured pictures' fades (ALBW-390) are not in it and will add some.

| Kind | Functions | Bytes | What is known just above the words |
|---|---:|---:|---|
| the library's state builders | 33 | 15,540 | an object with every setting by name: `StateBlock`, `Combiner`, `Shader`, `FullShader`, the textures' records, `Vertex`, `Viewport` |
| fixed lists | 5 | 780 | nothing: constant words (listed below) |
| models, their pairs and shadows, the filters, the view | 30 | 18,916 | the mesh, its instance, material and `BchMaterialState`, the lights' environment and row, the matrices |
| layouts and text | 15 | 9,660 | the pane, its material, textures, corner colors and matrix; for text, the letters' quads and colors |
| effects | 9 | 5,208 | the emitter, its textures and colors, each particle's quad or matrix |
| primitives, and with them the faders' covers | 5 | 3,508 | the shape, its colors, texture and matrix |
| lists recorded earlier and played again | 7 | 3,324 | which list |
| fills and copies | 7 | 4,556 | from where, to where, how large, the format or the color |
| never called | 2 | 1,832 | docs/bch.md, "The shader holder's draws" |

<details><summary>The addresses</summary>

- **State builders:** cull 0x00561F74, blend 0x00561EB4, logic operation 0x00561FF0, a shadow's output 0x00562530, alpha test 0x00562430, stencil
  0x00561E28, depth 0x00562488, what is written 0x00562280, depth map 0x00562060, all of them 0x00561C34; the combiner 0x00563918; shaders
  0x005613D4, 0x00561600, 0x00561808, 0x003CA75C, 0x003CC61C, 0x003CB3DC, 0x003CB2EC, 0x003CD0F0, 0x00562B24, 0x00562D5C, 0x00562F64;
  textures 0x00563220, 0x005632B0, 0x00563548, 0x00563750, 0x00563710; vertices 0x00113388, 0x001132E8, 0x005630C8; viewport 0x00563A5C, scissor
  0x00563170, the screen's buffers 0x00561B30.
- **Fixed lists:** 0x003CD000, 0x003CBC1C, 0x003CD350, 0x003CBF44, 0x003CBA44.
- **Models:** 0x003CC090, 0x005683D0, 0x00568224, 0x005626C0, 0x00562978, 0x0056497C, 0x005655D0, 0x00564C14, 0x001708A0, 0x00170378,
  0x00565130, 0x00565B8C, 0x00565A10, 0x00565904, 0x003FC2F8, 0x003CBAE4, 0x00565204, 0x003CBE84, 0x00565D80, 0x00562A88, 0x00330B40, 0x003308E0,
  0x00330018, 0x00518694, 0x002C1754, 0x00171510, 0x0038789C, 0x00130C1C, 0x00131244, 0x00132A20.
- **Layouts and text:** 0x0041F3C0, 0x0041E948, 0x0041F43C, 0x004205A4, 0x0041F83C, 0x0041F970, 0x00420028, 0x00401D90, 0x004032F0, 0x004016FC,
  0x00401A98, 0x00401160, 0x00401E44, 0x004018A8, 0x00401E14.
- **Effects:** 0x003EF0F8, 0x0012E7EC, 0x003CBA0C, 0x005647D4, 0x003F0080, 0x003F3854, 0x003F6A8C, 0x003F6E1C, 0x0026EB74.
- **Primitives:** 0x00497DBC, 0x004979CC, 0x004968B4, 0x004A1828, 0x004970E8.
- **Lists played again:** 0x0054D264, 0x0012E048, 0x0012EC04, 0x002E39E8, 0x002FE918, 0x002C30E8, 0x003C1D1C.
- **Fills and copies:** a screen cleared 0x003CB5F0, copied to where it is shown 0x004964F8, captured 0x0014B610, the picture under the world
  0x003C1C74; files' data to the GPU's memory 0x003F3668, 0x003F9AA4, 0x00233F4C.

</details>

**Where a shape is really drawn.** Everything above only sets things. The word that starts a draw is written in five places in the
ported code, and once more in the model files themselves:

| What | Where |
|---|---|
| a model's whole mesh, and a shadow's shape | in the mesh's own list in the player's file, called by `0x003CC090` |
| a model's pieces that are in view | `0x00568224` |
| indexed shapes made by the game (type 2's mesh, primitives) | `0x001132E8` |
| a layout's pictures and windows | `0x00401D90` |
| text | `0x0041F43C` |
| particles | `0x003F3854`'s words, called by `0x003F6E1C` |

**Words with no object above them:**
- The five fixed lists; the constant parts of the text's list (`0x0041E948`) and of the effects' (`0x003CBA0C`); `0x003CBAE4`; the words that
  separate two views (`0x0054D264`). Each is the same every time, so each has one meaning to write down once.
- The stencil and mask words of the pairs (`0x003308E0`) and of a marked material (inside `0x001708A0`): a few settings, clear from the code.
- **The model files' own lists.** A model's materials and meshes come with their settings already written as GPU words, by the tool that made
  the file: 72 registers in the materials' lists. Any way of drawing has to read these. We already do, as a file format, once, when the file
  is loaded: `bch_material` and `bch_model` turn them into plain settings (docs/materials.md, docs/models.md). It is the same kind of work
  as reading a texture, and no words are kept for the drawing.

## A: the game's code tells the renderer

**How.** Our renderer keeps a plain "current state": blend, depth, stencil, combiner, textures, shader, its constants, vertices. Each of the
97 functions also sets its part of it. A draw takes the state as it stands. A list that is made once and called later (the state
lists, the shaders, a material's own) keeps its settings beside its words, and calling it applies them. The fills and copies and the lists
played again pass on what they already have as named fields.

- **What the renderer is given:** at each draw, a record of plain settings, with the model, pane or emitter it came from.
- **What becomes unused:** nothing in the game's code. The words are still written: the game reads back how much it has written, and the tests
  compare them.
- **What the tests keep comparing:** every word, as now, and the record against the words (below).
- **How many functions change:** 97 with a setting to pass on, 14 that fill, copy or play a list, and the readers of the model files. The game's
  logic in them doesn't change.
- **What can go wrong:** a setting forgotten or passed on wrongly. The GPU keeps every setting until it is changed, so a mistake can show
  up in a later draw, far from its cause. This is the reason for the check in the tests.

**Higher up than that?** The renderer could also be handed whole objects ("draw this mesh with this material") and work out the settings
itself. Fewer places change, but the code that chooses the settings (for models, most of the 19 KB above) would have to be written a second
time in the renderer, beside the ported code that already does it, and kept the same. Not recommended.

This is the way chosen. The record itself is docs/draw-record.md.

## B: the renderer reads the words

- **What the renderer is given:** the lists as the GPU got them. It needs a table of the registers: 72 are used by the files' materials, and a
  search of the code for register numbers finds about 130, some of them false hits.
- **What becomes unused:** nothing. **How many functions change:** none, only the GPU driver. **What the tests compare:** as now.
- **What it can't know:** which model or pane a draw is for.
- **How it differs from emulation:** it doesn't, for the part it covers. It is what the first stage of an emulator's GPU does (albs has one,
  `native/runtime/pica.c`: docs/albw-native-survey.md). It leaves out the processor, the memory's timing and the GPU's speed.

## The mix: A, checked by B in the tests

In the tests only, a small reader goes through the recorded words, keeps the registers, and at each draw compares them with the record our
renderer was given: the same blend, textures, combiner, constants, vertices. It needs no picture and no graphics card, so it runs with the
tests that exist. It holds for every drawing they already record: models, pairs, shadows, layouts, text, particles, covers. A new effect or
screen is checked the day it is ported. It lives under tests/, and merge_check fails a program that has it in it. docs/testing.md, "Drawing: what
our renderer is told, against the 3DS's own words", says how to add a new kind of drawing to it.

Reading the words once, when a list is first made, and keeping the settings was considered too. It would spare some of the 96
changes, but it is B again in the running game. Only the player's files are read that way, because there the words are the file format.

## The shaders

**What the game has** (counted in the player's US copy, 2026-12-22):

| | Count |
|---|---:|
| shader programs, all different | 21, with 69 entries |
| of them used by models: `DefaultShader` `-nl`, `-rs-nl`, `-s2-nl`, `-ss-nl` | 4, with 9 entries used |
| materials | 16,561 |
| different combiner settings, constant colors left out | 302 |
| different sets of blend, depth, stencil and cull | 45 |
| different combinations of all three (combiner, those sets, shader) | 376 |

**Vertex shaders: written by us, not translated at run time.** Translating the 3DS's shader code when the game loads would be a
recompiler, which the rule excludes. It would also need a shader compiler shipped for each system: SDL's own tool for that
(SDL_shadercross) needs SPIRV-Cross for Metal and Microsoft's dxcompiler for Direct3D 12. Written by hand they are ordinary decompiled code, a
few hundred instructions each, and the interpreter we have (docs/shader.md) gives the right answers to test them against. The first scene
needs the text's and the layouts'; models need four.

**Fragment shader: one, written by us, with the combiner's settings as numbers.** The six stages, the lighting and the alpha test become one
shader that reads its settings from a constant block. The reference for it exists and is tested (docs/combiner.md, docs/lighting.md).
302 ready-made variants would be faster, but a list of them would be a table copied out of the game's files, which can't be in the
repo. If one shader is too slow on the Pi, a few variants by kind (no lighting, fewer stages) can be built without such a list.

**What SDL's documentation says** (wiki.libsdl.org, SDL3 GPU, read 2026-12-22):

| System | API | Needs | Shader format |
|---|---|---|---|
| macOS | Metal | macOS 10.14, an Apple Silicon or Intel "Mac2" GPU | MSL or metallib |
| Windows | Direct3D 12, or Vulkan | Windows 10, feature level 11_0, resource binding tier 2 (an option allows less) | DXIL or DXBC |
| Linux | Vulkan | Vulkan 1.0 with 6 features, among them depth clamp, clip distance and cube arrays | SPIR-V |
| Raspberry Pi 5 | Vulkan (Mesa's V3DV) | the same six; Mesa's current source turns all of them on for the Pi 5's GPU | SPIR-V |

- One source in HLSL can be built into all of these ahead of time, on our machines; SDL says it prefers that to compiling while the program runs.
- **Depth and stencil:** either 24-bit or 32-bit float depth with 8 bits of stencil is promised, not both. The 3DS has 24 bits, so on some cards two
  surfaces that nearly touch may be ordered differently.
- **Blending:** every factor the 16,561 materials use exists in SDL. SDL has no factor for a constant alpha alone and no logic operations. 10
  materials have blending off and logic operation 6 instead; what they need isn't worked out. What the code itself sets is not checked.
- **Alpha test, and the 3DS's depth formula:** neither exists in SDL. Both go in the fragment shader.

**The Pi, not settled:** a Raspberry Pi 5 with Debian 12 has Mesa 23.2.1, older than the source read, and nothing there listed what its driver offers. So
whether it has all six features, and whether it is fast enough, is not checked. SDL lets a program do without depth clamp and clip distance.

## The way to a first picture

The title waits for the world to be made (docs/world-frame.md). The first scene doesn't: the program already runs it, and it is layouts
and text. So the first picture can be the first scene's messages.

| # | Story | Points | Needs |
|---:|---|---:|---|
| 1 | The renderer's base: window, screens, clears, copies, the shaders' build, a picture saved without a window | 8 | - |
| 2 | Layouts and text tell the renderer what they draw (state builders, 15 functions, fixed lists) | 8 | - |
| 3 | The first picture: one of the game's message windows, with the layouts' and text's shader, and the screens' clears and copies | 5 | 1, 2 |
| 4 | The check in the tests: the words read back and compared with what the renderer was told (its core came with story 2; done) | 2 | 2 |
| 5 | Models tell the renderer what they draw (30 functions, the files' lists) | 8 | 2, 4 |
| 6 | Models on the screen: the four vertex shaders, the combiner and the lighting, compared with the CPU renderer's picture | 8 | 1, 5 |
| 7 | Primitives, covers and captures (made, but for the captured pictures: ALBW-390) | 3 | 1, 2 |
| 8 | Particles | 3 | 6, ALBW-371 to 374 |
| 9 | The Raspberry Pi 5: what its driver has, and how fast it draws | 2 | 3, 6 |

The points are estimates from the counts above, not measurements. The first picture is stories 1 to 3 (made: docs/renderer.md); a model from a
test's recording can be drawn after story 6, before the title is reached.

**The smallest part of the world a first model needs** was not worked out.

## How this was counted

- **Functions:** a search of `src/game` for register headers, `gpu::commandSpace`, calls of lists and the queue's records, each hit then looked up
  by address in docs/ported.tsv. False hits (addresses that look like headers) were taken out by hand, so a function that writes words in a
  way the search doesn't know could be missing. The check in the tests would find it.
- **Shaders and materials:** a scratch program over the asset readers, all `.bch` files and archives in the player's copy, counts only. 7 of
  3,164 `.bch` files are of a version the reader refuses. docs/shader.md counts 66 programs and 249 entries: it seems to count each of the 15
  model programs once for each of its four entries (60 and 240), where this counts each once.
