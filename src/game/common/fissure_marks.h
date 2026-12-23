// The marks of the fissures on the field map (docs/game-menus.md, "The fissures' marks"): up to 116 quads in two sizes, drawn with
// the map's own textures SlitS.tga and SlitL.tga in a color that goes round the rainbow. The names are ours.
#ifndef ALBW_GAME_COMMON_FISSURE_MARKS_H
#define ALBW_GAME_COMMON_FISSURE_MARKS_H

#include <cstdint>

#include "game/common/object_0070b800.h"
#include "game/sdk/gr_vertex.h"
#include "game/sead/list.h"

namespace albw {

// What the marks of one size are drawn from (0x15E8 bytes).
struct FissureMesh {
    static constexpr uint32_t k3dsSize = 0x15E8;
    static constexpr uint32_t kFloats = 522;   // 29 quads
    static constexpr uint32_t kQuadFloats = 18, kQuadVertices = 6, kMaxQuads = 58;

    float positions[kFloats];     // +0x000: left as the heap's memory was
    nn::gr::Vertex vertex;        // +0xE48
    uint32_t vertexCount = 0;     // +0x15DC
    uint32_t quads = 0;           // +0x15E4
};

// (0x2A0C bytes; vtable 0x006DBAC0.) Its constructor (0x002C0FA4) and its set-up (0x002C02C4), which makes the meshes, are not
// ported: +0x266C to +0x2783 (its shader, state block and combiner), +0x278C (its textures) and +0x28FC (its camera and projection)
// are theirs.
struct FissureMarks : UiNode {
    static constexpr uint32_t k3dsSize = 0x2A0C;
    static constexpr int32_t kMarks = 116;
    enum Kind : uint32_t { kSmall = 0, kLarge = 1 };
    static constexpr int32_t kKinds = 2;

    // One mark, over a word of the free list's while it is in it (0x54 bytes).
    struct Mark {
        float corners[6][3];            // +0x00: its two triangles
        uint32_t kind = 0;              // +0x48
        sead::TListNode<Mark> link{this};   // +0x4C
        Mark* nextFree = nullptr;       // +0x00 while it is free
    };

    FissureMarks();
    void update() override;   // 0x002C0938: the colors a step further, given to the meshes being drawn
    void draw(UiTextDrawer& drawer, Object70B800Matrices& info) override;   // 0x002C0E38: not ported

    void clear();                                    // 0x002C0AEC: every mark let go of
    void add(const float place[2], uint32_t kind);   // 0x002C0CF4: nothing when there are 116
    void build();                                    // 0x002C0B34: the marks written in the meshes not being drawn, which then are

    PtrArrayBuffer<kKinds> meshes[2];   // +0x1C: two sets, one drawn while the other is written
    sead::ListImpl used;                // +0x44
    Mark* free = nullptr;               // +0x50
    int32_t capacity = kMarks;          // +0x58
    Mark marks[kMarks];                 // +0x5C
    nn::gr::AttributeSymbol colorSymbol;   // +0x2784
    float colors[kKinds][4];            // +0x28DC: each kind's color, its last how much of it shows
    float phase = 0.0f;                 // +0x2A00: how far round the rainbow, in turns of two
    float blend = 1.0f;                 // +0x2A04: 1 the small marks, 0 the large (0x002C0AB4 sets it)
    int32_t current = 0;                // +0x2A08: the set being drawn

private:
    FissureMesh& meshOf(void* mesh, uint32_t reader) const;   // FIX (A): with none, the original goes through null at `reader`
};

}  // namespace albw

#endif
