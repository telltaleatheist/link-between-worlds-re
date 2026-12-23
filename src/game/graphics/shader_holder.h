// The 0x37CA0-byte singleton the render task's prepare makes after the camera holder (0x002C2574, at 0x0070BA08):
// three copies of nn::gr's default shader ("World/Shader/gr_default_shader.shbin", each set up for its own vertex
// shader), the GPU command lists that load and switch to them, in VRAM, and two draw items of its own
// (docs/render-task.md, "The shader holder"). The names are ours, by what it holds.
#ifndef ALBW_GAME_GRAPHICS_SHADER_HOLDER_H
#define ALBW_GAME_GRAPHICS_SHADER_HOLDER_H

#include <cstdint>

#include "game/graphics/draw_item.h"
#include "game/sdk/gr_shader_full.h"
#include "game/sead/ptr_array.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {
namespace display {

// What the holder's two draws would draw, by a shader of the holder's own: four ways to, one for each draw and pass, and a bit for
// each it has. Only its vtable's order and its byte at +0x12 are known: nothing in the game makes one (docs/bch.md, "The shader
// holder's draws").
class ShaderDrawn {
public:
    enum Way : uint8_t { kFirst0 = 1, kFirst1 = 2, kSecond0 = 4, kSecond5 = 8 };
    virtual ~ShaderDrawn() = default;
    virtual void drawSecond0(gpu::CommandCursor& cursor) = 0;   // slot +0x08
    virtual void drawFirst0(gpu::CommandCursor& cursor) = 0;    // slot +0x0C
    virtual void drawSecond5(gpu::CommandCursor& cursor) = 0;   // slot +0x10
    virtual void drawFirst1(gpu::CommandCursor& cursor) = 0;    // slot +0x14
    uint8_t ways = 0;                                           // +0x12
};

// The holder's first draw item (vtable 0x006EF6EC): the base, then its layer (+0x87) 0xF1. No list of the game's ever has it or
// the second.
class ShaderDraw1 : public DrawItem {
public:
    ShaderDraw1();
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;   // 0x002C1E4C. Never called; preserved.
};

// The holder's second draw item (vtable 0x006EF708): the base, then its layer 0xF1, +0x88 0 and +0x89 1.
class ShaderDraw2 : public DrawItem {
public:
    ShaderDraw2();
    bool draw(uint32_t kind, gpu::CommandCursor& cursor) override;   // 0x002C21E0. Never called; preserved.
};

// sead::FixedPtrArray<T, 4> (0x1C bytes, 0x00688BD4): an empty PtrArray over four pointers of its own.
struct FixedPtrArray4 {
    FixedPtrArray4() { array.setBuffer(4, ptrs); }
    sead::PtrArrayImpl array{};   // +0x00
    void* ptrs[4];                // +0x0C: a ShaderDrawn each
};

// A command list in VRAM: where, and its words (0x00678708 makes one {0, 0}).
struct VramList {
    uint32_t vram = 0;    // +0x00
    uint32_t words = 0;   // +0x04
};

class ShaderHolder {
public:
    static constexpr uint32_t k3dsSize = 0x37CA0;

    static ShaderHolder* sInstance;                                    // 0x0070BA08
    static sead::SingletonDisposer<ShaderHolder>* sSingletonDisposer_;   // 0x0070BA0C
    // 0x002C2574: made once in `heap` (the current heap when null); with no room, null.
    static ShaderHolder* createInstance(sead::Heap* heap);
    // 0x002C25DC, the disposer's destructor past its check: the instance let go.
    static void deleteSingleton_();

    // 0x002C2610
    ShaderHolder(sead::Heap* disposerHeap, uint32_t address3ds);

    sead::SingletonDisposer<ShaderHolder> singletonDisposer;   // +0x00000 (vtable 0x006EF724)
    uint8_t* binary = nullptr;                                  // +0x00010: the shader file's bytes, copied
    uint32_t binary3ds = 0;                                     // ours: their 3DS address
    uint32_t binarySize = 0;                                    // ours: their number
    nn::gr::FullShader shaders[3];                              // +0x00014: set up for vertex shader 0, 1 and 2
    uint32_t m37ACC = 0;                                        // +0x37ACC
    uint32_t m37AD0 = 0;                                        // +0x37AD0
    uint32_t m37AD4 = 0xF0;                                     // +0x37AD4
    uint32_t m37AD8 = 0x140;                                    // +0x37AD8
    nn::gr::BindSymbol user, proj, view;                        // +0x37ADC: the second shader's (0x00562DFC)
    FixedPtrArray4 arrays[3];                                   // +0x37AF4
    VramList fixedList;                                         // +0x37B48: the fixed commands and the full load
    VramList shaderLists[3];                                    // +0x37B50: each shader's switch
    ShaderDraw1 draw1;                                          // +0x37B68
    ShaderDraw2 draw2;                                          // +0x37BF8
    uint8_t m37C88[18] = {};                                    // +0x37C88: for each shader, the passes (0 to 5) its array is drawn in
    static uint32_t sLeftOut;                                   // 0x0070BA10: bit 0 leaves the first draw out, bit 1 the second
};

}  // namespace display
}  // namespace albw

#endif
