#include "step_wait.h"

namespace albw_clock {

int64_t StepWait::step_ns(uint64_t steps) {
    const uint64_t in_second = steps % kStepsPerSecond;
    return (int64_t)((in_second + 1) * kNsPerSecond / kStepsPerSecond - in_second * kNsPerSecond / kStepsPerSecond);
}

void StepWait::wait_for_step() {
    host_.run_threads(step_ns(clock_->steps_run()));
    clock_->begin_frame(host_.now_ns());
    while (!clock_->next_step()) {
        host_.rest(kRestNs);
        clock_->begin_frame(host_.now_ns());
    }
}

}  // namespace albw_clock
