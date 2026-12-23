# The record of a draw

What the game's drawing code tells our renderer: `src/platform/gfx/record/draw_record.h`. Why it is told at all, and what else was considered, is in
docs/drawing-to-screen.md ("A: the game's code tells the renderer").

The game's functions still write their GPU commands, word for word. Beside that, each one says what it set in plain settings, and each place that
starts a draw says what is drawn and what it came from. Nothing that ships reads the words back.

The record knows the 3DS, not this game: it includes no game header, and models, layouts, text, particles, primitives, shadows, covers and filters
all fill the same one.

## How a function fills it

```cpp
tell(AlphaTest{true, Compare::Greater});          // beside the words that say the same
tell(CombinerConstant{3, {255, 255, 255, 128}});  // one stage's constant color; the rest of the stage stays
if (told)
    told->draw({Draw::Halves, indices, 6 * quads, pieces});
```

`told` is whom the game's code tells: a `Listener`, or no one, and then nothing is told. The `Recorder` is the listener that keeps it all and makes
frames of it. The game's code knows only the listener, so programs and tests that run the game without a renderer don't need the recorder at all.

Each struct is what the 3DS always sets together. A function that sets only part of the state says only that part, so the record has the same gaps
as the words. That is deliberate: a mistake in the game's own order of settings has to show in ours too.

### Set in part

What belongs together on paper isn't always written together. Each of these is a setting of its own, because somewhere the game writes it without
its neighbors, which then stay as they were. Found on 2026-12-22 by a search of the ported code for every command that names less than the four
bytes of a register (0x40 to 0x2FF), and by reading which registers of a group are written without the others.

