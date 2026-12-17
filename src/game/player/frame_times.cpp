#include "frame_times.h"

#include <cstring>

#include "../../crt/arm_arith.h"

namespace albw {

static uint32_t word_at(const uint8_t* p, uint32_t offset) {
    uint32_t v;
    memcpy(&v, p + offset, sizeof v);
    return v;
}

// Whole seconds of a frame count: armcc compiled the source's `(f32)frames / 60.0f` as a multiply by the reciprocal of
// 60 rounded to a float (the literal 0x3C888889). For some counts that lands a unit in the last place away from the
// division, on the other side of a whole second.
static uint32_t whole_seconds(uint32_t frames) {
    return albw_f32_to_u32(albw_f32_mul_recip((float)frames, 60.0f));   // vcvt.f32.u32, vmul, vcvt.u32.f32
}

int32_t frame_count_hundredths(const uint8_t* self) {   // 0x00523894
    const float seconds = (float)word_at(self, 0x2D8) * (1.0f / 60.0f);   // the source's own reciprocal
    const int32_t hundredths = albw_f32_to_s16(seconds * 100.0f);         // vcvt.s32.f32, sxth
    return hundredths % 100;
}

uint32_t frame_record_seconds(const uint8_t* self, uint32_t i) {   // 0x00523A1C
    const uint32_t frames = i < 9 ? word_at(self, 0x10 + 4 * i) : 0;
    return whole_seconds(frames) % 60;
}

uint32_t frame_count_seconds(const uint8_t* self) {   // 0x00523BD0
    return whole_seconds(word_at(self, 0x2D8)) % 60;
}

}  // namespace albw
