// The objects the game makes around graphics memory when its framework sets the GPU up (slot +0x98, 0x00322CF4): the
// screens' buffers, the two screen targets, the default render state and the display state object with its guard
// (docs/gfx-memory.md). The binary has no type names: these names are ours.
#ifndef ALBW_GAME_GRAPHICS_DISPLAY_H
#define ALBW_GAME_GRAPHICS_DISPLAY_H

#include <cstdint>

#include "game/graphics/gpu_memory.h"
#include "game/sdk/gx.h"
#include "game/sead/critical_section.h"
#include "game/sead/disposer.h"
#include "game/sead/framework.h"

namespace sead {
class Thread;
}

namespace albw {
namespace display {

// 0x004963EC: the buffers of a screen set up: its two memory blocks (a colour buffer and a depth buffer, `fmtA` and `fmtB`
// their formats) asked of the memory hooks (kind 0x103) in `typeA` and `typeB` memory, `w` by `h` pixels each.
void setUpScreenBuffers(sead::ScreenSetup& s, int32_t w, int32_t h, uint32_t typeA, uint32_t fmtA, uint32_t typeB,
                        uint32_t fmtB);

// 0x003CBB00: 0x80 bytes of render state, its pointers to itself.
struct StateBlock {
    StateBlock();   // 0x003CBB00
    uint8_t m00 = 0, m01 = 0, m02 = 0, m03 = 6, m04 = 6, m05 = 7, m06 = 7, m07 = 0xFF, m08 = 0xFF, m09 = 0xFF,
            m0A = 0xFF;
    StateBlock* m0C;            // +0x0C
    uint8_t m10 = 0, m11 = 6;
    StateBlock* m14;            // +0x14
    uint8_t m18 = 0, m19 = 1;
    float m1C = 0.0f, m20 = 1.0f, m24 = 0.0f, m28 = 1.0f;
    StateBlock* m2C;            // +0x2C
    uint8_t m30 = 0, m31 = 0, m32 = 0;
    StateBlock* m34;            // +0x34
    uint8_t m38 = 0, m39 = 0xFF;
    uint8_t m3C = 1;
    uint32_t m40 = 0, m44 = 0xFF;
    uint8_t m48 = 0, m49 = 0, m4A = 0;
    StateBlock* m4C;            // +0x4C
    uint8_t m50 = 0xF;
    uint8_t m54 = 1, m55 = 1, m56 = 4;
    StateBlock* m58;            // +0x58
    uint8_t m5C = 1, m5D = 1, m5E = 1;
    StateBlock* m60;            // +0x60
    float m64 = 0.0f;
    uint8_t m68 = 0;
    float m6C = 0.0f, m70 = 0.0f, m74 = 1.0f;
    uint8_t m78 = 0x18;
    StateBlock* m7C;            // +0x7C
};

// 0x00491260: the default render state, 0xE8 bytes (the vtable 0x006F5CAC is the original's; only its slots +0x10 and
// +0x24 hold code, neither called here).
struct RenderStateObject {
    static constexpr uint32_t k3dsSize = 0xE8;
    RenderStateObject();   // 0x00491260
    uint8_t m04 = 1, m05 = 1;
    uint32_t m08 = 5, m0C = 1;
    uint8_t m10 = 1;
    uint32_t m14 = 6, m18 = 6, m1C = 7, m20 = 7, m24 = 0, m28 = 0;
    float m2C = 1.0f, m30 = 1.0f, m34 = 1.0f, m38 = 1.0f;
    uint8_t m3C = 0;
    uint32_t m40 = 6;
    float m44 = 0.0f;
    uint8_t m48 = 1, m49 = 1, m4A = 1, m4B = 1, m4C = 0;
    uint32_t m50 = 0, m54 = 0, m58 = 0xFFFFFFFF, m5C = 0, m60 = 0, m64 = 0;
    // 0x0057EAC0: the block's commands written at the frame's cursor.
    void writeCommands() const;
    StateBlock block;   // +0x68
};

// 0x00490304: a screen target (0x64 bytes): a rectangle of a screen with a copy of the screen's setup. Its vtable is
// 0x006F5880 (slot +0x1C is 0x0057E870, here apply).
class ScreenTarget {
public:
    static constexpr uint32_t k3dsSize = 0x64;
    // `size` is the pair as the caller keeps it: its second number goes to +0x04 and its first to +0x08. The rectangle
    // is from (x, y) to (x + w, y + h), each side's smaller number first (an unordered pair, a NaN, goes the other way).
    ScreenTarget(float x, float y, float w, float h, const float size[2], const sead::ScreenSetup& setup);
    virtual ~ScreenTarget() {}
    // 0x0057E870: the screen's commands written when anything the game compares has changed since the last target, which
    // the driver gets (FIX (A): the command space is the renderer's).
    virtual void apply();
    // Slot +0x14 (0x003CB588): the color, depth and stencil kept in the setup, the command list split, then the target
    // filled with them. `flags` 1 the color buffer, 2 or 4 the depth and stencil buffer.
    virtual void clear(uint32_t flags, const float color[4], float depth, uint8_t stencil);
    float m04 = 0;      // +0x04
    float m08 = 0;      // +0x08
    float rect[4];      // +0x0C: x0, y0, x1, y1
    sead::ScreenSetup setup;   // +0x1C
};

// 0x0057D740: the target applied, then kept as the current one (0x00715148).
void selectTarget(ScreenTarget* target);
ScreenTarget* currentTarget();   // 0x00715148
void clearTarget();              // no current target, as before the first

// 0x003CB5F0: a screen's buffers filled with the setup's clear values, by one record of the GPU's; `split` with the
// commands before it closed into a record first. The depth is kept in the setup cut to 0 to 1. Nothing with neither
// flag 1 nor 2 set.
void clearScreen(sead::ScreenSetup& setup, uint32_t flags, bool split);
// 0x004964F8: the screen's picture copied to the buffer `bufferId` (its size and format are the buffer's), from (x, y)
// counted from the bottom, once the commands before it are closed into a record.
void copyScreen(uint32_t bufferId, const sead::ScreenSetup& setup, int32_t x, int32_t y, uint32_t scale, uint32_t flip);

// The setup the last applied target left (0x0079DF64, 0x48 bytes of the static memory, zero before): what 0x0057E870
// compares the next with.
struct LastScreen {
    uint32_t m00 = 0;
    uint8_t m04 = 0, m05 = 0;
    int32_t m08 = 0, m0C = 0;
    float m10 = 0, m14 = 0, m18 = 0, m1C = 0;
    uint32_t m24 = 0;
    uint8_t m28 = 0;
    int32_t m2C = 0, m30 = 0;
    float m34 = 0;
    uint8_t m38 = 0;
    int32_t m40 = 0, m44 = 0;
};
const LastScreen& lastScreen();
// 0x00323158: that screen's buffers filled (clearScreen). The original is given the framework's own setup and leaves it unread.
void clearLastScreen(uint32_t flags, bool split);

// 0x00561B30: the words setting a screen's buffers, written at `out`; the end comes back. `flags` 1 writes the colour
// buffer, 2 and 4 the depth buffer; `first` the four words before.
uint32_t* writeScreenCommands(const sead::ScreenSetup& s, uint32_t* out, uint32_t flags, bool first);

// 0x0049F3DC: the base of the guarded objects (vtable 0x006F7860): a lock one thread may take again.
class Guarded : public sead::IDisposer {
public:
    explicit Guarded(uint32_t address3ds);
    ~Guarded() override {}   // 0x0049F414: not ported past this base
    // +0x10: the thread holding the lock, +0x14 how many times, +0x18 the lock, +0x34 a function to run instead
    sead::Thread* owner = nullptr;
    int32_t count = 0;
    sead::CriticalSection lock;
    void (*override_)(bool) = nullptr;
    virtual void onUpdate() = 0;   // slot +0x08
    virtual void onEnter() = 0;    // slot +0x44, when the lock is first taken
    virtual void onLeave() = 0;    // slot +0x48, when it is let go
    virtual void waitForRefresh() = 0;   // slot +0x4C
    // 0x0010E0E0: the lock taken, or taken again by the thread holding it (onEnter when first taken); with a function
    // set at +0x34, that function given true instead.
    void acquire();
    // 0x0010E15C: let go once (onLeave and the lock let go the last time); with the function, false given to it.
    void release();
    // 0x0049F2C4: the lock taken, the default render state made and given to the driver, the lock let go.
    void updateRenderState();
};

// 0x0048B040 (vtable 0x006F4FE8, 0x100 bytes): the object at 0x00715160.
class DisplayState : public Guarded {
public:
    static constexpr uint32_t k3dsSize = 0x100;
    static DisplayState* sInstance;   // 0x00715160
    explicit DisplayState(uint32_t address3ds);
    ~DisplayState() override;   // 0x0049F410: not ported, stops the program
    void onUpdate() override {}   // 0x0048AD04
    void onEnter() override {}    // 0x0048AEB4
    void onLeave() override {}    // 0x0048AF0C
    void waitForRefresh() override;   // 0x0048AE64: both screens' next refresh
    // What a draw sets, each written at the frame's cursor:
    // Slot +0x0C (0x0048AD94): the rectangle drawn in, on the target's buffer.
    virtual void setViewport(float x, float y, float w, float h);
    // Slot +0x10 (0x0048AD08): the rectangle nothing is drawn outside of, within the size the last applied target left
    // (LastScreen, +0x40 and +0x44).
    virtual void setScissor(float x, float y, float w, float h);
    virtual void setDepthTest(bool on);    // slot +0x14 (0x0048AF10)
    virtual void setDepthWrite(bool on);   // slot +0x18 (0x0048AFA8)
    virtual void setBlend(bool on);        // slot +0x28 (0x0048AE70)
    // Slot +0x50 (0x0048ADE4): which parts of a pixel are written.
    virtual void setColorWrite(bool red, bool green, bool blue, bool alpha);
    // Slot +0x60 (0x0048AFEC): with it on, every bit of the stencil may be written.
    virtual void setStencilTest(bool on);
    // Slot +0x64 (0x0048AF54): how a pixel's stencil is compared with `reference`, both cut to `mask`.
    virtual void setStencilCompare(uint8_t how, uint32_t reference, uint32_t mask);
    // Slot +0x68 (0x0048AEB8): what becomes of the stencil: the compare failed, the depth test failed, both passed.
    virtual void setStencilChange(uint8_t failed, uint8_t behind, uint8_t passed);
    enum Compare : uint8_t { kAlways = 1, kEqual = 2, kNotEqual = 3 };
    enum Change : uint8_t { kKeep = 0, kReplace = 2 };
    StateBlock block;             // +0x54
    uint32_t mD4 = 0, mD8 = 0, mDC = 0xF0, mE0 = 0x140;
    uint8_t mE4 = 1;
    uint32_t mE8 = 0, mEC = 0, mF0 = 0xF0, mF4 = 0x140, mF8 = 0x100, mFC = 0x140;
};

// 0x00499738 (vtable 0x006F70B0, 0x24 bytes): the memory hooks the manager gets when the framework's creation argument
// has no allocator: the banks' first and last addresses, over a heap of its own. Its allocate and free (0x004995A4 and
// 0x00499590) are not ported and stop the program; main always gives an allocator.
class FallbackHooks : public gpu::MemoryHooks {
public:
    static constexpr uint32_t k3dsSize = 0x24;
    explicit FallbackHooks(sead::Heap* heap);
    bool hasAllocate() const override { return true; }
    bool hasFree() const override { return true; }
    uint32_t allocate(uint32_t type, uint32_t kind, uint32_t id, uint32_t size) override;   // 0x004995A4
    void free(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) override;       // 0x00499590
    uint8_t m04 = 0;             // +0x04
    sead::Heap* heap;            // +0x08
    uint32_t m0C = 0, m10 = 0;   // +0x0C, +0x10: bank A's and bank B's first address
    uint32_t m14 = 0, m18 = 0;   // +0x14, +0x18: their last
    uint32_t m1C = 0, m20 = 0;   // +0x1C, +0x20
};

// 0x00600660: a VRAM bank's first address (as its start-up placed it), 0 for any other area.
uint32_t bankStart(uint32_t area);
// 0x00600660's answer with the VRAM flag (0x00715919) given as `flag`.
constexpr uint32_t bankStartWithFlag(uint32_t area, int8_t flag) {
    return area == nn::gx::kAreaVramA ? (flag ? 0x1F180000u : 0x1F000000u)
         : area == nn::gx::kAreaVramB ? (flag ? 0x1F380000u : 0x1F300000u)
                                      : 0;
}

// 0x0049AD24: the block callback the game sets: the framework's slot +0x8C, not ported.
void blockCallback(uint32_t blockId);

}  // namespace display
}  // namespace albw

#endif
