// The differential tests' side of src/game: each line on stdin is one call, `name i0 i1 i2 i3 f0..f7 b0 b1 b2 b3` (the integer registers
// as hex words, the float registers as hex bit patterns, up to four byte buffers as hex strings or `-`), and each answer line is
// `r0 r1 r2 r3 s0 b0 b1 b2 b3` after the call, the buffers as they were left. tests/differential/test_leaves.py compares it with the
// original's code run in Unicorn. The 3DS's float mode (flush to zero, default NaN) is set around every call.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/crt/arm_float.h"
#include "../../src/crt/game_sine.h"
#include "../../src/platform/audio/seq_math.h"
#include "../../src/game/common/lz_leaves.h"
#include "../../src/game/common/numeric_leaves.h"
#include "../../src/game/engine/camera_math.h"
#include "../../src/game/crt/runtime_leaves.h"
#include "../../src/game/engine/fast_math.h"
#include "../../src/game/engine/interpolation.h"
#include "../../src/crt/arm_int.h"
#include "../../src/game/engine/mtx_math.h"
#include "../../src/game/engine/vec_math.h"
#include "../../src/game/sound/wave_sizes.h"
#include "../../src/game/common/mem_copy.h"
#include "../../src/crt/arm_memcpy.h"
#include "../../src/game/engine/euler_angles.h"
#include "../../src/game/engine/geometry_leaves.h"
#include "../../src/game/graphics/color_pack.h"
#include "../../src/game/common/bit_count.h"
#include "../../src/game/engine/step_motion.h"
#include "../../src/game/player/frame_times.h"
#include "../../src/game/common/bit_flags.h"
#include "../../src/game/input/button_repeat.h"
#include "../../src/game/enemies/point_slots.h"
#include "../../src/game/engine/fading_wave.h"
#include "../../src/game/common/float_leaves.h"
#include "../../src/game/common/record_leaves.h"
#include "../../src/game/crt/float_to_s64.h"
#include "../../src/game/effect/effect_frame.h"
#include "../../src/game/engine/vec_leaves.h"
#include "../../src/game/globals/globals.h"
#include "../../src/game/graphics/render_cameras.h"
#include "../../src/game/graphics/state_commands.h"
#include "../../src/game/sdk/gr_render_parts.h"
#include "../../src/game/sdk/gr_vertex.h"
#include "../../src/game/sdk/gx.h"
#include "../../src/game/sdk/command_iterator.h"
#include "../../src/game/graphics/model_instance2.h"

using namespace albw;

static FastMathTables g_fast;
static SinCosTable g_sincos;

struct Call {
    uint32_t i[4];
    uint32_t f[8];
    std::vector<uint8_t> b[4];
    uint32_t r[4] = {0, 0, 0, 0};
    uint32_t s0 = 0;
    float F(int k) const { return albw_f32_from_bits(f[k]); }
    void ret_f(float x) { s0 = albw_f32_bits(x); }
    uint8_t* p(int k) { return b[k].data(); }
    float* pf(int k) { return reinterpret_cast<float*>(b[k].data()); }
    // the memory an integer register points at: buffer (i - 0x100) & 0xFFF, that many bytes in (i - 0x100) >> 12
    uint8_t* PB(int reg) { if (i[reg] == 0) return nullptr; const uint32_t v = i[reg] - 0x100; return b[v & 0xFFF].data() + (v >> 12); }
    float* P(int reg) { return reinterpret_cast<float*>(PB(reg)); }
    uint32_t* PW(int reg) { return reinterpret_cast<uint32_t*>(PB(reg)); }
};

// Our globals laid over a buffer that mirrors the original's memory: each piece is a global and its offset in the buffer.
struct Region {
    struct Piece { void* at; uint32_t offset, size; };
    uint8_t* buf;
    std::vector<Piece> pieces;
    void in() const { for (const Piece& p : pieces) memcpy(p.at, buf + p.offset, p.size); }
    void out() const { for (const Piece& p : pieces) memcpy(buf + p.offset, p.at, p.size); }
};

// Two state blocks laid out as the original's at the test heap (0x20000000, the first buffer's place) and +0x80: the
// fields the command builders read, each pointer turned into the block it names.
constexpr uint32_t kLeafHeap = 0x20000000;
static void stateBlocks(const std::vector<uint8_t>& b, albw::display::StateBlock blocks[2]) {
    auto block = [&](uint32_t at) -> albw::display::StateBlock* {
        uint32_t w;
        memcpy(&w, &b[at], 4);
        return w == kLeafHeap ? &blocks[0] : w == kLeafHeap + 0x80 ? &blocks[1] : nullptr;
    };
    for (int k = 0; k < 2; ++k) {
        albw::display::StateBlock& s = blocks[k];
        const uint32_t o = 0x80u * uint32_t(k);
        uint8_t* first[11] = {&s.m00, &s.m01, &s.m02, &s.m03, &s.m04, &s.m05, &s.m06, &s.m07, &s.m08, &s.m09, &s.m0A};
        for (int j = 0; j < 11; ++j)
            *first[j] = b[o + uint32_t(j)];
        s.m10 = b[o + 0x10];
        s.m11 = b[o + 0x11];
        s.m18 = b[o + 0x18];
        s.m19 = b[o + 0x19];
        memcpy(&s.m1C, &b[o + 0x1C], 4);
        memcpy(&s.m24, &b[o + 0x24], 4);
        memcpy(&s.m28, &b[o + 0x28], 4);
        s.m30 = b[o + 0x30];
        s.m31 = b[o + 0x31];
        s.m32 = b[o + 0x32];
        s.m38 = b[o + 0x38];
        s.m39 = b[o + 0x39];
        s.m3C = b[o + 0x3C];
        memcpy(&s.m40, &b[o + 0x40], 4);
        memcpy(&s.m44, &b[o + 0x44], 4);
        s.m48 = b[o + 0x48];
        s.m49 = b[o + 0x49];
        s.m4A = b[o + 0x4A];
        s.m50 = b[o + 0x50];
        s.m54 = b[o + 0x54];
        s.m55 = b[o + 0x55];
        s.m56 = b[o + 0x56];
        s.m5C = b[o + 0x5C];
        s.m5D = b[o + 0x5D];
        s.m5E = b[o + 0x5E];
        memcpy(&s.m64, &b[o + 0x64], 4);
        s.m68 = b[o + 0x68];
        memcpy(&s.m6C, &b[o + 0x6C], 4);
        memcpy(&s.m70, &b[o + 0x70], 4);
        memcpy(&s.m74, &b[o + 0x74], 4);
        s.m78 = b[o + 0x78];
        s.m0C = block(o + 0x0C);
        s.m14 = block(o + 0x14);
        s.m2C = block(o + 0x2C);
        s.m34 = block(o + 0x34);
        s.m4C = block(o + 0x4C);
        s.m58 = block(o + 0x58);
        s.m60 = block(o + 0x60);
        s.m7C = block(o + 0x7C);
    }
}

