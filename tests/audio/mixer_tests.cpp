// Tests of src/platform/audio/mixer: the DSP's voices. Every expected value below was worked out by hand from the published
// rule (docs/audio.md, "The mixer"), never by running the code. No audio device is opened. Prints one line per failed check.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../../src/platform/audio/audio_output.h"
#include "../../src/platform/audio/mixer/adpcm.h"
#include "../../src/platform/audio/mixer/effects.h"
#include "../../src/platform/audio/mixer/mixer.h"
#include "../objects/game_tables_env.h"
#include "../native/quiet_faults.h"

using namespace albw_audio;
using namespace albw_audio::mixer;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

struct Ev { int voice; uint32_t id; BufferStatus st; uint64_t frame; };
struct Rig {
    Mixer m;
    std::vector<Ev> ev;
    std::vector<int> drops;
    Rig() { m.set_event_callback(&Rig::on_event, this); }
    static void on_event(void* u, int v, uint32_t id, BufferStatus s) {
        Rig* r = (Rig*)u;
        r->ev.push_back({v, id, s, r->m.frame_count()});
    }
    static void on_drop(void* u, int v) { ((Rig*)u)->drops.push_back(v); }
    // Plays n frames and returns the left channel; r gets the right.
    std::vector<int> run(int n, std::vector<int>* r = nullptr) {
        std::vector<int> l;
        for (int f = 0; f < n; f++) {
            int16_t out[kFrameSamples * 2];
            m.mix_frame(out);
            for (uint32_t i = 0; i < kFrameSamples; i++) {
                l.push_back(out[2 * i]);
                if (r) r->push_back(out[2 * i + 1]);
            }
        }
        return l;
    }
    int voice(Format f, Interp i, double step) {
        int v = m.alloc_voice(100, nullptr, nullptr);
        m.set_format(v, f);
        m.set_interpolation(v, i);
        m.set_step(v, step);
        return v;
    }
};

static WaveBuffer buf(const void* d, uint32_t n, uint32_t id, bool loop = false) {
    WaveBuffer b;
    b.data = d, b.length = n, b.id = id, b.loop = loop;
    return b;
}
static int count(const Rig& r, uint32_t id, BufferStatus s) {
    int n = 0;
    for (const Ev& e : r.ev) n += e.id == id && e.st == s;
    return n;
}
static uint64_t frame_of_event(const Rig& r, uint32_t id, BufferStatus s) {
    for (const Ev& e : r.ev)
        if (e.id == id && e.st == s) return e.frame;
    return ~0ull;
}

static const int16_t kCoefs[16] = {2048, 0, 1024, 1024};   // pair 0: y1 only; pair 1: half of each

static void test_adpcm_decode() {
    // Frame A: header 0x00 (predictor 0, scale 0), nibbles 1 2 3 F 7 8 then zeros. s = (n*2048 + 1024 + 2048*y1) >> 11:
    //   1:  3072>>11=1   2: 7168>>11=3   3: 13312>>11=6   -1: 11264>>11=5   7: 25600>>11=12   -8: 9216>>11=4   0: 9216>>11=4 (x8)
    const uint8_t a[8] = {0x00, 0x12, 0x3F, 0x78, 0, 0, 0, 0};
    // Frame B: header 0x11 (predictor 1, scale 1), nibbles 2 D(-3) then zeros; y1=y2=4 coming in.
    //   s = (n*4096 + 1024 + 1024*y1 + 1024*y2) >> 11:   2: 17408>>11=8   -3: 1024>>11=0   0: 9216>>11=4   0: 5120>>11=2
    //   0: 7168>>11=3   0: 6144>>11=3   0: 7168>>11=3 and 3 from then on
    const uint8_t b[8] = {0x11, 0x2D, 0, 0, 0, 0, 0, 0};
    uint8_t data[16];
    std::memcpy(data, a, 8);
    std::memcpy(data + 8, b, 8);
    const int want[28] = {1, 3, 6, 5, 12, 4, 4, 4, 4, 4, 4, 4, 4, 4, 8, 0, 4, 2, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3};
    Rig r;
    int v = r.voice(Format::Adpcm, Interp::None, 1.0);
    r.m.set_adpcm_coefs(v, kCoefs);
    r.m.append(v, buf(data, 28, 1));
    r.m.set_state(v, State::Play);
    std::vector<int> out = r.run(1);
    bool ok = true;
    for (int i = 0; i < 28; i++) ok = ok && out[i] == want[i];
    CHECK(ok, "two ADPCM frames decode to the hand-worked samples");
    CHECK(out[28] == 0 && out[159] == 0, "after the last sample the voice is silent");

    // Clamping at both ends, and the predictor masked to 0..7 (FIX (A)).
    CHECK(adpcm_sample(kCoefs, 0x0F, 7, 0, 0) == 32767, "7 << 26 >> 11 = 229376 clamps to 32767");
    CHECK(adpcm_sample(kCoefs, 0x0F, 8, 0, 0) == -32768, "-8 << 26 >> 11 = -262144 clamps to -32768");
    CHECK(adpcm_sample(kCoefs, 0x80, 1, 0, 0) == adpcm_sample(kCoefs, 0x00, 1, 0, 0), "a predictor of 8 uses pair 0, not memory past the table");
    CHECK(adpcm_sample(kCoefs, 0x00, 1, 0, 0) == 1, "(2048 + 1024) >> 11 = 1");
    {   // with y1 = 100 pair 0 gives (2048 + 1024 + 204800) >> 11 = 101; a read past the 16 coefficients (zeros here) would give 1
        int16_t wide[32] = {2048, 0, 1024, 1024};
        CHECK(adpcm_sample(wide, 0x80, 1, 100, 0) == 101, "a predictor of 8 does not read past the coefficients");
    }
}

