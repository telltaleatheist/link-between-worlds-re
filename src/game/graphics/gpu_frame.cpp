// The GPU manager's part of a frame's end, decompiled by hand (gpu_frame.h).
#include "game/graphics/gpu_frame.h"

#include <algorithm>

#include "game/common/not_ported.h"
#include "game/graphics/gpu_memory.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/gx.h"

namespace albw {
namespace gpu {

// 0x006017F0
void waitForList() {
    State& s = State::instance();
    const uint64_t start = s.timeoutTicks != 0 ? nn::os::GetSystemTick() : 0;   // 0x00115F28
    while (s.m11 != 0) {
        if (s.timeoutTicks != 0) {
            const uint64_t passed = nn::os::GetSystemTick() - start;
            if (static_cast<int64_t>(s.timeoutTicks) < static_cast<int64_t>(passed)) {
                if (s.timeoutCallback)
                    s.timeoutCallback();
                return;
            }
        }
        driver().waitForGpu();   // FIX (A)
    }
}

// 0x00601600
void stopList() {
    State& s = State::instance();
    if (!s.listBlock)
        return;
    driver().lockQueue();
    if (s.m11 == 0)
        s.m12 = 0;
    else
        markListBlockRecord(0x00601640);
    driver().unlockQueue();
}

// 0x005FF760
void resetBlock() {
    State& s = State::instance();
    BlockNode* const b = s.current;
    if (!b || (b->base == 0 && b->recordsAddress == 0))
        return;
    const uint64_t records = 28ull * b->recordCount;
    if (records != 0) {
        const uint64_t at = uint64_t(b->recordsAddress) - b->base;
        if (b->recordsAddress < b->base || at + records > b->memory.size())   // FIX (A)
            originalFaults(0x005FF79C, "records cleared outside the block's memory");
        std::fill_n(b->memory.begin() + int64_t(at), records, uint8_t(0));
    }
    b->used = b->m10 = b->recordCount = b->recordIndex = b->m14 = b->m24 = b->m34 = b->m30 = 0;
    s.cursor = b->base;
    s.end = b->base + b->size;
}

// 0x00601658
void showPictures(uint32_t code) {
    State& s = State::instance();
    // Where a picture starts: `lines` counted from the end of its buffer.
    const auto start = [](const BufferNode& b, uint32_t bytes, uint32_t lines, uint32_t x, uint32_t y) {
        return bytes * (b.count1 * (b.count2 - lines - y) + x) + b.address;
    };
    const uint32_t lines[2] = {nn::gx::sDisplay.topWidth, nn::gx::sDisplay.m0C};
    for (uint32_t i = 0; i < 2; ++i) {
        if (code != 0x400 + i && code != 0x402)
            continue;
        const BufferNode* const b = s.active[i];
        if (!b)   // FIX (A)
            originalFaults(0x00601690, "no active buffer to show: its format is read through null");
        uint32_t format = 0, bytes = 0;
        pictureFormat(b->type, &format, &bytes);
        GpuDriver::Picture p;
        p.screen = i;
        p.buffer = s.nextPicture[i];
        p.left = start(*b, bytes, lines[i], s.pictureX[i], s.pictureY[i]);
        p.right = 0;
        p.stride = b->count1 * bytes;
        p.format = format | (b->memoryType == 0x10000 ? 0x100 : 0x300);
        if (i == 0 && nn::gx::sDisplay.mode == 0x702) {
            const BufferNode* const right = s.active[2];
            if (!right)   // FIX (A)
                originalFaults(0x00601790, "no active buffer for the right eye: its size is read through null");
            p.right = start(*right, bytes, lines[0], s.pictureX[2], s.pictureY[2]);
            p.format |= 0x20;
        } else if (i == 0 && nn::gx::sDisplay.mode != 0x701) {
            p.format |= 0x40;
        }
        driver().showPicture(p);   // 0x00601934; FIX (A)
        s.nextPicture[i] = s.nextPicture[i] == 0 ? 1 : 0;
    }
}

// 0x0060188C
void waitForVBlank(uint32_t code) {
    const State& s = State::instance();
    const int32_t top = s.vblanks[0], bottom = s.vblanks[1];
    if (code < 0x400 || code > 0x402)   // FIX (A)
        stopProgram(kExitAllThreadsWait, "a refresh waited for that is no screen's: the original waits for ever");
    const auto waiting = [&] {
        const bool topSame = s.vblanks[0] == top, bottomSame = s.vblanks[1] == bottom;
        return code == 0x400 ? topSame : code == 0x401 ? bottomSame : topSame || bottomSame;
    };
    while (waiting())
        driver().waitForRefresh();   // FIX (A)
}

}  // namespace gpu
}  // namespace albw