// A command builder's words written over the output buffer, and its end as an offset in bytes.
template <class F>
static void commands(Call& c, std::vector<uint8_t>& out, F build) {
    std::vector<uint32_t> words(out.size() / 4 + 64);
    const uint32_t* end = build(words.data());
    const size_t n = size_t(end - words.data()) * 4;
    if (n > out.size()) { fprintf(stderr, "commands past the buffer\n"); exit(3); }
    memcpy(out.data(), words.data(), n);
    c.r[0] = uint32_t(n);
}

#include "../leaf/link_buttons_cli.h"

static std::map<std::string, std::function<void(Call&)>> table() {
    std::map<std::string, std::function<void(Call&)>> t;
    t["busy_wait_countdown"] = [](Call& c) { c.r[0] = (uint32_t)busy_wait_countdown((int32_t)c.i[0]); };
    t["s32_divmod"] = [](Call& c) {
        const albw_s32_divmod_t r = albw_s32_divmod(int32_t(c.i[0]), int32_t(c.i[1]));
        c.r[0] = uint32_t(r.quotient);
        c.r[1] = uint32_t(r.remainder);
    };
    t["shift_right_s64"] = [](Call& c) { const uint64_t r = shift_right_s64(c.i[0], c.i[1], c.i[2]); c.r[0] = (uint32_t)r; c.r[1] = (uint32_t)(r >> 32); };
    t["normalize_mantissa"] = [](Call& c) { const NormalizedMantissa r = normalize_mantissa((int32_t)c.i[0], c.i[2]); c.r[0] = (uint32_t)r.exponent; c.r[1] = r.mantissa; c.r[2] = r.low; };
    t["float_bits_to_u32"] = [](Call& c) { c.r[0] = float_bits_to_u32(c.i[0]); };
    t["s64_to_float_bits"] = [](Call& c) { c.r[0] = s64_to_float_bits(c.i[0], c.i[1]); };
    t["divide_u64_by_10"] = [](Call& c) { const uint64_t r = divide_u64_by_10(((uint64_t)c.i[1] << 32) | c.i[0]); c.r[0] = (uint32_t)r; c.r[1] = (uint32_t)(r >> 32); };
    t["game_ceilf"] = [](Call& c) { c.ret_f(game_ceilf(c.F(0))); };
    t["game_floorf"] = [](Call& c) { c.ret_f(game_floorf(c.F(0))); };
    t["float_to_fixed12"] = [](Call& c) { c.r[0] = float_to_fixed12(c.F(0)); };
    t["grid_cell_index"] = [](Call& c) { c.r[0] = grid_cell_index(c.F(0), c.F(1)); };
    t["date_to_day_number"] = [](Call& c) { c.r[0] = (uint32_t)date_to_day_number((int32_t)c.i[0], (int32_t)c.i[1], (int32_t)c.i[2]); };
    t["float_in_wrapped_span"] = [](Call& c) { c.r[0] = float_in_wrapped_span(c.F(0), c.F(1), c.F(2), c.F(3)) ? 1 : 0; };
    t["size_constant_140294"] = [](Call& c) { c.r[0] = size_constant_140294(); };
    t["wave_bytes_for_samples"] = [](Call& c) { c.r[0] = wave_bytes_for_samples(c.i[0], c.i[1]); };
    t["wave_frame_bytes_for_samples"] = [](Call& c) { c.r[0] = wave_frame_bytes_for_samples(c.i[0], c.i[1]); };
    t["hermite_blend"] = [](Call& c) { c.ret_f(hermite_blend(c.F(0), c.F(1), c.F(2), c.F(3), c.F(4))); };
    t["smoothed_lerp"] = [](Call& c) { c.ret_f(smoothed_lerp(c.F(0), c.F(1), c.F(2))); };
    t["eased_progress"] = [](Call& c) { c.ret_f(eased_progress(c.F(0), c.F(1), c.F(2), c.F(3), c.F(4))); };
    t["fast_exp"] = [](Call& c) { c.ret_f(fast_exp(g_fast, c.F(0))); };
    t["fast_log"] = [](Call& c) { c.ret_f(fast_log(g_fast, c.F(0))); };
    // the matrix and vector helpers: pointers in r0..r3 (P(n)), floats in s0.., buffers compared after
    t["mtx33_zero"] = [](Call& c) { mtx33_zero(c.P(0)); };
    // hand ports of upstream's functions whose arithmetic needs src/crt/arm_arith.h (docs/arm-arithmetic.md)
    t["count_bits_through"] = [](Call& c) { c.r[0] = count_bits_through(c.i[0], c.i[1]); };
    t["start_speed_to_reach"] = [](Call& c) { c.ret_f(start_speed_to_reach(c.i[0], c.F(0), c.F(1), c.F(2))); };
    t["frame_count_hundredths"] = [](Call& c) { c.r[0] = (uint32_t)frame_count_hundredths(c.PB(0)); };
    t["frame_record_seconds"] = [](Call& c) { c.r[0] = frame_record_seconds(c.PB(0), c.i[1]); };
    t["frame_count_seconds"] = [](Call& c) { c.r[0] = frame_count_seconds(c.PB(0)); };
    t["frame_record_minutes"] = [](Call& c) { c.r[0] = frame_record_minutes(c.PB(0), c.i[1]); };
    t["frame_count_whole_seconds"] = [](Call& c) { c.r[0] = (uint32_t)(int32_t)frame_count_whole_seconds(c.PB(0)); };
    t["frame_count_whole_seconds_again"] = [](Call& c) { c.r[0] = (uint32_t)(int32_t)frame_count_whole_seconds_again(c.PB(0)); };
    t["frame_record0_whole_seconds"] = [](Call& c) { c.r[0] = (uint32_t)(int32_t)frame_record0_whole_seconds(c.PB(0)); };
    t["second_count_whole_seconds"] = [](Call& c) { c.r[0] = (uint32_t)(int32_t)second_count_whole_seconds(c.PB(0)); };
    t["set_frame_record"] = [](Call& c) { set_frame_record(c.PB(0), c.i[1], c.i[2]); };
    t["frame_record_marked"] = [](Call& c) { c.r[0] = frame_record_marked(c.PB(0), c.i[1]) ? 1 : 0; };
    t["set_record_flag"] = [](Call& c) { set_record_flag(c.PB(0), c.i[1]); };
    t["record_flag"] = [](Call& c) { c.r[0] = record_flag(c.PB(0), c.i[1]) ? 1 : 0; };
    t["set_flag_of_96"] = [](Call& c) { set_flag_of_96(c.PB(0), (int32_t)c.i[1]); };
    t["flag_on_at_11c"] = [](Call& c) { c.r[0] = flag_on_at_11c(c.PB(0), c.i[1]) ? 1 : 0; };
    t["flag_on_at_13c"] = [](Call& c) { c.r[0] = flag_on_at_13c(c.PB(0), c.i[1]) ? 1 : 0; };
    t["flag_on_at_48"] = [](Call& c) { c.r[0] = flag_on_at_48(c.PB(0), c.i[1]) ? 1 : 0; };
    t["mask_bit_clear"] = [](Call& c) { c.r[0] = mask_bit_clear(c.PB(0), c.PB(1)) ? 1 : 0; };
    t["set_button_repeat"] = [](Call& c) { set_button_repeat(c.PB(0), c.i[1], (uint8_t)c.i[2], (uint8_t)c.i[3]); };
    t["set_point_slot"] = [](Call& c) { set_point_slot(c.PB(0), c.PB(1), c.i[2], c.F(0)); };
    // hand ports of upstream's functions whose NaNs, float to integer casts or divide by zero differ on x86 (docs/arm-arithmetic.md, "x86-64")
    t["copy_position_raised"] = [](Call& c) { copy_position_raised(c.PB(0), c.PB(1)); };
    t["normalize_or_copy"] = [](Call& c) { normalize_or_copy(c.PB(0), c.PB(1), c.PB(2)); };
    t["set_vector_length"] = [](Call& c) { c.r[0] = set_vector_length(c.PB(0), c.F(0)) ? 1 : 0; };
    t["normalize_vector_into"] = [](Call& c) { c.ret_f(normalize_vector_into(c.PB(0), c.PB(1))); };
    t["lerp_vector"] = [](Call& c) { lerp_vector(c.PB(0), c.PB(1), c.PB(2), c.F(0)); };
    t["add_velocity"] = [](Call& c) { add_velocity(c.PB(0)); };
    t["spring_step"] = [](Call& c) { spring_step(c.PB(0), c.F(0), c.F(1), c.F(2)); };
    t["copy_segment_and_measure"] = [](Call& c) { copy_segment_and_measure(c.PB(0)); };
    t["sample_curve"] = [](Call& c) { c.ret_f(sample_curve(c.PB(0), c.PB(1), c.F(0))); };
    t["lower_value_by_300"] = [](Call& c) { lower_value_by_300(c.PB(0)); };
    t["lower_value_by_150"] = [](Call& c) { lower_value_by_150(c.PB(0)); };
    t["scale_pair_when_active"] = [](Call& c) { scale_pair_when_active(c.PB(0), c.F(0)); };
    t["set_clamped_value_44"] = [](Call& c) {   // 0x413F7C: the value from seq_math, the store and the dirty bit are this test's glue
        uint8_t* b = c.PB(0);
        const float v = albw_audio::game_main_send_value(c.F(0));
        float old; memcpy(&old, b + 0x44, 4);
        if (old == v) return;
        b[0x20] |= 8;
        memcpy(b + 0x44, &v, 4);
    };
    t["append_vertex"] = [](Call& c) { append_vertex(c.PB(0)); };
    t["set_squared_radius"] = [](Call& c) { set_squared_radius(c.PB(0), c.F(0), (uint8_t)c.i[1]); };
    t["set_scale_from_distance"] = [](Call& c) { set_scale_from_distance(c.PB(0)); };
    t["ease_scale_toward_one"] = [](Call& c) { ease_scale_toward_one(c.PB(0)); };
    t["settle_value_478"] = [](Call& c) { settle_value_478(c.PB(0)); };
    t["counter_score"] = [](Call& c) { c.r[0] = (uint32_t)counter_score(c.PB(0), (int32_t)c.i[1], c.F(0)); };
    t["round_times_60"] = [](Call& c) { c.r[0] = (uint32_t)round_times_60(c.F(0)); };
    t["set_nonnegative_c4"] = [](Call& c) { set_nonnegative_c4(c.PB(0), c.F(0)); };
    t["step_index"] = [](Call& c) { c.r[0] = step_index((uint8_t)c.i[0], (int32_t)c.i[1], (int32_t)c.i[2]); };
    t["start_turn"] = [](Call& c) { start_turn(c.PB(0), c.F(0), c.F(1), c.i[1]); };
    t["advance_phase"] = [](Call& c) {   // 0x41D698 on seq_math's oscillator
        uint8_t* b = c.PB(0);
        albw_audio::Lfo l;
        memcpy(&l.cfg.speed, b + 0x4, 4); memcpy(&l.cfg.delay, b + 0x8, 4); l.cfg.phase = b[0xE];
        memcpy(&l.counter, b + 0x10, 4); memcpy(&l.acc, b + 0x14, 4); memcpy(&l.cached, b + 0x18, 4);
        l.started = b[0x1c] != 0; l.wrapped = b[0x1d] != 0;
        l.step((uint32_t)c.i[1]);
        memcpy(b + 0x10, &l.counter, 4); memcpy(b + 0x14, &l.acc, 4); memcpy(b + 0x18, &l.cached, 4);
        b[0x1c] = l.started; b[0x1d] = l.wrapped;
    };
    t["chase_integer"] = [](Call& c) {
        uint8_t* p = c.PB(0);
        uint32_t v;
        memcpy(&v, p, 4);
        chase_integer(v, (int32_t)c.i[1], c.F(0));
        memcpy(p, &v, 4);
    };
    t["round_angle"] = [](Call& c) {   // 0x51D134
        uint8_t* p = c.PB(0);
        uint32_t v;
        memcpy(&v, p, 4);
        round_angle(v, (int32_t)c.i[1]);
        memcpy(p, &v, 4);
    };
    t["cross_product"] = [](Call& c) { cross_product(c.PB(0), c.PB(1), c.PB(2)); };
    t["normalize_vector_to"] = [](Call& c) { c.r[0] = (uint32_t)normalize_vector_to(c.PB(0), c.PB(1)); };
    t["move_to_position"] = [](Call& c) { move_to_position(c.PB(0), c.PB(1)); };
    t["multiply_mtx34_mtx33"] = [](Call& c) { multiply_mtx34_mtx33(c.PB(0), c.PB(1), c.PB(2)); };
    t["scale_twelve_floats"] = [](Call& c) { scale_twelve_floats(c.PB(0), c.F(0)); };
    t["grow_bounds"] = [](Call& c) { grow_bounds(c.PB(0), c.PB(1)); };
    t["lower_value_by_75"] = [](Call& c) { lower_value_by_75(c.PB(0)); };
    t["set_nonnegative_3c"] = [](Call& c) { set_nonnegative_3c(c.PB(0), c.F(0)); };
    t["hermite_segment"] = [](Call& c) { c.ret_f(hermite_segment(c.F(0), c.F(1), c.F(2), c.F(3), c.F(4), c.F(5), c.F(6))); };
    t["blend_bytes"] = [](Call& c) { blend_bytes(c.PB(0), c.PB(1), c.PB(2), c.F(0)); };
    t["chase_angle_toward_zero"] = [](Call& c) { chase_angle_toward_zero(c.PB(0)); };
    t["start_ramp"] = [](Call& c) { start_ramp(c.PB(0), c.F(0), c.F(1)); };
    t["init_motion_vectors"] = [](Call& c) { init_motion_vectors(c.PB(0), (uint8_t)c.i[1], c.F(0), c.F(1), c.F(2), c.F(3), c.F(4)); };
    t["read_entry_words"] = [](Call& c) { read_entry_words(c.PB(0), c.PB(1)); };
    t["clear_entry_arrays"] = [](Call& c) { clear_entry_arrays(c.PB(0)); };
    t["string_hash_mod"] = [](Call& c) { c.r[0] = string_hash_mod(reinterpret_cast<const int8_t*>(c.PB(0)), c.i[1]); };
    t["float_bits_to_s64"] = [](Call& c) { const uint64_t r = float_bits_to_s64(c.i[0]); c.r[0] = (uint32_t)r; c.r[1] = (uint32_t)(r >> 32); };
    // functions that reach the game's globals: the global comes in a register the original does not read and goes back in r1
    t["fading_wave_step"] = [](Call& c) { g_00709A38 = c.i[1]; c.r[0] = fading_wave_step(c.PB(0), g_sincos) ? 1 : 0; c.r[1] = g_00709A38; };
    t["step_two_fading_waves"] = [](Call& c) { g_00709A38 = c.i[1]; step_two_fading_waves(c.PB(0), g_sincos); c.r[1] = g_00709A38; };
    // start-up initializers: buffer 0 mirrors the original's memory from the first global on, copied into our globals
    // before the call and back after it (the bytes between them are no global of ours and stay as they came)
    t["init_globals_005F3414"] = [](Call& c) {
        Region r{c.PB(0), {{&g_00709A38, 0, 4}, {&g_00709A40, 8, 8}, {&g_00709A48, 0x10, 8}}};
        r.in(); init_globals_005F3414(); r.out();
    };
    t["init_globals_005EE298"] = [](Call& c) {
        Region r{c.PB(0), {{g_00708920, 0, 0x14}, {&g_00708938, 0x18, 8}, {&g_00708940, 0x20, 8}}};
        r.in(); init_globals_005EE298(); r.out();
    };
    t["init_globals_005E32F8"] = [](Call& c) {
        Region r{c.PB(0), {{g_00710DA8, 0, 24}, {&g_00710DD0, 0x28, 8}, {&g_00710DD8, 0x30, 8}}};
        r.in(); init_globals_005E32F8(); r.out();
    };
    // the global comes in r1 and goes back in r1; r0 is 1 when the result is the argument
    t["clear_flag_0071612C"] = [](Call& c) {
        g_0071612C = (uint16_t)c.i[1];
        c.r[0] = clear_flag_0071612C(c.PW(0)) == c.PW(0) ? 1 : 0;
        c.r[1] = g_0071612C;
    };
    t["mtx34_zero"] = [](Call& c) { mtx34_zero(c.P(0)); };
    t["mtx34_identity"] = [](Call& c) { mtx34_identity(c.P(0)); };
    t["mtx44_zero"] = [](Call& c) { mtx44_zero(c.P(0)); };
    t["mtx44_identity"] = [](Call& c) { mtx44_identity(c.P(0)); };
    t["mtx33_from_mtx34"] = [](Call& c) { mtx33_from_mtx34(c.P(0), c.P(1)); };
    t["mtx34_from_mtx33_translation"] = [](Call& c) { mtx34_from_mtx33_translation(c.P(0), c.P(1), c.P(2)); };
    t["mtx44_from_mtx34_row"] = [](Call& c) { mtx44_from_mtx34_row(c.P(0), c.P(1), c.P(2)); };
    t["mtx44_from_mtx33_translation_row"] = [](Call& c) { mtx44_from_mtx33_translation_row(c.P(0), c.P(1), c.P(2), c.P(3)); };
    t["mtx34_transpose_rotation"] = [](Call& c) { mtx34_transpose_rotation(c.P(0), c.P(1)); };
    t["mtx44_transpose"] = [](Call& c) { mtx44_transpose(c.P(0)); };
    t["mtx34_to_shader_constants"] = [](Call& c) { mtx34_to_shader_constants(c.PW(0), c.P(1), c.i[2]); };
    t["mtx44_to_shader_constants"] = [](Call& c) { mtx44_to_shader_constants(c.PW(0), c.P(1), c.i[2]); };
    t["mtx34_transform_point"] = [](Call& c) { mtx34_transform_point(c.P(0), c.P(1), c.P(2)); };
    t["mtx34_transform_point_copy"] = [](Call& c) { mtx34_transform_point_copy(c.P(0), c.P(1), c.P(2)); };
    t["mtx34_transform_vector"] = [](Call& c) { mtx34_transform_vector(c.P(0), c.P(1), c.P(2)); };
    t["mtx33_transform_vector"] = [](Call& c) { mtx33_transform_vector(c.P(0), c.P(1), c.P(2)); };
    t["mtx22_multiply"] = [](Call& c) { mtx22_multiply(c.P(0), c.P(1), c.P(2)); };
    t["mtx33_multiply"] = [](Call& c) { mtx33_multiply(c.P(0), c.P(1), c.P(2)); };
    t["mtx34_multiply"] = [](Call& c) { mtx34_multiply(c.P(0), c.P(1), c.P(2)); };
    t["effect_curve_value"] = [](Call& c) { c.ret_f(effect::curveValue(reinterpret_cast<const effect::EffectCurve*>(c.PB(0)), c.F(0))); };
    t["mtx44_multiply"] = [](Call& c) { mtx44_multiply(c.P(0), c.P(1), c.P(2)); };
    t["mtx33_inverse"] = [](Call& c) { mtx33_inverse(c.P(0), c.P(1)); };
    t["mtx33_inverse_transpose"] = [](Call& c) { mtx33_inverse_transpose(c.P(0), c.P(1)); };
    t["mtx34_inverse"] = [](Call& c) { mtx34_inverse(c.P(0), c.P(1)); };
    t["mtx34_try_inverse"] = [](Call& c) { c.r[0] = mtx34_try_inverse(c.P(0), c.P(1)) ? 1 : 0; };
    t["mtx34_inverse_transpose_rotation"] = [](Call& c) { mtx34_inverse_transpose_rotation(c.P(0), c.P(1)); };
    t["angle_table_pair"] = [](Call& c) { angle_table_pair(g_sincos, c.P(0), c.P(1), c.i[2]); };
    t["vec2_normalize"] = [](Call& c) { c.ret_f(vec2_normalize(c.P(0))); };
    t["vec3_normalize"] = [](Call& c) { c.ret_f(vec3_normalize(c.P(0))); };
    t["vec3_add"] = [](Call& c) { vec3_add(c.P(0), c.P(1), c.P(2)); };
    t["vec3_sub"] = [](Call& c) { vec3_sub(c.P(0), c.P(1), c.P(2)); };
    t["vec3_mul"] = [](Call& c) { vec3_mul(c.P(0), c.P(1), c.P(2)); };
    t["vec3_div"] = [](Call& c) { vec3_div(c.P(0), c.P(1), c.P(2)); };
    t["vec3_scale"] = [](Call& c) { vec3_scale(c.P(0), c.P(1), c.F(0)); };
    t["vec3_scale_by_reciprocal"] = [](Call& c) { vec3_scale_by_reciprocal(c.P(0), c.P(1), c.F(0)); };
    t["vec3_scale_add"] = [](Call& c) { vec3_scale_add(c.P(0), c.P(1), c.F(0), c.P(2)); };
    t["vec3_cross"] = [](Call& c) { vec3_cross(c.P(0), c.P(1), c.P(2)); };
    t["mtx34_look_at"] = [](Call& c) { mtx34_look_at(c.P(0), c.P(1), c.P(2), c.P(3)); };
    t["mtx44_frustum"] = [](Call& c) { mtx44_frustum(c.P(0), c.F(0), c.F(1), c.F(2), c.F(3), c.F(4), c.F(5)); };
    t["mtx44_frustum_oriented"] = [](Call& c) { mtx44_frustum_oriented(c.P(0), c.i[1], c.F(0), c.F(1), c.F(2), c.F(3), c.F(4), c.F(5)); };
    t["quad8_orient"] = [](Call& c) { quad8_orient(c.P(0), c.i[1]); };
    t["mtx34_to_quat"] = [](Call& c) { mtx34_to_quat(c.P(0), c.P(1)); };
    t["quat_multiply"] = [](Call& c) { quat_multiply(c.P(0), c.P(1), c.P(2)); };
    t["mtx34_scale_columns"] = [](Call& c) { mtx34_scale_columns(c.P(0), c.F(0), c.F(1), c.F(2)); };
    t["quat_to_mtx33"] = [](Call& c) { quat_to_mtx33(c.P(0), c.P(1)); };
    t["quat_to_mtx34"] = [](Call& c) { quat_to_mtx34(c.P(0), c.P(1)); };
    t["point_segment_distance2"] = [](Call& c) { c.ret_f(point_segment_distance2(c.P(0), c.P(1), c.P(2))); };
    t["mtx34_to_quat_copy"] = [](Call& c) { mtx34_to_quat_copy(c.P(0), c.P(1)); };
    t["mtx33_to_quat"] = [](Call& c) { mtx33_to_quat(c.P(0), c.P(1)); };
    t["mtx33_mul_mtx34"] = [](Call& c) { mtx33_mul_mtx34(c.P(0), c.P(1), c.P(2)); };
    t["mtx34_mul_mtx33"] = [](Call& c) { mtx34_mul_mtx33(c.P(0), c.P(1), c.P(2)); };
    t["mtx44_mul_mtx34"] = [](Call& c) { mtx44_mul_mtx34(c.P(0), c.P(1), c.P(2)); };
    // the audio helpers on the game's own object offsets (the struct is the game's, the fields are read and written where the game keeps them)
    t["lfo_restart"] = [](Call& c) {
        uint8_t* b = c.PB(0);
        albw_audio::Lfo l;
        memcpy(&l.counter, b + 0x10, 4); memcpy(&l.acc, b + 0x14, 4); memcpy(&l.cached, b + 0x18, 4);
        l.started = b[0x1c] != 0; l.wrapped = b[0x1d] != 0;
        l.restart();
        memcpy(b + 0x10, &l.counter, 4); memcpy(b + 0x14, &l.acc, 4); memcpy(b + 0x18, &l.cached, 4);
        b[0x1c] = l.started; b[0x1d] = l.wrapped;
    };
    t["porta_advance"] = [](Call& c) {
        uint8_t* b = c.PB(0);
        albw_audio::Porta p;
        memcpy(&p.elapsed, b + 0x164, 4); memcpy(&p.total, b + 0x168, 4);
        p.advance((int)c.i[1]);
        memcpy(b + 0x164, &p.elapsed, 4);
    };
    t["game_f2u64"] = [](Call& c) { const uint64_t r = albw_audio::game_f2u64(albw_f32_from_bits(c.i[0])); c.r[0] = (uint32_t)r; c.r[1] = (uint32_t)(r >> 32); };
    t["mtx33_from_euler_pitch_y"] = [](Call& c) { mtx33_from_euler_pitch_y(g_sincos, c.P(0), c.i[1], c.i[2], c.i[3]); };
    t["mtx33_from_euler_pitch_x"] = [](Call& c) { mtx33_from_euler_pitch_x(g_sincos, c.P(0), c.i[1], c.i[2], c.i[3]); };
    t["mtx34_from_euler_pitch_y"] = [](Call& c) { mtx34_from_euler_pitch_y(g_sincos, c.P(0), c.i[1], c.i[2], c.i[3]); };
    t["mtx34_from_euler_pitch_y_translation"] = [](Call& c) { mtx34_from_euler_pitch_y_translation(g_sincos, c.P(0), c.PW(1), c.P(2)); };
    t["mtx34_from_euler_pitch_x_translation"] = [](Call& c) { mtx34_from_euler_pitch_x_translation(g_sincos, c.P(0), c.PW(1), c.P(2)); };
    t["segment_turn_xz"] = [](Call& c) { c.ret_f(segment_turn_xz(c.P(0), c.P(1))); };
    t["box_from_center_size"] = [](Call& c) { box_from_center_size(c.P(0), c.P(1), c.F(0), c.F(1), c.F(2)); };
    t["mtx34_z_rotation_of_column1"] = [](Call& c) { mtx34_z_rotation_of_column1(c.P(0), c.P(1)); };
    t["mtx34_z_rotation_of_product_column1"] = [](Call& c) { mtx34_z_rotation_of_product_column1(c.P(0), c.P(1), c.P(2)); };
    t["color_pack_rgba"] = [](Call& c) { c.r[0] = color_pack_rgba(c.P(0)); };
    t["color_pack_rgb_alpha"] = [](Call& c) { c.r[0] = color_pack_rgb_alpha(c.P(0), c.i[1]); };
    t["mem_clear"] = [](Call& c) { mem_clear(c.PB(0), c.i[1]); };
    t["mem_copy"] = [](Call& c) { mem_copy(c.PB(0), c.PB(1), c.i[2]); };
    t["mem_cpy"] = [](Call& c) { mem_cpy(c.PB(0), c.PB(1), c.i[2]); };
    // where each copy faults with its destination (r3 0) or source (r3 1) not mapped: dst, src, count as 3DS addresses
    t["memcpy_fault_10e3c4"] = [](Call& c) {
        c.r[0] = albw::crt::memcpyFirstAccess(c.i[0], c.i[1], c.i[2], c.i[3] ? albw::crt::Missing::Src : albw::crt::Missing::Dst);
    };
    t["memcpy_fault_1163a0"] = [](Call& c) {
        c.r[0] = albw::crt::memcpy1163A0FirstAccess(c.i[0], c.i[1], c.i[2], c.i[3] ? albw::crt::Missing::Src : albw::crt::Missing::Dst);
    };
    // the GPU command builders: the blocks in buffer 0 (at the test heap), the output in buffer 1, r0 the end's offset
    t["pica_fixed"] = [](Call& c) {
        commands(c, c.b[0], [&](uint32_t* out) { return albw::display::fixedCommands(out, c.i[1], c.i[2]); });
    };
    t["pica_blend"] = [](Call& c) {
        albw::display::StateBlock s[2];
        stateBlocks(c.b[0], s);
        const uint32_t at = (c.i[0] - 0x100) >> 12;
        commands(c, c.b[1], [&](uint32_t* out) { return albw::display::blendCommands(s[at / 0x80], out, c.i[2] != 0); });
    };
    t["pica_mask"] = [](Call& c) {   // r0 points at a block's +0x7C, the pointer to the block it reads
        albw::display::StateBlock s[2];
        stateBlocks(c.b[0], s);
        const uint32_t at = (c.i[0] - 0x100) >> 12;
        commands(c, c.b[1], [&](uint32_t* out) { return albw::display::writeMaskCommands(*s[at / 0x80].m7C, out, c.i[2] != 0); });
    };
    t["pica_depth"] = [](Call& c) {   // r0 points at a block's +0x54
        albw::display::StateBlock s[2];
        stateBlocks(c.b[0], s);
        const uint32_t at = (c.i[0] - 0x100) >> 12;
        commands(c, c.b[1], [&](uint32_t* out) { return albw::display::depthCommands(s[at / 0x80], out, c.i[2] != 0); });
    };
    // the other part writers, each from its part of a block (r0) as pica_depth; 0x00562530 with its head flag in r3
    using StateWriter = uint32_t* (*)(const albw::display::StateBlock&, uint32_t*, bool);
    for (auto [name, write] : {std::pair<const char*, StateWriter>{"pica_cull", albw::display::cullCommands},
                               {"pica_alpha", albw::display::alphaTestCommands},
                               {"pica_logic", albw::display::logicOpCommands},
                               {"pica_stencil", albw::display::stencilCommands}}) {
        t[name] = [write = write](Call& c) {
            albw::display::StateBlock s[2];
            stateBlocks(c.b[0], s);
            const uint32_t at = (c.i[0] - 0x100) >> 12;
            commands(c, c.b[1], [&](uint32_t* out) { return write(s[at / 0x80], out, c.i[2] != 0); });
        };
    }
    t["pica_depth_range"] = [](Call& c) {
        albw::display::StateBlock s[2];
        stateBlocks(c.b[0], s);
        const uint32_t at = (c.i[0] - 0x100) >> 12;
        commands(c, c.b[1], [&](uint32_t* out) {
            return albw::display::depthRangeCommands(s[at / 0x80], out, c.i[2] != 0, c.i[3] != 0);
        });
    };
    t["pica_depth_map"] = [](Call& c) {   // r0 points at a block's +0x64
        albw::display::StateBlock s[2];
        stateBlocks(c.b[0], s);
        const uint32_t at = (c.i[0] - 0x100) >> 12;
        commands(c, c.b[1], [&](uint32_t* out) { return albw::display::depthMapCommands(s[at / 0x80], out); });
    };
    t["pica_state_block"] = [](Call& c) {   // r0 a block, r2 the head flag
        albw::display::StateBlock s[2];
        stateBlocks(c.b[0], s);
        const uint32_t at = (c.i[0] - 0x100) >> 12;
        commands(c, c.b[1], [&](uint32_t* out) { return albw::display::stateBlockCommands(s[at / 0x80], out, c.i[2] != 0); });
    };
    // the combiner's 0x94 bytes in buffer 0, the output in buffer 1
    t["pica_combiner"] = [](Call& c) {
        nn::gr::Combiner comb;
        std::memcpy(static_cast<void*>(&comb), c.p(0), sizeof comb);
        commands(c, c.b[1], [&](uint32_t* out) { return albw::display::combinerCommands(comb, out); });
    };
    t["pica_light_head"] = [](Call& c) {
        commands(c, c.b[0], [&](uint32_t* out) { return albw::display::lightingHeadCommands(out, c.i[1] != 0); });
    };
    t["pica_light_enable"] = [](Call& c) {
        commands(c, c.b[0], [&](uint32_t* out) { return albw::display::lightingEnableCommands(out, c.i[1] != 0); });
    };
    // the cameras' slot +0x10: the camera's bytes in buffer 0 (eye, target and up at +0x34, +0x40, +0x4C; the direct
    // one's matrix at +0x34), the matrix written in buffer 1
    t["look_at_matrix"] = [](Call& c) {
        albw::display::LookAtCamera cam;
        memcpy(cam.eye, &c.b[0][0x34], 12);
        memcpy(cam.target, &c.b[0][0x40], 12);
        memcpy(cam.up, &c.b[0][0x4C], 12);
        cam.updateMatrix(c.P(1));
    };
    t["direct_camera_matrix"] = [](Call& c) {
        albw::display::DirectCamera cam;
        memcpy(cam.matrix, &c.b[0][0x34], 48);
        cam.updateMatrix(c.P(1));
    };
    t["mtx34_copy"] = [](Call& c) { mtx34_copy(c.P(0), c.P(1)); };
    t["lz_decompress"] = [](Call& c) { c.r[0] = lz_decompress(c.PB(0), c.PB(1)); };
    t["fill_words"] = [](Call& c) { fill_words(c.PW(0), c.PW(1), c.i[2]); };
    // the SDK's vertex attribute object in buffer 0 (its layout is the original's), the symbol in buffer 1
    t["gr_enable_array"] = [](Call& c) {
        nn::gr::Vertex v;
        nn::gr::AttributeSymbol symbol;
        std::memcpy(&v, c.p(0), sizeof v);
        std::memcpy(&symbol, c.p(1), sizeof symbol);
        v.enableArray(symbol, c.i[2], c.i[3]);
        std::memcpy(c.p(0), &v, sizeof v);
    };
    t["gr_disable"] = [](Call& c) {
        nn::gr::Vertex v;
        std::memcpy(&v, c.p(0), sizeof v);
        v.disable(uint8_t(c.i[1]));
        std::memcpy(c.p(0), &v, sizeof v);
    };
    // The vertex and draw commands written over the output buffer as it was (0x00113388 leaves a word of it as it
    // was), r3 the VRAM flag the attribute base is computed with; r0 the end as an offset in bytes.
    t["gr_enable_commands"] = [](Call& c) {
        nn::gr::Vertex v;
        std::memcpy(&v, c.p(0), sizeof v);
        std::vector<uint32_t> words(c.b[1].size() / 4);
        std::memcpy(words.data(), c.p(1), words.size() * 4);
        nn::gx::sVramFlag = int8_t(c.i[3]);
        const uint32_t* end = v.makeEnableCommands(words.data());
        nn::gx::sVramFlag = 0;
        std::memcpy(c.p(1), words.data(), words.size() * 4);
        c.r[0] = uint32_t(end - words.data()) * 4;
    };
    t["gr_draw_commands"] = [](Call& c) {
        nn::gr::IndexStream s;
        std::memcpy(&s.address, c.p(1), 4);
        std::memcpy(&s.count, c.p(1) + 4, 4);
        s.bytes = c.b[1][8];
        std::vector<uint32_t> words(c.b[0].size() / 4);
        std::memcpy(words.data(), c.p(0), words.size() * 4);
        nn::gx::sVramFlag = int8_t(c.i[3]);
        const uint32_t* end = nn::gr::makeDrawCommands(words.data(), s);
        nn::gx::sVramFlag = 0;
        std::memcpy(c.p(0), words.data(), words.size() * 4);
        c.r[0] = uint32_t(end - words.data()) * 4;
    };
    // The iterator (buffer 1, 0x1C bytes) over the words of buffer 0, which the original has at the test heap's start:
    // its pointer words are that heap's addresses, read here as places in buffer 0 and written back as addresses.
    t["command_next"] = [](Call& c) {
        const uint8_t* const b = c.p(1);
        auto word = [&](int at) { uint32_t w; std::memcpy(&w, b + at, 4); return w; };
        const uint32_t* const words = reinterpret_cast<const uint32_t*>(c.p(0));
        auto place = [&](uint32_t a) { return words + (a - kLeafHeap) / 4; };
        auto address = [&](const uint32_t* p) { return p ? kLeafHeap + uint32_t(p - words) * 4 : 0u; };
        albw::display::CommandIterator it;
        it.base = place(word(0));
        it.count = word(4);
        it.cur = place(word(8));
        it.next();
        uint8_t* const o = c.p(1);
        auto put = [&](int at, uint32_t w) { std::memcpy(o + at, &w, 4); };
        o[0x0C] = it.valid;
        if (!it.valid)
            return;
        put(8, address(it.cur));
        o[0x0D] = it.mask;
        o[0x0E] = it.extra;
        o[0x0F] = it.consecutive;
        std::memcpy(o + 0x10, &it.reg, 2);
        put(0x14, address(it.param));
        put(0x18, address(it.extraParams));
    };
    // 0x00432EC0 on the object in buffer 0, its three places r1 to r3 and its two stack arguments (the count and the
    // limit) the first two words of buffer 1.
    t["three_arrays"] = [](Call& c) {
        albw::display::ThreeArrays<uint32_t> t3;
        for (int i = 0; i < 3; ++i) {
            std::memcpy(&t3.a[i].num, c.p(0) + 12 * i, 4);
            std::memcpy(&t3.a[i].max, c.p(0) + 12 * i + 4, 4);
            std::memcpy(&t3.a[i].data, c.p(0) + 12 * i + 8, 4);
        }
        uint32_t count, limit;
        std::memcpy(&count, c.p(1), 4);
        std::memcpy(&limit, c.p(1) + 4, 4);
        albw::display::setUpThreeArrays<uint32_t>(t3, c.i[1], c.i[2], c.i[3], int32_t(count), limit);
        for (int i = 0; i < 3; ++i) {
            std::memcpy(c.p(0) + 12 * i, &t3.a[i].num, 4);
            std::memcpy(c.p(0) + 12 * i + 4, &t3.a[i].max, 4);
            std::memcpy(c.p(0) + 12 * i + 8, &t3.a[i].data, 4);
        }
    };
    t["game_sin_cos"] = [](Call& c) { albw_crt::game_sin_cos(c.F(0), c.P(0), c.P(1)); };
    link_buttons::add<Call>(t, g_sincos);   // the Link button and gauge checks, button_<name>
    return t;
}