static void test_adpcm_loop_context() {
    // Header 0x00, every nibble 1: with pair 0 (2048, 0) each sample is previous + 1.
    uint8_t d[8] = {0x00, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
    {
        Rig r;
        int v = r.voice(Format::Adpcm, Interp::None, 1.0);
        r.m.set_adpcm_coefs(v, kCoefs);
        WaveBuffer w = buf(d, 14, 1, true);
        w.has_context = true;
        w.context.y1 = 100, w.context.y2 = 50;
        r.m.append(v, w);
        r.m.set_state(v, State::Play);
        std::vector<int> o = r.run(1);
        CHECK(o[0] == 101 && o[13] == 114, "the buffer starts from its context: 100 + 1 ... 100 + 14");
        CHECK(o[14] == 101 && o[27] == 114, "every loop restarts from the context");
    }
    {
        Rig r;
        int v = r.voice(Format::Adpcm, Interp::None, 1.0);
        r.m.set_adpcm_coefs(v, kCoefs);
        r.m.append(v, buf(d, 14, 1, true));
        r.m.set_state(v, State::Play);
        std::vector<int> o = r.run(1);
        CHECK(o[0] == 1 && o[13] == 14 && o[14] == 15 && o[27] == 28, "with no context the history carries over the loop");
    }
}

static void test_pcm_pitch_one_bit_exact() {
    std::vector<int16_t> d(400);
    for (int k = 0; k < 400; k++) d[k] = (int16_t)(k * 37 - 2000);
    for (Interp it : {Interp::None, Interp::Linear, Interp::Polyphase}) {
        Rig r;
        int v = r.voice(Format::Pcm16, it, 1.0);
        r.m.append(v, buf(d.data(), 400, 1));
        r.m.set_state(v, State::Play);
        std::vector<int> rr, l = r.run(3, &rr);
        bool ok = true;
        for (int k = 0; k < 400; k++) ok = ok && l[k] == d[k] && rr[k] == d[k];
        CHECK(ok, "PCM16 at step 1.0 comes out bit for bit, left and right");
        CHECK(l[400] == 0 && l[479] == 0, "and then silence");
    }
    std::vector<int8_t> e(160);
    for (int k = 0; k < 160; k++) e[k] = (int8_t)(k - 100);
    Rig r;
    int v = r.voice(Format::Pcm8, Interp::Linear, 1.0);
    r.m.append(v, buf(e.data(), 160, 1));
    r.m.set_state(v, State::Play);
    std::vector<int> l = r.run(1);
    bool ok = true;
    for (int k = 0; k < 160; k++) ok = ok && l[k] == e[k] * 256;
    CHECK(ok, "PCM8 is shifted left 8 bits, exactly");
    int16_t st[8] = {1000, -200, 3, 5, -7, -9, 0, 0};
    Rig r2;
    int v2 = r2.voice(Format::Pcm16, Interp::None, 1.0);
    r2.m.set_channels(v2, 2);
    r2.m.append(v2, buf(st, 4, 1));
    r2.m.set_state(v2, State::Play);
    std::vector<int> s = r2.run(1);
    {
        int8_t e8[2] = {10, 20};
        Rig r8;
        int v8 = r8.voice(Format::Pcm8, Interp::None, 1.0);
        r8.m.set_channels(v8, 2);
        r8.m.append(v8, buf(e8, 1, 1));
        r8.m.set_state(v8, State::Play);
        CHECK(r8.run(1)[0] == 3840, "stereo PCM8: the average (15) shifted left 8 bits is 3840");
    }
    CHECK(s[0] == 400 && s[1] == 4 && s[2] == -8 && s[3] == 0, "stereo PCM16 folds to the average of the pair: 400, 4, -8, 0");
}

static void test_pitch_two_and_half_each_mode() {
    const int16_t d[5] = {1024, 2048, 4096, 8192, 16384};
    struct Case { Interp it; double step; int want[6]; };
    const Case cases[] = {
        // step 2: positions 0, 2, 4, then past the data. All modes land on whole samples.
        {Interp::None, 2.0, {1024, 4096, 16384, 0, 0, 0}},
        {Interp::Linear, 2.0, {1024, 4096, 16384, 0, 0, 0}},
        {Interp::Polyphase, 2.0, {1024, 4096, 16384, 0, 0, 0}},
        // step 0.5: positions 0, .5, 1, 1.5, 2, 2.5
        {Interp::None, 0.5, {1024, 1024, 2048, 2048, 4096, 4096}},
        {Interp::Linear, 0.5, {1024, 1536, 2048, 3072, 4096, 6144}},
        // Catmull-Rom (-a + 9b + 9c - d) / 16 at .5; the history before the first sample is silent:
        //   (0 + 9216 + 18432 - 4096) / 16 = 1472, (-1024 + 18432 + 36864 - 8192) / 16 = 2880, (-2048 + 36864 + 73728 - 16384) / 16 = 5760
        {Interp::Polyphase, 0.5, {1024, 1472, 2048, 2880, 4096, 5760}},
    };
    for (const Case& c : cases) {
        Rig r;
        int v = r.voice(Format::Pcm16, c.it, c.step);
        r.m.append(v, buf(d, 5, 1));
        r.m.set_state(v, State::Play);
        std::vector<int> o = r.run(1);
        bool ok = true;
        for (int i = 0; i < 6; i++) ok = ok && o[i] == c.want[i];
        CHECK(ok, "pitch 2.0 or 0.5 gives the hand-worked samples in this mode");
    }
    {   // the output is rounded to the nearest sample, not cut: 0.75 -> 1
        const int16_t two[2] = {0, 1};
        Rig q;
        int w = q.voice(Format::Pcm16, Interp::Linear, 0.75);
        q.m.append(w, buf(two, 2, 1));
        q.m.set_state(w, State::Play);
        std::vector<int> o = q.run(1);
        CHECK(o[0] == 0 && o[1] == 1, "0.75 of the way from 0 to 1 is output as 1");
    }
    Rig r;
    int v = r.m.alloc_voice(1, nullptr, nullptr);
    r.m.set_step(v, 1000.0);
    CHECK(r.m.step(v) == 64.0, "set_step caps at 64");
    r.m.set_rate(v, 32728);
    double want = 32728.0 / (268111856.0 / 8192.0);
    CHECK(std::fabs(r.m.step(v) - want) < 1e-12, "step = rate / 32,728.498046875 at pitch 1");
    r.m.set_pitch(v, 2.0f);
    CHECK(std::fabs(r.m.step(v) - 2 * want) < 1e-12, "pitch scales the step");
    r.m.set_pitch(v, -1.0f);
    CHECK(r.m.step(v) == 0.0, "a negative pitch is clamped to 0, as 003DE4E4 does");
    r.m.set_pitch(v, NAN);
    CHECK(r.m.step(v) == 0.0, "a NaN pitch counts as 0");
    r.m.set_pitch(v, 1e9f);
    CHECK(r.m.step(v) == 64.0, "the step is capped at 64");
    r.m.set_rate(v, -5);
    CHECK(r.m.step(v) == 0.0, "a negative rate is clamped to 0");
}

static void test_queue_handoff_and_done_flags() {
    std::vector<int16_t> a(100, 1000), b(100, 2000);
    {
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(v, buf(a.data(), 100, 11));
        r.m.append(v, buf(b.data(), 100, 12));
        CHECK(count(r, 11, BufferStatus::Wait) == 1 && count(r, 12, BufferStatus::Wait) == 1, "appended buffers report Wait");
        r.m.set_state(v, State::Play);
        std::vector<int> o = r.run(2);
        CHECK(o[99] == 1000 && o[100] == 2000 && o[199] == 2000 && o[200] == 0, "buffers play back to back with no gap");
        CHECK(frame_of_event(r, 11, BufferStatus::Play) == 0 && frame_of_event(r, 12, BufferStatus::Play) == 0, "Play arrives in the frame the first sample is reached");
        CHECK(frame_of_event(r, 11, BufferStatus::Done) == 0, "the first buffer is Done in frame 0 (its last sample is output 99)");
        CHECK(frame_of_event(r, 12, BufferStatus::Done) == 1, "the second is Done in frame 1 (its last sample is output 199)");
        size_t i11d = 0, i12p = 0;
        for (size_t i = 0; i < r.ev.size(); i++) {
            if (r.ev[i].id == 11 && r.ev[i].st == BufferStatus::Done) i11d = i;
            if (r.ev[i].id == 12 && r.ev[i].st == BufferStatus::Play) i12p = i;
        }
        CHECK(i11d < i12p, "Done of one buffer comes before Play of the next");
        CHECK(!r.m.busy(v), "nothing left queued or in flight");
    }
    {   // exactly one frame long: done in frame 0; one sample longer: frame 1
        std::vector<int16_t> c(161, 500);
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0), v2 = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(v, buf(c.data(), 160, 21));
        r.m.append(v2, buf(c.data(), 161, 22));
        r.m.set_state(v, State::Play);
        r.m.set_state(v2, State::Play);
        r.run(2);
        CHECK(frame_of_event(r, 21, BufferStatus::Done) == 0, "160 samples are Done in frame 0");
        CHECK(frame_of_event(r, 22, BufferStatus::Done) == 1, "161 samples are Done in frame 1");
    }
    {   // loops never finish; Stop finishes everything; Pause keeps the place
        int16_t l[10];
        for (int k = 0; k < 10; k++) l[k] = (int16_t)(k + 1);
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(v, buf(l, 10, 31, true));
        r.m.append(v, buf(a.data(), 100, 32));
        r.m.set_state(v, State::Play);
        std::vector<int> o = r.run(3);
        bool ok = true;
        for (int i = 0; i < 480; i++) ok = ok && o[i] == (i % 10) + 1;
        CHECK(ok, "a looping buffer repeats 1..10 for ever");
        CHECK(count(r, 31, BufferStatus::Done) == 0 && count(r, 32, BufferStatus::Play) == 0, "a loop is never Done, and the buffer behind it never starts");
        CHECK(count(r, 31, BufferStatus::Play) == 1, "a loop reports Play once, not at every restart");
        r.m.set_state(v, State::Pause);
        uint32_t p = r.m.play_position(v);
        std::vector<int> quiet = r.run(1);
        CHECK(quiet[0] == 0 && quiet[159] == 0, "a paused voice is silent");
        CHECK(r.m.play_position(v) == p, "and keeps its position");
        r.m.set_state(v, State::Play);
        std::vector<int> back = r.run(1);
        CHECK(back[0] == (int)(p % 10) + 1, "playing again resumes at the same sample");
        r.m.set_state(v, State::Stop);
        CHECK(count(r, 31, BufferStatus::Done) == 1 && count(r, 32, BufferStatus::Done) == 1, "Stop makes every queued buffer Done, once");
        CHECK(!r.m.busy(v) && r.m.play_position(v) == 0, "and resets the position");
    }
    {   // a buffer fully decoded ahead of the playhead is still Done, once, when the voice is stopped
        int16_t t[3] = {1, 2, 3};
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 0.0);
        r.m.append(v, buf(t, 3, 51));
        r.m.set_state(v, State::Play);
        r.run(1);
        CHECK(count(r, 51, BufferStatus::Done) == 0, "a held playhead has not finished the buffer");
        r.m.set_state(v, State::Stop);
        CHECK(count(r, 51, BufferStatus::Done) == 1, "Stop finishes a buffer that was decoded ahead");
    }
    {   // zero length and a full queue
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(v, buf(a.data(), 0, 41));
        CHECK(count(r, 41, BufferStatus::Done) == 1 && count(r, 41, BufferStatus::Wait) == 0, "a zero-length buffer is Done at once");
        bool all = true;
        for (int i = 0; i < kQueueMax; i++) all = all && r.m.append(v, buf(a.data(), 100, 100 + i));
        CHECK(all, "64 buffers fit");
        CHECK(!r.m.append(v, buf(a.data(), 100, 999)) && count(r, 999, BufferStatus::Done) == 1, "the 65th is refused and reported Done");
    }
}

