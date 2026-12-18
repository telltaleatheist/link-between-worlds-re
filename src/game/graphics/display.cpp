// The objects around graphics memory, decompiled by hand (display.h).
#include "game/graphics/display.h"

#include <cstring>

#include "game/common/not_ported.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/gpu_start.h"
#include "game/sdk/gx.h"
#include "game/sead/thread.h"

namespace albw {
namespace display {

namespace {

ScreenTarget* gCurrentTarget;        // 0x00715148
LastScreen gLastScreen;              // 0x0079DF64 (zeros in the original until the first target is applied)

constexpr uint32_t kBufferKind = 0x103;

gpu::State& st() { return gpu::State::instance(); }

// A buffer's bytes per pixel: the colour buffer's formats 2, 3 and 4 are 2 bytes, every other 4; the depth buffer's
// format 0 is 2, 2 is 3, every other 4.
uint32_t colorBytes(uint32_t fmt) { return (fmt == 2 || fmt == 3 || fmt == 4) ? 2 : 4; }
uint32_t depthBytes(uint32_t fmt) { return fmt == 0 ? 2 : fmt == 2 ? 3 : 4; }

}  // namespace

// 0x004963EC
void setUpScreenBuffers(sead::ScreenSetup& s, int32_t w, int32_t h, uint32_t typeA, uint32_t fmtA, uint32_t typeB,
                        uint32_t fmtB) {
    gpu::MemoryHooks* hooks = gpu::hooksObject();
    if (!hooks)
        originalFaults(0x00496450, "no memory hooks object: the original calls its vtable through a null pointer");
    s.m00 = hooks->allocate(typeA, kBufferKind, 0, colorBytes(fmtA) * uint32_t(w) * uint32_t(h));
    s.m04 = uint8_t(fmtA);
    s.m05 = 0;
    s.m08 = w;
    s.m0C = h;
    s.m24 = hooks->allocate(typeB, kBufferKind, 0, depthBytes(fmtB) * uint32_t(w) * uint32_t(h));
    s.m28 = uint8_t(fmtB);
    s.m2C = w;
    s.m30 = h;
    s.m40 = w;
    s.m44 = h;
}

// 0x003CBB00
StateBlock::StateBlock() : m0C(this), m14(this), m2C(this), m34(this), m4C(this), m58(this), m60(this), m7C(this) {}

// 0x00491260
RenderStateObject::RenderStateObject() {
    block.m00 = 1;    // +0x68
    block.m32 = 6;    // +0x9A
    block.m50 = 0xF;  // +0xB8
    block.m3C = 0;    // +0xA4
    block.m44 = 0xFFFFFFFF;   // +0xAC
    block.m56 = 5;    // +0xBE
}

// 0x00490304
ScreenTarget::ScreenTarget(float x, float y, float w, float h, const float size[2], const sead::ScreenSetup& s)
    : m04(size[1]), m08(size[0]), setup(s) {
    const float x1 = x + w;
    const float y1 = y + h;
    if (x < x1) {   // vcmpe: an unordered pair (a NaN) is not "less"
        rect[0] = x;
        rect[2] = x1;
    } else {
        rect[0] = x1;
        rect[2] = x;
    }
    if (y < y1) {
        rect[1] = y;
        rect[3] = y1;
    } else {
        rect[1] = y1;
        rect[3] = y;
    }
}

// 0x0057E870
void ScreenTarget::apply() {
    const sead::ScreenSetup& n = setup;
    LastScreen& o = gLastScreen;
    if (o.m00 == n.m00 && o.m04 == n.m04 && o.m05 == n.m05 && o.m08 == n.m08 && o.m0C == n.m0C && o.m24 == n.m24 &&
        o.m28 == n.m28 && o.m2C == n.m2C && o.m30 == n.m30 && o.m40 == n.m40 && o.m44 == n.m44)
        return;
    if (gpu::GpuDriver* d = st().driver)
        d->applyScreen(setup);
    o.m00 = n.m00;
    o.m04 = n.m04;
    o.m05 = n.m05;
    o.m08 = n.m08;
    o.m0C = n.m0C;
    o.m10 = n.m10;
    o.m14 = n.m14;
    o.m18 = n.m18;
    o.m1C = n.m1C;
    o.m24 = n.m24;
    o.m28 = n.m28;
    o.m2C = n.m2C;
    o.m30 = n.m30;
    o.m34 = n.m34;
    o.m38 = n.m38;
    o.m40 = n.m40;
    o.m44 = n.m44;
}

// 0x0057D740
void selectTarget(ScreenTarget* target) {
    if (!target)
        originalFaults(0x0057D748, "no screen target: the original reads its vtable through a null pointer");
    target->apply();
    gCurrentTarget = target;
}

ScreenTarget* currentTarget() { return gCurrentTarget; }

const LastScreen& lastScreen() { return gLastScreen; }

// 0x00561B30
uint32_t* writeScreenCommands(const sead::ScreenSetup& s, uint32_t* out, uint32_t flags, bool first) {
    if (!out)
        originalFaults(0x00561B50, "no buffer: the original writes through a null pointer");
    if (first) {
        out[0] = 1;
        out[1] = 0x000F0111;
        out[2] = 1;
        out[3] = 0x000F0110;
        out += 4;
    }
    if (flags & 1) {
        out[0] = (s.m04 == 0 ? 2u : 0u) | (uint32_t(s.m04) << 16);
        out[1] = 0x000F0117;
        out[2] = nn::gx::virtualToPhysical(s.m00) >> 3;   // 0x001139F8
        out[3] = 0x000F011D;
        out += 4;
    }
    if (flags & 6) {
        out[0] = s.m28;
        out[1] = 0x000F0116;
        out[2] = nn::gx::virtualToPhysical(s.m24) >> 3;
        out[3] = 0x000F011C;
        out += 4;
    }
    const uint32_t size = uint32_t(s.m40) | (0xFFFFF000u + (uint32_t(s.m44) << 12)) | 0x01000000u;
    out[0] = size;
    out[1] = 0x000F011E;
    out[2] = size;
    out[3] = 0x000F006E;
    out[4] = 1;
    out[5] = 0x000F0111;
    out[6] = 1;
    out[7] = 0x000F0110;
    return out + 8;
}

// 0x0049F3DC
Guarded::Guarded(uint32_t address3ds) : sead::IDisposer(address3ds), lock(address3ds + 0x18) {}

// 0x0010E0E0
void Guarded::acquire() {
    if (override_) {
        override_(true);
        return;
    }
    sead::ThreadMgr* threads = sead::ThreadMgr::sInstance;
    if (!threads)
        originalFaults(0x0010E298, "no thread manager: the original reads its TLS slot through a null pointer");
    sead::Thread* me = threads->getCurrentThread();
    if (owner == me && count > 0) {
        count += 1;
        return;
    }
    lock.lock();
    onEnter();
    owner = me;
    count = 1;
}

// 0x0010E15C
void Guarded::release() {
    if (override_) {
        override_(false);
        return;
    }
    sead::ThreadMgr* threads = sead::ThreadMgr::sInstance;
    if (!threads)
        originalFaults(0x0010E298, "no thread manager: the original reads its TLS slot through a null pointer");
    (void)threads->getCurrentThread();
    count -= 1;
    if (count == 0) {
        owner = nullptr;
        onLeave();
        lock.unlock();
    }
}

// 0x0049F2C4
void Guarded::updateRenderState() {
    acquire();
    onUpdate();
    RenderStateObject state;
    if (gpu::GpuDriver* d = st().driver)
        d->applyRenderState(state);
    release();
}

DisplayState* DisplayState::sInstance;   // 0x00715160

// 0x0048B040
DisplayState::DisplayState(uint32_t address3ds) : Guarded(address3ds) {}

DisplayState::~DisplayState() { notPorted(0x0049F410); }

// 0x00600660: a VRAM bank's first address, 0 for any other area.
static uint32_t bankStart(uint32_t area) {
    if (area == nn::gx::kAreaVramA)
        return nn::gx::vramFlag() ? 0x1F180000u : 0x1F000000u;
    if (area == nn::gx::kAreaVramB)
        return nn::gx::vramFlag() ? 0x1F380000u : 0x1F300000u;
    return 0;
}

// 0x00499738
FallbackHooks::FallbackHooks(sead::Heap* heap_) : heap(heap_) {
    m0C = bankStart(nn::gx::kAreaVramA);
    m10 = bankStart(nn::gx::kAreaVramB);
    m14 = nn::gx::vramAreaEnd(nn::gx::kAreaVramA);
    m18 = nn::gx::vramAreaEnd(nn::gx::kAreaVramB);
}

uint32_t FallbackHooks::allocate(uint32_t, uint32_t, uint32_t, uint32_t) { notPorted(0x004995A4); }
void FallbackHooks::free(uint32_t, uint32_t, uint32_t, uint32_t) { notPorted(0x00499590); }

// 0x0049AD24
void blockCallback(uint32_t) { notPorted(0x00322BBC); }

}  // namespace display
}  // namespace albw
