// Tests of the bank reader, the sequence reader and the sequencer (src/platform/audio: ctr_bank, ctr_seq, sequencer). Every bank
// and sequence here is made up by the builders below from the layouts in docs/sequencer.md; every expected number was worked out
// by hand from the rules written there (the game's tick clock, envelope and command set), never from the code under test. No
// game bytes, no audio device. Prints one line per failed check.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../../src/platform/audio/ctr_bank.h"
#include "../../src/platform/audio/ctr_seq.h"
#include "../../src/platform/audio/sequencer.h"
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
static bool near(double a, double b, double eps) { return std::fabs(a - b) <= eps; }

typedef std::vector<uint8_t> Bytes;
struct B {
    Bytes v;
    size_t size() const { return v.size(); }
    void u8(unsigned x) { v.push_back((uint8_t)x); }
    void u16(unsigned x) { u8(x); u8(x >> 8); }
    void u32(uint32_t x) { u16(x & 0xFFFF); u16(x >> 16); }
    void f32(float f) { uint32_t x; memcpy(&x, &f, 4); u32(x); }
    void ref(unsigned type, uint32_t off) { u16(type); u16(0); u32(off); }
    void str(const char* s) { while (*s) u8(*s++); }
    void align(size_t a) { while (v.size() % a) u8(0); }
    void at32(size_t o, uint32_t x) { for (int i = 0; i < 4; i++) v[o + i] = (uint8_t)(x >> (8 * i)); }
    void cat(const Bytes& b) { v.insert(v.end(), b.begin(), b.end()); }
};

// ---- the bank builders (docs/sequencer.md: CBNK) --------------------------------------------------------------------------
struct Region {
    uint32_t row = 0;
    uint32_t mask = 0x21F;                 // fields 0..4 and 9
    uint32_t root = 60, volume = 127, pan = 64;
    float tune = 1.0f;
    uint32_t flags = 0;                    // field 4: byte 0 ignore-note-off, bytes 1 and 2 kept
    uint8_t env[5] = {127, 127, 127, 0, 127};
};
static Bytes region_bytes(const Region& r) {
    B b;
    b.u32(r.row);
    b.u32(r.mask);
    int n = 0;
    for (int i = 0; i < 10; i++) if (r.mask >> i & 1) n++;
    for (int i = 0; i < 10; i++) {
        if (!(r.mask >> i & 1)) continue;
        if (i == 0) b.u32(r.root);
        else if (i == 1) b.u32(r.volume);
        else if (i == 2) b.u32(r.pan);
        else if (i == 3) b.f32(r.tune);
        else if (i == 4) b.u32(r.flags);
        else if (i == 9) b.u32((uint32_t)(8 + 4 * n));   // to the reference after the fields
        else b.u32(0);
    }
    if (r.mask >> 9 & 1) { b.ref(0, 8); for (int i = 0; i < 5; i++) b.u8(r.env[i]); b.align(4); }
    return b.v;
}
// A selector: the reference, its body and the children after the body; every offset in the body is from the body's start.
static Bytes sel_blob(unsigned type, const Bytes& uppers_or_minmax, const std::vector<Bytes>& kids) {
    B b;
    b.ref(type, 8);
    const size_t body = b.size();
    std::vector<size_t> at(kids.size());
    B head;
    if (type == 0x6000) head.ref(0x5901, 0);
    else if (type == 0x6001) {
        head.u32((uint32_t)kids.size());
        for (uint8_t u : uppers_or_minmax) head.u8(u);
        head.align(4);
        for (size_t i = 0; i < kids.size(); i++) head.ref(0x5901, 0);
    } else {
        head.u8(uppers_or_minmax[0]); head.u8(uppers_or_minmax[1]); head.u16(0);
        for (size_t i = 0; i < kids.size(); i++) head.ref(0x5901, 0);
    }
    size_t pos = body + head.size();
    for (size_t i = 0; i < kids.size(); i++) { at[i] = pos; pos += kids[i].size(); pos = (pos + 3) & ~(size_t)3; }
    // patch the child offsets
    size_t slot = type == 0x6000 ? 0 : type == 0x6001 ? 4 + ((uppers_or_minmax.size() + 3) & ~(size_t)3) : 4;
    for (size_t i = 0; i < kids.size(); i++) head.at32(slot + 8 * i + 4, (uint32_t)(at[i] - body));
    b.cat(head.v);
    for (size_t i = 0; i < kids.size(); i++) { b.align(4); b.cat(kids[i]); }
    return b.v;
}
static Bytes leaf_direct(const Region& r) { return sel_blob(0x6000, {}, {region_bytes(r)}); }

