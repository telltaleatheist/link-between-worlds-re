// The game's clock (decision #812): logic runs in exact 1/60 s steps, owed from the host's monotonic clock with the
// remainder carried over; a stall is capped; the 3DS refresh signal is sent once per step; the 3DS system tick is
// derived from game time, never from wall time. The frame's wait takes the steps (step_wait.h). docs/clock.md has the evidence.
//
// Usage, once per drawn frame:
//     int owed = clock.begin_frame(now_ns);      // host monotonic nanoseconds
//     while (clock.next_step()) { /* one logic step; the refresh hook has already fired */ }
//     if (!owed) sleep 1 ms;                      // #812: no spinning
//
// The accounting is exact integer arithmetic: elapsed time is kept in units of 1/60 ns, so a step costs exactly
// 1,000,000,000 units and nothing drifts (the same exact-grid idea as albw-native's pacing.h, whose pace_grid_ns
// computes grid points by quotient and remainder; the code here is written for this project).
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../input/toml_lite.h"

namespace albw_clock {

constexpr uint64_t kStepsPerSecond = 60;            // decision #812 (the hardware's real rate is in docs/clock.md)
constexpr uint64_t kTickRate = 268111856;           // the 3DS system tick, ticks per second (ARM11 clock)
constexpr uint64_t kNsPerSecond = 1000000000ull;

struct ClockConfig {
    int stall_cap_ms = 250;   // the most real time one frame can add to the owed time (config key stall_cap_ms)
};

// The table this module reads from settings.toml; the settings layer reports every other table.
extern const char* const kClockTable;   // "clock"

// Reads only [clock] from a parsed settings document, over the defaults: stall_cap_ms, 17 to 5000. Unknown keys in
// [clock] and bad values are reported in `problems` (when not null); a bad value keeps the default.
ClockConfig clock_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
// The same from a text holding just [clock] (a convenience for tests and tools).
ClockConfig parse_clock_config(const std::string& text, std::vector<std::string>* problems);

// This module's commented section of the default settings file.
std::string default_settings_section();

class GameClock {
public:
    using RefreshHook = std::function<void(uint64_t step_index)>;   // step_index counts from 1

    explicit GameClock(const ClockConfig& config = ClockConfig(), uint64_t tick_origin = 0);

    // Called once, where the platform layer sends the 3DS refresh (vblank) signal: it fires exactly once per
    // logic step, inside next_step(), never per drawn frame.
    void set_refresh_hook(RefreshHook hook) { hook_ = std::move(hook); }

    // Adds the time since the last call to what is owed (at most the stall cap). Returns the steps owed now,
    // counting any left over from earlier calls. The first call only starts the clock. A clock that goes
    // backwards adds nothing.
    int begin_frame(uint64_t now_ns);

    // Runs one owed step: counts it, fires the refresh hook, returns true; false when none is owed.
    bool next_step();

    int owed() const { return (int)owed_; }
    uint64_t steps_run() const { return steps_run_; }
    bool stalled() const { return stalled_; }     // the last begin_frame hit the stall cap
    uint64_t stalls() const { return stalls_; }   // how many frames have hit it

    // The 3DS system tick at game time: tick_origin plus the ticks for the steps run. Inside a step it includes that
    // step (the game running its first step reads 1/60 s of ticks). Never reads wall time.
    uint64_t tick() const { return origin_ + ticks_for_steps(steps_run_); }

    // floor(steps * 268,111,856 / 60): the ticks in `steps` steps, exact (60 steps are 268,111,856 ticks).
    static uint64_t ticks_for_steps(uint64_t steps);

    void set_stall_cap_ms(int ms);

private:
    uint64_t cap_ns_;
    uint64_t origin_;
    uint64_t last_ns_ = 0;
    bool started_ = false;
    uint64_t credit_ = 0;      // owed time not yet a whole step, in 1/60 ns (always below 1e9)
    uint64_t owed_ = 0;
    uint64_t steps_run_ = 0;
    uint64_t stalls_ = 0;
    bool stalled_ = false;
    RefreshHook hook_;
};

}  // namespace albw_clock