static std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> v;
    if (s == "-") return v;
    for (size_t k = 0; k + 1 < s.size(); k += 2) v.push_back((uint8_t)strtoul(s.substr(k, 2).c_str(), nullptr, 16));
    return v;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc > 1) {   // the player's code.bin: the tables some functions read
        FILE* f = fopen(argv[1], "rb");
        if (f) {
            std::vector<uint8_t> code;
            uint8_t chunk[1 << 16];
            size_t n;
            while ((n = fread(chunk, 1, sizeof chunk, f)) > 0) code.insert(code.end(), chunk, chunk + n);
            fclose(f);
            load_fast_math_tables(code.data(), code.size(), &g_fast);
            if (code.size() >= 0x5C3AB8 + sizeof g_sincos) memcpy(&g_sincos, code.data() + 0x5C3AB8, sizeof g_sincos);
        }
    }
    const auto fns = table();
    char line[1 << 16];
    while (fgets(line, sizeof line, stdin)) {
        std::vector<std::string> tok;
        for (char* p = strtok(line, " \n"); p; p = strtok(nullptr, " \n")) tok.push_back(p);
        if (tok.size() < 17) continue;
        Call c;
        for (int k = 0; k < 4; k++) c.i[k] = (uint32_t)strtoul(tok[1 + k].c_str(), nullptr, 16);
        for (int k = 0; k < 8; k++) c.f[k] = (uint32_t)strtoul(tok[5 + k].c_str(), nullptr, 16);
        for (int k = 0; k < 4 && 13 + k < (int)tok.size(); k++) c.b[k] = unhex(tok[13 + k]);
        const auto it = fns.find(tok[0]);
        if (it == fns.end()) { fprintf(stderr, "unknown function %s\n", tok[0].c_str()); return 4; }
        {
            const uint64_t mode = albw_float_mode_set();
            it->second(c);
            albw_float_mode_put(mode);
        }
        printf("%x %x %x %x %x", c.r[0], c.r[1], c.r[2], c.r[3], c.s0);
        for (int k = 0; k < 4; k++) {
            printf(" ");
            if (c.b[k].empty()) printf("-");
            for (uint8_t x : c.b[k]) printf("%02x", x);
        }
        printf("\n");
    }
    return 0;
}
