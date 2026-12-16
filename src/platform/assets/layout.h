// Layout files (BFLYT) read at run time, from the player's own copy: the pane tree, each pane's transform, and the screen
// rectangle of every pane once the parts (prt1) are expanded from their own layout files. Read-only and safe on hostile input: every
// offset and count is checked against its block, and the block, pane, depth and part-nesting counts are capped. tools/layout.py
// (ALBW-47) reads the same files for our surveys; the parse rules here are its rules, and docs/touch-screen.md lists the pages.
//
// What the geometry rules rest on (read from the dump's files, docs/touch-screen.md "How a rectangle is worked out"):
//  * the origin byte: bits 0-1 the pane's own horizontal anchor (0 center, 1 left, 2 right), bits 2-3 its vertical anchor
//    (0 center, 1 top, 2 bottom); bits 4-7 (the parent anchor) are 0 in every file of the dump and are not applied (Placement
//    counts any that are set);
//  * a pane's translate is where its anchor point sits, relative to its parent's anchor point, y up; the layout's root pane sits at
//    the middle of the screen; a child's translate and size are multiplied by the product of its ancestors' scales;
//  * a part is expanded as a pane whose children are the referenced layout's panes below its RootPane, placed at the part's
//    anchor point and scaled by the part's scale and magnify; the referenced layout's own size is not used;
//  * a part's property list can override a named pane inside it: bit 3 of the basic-usage flags sets its translate, bit 4 its
//    size, bit 5 its scale (the 13 floats of the 0x34-byte block at the property's pane-basic-info offset; bits 0 and 7 are in
//    the files but carry no data here and are not applied).
// Rotation is not applied: no bounding box of the dump is rotated, and Placement says if one is.
#pragma once
#include <cstddef>
#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace albw_assets {

enum class LayoutStatus {
    Ok,
    TooShort,
    BadMagic,
    BadByteOrder,
    BadHeader,
    BadSize,
    TooManyBlocks,
    BadBlock,         // a block whose size does not fit
    BadPane,          // a pane block that is short, or an offset or count inside it that runs past it
    BadTree,          // pas1 without a pane, pae1 without pas1, or an unclosed pas1
    TooManyPanes,
    TooDeep,
    BadString,
    BadMaterial,
    BadGroup,
    PartsTooDeep,     // parts inside parts nest deeper than kMaxPartDepth (or loop)
    TooManyPlaced,
};
const char* layout_status_text(LayoutStatus s);

constexpr size_t kMaxLayoutBlocks = 20000;
constexpr size_t kMaxLayoutPanes = 20000;
constexpr size_t kMaxLayoutDepth = 64;
constexpr int kMaxPartDepth = 8;
constexpr size_t kMaxPlaced = 200000;

enum class PaneKind { Pane, Picture, Text, Window, Bounding, Part };
const char* pane_kind_text(PaneKind k);

// A part property (one per named pane inside the referenced layout that the part customizes).
struct PartProperty {
    std::string name;
    uint8_t usage = 0, basic_usage = 0, material_usage = 0, ext_usage = 0;
    bool has_basic = false;      // a pane-basic-info block is present
    float basic[13] = {0};       // its 13 floats; translate = [2..4], scale = [8..9], size = [10..11] (see above)
};

// The drawing data of the panes and materials (what layout_raster draws from). The layout is NintendoWare's: a material is a name, two
// colors, a flags word and a run of records whose counts the flags give, in this order: texture maps (4 bytes: u16 texture, u8 wrap S
// | minification filter << 2, u8 wrap T | magnification filter << 2; wrap 0 clamp, 1 repeat, 2 mirror), texture transforms (20 bytes:
// translate x y, rotate, scale x y), coordinate generators (8 bytes: u8 type, u8 source), TEV stages (4 bytes: color mode, alpha mode,
// 2 pad), an alpha compare (8: u8 function, 3 pad, f32 reference), a blend mode (4: u8 operation, source factor, destination factor,
// logic operation), a blend mode for alpha (4), an indirect block (12), projection generators (20 each: translate x y, scale x y, u8
// flags, 3 pad) and a font shadow block (8: black rgb, white rgb, 2 bytes). Flags: bits 0-1 maps, 2-3 transforms, 4-5 generators,
// 6-8 TEV stages, 9 alpha compare, 10 blend mode, 11 "texture only" (no combiner of its own), 12 blend mode for alpha, 14 indirect, 15-16
// projection generators, 17 font shadow. The sizes of all the materials in the dump add up exactly (docs/layout-raster.md).
struct LayoutRgba { uint8_t r = 255, g = 255, b = 255, a = 255; };
struct LayoutTexMap { uint16_t texture = 0; uint8_t wrap_s = 0, wrap_t = 0, min_filter = 0, mag_filter = 0; };
struct LayoutTexSrt { float translate[2] = {0, 0}; float rotate = 0; float scale[2] = {1, 1}; };
struct LayoutTexGen { uint8_t type = 0, source = 0; };
struct LayoutProjGen { float translate[2] = {0, 0}; float scale[2] = {1, 1}; uint8_t flags = 0; };
struct LayoutBlend { uint8_t op = 0, src = 0, dst = 0, logic = 0; };

// A picture's, or a window content's, corners: colors and texture coordinate sets, each in the order top left, top right, bottom left,
// bottom right.
struct LayoutQuad {
    LayoutRgba color[4];
    std::vector<std::array<float, 8>> texcoords;     // per set: s, t of each corner
};

