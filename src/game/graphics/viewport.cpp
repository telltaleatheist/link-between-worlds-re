// The viewports (viewport.h), decompiled by hand.
#include "game/graphics/viewport.h"

#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/not_ported.h"
#include "game/engine/viewport_math.h"
#include "game/graphics/display.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/render_mgr.h"
#include "game/sead/heap.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

uint8_t gDevicePosture = 1;   // 0x00715164

namespace {

constexpr float kMax = 3.40282347e+38f;   // 0x7F7FFFFF

// 0x0074F838: room for the longest list made here (10 + 4 words, 2 of padding, 2 to end); the original's size is not
// known.
uint32_t gScratch[0x40];

}  // namespace

const uint32_t* commandScratch() { return gScratch; }

// 0x004A064C
Viewport::Viewport(const ScreenTarget& target) : min{kMax, kMax}, max{-kMax, -kMax}, posture(gDevicePosture) {
    setByTarget(target);
}

// 0x004A05A0
void Viewport::setByTarget(const ScreenTarget& target) {
    float a, b;
    switch (posture) {
    case 0: case 3: case 4: case 5:
        a = target.m04;
        b = target.m08;
        break;
    case 1: case 2:
        a = target.m08;
        b = target.m04;
        break;
    default:
        return;
    }
    // vcmpe 0, a then lo: 0 below a (a NaN takes the other way)
    if (albw_fcmp_lo(0.0f, a)) {
        min[0] = 0.0f;
        max[0] = a;
    } else {
        min[0] = a;
        max[0] = 0.0f;
    }
    if (albw_fcmp_lo(0.0f, b)) {
        min[1] = 0.0f;
        max[1] = b;
    } else {
        min[1] = b;
        max[1] = 0.0f;
    }
}

// 0x00580AE8
void Viewport::positionOn(const ScreenTarget& target, float out[2]) const {
    out[0] = min[0];
    out[1] = min[1];
    const float w = max[0] - min[0];
    const float h = max[1] - min[1];
    switch (posture) {
    case 1:
        out[0] = min[1];
        out[1] = (target.m08 - w) - min[0];
        break;
    case 2:
        out[0] = (target.m04 - h) - min[1];
        out[1] = min[0];
        break;
    case 3:
        out[0] = (target.m04 - w) - min[0];
        out[1] = (target.m08 - h) - min[1];
        break;
    case 4:
        out[0] = (target.m04 - w) - min[0];
        break;
    case 5:
        out[1] = (target.m08 - h) - min[1];
        break;
    default:
        break;
    }
    out[0] = out[0] / target.m04;
    out[1] = out[1] / target.m08;
    out[0] = (target.rect[2] - target.rect[0]) * out[0];
    out[1] = (target.rect[3] - target.rect[1]) * out[1];
    out[0] = out[0] + target.rect[0];
    out[1] = out[1] + target.rect[1];
}

// 0x00580C50
void Viewport::sizeOn(const ScreenTarget& target, float out[2]) const {
    out[0] = max[0] - min[0];
    out[1] = max[1] - min[1];
    if (posture == 1 || posture == 2) {
        const float w = out[0];
        out[0] = out[1];
        out[1] = w;
    }
    out[0] = out[0] / target.m04;
    out[1] = out[1] / target.m08;
    out[0] = (target.rect[2] - target.rect[0]) * out[0];
    out[1] = (target.rect[3] - target.rect[1]) * out[1];
}

// 0x00580CE4
void Viewport::apply(const Viewport* viewport) {
    const ScreenTarget* const target = currentTarget();   // 0x00715148
    if (!target)
        return;
    if (!viewport)
        originalFaults(0x00580AE8, "no viewport: its corner read through null");
    float at[2], size[2];
    viewport->positionOn(*target, at);
    viewport->sizeOn(*target, size);
    DisplayState* const state = DisplayState::sInstance;   // 0x00715160
    if (!state)
        originalFaults(0x00580D28, "no display state: its vtable read through null");
    state->setViewport(at[0], at[1], size[0], size[1]);
    state->setScissor(at[0], at[1], size[0], size[1]);
}

