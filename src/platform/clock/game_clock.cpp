#include "game_clock.h"

#include "../input/toml_lite.h"

namespace albw_clock {

GameClock::GameClock(const ClockConfig& config, uint64_t tick_origin) : origin_(tick_origin) {
    set_stall_cap_ms(config.stall_cap_ms);
}

void GameClock::set_stall_cap_ms(int ms) {
    if (ms < 17) ms = 17;   // less than one step would never owe anything
    cap_ns_ = (uint64_t)ms * 1000000ull;
}

int GameClock::begin_frame(uint64_t now_ns) {
    stalled_ = false;
    if (!started_) {
        started_ = true;
        last_ns_ = now_ns;
        return (int)owed_;
    }
    uint64_t dt = now_ns > last_ns_ ? now_ns - last_ns_ : 0;
    last_ns_ = now_ns;
    if (dt > cap_ns_) {
        dt = cap_ns_;
        stalled_ = true;
        stalls_++;
    }
    credit_ += dt * kStepsPerSecond;            // 1/60 ns units: one step is 1e9 of them
    owed_ += credit_ / kNsPerSecond;
    credit_ %= kNsPerSecond;
    return (int)owed_;
}

bool GameClock::next_step() {
    if (!owed_) return false;
    owed_--;
    steps_run_++;
    if (hook_) hook_(steps_run_);
    return true;
}

uint64_t GameClock::ticks_for_steps(uint64_t steps) {
    return (steps / kStepsPerSecond) * kTickRate + (steps % kStepsPerSecond) * kTickRate / kStepsPerSecond;
}

const char* const kClockTable = "clock";

ClockConfig clock_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems_out) {
    ClockConfig c;
    std::vector<std::string> problems;
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 6, "clock.") != 0) continue;   // another module's table
        if (kv.first == "clock.stall_cap_ms") {
            if (kv.second.type == albw_input::TomlValue::kInt && kv.second.num >= 17 && kv.second.num <= 5000)
                c.stall_cap_ms = (int)kv.second.num;
            else
                problems.push_back("clock.stall_cap_ms: expected a whole number from 17 to 5000; kept " +
                                   std::to_string(c.stall_cap_ms));
        } else {
            problems.push_back(kv.first + ": unknown key, ignored");
        }
    }
    if (problems_out) *problems_out = problems;
    return c;
}

ClockConfig parse_clock_config(const std::string& text, std::vector<std::string>* problems) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p;
    ClockConfig c = clock_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors) p.push_back(e);
    if (problems) *problems = p;
    return c;
}

std::string default_settings_section() {
    return "# ---- The game's clock.\n"
           "[clock]\n"
           "# After a stall (a debugger, a dragged window, a sleeping laptop) the game is owed at most this much time,\n"
           "# in milliseconds (17 to 5000), so it does not race to catch up. 250 is 15 steps.\n"
           "stall_cap_ms = " + std::to_string(ClockConfig().stall_cap_ms) + "\n";
}

}  // namespace albw_clock