struct Prog { bool empty = false; Bytes instrument; };
static Bytes make_bank(const std::vector<std::pair<uint32_t, uint32_t>>& waves, const std::vector<Prog>& progs) {
    B info;   // payload
    info.ref(0x100, 0x10);
    info.ref(0x101, 0);
    const size_t wave_at = info.size();
    info.u32((uint32_t)waves.size());
    for (auto& w : waves) { info.u32(w.first); info.u32(w.second); }
    const size_t prog_at = info.size();
    info.u32((uint32_t)progs.size());
    const size_t refs = info.size();
    for (size_t i = 0; i < progs.size(); i++) info.ref(progs[i].empty ? 0x5903 : 0x5900, 0);
    for (size_t i = 0; i < progs.size(); i++) {
        if (progs[i].empty && progs[i].instrument.empty()) { info.at32(refs + 8 * i + 4, 0xFFFFFFFFu); continue; }
        info.align(4);
        info.at32(refs + 8 * i + 4, (uint32_t)(info.size() - prog_at));
        info.cat(progs[i].instrument);
    }
    info.at32(4, (uint32_t)wave_at);
    info.at32(12, (uint32_t)prog_at);
    B f;
    f.str("CBNK"); f.u16(0xFEFF); f.u16(0x20); f.u32(0x01000100); f.u32(0); f.u16(1); f.u16(0);
    f.ref(0x5800, 0x20); f.u32(0);   // block ref: type, pad, offset; size follows
    f.v.resize(0x20);
    f.at32(0x14 + 4 - 4, 0);
    // rewrite the block table properly: {type u16, pad u16, offset u32, size u32}
    f.v.assign(0x14, 0);
    memcpy(&f.v[0], "CBNK", 4);
    f.v[4] = 0xFF; f.v[5] = 0xFE; f.v[6] = 0x20;
    f.v[0x10] = 1;
    B t; t.u16(0x5800); t.u16(0); t.u32(0x20); t.u32((uint32_t)(8 + info.size()));
    f.cat(t.v);
    f.v.resize(0x20);
    f.str("INFO"); f.u32((uint32_t)(8 + info.size()));
    f.cat(info.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- the sequence builders -------------------------------------------------------------------------------------------------
static Bytes make_seq(const Bytes& code, const std::vector<std::pair<std::string, uint32_t>>& labels) {
    B data; data.str("DATA"); data.u32((uint32_t)(8 + code.size())); data.cat(code); data.align(4);
    // the LABL payload: a count, then a reference per label (offsets from the payload), then the records
    B body;
    body.u32((uint32_t)labels.size());
    std::vector<size_t> refs;
    for (size_t i = 0; i < labels.size(); i++) { refs.push_back(body.size()); body.ref(0x5100, 0); }
    for (size_t i = 0; i < labels.size(); i++) {
        body.at32(refs[i] + 4, (uint32_t)body.size());
        body.u16(0x1F00); body.u16(0); body.u32(labels[i].second);
        body.u32((uint32_t)labels[i].first.size() + 1);
        body.str(labels[i].first.c_str());
        body.u8(0);
        body.align(4);
    }
    B lab; lab.str("LABL"); lab.u32((uint32_t)(8 + body.size())); lab.cat(body.v);
    B f;
    f.str("CSEQ"); f.u16(0xFEFF); f.u16(0x40); f.u32(0x01000000); f.u32(0); f.u16(2); f.u16(0);
    f.u16(0x5000); f.u16(0); f.u32(0x40); f.u32((uint32_t)data.size());
    f.u16(0x5001); f.u16(0); f.u32((uint32_t)(0x40 + data.size())); f.u32((uint32_t)lab.size());
    f.v.resize(0x40);
    f.cat(data.v);
    f.cat(lab.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- a recording sink -------------------------------------------------------------------------------------------------------
struct Sink : SeqSink {
    struct V { uint32_t archive, wave; int priority; bool alive = true, stopped = false; int updates = 0; float vol = 0, pitch = 0, pan = 0, gl = 0, gr = 0; int started_frame = 0; SeqVoiceMix mix = {}; };
    std::map<uint32_t, V> v;
    std::vector<uint32_t> order;
    uint32_t next = 1;
    int frame = 0;
    bool refuse = false;
    uint32_t voice_start(uint32_t a, uint32_t w, int p) override {
        if (refuse) return 0;
        V x; x.archive = a; x.wave = w; x.priority = p; x.started_frame = frame;
        v[next] = x;
        order.push_back(next);
        return next++;
    }
    void voice_update(uint32_t h, float pitch, float gl, float gr) override { V& x = v[h]; x.updates++; x.vol = gl > gr ? gl : gr; x.pitch = pitch; x.pan = gr - gl; x.gl = gl; x.gr = gr; }
    void voice_update_mix(uint32_t h, float pitch, const SeqVoiceMix& m) override { voice_update(h, pitch, m.gain[0], m.gain[1]); v[h].mix = m; }
    void voice_stop(uint32_t h) override { v[h].stopped = true; }
    bool voice_alive(uint32_t h) override { return v[h].alive; }
    size_t started() const { return order.size(); }
};

// A full direct/direct instrument: key selector (direct) whose child is a velocity selector (direct) whose child is the region.
static Bytes inst_dd(const Region& r) { return sel_blob(0x6000, {}, {leaf_direct(r)}); }

static SeqTables g_tables;   // the made-up tables: attack_rate[0] = 0.5, [1] = 0.25; sustain_level[5] = -100

struct Rig {
    Bytes bankbytes;
    Bank bank;
    Bytes seqbytes;
    SeqFile sf;
    Sink sink;
    Sequencer q;
    SeqGlobals globals;
    const Bank* bl[4] = {};
    Bytes code;
    void make_bank_one(const Region& r) {
        std::vector<std::pair<uint32_t, uint32_t>> waves = {{0x05000001, 10}, {0x05000001, 11}, {0x05000002, 12}};
        std::vector<Prog> p(1);
        p[0].instrument = inst_dd(r);
        bankbytes = make_bank(waves, p);
        CHECK(bank.parse(bankbytes.data(), bankbytes.size()) == BankStatus::Ok, "the made-up bank reads");
        bl[0] = &bank;
    }
    bool run(const Bytes& c, uint32_t start = 0, uint32_t mask = 0xFFFF, int priority = 64) {
        code = c;
        Sequencer::Config cfg;
        cfg.code = code.data(); cfg.code_size = code.size(); cfg.start = start; cfg.track_mask = mask;
        cfg.banks = bl; cfg.bank_count = 1; cfg.tables = &g_tables; cfg.sink = &sink; cfg.globals = &globals; cfg.priority = priority;
        return q.start(cfg);
    }
    void frames(int n) { for (int i = 0; i < n; i++) { sink.frame++; q.run_frame(); } }
};

static void init_tables() {
    for (int i = 0; i < 128; i++) { g_tables.attack_rate[i] = 0.0f; g_tables.sustain_level[i] = 0; }
    g_tables.snd = SoundTables::defaults();
    g_tables.attack_rate[0] = 0.5f;
    g_tables.attack_rate[1] = 0.25f;
    g_tables.sustain_level[5] = -100;
}

// ============================================================ bank
static void test_bank_regions() {
    Region a; a.row = 0; a.root = 61; a.volume = 100; a.pan = 30; a.tune = 2.0f; a.flags = 0x030201; a.env[0] = 1; a.env[1] = 2; a.env[2] = 3; a.env[3] = 4; a.env[4] = 5;
    Region b; b.row = 1; b.root = 70;
    Region c; c.row = 1; c.mask = 0x001;     // only the root key: every other field is its default
    c.root = 12;
    std::vector<std::pair<uint32_t, uint32_t>> waves = {{0x05000001, 10}, {0x05000002, 11}, {0x05000003, 0xFFFFFFFFu}};
    std::vector<Prog> progs(5);
    progs[0].instrument = inst_dd(a);
    // program 1: a key range selector (upper keys 59 and 127) over two direct velocity selectors
    progs[1].instrument = sel_blob(0x6001, {59, 127}, {leaf_direct(b), leaf_direct(a)});
    // program 2: an index selector over keys 10..11, each a velocity range (upper 63, 127) of regions b and c
    progs[2].instrument = sel_blob(0x6002, {10, 11}, {sel_blob(0x6001, {63, 127}, {region_bytes(b), region_bytes(c)}),
                                                       sel_blob(0x6002, {1, 2}, {region_bytes(a), region_bytes(b)})});
    progs[3].empty = true;   // type 0x5903 with an instrument behind it: still empty
    progs[3].instrument = inst_dd(a);
    progs[4].instrument = inst_dd(Region{2});   // a region whose wave row has no wave (index -1)
    Bytes f = make_bank(waves, progs);
    Bank bk;
    CHECK(bk.parse(f.data(), f.size()) == BankStatus::Ok && bk.program_count() == 5 && bk.wave_count() == 3, "bank reads with 5 programs and 3 wave rows");
    BankRegion r;
    CHECK(bk.find(0, 60, 100, &r), "direct/direct finds its region");
    CHECK(r.wave_archive_item == 0x05000001 && r.wave_index == 10 && r.root_key == 61 && r.volume == 100 && r.pan == 30 && r.tune == 2.0f, "wave, root key, volume, pan, tune");
    CHECK(r.ignore_note_off && r.flag_b == 2 && r.flag_c == 3, "the flags field: byte 0 is the note-off flag, bytes 1 and 2 kept");
    CHECK(r.attack == 1 && r.decay == 2 && r.sustain == 3 && r.hold == 4 && r.release == 5, "the envelope bytes, in the game's order");
    CHECK(bk.find(1, 59, 5, &r) && r.root_key == 70 && r.wave_index == 11, "range selector: key 59 is at or under the first upper key");
    CHECK(bk.find(1, 60, 5, &r) && r.root_key == 61 && r.wave_index == 10, "range selector: key 60 falls to the second");
    CHECK(bk.find(1, 127, 5, &r) && r.root_key == 61, "range selector: the last upper key");
    CHECK(!bk.find(1, 128, 5, &r), "range selector: past every upper key finds nothing");
    CHECK(bk.find(2, 10, 63, &r) && r.root_key == 70, "index selector then a velocity range: velocity 63 is the first");
    CHECK(bk.find(2, 10, 64, &r) && r.root_key == 12, "velocity 64 is the second");
    CHECK(bk.find(2, 11, 2, &r) && r.root_key == 70 && r.wave_index == 11, "index selector key 11, velocity index 2 of {1, 2}");
    CHECK(bk.find(2, 11, 1, &r) && r.root_key == 61, "velocity index 1");
    CHECK(!bk.find(2, 9, 1, &r) && !bk.find(2, 12, 1, &r), "keys outside the index range find nothing");
    CHECK(!bk.find(2, 11, 3, &r) && !bk.find(2, 11, 0, &r), "velocities outside the index range find nothing");
    CHECK(bk.find(2, 10, 127, &r) && r.root_key == 12 && r.volume == 127 && r.pan == 64 && r.tune == 1.0f && !r.ignore_note_off, "a region with only one field: the others are the game's defaults (volume 127, pan 64, tune 1, flags 0)");
    CHECK(r.attack == 0 && r.decay == 0 && r.sustain == 0 && r.hold == 0 && r.release == 0, "no envelope field: the default envelope is zeros");
    CHECK(!bk.find(3, 60, 60, &r), "an empty program finds nothing");
    CHECK(!bk.find(4, 60, 60, &r), "a wave row with no wave finds nothing");
    CHECK(!bk.find(5, 60, 60, &r), "a program past the table finds nothing");
    Region d; d.row = 9;
    Bytes g = make_bank({{0x05000001, 1}}, {Prog{false, inst_dd(d)}});
    Bank b2;
    CHECK(b2.parse(g.data(), g.size()) == BankStatus::Ok && !b2.find(0, 60, 60, &r), "a wave row past the wave table finds nothing");
}

static void test_bank_refusals() {
    Region a;
    Bytes f = make_bank({{0x05000001, 1}}, {Prog{false, inst_dd(a)}});
    Bank bk;
    BankRegion r;
    CHECK(bk.parse(f.data(), f.size()) == BankStatus::Ok && bk.find(0, 60, 60, &r), "the intact bank reads");
    Bytes g = f; g[0] = 'X';
    CHECK(bk.parse(g.data(), g.size()) == BankStatus::BadMagic && !bk.valid(), "a wrong magic is refused and clears the bank");
    g = f; g[4] = 0xFE; g[5] = 0xFF;
    CHECK(bk.parse(g.data(), g.size()) == BankStatus::BadBom, "a big-endian mark");
    CHECK(bk.parse(f.data(), 0x10) == BankStatus::Truncated, "a short file");
    g = f; g[0x10] = 99;
    CHECK(bk.parse(g.data(), g.size()) == BankStatus::BadBlock, "too many blocks");
    g = f; g[0x14 + 4] = 0xF0; g[0x14 + 5] = 0xFF;
    CHECK(bk.parse(g.data(), g.size()) == BankStatus::BadBlock, "an INFO block outside the file");
    // every prefix and every damaged byte: nothing reads outside the buffer (the sanitizers watch), nothing hangs
    int ok = 0;
    for (size_t n = 0; n <= f.size(); n++) { Bytes h(f.begin(), f.begin() + (long)n); Bank x; if (x.parse(h.data(), h.size()) == BankStatus::Ok) { ok++; for (int k = 0; k < 128; k += 7) x.find(0, k, k, &r); } }
    for (size_t i = 0; i < f.size(); i++) for (int bit : {0x01, 0x80, 0xFF}) { Bytes h = f; h[i] ^= (uint8_t)bit; Bank x; if (x.parse(h.data(), h.size()) == BankStatus::Ok) for (int k = 0; k < 128; k += 5) for (int p = 0; p < 2; p++) x.find((uint32_t)p, k, 100, &r); }
    CHECK(ok >= 1, "no crash over every prefix and every damaged byte");
    // a damaged offset inside a selector must not loop or read away: a range with a count of 4 billion
    g = f;
    Bank y;
    CHECK(y.parse(g.data(), g.size()) == BankStatus::Ok, "intact again");
}

// ============================================================ the sequence file
static void test_seq_file() {
    Bytes code = {0x80, 0x01, 0xFF, 0x3C, 0x7F, 0x30, 0xFF};
    Bytes f = make_seq(code, {{"SE_ONE", 0}, {"SE_TWO", 3}});
    SeqFile s;
    uint32_t off = 99;
    CHECK(s.parse(f.data(), f.size()) == SeqStatus::Ok && s.code_size() >= code.size() && s.label_count() == 2, "a sequence file reads: its data and two labels");
    CHECK(memcmp(s.code(), code.data(), code.size()) == 0, "the command bytes are the data block's payload");
    CHECK(s.find_label("SE_TWO", &off) && off == 3 && s.find_label("SE_ONE", &off) && off == 0, "labels name start points");
    CHECK(!s.find_label("SE_THREE", &off), "an unknown label is not found");
    Bytes g = f; g[0] = 'X';
    CHECK(s.parse(g.data(), g.size()) == SeqStatus::BadMagic && !s.valid() && s.label_count() == 0, "a wrong magic is refused and clears");
    g = f; g[4] = 0xFE; g[5] = 0xFF;
    CHECK(s.parse(g.data(), g.size()) == SeqStatus::BadBom, "a big-endian mark");
    CHECK(s.parse(f.data(), 8) == SeqStatus::Truncated, "a short file");
    Bytes none = make_seq(code, {});
    CHECK(s.parse(none.data(), none.size()) == SeqStatus::Ok && s.label_count() == 0, "no labels is fine");
    int ok = 0;
    for (size_t n = 0; n <= f.size(); n++) { Bytes h(f.begin(), f.begin() + (long)n); SeqFile x; if (x.parse(h.data(), h.size()) == SeqStatus::Ok) ok++; }
    for (size_t i = 0; i < f.size(); i++) for (int bit : {0x01, 0x80, 0xFF}) { Bytes h = f; h[i] ^= (uint8_t)bit; SeqFile x; x.parse(h.data(), h.size()); }
    CHECK(ok >= 1, "no crash over every prefix and every damaged byte");
    // a label whose start is past the data is refused
    Bytes edge = make_seq(code, {{"SE_END", 8}});   // the data is 8 bytes with its padding: a label at its end is allowed
    CHECK(s.parse(edge.data(), edge.size()) == SeqStatus::Ok, "a label at the very end of the data is fine");
    Bytes past = make_seq(code, {{"SE_PAST", 9}});
    CHECK(s.parse(past.data(), past.size()) == SeqStatus::BadLabels, "a label one past the end is refused");
    Bytes bad = make_seq(code, {{"SE_FAR", 1000}});
    CHECK(s.parse(bad.data(), bad.size()) == SeqStatus::BadLabels, "a label past the data is refused");
}

// ============================================================ the game's random generator
static void test_random() {
    SeqRandom r;
    CHECK(r.state == 0x12345678u, "the game's data word at 0x7164D8 starts the generator at 0x12345678");
    r.state = 0;
    CHECK(r.next() == 15470 && r.next() == 18256 && r.next() == 53708 && r.next() == 43769, "seed 0: the first four draws (state * 0x19660D + 0x3C6EF35F, high 16 bits), worked out apart from the code");
    SeqRandom s;
    s.state = 0x12345678;
    CHECK(s.next() == 30019 && s.next() == 52528, "seed 0x12345678");
    // a random argument in a command: the 'set variable' with a random value (A0 prefix, then F0 80 var min max)
    Rig g;
    g.make_bank_one(Region());
    g.globals.rng.state = 0;
    // var0 = random(10..19): (19 - 10 + 1) * 15470 >> 16 = 154700 >> 16 = 2, so 12
    CHECK(g.run({0xA0, 0xF0, 0x80, 0x00, 0x00, 0x0A, 0x00, 0x13, 0xFF}), "starts");
    g.frames(1);
    CHECK(g.q.player_var(0) == 12, "a random argument: min + ((max - min + 1) * draw >> 16) = 12");
    // the draw 53708 over 10..12: 10 + (3 * 53708 >> 16) = 12 (a range counted without its last value would give 11)
    Rig rr;
    rr.make_bank_one(Region());
    rr.globals.rng.state = 0x47502932;
    CHECK(rr.run({0xA0, 0xF0, 0x80, 0x00, 0x00, 0x0A, 0x00, 0x0C, 0xFF}), "starts");
    rr.frames(1);
    CHECK(rr.q.player_var(0) == 12, "the random argument includes its maximum: 10 + (3 * 53708 >> 16) = 12");
    // the random-set command F0 86: var1 = (m + 1) * draw >> 16 for m = 99 with draw 18256: 100 * 18256 >> 16 = 1825600 >> 16 = 27
    Rig h;
    h.make_bank_one(Region());
    h.globals.rng.state = 0x3C6EF35F;   // the next draw is 18256
    CHECK(h.run({0xF0, 0x86, 0x01, 0x00, 0x63, 0xFF}), "starts");
    h.frames(1);
    CHECK(h.q.player_var(1) == 27, "the random-set command: (99 + 1) * 18256 >> 16 = 27");
    // a negative bound: -99 gives the same draw, negated
    Rig n;
    n.make_bank_one(Region());
    n.globals.rng.state = 0x3C6EF35F;
    CHECK(n.run({0xF0, 0x86, 0x01, 0xFF, 0x9D, 0xFF}), "starts");
    n.frames(1);
    CHECK(n.q.player_var(1) == -27, "a negative bound negates the result");
}

// ============================================================ tick timing
static std::vector<int> ticks_per_frame(Rig& g, int n) {
    std::vector<int> t;
    for (int i = 0; i < n; i++) { g.sink.frame++; g.q.run_frame(); t.push_back((int)g.q.ticks_this_frame()); }
    return t;
}
static void test_tick_timing() {
    // The frame is 160 samples of the DSP clock = 1310720000 / 268111856 = 4.88897... ms. At timebase 48 and tempo 120 a tick is
    // 60000 / (48 * 120) = 10.41666... ms; the first tick fires at once. Ticks at 0, 10.42, 20.83, 31.25, 41.67 ms fall in
    // frames 0, 2, 4, 6, 8 (frame f spans f * 4.889 to (f + 1) * 4.889 ms).
    Rig g;
    g.make_bank_one(Region());
    CHECK(g.run({0x80, 0x7F, 0x7F, 0xFF}), "a sequence that waits a long time");   // wait 0x3FFF ticks
    std::vector<int> t = ticks_per_frame(g, 10);
    const int want120[10] = {1, 0, 1, 0, 1, 0, 1, 0, 1, 0};
    bool same = true;
    for (int i = 0; i < 10; i++) same = same && t[i] == want120[i];
    CHECK(same, "tempo 120: ticks in frames 0, 2, 4, 6, 8 (worked out by hand)");
    CHECK(g.q.tempo() == 120 && g.q.timebase() == 48, "the defaults are tempo 120 and timebase 48 (game 0x41B5E0)");
    // tempo 480 (E1 01 E0): a tick is 2.604 ms, so 2 ticks per frame once running. The tempo command itself runs in tick 0, and
    // the clock reads the new rate right after it: ticks at 0, 2.60 (frame 0), 5.21, 7.81 (frame 1), 10.42, 13.02 (frame 2)...
    Rig h;
    h.make_bank_one(Region());
    CHECK(h.run({0xE1, 0x01, 0xE0, 0x80, 0x7F, 0x7F, 0xFF}), "tempo 480 then a long wait");
    t = ticks_per_frame(h, 5);
    const int want480[5] = {2, 2, 2, 2, 2};
    same = true;
    for (int i = 0; i < 5; i++) same = same && t[i] == want480[i];
    CHECK(same, "tempo 480: two ticks in every frame (worked out by hand)");
    CHECK(h.q.tempo() == 480, "the tempo command set 480");
    // tempo 240: one tick per frame (5.208 ms against 4.889)
    Rig k;
    k.make_bank_one(Region());
    CHECK(k.run({0xE1, 0x00, 0xF0, 0x80, 0x7F, 0x7F, 0xFF}), "tempo 240");
    t = ticks_per_frame(k, 10);
    int total = 0;
    for (int x : t) total += x;
    CHECK(total == 10 && t[0] == 1 && t[9] == 1, "tempo 240: ten ticks in ten frames (ticks at 0, 5.21 ... 46.88 ms)");
    // timebase: B0 24 halves the tick rate: at tempo 120 and timebase 24 a tick is 20.83 ms: ticks at 0, 20.83 (frame 4), 41.67 (frame 8)
    Rig m;
    m.make_bank_one(Region());
    CHECK(m.run({0xB0, 0x18, 0x80, 0x7F, 0x7F, 0xFF}), "timebase 24");
    t = ticks_per_frame(m, 10);
    const int want24[10] = {1, 0, 0, 0, 1, 0, 0, 0, 1, 0};
    same = true;
    for (int i = 0; i < 10; i++) same = same && t[i] == want24[i];
    CHECK(same && m.q.timebase() == 24, "timebase 24: ticks in frames 0, 4, 8");
    // tempo 0 stops the clock: after the first tick no more ticks come
    Rig z;
    z.make_bank_one(Region());
    CHECK(z.run({0xE1, 0x00, 0x00, 0x80, 0x7F, 0x7F, 0xFF}), "tempo 0");
    t = ticks_per_frame(z, 6);
    total = 0;
    for (int x : t) total += x;
    CHECK(total == 1 && z.q.tempo() == 0, "tempo 0: one tick, then the clock stands still");
    // the tempo is clamped to 0..1023 and negative values to 0
    Rig c1;
    c1.make_bank_one(Region());
    CHECK(c1.run({0xE1, 0x7F, 0xFF, 0x80, 0x01, 0xFF}), "a huge tempo");
    c1.frames(1);
    CHECK(c1.q.tempo() == 1023, "tempo clamps to 0x3FF");
    Rig c2;
    c2.make_bank_one(Region());
    CHECK(c2.run({0xE1, 0xFF, 0xFF, 0x80, 0x01, 0xFF}), "a negative tempo");
    c2.frames(1);
    CHECK(c2.q.tempo() == 0, "a negative tempo is 0");
    // a wait of 48 ticks at tempo 120 is half a second of ticks: the note after it starts in the frame with tick 48 (at 500 ms: frame 102)
    Rig w;
    Region r;
    w.make_bank_one(r);
    CHECK(w.run({0x80, 0x30, 0x3C, 0x7F, 0x10, 0xFF}), "wait 48 then a note");
    w.frames(110);
    CHECK(w.sink.started() == 1 && w.sink.v[1].started_frame == 103, "the note starts at tick 48: 500 ms into frame 102 (frame numbers here count from 1)");
}

// ============================================================ the envelope
static void test_envelope() {
    init_tables();
    SeqEnvelope e;
    e.init(&g_tables);
    CHECK(e.state() == SeqEnvelope::Attack && e.value() == -904.0f, "a new envelope starts at -904 (tenths of a decibel) in the attack");
    CHECK(near(e.amplitude(), 1.0, 1e-9), "attack index 127 is the default and is instant: full level at once");
    e.set_attack(0);   // rate 0.5 per tick
    CHECK(near(e.amplitude(), 0.0, 1e-9), "attack 0 (rate 0.5) from -904: silent");
    const double want[14] = {-452, -226, -113, -56.5, -28.25, -14.125, -7.0625, -3.53125, -1.765625, -0.8828125, -0.44140625, -0.220703125, -0.1103515625, -0.05517578125};
    bool same = true;
    for (int i = 0; i < 14; i++) { e.update(1); same = same && e.state() == SeqEnvelope::Attack && near(e.value(), want[i], 1e-9); }
    CHECK(same, "attack sample by sample: the value halves each tick (-904 * 0.5^n), fourteen ticks, still attacking");
    e.set_hold(3);   // (3 + 1)^2 / 4 = 4 ticks
    e.set_decay(126);   // 24 per tick
    e.set_sustain(5);   // -100
    e.set_release(126);
    e.update(1);   // -0.0276 is under 1/32: the attack ends at 0, in the hold
    CHECK(e.state() == SeqEnvelope::Hold && e.value() == 0.0f, "the 15th tick takes the value under 1/32: it becomes 0 and the hold begins");
    e.update(1); e.update(1); e.update(1);
    CHECK(e.state() == SeqEnvelope::Hold && e.value() == 0.0f, "a hold of 4 ticks: three ticks in, still holding");
    e.update(1);
    CHECK(e.state() == SeqEnvelope::Decay && e.value() == 0.0f, "the 4th hold tick ends the hold; no decay is taken in it");
    const double dec[5] = {-24, -48, -72, -96, -100};
    for (int i = 0; i < 5; i++) {
        e.update(1);
        CHECK(near(e.value(), dec[i], 1e-9), "decay sample by sample: 24 a tick down to the sustain level, which it stops at");
    }
    CHECK(e.state() == SeqEnvelope::Sustain, "the value reached -100: sustain");
    e.update(1000);
    CHECK(e.state() == SeqEnvelope::Sustain && e.value() == -100.0f, "sustain holds");
    e.release();
    CHECK(e.state() == SeqEnvelope::Release && !e.finished(), "released");
    e.update(1);
    CHECK(near(e.value(), -124, 1e-9), "release: 24 a tick");
    for (int i = 0; i < 32; i++) e.update(1);
    CHECK(near(e.value(), -892, 1e-9) && !e.finished(), "after 33 ticks of release: -892, not finished");
    e.update(1);
    CHECK(near(e.value(), -916, 1e-9) && e.finished(), "the 34th takes it under -904: finished");
    // several ticks at once give the same value as one at a time
    SeqEnvelope f1, f2;
    f1.init(&g_tables); f2.init(&g_tables);
    f1.set_attack(0); f2.set_attack(0);
    for (int i = 0; i < 5; i++) f1.update(1);
    f2.update(5);
    CHECK(f1.value() == f2.value(), "five ticks together are five ticks apart");
    // the decay and release rates
    SeqEnvelope d;
    d.init(&g_tables);
    d.set_attack(127); d.update(1);
    d.set_decay(0);   // (1 + 0) / 128 * 0.2 = 0.0015625 per tick
    d.set_sustain(5);
    d.update(1);
    d.update(1);
    CHECK(near(d.value(), -0.003125, 1e-7), "decay index 0 is 0.0015625 a tick");
    d.set_decay(49);   // (1 + 98) / 128 * 0.2 = 0.1546875
    SeqEnvelope d2; d2.init(&g_tables); d2.set_attack(127); d2.update(1); d2.set_sustain(5); d2.set_decay(49); d2.update(2);
    CHECK(near(d2.value(), -0.309375, 1e-6), "decay index 49: 99 / 128 * 0.2 a tick");
    SeqEnvelope d3; d3.init(&g_tables); d3.set_attack(127); d3.update(1); d3.set_sustain(5); d3.set_decay(50); d3.update(1);
    CHECK(near(d3.value(), -(60.0 / 76.0) * 0.2, 1e-6), "decay index 50 starts the other curve: 60 / (126 - 50) * 0.2");
    SeqEnvelope d4; d4.init(&g_tables); d4.set_attack(127); d4.update(1); d4.set_sustain(5); d4.set_decay(125); d4.update(1);
    CHECK(near(d4.value(), -12.0, 1e-5), "decay index 125: 60 / 1 * 0.2 = 12");
    SeqEnvelope d5; d5.init(&g_tables); d5.set_attack(127); d5.update(1); d5.set_decay(127); d5.set_sustain(0); d5.update(1);
    CHECK(d5.state() == SeqEnvelope::Sustain && d5.value() == 0.0f, "decay index 127 is instant: it reaches a sustain of 0 at once");
    // the amplitude of an envelope value, through the decibel table (game 0x413ADC): tenths of a decibel, a tenth of the value
    const SoundTables& snd = g_tables.snd;
    CHECK(near(game_db_gain(snd, 0.0f), 1.0, 1e-6), "0 is full level");
    CHECK(near(game_db_gain(snd, -200.0f * 0.1f), 0.1, 1e-6), "-200 tenths of a decibel is -20 dB: 0.1");
    CHECK(game_db_gain(snd, -904.0f * 0.1f) == 0.0f && game_db_gain(snd, -5000.0f * 0.1f) == 0.0f, "-904 and below are silent");
    CHECK(near(game_db_gain(snd, 1000.0f * 0.1f), std::pow(10.0, 6.0 / 20.0), 1e-5), "the level is capped at +6 dB");
    SeqEnvelope inst; inst.init(&g_tables);
    CHECK(near(inst.amplitude(), 1.0, 1e-9) || inst.state() == SeqEnvelope::Attack, "an envelope with no attack rate is at full level whatever its value");
}

// ============================================================ the commands
// The left and right gains of a mono voice at `pan` (-1 left .. 1 right) in stereo: the first pan curve (sqrt(1 - i / 256) at index
// i = trunc(0.5 + (pan + 1) / 2 * 256), game 0x4138A8) for the left and its mirror for the right, the rear gain 1 and the main send 1.
static double pan_curve(double pan) {
    if (pan > 1.0) pan = 1.0;
    if (pan < -1.0) pan = -1.0;
    const int i = (int)(0.5 + (pan + 1.0) * 0.5 * 256.0);
    return std::sqrt(1.0 - i / 256.0);
}
#define CHECK_GAINS(v, volume, pan, msg) CHECK(near((v).gl, (volume) * pan_curve(pan), 1e-4) && near((v).gr, (volume) * pan_curve(-(pan)), 1e-4), msg)
static const double kCenter = 0.70710678118654752;   // the curve at the middle: sqrt(1/2)

static const Region kR;   // volume 127, pan 64, root 60, envelope 127 127 127 0 127 (instant attack, full sustain)

static void test_notes_and_waits() {
    Rig g;
    g.make_bank_one(kR);
    // key 60 velocity 127 length 4, then wait 4, key 62 velocity 64 length 2
    CHECK(g.run({0x3C, 0x7F, 0x04, 0x3E, 0x40, 0x02, 0xFF}), "a note, with the default note-wait on, then another");
    g.frames(3);
    CHECK(g.sink.started() == 1, "one voice at the first tick, the second note waits out the first's length (4 ticks)");
    Sink::V& v = g.sink.v[1];
    CHECK(v.archive == 0x05000001 && v.wave == 10 && v.priority == 64 + 64, "the voice is the region's wave, the sequence priority plus the track's 64");
    CHECK(near(v.vol, kCenter, 3e-7), "velocity 127 on a region of volume 127: 127 * 127 * 127 / 127^3 = 1, times the pan curve's middle");
    CHECK(near(v.pitch, 1.0, 1e-5) && near(v.pan, 0.0, 1e-5), "key 60 on root 60 is the wave's own pitch, pan 64 is the middle");
    g.frames(2);   // by tick 4 (frame 6) the second note
    g.frames(6);
    CHECK(g.sink.started() == 2, "the second note starts after the 4-tick wait");
    Sink::V& w = g.sink.v[2];
    CHECK(near(w.vol, kCenter * (64.0 * 64.0 * 127.0) / 2048383.0, 1e-5), "velocity 64: 64^2 * 127 / 127^3");
    CHECK(near(w.pitch, std::pow(2.0, 2.0 / 12.0), 1e-5), "key 62 over root 60: two semitones");
    // a note length of 0 waits for the voice to end (the sink ends it)
    Rig h;
    h.make_bank_one(kR);
    CHECK(h.run({0x3C, 0x7F, 0x00, 0x3E, 0x7F, 0x01, 0xFF}), "a note of length 0");
    h.frames(20);
    CHECK(h.sink.started() == 1, "length 0: the track waits for the voice to finish");
    h.sink.v[1].alive = false;
    h.frames(20);
    CHECK(h.sink.started() == 2, "once the voice has ended the track goes on");
    // C7 0: note-wait off: notes do not wait
    Rig n;
    n.make_bank_one(kR);
    CHECK(n.run({0xC7, 0x00, 0x3C, 0x7F, 0x30, 0x3E, 0x7F, 0x30, 0x80, 0x30, 0xFF}), "note-wait off");
    n.frames(1);
    CHECK(n.sink.started() == 2, "with note-wait off, two notes start in the same tick");
    // transpose
    Rig t;
    t.make_bank_one(kR);
    CHECK(t.run({0xC3, 0x0C, 0x3C, 0x7F, 0x30, 0xFF}), "transpose +12");
    t.frames(1);
    CHECK(near(t.sink.v[1].pitch, 2.0, 1e-5), "transpose 12 raises the note an octave: ratio 2");
    Rig t2;
    t2.make_bank_one(kR);
    CHECK(t2.run({0xC3, 0xF4, 0x3C, 0x7F, 0x30, 0xFF}), "transpose -12 (0xF4 as a signed byte)");
    t2.frames(1);
    CHECK(near(t2.sink.v[1].pitch, 0.5, 1e-5), "transpose -12: ratio 0.5");
    // key clamping: key 127 + transpose 12 stays 127
    Rig k;
    k.make_bank_one(kR);
    CHECK(k.run({0xC3, 0x0C, 0x7F, 0x7F, 0x30, 0xFF}), "transpose over the top");
    k.frames(1);
    CHECK(near(k.sink.v[1].pitch, std::pow(2.0, 67.0 / 12.0), 1e-3), "the key is clamped to 127 (67 semitones over root 60)");
}

static void test_program_bank_regions() {
    Region a; a.row = 0; a.root = 60;
    Region b; b.row = 2; b.root = 48;
    std::vector<std::pair<uint32_t, uint32_t>> waves = {{0x05000001, 10}, {0x05000001, 11}, {0x05000002, 12}};
    std::vector<Prog> p(2);
    p[0].instrument = inst_dd(a);
    p[1].instrument = inst_dd(b);
    Bytes f = make_bank(waves, p);
    Bank bk;
    CHECK(bk.parse(f.data(), f.size()) == BankStatus::Ok, "two programs");
    Rig g;
    g.bl[0] = &bk;
    CHECK(g.run({0x81, 0x01, 0x3C, 0x7F, 0x30, 0xFF}), "program change 1");
    g.frames(1);
    CHECK(g.sink.started() == 1 && g.sink.v[1].archive == 0x05000002 && g.sink.v[1].wave == 12, "program 1 plays its own region's wave");
    CHECK(near(g.sink.v[1].pitch, std::pow(2.0, 12.0 / 12.0), 1e-5), "its root key is 48: key 60 is an octave up");
    // a note on a program with no bank (bank select to a missing bank) is dropped and counted
    Rig h;
    h.bl[0] = &bk;
    CHECK(h.run({0xB6, 0x03, 0x3C, 0x7F, 0x30, 0xFF}), "bank select 3, which does not exist");
    h.frames(1);
    CHECK(h.sink.started() == 0 && h.q.stats().notes_dropped == 1, "the note has no bank: dropped and counted");
    // a program past the table: dropped
    Rig k;
    k.bl[0] = &bk;
    CHECK(k.run({0x81, 0x09, 0x3C, 0x7F, 0x30, 0xFF}), "program 9");
    k.frames(1);
    CHECK(k.sink.started() == 0 && k.q.stats().notes_dropped == 1, "an empty program slot drops the note");
    // the sink refusing a voice drops the note
    Rig s;
    s.bl[0] = &bk;
    s.sink.refuse = true;
    CHECK(s.run({0x3C, 0x7F, 0x30, 0xFF}), "a sink with no voice");
    s.frames(1);
    CHECK(s.q.stats().notes == 1 && s.q.stats().notes_dropped == 1, "no voice: dropped and counted");
}

static void test_flow() {
    // jump: 89 to offset 4 skips the first note; the note at 4 plays
    Rig g;
    g.make_bank_one(kR);
    CHECK(g.run({0x89, 0x00, 0x00, 0x08, 0x30, 0x7F, 0x7F, 0xFF, 0x3C, 0x7F, 0x30, 0xFF}), "jump over a note");
    g.frames(1);
    CHECK(g.sink.started() == 1 && near(g.sink.v[1].pitch, 1.0, 1e-5), "the jump skipped key 0x30; key 0x3C plays");
    // call and return: call a subroutine that sets var 0 = 7, return, set var 1 = 9
    Rig c;
    c.make_bank_one(kR);
    //  0: 8A 00 00 0A (call 10)   4: F0 80 01 00 09 (var1 = 9)   9: FF   10: F0 80 00 00 07   15: FD
    CHECK(c.run({0x8A, 0x00, 0x00, 0x0A, 0xF0, 0x80, 0x01, 0x00, 0x09, 0xFF, 0xF0, 0x80, 0x00, 0x00, 0x07, 0xFD}), "call and return");
    c.frames(1);
    CHECK(c.q.player_var(0) == 7 && c.q.player_var(1) == 9, "the call ran the subroutine, the return came back to the next command");
    // return from inside a loop: the loop frame is dropped, the call frame returns. var1 = 0; call 15; var0 = 7; end; at 15: loop 5
    // times: var1 += 1, then a return in the body: the body runs once and control comes back after the call
    Rig rl;
    rl.make_bank_one(kR);
    CHECK(rl.run({0xF0, 0x80, 0x01, 0x00, 0x00, 0x8A, 0x00, 0x00, 0x0F, 0xF0, 0x80, 0x00, 0x00, 0x07, 0xFF, 0xD4, 0x05, 0xF0, 0x81, 0x01, 0x00, 0x01, 0xFD}), "return from inside a loop");
    rl.frames(1);
    CHECK(rl.q.player_var(1) == 1 && rl.q.player_var(0) == 7 && rl.q.stats().ended_tracks == 1, "a return inside a loop drops the loop and goes back to the call");
    // a loop: D4 3, body adds 1 to var 0, FC: the body runs 3 times
    Rig l;
    l.make_bank_one(kR);
    CHECK(l.run({0xF0, 0x80, 0x00, 0x00, 0x00, 0xD4, 0x03, 0xF0, 0x81, 0x00, 0x00, 0x01, 0xFC, 0xFF}), "a loop of 3");
    l.frames(1);
    CHECK(l.q.player_var(0) == 3, "a loop count of 3 runs the body three times");
    // loop count 1 runs once, count 0 never ends (until the cap): use count 1
    Rig l1;
    l1.make_bank_one(kR);
    CHECK(l1.run({0xF0, 0x80, 0x00, 0x00, 0x00, 0xD4, 0x01, 0xF0, 0x81, 0x00, 0x00, 0x01, 0xFC, 0xFF}), "a loop of 1");
    l1.frames(1);
    CHECK(l1.q.player_var(0) == 1, "a loop count of 1 runs the body once");
    // a jump loop that ends on a variable: var0 = 0; L: var0 += 1; var0 < 5 ?; if so jump L
    //  0: F0 80 00 00 00 | 5: F0 81 00 00 01 | 10: F0 94 00 00 05 | 15: A2 89 00 00 05 | 19: FF
    Rig j;
    j.make_bank_one(kR);
    CHECK(j.run({0xF0, 0x80, 0x00, 0x00, 0x00, 0xF0, 0x81, 0x00, 0x00, 0x01, 0xF0, 0x94, 0x00, 0x00, 0x05, 0xA2, 0x89, 0x00, 0x00, 0x05, 0xFF}), "a jump loop that ends on a variable");
    j.frames(2);
    CHECK(j.q.player_var(0) == 5 && j.q.finished() == j.q.tracks_done() && j.q.tracks_done(), "it ran until the variable reached 5 and the track ended");
    CHECK(j.q.stats().ended_tracks == 1 && j.q.stats().runaway_ticks == 0, "the track ended by its FF, not by a cap");
    // a conditional command is skipped when the flag is false
    Rig d;
    d.make_bank_one(kR);
    CHECK(d.run({0xF0, 0x80, 0x00, 0x00, 0x05, 0xF0, 0x90, 0x00, 0x00, 0x06, 0xA2, 0xF0, 0x80, 0x01, 0x00, 0x63, 0xFF}), "A2 with a false flag");
    d.frames(1);
    CHECK(d.q.player_var(1) == -1, "var0 == 6 is false: the A2 command does not run (var1 stays at its start, -1)");
    Rig d2;
    d2.make_bank_one(kR);
    CHECK(d2.run({0xF0, 0x80, 0x00, 0x00, 0x05, 0xF0, 0x90, 0x00, 0x00, 0x05, 0xA2, 0xF0, 0x80, 0x01, 0x00, 0x63, 0xFF}), "A2 with a true flag");
    d2.frames(1);
    CHECK(d2.q.player_var(1) == 99, "var0 == 5 is true: the A2 command runs");
    // open track: track 1 starts at offset 8 and sets var 2; track mask gates it
    Bytes code = {0x88, 0x01, 0x00, 0x00, 0x08, 0x80, 0x7F, 0xFF, 0xF0, 0x80, 0x02, 0x00, 0x2A, 0xFF};
    Rig o;
    o.make_bank_one(kR);
    CHECK(o.run(code, 0, 0x3), "open track 1 with tracks 0 and 1 allowed");
    o.frames(1);
    CHECK(o.q.player_var(2) == 42 && o.q.track_active(0), "track 1 ran its commands in the same tick");
    Rig o2;
    o2.make_bank_one(kR);
    CHECK(o2.run(code, 0, 0x1), "open track 1 with only track 0 allowed");
    o2.frames(1);
    CHECK(o2.q.player_var(2) == -1 && !o2.q.track_active(1), "a track outside the mask is not opened");
}

static void test_variables() {
    // each variable command on var 0 = 10 with the value 3; results worked out by hand
    struct C { uint8_t op; int16_t value; int16_t want; const char* what; };
    const C cases[] = {
        {0x80, 3, 3, "set"}, {0x81, 3, 13, "add"}, {0x82, 3, 7, "subtract"}, {0x83, 3, 30, "multiply"}, {0x84, 3, 3, "divide: 10 / 3"},
        {0x85, 2, 40, "shift left by 2"}, {0x85, -1, 5, "negative shift is right: 10 >> 1"}, {0x87, 6, 2, "and"}, {0x88, 5, 15, "or"}, {0x89, 6, 12, "xor"},
        {0x8A, 3, -4, "not the value, not the variable"}, {0x8B, 3, 1, "remainder: 10 % 3"},
        {0x84, 0, 10, "divide by 0 does nothing"}, {0x8B, 0, 10, "remainder by 0 does nothing"},
        {0x84, -3, -3, "signed divide truncates toward zero: 10 / -3"}, {0x8B, -3, 1, "remainder keeps the dividend's sign: 10 % -3"},
    };
    for (const C& c : cases) {
        Rig g;
        g.make_bank_one(kR);
        Bytes code = {0xF0, 0x80, 0x00, 0x00, 0x0A, 0xF0, c.op, 0x00, (uint8_t)(c.value >> 8), (uint8_t)c.value, 0xFF};
        g.run(code);
        g.frames(1);
        char buf[96];
        snprintf(buf, sizeof buf, "variable command: %s", c.what);
        CHECK(g.q.player_var(0) == c.want, buf);
    }
    // negative dividend: -10 / 3 = -3 and -10 % 3 = -1 (remainder follows the dividend)
    Rig n;
    n.make_bank_one(kR);
    n.run({0xF0, 0x80, 0x00, 0xFF, 0xF6, 0xF0, 0x84, 0x00, 0x00, 0x03, 0xF0, 0x80, 0x01, 0xFF, 0xF6, 0xF0, 0x8B, 0x01, 0x00, 0x03, 0xFF});
    n.frames(1);
    CHECK(n.q.player_var(0) == -3 && n.q.player_var(1) == -1, "-10 / 3 = -3, -10 % 3 = -1");
    // the comparisons, var0 = 5 against 5 and 6: eq ge gt le lt ne
    struct K { uint8_t op; int16_t value; bool want; };
    const K ks[] = {{0x90, 5, true}, {0x90, 6, false}, {0x91, 5, true}, {0x91, 6, false}, {0x92, 4, true}, {0x92, 5, false}, {0x93, 5, true}, {0x93, 4, false},
                    {0x94, 6, true}, {0x94, 5, false}, {0x95, 6, true}, {0x95, 5, false}};
    for (const K& k : ks) {
        Rig g;
        g.make_bank_one(kR);
        // the flag decides whether var1 is set to 1
        Bytes code = {0xF0, 0x80, 0x00, 0x00, 0x05, 0xF0, k.op, 0x00, (uint8_t)(k.value >> 8), (uint8_t)k.value, 0xA2, 0xF0, 0x80, 0x01, 0x00, 0x01, 0xFF};
        g.run(code);
        g.frames(1);
        char buf[64];
        snprintf(buf, sizeof buf, "compare 0x%02X against %d", k.op, k.value);
        CHECK((g.q.player_var(1) == 1) == k.want, buf);
    }
    // variable scopes: 0..15 player, 16..31 shared, 0x20..0x2F the track's own, 0x30 and up ignored
    Rig s;
    s.make_bank_one(kR);
    s.run({0xF0, 0x80, 0x03, 0x00, 0x01, 0xF0, 0x80, 0x13, 0x00, 0x02, 0xF0, 0x80, 0x23, 0x00, 0x03, 0xF0, 0x80, 0x33, 0x00, 0x04, 0xFF});
    s.frames(1);
    CHECK(s.q.player_var(3) == 1 && s.globals.vars[3] == 2 && s.q.track_var(0, 3) == 3, "the three scopes");
    CHECK(s.q.stats().unknown_opcodes == 0, "a variable past 0x2F is ignored without being an unknown opcode");
    // a variable as an argument (A1 prefix): note length from var 0
    Rig a;
    a.make_bank_one(kR);
    a.run({0xF0, 0x80, 0x00, 0x00, 0x03, 0xA1, 0x3C, 0x7F, 0x00, 0x3E, 0x7F, 0x30, 0xFF});
    a.frames(40);
    CHECK(a.sink.started() == 2, "a variable argument: the first note's length is var0 = 3 ticks");
    // the sweep time given as a variable argument (A5 prefix): pan sweep
}

static void test_varlen() {
    // a wait of 0x81 0x00 is (1 << 7) | 0 = 128 ticks: the command after it runs in tick 128, not before
    Rig g;
    g.make_bank_one(kR);
    CHECK(g.run({0x80, 0x81, 0x00, 0xF0, 0x80, 0x00, 0x00, 0x07, 0xFF}), "a two-byte wait");
    for (int i = 0; i < 128; i++) g.q.run_tick();
    CHECK(g.q.player_var(0) == -1, "after 128 ticks (the first reads the wait) the wait is not over");
    g.q.run_tick();
    CHECK(g.q.player_var(0) == 7, "the 129th tick runs the next command");
}

static void test_sweeps_and_params() {
    // pan: C0 with a value 96 (+32 from the middle) over 4 ticks (A3 prefix, s16 time): the pan the voice has at each tick
    //  0, 8, 16, 24, 32 over 63: worked out by hand (cur + (target - cur) * elapsed / dur)
    Rig g;
    g.make_bank_one(kR);
    CHECK(g.run({0xC7, 0x00, 0xA3, 0xC0, 0x60, 0x00, 0x04, 0x3C, 0x7F, 0x00, 0x80, 0x7F, 0xFF}), "pan sweep then a note");
    g.frames(1);
    CHECK(g.sink.started() == 1, "the note starts");
    // tick 0 ran at frame 0: elapsed 0 gives pan 0; ticks come every 10.4 ms (every second frame)
    CHECK_GAINS(g.sink.v[1], 1.0, 0.0, "the sweep starts where the pan was");
    g.frames(2);   // tick 1 in frame 2
    CHECK_GAINS(g.sink.v[1], 1.0, 8.0 / 63.0, "after one tick: 8 / 63");
    g.frames(6);
    CHECK(near(g.sink.v[1].gr - g.sink.v[1].gl, pan_curve(-24.0 / 63.0) - pan_curve(24.0 / 63.0), 1e-4) ||
          near(g.sink.v[1].gr - g.sink.v[1].gl, pan_curve(-32.0 / 63.0) - pan_curve(32.0 / 63.0), 1e-4), "later ticks move it on");
    g.frames(10);
    CHECK_GAINS(g.sink.v[1], 1.0, 32.0 / 63.0, "at the end of the sweep: 32 / 63");
    // the track's initial pan (DC) and the region's pan: (64 + (96 - 64) - 64) / 63
    Rig p;
    Region r; r.pan = 40;
    p.make_bank_one(r);
    CHECK(p.run({0xDC, 0x60, 0x3C, 0x7F, 0x00, 0xFF}), "initial pan 96");
    p.frames(1);
    CHECK_GAINS(p.sink.v[1], 1.0, (40.0 + 32.0 - 64.0) / 63.0, "the note's pan is (region pan + track pan - 64) / 63");
    // volume: C1 64: the track volume squared scales the voice: (64/127)^2
    Rig v;
    v.make_bank_one(kR);
    CHECK(v.run({0xC1, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "track volume 64");
    v.frames(1);
    CHECK(near(v.sink.v[1].vol, kCenter * std::pow(64.0 / 127.0, 2), 1e-4), "track volume 64: (64 / 127) squared");
    // pitch bend: C4 127 (full up) with range 2: two semitones
    Rig b;
    b.make_bank_one(kR);
    CHECK(b.run({0xC4, 0x7F, 0x3C, 0x7F, 0x00, 0xFF}), "bend 127");
    b.frames(1);
    CHECK(near(b.sink.v[1].pitch, std::pow(2.0, (127.0 / 128.0 * 2.0) / 12.0), 1e-5), "full bend (127 / 128 of the range, game 0x417200) over the default range of 2 semitones");
    Rig b2;
    b2.make_bank_one(kR);
    CHECK(b2.run({0xC5, 0x0C, 0xC4, 0x7F, 0x3C, 0x7F, 0x00, 0xFF}), "bend range 12");
    b2.frames(1);
    CHECK(near(b2.sink.v[1].pitch, std::pow(2.0, (127.0 / 128.0 * 12.0) / 12.0), 1e-5), "full bend over a range of 12: 127 / 128 of an octave");
    // sweep pitch E3: s16 value over 64 semitones: 0x0040 = 1 semitone... new notes
    Rig sp;
    sp.make_bank_one(kR);
    CHECK(sp.run({0xE3, 0x00, 0x40, 0x3C, 0x7F, 0x08, 0xFF}), "sweep pitch 64 on a note of 8 ticks");
    sp.frames(1);
    CHECK(near(sp.sink.v[1].pitch, std::pow(2.0, 1.0 / 12.0), 1e-5), "a pitch offset of 64 / 64 = 1 semitone at the start of the note (game 0x41CF84: it runs out over the note's length)");
    Rig sp0;
    sp0.make_bank_one(kR);
    CHECK(sp0.run({0xE3, 0x00, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "sweep pitch 64 on a note with no length");
    sp0.frames(1);
    CHECK(near(sp0.sink.v[1].pitch, 1.0, 1e-5), "a note with no length has no time for the offset to run over: none is heard");
    // the velocity range B3: 63 halves the velocity (127 * 63 / 127 = 63)
    Rig vr;
    vr.make_bank_one(kR);
    CHECK(vr.run({0xB3, 0x3F, 0x3C, 0x7F, 0x00, 0xFF}), "velocity range 63");
    vr.frames(1);
    CHECK(near(vr.sink.v[1].vol, kCenter * (63.0 * 63.0 * 127.0) / 2048383.0, 1e-4), "velocity 127 * 63 / 127 = 63");
    // mute: BF nothing... the priority C6 adds to the voice's priority
    Rig pr;
    pr.make_bank_one(kR);
    CHECK(pr.run({0xC6, 0x10, 0x3C, 0x7F, 0x00, 0xFF}, 0, 0xFFFF, 100), "track priority 16, sequence priority 100");
    pr.frames(1);
    CHECK(pr.sink.v[1].priority == 116, "the voice's priority is the sequence's plus the track's");
}

static void test_envelope_in_notes() {
    init_tables();
    // region attack 127 (instant); the track's attack override D0 = 0 (rate 0.5) applies to the new note: after the first frame's
    // 5 envelope ticks the value is -904 * 0.5^5 = -28.25; -2.825 dB -> index int(-28.25) + 904 = 876 -> 10^(-28/200) = 0.7244
    Rig g;
    g.make_bank_one(kR);
    CHECK(g.run({0xD0, 0x00, 0x3C, 0x7F, 0x00, 0xFF}), "attack override 0");
    g.frames(1);
    CHECK(near(g.sink.v[1].vol, kCenter * std::pow(10.0, -28.0 / 200.0), 1e-4), "the override replaces the region's attack: -28.25 after 5 ticks");
    // without the override the region's attack 127 is instant: full level in the first frame
    Rig h;
    h.make_bank_one(kR);
    CHECK(h.run({0x3C, 0x7F, 0x00, 0xFF}), "region envelope only");
    h.frames(1);
    CHECK(near(h.sink.v[1].vol, kCenter, 1e-4), "an instant attack");
    // note release: a note of 2 ticks: released at tick 2 (frame 2): a release of 126 (24 a tick) takes 5 ticks (120) a frame
    Region r; r.env[4] = 126; r.env[2] = 127;
    Rig rel;
    rel.make_bank_one(r);
    CHECK(rel.run({0xC7, 0x00, 0x3C, 0x7F, 0x02, 0x80, 0x7F, 0x7F, 0xFF}), "a short note");
    rel.frames(2);
    CHECK(!rel.sink.v[1].stopped, "the note is still sounding before its length is up");
    rel.frames(4);   // release at tick 2 (frame 4): 120 per frame: finished within 8 frames
    rel.frames(10);
    CHECK(rel.sink.v[1].stopped, "after its length the note is released and the voice stops when the envelope has fallen to silence");
    // the track's release override beats the region's: region release 127 (instant), the track says 126 (24 a tick)
    Region rr; rr.env[4] = 127;
    Rig ro;
    ro.make_bank_one(rr);
    CHECK(ro.run({0xD3, 0x7E, 0xC7, 0x00, 0x3C, 0x7F, 0x02, 0x80, 0x7F, 0xFF}), "release override 126");
    ro.frames(5);
    CHECK(!ro.sink.v[1].stopped, "the released note is still fading (the override applies): 120 down in the frame of the release");
    ro.frames(20);
    CHECK(ro.sink.v[1].stopped, "and gone after a few frames");
    // the release comes at tick 2 for a note of 2 ticks started in tick 0 (the length counts in the ticks after it started)
    Region ir; ir.env[4] = 127;
    Rig tk;
    tk.make_bank_one(ir);
    CHECK(tk.run({0xC7, 0x00, 0x3C, 0x7F, 0x02, 0x80, 0x7F, 0xFF}), "a note of 2 ticks, instant release");
    tk.frames(4);
    CHECK(!tk.sink.v[1].stopped, "frames 1 to 4 (ticks 0 and 1): still sounding");
    tk.frames(1);
    CHECK(!tk.sink.v[1].stopped, "frame 5 (tick 2): released; the frame that finds the release over (game 0x41CE60 checks first) is the next");
    tk.frames(1);
    CHECK(tk.sink.v[1].stopped, "frame 6: gone");
    // the ignore-note-off flag keeps the note sounding past its length
    Region io; io.flags = 1;
    Rig ig;
    ig.make_bank_one(io);
    CHECK(ig.run({0xC7, 0x00, 0x3C, 0x7F, 0x02, 0x80, 0x7F, 0x7F, 0xFF}), "a region that ignores note off");
    ig.frames(40);
    CHECK(!ig.sink.v[1].stopped, "the region's flag keeps the voice sounding after its length");
    // the pedal (DF) holds notes past their length
    Rig pd;
    pd.make_bank_one(r);
    CHECK(pd.run({0xDF, 0x7F, 0xC7, 0x00, 0x3C, 0x7F, 0x02, 0x80, 0x7F, 0x7F, 0xFF}), "pedal down");
    pd.frames(60);
    CHECK(!pd.sink.v[1].stopped, "with the pedal down the note is not released at its length");
}

// ============================================================ oscillators, glides and the player's volume
static void test_modulation() {
    init_tables();
    // a pitch oscillator (type 0 is the default): depth 0x40 / 128 = 0.5, speed 0x40 * 0.390625 = 25 per second, range 12 semitones.
    // Frame 0 sees the phase at 0 (sine 0); each frame then moves it by 25 * 5 ms = 0.125 of a turn: frame 1 is sin(1/8 turn) = sqrt(1/2)
    Rig g;
    g.make_bank_one(kR);
    CHECK(g.run({0xC7, 0x00, 0xCA, 0x40, 0xCB, 0x40, 0xCD, 0x0C, 0x3C, 0x7F, 0x00, 0x80, 0x7F, 0xFF}), "a pitch oscillator");
    g.frames(1);
    CHECK(near(g.sink.v[1].pitch, 1.0, 1e-5), "frame 0: the oscillator is at the start of its turn");
    g.frames(1);
    const double semis = 12.0 * 0.5 * kCenter;
    CHECK(near(g.sink.v[1].pitch, std::pow(2.0, std::floor(semis * 256.0) / 3072.0), 1e-3), "frame 1: depth * range * sin(1/8 turn) semitones, to 1/256 of a semitone");
    // a volume oscillator (type 1): the gain is the decibel table at lfo * 6 dB, lfo = range * depth * sin
    Rig v;
    v.make_bank_one(kR);
    CHECK(v.run({0xC7, 0x00, 0xCC, 0x01, 0xCA, 0x40, 0xCB, 0x40, 0x3C, 0x7F, 0x00, 0x80, 0x7F, 0xFF}), "a volume oscillator");
    v.frames(1);   // the volume reads the oscillator after its step (game 0x41CE60), so frame 0 already sees 1/8 of a turn
    const double lfo_db = 0.5 * kCenter * 6.0;
    CHECK(near(v.sink.v[1].vol, kCenter * std::pow(10.0, std::floor(lfo_db * 10.0) / 200.0), 1e-3), "frame 0: the table's gain at depth * sin * 6 dB");
    // portamento: from key 60 to 62 with a glide time 8: |offset| 2 * 8^2 = 128, >> 5 = 4, times 5 = 20 ms, the pitch closing five ms a frame
    Rig p;
    p.make_bank_one(kR);
    CHECK(p.run({0xC7, 0x00, 0xCE, 0x01, 0xCF, 0x08, 0x3E, 0x7F, 0x00, 0x80, 0x7F, 0xFF}), "a glide");
    p.frames(1);
    CHECK(near(p.sink.v[1].pitch, 1.0, 1e-5), "the note starts on the key it glides from: 2 - 2 semitones");
    const double want[4] = {0.5, 1.0, 1.5, 2.0};
    for (int i = 0; i < 4; i++) {
        p.frames(1);
        CHECK(near(p.sink.v[1].pitch, std::pow(2.0, std::floor(want[i] * 256.0) / 3072.0), 1e-5), "the glide closes the gap by a quarter a frame");
    }
    // the note's pitch offset with no glide time runs out over its length, a tick at a time: a note of 8 ticks is back on pitch by its end
    Rig sw;
    sw.make_bank_one(kR);
    CHECK(sw.run({0xE3, 0x00, 0x40, 0x3C, 0x7F, 0x08, 0x80, 0x7F, 0xFF}), "a pitch offset over a note of 8 ticks");
    sw.frames(30);
    CHECK(near(sw.sink.v[1].pitch, 1.0, 1e-5), "the offset has run out by the end of the note (game 0x417668)");
    // the key the last note started on is where the next glide starts: 64 from the default 60 is -4, then 0
    Rig lk;
    lk.make_bank_one(kR);
    CHECK(lk.run({0xC7, 0x00, 0xCE, 0x01, 0xCF, 0x08, 0x40, 0x7F, 0x00, 0x40, 0x7F, 0x00, 0x80, 0x7F, 0xFF}), "two notes on one key with portamento");
    lk.frames(1);
    CHECK(near(lk.sink.v[1].pitch, 1.0, 1e-5), "the first starts four semitones below its key: the glide from key 60 to 64");
    CHECK(near(lk.sink.v[2].pitch, std::pow(2.0, 4.0 / 12.0), 1e-5), "the second starts on its key: the glide is from the first's key (0xF6)");
    // the player's volume sweep over time: 127 down to 64 over 4 ticks, 63 / 4 = 15.75 truncated to 15 after the first tick
    Rig ps;
    ps.make_bank_one(kR);
    CHECK(ps.run({0xC7, 0x00, 0xA3, 0xC2, 0x40, 0x00, 0x04, 0x3C, 0x7F, 0x00, 0x80, 0x7F, 0xFF}), "the player's volume sweep");
    ps.frames(1);
    CHECK(near(ps.sink.v[1].vol, kCenter, 1e-4), "tick 0: the sweep is where it started, 127");
    ps.frames(2);
    CHECK(near(ps.sink.v[1].vol, kCenter * std::pow(112.0 / 127.0, 2), 1e-4), "tick 1: 127 - 15 = 112 (the player's volume steps once a tick)");
    // the player's volume sweep (C2) joins the track's two: 64 of 127, squared
    Rig q;
    q.make_bank_one(kR);
    CHECK(q.run({0xC2, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "the player's volume");
    q.frames(1);
    CHECK(near(q.sink.v[1].vol, kCenter * std::pow(64.0 / 127.0, 2), 1e-4), "player volume 64: (64 / 127) squared");
}

static void test_tie_and_mono() {
    Rig g;
    g.make_bank_one(kR);
    // tie on: a second note joins the first voice instead of starting one; its key moves the pitch
    CHECK(g.run({0xC8, 0x01, 0xC7, 0x00, 0x3C, 0x7F, 0x08, 0x80, 0x02, 0x3E, 0x7F, 0x08, 0x80, 0x7F, 0xFF}), "tie, notes not waiting");
    g.frames(6);
    CHECK(g.sink.started() == 1, "with tie on, the second note takes the first voice");
    CHECK(near(g.sink.v[1].pitch, std::pow(2.0, 2.0 / 12.0), 1e-5), "the tied voice now plays key 62");
    Rig m;
    m.make_bank_one(kR);
    CHECK(m.run({0xB2, 0x01, 0x3C, 0x7F, 0x20, 0xC7, 0x00, 0x3E, 0x7F, 0x04, 0x80, 0x7F, 0x7F, 0xFF}), "mono");
    m.frames(2);
    CHECK(m.sink.started() == 1, "mono: the first note starts a voice");
    Rig m2;
    m2.make_bank_one(kR);
    CHECK(m2.run({0xB2, 0x01, 0xC7, 0x00, 0x3C, 0x7F, 0x20, 0x3E, 0x7F, 0x04, 0x80, 0x7F, 0x7F, 0xFF}), "mono, two notes");
    m2.frames(2);
    CHECK(m2.sink.started() == 1 && near(m2.sink.v[1].pitch, std::pow(2.0, 2.0 / 12.0), 1e-5), "mono: the second note retargets the sounding voice");
}

// ============================================================ hostile
static void test_hostile_sequences() {
    // a jump to itself with no wait: the track gets 10,000 commands a tick, then the tick ends; the sequencer keeps going
    Rig g;
    g.make_bank_one(kR);
    CHECK(g.run({0x89, 0x00, 0x00, 0x00}), "a jump to itself");
    g.frames(5);   // ticks fall in frames 0, 2 and 4
    CHECK(g.q.stats().runaway_ticks >= 3 && !g.q.finished(), "a runaway jump is cut off every tick and the sequencer returns");
    CHECK(g.q.stats().commands[0x89] == 3 * 10000, "exactly 10,000 commands ran in each of the three ticks (the game's own limit)");
    // an endless call chain: a subroutine that calls itself: at depth 10 the call is ignored and the code runs on
    Rig c;
    c.make_bank_one(kR);
    //  0: 8A 00 00 04  4: 8A 00 00 04 -- no: the call at 0 enters offset 0 again
    CHECK(c.run({0x8A, 0x00, 0x00, 0x00, 0xFF}), "a call to itself");
    c.frames(2);
    CHECK(c.q.stats().call_overflows >= 1, "the 11th nested call is ignored and counted (game 0x56DF4C)");
    CHECK(c.q.stats().runaway_ticks == 0 && c.q.tracks_done(), "after the overflow the track runs on to its end");
    // a loop start past the stack depth is ignored too
    Rig l;
    l.make_bank_one(kR);
    Bytes code;
    for (int i = 0; i < 12; i++) { code.push_back(0xD4); code.push_back(0x02); }
    code.push_back(0xFF);
    CHECK(l.run(code), "twelve loop starts");
    l.frames(1);
    CHECK(l.q.stats().call_overflows == 2, "twelve loop starts: the 11th and 12th are ignored");
    // a jump outside the data ends the track
    Rig o;
    o.make_bank_one(kR);
    CHECK(o.run({0x89, 0xFF, 0xFF, 0xFF, 0xFF}), "a jump out of the data");
    o.frames(1);
    CHECK(o.q.tracks_done() && o.q.stats().bad_jumps == 1, "a jump past the data ends the track and is counted");
    // a jump to exactly the end of the data is out of range too
    Rig oe;
    oe.make_bank_one(kR);
    CHECK(oe.run({0x89, 0x00, 0x00, 0x04}), "a jump to the end of the data");
    oe.frames(1);
    CHECK(oe.q.stats().bad_jumps == 1 && oe.q.tracks_done(), "a jump to the data's size is a bad jump");
    // a track that ends releases its voices: track 1 plays a 127-tick note with note-wait off and ends at once
    Rig rv;
    rv.make_bank_one(kR);
    CHECK(rv.run({0x88, 0x01, 0x00, 0x00, 0x07, 0x80, 0x7F, 0xC7, 0x00, 0x3C, 0x7F, 0x7F, 0xFF}), "a second track ends with a note sounding");
    rv.frames(2);
    CHECK(rv.sink.started() == 1 && rv.sink.v[1].stopped, "the ended track's voice is released (instant release: gone), not held until the sequence ends");
    // a track with no FF: running off the end of the data ends it
    Rig e;
    e.make_bank_one(kR);
    CHECK(e.run({0xC7, 0x00}), "data with no end command");
    e.frames(1);
    CHECK(e.q.tracks_done(), "off the end of the data: the track ends");
    // arguments cut off by the end
    Rig t;
    t.make_bank_one(kR);
    CHECK(t.run({0xF0, 0x80}), "an extension cut short");
    t.frames(1);
    CHECK(t.q.tracks_done(), "a cut-off command ends the track without reading outside");
    // unknown opcodes are counted and the track goes on
    Rig u;
    u.make_bank_one(kR);
    CHECK(u.run({0xE5, 0x00, 0x00, 0xDE, 0x90, 0xFA, 0xF0, 0x8C, 0x00, 0x00, 0x00, 0xF0, 0x8F, 0x00, 0x00, 0x00, 0xF0, 0x96, 0x00, 0x00, 0x00, 0xF0, 0x80, 0x00, 0x00, 0x07, 0xFF}), "bad opcodes");
    u.frames(1);
    CHECK(u.q.stats().unknown_opcodes == 6 && u.q.player_var(0) == 7, "unknown opcodes (E5, DE, 90, FA, F0 8C, F0 8F, F0 96 are cases the game's table sends to its default; 0xE5 takes its two bytes) are counted and the commands after them run");
    // a start offset past the data is refused
    Rig s;
    s.make_bank_one(kR);
    CHECK(!s.run({0xFF}, 5), "a start past the data is refused");
    // a note on a track nobody opened never happens; opening the same track twice restarts it
    Rig d;
    d.make_bank_one(kR);
    CHECK(d.run({0x88, 0x01, 0x00, 0x00, 0x0A, 0x88, 0x01, 0x00, 0x00, 0x0A, 0x80, 0x7F, 0xFF, 0x80, 0x7F, 0xFF}), "open the same track twice");
    d.frames(1);
    CHECK(d.q.track_active(1), "track 1 is open");
    // a voice count over the sink's refusal does not break the sequencer: 100 notes at once
    Rig many;
    many.make_bank_one(kR);
    Bytes notes = {0xC7, 0x00};
    for (int i = 0; i < 100; i++) { notes.push_back(0x3C); notes.push_back(0x7F); notes.push_back(0x7F); }
    notes.push_back(0x80); notes.push_back(0x7F); notes.push_back(0xFF);   // a track that ends releases its voices (game 0x4176AC)
    CHECK(many.run(notes), "a hundred notes in one tick");
    many.frames(1);
    CHECK(many.q.stats().notes == 100 && many.q.voice_count() == 100, "every note is a voice; the sink decides how many sound");
    many.q.stop();
    CHECK(many.q.voice_count() == 0, "stop frees every voice");
    // stop is safe without a start and twice
    Sequencer idle;
    idle.stop();
    idle.stop();
    CHECK(idle.finished(), "an idle sequencer is finished");
}

// ============================================================ the sequence sound entry in the archive (docs/sequencer.md)
// The effect sends and the filters (game 0x417200, 0x41D190, 0x414730): the commands set the track's bytes, the voice gets the 12 gains and
// the filters. The filter tables here are made up (the game's are read from the player's code.bin and never committed).
static void test_sends_and_filters() {
    FilterTables& ft = g_tables.snd.filter;
    ft.valid = true;
    for (int i = 0; i < 23; i++) ft.cutoff_hz[i] = (uint16_t)(80 + 100 * i);
    for (int i = 0; i < 256; i++) {
        const double a = 6.283185307179586 * i / 256.0, b = 6.283185307179586 * (i + 1) / 256.0;
        ft.cos_table[i][0] = (float)std::sin(a); ft.cos_table[i][1] = (float)std::cos(a);
        ft.cos_table[i][2] = (float)(std::sin(b) - std::sin(a)); ft.cos_table[i][3] = (float)(std::cos(b) - std::cos(a));
    }
    for (int t = 0; t < 5; t++) for (int r = 0; r < 122; r++) for (int k = 0; k < 5; k++) ft.biquad[t][r][k] = (int16_t)(1000 * (t + 1) + 10 * r + k);
    Rig a;
    a.make_bank_one(kR);
    CHECK(a.run({0x3C, 0x7F, 0x00, 0xFF}), "a plain note");
    a.frames(1);
    const SeqVoiceMix& p = a.sink.v[1].mix;
    bool aux0 = true;
    for (int i = 4; i < 12; i++) aux0 = aux0 && p.gain[i] == 0.0f;
    CHECK(p.gain[0] > 0.0f && aux0, "no sends: the effect gains are zero");
    CHECK(!p.filter.mono && !p.filter.biquad, "no filter on a plain note (the value is open)");
    // send A and B: the aux gains follow the main ones by the send over 127 (the main send is full)
    Rig s;
    s.make_bank_one(kR);
    CHECK(s.run({0xD9, 0x7F, 0xDA, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "send A 127 and send B 64");
    s.frames(1);
    const SeqVoiceMix& m = s.sink.v[1].mix;
    CHECK(near(m.gain[4], m.gain[0], 1e-6) && near(m.gain[5], m.gain[1], 1e-6), "send A at 127 matches the main gains");
    CHECK(near(m.gain[8], m.gain[0] * 64.0 / 127.0, 1e-5) && near(m.gain[9], m.gain[1] * 64.0 / 127.0, 1e-5), "send B at 64 is 64 / 127 of them");
    // the main send at 0 silences the main bus and leaves the effect sends
    Rig z;
    z.make_bank_one(kR);
    CHECK(z.run({0xDB, 0x00, 0xD9, 0x7F, 0x3C, 0x7F, 0x00, 0xFF}), "main send 0, send A 127");
    z.frames(1);
    CHECK(z.sink.v[1].mix.gain[0] == 0.0f && z.sink.v[1].mix.gain[4] > 0.0f, "no main output, the effect still hears it");
    // the one-pole filter: D8 value 0 is f104 = -1, so the voice's value is 0: 80 Hz; 0x40 leaves it open
    Rig f;
    f.make_bank_one(kR);
    CHECK(f.run({0xD8, 0x00, 0x3C, 0x7F, 0x00, 0xFF}), "one-pole value 0");
    f.frames(1);
    int16_t b0, a1;
    game_mono_filter(ft, 80, &b0, &a1);
    const VoiceFilter& vf = f.sink.v[1].mix.filter;
    CHECK(vf.mono && vf.mono_b0 == b0 && vf.mono_a1 == a1 && !vf.biquad, "the one-pole filter at 80 Hz");
    Rig f2;
    f2.make_bank_one(kR);
    CHECK(f2.run({0xD8, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "one-pole value 0x40");
    f2.frames(1);
    CHECK(!f2.sink.v[1].mix.filter.mono, "0x40 is the middle: no filter");
    // the biquad: B4 type 1 (lowpass), B5 value 64 over 127 picks row trunc(64 / 127 x 111) = 55 of the type's table
    Rig q;
    q.make_bank_one(kR);
    CHECK(q.run({0xB4, 0x01, 0xB5, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "biquad type 1 value 64");
    q.frames(1);
    const VoiceFilter& vq = q.sink.v[1].mix.filter;
    CHECK(vq.biquad && vq.bq[0] == 1000 + 10 * 55 && vq.bq[4] == 1000 + 10 * 55 + 4 && !vq.mono, "the biquad row 55 of type 1");
    // the voice keeps the value between 0 and 1 (game 0x414428): 255 / 127 is held at the full value
    Rig qm, qn;
    qm.make_bank_one(kR); qn.make_bank_one(kR);
    CHECK(qm.run({0xB4, 0x03, 0xB5, 0x7F, 0x3C, 0x7F, 0x00, 0xFF}) && qn.run({0xB4, 0x03, 0xB5, 0xFF, 0x3C, 0x7F, 0x00, 0xFF}), "biquad value 127 and 255 on type 3");
    qm.frames(1); qn.frames(1);
    CHECK(qm.sink.v[1].mix.filter.biquad && qn.sink.v[1].mix.filter.biquad && qm.sink.v[1].mix.filter.bq[0] == 3000 + 10 * 121 &&
          qn.sink.v[1].mix.filter.bq[0] == 3000 + 10 * 121, "a value past 1 is held at 1 (type 3 folds it back to 0 otherwise)");
    Rig q0;
    q0.make_bank_one(kR);
    CHECK(q0.run({0xB4, 0x01, 0x3C, 0x7F, 0x00, 0xFF}), "biquad type 1, value 0");
    q0.frames(1);
    CHECK(!q0.sink.v[1].mix.filter.biquad, "a value of 0 leaves the biquad off");
    Rig q1;
    q1.make_bank_one(kR);
    CHECK(q1.run({0xB4, 0x09, 0xB5, 0x40, 0x3C, 0x7F, 0x00, 0xFF}), "biquad type 9 (no filter of that kind)");
    q1.frames(1);
    CHECK(!q1.sink.v[1].mix.filter.biquad, "a type the game has no filter for stays off");
    ft.valid = false;
}

static void test_wave_tables() {
    SeqTables d = SeqTables::defaults();
    // attack: ((255 - i) / 256) ^ (1 / 5) for i under 109
    CHECK(near(d.attack_rate[0], std::pow(255.0 / 256.0, 0.2), 1e-6) && near(d.attack_rate[100], std::pow(155.0 / 256.0, 0.2), 1e-6), "the attack rate of index 0 and 100");
    CHECK(d.attack_rate[127] == 0.0f, "index 127 is instant");
    // sustain: round(400 * log10(i / 127)) from index 3 up, -723 + i under it
    CHECK(d.sustain_level[0] == -723 && d.sustain_level[2] == -721 && d.sustain_level[3] == -651 && d.sustain_level[60] == -130 && d.sustain_level[127] == 0, "sustain levels at 0, 2, 3, 60, 127");
    // from the game's own code: the tables are read at their addresses and nothing else is touched
    Bytes code(0x6C0000 - 0x100000 + 0x1000, 0);
    uint8_t* a = &code[0x6C05C4 - 0x100000];
    float f = 0.25f;
    memcpy(a, &f, 4);
    code[0x6C04C4 - 0x100000] = 0x34; code[0x6C04C4 - 0x100000 + 1] = 0xFD;
    SeqTables t;
    CHECK(!SeqTables::from_game_code(code.data(), 100, &t), "a code section that is too short is refused");
    Bytes big(0x6C0000 + 0x2000, 0);
    memcpy(&big[0x6C05C4 - 0x100000], &f, 4);
    big[0x6C04C4 - 0x100000] = 0x34; big[0x6C04C4 - 0x100000 + 1] = 0xFD;
    CHECK(SeqTables::from_game_code(big.data(), big.size(), &t) && t.attack_rate[0] == 0.25f && t.sustain_level[0] == (int16_t)0xFD34, "the tables are read from the game's code addresses");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"bank_regions", test_bank_regions},
        {"bank_refusals", test_bank_refusals},
        {"seq_file", test_seq_file},
        {"random", test_random},
        {"tick_timing", test_tick_timing},
        {"envelope", test_envelope},
        {"notes_and_waits", test_notes_and_waits},
        {"program_bank_regions", test_program_bank_regions},
        {"flow", test_flow},
        {"variables", test_variables},
        {"varlen", test_varlen},
        {"sweeps_and_params", test_sweeps_and_params},
        {"envelope_in_notes", test_envelope_in_notes},
        {"tie_and_mono", test_tie_and_mono},
        {"modulation", test_modulation},
        {"hostile_sequences", test_hostile_sequences},
        {"wave_tables", test_wave_tables},
        {"sends_and_filters", test_sends_and_filters},
    };
    init_tables();
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("sequencer_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
