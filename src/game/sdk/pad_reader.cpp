// nn::hid's pad reader (pad_reader.h), decompiled by hand. The compares are the VFP's (src/crt/arm_arith.h), the
// integer arithmetic wraps as the ARM's does, and the divides are the runtime's (0x001104E4).
#include "game/sdk/pad_reader.h"

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"

namespace albw {

namespace {

int32_t divide(int32_t a, int32_t b) {
    return albw_s32_divmod(a, b).quotient;
}

int32_t asr(int32_t v, int n) {
    return v >> n;   // the ARM's arithmetic shift
}

// The integer square root both clamps inline: a guess of a power of two near the root, then Newton's steps while
// they go down. 0 for a value of 0 or less.
int32_t squareRoot(int32_t v) {
    if (v <= 0)
        return 0;
    int32_t guess = 1;
    if (v > 1) {
        int32_t half = v;
        do {
            guess = albw_s32_from_u32(uint32_t(guess) << 1);
            half = asr(half, 1);
        } while (half > guess);
    }
    int32_t root;
    do {
        root = guess;
        guess = asr(albw_s32_add(divide(v, root), root), 1);
    } while (guess < root);
    return root;
}

int32_t shl(int32_t v, int n) {
    return albw_s32_from_u32(uint32_t(v) << n);
}

int32_t bitsOf(float x) {
    return albw_s32_from_u32(albw_f32_bits(x));
}

}  // namespace

// 0x003D4CD4
StickClamp::StickClamp()
    : minimum{0x28, 0x24, 0x28},
      maximum{0x91, 0x91, 0x91},
      mode(0),
      range(0x8D),
      scale(1.5f),
      radius(141.0f),
      speed(0.0f),
      lastLength(0.0f),
      lastChange(0.0f) {}

// 0x003D4978
void StickClamp::limit() {
    if (minimum[0] < 0x28)
        minimum[0] = 0x28;
    if (minimum[1] < 0x24)
        minimum[1] = 0x24;
    for (int16_t& m : maximum) {
        if (m > 0x91)
            m = 0x91;
    }
}

// 0x003D4C40
void StickClamp::apply(int16_t* x, int16_t* y, int16_t rawX, int16_t rawY) const {
    switch (mode) {
    case 0:
        clampCircle(x, y, rawX, rawY, minimum[0], maximum[0]);
        break;
    case 1:
        clampCross(x, y, rawX, rawY, minimum[1], maximum[1]);
        break;
    case 2:
        clampSquare(x, y, rawX, rawY, maximum[2]);
        break;
    default:
        break;
    }
}

// 0x003E5C7C
int16_t clampCircle(int16_t* outX, int16_t* outY, int32_t x, int32_t y, int32_t minimum, int32_t maximum) {
    const int32_t length2 = albw_s32_add(albw_s32_mul(y, y), albw_s32_mul(x, x));
    if (length2 <= albw_s32_mul(minimum, minimum)) {
        *outY = 0;
        *outX = 0;
        return 0;
    }
    const int32_t root = squareRoot(shl(length2, 14));   // the length times 128
    int32_t scale;
    int32_t edge;
    if (albw_s32_mul(maximum, maximum) <= length2) {
        edge = albw_s32_sub(maximum, minimum);
        scale = shl(edge, 7);
    } else {
        scale = albw_s32_sub(root, shl(minimum, 7));
        edge = albw_s32_sub(asr(root, 7), minimum);
    }
    *outX = int16_t(divide(albw_s32_mul(x, scale), root));
    *outY = int16_t(divide(albw_s32_mul(y, scale), root));
    return int16_t(edge);
}

// 0x003E5B78
int16_t clampCross(int16_t* outX, int16_t* outY, int32_t x, int32_t y, int32_t minimum, int32_t maximum) {
    auto past = [minimum](int32_t v) -> int32_t {
        if (v < 0)
            return albw_s32_neg(v) > minimum ? albw_s32_add(v, minimum) : 0;
        return minimum < v ? albw_s32_sub(v, minimum) : 0;
    };
    int32_t dx = past(x);
    int32_t dy = past(y);
    const int32_t edge = albw_s32_sub(maximum, minimum);
    const int32_t length2 = albw_s32_add(albw_s32_mul(dy, dy), albw_s32_mul(dx, dx));
    if (!(albw_s32_mul(edge, edge) > length2)) {
        const int32_t root = squareRoot(shl(length2, 14));
        const int32_t scale = shl(edge, 7);
        dx = int16_t(divide(albw_s32_mul(dx, scale), root));
        dy = int16_t(divide(albw_s32_mul(dy, scale), root));
    }
    *outX = int16_t(dx);
    *outY = int16_t(dy);
    return int16_t(edge);
}

// 0x003E5D60: the dead zone's edge along the direction from the constants 0.0, -36.0, 36.0 and 1600.0 at 0x003E5F1C.
void clampSquare(int16_t* outX, int16_t* outY, int32_t x, int32_t y, int32_t maximum) {
    const int32_t xx = albw_s32_mul(x, x);
    const float length2 = float(albw_s32_add(albw_s32_mul(y, y), xx));
    if (albw_fcmp_eq(length2, 0.0f)) {
        *outX = 0;
        *outY = 0;
        return;
    }
    float edgeX;
    float edgeY;
    if (albw_s32_mul(y, y) < xx) {
        edgeX = x < 0 ? -36.0f : 36.0f;
        edgeY = (edgeX * float(y)) / float(x);
    } else {
        edgeY = y < 0 ? -36.0f : 36.0f;
        edgeX = (edgeY * float(x)) / float(y);
    }
    float dead2 = albw_vfp_mla(edgeX * edgeX, edgeY, edgeY);
    if (albw_fcmp_hs(dead2, 1600.0f))
        dead2 = 1600.0f;
    if (!albw_fcmp_hs(length2, dead2)) {
        *outX = 0;
        *outY = 0;
        return;
    }
    const float dead = __builtin_sqrtf(dead2);
    const float travel = float(maximum) - dead;
    const float length = __builtin_sqrtf(length2);
    const float past = length - dead;
    const float k = float(albw_s32_sub(maximum, 0x28));
    if (albw_fcmp_lt(length2, float(albw_s32_mul(maximum, maximum)))) {
        const float below = travel * length;
        *outX = int16_t(albw_f32_to_s32(((float(x) * k) * past) / below));
        *outY = int16_t(albw_f32_to_s32(((float(y) * k) * past) / below));
    } else {
        *outX = int16_t(albw_f32_to_s32((float(x) * k) / length));
        *outY = int16_t(albw_f32_to_s32((float(y) * k) / length));
    }
}

// 0x003D49C4. The bounds at 0x003D4C2C: 0.0, 1.0, -1.0 (as bits, compared as integers) and 1/145.
void StickClamp::normalize(float* outX, float* outY, int16_t clampedX, int16_t clampedY) {
    // FIX (A): a mode above 2 leaves the range and the span as the registers had them; ours takes 0 for both (the
    // set-up's mode is 0; docs/fixes.md).
    float span = 0.0f;
    float full = 0.0f;
    switch (mode) {
    case 0:
        full = float(albw_s32_sub(range, minimum[0]));
        break;
    case 1:
        full = float(albw_s32_sub(range, minimum[1]));
        break;
    case 2:
        full = float(albw_s32_sub(range, minimum[2]));
        break;
    default:
        break;
    }
    const int32_t length2 = albw_s32_add(int32_t(clampedX) * clampedX, int32_t(clampedY) * clampedY);
    const float length = __builtin_sqrtf(float(length2));
    float x = 0.0f;
    float y = 0.0f;
    float change = 0.0f;
    if (!albw_fcmp_eq(length, 0.0f)) {
        x = float(clampedX) / length;
        y = float(clampedY) / length;
        const float last = lastLength;
        change = length - last;
        if (albw_fcmp_hi(full, length)) {   // still inside the range
            if (albw_fcmp_ge(last, full))
                speed = change;
            else if (albw_fcmp_hs(speed, change))
                speed = change;
            x = (x * length) / full;
            y = (y * length) / full;
        } else if (albw_fcmp_hs(last, full)) {
            if (albw_fcmp_gt(change, speed))
                speed = change;
        } else if (albw_fcmp_lo(lastChange, change)) {
            speed = change;
        } else {
            speed = lastChange;
        }
    }
    const float most = bitsOf(scale) > 0x3F800000 ? scale * full : full;
    if (albw_fcmp_lt(length, full)) {
        if (albw_f32_bits(speed) < 0xBF800000u)
            speed = -1.0f;
    } else if (bitsOf(speed) <= 0x3F800000) {
        speed = 1.0f;
    }
    const float step = albw_f32_from_bits(0x3BE1FC78u);   // 1/145
    switch (mode) {
    case 0:
        span = float(albw_s32_sub(maximum[0], minimum[0])) * step;
        break;
    case 1:
        span = float(albw_s32_sub(maximum[1], minimum[1])) * step;
        break;
    case 2:
        span = float(albw_s32_sub(maximum[2], 0x28)) * step;
        break;
    default:
        break;
    }
    radius = albw_vfp_mla(radius, speed, span);
    if (albw_fcmp_lo(radius, full))
        radius = full;
    else if (albw_fcmp_gt(radius, most))
        radius = most;
    const float f = radius / most;
    x = f * x;
    y = f * y;
    const float length2Out = albw_vfp_mla(x * x, y, y);
    if (bitsOf(length2Out) > 0x3F800000) {
        const float l = __builtin_sqrtf(length2Out);
        x = x / l;
        y = y / l;
    }
    lastLength = length;
    lastChange = change;
    *outX = x;
    *outY = y;
}

// 0x003D5650
void clearPadStatus(PadStatus* status) {
    status->hold = 0;
    status->release = 0;
    status->trigger = 0;
    status->stickX = 0;
    status->stickY = 0;
}

// 0x003D5684
PadReader::PadReader(const void* device_) : device(device_) {}

// 0x003D3800. Its locals for the HID layer's read (a tick and an index, both -1) are the read's own.
bool PadReader::read(PadStatus* out) {
    InputLibrary& hid = inputLibrary();
    if (hid.padSystemState().at7258EB == 4)   // 0x003D5638 over 0x003CD750
        return false;
    clamp.limit();
    if (hid.readPadEntries(device, out, 1) <= 0)
        return false;
    clamp.apply(&out->stickX, &out->stickY, out->stickX, out->stickY);
    if (first) {
        lastHold = out->hold;
        first = 0;
    }
    const uint32_t hold = out->hold & ~0x2000u;
    out->hold = hold;
    out->trigger = (hold ^ lastHold) & ~lastHold;
    out->release = lastHold & ~hold;
    const PadSystemState state = hid.padSystemState();   // 0x00102AA8, 0x0010939C
    if (state.at71483A != 0 && state.at714859 == 0)
        clearPadStatus(out);
    lastHold = out->hold;
    readOnce = true;
    return true;
}

}  // namespace albw