static void test_volume_mix_and_clipping() {
    std::vector<int16_t> c(200, 1000);
    {
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(v, buf(c.data(), 200, 1));
        r.m.set_state(v, State::Play);
        r.m.set_volume(v, 0.5f);
        float g[kMixGains] = {1.0f, 0.25f, 0.5f, 0.0f, 1, 1, 1, 1, 1, 1, 1, 1};
        r.m.set_mix(v, g);
        r.m.set_master_volume(0.4f);
        std::vector<int> rr, l = r.run(1, &rr);
        // left 1000 * 0.5 * (1 + 0.5) = 750, right 1000 * 0.5 * 0.25 = 125; master 0.4 -> 300 and 50. The aux gains change nothing.
        CHECK(l[0] == 300 && rr[0] == 50, "volume, front and rear levels and the master volume: 300 and 50");
        r.m.set_master_volume(NAN);
        CHECK(r.m.master_volume() == 0.0f, "a NaN master volume is 0");
    }
    {
        std::vector<int16_t> hi(160, 30000), lo(160, -30000);
        Rig r;
        int a = r.voice(Format::Pcm16, Interp::None, 1.0), b = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(a, buf(hi.data(), 160, 1));
        r.m.append(b, buf(hi.data(), 160, 2));
        r.m.set_state(a, State::Play);
        r.m.set_state(b, State::Play);
        std::vector<int> l = r.run(1);
        CHECK(l[0] == 32767 && l[159] == 32767, "60000 clips to 32767");
        Rig q;
        int c1 = q.voice(Format::Pcm16, Interp::None, 1.0), c2 = q.voice(Format::Pcm16, Interp::None, 1.0);
        q.m.append(c1, buf(lo.data(), 160, 1));
        q.m.append(c2, buf(lo.data(), 160, 2));
        q.m.set_state(c1, State::Play);
        q.m.set_state(c2, State::Play);
        CHECK(q.run(1)[0] == -32768, "-60000 clips to -32768");
        Rig p;
        int d1 = p.voice(Format::Pcm16, Interp::None, 1.0), d2 = p.voice(Format::Pcm16, Interp::None, 1.0);
        p.m.append(d1, buf(hi.data(), 160, 1));
        p.m.append(d2, buf(lo.data(), 160, 2));
        p.m.set_state(d1, State::Play);
        p.m.set_state(d2, State::Play);
        CHECK(p.run(1)[0] == 0, "opposite voices cancel before the clip, not after");
    }
    {
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.append(v, buf(c.data(), 200, 1));
        r.m.set_state(v, State::Play);
        r.m.set_volume(v, NAN);
        CHECK(r.run(1)[0] == 0, "a NaN voice volume is silence, not a poisoned mix");
        r.m.set_volume(v, 1.0f);
        float g[kMixGains] = {INFINITY, INFINITY, 0, 0};
        r.m.set_mix(v, g);
        std::vector<int> rr, l = r.run(1, &rr);
        CHECK(l[0] == 0 && rr[0] == 0, "an infinite mix level counts as 0, on both sides");
    }
}

