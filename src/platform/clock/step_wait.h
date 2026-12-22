// The game's wait for the screens' refresh, answered by the game clock (docs/clock.md, "The frame's wait"): one step of
// 1/60 s taken for each, once the host's clock owes it. The host's time, its sleep and the game's other threads come in
// as functions, so the tests give their own.
#pragma once
#include <cstdint>
#include <functional>

#include "game_clock.h"

namespace albw_clock {

struct StepHost {
    std::function<uint64_t()> now_ns;         // the host's monotonic clock
    std::function<void(uint64_t ns)> rest;    // the host thread sleeps about this long
    // The game's other threads run, and what they wait for falls due, over `ns` of the game's own time.
    std::function<void(int64_t ns)> run_threads;
};

class StepWait {
public:
    StepWait(GameClock* clock, StepHost host) : clock_(clock), host_(std::move(host)) {}

    // One step: the other threads' 1/60 s first, then, once the clock owes one, the step, whose hook sends the refresh.
    // A step already owed is taken at once, so the game makes up a stall's steps (as many as the clock's cap lets it owe).
    void wait_for_step();

    // The length of the step after `steps` steps, in whole nanoseconds: 60 of them are exactly a second.
    static int64_t step_ns(uint64_t steps);

private:
    static constexpr uint64_t kRestNs = 1000000;   // 1 ms (decision #812)
    GameClock* clock_;
    StepHost host_;
};

}  // namespace albw_clock
