// Turns a held stick axis into presses that repeat (ours, for the menu: the game's own pad has no such thing). It fires the step the axis passes the
// threshold, again after `delay` steps, then every `interval` steps while the axis stays past it on the same side.
#pragma once

namespace albw_input {

class StickRepeat {
public:
    // threshold_percent: how far past center (of kStickMax, after the dead zone) the axis must be, 1 to 100; delay and interval in 1/60 s steps (at least 1).
    StickRepeat(int threshold_percent = 50, int delay = 24, int interval = 6) { configure(threshold_percent, delay, interval); }
    void configure(int threshold_percent, int delay, int interval);
    // One step with the axis value, -kStickMax to kStickMax. Returns +1 or -1 on a step that fires, else 0.
    int step(int value);

private:
    int threshold_ = 16383, delay_ = 24, interval_ = 6;
    int dir_ = 0, left_ = 0;
};

}  // namespace albw_input