static void test_voice_limit() {
    Rig r;
    int ids[kVoices];
    for (int i = 0; i < kVoices; i++) ids[i] = r.m.alloc_voice(10, &Rig::on_drop, &r);
    bool seq = true;
    for (int i = 0; i < kVoices; i++) seq = seq && ids[i] == i;
    CHECK(kVoices == 24 && seq, "24 voices, handed out in order");
    CHECK(r.m.alloc_voice(-1, nullptr, nullptr) == -1 && r.m.alloc_voice(0x8000, nullptr, nullptr) == -1, "a priority outside 0..0x7FFF is refused");
    CHECK(r.m.alloc_voice(5, nullptr, nullptr) == -1 && r.drops.empty(), "a lower priority than every voice gets nothing and drops nothing");
    int n = r.m.alloc_voice(10, nullptr, nullptr);
    CHECK(n == 0 && r.drops.size() == 1 && r.drops[0] == 0, "an equal priority drops the oldest voice, with its callback");
    int m = r.m.alloc_voice(20, nullptr, nullptr);
    CHECK(m == 1 && r.drops.size() == 2 && r.drops[1] == 1, "the next victim is the oldest of the lowest: voice 1, not the re-made voice 0");
    std::vector<int16_t> a(100, 1000);
    r.m.append(5, buf(a.data(), 100, 77));
    r.m.free_voice(5);
    CHECK(count(r, 77, BufferStatus::Done) == 1 && !r.m.allocated(5), "freeing a voice finishes its buffers");
    CHECK(r.m.alloc_voice(1, nullptr, nullptr) == 5, "a free voice is used before any is dropped");
    Rig p;
    for (int i = 0; i < kVoices; i++) p.m.alloc_voice(kPriorityMax, nullptr, nullptr);
    CHECK(p.m.alloc_voice(kPriorityMax, nullptr, nullptr) == -1, "voices at the top priority are never dropped");
}

