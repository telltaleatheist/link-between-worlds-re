// The font code's text drawer (NintendoWare's font RectDrawer, as its shader's name says; docs/text.md): the GPU
// commands that draw a display string buffer's characters, built once per text into the buffer's own command list. Each
// character is two uniform rows of its glyph's corners in its sheet and its quad's size and place, and one vertex
// naming those rows and its colors' row; the vertices go out 23 at a time. The binary has no type names; these are
// ours.
#ifndef ALBW_GAME_GRAPHICS_FONT_DRAWER_H
#define ALBW_GAME_GRAPHICS_FONT_DRAWER_H

#include <cstdint>
#include <vector>

#include "game/graphics/font_rect_drawer.h"
#include "game/graphics/font_text_draw.h"
#include "game/graphics/text_writer.h"
#include "platform/gfx/record/draw_record.h"

namespace nw {
namespace lyt {
class Layout;
class Material;
class Picture;
class Window;
class TextBox;
struct TexCoordAry;
}
}

namespace albw {

struct Object70B800Matrices;
class PartsBatch;

// The font code's drawer (0x61C bytes; 0x00420110, vtable 0x006F097C): a rectangle drawer of F1's kind at +4 (its
// constructor 0x003FE044 inlined) and the batch the text commands are built in after it. Slots +0x18 and +0x1C are
// the same functions in all three of its classes' vtables (0x006F0994, 0x006F0020, 0x006EE428), so they are plain
// member functions here.
struct FontDrawerBase {
    static constexpr uint32_t kVertices = 23;    // the batch's room (+0x88)
    static constexpr uint32_t kUniforms = 64;    // registers 0x20 to 0x5F (+0x1F8)
    static constexpr uint32_t kTexRows = 32;     // of them, from which the other 32 start

    FontDrawerBase() = default;   // 0x00420110

    // Slot +0x18 (0x0041F270): `buffer`'s commands built (0x0041E948) into its command list, its shadow settings
    // kept when given; `flags` its +0x41.
    void buildTextCommands(const nw::font::CharWriter* writer, const nw::font::ShadowParams* shadow, uint8_t flags);
    // Slot +0x1C (0x0041E948): the commands drawing `buffer`'s characters written from `out`; the end.
    uint32_t* buildCommands(uint32_t* out, nw::font::DispStringBuffer* buffer);
    // 0x0041F43C: the batch's vertices and the uniform rows written since the last flush, then the draw, from `out`.
    uint32_t* flush(uint32_t* out);
    // 0x0041F3C0: `count` uniform rows from `rows` loaded into the shader's float registers from `index`.
    uint32_t* loadUniforms(uint32_t* out, const float (*rows)[4], uint32_t index, uint32_t count);
    // 0x0041E840: the two colors at `colors` (eight bytes) put in the next two color rows, over 255.
    void setColors(const uint8_t* colors);
    // The batch's next vertex: the base with its deltas (0x0041F5E4's body, inlined in 0x0041E948).
    void appendVertex();
    // Ours: the draw of the `quads` rectangles gathered told to our renderer, each with what it came from.
    void tellDraw(uint32_t quads);

