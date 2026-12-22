// A layout's animations as the game's layout holders bind them (docs/startup-world.md, "Start-up G-b"): an animation
// file (BFLAN) found by its blocks, the transform the layout makes for it, the textures its pattern names, and the
// panes and materials of a group it animates. The binary has no type names; the names follow NintendoWare's layout
// library (AnimResource, AnimTransformBasic, AnimationLink), whose shapes these match.
#ifndef ALBW_GAME_LAYOUT_ANIMATION_H
#define ALBW_GAME_LAYOUT_ANIMATION_H

#include <cstdint>

#include "game/layout/pane.h"
#include "game/layout/res_ptr.h"
#include "game/layout/resource_accessor.h"

namespace nw {
namespace lyt {

class Group;
struct GroupContainer;
class Layout;
class Material;
class Pane;

// An animation file's blocks (0x10 bytes; 0x003FD92C clears them).
struct AnimResource {
    ResPtr file;                   // +0x00: the file, once its header is a FLAN's
    ResPtr pai1;                   // +0x04: the animation's contents
    ResPtr pat1;                   // +0x08: its tag (the groups it names)
    ResPtr pah1;                   // +0x0C: the shares

    // 0x003FD888: the blocks of the file at `res` (null clears them only); a file whose header is not a FLAN's, of
    // version 0x03000000 and one block at least, keeps none.
    void set(ResPtr res);
    // 0x005689B4: the groups the tag names, 0 with no tag.
    uint16_t groupCount() const;
    // 0x005689C4: the tag's group names (0x1C bytes each).
    ResPtr groupNames() const;
    // 0x005689D8: the shares' count, 0 with none.
    uint16_t shareCount() const;
};

// What a transform animates: a pane or a material, and its contents in the file.
struct AnimLink {
    Pane* pane = nullptr;          // +0x00: one of these two (the original's one word)
    Material* material = nullptr;
    ResPtr content;                // +0x04
};

// The basic transform (0x24 bytes; 0x003FF044, vtable 0x006EFEC0), from the font allocator.
class AnimTransformBasic {
public:
    static constexpr uint32_t k3dsSize = 0x24;
    AnimTransformBasic() = default;   // 0x003FF044
    AnimTransformBasic(const AnimTransformBasic&) = delete;
    AnimTransformBasic& operator=(const AnimTransformBasic&) = delete;

    // Slot +0x10 (0x003FDD7C).
    void setEnable(bool enable) { enabled = enable; }
    // Slot +0x14 (0x003FEE98): when enabled, what each link animates set to its value at `frame`.
    void animate();
    // Slot +0x20 (0x003FE298): setResource with the file's count of contents.
    void setResource(ResPtr res, ResourceAccessor* accessor);
    // Slot +0x24 (0x003FE2A8): the contents `res`, the textures they name found with `accessor` (each null when it
    // has none), room for `bindCap` links; an array with no room is left null.
    void setResource(ResPtr res, ResourceAccessor* accessor, uint16_t bindCap);
    // Slot +0x2C (0x003FEF0C): each content bound to the pane of `group` it names, or the material of that name in the
    // first of the group's panes that has it; it stops when the links are full or a material cannot take it.
    void bindGroup(Group* group);
    // 0x003FE664: `material` linked to `content` when there is room (false when there is none); the link is left out
    // when the material cannot take one of the content's parts.
    bool bindMaterial(Material* material, ResPtr content);
    // Slot +0x48 (0x003FE3A8): `pane`'s place, turn, scale and size, its shown flag and its colors and alpha.
    void animatePane(Pane* pane, ResPtr content);
    // Slot +0x4C (0x003FE8C8): `material`'s colors, textures and their transforms, indirect transform, alpha test and
    // font shadow.
    void animateMaterial(Material* material, ResPtr content);

    ItemLink<AnimTransformBasic> link{this};   // +0x04: in the layout's list
    ResPtr res;                    // +0x0C: the pai1 block
    float frame = 0.0f;            // +0x10
    bool enabled = true;           // +0x14
    const TexInfo** textures = nullptr;   // +0x18: one per file name in the block
    AnimLink* links = nullptr;     // +0x1C
    uint16_t bindCount = 0;        // +0x20
    uint16_t bindCap = 0;          // +0x22
    uint16_t textureCount = 0;     // ours: the entries at +0x18
};

// 0x003FF720: the curve of `count` keys at `keys` (12 bytes each: a frame, a value, a slope) at `frame`: the first
// key's value up to it, the last one's from it on, the cubic between two. Within 0.001 of a key it is that key's value,
// or the next key's when both are on one frame.
float curveValue(ResPtr keys, uint32_t count, float frame);
// The steps 0x003FE3A8 and 0x003FE8C8 read inline (8 bytes each: a frame and a halfword): the last key's value not past
// `frame`, or the next one's within 0.001 of it. `at` names the readers' instructions.
struct StepReaders {
    uint32_t first, last, middle, near, value;
};
uint16_t stepValue(ResPtr keys, uint32_t count, float frame, const StepReaders& at);

// 0x00404550: a basic transform from the font allocator put last in `layout`'s list; null with no room.
AnimTransformBasic* createAnimTransform(Layout* layout);
// 0x003FDF90: the group of `container` named `name` (up to 24 characters), null when there is none.
Group* findGroupByName(GroupContainer* container, ResPtr name);
Group* findGroupByName(GroupContainer* container, const char* name);   // the same, the name one of the program's
// 0x003FDD84: `anim` bound to `group` (slot +0x2C), then enabled or not (slot +0x10).
void bindAnimation(Group* group, AnimTransformBasic* anim, bool enable);

}  // namespace lyt
}  // namespace nw

#endif