static void test_filters() {
    std::vector<int16_t> d(200);
    for (int k = 0; k < 200; k++) d[k] = (int16_t)(k * 11 - 700);
    Rig r;
    int v = r.voice(Format::Pcm16, Interp::None, 1.0);
    const int16_t pass[5] = {16384, 0, 0, 0, 0};
    r.m.set_biquad(v, true, pass);
    r.m.append(v, buf(d.data(), 200, 1));
    r.m.set_state(v, State::Play);
    std::vector<int> l = r.run(1);
    bool ok = true;
    for (int k = 0; k < 160; k++) ok = ok && l[k] == d[k];
    CHECK(ok, "a biquad with b0 = 1.0 (Q14) passes the signal exactly");
    std::vector<int16_t> c(160, 1000);
    Rig q;
    int w = q.voice(Format::Pcm16, Interp::None, 1.0);
    q.m.set_mono_filter(w, true, 16384, 16384);   // y = 0.5 x + 0.5 y1 (Q15)
    q.m.append(w, buf(c.data(), 160, 1));
    q.m.set_state(w, State::Play);
    std::vector<int> o = q.run(1);
    CHECK(o[0] == 500 && o[1] == 750 && o[2] == 875, "the one-pole filter steps 500, 750, 875 toward 1000");
    {   // a1 = +0.5 (Q14 8192) is added: 1000, then 1000 + 500, then 1000 + 750
        Rig f;
        int fv = f.voice(Format::Pcm16, Interp::None, 1.0);
        const int16_t fb[5] = {16384, 0, 0, 8192, 0};
        f.m.set_biquad(fv, true, fb);
        f.m.append(fv, buf(c.data(), 160, 1));
        f.m.set_state(fv, State::Play);
        std::vector<int> g = f.run(1);
        CHECK(g[0] == 1000 && g[1] == 1500 && g[2] == 1750, "the biquad's feedback term is added: 1000, 1500, 1750");
    }
    int32_t b0, a1, b1, a2;
    Mixer::mono_filter_for_cutoff(0, &b0, &a1);
    CHECK(b0 == 32768 && a1 == 0, "a cut-off of 0 passes the signal");
    Mixer::mono_filter_for_cutoff(1000, &b0, &a1);
    Mixer::mono_filter_for_cutoff(8000, &b1, &a2);
    CHECK(b0 + a1 == 32768 && b1 + a2 == 32768 && a1 > a2 && a2 > 0, "a lower cut-off puts the pole nearer 1, and the gain at DC stays 1");
}