| Set alone | What stays | Where |
|---|---|---|
| `ShadowOutput` | blend or logic (`Mixing`) | `0x00562530` |
| `AlphaTest`: on, and how it compares | what it compares with (`AlphaReference`) | `0x003CBA44` |
| `StencilTest`: on, and how it compares | `StencilValues`, `StencilOps` | `0x003CBA44`, `0x003CBA0C` (the effects) |
| `ReadDepth` and `WriteDepth` | `ReadColor`, `WriteColor` | `0x001708A0` (a mesh that leaves a mark) |
| `ReadColor` | the other three | `0x004205A4` (the text's shader) |
| `DepthOffset` | `DepthScale` | `0x0056497C`, `0x00565B8C` |
| `ShadowLookup` | `ShadowFade` | `0x004205A4` |
| `FogOn` | `FogDirection`, `FogColor`, and the combiner's buffer | `0x001708A0`, `0x00518694`, `0x003CBF44` |
| `FogOn`, `FogDirection`, then `FogColor` | the combiner's buffer, which has the bits between them | `0x00565130`, `0x0026EB74`, `0x002E39E8` |
| `CombinerBuffer` | the fog | `0x00563918`, `0x0041F970`, `0x00401160` |
| `CombinerSources` | the rest of the stage | `0x00401160` |
| `CombinerConstant` | the rest of the stage | `0x004032F0`, `0x004CF6E0`, `0x00565204` |
| `TextureImage`, `TextureSize`, `TextureFormat`, `TextureSampling` | one another | `0x0041E948`: only what differs from the last letter's sheet |
| `ColorBuffer`, `DepthBuffer` | each other; `TargetSize` is set each time | `0x00561B30`, by its flags |
| `TextureLevels` | the rest of the texture | `0x004205A4` |
| `TextureLastLevel` | the first level and the bias, which share its register | a model file's list for a texture put in a unit by an animation or by name |
| `TextureBorder` | the rest of the texture | `0x00565204` |
| `LightColors` | the rest of the light | `0x00562A88` |
| `LightPosition`, `LightSpot` | the rest of the light | `0x005655D0` (a kept list of lights), `0x003FA6B0` (the other eye's) |
| `LightAround` | the lights | `0x00565204` |
| `LightTableNext`, then `LightTableSteps` | the other tables | `0x00565A10`, `0x00565904`: which table is next, then a list of the file's with the steps |
| `LightCount` | `LightOrder` | `0x003CBC1C` |
| `InputValue` | where the inputs are read from (`Inputs`) | `0x004205A4`, `0x003CBF44` |
| `Shape`, `FirstVertex` | they are set with a shader, not at the draw | `0x003CB2EC`, `0x004205A4` |

`0x00562060` can leave a depth's offset times w: with `DepthScale::by_w` the depth is z * scale + w * offset. That is how Azahar's software renderer
has it (`sw_rasterizer.cpp`, its "W-Buffer" line, read 2026-12-22).

## Settings stay

A setting stays until it is set again: from draw to draw, into and out of a list, and from one frame to the next. Each `Drawn` holds the whole state
as it stood at that draw, so the renderer never has to look back.

`State::known` and `State::known_rows` say which parts were ever set. A new GPU's contents aren't guessed. A draw that uses a part nobody set is a
setting we forgot to pass on, and the tests can say so.

## Lists made once and called later

| The game | The record |
|---|---|
| begins to write a list | `begin_list()`: what is told from here goes in the list, not in the frame |
| ends it | `end_list(place)`: the place is the list's bytes or its 3DS address, whichever the game calls it by |
| calls it | `call(place)` |
| copies its words into the frame instead of calling it | `call(place)` too: to the GPU it is the same |
| changes words in it after it was made | the whole list told again before the call, at the same place (`begin_list` to `end_list`) |
| moves it | `move_list` |
| frees it, or its whole heap | `freed(bytes, size)` and `freed(address, size)` ("Memory that is freed") |

The model instances whose shapes the game makes (`0x00171510`) are the known case of a change: a new number of corners and new switches before every
call. `tellPass` (`model_instance2.cpp`) tells such a list whole each time.

- A call does what the GPU does. The list's settings are applied on top of what was there, its draws take the state at that point, and what it set
  stays set after it. A list holds only what was told in it, so the same list called twice can draw two different things.
- Lists can call lists. They are followed when the frame ends, in order. A list made again before that counts as it is then, as on the 3DS, where
  the GPU reads a list only when it gets there.
- Both eyes play the effects' one list. The screen and the eye are therefore a setting (`View`) made outside the list.
- **Threads.** The lists being made are kept per thread: what a thread tells goes in the list it has open itself. The game's threads run one at a
  time, but one can wait in the middle of a list and another go on, and a file's load isn't known to hold the lock the drawing holds.
- A call of a list no one told about is counted (`Frame::lists_not_told`). It is 0 when everything is passed on.

### Which lists are told

| The list | Made in | Its place |
|---|---|---|
| a layer recorded once | `render_singleton.cpp`, `gpu_memory.cpp` | where it starts in its block |
| the start-up's fixed settings: depth, masks, state, a shader's own | `render_singleton.cpp`, `shader_holder.cpp`, `holder_2c3034.cpp`, `app_framework.cpp`, `object_0070b800.cpp` | its bytes, or the address in the GPU's memory it was copied to |
| a view's target and size | `viewport.cpp` | its address in the GPU's memory, or in the heap when that memory was full |
| a model file's shaders, and its materials' textures when the game writes them again | `bch_file.cpp` | the address the game calls it by: in the GPU's memory when the file's lists were copied there |
| a material's lights, kept from the first mesh that has it | `mesh_lights.cpp` | its 3DS address; its bytes when it is too long for the room it has |
| where each light is for the left eye and for the right | `light_buffers.cpp` | where it starts in its block |
| a view's own picture: the picture drawn into, and the picture as a texture | `holder_2c3034.cpp` | their bytes |
| a model file's own ("The lists in the model files") | the tool that made the file; told in `bch_file.cpp` | the address the game calls it by |
| a texture file's (`.ctpk`) | `render_mgr.cpp` | its 3DS address |
| the shape renderer's shaders and its shapes' vertices | `primitive_renderer.cpp` | their bytes |

A list whose words aren't all told is let go when it ends (`tell_list_dropped`), with any list there was at its place, so a call of it counts in
`lists_not_told` instead of passing for whole: the effects' states (`effect_renderer.cpp`), and the list of a model that is changed before every call,
until its first call tells it whole (`model_instance2.cpp`).

### The lists in the model files

A model file (`.bch`) has GPU lists of its own, written by the tool that made it: how each material's surface is drawn, where each mesh's vertices
are, which corners each group draws, and the steps of the lighting tables. The file says none of that anywhere else, so here, and only here, GPU
words are read: as a part of a file format, once, when the game takes the file in. `src/platform/assets/bch_lists.h` is the one reader. The viewer's
readers (docs/materials.md, docs/models.md) go through it too.

- **When.** The loader (`setUpBch`, `0x003FCCF8`) has the file read into plain settings the first time and keeps them with the prepared file. It
  then tells every list at the address the game calls it by, and where the bytes of its vertices, corners and textures are (`BchResource::tellData_`). When a file is taken out of the GPU's memory (`0x0023387C`) its parts have new
  addresses: the same settings are told again with those, and no word is read a second time.
- **Where.** The lists' place is the 3DS address of the commands' part, in main memory or the GPU's. Vertices and indices are told by the address
  their part has for the GPU. What was told of the old place is forgotten when that memory is handed out again, like any other list's.
- **Only what is known.** For each kind of list the reader has the registers such a list writes, with which of their bytes and bits
  (`kSurface` and the tables beside it). A list with anything else isn't told, so a call of it counts in `lists_not_told`; `places_of`
  (src/platform/gfx/record/file_lists.h) says which and why.

| A list of | Tells |
|---|---|
| a material's settings | `Cull`, the combiner whole, `ShadowOutput` off, `Mixing`, `BlendRule`, `LogicOp` and `BlendColor` where the file has them, the alpha, stencil and depth tests, what is read and written, rows (from 11 on, the material's own) |
| a material's textures | `TextureUse`, and for each unit how its texture is repeated and which format it has. The file has no picture and no size there: the game writes the list again (`0x003FC354`) once the textures are found by name, and tells it then |
| a texture, once for each of the three units | `TextureSize`, `TextureLastLevel`, `TextureImage`, `TextureFormat`: another picture in the unit, looked up as the one before was |
| a mesh's opening | `Inputs`, `InputValue` for each that is the same for every vertex, rows 6 to 8 |
| a mesh's closing | `Inputs` with only the ones left that are the same for every vertex, and their values set to 0 |
| a mesh's group | `Switches`, and the `Draw` |
| a lighting table | `LightTableSteps`: for the table that `LightTableNext` said before the call |

- **A file's `Draw` doesn't say whose it is.** Many instances play the same list, so its one piece has no `Source`.
- **A closing sets values for places past the mesh's own inputs too.** The words number them by place, which stands for no input then. They are not
  told: every opening gives all the values its mesh reads.
- **What the player's files have** (counted on 2026-12-23 with `file_lists_tests dump`, every version 0x21 file in the dump, 3,136 of them): 16,496
  lists of materials' settings and as many of materials' textures, 17,035 openings and as many closings, 8,781 groups, 998 lighting tables and
  46,077 of textures (three for each of 15,359). All are told. The 28 files of version 0x20 are refused by the game's loader.

### Memory that is freed

A list, a drawn object and the bytes of a texture are known by where they are. When the memory is given back, what comes to lie there is something
else, and nothing may be taken for what was there before. No owner has to say so: the memory itself does, by its range.

- **The game's heaps** (`src/game/sead/heap.cpp`): every block whose host memory goes back, one alone, all of an emptied heap's or all of a
  destroyed one's, where no destructor runs. Both its bytes and its 3DS addresses are told. A block cut shorter tells the addresses it loses, or all
  of it when it is cut from its front.
- **The GPU's memory** (`src/game/graphics/gx_allocator.cpp`) is never freed. Its cursor is put back, so its addresses are told as they are given
  out.

`freed` forgets the lists, the objects' numbers and the bytes in the range. A list called there afterwards counts in `lists_not_told`, `bytes()`
answers null, and `take_changed()` names the range, so that a texture made from it is let go too.

**What this doesn't see:** a list written over another in memory that stays the owner's, by code that tells nothing. Such code names the place
itself (`tell_list_dropped`), as the effects' states and the changing models do.

## Models

A mesh is drawn by a chain of lists and of words written on the spot (`MeshDraw::draw`, src/game/graphics/mesh_draw.cpp and the files beside it). The
file's lists are told once, when the file is loaded. What the game writes between them is told where it is written.

| Step | Told on the spot | Told in a list |
|---|---|---|
| the material's shader and settings (`mesh_material.cpp`) | the rows its texture coordinates start from | the shader, the material's settings |
| the fog of the material's place | `FogOn`, `FogDirection`, `FogColor`, and `FogTable` when it is another place's than the last mesh's | |
| its lighting tables | `LightTableNext` before each, `LightingInputs` after them | `LightTableSteps` |
| its lights (`mesh_lights.cpp`) | where each light is and which way it looks, when a kept list is called again | the rest, kept with the material's state |
| its colors (`mesh_uniforms.cpp`) | the combiner's constants, blend color, borders, texture matrices, the light around | |
| its textures | | the material's own, or the one an animation has put there |
| what marks it in the stencil, and an instance's own colors | `StencilTest` and the rest, `CombinerConstant` | |
| where it is (`mesh_draw.cpp`) | the matrices, as rows | |
| what is drawn | whose it is; with culling, `Switches` and a `Draw` for each run of triangles seen | the mesh's opening, its groups with their `Draw`, its closing |

- **Whose a draw is.** A file's list draws for every instance of the model, so its `Draw` can't say. `Whose` is a setting for that: the model's
  instance, the mesh, and the rows its place is in, told before the lists are called. A draw whose piece names no source takes the one told last.
  `drawMeshes` takes it back after the last mesh.
- **Meshes with culling** don't call their groups' lists. The game writes the runs of triangles that can be seen, one draw each.
- **See-through models** (`mesh_pairs.cpp`) are drawn twice, first into the depth alone, so that only what is in front shows. The second drawing calls
  the list that keeps what lies at the same depth, sets the blend color to how solid the model is, and turns the alpha test off for one with holes.
- **Shadows** (`shadow.cpp`) are `ModelShadow`, and turn the fog off.
- **The lights' kept lists.** A material's lights are written into a list once and called again while nothing of them changes. Where the lights are
  can change every frame, so that is written after each call. For the second eye there is a list of its own with only that (`0x003FA6B0`).
- **The fog's table** goes with its numbers: `LightBuffers::fogs` has each place's steps, given by `writeEnvironment` (`0x00564B90`, fog.cpp), which
  makes the table's words. A place with none tells no table, and then the test fails.
- **Memory.** A setting is 456 bytes, and a surface's list has about 45 of them. They are kept for as long as the file is loaded.

## Layouts and text

The drawers copy most of their words whole, from tables and from words the file's materials were turned into. They tell the same thing from what
those words were made of: the material's colors, its combiner's mode, its blend, the font's sheet (`src/game/graphics/drawer_told.h` and the drawers
beside it).

