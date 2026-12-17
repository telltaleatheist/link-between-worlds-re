// Tests of src/platform/audio: the DSP cadence, the buffer policy, volume and mute, the [audio] settings, and the SDL stream
// on the dummy audio driver. Nothing ever plays out loud: the test program refuses to open a device unless SDL_AUDIO_DRIVER is
// "dummy". Prints one line per failed check and a summary line.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/audio/audio_output.h"
#include "../../src/platform/clock/game_clock.h"
#include "../native/quiet_faults.h"

using namespace albw_audio;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

static std::vector<int16_t> frame_of(int16_t l, int16_t r) {
    std::vector<int16_t> f(kFrameSamples * 2);
    for (uint32_t i = 0; i < kFrameSamples; i++) { f[2 * i] = l; f[2 * i + 1] = r; }
    return f;
}

static void test_cadence_exact() {
    CHECK(kDspRateNumerator / kDspRateDivisor == 32728 && kStreamRate == 32728, "the DSP rate is 268,111,856 / 8192 = 32,728.498 Hz");
    CHECK(dsp_frames_total(0) == 0 && dsp_frames_total(60) == 204 && dsp_frames_total(120) == 409, "60 steps are 204 frames, 120 are 409");
    CHECK(dsp_frames_total(4915200) == 16756991, "after 4,915,200 steps (22.75 hours) the count is exactly 16,756,991 frames");
    CHECK(dsp_frames_total(4915200 * 3 + 77) == 16756991ull * 3 + dsp_frames_total(77), "the pattern repeats exactly, with no drift");
    // Compare with long-hand: floor(steps * 268111856 / 78643200) using 128-bit arithmetic.
    bool same = true;
    for (uint64_t s : {1ull, 7ull, 59ull, 3600ull, 216000ull, 1000003ull, 4915199ull, 9830401ull, 123456789012ull}) {
        unsigned __int128 v = (unsigned __int128)s * 268111856ull / 78643200ull;
        same = same && dsp_frames_total(s) == (uint64_t)v;
    }
    CHECK(same, "it equals floor(steps x 268,111,856 / 78,643,200) at spot checks, a very large count included");
    AudioOutput out;
    uint64_t total = 0;
    int lo = 99, hi = 0;
    bool exact = true;
    for (int i = 1; i <= 36000; i++) {   // ten minutes of steps
        int n = out.frames_owed_this_step();
        lo = n < lo ? n : lo;
        hi = n > hi ? n : hi;
        total += (uint64_t)n;
        exact = exact && total == dsp_frames_total((uint64_t)i);
    }
    CHECK(lo == 3 && hi == 4, "every step owes 3 or 4 frames (3.409 on average)");
    CHECK(exact && total == dsp_frames_total(36000) && out.steps() == 36000, "the running total equals the exact count at every step");
    CHECK(total == 122731, "ten minutes owe 122,731 frames");
}

static void test_stall_owes_only_capped_steps() {
    // The clock caps a 2-second stall at 15 steps; the sound owes only those steps' frames.
    albw_clock::GameClock clock;
    AudioOutput out;
    uint64_t frames = 0;
    clock.set_refresh_hook([&](uint64_t) { frames += (uint64_t)out.frames_owed_this_step(); });
    clock.begin_frame(1000000000ull);
    clock.begin_frame(3000000000ull);   // 2 s later
    while (clock.next_step()) {}
    CHECK(clock.steps_run() == 15 && out.steps() == 15, "a 2-second stall runs 15 steps and the sound counts 15");
    CHECK(frames == dsp_frames_total(15) && frames <= 15 * 4, "and owes 51 frames, no more");
    // A faster screen changes nothing: 144 Hz for 10 s gives the same total as 60 Hz.
    albw_clock::GameClock c2;
    AudioOutput o2;
    uint64_t f2 = 0;
    c2.set_refresh_hook([&](uint64_t) { f2 += (uint64_t)o2.frames_owed_this_step(); });
    c2.begin_frame(0);
    for (uint64_t i = 1; i <= 1440; i++) { c2.begin_frame((i * 1000000000ull + 72) / 144); while (c2.next_step()) {} }
    CHECK(c2.steps_run() == 600 && f2 == dsp_frames_total(600), "144 Hz for 10 s: the same frames as 60 Hz");
}

