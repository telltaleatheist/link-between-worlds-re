#include "step_motion.h"

namespace albw {

float start_speed_to_reach(uint32_t n, float drop, float from, float to) {   // 0x004F8184
    float sum = 0.0f;     // s3: the first step when n is odd, then the first of each pair
    float sum2 = 0.0f;    // s5: the second of each pair
    float step = 0.0f;    // s4
    if (n & 1u) {
        step -= drop;
        sum += step;
    }
    for (uint32_t pairs = n >> 1; pairs != 0; --pairs) {
        step -= drop;
        sum += step;
        step -= drop;
        sum2 += step;
    }
    sum += sum2;
    return (to - sum - from) / (float)n;
}

}  // namespace albw