static void test_mixer_feeds_the_output() {
    std::vector<int16_t> c(160, 123);
    Rig r;
    int v = r.voice(Format::Pcm16, Interp::None, 1.0);
    r.m.append(v, buf(c.data(), 160, 1));
    r.m.set_state(v, State::Play);
    int16_t out[kFrameSamples * 2];
    r.m.mix_frame(out);
    AudioOutput ao;
    ao.submit_frame(out);
    CHECK(out[0] == 123 && out[1] == 123 && out[318] == 123, "mix_frame fills 160 interleaved stereo pairs");
    CHECK(ao.discarded_frames() == 1, "the frame goes to AudioOutput::submit_frame (counted as discarded with no device)");
    CHECK(r.m.frame_count() == 1, "one call, one frame");
}


// ---- effects and aux buses. Expected values by hand from the DSP's integer rules (docs/audio.md, "Effects").

static std::vector<int> impulse(Effect* e, int ch, int value, int n) {
    std::vector<int32_t> b[4];
    int32_t* p[4];
    for (int c = 0; c < 4; c++) { b[c].assign(n, 0); p[c] = b[c].data(); }
    b[ch][0] = value;
    std::vector<int> out;
    for (int off = 0; off < n; off += 160) {
        int32_t* q[4] = {p[0] + off, p[1] + off, p[2] + off, p[3] + off};
        e->process(q, 160);
    }
    for (int i = 0; i < n; i++) out.push_back(b[ch][i]);
    return out;
}

static void test_effect_parameters() {
    // ((ms * 1000) * 0xD6853CC1 >> 32) >> 12, at least 1: 1000 * 0.83865 / 4096 and so on, floored
    CHECK(delay_frames(5) == 1 && delay_frames(15) == 3 && delay_frames(160) == 32 && delay_frames(260) == 53 &&
              delay_frames(1200) == 245, "milliseconds to DSP frames: 5 -> 1, 15 -> 3, 160 -> 32, 260 -> 53, 1200 -> 245");
    CHECK(delay_frames(0) == 1, "never fewer than one frame");
    // 5,000,000 ms * 1000 wraps in 32 bits to 705,032,704, which gives 144,237 frames (the unwrapped product would give 1,023,8xx)
    CHECK(delay_frames(5000000) == 144237, "the product ms * 1000 wraps in 32 bits, as the original's mul does");
    // 10^(-3 * 3040 / 39273.6) * 128 = 74.99, 10^(-3 * 3680 / 39273.6) * 128 = 67.005, truncated
    CHECK(comb_coefficient(1200, 19) == 74 && comb_coefficient(1200, 23) == 67, "the comb feedback for 1200 ms: 74 and 67");
    DelayParams d;
    d.feedback = 1.5f;
    CHECK(!valid(d) && !make_delay(d), "a feedback above 1 is refused");
    d.feedback = NAN;
    CHECK(!valid(d), "a NaN feedback is refused");
    ReverbParams r;
    r.early_gain = -0.1f;
    CHECK(!valid(r) && !make_reverb(r), "a negative gain is refused");
    Rig rig;
    CHECK(!rig.m.set_aux_delay(0, d) && !rig.m.aux_active(0), "a refused effect leaves the bus off");
    CHECK(!rig.m.set_aux_delay(2, DelayParams()) && !rig.m.set_aux_reverb(-1, ReverbParams()), "a bus other than 0 and 1 is refused");
}

