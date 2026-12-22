// Tests of src/platform/clock with a fake clock: the tests hand begin_frame the times a display would give; nothing
// reads a real clock, opens a window or plays sound. Prints one line per failed check and a summary line.
// Run through tests/differential/test_clock.py (and so tools/test_ledger.py).
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/clock/game_clock.h"
#include "../../src/platform/clock/step_wait.h"
#include "../native/quiet_faults.h"

using namespace albw_clock;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

// The time of display frame i at `hz`, in whole nanoseconds, rounded (exact for these rates to within 1 ns).
static uint64_t frame_time(uint64_t i, uint64_t hz) { return (i * 1000000000ull + hz / 2) / hz; }

// Runs `seconds` of a display at `hz`; every drawn frame runs the steps owed. Returns the steps run; checks along the
// way that steps_run is exactly the whole steps in the time elapsed (no drift) at every frame.
static uint64_t run_display(uint64_t hz, uint64_t seconds, bool* exact) {
    GameClock clock;
    *exact = true;
    uint64_t t0 = 7000000000ull;   // an arbitrary starting time
    clock.begin_frame(t0);
    for (uint64_t i = 1; i <= hz * seconds; i++) {
        uint64_t now = t0 + frame_time(i, hz);
        clock.begin_frame(now);
        while (clock.next_step()) {}
        uint64_t elapsed = now - t0;
        uint64_t whole = elapsed * 60 / 1000000000ull;
        if (clock.steps_run() != whole) *exact = false;
    }
    return clock.steps_run();
}

static void test_steps_per_second_at_any_refresh() {
    const uint64_t rates[] = {60, 120, 144, 30, 240};
    for (uint64_t hz : rates) {
        bool exact;
        uint64_t steps = run_display(hz, 600, &exact);   // ten minutes
        char what[96];
        snprintf(what, sizeof what, "%llu Hz: 36000 steps in 600 s (got %llu)", (unsigned long long)hz,
                 (unsigned long long)steps);
        CHECK(steps == 36000, what);
        snprintf(what, sizeof what, "%llu Hz: steps run equal the whole steps elapsed at every frame (no drift)",
                 (unsigned long long)hz);
        CHECK(exact, what);
    }
    // A display that is a little off 60 (59.94 Hz, 75 Hz) still gives 60 steps per second of the host's time.
    GameClock c;
    c.begin_frame(0);
    uint64_t now = 0;
    for (int i = 0; i < 59940 * 10 / 1000 * 60; i++) { now += 16683333; c.begin_frame(now); while (c.next_step()) {} }
    CHECK(c.steps_run() == now * 60 / 1000000000ull, "a 59.94 Hz display: steps follow the host's time, not its refreshes");
}

static void test_zero_one_or_two_steps_per_frame() {
    GameClock c;
    c.begin_frame(0);
    int zero = 0, one = 0, two = 0;
    for (uint64_t i = 1; i <= 1440; i++) {   // 144 Hz for 10 s
        int owed = c.begin_frame(frame_time(i, 144));
        while (c.next_step()) {}
        (owed == 0 ? zero : owed == 1 ? one : two)++;
    }
    CHECK(zero > 0 && one > 0 && two == 0, "144 Hz: some frames owe no step, none owe two");
    GameClock d;
    d.begin_frame(0);
    int most = 0;
    for (uint64_t i = 1; i <= 300; i++) {   // 30 Hz
        int owed = d.begin_frame(frame_time(i, 30));
        most = owed > most ? owed : most;
        while (d.next_step()) {}
    }
    CHECK(most >= 2 && most <= 3, "30 Hz: every frame owes two steps (three when rounding puts a frame a nanosecond late)");
}

static void test_stall_is_capped() {
    GameClock c;
    uint64_t now = 1000000000ull;
    c.begin_frame(now);
    for (int i = 0; i < 60; i++) { now += 16666667; c.begin_frame(now); while (c.next_step()) {} }
    uint64_t before = c.steps_run();
    now += 2000000000ull;                       // a 2-second stall
    int owed = c.begin_frame(now);
    CHECK(owed <= 15 && owed >= 14, "a 2-second stall owes at most 15 steps");
    CHECK(c.stalled() && c.stalls() == 1, "the stall is reported");
    while (c.next_step()) {}
    CHECK(c.steps_run() - before == (uint64_t)owed, "only the capped steps run");
    now += 16666667;
    owed = c.begin_frame(now);
    CHECK(owed <= 2 && !c.stalled(), "the frame after a stall is ordinary: no catch-up of the lost time");
    while (c.next_step()) {}
    // The cap is a config key.
    ClockConfig cfg = parse_clock_config("[clock]\nstall_cap_ms = 100\n", nullptr);
    GameClock d(cfg);
    d.begin_frame(0);
    int o = d.begin_frame(5000000000ull);
    CHECK(o == 6, "a 100 ms cap owes 6 steps after a long stall");
    GameClock e;
    e.begin_frame(0);
    CHECK(e.begin_frame(250000000ull) == 15 && !e.stalled(), "exactly the cap (250 ms) is not a stall: 15 steps");
    // Unconsumed steps stay owed and add up with the next frame's.
    GameClock f;
    f.begin_frame(0);
    int first = f.begin_frame(50000000ull);
    int second = f.begin_frame(100000000ull);
    CHECK(first == 3 && second == 6, "steps not run stay owed");
    // A clock that goes backwards adds nothing and does not break the next frame.
    GameClock g;
    g.begin_frame(1000000000ull);
    CHECK(g.begin_frame(500000000ull) == 0, "time going backwards owes nothing");
    CHECK(g.begin_frame(516666667ull) == 1, "and the next frame counts from the earlier time");
}