    font::RectDrawer rect;                    // +0x04 (its +0x24 is not written)
    // +0x30, the rectangle drawer's +0x2C: the batch's vertices (a picture's rectangle is one)
    uint8_t& vertexCount() { return rect.setUpDone; }
    uint8_t vertexCount() const { return rect.setUpDone; }
    // The next of the first 32 rows: a text's colors, from 7, and a picture's matrix (3 rows) and corner colors (4).
    uint8_t colorRow = 0;                     // +0x31
    uint8_t colorRowFlushed = 0;              // +0x32: the first not yet loaded
    // The next of the other 32: a text's characters, and a picture's texture coordinates, size and corner.
    uint8_t texRow = 0;                       // +0x33
    uint8_t texRowFlushed = 0;                // +0x34
    uint8_t m35 = 0;                          // +0x35
    float m38[16] = {};                       // +0x38: the projection it was last begun with
    float m78[4] = {};                        // +0x78: written by 0x0041E7C4 only
    bool m78Written = false;                  // ours
    bool rectTaken = false;                   // ours: +0x04 to +0x2D written by 0x0041E7C4
    float vertices[kVertices][4] = {};        // +0x88
    // +0x1F8: registers 0x20 on. The first 32 rows are a text's colors (from 0x27) and a picture's matrices and corner
    // colors; the other 32, from 0x40, its characters and a picture's texture rows.
    float uniforms[kUniforms][4] = {};
    uint8_t deltas[4] = {};                   // +0x5F8
    float m5FC[4] = {};                       // +0x5FC: the next vertex's base; 0.0 (0x00420188)
    CommandCalls calls;                       // +0x60C
    bool uniformsWritten[kUniforms] = {};     // ours: the rows written, for the test's image
    bool verticesWritten[kVertices] = {};     // ours
    bool commandsBuilt = false;               // ours: 0x0041E948 has run, so +0x5F8 is written
    // Ours: the end of the command list being written, past which a write stops the port (FIX (A)); the original
    // writes on.
    const uint32_t* commandEnd = nullptr;
    // Ours: what the next rectangle is of, and what those waiting are of, for our renderer.
    albw_gfx::record::Source from;
    std::vector<albw_gfx::record::Piece> pieces;
};

// 0x00403FCC (vtable 0x006F0008).
struct FontDrawer : FontDrawerBase {
    FontDrawer() = default;

    // 0x00400A64: the rectangle drawer `src` taken (0x0041E7C4), then the words and bytes after the base set and the
    // table at 0x006A858C copied to +0x634.
    void initialize(const font::RectDrawer& src);
    // 0x0041E7C4: when this one's drawer is not built, `src`'s block, command buffers, vertex address and built flag
    // taken, +0x29 set; then the four floats at +0x78 cleared.
    void setRectDrawer(const font::RectDrawer& src);

    // The drawing (src/game/layout/drawer.cpp): each writes GPU commands at `commands` and gives where the next go.
    // Slot +0x20 (0x00403F7C): the drawer's commands and, without option 1, the draw info's projection; the draw info
    // takes this drawer.
    uint32_t* begin(uint32_t* commands, Object70B800Matrices& info, uint32_t options);
    // 0x00403F18: slot +0x10, then the draw info's drawer and layout cleared.
    uint32_t* end(uint32_t* commands, Object70B800Matrices& info, uint32_t options);
    // Slots +0x0C (0x00420028) and +0x10 (0x0041FFA0), without option 1 the shader's load and draw state, and its tail.
    uint32_t* beginCommands(uint32_t* commands, uint32_t options);
    uint32_t* endCommands(uint32_t* commands, uint32_t options);
    uint32_t* setProjection(uint32_t* commands, const float projection[16]);   // 0x0041F734

    // Slot +0x2C (0x00400AB4): a picture's settings sent where they change, its rectangle added to those waiting.
    uint32_t* picture(uint32_t* commands, nw::lyt::Picture& p, Object70B800Matrices& info);
    // 0x005036A0: every pane of `parts`' first, its pictures once for each of the parts. 0x00503388: one of those, pane number `pane`.
    uint32_t* batch(uint32_t* commands, PartsBatch* parts, Object70B800Matrices& info);
    uint32_t* pictureOfEach(uint32_t* commands, nw::lyt::Picture& p, const PartsBatch& parts, uint32_t pane, Object70B800Matrices& info);
    // Slot +0x30 (0x00400748): a window's frames and content, the same way (src/game/layout/drawer_window.cpp).
    uint32_t* window(uint32_t* commands, nw::lyt::Window& w, Object70B800Matrices& info);
    // Slot +0x28 (0x00400C80): a text box's text drawn, the rectangles waiting sent first.
    uint32_t* text(uint32_t* commands, nw::lyt::TextBox& box);
    // 0x00401E14: the texture units' registers sent before forgotten; with `start`, the state a drawer starts from sent
    // (0x0041F7EC).
    uint32_t* forgetTextures(uint32_t* commands, bool start);
    // 0x004030E4: the rectangles waiting sent when there is no room for `quads` more or for that many rows.
    uint32_t* reserve(uint32_t* commands, uint32_t quads, uint32_t matrices, uint32_t textures, bool again);
    uint32_t* drawWaiting(uint32_t* commands);   // 0x00401D90
    uint32_t* drawIfWaiting(uint32_t* commands);   // 0x004010C8: the same, when any wait
    // 0x00401498: a rectangle's corner colors as four rows, or, all white or none given, its alpha alone.
    void cornerColors(const uint32_t* colors, uint8_t alpha);

