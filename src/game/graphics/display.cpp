// The objects around graphics memory, decompiled by hand (display.h).
#include "game/graphics/display.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/engine/viewport_math.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/gpu_frame.h"
#include "game/graphics/gpu_start.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sdk/gx.h"
#include "game/sead/thread.h"
#include "platform/gfx/record/draw_record.h"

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
    if (albw_gfx::record::told) {   // FIX (A): the original writes these words at the cursor (0x00561B30); here they only tell our renderer
        uint32_t words[20];
        writeScreenCommands(setup, words, 7, true);
    }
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

// 0x003CB588
void ScreenTarget::clear(uint32_t flags, const float color[4], float depth, uint8_t stencil) {
    setup.m10 = color[0];
    setup.m14 = color[1];
    setup.m18 = color[2];
    setup.m1C = color[3];
    setup.m34 = depth;
    setup.m38 = stencil;
    gpu::splitList();
    clearScreen(setup, flags & 7, false);
}

namespace {

// 0 to 1 as the original cuts it: below 0 is 0, and above 1 is told by the bits, so a NaN is 1 without its sign bit and
// itself with it.
float clampUnit(float v) {
    if (albw_fcmp_lo(v, 0.0f))
        return 0.0f;
    return albw_f32_bits_s(v) > 0x3F800000 ? 1.0f : v;
}

uint32_t colorByte(float v) { return albw_f32_to_u8(albw_vfp_mla(0.5f, clampUnit(v), 255.0f)); }

// A depth as `bits` bits: 0 for one of 0, an infinity or a NaN, else the top one from 1 up.
uint32_t depthWord(float v, uint32_t bits) {
    const uint32_t top = (1u << bits) - 1;
    if (albw_fcmp_ls(v, 0.0f) || (albw_f32_bits(v) << 1) >> 24 == 0xFF)
        return 0;
    const float scaled = v * float(1u << bits);
    return albw_f32_bits_s(scaled) < albw_f32_bits_s(float(1u << bits)) ? albw_f32_to_u32(scaled) : top;
}

}  // namespace

// 0x003CB5F0
void clearScreen(sead::ScreenSetup& s, uint32_t flags, bool split) {
    gpu::Fill color, depth;
    if (flags & 1) {
        const uint32_t pixels = uint32_t(s.m08) * uint32_t(s.m0C);
        const uint32_t r = colorByte(s.m10), g = colorByte(s.m14), b = colorByte(s.m18), a = colorByte(s.m1C);
        switch (s.m04) {
        case 0:
            color = {0, pixels * 4, r << 24 | g << 16 | b << 8 | a, 0x20};
            break;
        case 2:
            color = {0, pixels * 2, r >> 3 << 11 | g >> 3 << 6 | b >> 3 << 1 | (a > 0x7F ? 1u : 0u), 0x10};
            break;
        case 3:
            color = {0, pixels * 2, r >> 3 << 11 | g >> 2 << 5 | b >> 3, 0x10};
            break;
        case 4:
            color = {0, pixels * 2, r >> 4 << 12 | g >> 4 << 8 | b >> 4 << 4 | a >> 4, 0x10};
            break;
        }
        color.address = s.m00;
    }
    if (flags & 6) {
        const uint32_t pixels = uint32_t(s.m2C) * uint32_t(s.m30);
        if (albw_f32_bits_s(s.m34) > 0x3F800000)
            s.m34 = 1.0f;
        else if (albw_fcmp_lo(s.m34, 0.0f))
            s.m34 = 0.0f;
        switch (s.m28) {
        case 0:
            depth = {0, pixels * 2, depthWord(s.m34, 16), 0x10};
            break;
        case 2:
            depth = {0, pixels * 3, depthWord(s.m34, 24), 0x18};
            break;
        case 3:
            depth = {0, pixels * 4, depthWord(s.m34, 24) | uint32_t(s.m38) << 24, 0x20};
            break;
        }
        depth.address = s.m24;
    }
    if (!(flags & 3))
        return;
    if (split)
        gpu::appendRecord();
    gpu::appendFill(color, depth);
    if (albw_gfx::record::Listener* const told = albw_gfx::record::told) {
        albw_gfx::record::Fill f;
        constexpr uint32_t kSize = (1u << 23) - 1;   // the GPU keeps 23 bits of it
        if (color.address && color.size & kSize) {
            f.address = nn::gx::virtualToPhysical(color.address);
            f.width = uint32_t(s.m08);
            f.height = uint32_t(s.m0C);
            f.format = albw_gfx::TexFormat(s.m04);
            f.value = {uint8_t(colorByte(s.m10)), uint8_t(colorByte(s.m14)), uint8_t(colorByte(s.m18)), uint8_t(colorByte(s.m1C))};
            told->fill(f);
        }
        if (depth.address && depth.size & kSize) {
            f = {};
            f.address = nn::gx::virtualToPhysical(depth.address);
            f.width = uint32_t(s.m2C);
            f.height = uint32_t(s.m30);
            f.depth_stencil = true;
            f.depth_bits = s.m28 == 0 ? 16 : 24;
            f.depth = s.m34;
            f.stencil = s.m28 == 3 ? s.m38 : uint8_t(0);
            told->fill(f);
        }
    }
}