static void test_tick_follows_game_time() {
    CHECK(kTickRate == 268111856ull, "the tick rate");
    CHECK(GameClock::ticks_for_steps(60) == 268111856ull, "60 steps are exactly one second of ticks");
    CHECK(GameClock::ticks_for_steps(0) == 0 && GameClock::ticks_for_steps(1) == 4468530ull,
          "one step is 4,468,530 ticks (rounded down)");
    uint64_t sum = 0;
    for (int i = 1; i <= 60; i++) {
        uint64_t d = GameClock::ticks_for_steps(i) - GameClock::ticks_for_steps(i - 1);
        CHECK(d == 4468530ull || d == 4468531ull, "each step advances by 4,468,530 or 4,468,531 ticks");
        sum += d;
    }
    CHECK(sum == 268111856ull, "the 60 advances of a second add up exactly");
    // The tick at a step is the same whatever the display did: two displays, same steps, same tick.
    GameClock a, b(ClockConfig(), 0);
    a.begin_frame(0);
    b.begin_frame(0);
    for (uint64_t i = 1; i <= 60; i++) { a.begin_frame(frame_time(i, 60)); while (a.next_step()) {} }
    for (uint64_t i = 1; i <= 144; i++) { b.begin_frame(frame_time(i, 144)); while (b.next_step()) {} }
    CHECK(a.steps_run() == 60 && b.steps_run() == 60 && a.tick() == b.tick() && a.tick() == 268111856ull,
          "after one second the tick is 268,111,856 on a 60 Hz and a 144 Hz display");
    // A stall changes wall time, not the tick: the tick only moves by the steps that ran.
    GameClock s;
    s.begin_frame(0);
    s.begin_frame(10000000000ull);   // 10 seconds of stall
    while (s.next_step()) {}
    CHECK(s.tick() == GameClock::ticks_for_steps(s.steps_run()) && s.tick() < 268111856ull,
          "ten seconds of stall advance the tick by only the capped steps");
    GameClock o(ClockConfig(), 123456789ull);
    CHECK(o.tick() == 123456789ull, "a tick origin is the tick before any step");
    o.begin_frame(0);
    o.begin_frame(16666667ull);
    o.next_step();
    CHECK(o.tick() == 123456789ull + 4468530ull, "inside the first step the tick includes that step");
}

static void test_refresh_hook_once_per_step() {
    GameClock c;
    std::vector<uint64_t> seen;
    c.set_refresh_hook([&](uint64_t i) { seen.push_back(i); });
    c.begin_frame(0);
    int frames_with_no_step = 0;
    for (uint64_t i = 1; i <= 144 * 5; i++) {
        size_t before = seen.size();
        int owed = c.begin_frame(frame_time(i, 144));
        CHECK(seen.size() == before, "begin_frame does not fire the hook");
        if (!owed) frames_with_no_step++;
        while (c.next_step()) {}
    }
    CHECK(seen.size() == c.steps_run() && seen.size() == 300, "the hook fired once per step: 300 in 5 seconds");
    bool consecutive = true;
    for (size_t i = 0; i < seen.size(); i++) consecutive = consecutive && seen[i] == i + 1;
    CHECK(consecutive, "the step indices are 1, 2, 3 ... with none repeated or skipped");
    CHECK(frames_with_no_step > 0, "drawn frames with no step fired nothing");
    // A frame that owes steps the caller does not run fires nothing until they run.
    GameClock d;
    int calls = 0;
    d.set_refresh_hook([&](uint64_t) { calls++; });
    d.begin_frame(0);
    d.begin_frame(100000000ull);
    CHECK(calls == 0 && d.owed() == 6, "owed steps that are not run do not fire the hook");
    d.next_step();
    CHECK(calls == 1, "running one fires it once");
    CHECK(!GameClock().next_step(), "no step owed: next_step is false");
}

