// The model instance of type 2 (0x220 bytes, vtable 0x006DBB00; 0x002C1754): an instance of type 1 that also carries
// two passes of GPU commands of its own, each drawing up to 0x5A triangles from three vertex arrays (docs/bch.md,
// "Type 2"). The binary has no type names: these names are ours.
#ifndef ALBW_GAME_GRAPHICS_MODEL_INSTANCE2_H
#define ALBW_GAME_GRAPHICS_MODEL_INSTANCE2_H

#include <cstdint>

#include "game/graphics/model_instance.h"
#include "game/sdk/gr_vertex.h"

namespace albw {
namespace display {

// Three arrays of a count, a room and a place (0x24 bytes), `P` the places' type.
template <class P>
struct ThreeArrays {
    struct Array {
        int32_t num = 0;      // +0x00
        int32_t max = 0;      // +0x04
        P data{};             // +0x08
    };
    Array a[3];               // +0x00, +0x0C, +0x18
};

// 0x00432EC0: each array given its place and room `count` (its count 0) when `count` is above 0 and the place is set,
// then each count set to `limit` when its room is at least that (as unsigned numbers).
template <class P>
void setUpThreeArrays(ThreeArrays<P>& t, P a, P b, P c, int32_t count, uint32_t limit) {
    const P places[3] = {a, b, c};
    for (int i = 0; i < 3; ++i) {
        if (count > 0 && places[i]) {
            t.a[i].data = places[i];
            t.a[i].num = 0;
            t.a[i].max = count;
        }
    }
    for (int i = 0; i < 3; ++i)
        if (uint32_t(t.a[i].max) >= limit)
            t.a[i].num = int32_t(limit);
}

class ModelInstance2;

// A mesh of a type 2 instance (0xB0 bytes, vtable 0x006C8B14; 0x002C1490): type 1's, and its instance as a type 2
// one.
class MeshDraw2 : public MeshDraw {
public:
    MeshDraw2(ModelInstance2* instance, const H3dResource& file, BchRef mesh);
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;   // 0x00171510
    ModelInstance2* instance2 = nullptr;   // +0xAC
};

// Where a word of a .bch file is, as a type 2 instance keeps a command's parameter: the file and the place.
struct BchWordAt {
    const H3dResource* file = nullptr;
    BchRef at;
};

// One of the two passes (0x28 bytes; 0x002C126C clears all but +0x18 and +0x1C): 0x5A triangles in three vertex
// arrays (attributes 0 and 1, three float vectors a triangle; attribute 4, three pairs) and its commands, in blocks of
// the resource root's heap.
struct InstancePass {
    static constexpr uint32_t k3dsSize = 0x28;
    int32_t count0 = 0;                // +0x00
    uint8_t* attr0 = nullptr;          // +0x04: 0xCA8 bytes
    int32_t count4 = 0;                // +0x08
    uint8_t* attr4 = nullptr;          // +0x0C: 0x870 bytes
    int32_t count1 = 0;                // +0x10
    uint8_t* attr1 = nullptr;          // +0x14: 0xCA8 bytes
    uint32_t* boolWord = nullptr;      // +0x18: the parameter of the commands' 0x2B0 (the shader's booleans)
    uint32_t* drawCount = nullptr;     // +0x1C: the parameter of their 0x228 (the indices drawn)
    uint32_t* commands = nullptr;      // +0x20
    int32_t words = 0;                 // +0x24
};

class ModelInstance2 : public ModelInstance {
public:
    static constexpr uint32_t k3dsSize = 0x220;
    explicit ModelInstance2(uint32_t address3ds);   // 0x002C1754
    // Slot +0x14 (0x002C1490): a MeshDraw2.
    MeshDraw* makeMesh(const H3dResource& file, BchRef mesh) override;
    // Slot +0x1C (0x002C1294): type 1's, then the states' number from the object at 0x0070BB18 (0x004CE804); each
    // material's parameters' +0xC4 made -3.0 where it is 0.0, and its state's flags given bits 12 to 14 for the
    // textures it has; where the first shape's commands set 0x2B0, and the first material's first texture's
    // commands set 0x85 and 0x82.
    void init(BchModel* model, BchStateSet* states, BchSkeleton* skeleton, const ModelInstanceArg& arg) override;

    // Inlined where Link's painting is made: the size of its first texture, in the file (so for every instance of the model), as the
    // GPU takes it (0x82). FIX (A): with no such command the original writes at address 0, a fault at `faultAt`.
    void giveTextureSize(uint32_t size, uint32_t faultAt);
    // Inlined where Link's painting is given its picture: where that texture is, as the GPU takes it (0x85: the physical address / 8),
    // kept beside the file (docs/bch.md). FIX (A): the same.
    void giveTextureAddress(uint32_t address, uint32_t faultAt);

    ThreeArrays<uint8_t*>* arrays = nullptr;   // +0x178: the first pass's three arrays, 0x5A each
    InstancePass passes[2];                    // +0x17C
    uint32_t m1CC = 0;                         // +0x1CC
    int32_t indexCount = 0;                    // +0x1D0
    uint16_t* indices = nullptr;               // +0x1D4: 0 to 0x10D
    nn::gr::IndexStream draw;                  // +0x1D8: the indices' physical address
    BchWordAt boolWord;                        // +0x1E4: the parameter of the first shape's 0x2B0
    bool boolWordSet = false;                  // ours: +0x1E4 is written only when found
    BchWordAt texAddress;                      // +0x1E8: of the first texture's 0x85, or none
    BchWordAt texSize;                         // +0x1EC: of its 0x82, or none
    float matrix1F0[12];                       // +0x1F0: the 3x4 identity (0x007A96F0)
};

}  // namespace display
}  // namespace albw

#endif