static void test_queue_underrun_and_priming() {
    FrameQueue q(kFrameSamples * 2, kFrameSamples * 8);   // target 2 frames, ceiling 8
    std::vector<int16_t> out(2 * 160), f = frame_of(100, -100);
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    bool silent = true;
    for (int16_t s : out) silent = silent && s == 0;
    CHECK(silent && !q.playing() && q.stats().priming_samples == 160 && q.queued_samples() == 160 && q.stats().underruns == 0,
          "below the target the queue plays silence and keeps the sound: priming, not an underrun");
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    CHECK(q.playing() && out[0] == 100 && out[1] == -100 && q.stats().played_samples == 160 && q.queued_samples() == 160,
          "at the target it plays, oldest first");
    q.pull(out.data(), 160);
    CHECK(q.queued_samples() == 0 && q.stats().underruns == 0 && q.playing(), "taking exactly what is queued is not an underrun");
    q.pull(out.data(), 100);
    silent = true;
    for (size_t i = 0; i < 200; i++) silent = silent && out[i] == 0;
    CHECK(silent && q.stats().underruns == 1 && q.stats().silent_samples == 100 && !q.playing(), "running dry plays silence and counts one underrun");
    q.pull(out.data(), 100);
    CHECK(q.stats().underruns == 1 && q.stats().priming_samples == 160 + 100, "after a dry spell it waits for the target again; it is not a second underrun");
    // A partial pull: sound then silence in one call.
    FrameQueue p(1, 160 * 8);
    p.push_frame(f.data());
    std::vector<int16_t> big(2 * 400);
    p.pull(big.data(), 400);
    CHECK(big[0] == 100 && big[2 * 159] == 100 && big[2 * 160] == 0 && big[2 * 399 + 1] == 0 && p.stats().underruns == 1 && p.stats().silent_samples == 240,
          "a pull longer than the queue gets all the sound, then silence, as one underrun");
    // Pulls that cut a frame in two read the right samples.
    FrameQueue w(1, 160 * 8);
    std::vector<int16_t> ramp(2 * 160);
    for (int i = 0; i < 160; i++) { ramp[2 * i] = (int16_t)i; ramp[2 * i + 1] = (int16_t)(-i); }
    w.push_frame(ramp.data());
    std::vector<int16_t> a(2 * 70), b(2 * 90);
    w.pull(a.data(), 70);
    w.pull(b.data(), 90);
    CHECK(a[2 * 69] == 69 && b[0] == 70 && b[2 * 89] == 159 && b[2 * 89 + 1] == -159 && w.stats().underruns == 0, "a frame can be read in pieces without loss");
}

static void test_queue_overflow_drops_oldest_whole_frames() {
    FrameQueue q(160, 160 * 4);   // ceiling: 4 frames
    std::vector<int16_t> out(2 * 160);
    for (int i = 1; i <= 4; i++) { std::vector<int16_t> f = frame_of((int16_t)i, 0); q.push_frame(f.data()); }
    CHECK(q.queued_samples() == 640 && q.stats().dropped_frames == 0, "up to the ceiling nothing is dropped");
    std::vector<int16_t> f5 = frame_of(5, 0);
    q.push_frame(f5.data());
    CHECK(q.queued_samples() == 640 && q.stats().dropped_frames == 1, "one frame past the ceiling drops one oldest frame");
    q.pull(out.data(), 160);
    CHECK(out[0] == 2, "the oldest frame went; frame 2 plays first");
    // Dropping after a half-played frame removes what is left of it as one frame.
    FrameQueue h(160, 160 * 4);
    for (int i = 1; i <= 4; i++) { std::vector<int16_t> f = frame_of((int16_t)i, 0); h.push_frame(f.data()); }
    h.pull(out.data(), 100);
    std::vector<int16_t> f6 = frame_of(6, 0);
    h.push_frame(f6.data());   // 540 queued + 160 > 640: the half-played frame 1 (60 left) is dropped
    CHECK(h.stats().dropped_frames == 1 && h.queued_samples() == 480 + 160, "a half-played oldest frame is dropped as one frame");
    h.pull(out.data(), 160);
    CHECK(out[0] == 2, "and the next frame is whole");
    // A long flood keeps the queue at or under the ceiling and counts every drop.
    FrameQueue fl(160, 160 * 5);
    std::vector<int16_t> f = frame_of(1, 1);
    for (int i = 0; i < 1000; i++) fl.push_frame(f.data());
    CHECK(fl.queued_samples() <= 160 * 5 && fl.stats().dropped_frames == 995 && fl.stats().submitted_frames == 1000, "1000 frames into a 5-frame ceiling: 995 dropped, 5 kept");
    // The ceiling is at least the target plus a frame.
    FrameQueue odd(1000, 10);
    CHECK(odd.max_samples() >= odd.target_samples() + kFrameSamples, "a ceiling below the target is raised");
}