    // A window's frames, by their number and whether they surround the content, stand beside it or stand alone.
    uint32_t* borderOfOne(uint32_t* commands, const nw::lyt::Window& w, const Object70B800Matrices& info,
                          const float corner[2], const float frame[4]);             // 0x00402470
    uint32_t* borderOfFour(uint32_t* commands, const nw::lyt::Window& w, const Object70B800Matrices& info,
                           const float corner[2], const float frame[4]);            // 0x0040279C
    uint32_t* sidesOfOne(uint32_t* commands, const nw::lyt::Window& w, const Object70B800Matrices& info,
                         const float corner[2], const float frame[4], const uint32_t settings[2]);   // 0x00403694
    uint32_t* sidesOfTwo(uint32_t* commands, const nw::lyt::Window& w, const Object70B800Matrices& info,
                         const float corner[2], const float frame[4]);              // 0x00403BEC

    uint32_t m61C[3] = {};                    // +0x61C: +0x624 the texture rows a rectangle has
    uint8_t m628 = 0, m629 = 0;               // +0x628: the usual blending and no alpha test are set
    uint8_t m62A = 0, m62B = 0;               // +0x62A: the combiner: its textures, 2 one of alpha alone, 7 not set
    uint32_t m62C[2] = {};                    // +0x62C: the white and black colors sent; not written when made
    uint32_t m634[24] = {};                   // +0x634: three texture units' four registers
    bool initialized = false;                 // ours: +0x61C to +0x693 written

private:
    uint32_t* combiner(uint32_t* commands, const nw::lyt::Material& material);      // 0x00401160
    uint32_t* twoTextures(uint32_t* commands, const nw::lyt::Material& material);   // 0x00401E44
    uint32_t* blending(uint32_t* commands, const nw::lyt::Material& material);      // 0x004016FC
    uint32_t* blendMode(uint32_t* commands, const nw::lyt::Material& material);     // 0x00401A98
    uint32_t* textures(uint32_t* commands, nw::lyt::Material& material);            // 0x004018A8
    uint32_t* texCoords(uint32_t* commands, const Object70B800Matrices& info, nw::lyt::Material& material,
                        const nw::lyt::TexCoordAry* coords);                        // 0x00401C98
    uint32_t* sendColors(uint32_t* commands, uint32_t white, uint32_t black, bool always);   // 0x004032F0

    uint32_t* addPicture(uint32_t* commands, nw::lyt::Picture& p, Object70B800Matrices& info);   // a picture's rectangle: `from` says whose
    void addMatrix(const float mtx[12]);                                            // 0x00403EA0
    void addSize(const float size[2], const float corner[2]);                       // 0x00403F40
    void rectangleFlags(uint32_t setting);                                          // 0x00401434
    void addRectangle(float width, float height, float x, float y);
    uint32_t* frameTextures(uint32_t* commands, nw::lyt::Material& material);       // 0x00403360
    uint32_t* frameTexCoords(uint32_t* commands, const Object70B800Matrices& info,
                             nw::lyt::Material& material);                          // 0x00403444
    uint32_t* frameMaterial(uint32_t* commands, const Object70B800Matrices& info, nw::lyt::Material& material);
    static void borderRectangles(float out[4][4], const nw::lyt::Window& w, const float corner[2],
                                 const float frame[4]);
    void windowContent(const nw::lyt::Window& w, const float corner[2], const float frame[4]);       // 0x00402F68
    uint32_t* framedContent(uint32_t* commands, const nw::lyt::Window& w, const Object70B800Matrices& info,
                            const float corner[2]);                                 // 0x00403154, 0x00403534
};

// The singleton's two drawers (0x694 bytes, vtable 0x006EE410; its constructor inlined in 0x0012EEE8, which writes
// nothing past the base's).
struct UiTextDrawer : FontDrawer {
    static constexpr uint32_t k3dsSize = 0x694;
    // Slot +0x24 (0x00503634): `layout`'s visible panes; nothing with no commands, a draw info not begun or no panes.
    uint32_t* draw(uint32_t* commands, nw::lyt::Layout* layout, Object70B800Matrices& info);
};

}  // namespace albw

#endif
