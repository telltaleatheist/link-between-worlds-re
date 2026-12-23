// A CPU renderer for the game's layouts (BFLYT pages): the picture, window and text panes of a page, drawn into an RGBA image the
// way the game's layout library has the PICA200 draw them, from the player's own files. No GPU, no window, no sound: a pure function
// from a layout (posed by layout_anim if wanted), its textures, font and messages to pixels. docs/layout-raster.md has every rule,
// its source and the places the sources disagree.
//
// What it follows:
//   * The geometry is layout.h's (the origin bits, parts, overrides) with the rotation about z added: a pane's matrix is its
//     parent's times translate, rotate (degrees, counterclockwise with y up) and scale; its rectangle sits at its anchor.
//   * A picture is two triangles (top left, bottom left, top right and bottom left, bottom right, top right), corner colors and
//     texture coordinates interpolated linearly, the pane's alpha (and its parents', where inherited) multiplied into the alpha.
//   * A material runs the PICA200 combiner of albw_gfx (combiner.h) with the stage templates the game copies for layouts (read from
//     the game's code by albw-native's sdk/lyt.c, GPL-2.0-or-later, credit spacestate1; the arithmetic is ours): up to three
//     textures into the combiner buffer, then white, the black-to-white mix and the vertex color. The material's alpha test and
//     blend mode are the game's tables; with none, source alpha over.
//   * A window is its content and frames; a text box is the font's glyphs scaled to the box's font size.
//   * The sampler is the PICA200's as far as the texture reference says: clamp, repeat or mirror, nearest or bilinear.
// Everything it cannot draw it counts in RasterReport and leaves out, never guesses silently.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../assets/font.h"
#include "../assets/layout.h"

