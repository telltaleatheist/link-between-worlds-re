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
#include <cstdint>
#include <functional>
#include <string>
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
};

struct LayoutMaterial {
    std::string name;
    uint32_t flags = 0;
    std::vector<std::string> textures;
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