static void test_delay_impulse() {
    {   // 5 ms = 1 frame; feedback 0.5 -> g 64, damping 0 -> a 128, b 0. x = 1000.
        // w = round7(v*128): 1000; d comes back at 160: v = 0 - round7(1000*64) = -500, w = -500; then v = 250, w = 250.
        DelayParams p;
        p.delay_ms = 5, p.feedback = 0.5f, p.damping = 0.0f;
        std::unique_ptr<Effect> e = make_delay(p);
        std::vector<int> o = impulse(e.get(), 0, 1000, 640);
        CHECK(o[0] == 0 && o[159] == 0, "the delay's output is the wet signal only: nothing before the delay");
        CHECK(o[160] == 1000 && o[320] == -500 && o[480] == 250, "echoes 1000, -500, 250: the feedback is subtracted");
        CHECK(o[161] == 0 && o[321] == 0, "and nothing between");
    }
    {   // damping 0.5: a = 64, b = 64, g = 0: w = 500, 250, 125, 63, 32 for an impulse of 1000
        DelayParams p;
        p.delay_ms = 5, p.feedback = 0.0f, p.damping = 0.5f;
        std::unique_ptr<Effect> e = make_delay(p);
        std::vector<int> o = impulse(e.get(), 0, 1000, 320);
        CHECK(o[160] == 500 && o[161] == 250 && o[162] == 125 && o[163] == 63 && o[164] == 32, "damping smooths the echo: 500, 250, 125, 63, 32");
    }
    {   // damping 1.0 is capped at 0.95: a = trunc(0.05 * 128) = 6, b = trunc(0.95 * 128) = 121; w = (6000 + 64) >> 7 = 47,
        // then (47 * 121 + 64) >> 7 = (5687 + 64) >> 7 = 44, then (44 * 121 + 64) >> 7 = (5324 + 64) >> 7 = 42
        DelayParams p;
        p.delay_ms = 5, p.feedback = 0.0f, p.damping = 1.0f;
        std::unique_ptr<Effect> e = make_delay(p);
        std::vector<int> o = impulse(e.get(), 0, 1000, 320);
        CHECK(o[160] == 47 && o[161] == 44 && o[162] == 42, "damping is capped at 0.95: 47, 44, 42");
    }
    {   // two channels unless surround; the rear is silent
        DelayParams p;
        p.delay_ms = 5;
        std::unique_ptr<Effect> e = make_delay(p);
        std::vector<int> o = impulse(e.get(), 2, 1000, 320);
        CHECK(o[160] == 0, "without surround the rear channels are not delayed");
        p.surround = true;
        e = make_delay(p);
        o = impulse(e.get(), 2, 1000, 320);
        CHECK(o[160] != 0, "with surround they are");
    }
}

static void test_reverb_impulse() {
    // The game's reverb (USA 0025B1B4): early 5 ms, fused 1200 ms, pre-delay 15 ms, coloration 0.5, damping 0.75, default
    // filter sizes, early gain 0.8, fused gain 0.9. In DSP integers: early 1 frame, pre-delay 3 frames, combs 19 and 23 frames,
    // all-pass 13 frames, k = 64, a = 32, b = 96, early_g = 102, fused_g = 115. x = 12800.
    ReverbParams p;
    p.early_ms = 5, p.fused_ms = 1200, p.predelay_ms = 15;
    p.coloration = 0.5f, p.damping = 0.75f, p.early_gain = 0.8f, p.fused_gain = 0.9f;
    {
        std::unique_ptr<Effect> e = make_reverb(p);
        std::vector<int> o = impulse(e.get(), 0, 12800, 6400);
        CHECK(o[0] == 0 && o[159] == 0, "nothing before the early reflection");
        // out = round7(0 * 115 + 12800 * 102) = (1305600 + 64) >> 7 = 10200
        CHECK(o[160] == 10200, "the early reflection after one frame: 12800 * 102 / 128 = 10200");
        bool quiet = true;
        for (int i = 161; i < 3520; i++) quiet = quiet && o[i] == 0;
        CHECK(quiet, "silence until the first comb returns");
        // comb 0 returns 12800 after 3040 + 480 samples: v = 12800, q = -round7(12800 * 64) = -6400, L = (-6400 * 32 + 64) >> 7 =
        // -1600, out = round7(-1600 * 115) = -1437; next sample: L = (-1600 * 96 + 64) >> 7 = -1200, out = round7(-1200 * 115) = -1078
        CHECK(o[3520] == -1437, "the first late echo: -1437");
        CHECK(o[3521] == -1078, "and its low-pass tail: -1078");
        // comb 1 returns at 480 + 3680 = 4160: v = 0 - 12800, q = +6400; the low-pass has settled at f = -96 (floor of
        // (f + 64) >> 7 stays -1): L = (6400 * 32 - 96 + 64) >> 7 = 1599, out = round7(1599 * 115) = (183885 + 64) >> 7 = 1437
        CHECK(o[4160] == 1437, "the second comb returns with the opposite sign: 1437");
        // the all-pass hands back the first echo after 13 frames, at 3520 + 2080 = 5600: p = 12800, v = round7(12800 * 64) =
        // 6400, q = 12800 - round7(6400 * 64) = 12800 - 3200 = 9600; the low-pass has settled from the positive echo at
        // lp = 2, f = 192 ((192 + 64) >> 7 = 2, 2 * 96 = 192): L = (9600 * 32 + 192 + 64) >> 7 = 2402, out = round7(2402 * 115) = 2158
        CHECK(o[5600] == 2158, "the all-pass echo: 2158");
    }
    {   // a high-pass reverb sends a = -32, b = -96: L = (-6400 * -32 + 64) >> 7 = 1600, out = round7(1600 * 115) = (184000 + 64) >> 7 = 1438
        p.high_pass = true;
        std::unique_ptr<Effect> e = make_reverb(p);
        std::vector<int> o = impulse(e.get(), 0, 12800, 3840);
        CHECK(o[3520] == 1438, "with the high-pass flag the sign flips: 1438");
    }
    {   // the rear channels are not used
        std::unique_ptr<Effect> e = make_reverb(ReverbParams());
        std::vector<int> o = impulse(e.get(), 2, 12800, 640);
        bool zero = true;
        for (int v : o) zero = zero && v == 0;
        CHECK(zero, "the reverb leaves the rear channels silent");
    }
}

