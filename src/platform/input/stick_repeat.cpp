#include "stick_repeat.h"

#include <algorithm>

#include "hid_pad.h"

namespace albw_input {

void StickRepeat::configure(int threshold_percent, int delay, int interval) {
    threshold_ = std::max(1, std::min(100, threshold_percent)) * kStickMax / 100;
    delay_ = std::max(1, delay);
    interval_ = std::max(1, interval);
    dir_ = 0;
    left_ = 0;
}

int StickRepeat::step(int value) {
    const int dir = value >= threshold_ ? 1 : value <= -threshold_ ? -1 : 0;
    if (dir == 0) { dir_ = 0; return 0; }
    if (dir != dir_) { dir_ = dir; left_ = delay_; return dir; }
    if (--left_ <= 0) { left_ = interval_; return dir; }
    return 0;
}

}  // namespace albw_input