- **The pieces.** One draw gathers the rectangles of many panes, or the letters of a text. Each pane's rectangle and each letter is a piece of its
  own, whose object is the pane or the text. A window's rectangles are its parts, in the order the game draws them.
- **A letter's part is its place in the text**, not its place among the letters drawn: a space draws nothing but still counts, so the letters after
  it keep their number.
- **A pane or a text made where another one was is a new one.** Both forget the number at the moment they are made.
- **An address of 0 for a texture** is how the game draws with one that isn't loaded. It is told as it is, and there are no bytes for it.

## The order of clears and copies

Settings, draws and calls are commands. On the 3DS they are only bytes until the game closes them into a piece (`splitList` and `endList`,
src/game/graphics/gpu_memory.cpp), and the GPU works through pieces, clears and copies in the order they were closed or asked for. So a clear asked
for with commands still open goes ahead of them. `RenderSingleton::drawLayer1` has one: `clearLastScreen(2, false)` closes nothing, and the view's
settings written just before come after the clear. There is no draw among them, so nothing shows of it today.

The record follows the rule. What was told since the last `close()` waits, and a fill or a copy goes in front of it. `close()` is told in the one
place that closes a piece (`closeCommands`) and where the game jumps to another list (`appendJump`). The same holds inside a list. What is still
open at the end of a frame belongs to the next.

