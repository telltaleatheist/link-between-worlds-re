#include "frame_times.h"

#include <cstring>

#include "../../crt/arm_arith.h"

namespace albw {

static uint32_t word_at(const uint8_t* p, uint32_t offset) {
    uint32_t v;
    memcpy(&v, p + offset, sizeof v);
    return v;
}

static void put_word(uint8_t* p, uint32_t offset, uint32_t v) { memcpy(p + offset, &v, sizeof v); }

// frames x (1/60) as the source writes it (the literal 0x3C888889), converted and cut to 16 bits: vcvt.f32.u32, vmul,
// vcvt.s32.f32, sxth.
static int16_t whole_seconds_s16(uint32_t frames) {
    return albw_f32_to_s16((float)frames * (1.0f / 60.0f));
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

uint32_t frame_record_minutes(const uint8_t* self, uint32_t i) {   // 0x005239DC
    const uint32_t frames = i < 9 ? word_at(self, 0x10 + 4 * i) : 0;
    return whole_seconds(frames) / 60;
}

int16_t frame_count_whole_seconds(const uint8_t* self) {   // 0x005237A8
    return whole_seconds_s16(word_at(self, 0x2D8));
}

int16_t frame_count_whole_seconds_again(const uint8_t* self) {   // 0x00523934
    return whole_seconds_s16(word_at(self, 0x2D8));
}

int16_t frame_record0_whole_seconds(const uint8_t* self) {   // 0x00523910
    return whole_seconds_s16(word_at(self, 0x10));
}

int16_t second_count_whole_seconds(const uint8_t* self) {   // 0x00523860
    const uint32_t frames = word_at(self, 0x2DC);
    if (frames == 0xFFFFFFFFu) return 0;
    return whole_seconds_s16(frames);
}

void set_frame_record(uint8_t* self, uint32_t n, uint32_t v) {   // 0x00171888
    if (n >= 9) return;
    put_word(self, 0x10 + 4 * n, v);
    if (n > 7)
        self[0x36] = (uint8_t)(self[0x36] | albw_lsl(1u, n - 8));   // orr r1, r2, r3, lsl r1; strb
    else
        self[0x34] = (uint8_t)(self[0x34] | albw_lsl(1u, n));
}

bool frame_record_marked(const uint8_t* self, uint32_t n) {   // 0x00523774
    if (n > 7) return (self[0x36] & albw_lsl(1u, n - 8)) != 0;   // ands r0, r0, r2, lsl r1
    return (self[0x34] & albw_lsl(1u, n)) != 0;
}

void set_record_flag(uint8_t* self, uint32_t n) {   // 0x0017247C
    if (n < 3) self[0x35] = (uint8_t)(self[0x35] | albw_lsl(1u, n));
}

bool record_flag(const uint8_t* self, uint32_t i) {   // 0x00523ABC
    return (self[0x35] & albw_lsl(1u, i)) != 0;
}

}  // namespace albw