static void test_volume_and_mute() {
    FrameQueue q(1, 160 * 4);
    std::vector<int16_t> out(2 * 160), f(2 * 160);
    for (int i = 0; i < 160; i++) { f[2 * i] = (int16_t)(i * 200 - 16000); f[2 * i + 1] = 32767; }
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    CHECK(!memcmp(out.data(), f.data(), f.size() * 2), "full volume passes the samples through unchanged");
    q.set_gain_permille(500);
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    CHECK(out[2 * 100] == (int16_t)(((100 * 200 - 16000) * 500 + (100 * 200 - 16000 >= 0 ? 500 : -500)) / 1000) && out[1] == 16384 && out[0] == -8000, "50 percent halves the samples (rounded)");
    q.set_gain_permille(0);
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    bool zero = true;
    for (int16_t s : out) zero = zero && s == 0;
    CHECK(zero, "volume 0 is silence");
    q.set_gain_permille(1000);
    q.set_mute(true);
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    zero = true;
    for (int16_t s : out) zero = zero && s == 0;
    CHECK(zero && q.stats().played_samples == 160 * 4 && q.stats().underruns == 0, "mute silences the output but the sound still moves through the queue");
    q.set_mute(false);
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    CHECK(!memcmp(out.data(), f.data(), f.size() * 2), "unmuting brings the sound back at the set volume");
    q.set_gain_permille(5000);
    q.push_frame(f.data());
    q.pull(out.data(), 160);
    CHECK(!memcmp(out.data(), f.data(), f.size() * 2), "a volume above 100 percent is held at 100");
    q.set_gain_permille(1000);
    FrameQueue neg(1, 160 * 4);
    std::vector<int16_t> lo = frame_of(-32768, 32767), r(2 * 160);
    neg.set_gain_permille(999);
    neg.push_frame(lo.data());
    neg.pull(r.data(), 160);
    CHECK(r[0] == -32735 && r[1] == 32734, "the extremes scale without wrapping (-32768 x 0.999 = -32735)");
    AudioOutput o;
    CHECK(o.volume_permille() == 1000 && !o.muted(), "a new output is at full volume, not muted");
    o.set_volume_percent(30);
    o.set_mute(true);
    CHECK(o.volume_permille() == 300 && o.muted(), "set_volume_percent(30) is 300 of 1000");
    AudioConfig cfg;
    cfg.volume = 65;
    cfg.mute = false;
    o.apply_config(cfg);
    CHECK(o.volume_permille() == 650 && !o.muted(), "apply_config sets the volume and mute from [audio]");
    o.set_volume_percent(250);
    CHECK(o.volume_permille() == 1000, "a volume above 100 percent is held at 100");
}