struct CbLog { int calls = 0, bus = -1, n = 0; };
static void cb_add7(void* u, int bus, int32_t* ch[4], int n) {
    CbLog* l = (CbLog*)u;
    l->calls++, l->bus = bus, l->n = n;
    for (int i = 0; i < n; i++) ch[0][i] += 7;
}
static void cb_double(void* u, int bus, int32_t* ch[4], int n) {
    (void)u, (void)bus;
    for (int i = 0; i < n; i++) ch[0][i] *= 2;
}

static void test_aux_bus_delivery() {
    std::vector<int16_t> c(160, 1000);
    const float aux_a[kMixGains] = {0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};   // main off, aux A front left
    {   // an effect on bus 0: the wet signal comes back one frame later, times the return volume
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.set_mix(v, aux_a);
        r.m.set_volume(v, 0.5f);
        r.m.append(v, buf(c.data(), 160, 1));
        r.m.set_state(v, State::Play);
        DelayParams d;
        d.delay_ms = 5, d.feedback = 0.0f, d.damping = 0.0f;
        CHECK(r.m.set_aux_delay(0, d) && r.m.aux_active(0) && !r.m.aux_active(1), "a delay makes bus 0 active");
        r.m.set_aux_return(0, 0.5f);
        std::vector<int> o = r.run(3);
        CHECK(o[0] == 0 && o[159] == 0, "frame 0: nothing yet (the main level is 0)");
        CHECK(o[160] == 250 && o[319] == 250, "frame 1: the delayed signal at voice volume 0.5 and return volume 0.5");
        CHECK(o[320] == 0, "frame 2: the echo is over");
        r.m.clear_aux_effect(0);
        CHECK(!r.m.aux_active(0), "clearing the effect turns the bus off");
    }
    {   // without a bus the aux levels reach nothing
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.set_mix(v, aux_a);
        r.m.append(v, buf(c.data(), 160, 1));
        r.m.set_state(v, State::Play);
        CHECK(r.run(1)[0] == 0, "an aux level with no bus on is silent");
    }
    {   // a callback on bus 1 (game code): it sees four channels of 160, after the effect; rear left joins the left output
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        const float g[kMixGains] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0.5f, 0};   // aux B: front left 1, rear left 0.5
        r.m.set_mix(v, g);
        r.m.append(v, buf(c.data(), 160, 1));
        r.m.set_state(v, State::Play);
        CbLog log;
        r.m.set_aux_callback(1, &cb_add7, &log);
        std::vector<int> rr, l = r.run(1, &rr);
        CHECK(log.calls == 1 && log.bus == 1 && log.n == 160, "the callback runs once a frame with 160 samples, for bus 1");
        CHECK(l[0] == 1000 + 7 + 500 && rr[0] == 0, "left = (front 1000 + 7 from the callback) + rear 500; right 0");
    }
    {   // effect first, then the callback
        Rig r;
        int v = r.voice(Format::Pcm16, Interp::None, 1.0);
        r.m.set_mix(v, aux_a);
        r.m.append(v, buf(c.data(), 160, 1));
        r.m.set_state(v, State::Play);
        DelayParams d;
        d.delay_ms = 5, d.feedback = 0.0f;
        r.m.set_aux_delay(0, d);
        CbLog log;
        r.m.set_aux_callback(0, &cb_add7, &log);
        std::vector<int> o = r.run(2);
        CHECK(o[0] == 7 && o[160] == 1007, "the callback sees the effect's output: 0 + 7, then 1000 + 7");
        r.m.set_aux_callback(0, &cb_double, nullptr);
        r.m.set_state(v, State::Stop);
        r.m.append(v, buf(c.data(), 160, 2));
        r.m.set_state(v, State::Play);
        r.m.set_aux_return(0, NAN);
        CHECK(r.m.aux_return(0) == 0.0f, "a NaN return volume is 0");
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    albw_test::loadGameTablesFromEnv();   // the game's tables the sound's effects read
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"adpcm_decode", test_adpcm_decode},
        {"adpcm_loop_context", test_adpcm_loop_context},
        {"pcm_pitch_one_bit_exact", test_pcm_pitch_one_bit_exact},
        {"pitch_two_and_half_each_mode", test_pitch_two_and_half_each_mode},
        {"queue_handoff_and_done_flags", test_queue_handoff_and_done_flags},
        {"volume_mix_and_clipping", test_volume_mix_and_clipping},
        {"voice_limit", test_voice_limit},
        {"filters", test_filters},
        {"mixer_feeds_the_output", test_mixer_feeds_the_output},
        {"effect_parameters", test_effect_parameters},
        {"delay_impulse", test_delay_impulse},
        {"reverb_impulse", test_reverb_impulse},
        {"aux_bus_delivery", test_aux_bus_delivery},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("mixer_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