namespace albw_ui {

// A decoded layout texture: RGBA8, row 0 the top, as albw_gfx::decode gives it.
struct RasterTexture {
    uint32_t width = 0, height = 0;                  // as stored
    uint32_t visible_width = 0, visible_height = 0;  // the part texture coordinates 0 to 1 span (the top left of the stored image)
    bool alpha_only = false;                         // an A8 or A4 image: the material's colors come from its constants, not the image
    std::vector<uint8_t> rgba;                       // width * height * 4
};

struct RasterFont {
    albw_assets::Font font;
    std::vector<RasterTexture> sheets;               // glyph sheets, decoded
};

// Where the renderer asks for what a layout names. Each may be empty: the pane that needs it is counted as skipped.
struct RasterResources {
    std::function<const RasterTexture*(const std::string& name)> texture;      // by the layout's name ("Gm_Foo.bflim")
    std::function<const RasterFont*(const std::string& name)> font;            // by the layout's font name
    std::function<bool(const std::string& label, std::string* text)> message;  // a text box's message by its label (UTF-8)
    // The same with where the box is: the name of the layout holding it (a part's own layout when it is inside one), and the names of the parts
    // around it, outermost first, joined by '_' (empty at the page's own level). When set it is used instead of `message`.
    std::function<bool(const std::string& layout, const std::string& parts, const std::string& label, std::string* text)> message_for;
    // The message project's color list (docs/messages.md, "Colors"). A color mark in a message's text (message_text.h: kMsgColorBase + n) draws the glyphs after
    // it in the n-th color, its red, green and blue taking the place of the box's top and bottom colors (the box's alpha is kept), until the end mark; a number
    // past the list's end draws in the box's own color. The marks themselves take no room. Empty: the marks are skipped and the box's color is used.
    std::vector<albw_assets::LayoutRgba> message_colors;
};

struct RasterImage {
    uint32_t width = 0, height = 0;
    std::vector<uint8_t> rgba;                       // row 0 the top, straight (not premultiplied) alpha
    const uint8_t* at(uint32_t x, uint32_t y) const { return &rgba[((size_t)y * width + x) * 4]; }
    uint8_t* at(uint32_t x, uint32_t y) { return &rgba[((size_t)y * width + x) * 4]; }
};

enum class Upscale { Nearest, Bilinear };

struct RasterOptions {
    int scale = 1;                                   // output pixels per layout pixel (1 to 8)
    // false: draw at 1 x with one sample a pixel and enlarge the finished image by `upscale`; true: draw at `scale` x (one sample per
    // output pixel), so edges and glyphs are as fine as the output.
    bool draw_at_scale = false;
    Upscale upscale = Upscale::Nearest;
    uint32_t clear_rgba = 0;                         // r in bits 0-7, g, b, a in bits 24-31 (0: transparent black)
    bool draw_text = true;
    double distance = 0;                             // the eye's from the screen, in layout pixels: a pane's z then makes it larger or smaller (0: it does not)
};

struct RasterReport {
    int panes_drawn = 0;            // pictures, windows and text boxes that put a rectangle down (the three counts below, added)
    int pictures = 0, windows = 0, texts = 0;
    int rects_drawn = 0;            // rectangles drawn: a picture is one, a window its content and each frame piece, a glyph is not counted
    int hidden = 0;                 // panes that are hidden, or whose alpha is 0 (and their children)
    int skipped_missing_texture = 0;      // a texture the resources do not give
    int skipped_missing_font = 0;
    int skipped_unsupported = 0;          // a material feature not drawn (indirect, projection, a logic operation, ...)
    int text_from_message = 0;            // text boxes whose text came from the message callbacks
    int text_default = 0;                 // text boxes that drew the layout's own default text (no message found)
    int text_no_message = 0;              // a text box with no message and no default text
    int text_empty = 0;                   // a text box whose message (or default text) is empty: the game fills it in as it plays
    int text_glyphs = 0, text_missing_glyphs = 0;    // glyphs drawn; glyphs the font lacks (drawn as its replacement glyph)
    int rotated_x_or_y = 0;               // panes rotated about x or y (not drawn rotated)
    int parts_missing = 0;
    int pixels_written = 0;
    std::vector<std::string> notes;       // short reasons, one per skipped pane (capped)
};

// Draws `top` (its panes' state as the caller has posed them) with its parts resolved through `resolve`. False when the layout cannot
// be drawn at all (a size that is not 1 to 4096 pixels).
bool render_layout(const albw_assets::Layout& top, const albw_assets::LayoutResolver& resolve, const RasterResources& res,
                   const RasterOptions& opt, RasterImage* out, RasterReport* report = nullptr);

// Builds a RasterTexture from a BFLIM file (lim.h and the texture decoder). Every image in the dump is stored turned a quarter: its
// stored width and height are swapped, and the imag flag byte says which way: bit 2 (all formats but ETC1) shows pixel (x, y) as the
// stored pixel (stored width - 1 - y, x), checked on the dungeon map pieces, which tile only that way, and on the game's numerals and
// title picture; bit 3 (ETC1 and ETC1A4) as the stored pixel (y, x), a transpose, checked on a character's picture, whose smoke trails
// below, and on the game's numerals, which read mirrored with the earlier (y, stored height - 1 - x) (docs/layout-raster.md). False when the file is bad.
bool raster_texture_from_bflim(const uint8_t* data, size_t n, RasterTexture* out);

// Builds a RasterFont from a BFFNT file: the font and every glyph sheet decoded (the sheets are alpha images; see RasterTexture).
bool raster_font_from_bffnt(const uint8_t* data, size_t n, RasterFont* out);

// The texture coordinates of the four corners (top left, top right, bottom left, bottom right) of one window frame piece, the way the
// game's rect shader works them out in its "fit" mode (docs/layout-raster.md): `flags` are the piece's draw flag word (the tables in
// layout_raster.cpp), w x h the piece's size, tw x th the frame texture's size; out[k] = (u, v) with v counted from the top, before
// the material's own transform. The shader itself is what the tests compare it with.
void window_fit_uv(uint32_t flags, double w, double h, double tw, double th, double out[4][2]);

// Enlarges an image by an integer factor.
RasterImage upscale_image(const RasterImage& in, int factor, Upscale how);

}  // namespace albw_ui