The game's own clears (`0x003CB5F0`) and its copy of a finished picture to a display's buffer (`0x004964F8`) are told where they are asked for. The
tests compare each with the record the GPU's driver is given of it (`picturesTold`, tests/objects/told_ops.h).

**Copies.** `Copy` is a picture with formats. `ByteCopy` is plain bytes, with or without gaps between the lines: the picture laid under the world
(`0x003C1C74`).

A screen taken into a wider picture (`0x005FF064`) is told as a `Copy` though the GPU is given bytes: the first pixels of one are the first of the
other, and what is over of the wider one stays as it was. Every copy of a picture by `0x005FF018` is told in that function.

A file's data copied to the GPU's memory (`0x00233F4C`, `0x003F3668`, `0x003F9AA4`) isn't one of these. It is done once at the load and draws
nothing. It is told with `changed`: the address it was copied to stands for the bytes it was copied from.

## Where a draw came from

A draw has one or more **pieces**: some of its vertices, and their `Source`. Most draws have one. Layouts have several, because the game gathers the
rectangles of many panes and draws them at once, and particles do the same with up to eight.

| Kind | `object` | `part` |
|---|---|---|
| `Model`, `ModelShadow` | the model's instance | the mesh |
| `Pane` | the pane | which of its rectangles (a window has several) |
| `Pane`, a picture of parts drawn together | the part it is in, the first's too | the pane's number in the part, as the walk counts |
| `Text` | the text box | the letter's place in the text |
| `Particle` | the emitter | the particle's own number |
| `Primitive`, `Cover`, `Filter` | what asks for it, or 0 | which of its shapes |

