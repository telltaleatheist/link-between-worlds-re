# Our renderer

`src/platform/gfx/renderer` draws on the graphics card through SDL3's GPU API: Metal on the Mac, Direct3D 12 on Windows, Vulkan on Linux. It has two
layers: a base that knows no game (screens, clears, copies, triangles, the window, pictures saved to a file), and on it what draws a frame the
game's code told of (docs/draw-record.md). The game's layouts, text and plain shapes are drawn; its models and particles aren't.

## The parts

- **`Renderer`** (`renderer.h`) owns the graphics device.
  - A *screen* is a color picture with depth and stencil: 8 bits each of red, green, blue and alpha, and 24-bit depth where the card has it, else
    32-bit float (the Mac's). It is made black.
  - `clear`, `draw`, `copy`, `show` and `read` add to a list of work. `show` and `read` send it, or `send` does.
  - What can't be done answers false or -1, and `problem()` says why.
- **`ScreenBuffers`** (`screen_buffers.h`) gives each of the 3DS's screen buffers a screen of ours, by its 3DS address. The game names each
  display's next picture (0x00601658), the GPU driver passes it on (`src/platform/ctr/gpu_driver.h`), and each refresh shows the top one's. The
  bottom one is kept and not shown: the game's touch screen becomes menus.
- **`FrameDrawer`** (`frame_drawer.h`) draws a told frame; "The game's drawing" below.
- **`VideoConfig`** (`video_config.h`): the `[video]` settings, in docs/config.md.

The 3DS keeps its pictures lying on their sides, 240 wide and 400 high. They stay so in our screens, and `show` stands them up. It draws as large
as fits, with black beside it.

**Nothing waits for the window.** When the window has no free picture, that one isn't shown and the game goes on: the clock alone decides how fast the
game runs (docs/clock.md).

## With no graphics card

SDL's `dummy` video driver has no graphics device, so runs with `SDL_VIDEO_DRIVER=dummy` never touch the card. `Renderer::open` then answers with
`no_graphics` set, the program says so and plays on without a picture, as before.

Anything else that goes wrong at the start is a fault of ours, such as a shader that doesn't compile. The program then stops with a message
that names it, instead of running behind a black window.

**A picture without a window:** give `open` no window, draw in a screen, `read` it and `Image::save_png`. It needs a graphics card and a real
video driver, but shows nothing. The program itself takes `--hidden` (or `--hidden-window`): it does everything it does with a window, and the window is
never seen.

## The game's drawing

The game's code tells the record what it draws, and at each wait for the screens the GPU driver hands the frame to `FrameDrawer`. It goes through
the draws, clears and copies in order, in the screens that stand for the 3DS's buffers. The wait comes after the drawing, because the game's other
threads run in it and may change what a texture's or a vertex's address holds.

- **A draw** becomes triangles, one of our shaders and SDL's settings for depth, stencil, blending, culling and the rectangle drawn in. Draws in the
  same screen are gathered and sent together.
- **Textures** are decoded once (docs/textures.md) and kept until the record says their bytes changed.
- **What can't be drawn is left out, counted and named**, never drawn wrong in silence: `report()` has it, and the program prints it when it ends.

What a graphics card does otherwise than the 3DS, and what we do about it:

| The 3DS | Ours |
|---|---|
| depth from z over w by a scale and an offset the game sets | the vertex shader works out the z that gives the same depth |
| z from -w (far) to 0 is kept, the rest cut away | cut where our depth ends, 0 and 1: the same place with the game's usual scale of -1 |
| a constant's alpha to blend a color with | a constant color of four alphas (a draw that needs the color and its alpha at once is named) |
| a pixel's place kept to a sixteenth of a pixel | the card's own, finer |
| a pixel centered just on an edge belongs to the triangle right of it or above it, with the picture on its side | right of it or below it (Metal's, Direct3D's and Vulkan's rule) |

**A texture that is switched off gives opaque black**, as far as we know. The combiner can still ask for it, and the game does: after a pane with
two textures it draws text without setting that stage again, so the text multiplies its alpha by the second texture's, which is off by then. In the
player's layouts all 72 texts that come after such a pane come after one that multiplies, the usual dialogue window's among them. They show on a
3DS, so the alpha has to be 1. The color can't be told from the game: it is mixed between two equal colors. Black is a choice. No test on real
hardware was found.

### The game's shaders

Each of the game's vertex shaders gets one of ours, written by hand and named by the fingerprint of the one it stands for (`kStandIns`).

| The game's | Draws | Ours |
|---|---|---|
| nwfont2_RectDrawerShader, `babb3763b8c00e11` | panes, windows, letters | `shaders/layout_vertex.hlsli` |
| primitive_renderer_ctr, `8788d9e1e771fc47` | plain shapes: the covers of fades | `shaders/shape_vertex.hlsli` |
| the same program's geometry shader | lines: nothing in the code ported so far draws any | none |
| the others | models, particles | none |

**The plain shapes** are a quad, a cube, spheres, circles and cylinders, whose corners the game makes at the start. A corner has a place, a place in
a picture and a share: how much of the shape's second color it has. The game draws them in the mode meant for geometry shaders though they have none.
The 3DS takes that for plain triangles, as homebrew's citro3d relies on, and so do we.

Some fades show a picture the graphics chip took of a screen itself. The copy is told, so the picture is one of our screens and is drawn with as a
texture. Ours keep an alpha for each pixel, and the 3DS's have none in RGB565 and RGB8: the pixel shader is told to count such a picture as solid.

One pixel shader serves all: the combiner with its settings as numbers (`shaders/combiner.hlsli`) and the alpha test.

The `.hlsli` files are HLSL and C++ alike, so the tests run them without a graphics card (`tests/gfx/layout_shader_tests.cpp`): the vertex
shaders beside the game's own in the interpreter (docs/shader.md) on 40,000 made-up rectangles and 40,000 corners of shapes, and the combiner
beside its reference (docs/combiner.md) on 300,000 random settings, equal to the last bit.

### How close

`tests/differential/test_first_picture.py` has the game's code make and draw three of its message windows with words of ours, and draws what it told
in three ways that share only the player's files:

1. our renderer on the graphics card;
2. a CPU reference that runs the game's own shader (`tests/gfx/frame_reference.h`);
3. the layout renderer, which draws the window's file and knows nothing of the game's drawing (docs/layout-raster.md).

| Of 96,000 pixels, on the Mac, 2026-12-23 | Largest difference, of 255 | More than 1 apart | More than 2 apart |
|---|---:|---:|---:|
| the reference and the layout renderer | 5 | 922 to 1,360 | 150 to 204 |
| ours and the reference | 5 | 903 to 1,293 | 111 to 189 |

The tests allow a largest difference of 8 and 480 pixels more than 2 apart. What is left lies along edges and in letters, where a place rounds
differently.

The second comparison is made again 20 times with every rule of every draw changed at random: depth, stencil, blending, the alpha test, culling,
wrapping, the rectangle drawn in. Most of those pictures are as close. In a few, some pixels are far off, because one step of alpha, or a sixteenth
of a pixel at an edge, puts a pixel on the other side of a rule: 521 pixels in the worst of the 60. The test allows 700, and more than 100 in only
two of a window's 20.

**The rows of hearts** are compared the same way (`picture_hearts`, and `picture_gpu_hearts` for ours): ten, eleven and twenty places. The game's
code has one heart of a kind draw the others; the layout renderer draws each by itself, so a heart in the wrong place or missing shows.
Of the 96,000 pixels 1 to 3 are more than 8 apart, where the alpha test cuts the filling heart, and 278 to 506 more than 2 (Mac, 2026-12-23; the
reference and the layout renderer).

**Fades** are compared the same way (`picture_fades`): the first window under a cover some of the way closed, almost and all of it, and in another
color than black. The reference's picture has to be the uncovered one with the cover's color over every pixel, to 1 of 255, and ours has to be the
reference's. So have a ball, a quad of two colors and a turned quad that shows part of a picture; there the ball's edge has 4 pixels that belong to
it in one and not in the other.

### What the program shows today

Its own start, up to the first function that isn't ported (`0x004C8C3C`): 182 steps, 183 frames. The picture is black but for the small loading icon
at the bottom right, which is right for that far: the game itself is still loading. What was drawn (Mac, hidden window, 2026-12-23):

| Drawn | Left out |
|---|---|
| 2,254 draws, 1,098 clears, 549 copies | nothing |

`--picture <file.png>` saves the last picture when the program ends. No message window shows, as the program doesn't get that far on its own.

## The shaders

One source for every system, in HLSL: `shaders/*.hlsl`. `tools/build_shaders.py` builds it ahead of time into `built_shaders.cpp`, which is in git:

| System | Form | Made by |
|---|---|---|
| Vulkan | SPIR-V, checked by spirv-val | dxc |
| Direct3D 12 | DXIL | dxc |
| Metal | Metal's own language, as text | dxc, then spirv-cross |

No shader compiler comes with the program and no shader of the 3DS is in it. macOS compiles the Metal text itself when the program starts: Apple's
compiler, which would do it ahead of time, isn't part of a plain Xcode.

**How long that takes** (Apple Silicon Mac under heavy load, 3 runs each, 2026-12-22): opening the renderer took 152 to 183 ms the first time and 12 to 19 ms
when macOS had the shaders kept from before. The first picture took about 0.1 s more, either way. `renderer_tests times`
measures it, and `times fresh` measures a first start.

**To change a shader:** edit the source, then `ALBW_SHADER_TOOLS=<folder> python3 tools/build_shaders.py`. The folder holds `bin/dxc`, `bin/spirv-cross` and
`bin/spirv-val`; the last build used those of LunarG's Vulkan SDK 1.4.370.0. The test `renderer_shaders_built` fails when the source was changed
and not built. A new shader also gets its row in the tool's list and in `Renderer::make_shaders`.

## Tests

`tests/differential/test_renderer.py` runs `tests/gfx/renderer_tests.cpp`; the game's drawing has the tests named above. The drawing tests make the
same picture on the CPU with the reference rasterizer (docs/cpu-render.md) and compare every pixel: blended and interpolated colors may differ by 1
of 255, clears and copies not at all. Corners are kept on a sixteenth of a pixel, since the reference rounds to that as the 3DS does and a graphics
card is finer.

The tests that use the graphics card have `gpu` in their names and are there only with `ALBW_GPU_TESTS=1`. `renderer_tests picture <file.png>` saves
the test drawing.

## Not checked

- **Windows and Linux:** not built or run there. The Vulkan shaders were run on the Mac, through SDL's `offscreen` driver, and gave the same pixels.
  The Direct3D ones have never been run.
- **What the window itself shows:** its pixels can't be read back. The tests compare the same drawing made into a screen, and Metal's own checks
  watch the window's.
- **A texture that is off, on a real 3DS:** above.
- **How fast it draws**, on the Pi above all.
