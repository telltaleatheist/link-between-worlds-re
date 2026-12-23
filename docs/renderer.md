# Our renderer's base

`src/platform/gfx/renderer` draws on the graphics card through SDL3's GPU API: Metal on the Mac, Direct3D 12 on Windows, Vulkan on Linux. It
holds what any way of drawing the game needs (docs/drawing-to-screen.md, story 1): the screens, clears, copies, plain triangles, the window, and
pictures saved to a file. The game's own drawing doesn't reach it yet, so the window is black. Nothing in it knows the game: it speaks of
3DS-sized screens, triangles and textures only.

## The parts

- **`Renderer`** (`renderer.h`) owns the graphics device.
  - A *screen* is a color picture with depth and stencil: 8 bits each of red, green, blue and alpha, and 24-bit depth where the card has it, else
    32-bit float (the Mac's). It is made black.
  - `clear`, `draw`, `copy`, `show` and `read` add to a list of work. `show` and `read` send it, or `send` does.
  - What can't be done answers false or -1, and `problem()` says why.
- **`ScreenBuffers`** (`screen_buffers.h`) gives each of the 3DS's screen buffers a screen of ours, by its 3DS address. The game names each
  display's next picture (0x00601658), the GPU driver passes it on (`src/platform/ctr/gpu_driver.h`), and each refresh shows the top one's. The
  bottom one is kept and not shown: the game's touch screen becomes menus.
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
video driver, but shows nothing. The program itself takes `--hidden-window`: it does everything it does with a window, and the window is
never seen.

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

`tests/differential/test_renderer.py` runs `tests/gfx/renderer_tests.cpp`. The drawing tests make the same picture on the CPU with the reference
rasterizer (docs/cpu-render.md) and compare every pixel: blended and interpolated colors may differ by 1 of 255, clears and copies not at all.
Corners are kept on a sixteenth of a pixel, since the reference rounds to that as the 3DS does and a graphics card is finer.

The tests that use the graphics card are there only with `ALBW_GPU_TESTS=1`. `renderer_tests picture <file.png>` saves the test drawing.

## Not checked

- **Windows and Linux:** not built or run there. The Vulkan shaders were run on the Mac, through SDL's `offscreen` driver, and gave the same pixels. The
  Direct3D ones have never been run.
- **What the window itself shows:** its pixels can't be read back. The tests compare the same drawing made into a screen, and Metal's own checks
  watch the window's.
- **The colors' order and the depth formula of the 3DS:** they come with the game's drawing.