Parts drawn together (docs/startup-world.md) change which of them is first as hearts fill and empty. Named by its part, a heart's picture is the same
piece whichever draws it.

**The number stays the same from frame to frame.** `Recorder::object` gives a number the first time it is asked about an object, and the same one
until `forget_object`, which the object's end calls. A number is never given again, so a new pane at an old pane's address isn't taken for it. A
particle's place in the emitter's memory is used again when it dies, so its `part` is counted up for each new one.

**In-between pictures.** To draw between two steps, the renderer finds the same piece in the frame before: the same view (screen, eye, layer), the
same source, and the same `Piece::repeat`, for a mesh that is drawn in several parts or twice. `repeat` is counted for each piece by its own source,
so it doesn't matter which other panes were gathered in the same draw. It then mixes the rows that say where the piece is (`moving_first`,
`moving_count`), and the camera's (in `View`). The rows are named by each piece because a pane's matrix may be in other rows in the next frame. A
piece with no match is drawn as it is, and so is one that was put somewhere else at once (`jumped`).

This is only what in-between pictures need from the record. They are an upgrade, off by default, and aren't made yet.

## What the record holds and what it doesn't

- **Numbers** are as the game gave them: 32-bit floats, colors of 8 bits, a light's in the lights' own small formats (docs/lighting.md).
- **The shader's rows are numbered**, as the shader's source numbers them. They are the shader's inputs, like a vertex's, and can't be named
  instead: a layout's vertices say by number in which rows their pane's matrix is.
- **Shaders** are named by program and number. Ours stand in for them; the 3DS's code isn't in the record. The files give their programs no name
  that is the same everywhere, and many files hold a copy of the same one. So a program's name is a fingerprint: 16 hexadecimal digits made from its
  code and its outputs (`tellShader`, src/game/sdk/gr_shader.cpp). Two copies have the same name wherever they are.
- **Vertices, indices and textures** are named by the address where the 3DS's GPU finds them, since that is all the game's code has where it sets
  them. `Recorder::bytes` gives our bytes for an address. `changed` says which they are: it is told where the game flushes its data cache, which it
  has to do before the GPU can read anything, and that also says what has to be read again. The bytes are read after `end_frame` and before the game
  goes on, since the 3DS's GPU reads them only then.
