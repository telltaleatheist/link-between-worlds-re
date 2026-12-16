#include "frame_queue.h"

#include <algorithm>
#include <cstring>

namespace albw_audio {

uint64_t dsp_frames_total(uint64_t steps) {
    // frames = steps * 268111856 / 78643200, reduced by 16: steps * 16756991 / 4915200
    const uint64_t num = 16756991, den = 4915200;
    return (steps / den) * num + (steps % den) * num / den;
}

FrameQueue::FrameQueue(size_t target_samples, size_t max_samples) : target_(target_samples), max_(max_samples) {
    if (target_ < 1) target_ = 1;
    if (max_ < target_ + kFrameSamples) max_ = target_ + kFrameSamples;
    cap_ = (max_ + kFrameSamples - 1) / kFrameSamples * kFrameSamples + kFrameSamples;   // room for a whole frame past max
    ring_.assign(cap_ * 2, 0);
}

void FrameQueue::push_frame(const int16_t* lr) {
    stats_.submitted_frames++;
    // Drop the oldest whole frame (what is left of it) until this one fits under the ceiling.
    while (count_ + kFrameSamples > max_ && count_ > 0) {
        size_t drop = kFrameSamples - head_off_;
        if (drop > count_) drop = count_;
        rd_ = (rd_ + drop) % cap_;
        count_ -= drop;
        head_off_ = 0;
        stats_.dropped_frames++;
    }
    size_t wr = (rd_ + count_) % cap_;
    for (size_t i = 0; i < kFrameSamples; i++) {
        ring_[2 * wr] = lr[2 * i];
        ring_[2 * wr + 1] = lr[2 * i + 1];
        wr = (wr + 1) % cap_;
    }
    count_ += kFrameSamples;
}

static inline int16_t apply_gain(int16_t s, int g) {
    if (g == 1000) return s;
    int32_t v = (int32_t)s * g;
    v = v >= 0 ? (v + 500) / 1000 : -((-v + 500) / 1000);
    return (int16_t)v;   // the gain is at most 1, so the result never leaves 16 bits
}

void FrameQueue::pull(int16_t* out, size_t n) {
    if (!playing_) {
        if (count_ >= target_) playing_ = true;
    }
    size_t have = 0;
    if (playing_) {
        have = std::min(count_, n);
        const int g = mute_ ? 0 : gain_;
        for (size_t i = 0; i < have; i++) {
            out[2 * i] = apply_gain(ring_[2 * rd_], g);
            out[2 * i + 1] = apply_gain(ring_[2 * rd_ + 1], g);
            rd_ = (rd_ + 1) % cap_;
        }
        count_ -= have;
        head_off_ = (head_off_ + have) % kFrameSamples;
        stats_.played_samples += have;
        if (have < n) {
            stats_.underruns++;
            stats_.silent_samples += n - have;
            playing_ = false;   // fill to the target again before playing on
        }
    } else {
        stats_.priming_samples += n;
    }
    if (have < n) memset(out + 2 * have, 0, (n - have) * 2 * sizeof(int16_t));
}

}  // namespace albw_audio
