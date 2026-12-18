#include "effects.h"

#include <cmath>
#include <vector>

#include "game/common/game_tables.h"

namespace albw_audio {
namespace mixer {

namespace {

constexpr uint32_t kFrame = 160;

bool unit(float f) { return f >= 0.0f && f <= 1.0f; }   // 003DB9EC / 003DBF3C compare the float's bits to 0 and 1.0

int32_t add32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }
int32_t sub32(int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }
int32_t mul32(int32_t v, int32_t c) { return (int32_t)((uint32_t)v * (uint32_t)c); }   // the low 32 bits of a product
int32_t round7(int64_t v) { return (int32_t)(uint32_t)(uint64_t)((v + 0x40) >> 7); }   // (v + 0x40) >> 7, low 32 bits

// A delay line of whole DSP frames: reading gives what was written that many frames ago.
struct Line {
    std::vector<int32_t> buf;
    size_t pos = 0;
    void reset(uint32_t frames) { buf.assign((size_t)(frames < 1 ? 1 : frames) * kFrame, 0), pos = 0; }
    int32_t read() const { return buf[pos]; }
    void write(int32_t v) { buf[pos] = v; if (++pos == buf.size()) pos = 0; }
};

// The DSP's integers for a damping value: (1 - d) and d in 7 fractional bits, d capped at 0.95; a high-pass reverb sends
// ((d - 1), -d) instead (003DBAD0..003DBAF8, 003DC140..003DC2B8).
void damping_q7(float d, bool high_pass, int32_t* a, int32_t* b) {
    if (d > 0.95f) d = 0.95f;
    if (high_pass) {
        *a = (int32_t)((d - 1.0f) * 128.0f);
        *b = (int32_t)(-d * 128.0f);
    } else {
        *a = (int32_t)((1.0f - d) * 128.0f);
        *b = (int32_t)(d * 128.0f);
    }
}

class Delay : public Effect {
public:
    explicit Delay(const DelayParams& p) {
        channels_ = p.surround ? 4 : 2;
        const uint32_t frames = delay_frames(p.delay_ms);
        for (int c = 0; c < 4; c++) line_[c].reset(frames);
        g_ = (int32_t)(uint32_t)(p.feedback * 128.0f);   // 003DBAB8..003DBAC8
        damping_q7(p.damping, false, &a_, &b_);
    }
    // v = x - round7(d * g);  w = round7(v * a + f);  f' = w * b;  the line takes w;  the output is d.
    void process(int32_t* ch[4], int n) override {
        for (int c = 0; c < 4; c++) {
            if (c >= channels_) {
                for (int i = 0; i < n; i++) ch[c][i] = 0;
                continue;
            }
            for (int i = 0; i < n; i++) {
                const int32_t d = line_[c].read();
                const int32_t v = sub32(ch[c][i], round7((int64_t)d * g_));
                const int32_t w = round7((int64_t)v * a_ + f_[c]);
                f_[c] = mul32(w, b_);
                line_[c].write(w);
                ch[c][i] = d;
            }
        }
    }

private:
    int channels_;
    Line line_[4];
    int32_t g_, a_, b_, f_[4] = {0, 0, 0, 0};
};

class Reverb : public Effect {
public:
    explicit Reverb(const ReverbParams& p) {
        const uint32_t* def = albw::gameTables().filterSizes;   // data at USA 00716150, read by 003DC06C
        const uint32_t fs[3] = {p.filter_size[0] ? p.filter_size[0] : def[0], p.filter_size[1] ? p.filter_size[1] : def[1],
                                p.filter_size[2] ? p.filter_size[2] : def[2]};
        uint32_t cf[3];
        for (int k = 0; k < 3; k++) cf[k] = (uint32_t)(((uint64_t)fs[k] * 0xCCCCCCCDull) >> 32) >> 7;   // samples / 160
        for (int c = 0; c < 2; c++) {
            early_[c].reset(delay_frames(p.early_ms));
            pre_[c].reset(delay_frames(p.predelay_ms));
            comb_[0][c].reset(cf[0]);
            comb_[1][c].reset(cf[1]);
            ap_[c].reset(cf[2]);
        }
        for (int k = 0; k < 2; k++) comb_coef_[k] = comb_coefficient(p.fused_ms, cf[k]);
        early_g_ = (int32_t)(uint32_t)(p.early_gain * 128.0f);
        fused_g_ = (int32_t)(uint32_t)(p.fused_gain * 128.0f);
        ap_coef_ = (int32_t)(uint32_t)(p.coloration * 128.0f);
        damping_q7(p.damping, p.high_pass, &a_, &b_);
    }
    // Per front channel, in this order (the DSP's structure; the arithmetic is the cross-check's integer form):
    //   early = early line, tail = pre-delay line, both fed x;  comb i writes tail + round7(comb_i * coef_i);
    //   v = (comb_0 - comb_1) + round7(p * k)  (p the all-pass line's output), q = p - round7(v * k);
    //   L = (q * a + f + 0x40) >> 7, f' = L * b;  out = round7(L * fused_g + early * early_g).
    void process(int32_t* ch[4], int n) override {
        for (int c = 0; c < 4; c++) {
            if (c > 1) {
                for (int i = 0; i < n; i++) ch[c][i] = 0;
                continue;
            }
            for (int i = 0; i < n; i++) {
                const int32_t x = ch[c][i];
                const int32_t early = early_[c].read();
                early_[c].write(x);
                const int32_t tail = pre_[c].read();
                pre_[c].write(x);
                int32_t co[2];
                for (int k = 0; k < 2; k++) {
                    co[k] = comb_[k][c].read();
                    comb_[k][c].write(add32(tail, round7((int64_t)co[k] * comb_coef_[k])));
                }
                const int32_t p = ap_[c].read();
                const int32_t v = add32(sub32(co[0], co[1]), round7((int64_t)p * ap_coef_));
                ap_[c].write(v);
                const int32_t q = sub32(p, round7((int64_t)v * ap_coef_));
                const int32_t lp = add32(add32(mul32(q, a_), f_[c]), 0x40) >> 7;
                f_[c] = mul32(lp, b_);
                ch[c][i] = round7((int64_t)lp * fused_g_ + mul32(early, early_g_));
            }
        }
    }

private:
    Line early_[2], pre_[2], comb_[2][2], ap_[2];
    int32_t comb_coef_[2], early_g_, fused_g_, ap_coef_, a_, b_, f_[2] = {0, 0};
};

}  // namespace

bool valid(const DelayParams& p) { return unit(p.feedback) && unit(p.damping); }

bool valid(const ReverbParams& p) { return unit(p.coloration) && unit(p.damping) && unit(p.early_gain) && unit(p.fused_gain); }

uint32_t delay_frames(uint32_t ms) {
    const uint32_t us = ms * 1000u;   // 32-bit, as the original's mul
    uint32_t f = (uint32_t)(((uint64_t)us * 0xD6853CC1ull) >> 32) >> 12;
    return f < 1 ? 1 : f;
}

int32_t comb_coefficient(uint32_t fused_ms, uint32_t comb_frames) {
    const float t60 = (float)fused_ms * 0.001f * 32728.0f;
    const float n = (float)((int32_t)((comb_frames ? comb_frames : 1) * kFrame));
    return (int32_t)(std::pow(10.0f, n * -3.0f / t60) * 128.0f);
}

std::unique_ptr<Effect> make_delay(const DelayParams& p) {
    if (!valid(p)) return nullptr;
    return std::unique_ptr<Effect>(new Delay(p));
}

std::unique_ptr<Effect> make_reverb(const ReverbParams& p) {
    if (!valid(p)) return nullptr;
    return std::unique_ptr<Effect>(new Reverb(p));
}

}  // namespace mixer
}  // namespace albw_audio
