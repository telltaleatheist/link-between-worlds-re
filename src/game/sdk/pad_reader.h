// nn::hid's pad reader as the game's code reaches it, decompiled by hand (docs/input.md, "The pad read"): the newest
// buttons and Circle Pad from the HID layer, the Circle Pad held inside a clamp, the buttons' edges worked out, and the
// Circle Pad made a stick from -1 to 1. Only the HID layer's own read (0x003E5F2C) and three bytes of the system's
// state are the platform's (game/sdk/input_library.h).
#ifndef ALBW_GAME_SDK_PAD_READER_H
#define ALBW_GAME_SDK_PAD_READER_H

#include <cstdint>

#include "game/sdk/input_library.h"

namespace albw {

// The Circle Pad's clamp (0x24 bytes at +0xC of the reader), as 0x003D4CD4 sets it up. Each mode has its own minimum
// and maximum: 0 a circle (the set-up's), 1 a cross, 2 a square dead zone. The last three floats are the stick's
// calibration, which 0x003D49C4 moves each frame.
struct StickClamp {
    static constexpr uint32_t k3dsSize = 0x24;

    // 0x003D4CD4: minimums 40, 36 and 40, maximums 145, the mode 0, the stick's range 141, then 1.5, 141.0 and zeros.
    StickClamp();

    // 0x003D4978: the circle's minimum at least 40, the cross's at least 36, every maximum at most 145. The square's
    // minimum is left as it is (its clamp does not read it).
    void limit();
    // 0x003D4C40: `rawX` and `rawY` held inside the mode's clamp, put in `x` and `y`. A mode above 2 leaves them.
    void apply(int16_t* x, int16_t* y, int16_t rawX, int16_t rawY) const;
    // 0x003D49C4: the clamped Circle Pad as a stick: its direction, scaled by how far it is past the dead zone
    // against the radius the calibration has learned, at most 1 long.
    void normalize(float* x, float* y, int16_t clampedX, int16_t clampedY);

    int16_t minimum[3];     // +0x00: by mode
    int16_t maximum[3];     // +0x06
    uint8_t mode;           // +0x0C
    int16_t range;          // +0x0E: the stick's full travel, from which each mode's minimum is taken
    float scale;            // +0x10: how far past the range the learned radius may grow (above 1 only)
    float radius;           // +0x14: the learned radius, between the range and the range times `scale`
    float speed;            // +0x18: how fast the radius moves, at most -1 or at least 1 after each frame
    float lastLength;       // +0x1C: the stick's length the frame before
    float lastChange;       // +0x20: how much the length changed the frame before
};

// 0x003E5C7C: (x, y) moved toward the center by `minimum` along its direction, and held at `maximum - minimum` from
// it; inside the minimum, the center. Answers how far the edge is (the integer square root's work, 0x001104E4's
// divides). Each part is cut to 16 bits.
int16_t clampCircle(int16_t* outX, int16_t* outY, int32_t x, int32_t y, int32_t minimum, int32_t maximum);
// 0x003E5B78: each axis moved toward 0 by `minimum` (0 inside it), then the point held inside a circle of
// `maximum - minimum`. Answers that radius.
int16_t clampCross(int16_t* outX, int16_t* outY, int32_t x, int32_t y, int32_t minimum, int32_t maximum);
// 0x003E5D60: nothing inside a square of 36 a side around the center (or a circle of 40, whichever is nearer along
// the direction); past it the point is spread from the square's edge to `maximum` over 0 to `maximum - 40`.
void clampSquare(int16_t* outX, int16_t* outY, int32_t x, int32_t y, int32_t maximum);

// 0x003D5650: every word and both halfwords of a pad status made 0.
void clearPadStatus(PadStatus* status);

// nn::hid's pad reader (0x40 bytes), built at +0x14 of the CTR device (sead::CtrDevice).
class PadReader {
public:
    static constexpr uint32_t k3dsSize = 0x40;

    PadReader() = default;   // ours: not yet made
    // 0x003D5684: over the pad's device (0x003D55A8's answer); the clamp set up, and the next read its first.
    explicit PadReader(const void* device_);

    // 0x003D3800: the newest pad status into `out`. Nothing when the system's byte at 0x007258EB is 4 (0x003D5638) or
    // the HID layer has nothing new. Otherwise the Circle Pad clamped, bit 13 cleared, what was pressed and released
    // since the last read worked out (the first read takes its own buttons as the last), and the status cleared when
    // the bytes at 0x0071483A and 0x00714859 are set and not set.
    bool read(PadStatus* out);
    // 0x003D566C: the clamp's normalize (0x003D49C4).
    void normalizeStick(float* x, float* y, int16_t clampedX, int16_t clampedY) {
        clamp.normalize(x, y, clampedX, clampedY);
    }

    const void* device = nullptr;   // +0x00: the pad's device; its +0x04 is the HID layer's shared memory
    int32_t m04 = -1;               // +0x04
    uint32_t lastHold = 0;          // +0x08: the buttons held at the last read (left as memory had it until then)
    StickClamp clamp;               // +0x0C
    uint8_t first = 1;              // +0x30: the next read is the first
    int32_t m38 = -1;               // +0x38
    int32_t m3C = -1;               // +0x3C

    // Ours: whether a read got as far as the buttons (+0x08, +0x30 and the status are written from then on).
    bool readOnce = false;
};

}  // namespace albw

#endif
