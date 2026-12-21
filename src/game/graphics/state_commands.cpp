#include "game/graphics/state_commands.h"

namespace albw {
namespace display {

namespace {

constexpr uint32_t kFiller = 0xEAD0FEAD;

uint32_t* fill(uint32_t* out, int words) {
    for (int i = 0; i < words; ++i)
        *out++ = kFiller;
    return out;
}

}  // namespace

// 0x003CD000
uint32_t* fixedCommands(uint32_t* out, uint32_t useFlag, uint32_t value) {
    *out++ = useFlag ? 0x300u : value << 8;
    *out++ = 0x0002025E;
    *out++ = 0;
    *out++ = 0x00900251;
    out = fill(out, 10);
    *out++ = 0;
    *out++ = 0x01D00200;
    out = fill(out, 30);
    *out++ = useFlag ? 2u : 0u;
    *out++ = 0x00010229;
    *out++ = 0;
    *out++ = 0x01D00200;
    out = fill(out, 30);
    *out++ = useFlag;
    *out++ = 0x00010244;
    return out;
}

// 0x00561EB4
uint32_t* blendCommands(const StateBlock& b, uint32_t* out, bool more) {
    *out++ = 0x00E40100;
    *out++ = 0x00030100;
    if (b.m00 == 0) {
        *out++ = 0x01010000;
        *out++ = 0x000F0101;
    } else {
        *out++ = uint32_t(b.m01) | uint32_t(b.m02) << 8 | uint32_t(b.m03) << 16 | uint32_t(b.m05) << 20 |
                 uint32_t(b.m04) << 24 | uint32_t(b.m06) << 28;
        *out++ = 0x000F0101;
        *out++ = 6;
        *out++ = 0x000F0102;
        // One unaligned word load of the bytes +7 to +0x0A.
        *out++ = uint32_t(b.m07) | uint32_t(b.m08) << 8 | uint32_t(b.m09) << 16 | uint32_t(b.m0A) << 24;
        *out++ = 0x000F0103;
    }
    if (!more)
        return out;
    return writeMaskCommands(*b.m0C->m7C, out, true);
}

// 0x00562280
uint32_t* writeMaskCommands(const StateBlock& s, uint32_t* out, bool head) {
    if (head) {
        *out++ = 1;
        *out++ = 0x000F0111;
        *out++ = 1;
        *out++ = 0x000F0110;
    }
    if (s.m18 != 0) {
        const uint32_t words[8] = {0xF, 0x00010112, 0xF, 0x00010113, 0, 0x00010114, 0, 0x00010115};
        for (uint32_t w : words)
            *out++ = w;
        return out;
    }
    uint32_t color;
    if (s.m50 == 0) {
        color = 0;
    } else if (s.m50 != 0xF) {
        color = 0xF;
    } else {
        bool full = false;
        if (s.m00 != 0) {
            const uint8_t a = s.m03, c = s.m04;
            full = s.m05 != 0 || s.m06 != 0 || a == 4 || a == 5 || a == 8 || a == 9 || a == 0xE || c == 4 || c == 5 ||
                   c == 8 || c == 9 || c == 0xE;
        }
        if (full)
            color = 0xF;
        else if (s.m10 == 0)
            color = 0;
        else
            color = s.m11 == 0 || s.m11 == 3 || s.m11 == 4 || s.m11 == 5 ? 0 : 0xF;
    }
    *out++ = color;
    *out++ = 0x00010112;
    *out++ = s.m50 != 0 ? 0xFu : 0u;
    *out++ = 0x00010113;
    uint32_t read = 0, write = 0;
    if (s.m54 != 0) {
        if (s.m55 != 0)
            read = write = 2;
        else if (s.m50 != 0)
            read = 2;
    }
    if (s.m38 != 0) {
        if (s.m39 != 0) {
            read |= 1;
            write |= 1;
        } else if (s.m50 != 0) {
            read |= 1;
        }
    }
    *out++ = read;
    *out++ = 0x00010114;
    *out++ = write;
    *out++ = 0x00010115;
    return out;
}

// 0x00562488
uint32_t* depthCommands(const StateBlock& b, uint32_t* out, bool more) {
    const uint8_t mask = b.m58->m50;
    uint32_t v = (b.m54 != 0 ? 1u : 0u) | uint32_t(b.m56) << 4;
    v |= (mask & 1) ? 0x100u : 0u;
    v |= (mask & 2) ? 0x200u : 0u;
    v |= (mask & 4) ? 0x400u : 0u;
    v |= (mask & 8) ? 0x800u : 0u;
    v |= b.m55 != 0 ? 0x1000u : 0u;
    *out++ = v;
    *out++ = 0x000F0107;
    if (!more)
        return out;
    return writeMaskCommands(*b.m58->m7C, out, true);
}

// 0x003CD350
uint32_t* lightingHeadCommands(uint32_t* out, bool head) {
    if (head) {
        *out++ = 0;
        *out++ = 0x00200080;
        *out++ = 0;
        *out++ = 0;
    }
    *out++ = 0x13000;
    *out++ = 0x000F0080;
    return out;
}

// 0x003CBC1C
uint32_t* lightingEnableCommands(uint32_t* out, bool head) {
    if (head) {
        *out++ = 0;
        *out++ = 0x00200080;
        *out++ = 0;
        *out++ = 0;
    }
    *out++ = 0;
    *out++ = 0x000F008F;
    *out++ = 1;
    *out++ = 0x000F01C6;
    *out++ = 0;
    *out++ = 0x000F01C2;
    return out;
}

}  // namespace display
}  // namespace albw