// 0x004964F8
void copyScreen(uint32_t bufferId, const sead::ScreenSetup& s, int32_t x, int32_t y, uint32_t scale, uint32_t flip) {
    // The picture formats of a color buffer's (+0x04): none for another number, which makes no copy.
    static const uint32_t kFormats[5] = {0x8058, 0, 0x8057, 0x8D62, 0x8056};
    gpu::selectBuffer(bufferId);
    gpu::PictureCopy c = {};
    gpu::queryBuffer(0x600, &c.dst);
    gpu::queryBuffer(0x601, &c.outFormat);
    gpu::queryBuffer(0x602, &c.outWidth);
    gpu::queryBuffer(0x603, &c.outHeight);
    const uint32_t line = uint32_t(s.m0C) - c.outHeight - uint32_t(y);
    c.src = s.m00 + (uint32_t(s.m08) * line + uint32_t(x)) * colorBytes(s.m04);
    gpu::splitList();
    c.width = uint32_t(s.m08);
    c.height = uint32_t(s.m0C);
    c.format = s.m04 < 5 ? kFormats[s.m04] : 0;
    c.scale = scale;
    c.flip = flip;
    c.block = s.m05 ? 0x20 : 8;
    gpu::appendPictureCopy(c);
    if (albw_gfx::record::told && c.format && c.dst && c.width && c.height && c.outWidth && c.outHeight && scale >= 0x500 && scale <= 0x502) {
        albw_gfx::record::Copy t;
        t.from = nn::gx::virtualToPhysical(c.src);
        t.to = nn::gx::virtualToPhysical(c.dst);
        t.from_width = uint16_t(c.width);
        t.from_height = uint16_t(c.height);
        t.to_width = uint16_t(c.outWidth);
        t.to_height = uint16_t(c.outHeight);
        t.from_format = albw_gfx::TexFormat(s.m04);
        t.to_format = albw_gfx::TexFormat::RGB8;   // 0x8051, a screen's own usual one
        for (int k = 0; k < 5; ++k)
            if (kFormats[k] == c.outFormat)
                t.to_format = albw_gfx::TexFormat(k);
        t.flip = flip != 0;
        t.half_width = scale != 0x500;
        t.half_height = scale == 0x502;
        albw_gfx::record::told->copy(t);
    }
}

ScreenTarget* currentTarget() { return gCurrentTarget; }
void clearTarget() { gCurrentTarget = nullptr; }

const LastScreen& lastScreen() { return gLastScreen; }

// 0x00323158
void clearLastScreen(uint32_t flags, bool split) {
    LastScreen& l = gLastScreen;
    sead::ScreenSetup s;
    s.m00 = l.m00;
    s.m04 = l.m04;
    s.m08 = l.m08;
    s.m0C = l.m0C;
    s.m10 = l.m10;
    s.m14 = l.m14;
    s.m18 = l.m18;
    s.m1C = l.m1C;
    s.m24 = l.m24;
    s.m28 = l.m28;
    s.m2C = l.m2C;
    s.m30 = l.m30;
    s.m34 = l.m34;
    s.m38 = l.m38;
    clearScreen(s, flags, split);
    l.m34 = s.m34;
}

// 0x00561B30
uint32_t* writeScreenCommands(const sead::ScreenSetup& s, uint32_t* out, uint32_t flags, bool first) {
    using namespace albw_gfx::record;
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
        tell(ColorBuffer{nn::gx::virtualToPhysical(s.m00), albw_gfx::TexFormat(s.m04)});
    }
    if (flags & 6) {
        out[0] = s.m28;
        out[1] = 0x000F0116;
        out[2] = nn::gx::virtualToPhysical(s.m24) >> 3;
        out[3] = 0x000F011C;
        out += 4;
        tell(DepthBuffer{nn::gx::virtualToPhysical(s.m24), uint8_t(s.m28 == 0 ? 16 : 24), s.m28 == 3});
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
    tell(TargetSize{uint16_t(s.m40), uint16_t(s.m44)});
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
    if (albw_gfx::record::told) {   // FIX (A): as in ScreenTarget::apply, with 0x00561C34
        uint32_t words[128];
        stateBlockCommands(state.block, words, true);
    }
    release();
}