static void test_config() {
    std::vector<std::string> p;
    AudioConfig d = parse_audio_config(default_settings_section(), &p);
    CHECK(p.empty() && d.volume == 100 && !d.mute && d.target_ms == 50 && d.max_ms == 250, "the default section reads back as the defaults");
    AudioConfig c = parse_audio_config("[audio]\nvolume = 40\nmute = true\ntarget_ms = 80\nmax_ms = 400\n", &p);
    CHECK(p.empty() && c.volume == 40 && c.mute && c.target_ms == 80 && c.max_ms == 400, "every key is read");
    CHECK(parse_audio_config("", &p).volume == 100 && p.empty(), "an empty file gives the defaults");
    AudioConfig b = parse_audio_config("[audio]\nvolume = 150\nmute = 3\ntarget_ms = \"soon\"\n", &p);
    CHECK(p.size() == 3 && b.volume == 100 && !b.mute && b.target_ms == 50, "bad values are reported and keep their defaults");
    b = parse_audio_config("[audio]\ntarget_ms = 300\nmax_ms = 310\n", &p);
    CHECK(p.size() == 1 && b.max_ms == 500, "a ceiling too near the target is reported and moved out");
    b = parse_audio_config("[audio]\nturbo = 1\nvolume = 20\n[keyboard]\na = \"X\"\n", &p);
    CHECK(p.size() == 1 && b.volume == 20, "an unknown key is reported; another module's table is left alone");
    CHECK(parse_audio_config("[clock]\nvolume = 5\n", &p).volume == 100 && p.empty(), "the audio keys are read only from [audio]");
}

static bool device_is_dummy() {
    const char* d = getenv("SDL_AUDIO_DRIVER");
    return d && !strcmp(d, "dummy");
}

static void test_no_device_never_blocks_and_counts() {
    AudioOutput out;
    CHECK(!out.is_open(), "a new output is not open");
    std::vector<int16_t> f = frame_of(1, 2);
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 20000; i++) out.submit_frame(f.data());
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    CHECK(out.discarded_frames() == 20000 && ms < 1000, "with no device, 20,000 submits return at once and are counted as discarded");
    CHECK(out.frames_owed_this_step() == 3, "and the cadence still counts");
}

static void test_dummy_device_plays_and_submit_never_blocks() {
    if (!device_is_dummy()) { CHECK(false, "SDL_AUDIO_DRIVER is not dummy: refusing to open a sound device"); return; }
    SDL_InitSubSystem(SDL_INIT_AUDIO);
    CHECK(SDL_GetCurrentAudioDriver() && !strcmp(SDL_GetCurrentAudioDriver(), "dummy"), "SDL picked the dummy audio driver");
    AudioConfig cfg;
    cfg.target_ms = 20;
    cfg.max_ms = 100;
    AudioOutput out(cfg);
    CHECK(out.open() && out.is_open(), "the dummy device opens");
    std::vector<int16_t> f = frame_of(1000, -1000);
    // A flood far past the ceiling: submit never waits.
    auto t0 = std::chrono::steady_clock::now();
    for (int i = 0; i < 5000; i++) out.submit_frame(f.data());
    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    QueueStats s = out.stats();
    CHECK(ms < 1000, "5,000 submits at once, far past the ceiling, return without waiting for the device");
    CHECK(s.submitted_frames == 5000 && s.dropped_frames > 4000 && out.queued_samples() <= (size_t)(100 * 32728 / 1000), "the overflow was dropped and counted, and the queue stays under its ceiling");
    // The device drains what is left, then runs dry: an underrun is counted.
    bool dry = false;
    for (int i = 0; i < 300 && !dry; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
        dry = out.stats().underruns >= 1 && out.queued_samples() == 0;
    }
    s = out.stats();
    CHECK(dry && s.played_samples > 0, "the device took the queued sound and then ran dry: an underrun is counted");
    out.set_mute(true);
    out.set_volume_percent(30);
    out.close();
    CHECK(!out.is_open(), "close() closes the stream");
    out.submit_frame(f.data());
    CHECK(out.discarded_frames() == 1, "after close, frames are discarded and counted");
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"cadence_exact", test_cadence_exact},
        {"stall_owes_only_capped_steps", test_stall_owes_only_capped_steps},
        {"queue_underrun_and_priming", test_queue_underrun_and_priming},
        {"queue_overflow_drops_oldest_whole_frames", test_queue_overflow_drops_oldest_whole_frames},
        {"volume_and_mute", test_volume_and_mute},
        {"config", test_config},
        {"no_device_never_blocks_and_counts", test_no_device_never_blocks_and_counts},
        {"dummy_device_plays_and_submit_never_blocks", test_dummy_device_plays_and_submit_never_blocks},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("audio_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