// 0x00563170
uint32_t* scissorCommands(const Scissor& s, uint32_t* out) {
    const int32_t x1 = int32_t(uint32_t(s.x) + uint32_t(s.w) - 1);
    const int32_t y1 = int32_t(uint32_t(s.y) + uint32_t(s.h) - 1);
    out[0] = s.enabled ? 3 : 0;
    out[1] = 0x802F0065;
    int32_t x = s.x;
    if (x < 0)
        x = 0;
    else if (s.limitX <= x)
        x = int32_t(uint32_t(s.limitX) - 1);
    uint32_t first = 0;
    if (s.y >= 0) {
        int32_t y = s.y;
        if (s.limitY <= y)
            y = int32_t(uint32_t(s.limitY) - 1);
        first = uint32_t(y) << 16;
    }
    out[2] = first | uint32_t(x);
    out[3] = x1 < 0 ? 0 : uint32_t(x1) | uint32_t(y1 < 0 ? 0 : y1) << 16;
    using albw_gfx::record::ScissorMode;
    albw_gfx::record::tell(albw_gfx::record::Scissor{s.enabled ? ScissorMode::Inside : ScissorMode::Off, uint16_t(out[2]), uint16_t(out[2] >> 16),
                                                     uint16_t(out[3]), uint16_t(out[3] >> 16)});
    return out + 4;
}

uint32_t* padCommands(uint32_t* out, const uint32_t* start) {
    const uint32_t bytes = (uint32_t(out - start) * 4 & ~3u) + 8;
    if (bytes & 0xF)
        for (uint32_t k = 4 - ((bytes >> 2) & 3); k; --k)
            *out++ = 0;
    return out;
}

// 0x003CC030
uint32_t* endCommands(uint32_t* out, bool flag) {
    out[0] = 1;
    out[1] = (flag ? 0x23D : 0x23C) | 0xF0000;
    return out + 2;
}

void RenderViewport::checkTarget(const ScreenTarget* target) {
    if (target)
        return;
    const uint8_t posture = gDevicePosture;
    const uint32_t at = posture == 1 || posture == 2 ? 0x004A0614 : posture < 6 ? 0x004A05D0 : 0x00580BEC;
    originalFaults(at, "no screen target for the layer: its size is read through null");
}

// 0x0016E5A0
RenderViewport::RenderViewport(const ScreenTarget& target, bool vram) : Viewport(target) {
    float origin[2], size[2];
    positionOn(target, origin);
    sizeOn(target, size);
    rect[0] = albw_f32_to_s32(origin[0]);
    rect[1] = albw_f32_to_s32(origin[1]);
    rect[2] = int32_t(albw_f32_to_u32(size[0]));
    rect[3] = int32_t(albw_f32_to_u32(size[1]));
    scissor.x = rect[0];
    scissor.y = rect[1];
    scissor.w = rect[2];
    scissor.h = rect[3];
    scissor.limitX = albw_f32_to_s32(size[0]);
    scissor.limitY = albw_f32_to_s32(size[1]);

    albw_gfx::record::tell_list_begins();
    uint8_t rectBytes[16];
    std::memcpy(rectBytes, rect, sizeof rectBytes);
    viewport_commands(rectBytes, gScratch);   // 0x00563A5C
    uint32_t* end = scissorCommands(scissor, gScratch + 10);
    const uint32_t withEnd = ((uint32_t(end - gScratch) * 4) & ~3u) + 8;
    if (withEnd & 0xF) {
        const int32_t pad = 4 - int32_t((withEnd >> 2) & 3);
        for (int32_t i = 0; i < pad; ++i)
            *end++ = 0;
    }
    end = endCommands(end, true);
    words = uint32_t(int32_t(uint32_t(end - gScratch) * 4) >> 2);
    const uint32_t bytes = words << 2;
    if (vram) {
        GxAllocator* gx = GxAllocator::sInstance;
        if (!gx)
            originalFaults(0x001B7A10, "no graphics allocator: its bank A region is read through null");
        const uint32_t at = gx->allocateVram(bytes, 0x10, 2);
        commandsVram = bytes ? (at + 0xF) & ~0xFu : 0;
        RenderMgr::uploadToVram(gScratch, kCommandScratch3ds, at, bytes);   // 0x00504ED0
        albw_gfx::record::tell_list_ends(commandsVram);
    } else {
        void* block = sead::allocFromHeap(bytes, nullptr, 0x10, bytes);   // 0x0058FAAC
        if (!block && bytes)
            originalFaults(0x0010E3C4, "no room for a viewport's commands: they are copied to null");
        if (block)
            std::memcpy(block, gScratch, bytes);   // 0x0010E3C4
        commands = static_cast<uint32_t*>(block);
        albw_gfx::record::tell_list_ends(block ? sead::Heap::address3dsOf(block) : 0);
    }
}

}  // namespace display
}  // namespace albw