DisplayState* DisplayState::sInstance;   // 0x00715160

// 0x0048B040
DisplayState::DisplayState(uint32_t address3ds) : Guarded(address3ds) {}

void DisplayState::waitForRefresh() { gpu::waitForVBlank(0x402); }

DisplayState::~DisplayState() { notPorted(0x0049F410); }

namespace {

// What each of the next does: the commands `write` makes put at the frame's cursor, which goes past them. `pc` is the
// writer's first store.
template <class Write>
void putCommands(uint32_t pc, const Write& write) {
    uint32_t words[128];
    const uint32_t count = uint32_t(write(words) - words);
    std::memcpy(gpu::commandSpace(st().cursor, count, pc), words, 4 * count);
    gpu::advanceCursor(4 * count);
}

}  // namespace

// 0x0057EAC0
void RenderStateObject::writeCommands() const {
    putCommands(0x00561FC4, [&](uint32_t* out) { return stateBlockCommands(block, out, true); });   // 0x00561C34
}

// 0x0048AD94
void DisplayState::setViewport(float x, float y, float w, float h) {
    mD4 = uint32_t(albw_f32_to_s32(x));
    mD8 = uint32_t(albw_f32_to_s32(y));
    mDC = uint32_t(albw_f32_to_s32(w));
    mE0 = uint32_t(albw_f32_to_s32(h));
    putCommands(0x00563BB4, [&](uint32_t* out) {
        const uint32_t rect[4] = {mD4, mD8, mDC, mE0};
        viewport_commands(reinterpret_cast<const uint8_t*>(rect), out);   // 0x00563A5C
        return out + 10;
    });
}

// 0x0048AD08
void DisplayState::setScissor(float x, float y, float w, float h) {
    mE8 = uint32_t(albw_f32_to_s32(x));
    mEC = uint32_t(albw_f32_to_s32(y));
    mF0 = uint32_t(albw_f32_to_s32(w));
    mF4 = uint32_t(albw_f32_to_s32(h));
    mF8 = uint32_t(lastScreen().m40);   // 0x0079DFA4
    mFC = uint32_t(lastScreen().m44);
    putCommands(0x005631A8, [&](uint32_t* out) {
        Scissor s;
        s.enabled = mE4;
        s.x = int32_t(mE8);
        s.y = int32_t(mEC);
        s.w = int32_t(mF0);
        s.h = int32_t(mF4);
        s.limitX = int32_t(mF8);
        s.limitY = int32_t(mFC);
        return scissorCommands(s, out);   // 0x00563170
    });
}

// 0x0048AF10
void DisplayState::setDepthTest(bool on) {
    block.m54 = on;
    putCommands(0x005624FC, [&](uint32_t* out) { return depthCommands(block, out, true); });   // 0x00562488
}

// 0x0048AFA8
void DisplayState::setDepthWrite(bool on) {
    block.m55 = on;
    putCommands(0x005624FC, [&](uint32_t* out) { return depthCommands(block, out, true); });
}

// 0x0048AE70
void DisplayState::setBlend(bool on) {
    block.m00 = on;
    putCommands(0x00561ECC, [&](uint32_t* out) { return blendCommands(block, out, true); });   // 0x00561EB4
}

// 0x0048ADE4
void DisplayState::setColorWrite(bool red, bool green, bool blue, bool alpha) {
    block.m50 = uint8_t(red | green << 1 | blue << 2 | alpha << 3);
    putCommands(0x00562294, [&](uint32_t* out) { return writeMaskCommands(block, out, true); });   // 0x00562280
}

// 0x0048AFEC
void DisplayState::setStencilTest(bool on) {
    block.m38 = on;
    block.m39 = on ? 0xFF : 0;
    putCommands(0x00561E5C, [&](uint32_t* out) { return stencilCommands(block, out, true); });   // 0x00561E28
}

// 0x0048AF54
void DisplayState::setStencilCompare(uint8_t how, uint32_t reference, uint32_t mask) {
    block.m3C = how;
    block.m40 = reference;
    block.m44 = mask;
    putCommands(0x00561E5C, [&](uint32_t* out) { return stencilCommands(block, out, true); });
}

// 0x0048AEB8
void DisplayState::setStencilChange(uint8_t failed, uint8_t behind, uint8_t passed) {
    block.m48 = failed;
    block.m49 = behind;
    block.m4A = passed;
    putCommands(0x00561E5C, [&](uint32_t* out) { return stencilCommands(block, out, true); });
}

// 0x00600660
uint32_t bankStart(uint32_t area) { return bankStartWithFlag(area, nn::gx::vramFlag()); }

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
