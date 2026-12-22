// What the render singleton's lists hold (vtable 0x006D78B4): a mesh of a model instance (model_instance.h) or one of
// the shader singleton's own draws (shader_holder.h). Its constructor is inlined in each kind's (0x001712B4,
// 0x002C2610).
#ifndef ALBW_GAME_GRAPHICS_DRAW_ITEM_H
#define ALBW_GAME_GRAPHICS_DRAW_ITEM_H

#include <cstdint>

#include "game/sead/list.h"

namespace albw {

namespace gpu {
struct CommandCursor;
}

namespace display {

class DrawItem;

// 0x00273AA4 (0x10 bytes): sead's list member, its four words 0; the item's constructor then names itself (+0x08).
// The seven are the item's places in the render singleton's lists (+0x288C on): slot 1 in its second, 3 in its third,
// 4 in its fourth, 5 in its fifth (docs/bch.md, "Taking an instance down").
struct DrawItemSlot : sead::TListMember<DrawItem> {
    DrawItemSlot() : sead::TListMember<DrawItem>(nullptr) {}
};

// 0x8A bytes of the item's own: its seven slots, its sort key, the 64-bit number +0x7C:+0x78 (the packed bytes
// above the first word), and the bytes packed.
class DrawItem {
public:
    // Inlined in 0x001712B4 and 0x002C2610: each slot named, the bytes 0xFF, 0, 0, 0xFF, 0, 0, and the key made
    // from them.
    DrawItem();
    // Virtual, as on the 3DS (each kind has its own vtable): a kind is told apart by its class, and the vtable pointer
    // leads the object, so a DrawItem* is its block's address.
    virtual ~DrawItem() = default;
    // Slot +0x08: written at `cursor` for the GPU in the pass `kind` (0 the first layer's array; docs/startup-world.md); whether it
    // was drawn.
    virtual bool draw(uint32_t kind, gpu::CommandCursor& cursor) = 0;
    DrawItem(const DrawItem&) = delete;
    DrawItem& operator=(const DrawItem&) = delete;
    // 0x00429EB4, and its copy 0x00429EE4: the keys compared as unsigned 64-bit numbers: 1 above, 0 the same, -1 below.
    static int32_t compare(const void* a, const void* b);
    // +0x7C from the bytes +0x84 to +0x89 (inlined in 0x001712B4, 0x002C2610 and 0x004CF230).
    uint32_t packed() const;

    DrawItemSlot slots[7];      // +0x04
    uint32_t keyLow = 0;        // +0x78: +0x80
    uint32_t keyHigh = 0;       // +0x7C: packed()
    uint32_t materialWord = 0;  // +0x80: a mesh's material's parameters' first word
    uint8_t state20 = 0xFF;     // +0x84: a mesh's material's state's +0x20, its low byte (5 bits packed)
    uint8_t uniform = 0;        // +0x85: a mesh's material's uniform record's number
    uint8_t mesh06 = 0;         // +0x86: a mesh's +0x06, its low byte
    uint8_t layer = 0xFF;       // +0x87
    uint8_t m88 = 0;            // +0x88
    uint8_t mesh07 = 0;         // +0x89: a mesh's +0x07, its two low bits
};

}  // namespace display
}  // namespace albw

#endif