- **Screen buffers** are named the same way, and have no bytes of ours. An address is a name and is never read through.
- **Fills and copies** take their turn among the draws.
- **Left out:** the early depth test, the extra clipping plane, the fourth texture unit (made-up textures) and the gas effects. The game's list for
  shaders (`0x003CBF44`) turns the first two off, and no function that sets the others is known; whether a model's file does is not checked. The
  test below would show it.

## What the test needs

A test (docs/drawing-to-screen.md, "The mix") goes through the words of a list, keeps the registers, and compares them with the record at each draw.
It is the only code that knows both. What it takes from the record:

| It compares | With |
|---|---|
| how many draws, fills and copies, and in what order | `Frame::events` |
| every register at a draw | `Drawn::state`, turned into what the register would hold: the test does the turning, 24-bit floats included |
| a register that was set and a setting that wasn't, or the other way round | `State::known`, `known_rows` |
| addresses of vertices, indices, textures and screens | the same addresses |
| tables of the lights and the fog | `State::light_table`, `fog_table`: values and steps apart |
| the shader's start and outputs | `Shader`: the same one told has to be the same each time. Which one it is isn't in the words |

The reader is `tests/gfx/words_check.h`. The library's builders and the fixed lists are compared this way on made-up settings
(`tests/gfx/told_tests.cpp`), one after another on the same registers, so what one leaves alone has to stay in the record too. A register that was
written with nothing told about it is a failure, unless the reader lists it as left out or as following from the shader. So is a register, or a
setting told, that the reader doesn't know at all, whatever its value. `record_told_caught` is the reader's own test: each setting left out, left
over from the one before, and each of its numbers changed, one thing at a time, has to be seen. It covers every setting the words have. `View` and `Whose`
are in no word.

**The lists in the model files** are compared with their own words apart from the reader that tells them: `tests/gfx/file_words.h` does a file's
relocations by itself. `file_lists_dump` does it for every list of every model file in the player's dump, `file_lists_refused` for made-up files with
one thing no such list is known to have, and `checkLists` below for the files the game's own loader has put in memory. A closing is compared after its
opening, and a lighting table after a word that chooses one.

What a draw came from isn't in the words. The tests of the functions that say it check it with expectations written by hand, and those of the meshes
and shadows look it up (`ToldCheck::whose`): the instance and the mesh drawn, and the rows its matrix is in.

**The whole of what the interface draws** is compared too, wherever a test already runs it (`tests/objects/told_ops.h`): the layouts, windows and
text of the player's own files, the text boxes, and the top screen's interface as the frame draws it. A case that differs has `;told:` and the first
difference in its answer, so it fails against the original's answer like any other. Each of these also looks up every texture and vertex address of
its draws, and expects the bytes of ours that are there on the 3DS.

**The models** are compared the same way, in every test that draws one: single meshes and materials, lights, pairs, shadows, a whole layer of the world,
a view's own picture, and the battle's and the crack's pictures.

- `CursorCheck` is for meshes written at a cursor, `BlockCheck` for what goes into the GPU's block. Both read the called lists too, the files' and the
  ones in the GPU's memory.
- Meshes with different vertices follow one another in one list. A constant left over from the mesh before, which no input of this one reads, isn't
  compared (`compare_unread`).
- The tests' own things write registers under 0x40 where they are drawn, so that the order shows. The check passes those over (`kMarks`).
- Some cases need states no file can have, such as a mark's numbers with bits in the wrong place. After `mdmadeup 1` the words are still compared with
  the original's, and not with what was told, which has no way to say such a thing.
- Where a test needs to see which list is called, `standIn` puts one of its own there. It sets the blend color to its own address, in its words and
  in what is told, so another list called in its place shows.

**Every list told in a run** can be compared with its own words (`checkLists`): called alone on a GPU no one has set, it has to leave the same
registers behind as its words do. `startup_lists_told` does so for the lists of the start-up, the first scene, model and texture files, and says by
hand what the calls should leave set.

Two things in the words have no setting. The reader leaves out the word a list ends with (register 0x10), and bit 0 of the textures' registers 0x83,
0x93 and 0x9B, whose meaning isn't known.