// The frame's wait, with a host whose clock moves only when the test or a rest moves it.
static void test_step_wait() {
    uint64_t now = 5000000000ull, rests = 0, threads_ns = 0;
    std::vector<char> order;
    GameClock clock;
    clock.set_refresh_hook([&](uint64_t) { order.push_back('s'); });
    StepWait wait(&clock, {[&] { return now; },
                           [&](uint64_t ns) { now += ns; rests++; order.push_back('r'); },
                           [&](int64_t ns) { threads_ns += (uint64_t)ns; order.push_back('t'); }});
    wait.wait_for_step();   // the first only starts the clock: a whole step is waited for
    CHECK(clock.steps_run() == 1 && rests == 17 && now == 5017000000ull, "the first wait: 17 rests of 1 ms, then one step");
    CHECK(order.front() == 't' && order.back() == 's' && order.size() == 19, "the threads run first, the step comes last");
    for (int i = 0; i < 59; i++) wait.wait_for_step();
    CHECK(clock.steps_run() == 60 && threads_ns == 1000000000ull, "60 waits: 60 steps, exactly a second of the game's time");
    CHECK(now >= 6000000000ull && now < 6001000000ull, "and a second of the host's, to within a rest");
    // A frame that took longer than a step: the step owed is taken at once.
    order.clear();
    now += 17000000;
    wait.wait_for_step();
    CHECK(std::string(order.begin(), order.end()) == "ts", "a step owed is taken with no rest");
    // A stall of ten seconds: 15 steps at once (the cap), then the pace again. One step a wait throughout.
    GameClock stalled;
    rests = 0;
    StepWait after(&stalled, {[&] { return now; }, [&](uint64_t ns) { now += ns; rests++; }, [](int64_t) {}});
    after.wait_for_step();
    rests = 0;
    now += 10000000000ull;
    int at_once = 0;
    while (rests == 0) {
        const uint64_t before = stalled.steps_run();
        after.wait_for_step();
        CHECK(stalled.steps_run() == before + 1, "one step a wait after a stall");
        if (rests == 0) at_once++;
    }
    CHECK(at_once == 15 && stalled.stalls() == 1, "ten seconds away owe 15 steps");
    uint64_t sum = 0;
    bool near = true;
    for (uint64_t i = 0; i < 60; i++) {
        const int64_t ns = StepWait::step_ns(120 + i);
        near = near && (ns == 16666666 || ns == 16666667);
        sum += (uint64_t)ns;
    }
    CHECK(near && sum == 1000000000ull, "steps of 16,666,666 or 16,666,667 ns, a second for every 60");
}

static void test_config() {
    std::vector<std::string> problems;
    ClockConfig d = parse_clock_config(default_settings_section(), &problems);
    CHECK(problems.empty() && d.stall_cap_ms == 250, "the default file reads back as the default (250 ms)");
    CHECK(parse_clock_config("", &problems).stall_cap_ms == 250 && problems.empty(), "an empty file gives the default");
    CHECK(parse_clock_config("[clock]\nstall_cap_ms = 500 # half a second\n", &problems).stall_cap_ms == 500 &&
              problems.empty(),
          "a value with a comment after it");
    ClockConfig u = parse_clock_config("[clock]\nturbo = 3\nstall_cap_ms = 400\n", &problems);
    CHECK(u.stall_cap_ms == 400 && problems.size() == 1, "an unknown key is reported and ignored");
    ClockConfig b = parse_clock_config("[clock]\nstall_cap_ms = 99999\n", &problems);
    CHECK(b.stall_cap_ms == 250 && problems.size() == 1, "a number out of range keeps the default");
    b = parse_clock_config("[clock]\nstall_cap_ms = \"long\"\n", &problems);
    CHECK(b.stall_cap_ms == 250 && problems.size() == 1, "a word where a number belongs keeps the default");
    parse_clock_config("[keyboard]\na = \"X\"\n[extras]\nfoo = 1\n[clock]\nstall_cap_ms = 300\n", &problems);
    CHECK(problems.empty(), "keys in other modules' tables are left alone");
    CHECK(parse_clock_config("[keyboard]\nstall_cap_ms = 100\n", &problems).stall_cap_ms == 250,
          "the clock's key in another module's table is not read");
    b = parse_clock_config("[clock]\nstall_cap_ms = 5\n", &problems);
    CHECK(b.stall_cap_ms == 250 && problems.size() == 1, "a cap below one step is refused");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"steps_per_second_at_any_refresh", test_steps_per_second_at_any_refresh},
        {"zero_one_or_two_steps_per_frame", test_zero_one_or_two_steps_per_frame},
        {"stall_is_capped", test_stall_is_capped},
        {"tick_follows_game_time", test_tick_follows_game_time},
        {"refresh_hook_once_per_step", test_refresh_hook_once_per_step},
        {"step_wait", test_step_wait},
        {"config", test_config},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("clock_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
