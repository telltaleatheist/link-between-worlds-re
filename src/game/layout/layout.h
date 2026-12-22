// A layout and its build from a layout file (BFLYT; docs/startup-world.md, "Start-up G-a"): the blocks walked in
// order, each pane made by its kind and put under the pane before the last pas1, the root pane kept, the groups made
// (the first grp1 a container, those one grs1 deep groups of panes found by name), parts' layouts built from their own
// files with what their part's properties override, and the control blocks (cnt1) handed to the caller's creator. The
// binary has no type names; the names follow NintendoWare's layout library (Layout, Group, ControlSrc).
#ifndef ALBW_GAME_LAYOUT_LAYOUT_H
#define ALBW_GAME_LAYOUT_LAYOUT_H

#include <cstdint>

#include "game/layout/material.h"
#include "game/layout/pane.h"

namespace albw {
struct Object70B800Matrices;
}

namespace nw {
namespace lyt {

// A control block's parts (0x10 bytes; 0x003FD69C): its name, its pane and animation counts, and where their names
// are, as the original's addresses.
struct ControlSrc {
    ResPtr name;                   // +0x00: the block's +0x10
    uint16_t paneCount = 0;        // +0x04: the block's +0x0C
    uint16_t animCount = 0;        // +0x06: the block's +0x0E
    ResPtr paneNames;              // +0x08: the block plus its +0x08
    ResPtr animNames;              // +0x0C: past the pane names (0x18 bytes each)

    void set(ResPtr block);        // 0x003FD69C
};

// What the build hands a cnt1 block to (the object the caller gives at its option's +0x10: slot +0x08).
class ControlCreator {
public:
    virtual ~ControlCreator() = default;
    virtual void createControl(const ControlSrc& src, Layout* layout) = 0;
};

// A part's layout's build is given its part (0x1C bytes on the parent's build's stack, at +0x44).
struct PartBuildInfo {
    uint32_t propertyCount = 0;    // +0x00: the prt1 block's +0x54
    ResPtr properties;             // +0x04: 0x28 bytes each, from its +0x60
    Pane* partsPane = nullptr;     // +0x08
    ResPtr block;                  // +0x0C: the prt1 block (the property's, when overridden)
    ResBlockSet* resBlockSet = nullptr;   // +0x10
    uint32_t magnify[2] = {};      // +0x14: floats, as their bits
};

// A pane in a group (0x0C bytes, from the font allocator).
struct PaneLink {
    ItemLink<PaneLink> link{this}; // +0x00: both 0 before it is put in the list
    Pane* pane = nullptr;          // +0x08
};

// A group (0x34 bytes; 0x00400540, vtable 0x006EFF9C): its name and the panes it names that the root pane holds.
class Group {
public:
    static constexpr uint32_t k3dsSize = 0x34;
    // 0x00400540: from the grp1 block `res`, each pane found from `root` (slot +0x2C, with its children) in the order
    // named; one not found, or with no room for its link, is left out.
    Group(ResPtr res, Pane* root);
    Group(const Group&) = delete;
    Group& operator=(const Group&) = delete;
    virtual ~Group() = default;   // vtable 0x006EFF9C

    ItemLink<Group> link{this};    // +0x04: in the container's list
    uint32_t paneCount = 0;        // +0x0C
    ListLink panes;                // +0x10
    char name[0x19];               // +0x18: written up to its 0
    uint8_t userAllocated = 0;     // +0x31
    uint32_t nameLength = 0;       // ours
};

// The layout's groups (0x0C bytes, from the font allocator).
struct GroupContainer {
    uint32_t count = 0;            // +0x00
    ListLink groups;               // +0x04
    // 0x00112354: `group` put last.
    void append(Group* group) { groups.insertAfter(&group->link, count); }
};

// A layout (0x34 bytes; 0x00404C78, vtable 0x006F0044).
class Layout {
public:
    static constexpr uint32_t k3dsSize = 0x34;
    Layout() = default;   // 0x00404C78
    Layout(const Layout&) = delete;
    Layout& operator=(const Layout&) = delete;
    virtual ~Layout() = default;

    // 0x004045A8: built from the file `data` with `accessor`, magnified 1.0, the control creator and the text searcher
    // given.
    bool build(ResPtr data, ResourceAccessor* accessor, ControlCreator* creator, TextSearcher* searcher);
    // Slot +0x38 (0x00404664): built from `data` with `accessor`; `creator` and `searcher` are the option's +0x10 and +0x14
    // (0x004045A8's, or a part's parent's build arguments), `parts` the part when this is a part's layout. Always true.
    virtual bool buildImpl(ResPtr data, ResourceAccessor* accessor, ControlCreator* creator, TextSearcher* searcher,
                           const PartBuildInfo* parts);
    // Slot +0x3C (0x0040415C): the pane block of `kind` made into its pane, null for another kind or no room.
    virtual Pane* buildPaneObj(uint32_t kind, ResPtr block, ResPtr override, const BuildArgSet& args);
    // Slot +0x40 (0x00404360): the layout named `name` of `accessor` built as a part's. Never called: every layout
    // the game makes is a GameLayout. Preserved.
    virtual Layout* buildPartsLayout(const char* name, const PartBuildInfo& info, const BuildArgSet& args);
    virtual uint32_t vtable3ds() const { return 0x006F0044; }

    // Slot +0x30 (0x0040430C): its panes' alphas and matrices, from the draw info's view.
    void calculateMtx(const albw::Object70B800Matrices& info, bool force);

    // Slot +0x24 (0x0050393C): each of its enabled animations' values set.
    void animate();

    // 0x00404500: the file "<name>.bflyt" of the layout's accessor (slot +0x0C, type "blyt").
    ResPtr getLayoutResource(const char* name) const;

    uint32_t animCount = 0;        // +0x04
    ListLink anims;                // +0x08
    Pane* rootPane = nullptr;      // +0x10
    GroupContainer* groups = nullptr;   // +0x14
    uint32_t layoutSize[2] = {};   // +0x18: floats, as their bits (the lyt1 block's +0x0C)
    ResPtr name;                   // +0x20: the lyt1 block's +0x1C
    ResourceAccessor* accessor = nullptr;   // +0x24
    uint32_t partsCount = 0;       // +0x28
    ListLink partsPanes;           // +0x2C
};

// The game's layout (vtable 0x006EE450): its own panes for parts and text boxes, its own part layouts.
class GameLayout : public Layout {
public:
    // Slot +0x3C (0x005037FC): a part is the game's own (0x0026E7D4, 0xC4 bytes); a text box is the game's
    // (0x0012F4D4); anything else as the base makes it.
    Pane* buildPaneObj(uint32_t kind, ResPtr block, ResPtr override, const BuildArgSet& args) override;
    // Slot +0x40 (0x0050389C): a GameLayout from the font allocator (cleared, then made) built from "<name>.bflyt";
    // with no room, the build runs through null.
    Layout* buildPartsLayout(const char* name, const PartBuildInfo& info, const BuildArgSet& args) override;
    uint32_t vtable3ds() const override { return 0x006EE450; }
};

// The block kinds, as the build compares their magic words.
constexpr uint32_t kind(const char (&m)[5]) {
    return uint32_t(uint8_t(m[0])) | uint32_t(uint8_t(m[1])) << 8 | uint32_t(uint8_t(m[2])) << 16 |
           uint32_t(uint8_t(m[3])) << 24;
}

}  // namespace lyt
}  // namespace nw

#endif