struct LayoutWindow {
    int16_t inflate[4] = {0, 0, 0, 0};               // left, right, top, bottom (the content rectangle grows by these)
    uint16_t frame_size[4] = {0, 0, 0, 0};           // left, right, top, bottom
    uint8_t frame_count = 0, flags = 0;
    LayoutQuad content;
    int content_material = -1;
    struct Frame { int material = -1; uint8_t flip = 0; };
    std::vector<Frame> frames;
};

struct LayoutText {
    uint16_t buffer_bytes = 0, font = 0;
    uint8_t position = 0, line_align = 0, flags = 0;     // flags: bit 0 shadow
    LayoutRgba top, bottom;
    float font_size[2] = {0, 0}, char_space = 0, line_space = 0;
    std::string label, text;                         // the box's own name for its message; its default text (UTF-8)
    bool has_shadow = false;
    float shadow_offset[2] = {0, 0}, shadow_scale[2] = {1, 1};
    LayoutRgba shadow_top, shadow_bottom;
};

struct LayoutPane {
    std::string name;
    PaneKind kind = PaneKind::Pane;
    bool visible = true;
    bool alpha_inherited = false;              // bit 1 of the flags: the pane's alpha is multiplied by its parent's
    uint8_t origin = 0, alpha = 255;
    float translate[3] = {0, 0, 0}, rotate[3] = {0, 0, 0}, scale[2] = {1, 1}, size[2] = {0, 0};
    int parent = -1;
    std::vector<int> children;
    std::vector<int> materials;                // indexes into Layout::materials (a picture, text box or window's)
    std::string part_layout;                   // a part: the layout it expands
    float magnify[2] = {1, 1};                 // a part's
    std::vector<PartProperty> properties;      // a part's
    LayoutQuad quad;                           // a picture's
    LayoutWindow window;                       // a window's
    LayoutText text;                           // a text box's
};

struct LayoutMaterial {
    std::string name;
    uint32_t flags = 0;
    std::vector<std::string> textures;
    bool detail = false;                    // the records below were read (the material's slot held all of them)
    LayoutRgba black{0, 0, 0, 0}, white;
    std::vector<LayoutTexMap> maps;
    std::vector<LayoutTexSrt> srts;
    std::vector<LayoutTexGen> gens;
    std::vector<std::pair<uint8_t, uint8_t>> tev;    // color mode, alpha mode of each stage
    bool has_alpha_compare = false;
    uint8_t alpha_func = 0;
    float alpha_ref = 0;
    bool has_blend = false, has_blend_alpha = false, texture_only = false, has_indirect = false;
    LayoutBlend blend, blend_alpha;
    std::vector<LayoutProjGen> proj;
    bool has_shadow = false;
    uint8_t shadow[8] = {0};
};

struct LayoutGroup {
    std::string name;
    std::vector<std::string> panes;
    int depth = 0;
};

struct Layout {
    uint32_t version = 0;
    std::string name;
    float width = 0, height = 0;
    uint8_t origin = 0;
    std::vector<std::string> textures, fonts;
    std::vector<LayoutMaterial> materials;
    std::vector<LayoutPane> panes;     // in tree order; panes[0] is the RootPane when there is one
    std::vector<LayoutGroup> groups;

    int find_pane(const std::string& name) const;     // first with the name, or -1
};

// Reads a layout. `out` is cleared on any refusal.
LayoutStatus layout_parse(const uint8_t* data, size_t n, Layout* out);

struct Rect {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;    // pixels of the layout's own screen: x right, y down, (0,0) its top-left corner
    float cx() const { return (x0 + x1) * 0.5f; }
    float cy() const { return (y0 + y1) * 0.5f; }
    float w() const { return x1 - x0; }
    float h() const { return y1 - y0; }
};

struct PlacedPane {
    std::string path;        // the names from below the RootPane, joined by '/': "N_Window_00/L_ItemPanel_00/B_Btn_00"
    std::string target;      // the catalog's form: the enclosing parts' names, then the pane's: "L_ItemPanel_00/B_Btn_00"
    PaneKind kind = PaneKind::Pane;
    Rect rect;
    bool visible = true;     // the pane and every pane above it (a part's, too) is visible
    float alpha = 1.0f;      // 0 to 1: its own alpha, times its parent's where it inherits it (flag bit 1)
    bool shown() const { return visible && alpha > 0.0f; }
    bool rotated = false;    // it or an ancestor has a rotation (the rectangle is then not exact)
};

struct PlaceReport {
    int overrides_applied = 0;       // part properties whose translate, size or scale was applied
    int parts_missing = 0;           // parts whose layout the resolver could not give
    int parent_anchor_used = 0;      // panes with the parent-anchor bits set (not applied)
    int rotated_bounding = 0;        // bounding boxes with a rotation in their chain
    int rotated_other = 0;
};

// Gives a layout by its name (the part's `part_layout`), or null. The pointer must stay valid until place_layout returns.
typedef std::function<const Layout*(const std::string& name)> LayoutResolver;

// Every pane of `top` below its RootPane, parts expanded, with its screen rectangle. A missing part is counted and left
// unexpanded (it stays one pane). Order: tree order, a part's children right after it.
LayoutStatus place_layout(const Layout& top, const LayoutResolver& resolve, std::vector<PlacedPane>* out, PlaceReport* report = nullptr);

}  // namespace albw_assets
