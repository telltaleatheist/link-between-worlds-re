// Tests of the sound readers (src/platform/audio: ctr_wave, csar, sound_player). Every file here is made up by the builders below
// from the layouts in docs/sound.md, and every expected sample was worked out by hand from the DSP-ADPCM rule
// s = ((nibble << (11 + scale)) + 0x400 + c0*y1 + c1*y2) >> 11 (docs/audio.md), never from the readers. No game bytes, no audio
// device. Prints one line per failed check.
#include <cmath>
#include <initializer_list>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../../src/platform/audio/csar.h"
#include "../../src/platform/audio/ctr_wave.h"
#include "../../src/platform/audio/sound_player.h"
#include "../native/quiet_faults.h"
#include "../objects/game_tables_env.h"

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

typedef std::vector<uint8_t> Bytes;

struct B {
    Bytes v;
    size_t size() const { return v.size(); }
    void u8(unsigned x) { v.push_back((uint8_t)x); }
    void u16(unsigned x) { u8(x); u8(x >> 8); }
    void u32(uint32_t x) { u16(x & 0xFFFF); u16(x >> 16); }
    void ref(unsigned type, uint32_t off) { u16(type); u16(0); u32(off); }
    void str(const char* s) { while (*s) u8(*s++); }
    void pad(size_t to) { while (v.size() < to) u8(0); }
    void align(size_t a) { while (v.size() % a) u8(0); }
    void at32(size_t o, uint32_t x) { for (int i = 0; i < 4; i++) v[o + i] = (uint8_t)(x >> (8 * i)); }
    void cat(const Bytes& b) { v.insert(v.end(), b.begin(), b.end()); }
};

// ---- a DSP-ADPCM frame: header (predictor << 4 | scale) and 14 nibbles
static Bytes frame(unsigned pred, unsigned scale, const unsigned nib[14]) {
    Bytes f;
    f.push_back((uint8_t)(pred << 4 | scale));
    for (int i = 0; i < 14; i += 2) f.push_back((uint8_t)(nib[i] << 4 | nib[i + 1]));
    return f;
}
static Bytes frame_n(unsigned pred, unsigned scale, std::initializer_list<unsigned> n) {
    unsigned a[14] = {};
    int i = 0;
    for (unsigned x : n) a[i++] = x;
    return frame(pred, scale, a);
}

struct Ch {
    Bytes data;
    int16_t coefs[16] = {};
    uint16_t pred_scale = 0;
    int16_t yn1 = 0, yn2 = 0;
    uint16_t loop_pred_scale = 0;
    int16_t loop_yn1 = 0, loop_yn2 = 0;
};
static void adpcm_info(B& b, const Ch& c) {
    for (int k = 0; k < 16; k++) b.u16((uint16_t)c.coefs[k]);
    b.u16(c.pred_scale);
    b.u16((uint16_t)c.yn1);
    b.u16((uint16_t)c.yn2);
    b.u16(c.loop_pred_scale);
    b.u16((uint16_t)c.loop_yn1);
    b.u16((uint16_t)c.loop_yn2);
    b.u16(0);
}

// ---- a CWAV
static Bytes make_cwav(int enc, bool loop, uint32_t rate, uint32_t ls, uint32_t le, const std::vector<Ch>& ch) {
    const uint32_t n = (uint32_t)ch.size();
    B info;
    info.str("INFO");
    info.u32(0);
    info.u8(enc); info.u8(loop); info.u16(0);
    info.u32(rate); info.u32(ls); info.u32(le); info.u32(0);
    const size_t table = info.size();   // the channel table starts here (offsets are from it)
    info.u32(n);
    for (uint32_t c = 0; c < n; c++) info.ref(0x7100, 0);   // patched below
    std::vector<size_t> entry(n);
    for (uint32_t c = 0; c < n; c++) {
        entry[c] = info.size();
        info.at32(table + 4 + 8 * c + 4, (uint32_t)(entry[c] - table));
        info.ref(0x1F00, 0x18 + (c ? 0 : 0));   // patched below
        info.ref(0x300, 0x14);
        info.u32(0);
        if (enc == 2) adpcm_info(info, ch[c]);
        else info.pad(info.size() + 0x30);
    }
    info.at32(4, (uint32_t)info.size());
    // the data: each channel's run, 0x20-aligned start
    B data;
    data.str("DATA");
    data.u32(0);
    data.pad(0x20);
    std::vector<uint32_t> start(n);
    for (uint32_t c = 0; c < n; c++) {
        start[c] = (uint32_t)(data.size() - 8);
        data.cat(ch[c].data);
        data.align(0x20);
    }
    data.at32(4, (uint32_t)data.size());
    for (uint32_t c = 0; c < n; c++) info.at32(entry[c] + 4, start[c]);
    B f;
    f.str("CWAV"); f.u16(0xFEFF); f.u16(0x40); f.u32(0x02010000); f.u32(0); f.u16(2); f.u16(0);
    f.ref(0x7000, 0x40); f.u32((uint32_t)info.size());
    f.ref(0x7001, (uint32_t)(0x40 + info.size())); f.u32((uint32_t)data.size());
    f.pad(0x40);
    f.cat(info.v);
    f.cat(data.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- a CSTM: `blocks` holds, per block, one byte string per channel; the last is padded to `last_padded`
struct StreamSpec {
    int enc = 2; bool loop = false; uint32_t rate = 32000, ls = 0, samples = 0;
    uint32_t block_size = 0, block_samples = 0, last_size = 0, last_samples = 0, last_padded = 0;
    std::vector<std::vector<Bytes>> blocks;   // [block][channel]
    std::vector<Ch> ch;                       // adpcm info per channel
    bool seek = true, regions = false;
};
static Bytes make_cstm(const StreamSpec& s) {
    const uint32_t n = (uint32_t)s.ch.size();
    B info;
    info.str("INFO"); info.u32(0);
    info.ref(0x4100, 0x18); info.ref(0x101, 0x58); info.ref(0x101, 0x58);   // stream info; track info; channel table (patched below)
    // stream info at body+0x18 = info +0x20
    info.pad(8 + 0x18);
    info.u8(s.enc); info.u8(s.loop); info.u8(n); info.u8(0);
    info.u32(s.rate); info.u32(s.ls); info.u32(s.samples);
    info.u32((uint32_t)s.blocks.size()); info.u32(s.block_size); info.u32(s.block_samples);
    info.u32(s.last_size); info.u32(s.last_samples); info.u32(s.last_padded);
    info.u32(4); info.u32(0x3800);   // the seek entry size and interval
    info.ref(0x1F00, 0x18);          // sample data at payload + 0x18
    info.pad(8 + 0x58);
    const size_t table = info.size();
    info.u32(n);
    for (uint32_t c = 0; c < n; c++) info.ref(0x101, 0);
    std::vector<size_t> entry(n);
    for (uint32_t c = 0; c < n; c++) {
        entry[c] = info.size();
        info.at32(table + 4 + 8 * c + 4, (uint32_t)(entry[c] - (8 + 0x58)));
        info.ref(0x300, 8);
        if (s.enc == 2) adpcm_info(info, s.ch[c]);
        else info.pad(info.size() + 0x30);
    }
    // channel table offsets are from the table's own start; the stream's INFO header offsets are from the body
    for (uint32_t c = 0; c < n; c++) info.at32(table + 4 + 8 * c + 4, (uint32_t)(entry[c] - table));
    info.at32(8 + 0xC, 0);
    info.at32(8 + 0x14, (uint32_t)(table - 8));
    info.at32(4, (uint32_t)info.size());
    B seek;
    seek.str("SEEK"); seek.u32(0x20); seek.pad(0x20);
    B data;
    data.str("DATA"); data.u32(0); data.pad(0x20);
    for (size_t k = 0; k < s.blocks.size(); k++) {
        const bool last = k + 1 == s.blocks.size();
        for (uint32_t c = 0; c < n; c++) {
            Bytes b = s.blocks[k][c];
            b.resize(last ? s.last_padded : s.block_size, 0);
            data.cat(b);
        }
    }
    data.align(0x20);
    data.at32(4, (uint32_t)data.size());
    B f;
    f.str("CSTM"); f.u16(0xFEFF); f.u16(s.regions ? 0x60 : 0x40); f.u32(0x02010000); f.u32(0);
    const uint32_t nb = 2 + (s.seek ? 1 : 0) + (s.regions ? 1 : 0);
    f.u16(nb); f.u16(0);
    const uint32_t hdr = s.regions ? 0x60 : 0x40;
    uint32_t off = hdr;
    f.ref(0x4000, off); f.u32((uint32_t)info.size()); off += (uint32_t)info.size();
    if (s.seek) { f.ref(0x4001, off); f.u32((uint32_t)seek.size()); off += (uint32_t)seek.size(); }
    f.ref(0x4002, off); f.u32((uint32_t)data.size());
    if (s.regions) { f.ref(0x4003, off + (uint32_t)data.size()); f.u32(0x20); }
    f.pad(hdr);
    f.cat(info.v);
    if (s.seek) f.cat(seek.v);
    f.cat(data.v);
    if (s.regions) { f.str("REGN"); f.u32(0x20); f.pad(f.size() + 0x18); }
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- a CWAR of the given CWAVs (an empty one is left out)
static Bytes make_cwar(const std::vector<Bytes>& waves) {
    B info;
    info.str("INFO"); info.u32(0);
    info.u32((uint32_t)waves.size());
    uint32_t off = 0x18;   // offsets are from the FILE payload (block + 8); the first wave sits at block offset 0x20
    std::vector<uint32_t> at;
    for (const Bytes& w : waves) {
        if (w.empty()) { info.u16(0); info.u16(0); info.u32(0xFFFFFFFFu); info.u32(0); continue; }
        info.ref(0x1F00, off); info.u32((uint32_t)w.size());
        at.push_back(off);
        off += (uint32_t)((w.size() + 0x1F) & ~0x1Fu);
    }
    info.at32(4, (uint32_t)info.size());
    B data;
    data.str("FILE"); data.u32(0); data.pad(0x20);
    for (const Bytes& w : waves) { if (w.empty()) continue; data.cat(w); data.align(0x20); }
    data.at32(4, (uint32_t)data.size());
    B f;
    f.str("CWAR"); f.u16(0xFEFF); f.u16(0x40); f.u32(0x01000000); f.u32(0); f.u16(2); f.u16(0);
    f.ref(0x6800, 0x40); f.u32((uint32_t)info.size());
    f.ref(0x6801, (uint32_t)(0x40 + info.size())); f.u32((uint32_t)data.size());
    f.pad(0x40);
    f.cat(info.v);
    f.cat(data.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- a CWSD: a wave id table of (archive item id, wave index) and wave sound entries, each choosing a row, with a pitch and a pan
struct WsdSpec { uint32_t row; float pitch; uint8_t pan; };
static Bytes make_cwsd(const std::vector<std::pair<uint32_t, uint32_t>>& ids, const std::vector<WsdSpec>& entries) {
    B info;
    info.str("INFO"); info.u32(0);
    info.ref(0x100, 0x10); info.ref(0x101, 0);   // patched below
    info.u32((uint32_t)ids.size());
    for (auto& p : ids) { info.u32(p.first); info.u32(p.second); }
    const size_t table = info.size();
    info.at32(8 + 12, (uint32_t)(table - 8));
    info.u32((uint32_t)entries.size());
    std::vector<size_t> pos;
    for (size_t i = 0; i < entries.size(); i++) info.ref(0x4900, 0);
    for (size_t i = 0; i < entries.size(); i++) {
        const size_t q = info.size();
        info.at32(table + 4 + 8 * i + 4, (uint32_t)(q - table));
        info.pad(q + 0x20);
        uint32_t pb;
        memcpy(&pb, &entries[i].pitch, 4);
        info.u32(pb);
        info.u8(entries[i].pan); info.u8(0); info.u8(0); info.u8(0);
        info.pad(q + 0x78);
        info.u32(1);
        info.ref(0x4902, 0xC);
        info.u32(entries[i].row);
        info.pad(q + 0x8C);
    }
    info.at32(4, (uint32_t)info.size());
    B f;
    f.str("CWSD"); f.u16(0xFEFF); f.u16(0x20); f.u32(0x01000100); f.u32(0); f.u16(1); f.u16(0);
    f.ref(0x6800, 0x20); f.u32((uint32_t)info.size());
    f.pad(0x20);
    f.cat(info.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- a CGRP holding files {id, bytes}
static Bytes make_cgrp(const std::vector<std::pair<uint32_t, Bytes>>& files) {
    B info;
    info.str("INFO"); info.u32(0);
    info.u32((uint32_t)files.size());
    for (size_t i = 0; i < files.size(); i++) info.ref(0x7900, 0);
    uint32_t off = 0x18;
    for (size_t i = 0; i < files.size(); i++) {
        info.at32(8 + 4 + 8 * i + 4, (uint32_t)(info.size() - 8));
        info.u32(files[i].first); info.ref(0x1F00, off); info.u32((uint32_t)files[i].second.size());
        off += (uint32_t)((files[i].second.size() + 0x1F) & ~0x1Fu);
    }
    info.at32(4, (uint32_t)info.size());
    B data;
    data.str("FILE"); data.u32(0); data.pad(0x20);
    for (auto& p : files) { data.cat(p.second); data.align(0x20); }
    data.at32(4, (uint32_t)data.size());
    B f;
    f.str("CGRP"); f.u16(0xFEFF); f.u16(0x40); f.u32(0x01010000); f.u32(0); f.u16(2); f.u16(0);
    f.ref(0x7800, 0x40); f.u32((uint32_t)info.size());
    f.ref(0x7801, (uint32_t)(0x40 + info.size())); f.u32((uint32_t)data.size());
    f.pad(0x40);
    f.cat(info.v);
    f.cat(data.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- a CSAR. Sounds: 0 a stream, 1 a wave sound, 2 a sequence. Files: 0 the stream (external), 1 the CWAR, 2 the CGRP holding the
// CWSD (file 3, stored only in the group), 4 a bank file. Items are named in the lookup.
struct TrackSpec {
    uint8_t volume = 127, pan = 64, span = 0, send_main = 127, send_a = 0, send_b = 0, lpf = 64, bq_type = 0, bq_value = 0;
    std::vector<uint8_t> channels;
};
struct CsarSpec {
    std::vector<TrackSpec> stream_tracks;   // the stream sound's tracks (docs/sound.md); none leaves the detail empty
    uint8_t stream_send_main = 127, stream_send_a = 0, stream_send_b = 0;   // the stream sound's own sends
    Bytes cwar, cwsd, cgrp, bank, cseq;
    uint32_t seq_mask = 1;
    uint8_t seq_prio = 10;
    std::string stream_path = "stream/test.bcstm";
    bool nonstd_name = false;
};
static Bytes make_csar(const CsarSpec& s) {
    // names: strings 0..: sound 0, 1, 2, then a group, a bank, a wave archive
    const char* names[] = {"SE_STREAM", "SE_WAVE", "SE_SEQ", "GRP_ONE", "BNK_ONE", "WAR_ONE"};
    const uint32_t ids[] = {0x01000000, 0x01000001, 0x01000002, 0x06000000, 0x03000000, 0x05000000};
    B strg;
    strg.str("STRG"); strg.u32(0);
    strg.ref(0x2400, 0x10); strg.ref(0x2401, 0);
    // the string table
    std::vector<size_t> sa;
    const size_t st = strg.size();
    strg.u32(6);
    for (int i = 0; i < 6; i++) strg.ref(0x1F01, 0), strg.u32(0);
    for (int i = 0; i < 6; i++) {
        const size_t o = strg.size();
        strg.at32(st + 4 + 12 * i + 4, (uint32_t)(o - st));
        strg.at32(st + 4 + 12 * i + 8, (uint32_t)strlen(names[i]) + 1);
        strg.str(names[i]); strg.u8(0);
    }
    strg.align(4);
    const size_t lk = strg.size();
    strg.at32(8 + 8 + 4, (uint32_t)(lk - 8));
    strg.u32(0); strg.u32(6);
    for (int i = 0; i < 6; i++) { strg.u16(1); strg.u16(0xFFFF); strg.u32(0xFFFFFFFFu); strg.u32(0xFFFFFFFFu); strg.u32(i); strg.u32(ids[i]); }
    strg.at32(4, (uint32_t)strg.size());

    // the file data (FILE block payload)
    B fdata;
    fdata.pad(0x18);
    auto place = [&](const Bytes& b) { const uint32_t o = (uint32_t)fdata.size(); fdata.cat(b); fdata.align(0x20); return std::make_pair(o, (uint32_t)b.size()); };
    const auto war = place(s.cwar), grp = place(s.cgrp), bnk = place(s.bank), seq = place(s.cseq);

    B info;
    info.str("INFO"); info.u32(0);
    const uint16_t types[8] = {0x2100, 0x2101, 0x2102, 0x2103, 0x2104, 0x2105, 0x2106, 0x220B};
    for (int k = 0; k < 8; k++) info.ref(types[k], 0);
    auto table_begin = [&](int k) { info.align(4); info.at32(8 + 8 * k + 4, (uint32_t)(info.size() - 8)); return info.size(); };
    auto entry = [&](size_t table, size_t i) { info.at32(table + 4 + 8 * i + 4, (uint32_t)(info.size() - table)); };
    // sounds
    {
        const size_t t = table_begin(0);
        info.u32(3);
        for (int i = 0; i < 3; i++) info.ref(0x2200, 0);
        const uint32_t file[3] = {0, 3, 5}, vol[3] = {90, 100, 40}, kind[3] = {0x2201, 0x2202, 0x2203}, det[3] = {0, 1, 0};
        for (int i = 0; i < 3; i++) {
            entry(t, i);
            const size_t q = info.size();
            info.u32(file[i]); info.u32(0x04000000u | (uint32_t)i); info.u32(vol[i]); info.ref(kind[i], 0x40);
            info.u32(0xC0020107u); info.u32(i);
            info.pad(q + 0x40);
            if (i == 2) {   // a sequence sound's detail (docs/sequencer.md): bank table, track mask, constant, start, priority, release flag
                info.ref(0x100, 0x18); info.u32(s.seq_mask); info.u32(3); info.u32(0); info.u8(s.seq_prio); info.u8(0); info.u16(0);
                info.u32(1); info.u32(0x03000000);
                continue;
            }
            if (i == 0 && !s.stream_tracks.empty()) {   // a stream sound's detail: the track count at +0x20, a reference to each track's entry
                const size_t at = info.size();
                info.u16(0xF); info.u16(4); info.u32(0x101);
                info.pad(at + 0x10);
                info.u16(0x220F); info.u16(0); info.u32(0);   // the sound's own sends: patched below
                info.pad(at + 0x20);
                info.u32((uint32_t)s.stream_tracks.size());
                const size_t refs = info.size();
                for (size_t k = 0; k < s.stream_tracks.size(); k++) info.ref(0x220E, 0);
                for (size_t k = 0; k < s.stream_tracks.size(); k++) {
                    const TrackSpec& t = s.stream_tracks[k];
                    const size_t ti = info.size();
                    info.at32(refs + 8 * k + 4, (uint32_t)(ti - (at + 0x20)));
                    info.u8(t.volume); info.u8(t.pan); info.u8(t.span); info.u8(1);
                    info.ref(0x100, 0x18);   // the channel numbers: a count and bytes at +0x18
                    info.ref(0x220F, 0x20);  // the sends at +0x20: main, A, B
                    info.u8(t.lpf); info.u8(t.bq_type); info.u8(t.bq_value); info.u8(0);   // +0x14: the one-pole value, the biquad's type and value
                    info.pad(ti + 0x18);
                    info.u32((uint32_t)t.channels.size());
                    for (uint8_t ch : t.channels) info.u8(ch);
                    info.pad(ti + 0x20);
                    info.u8(t.send_main); info.u8(t.send_a); info.u8(t.send_b); info.u8(0);
                }
                info.at32(at + 0x14, (uint32_t)(info.size() - at));
                info.u8(s.stream_send_main); info.u8(s.stream_send_a); info.u8(s.stream_send_b); info.u8(0);
                continue;
            }
            info.u32(det[i]);
            info.pad(q + 0x50);
        }
    }
    // banks, players, wave archives, sound groups, groups
    auto item_table = [&](int k, uint16_t type, uint32_t count, const std::vector<uint32_t>& first) {
        const size_t t = table_begin(k);
        info.u32(count);
        for (uint32_t i = 0; i < count; i++) info.ref(type, 0);
        for (uint32_t i = 0; i < count; i++) { entry(t, i); info.u32(first[i]); info.u32(0); info.u32(0); }
    };
    item_table(1, 0x2206, 1, {4});
    item_table(2, 0x2209, 2, {3, 3});
    item_table(3, 0x2207, 1, {1});
    item_table(4, 0x2204, 1, {0xFFFFFFFFu});
    item_table(5, 0x2208, 1, {2});
    // files
    {
        const size_t t = table_begin(6);
        info.u32(6);
        for (int i = 0; i < 6; i++) info.ref(0x220A, 0);
        entry(t, 0);   // 0: external stream
        { const size_t q = info.size(); info.ref(0x220D, 0xC); info.u32(0); info.str(s.stream_path.c_str()); info.u8(0); info.align(4); (void)q; }
        entry(t, 1);   // 1: the wave archive, in the archive
        info.ref(0x220C, 0xC); info.u32(0); info.u32(0); info.u32(war.first); info.u32(war.second);
        entry(t, 2);   // 2: the group, in the archive
        info.ref(0x220C, 0xC); info.u32(0); info.u32(0); info.u32(grp.first); info.u32(grp.second);
        entry(t, 3);   // 3: the CWSD, only in the group
        info.u16(0); info.u16(0); info.u32(0xFFFFFFFFu); info.u32(0);
        entry(t, 4);   // 4: the bank
        info.ref(0x220C, 0xC); info.u32(0); info.u32(0); info.u32(bnk.first); info.u32(bnk.second);
        entry(t, 5);   // 5: the sequence
        info.ref(0x220C, 0xC); info.u32(0); info.u32(0); info.u32(seq.first); info.u32(seq.second);
    }
    info.align(4);
    info.at32(4, (uint32_t)info.size());
    // fix the table references for wave archive -> file 1, group -> file 2 (set as first words above)

    B fb;
    fb.str("FILE"); fb.u32(0); fb.pad(8);
    fb.cat(fdata.v);
    fb.at32(4, (uint32_t)fb.size());
    B f;
    f.str("CSAR"); f.u16(0xFEFF); f.u16(0x40); f.u32(0x02030000); f.u32(0); f.u16(3); f.u16(0);
    uint32_t off = 0x40;
    f.ref(0x2000, off); f.u32((uint32_t)strg.size()); off += (uint32_t)strg.size();
    f.ref(0x2001, off); f.u32((uint32_t)info.size()); off += (uint32_t)info.size();
    f.ref(0x2002, off); f.u32((uint32_t)fb.size());
    f.pad(0x40);
    f.cat(strg.v); f.cat(info.v); f.cat(fb.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---- samples helpers
static Ch pcm16_ch(std::initializer_list<int> s) {
    Ch c;
    for (int x : s) { c.data.push_back((uint8_t)x); c.data.push_back((uint8_t)(x >> 8)); }
    return c;
}
static Ch pcm8_ch(std::initializer_list<int> s) {
    Ch c;
    for (int x : s) c.data.push_back((uint8_t)x);
    return c;
}
static Ch adpcm_ch(const Bytes& frames) {
    Ch c;
    c.data = frames;
    return c;
}
static Bytes join(std::initializer_list<Bytes> l) { Bytes r; for (const Bytes& b : l) r.insert(r.end(), b.begin(), b.end()); return r; }

static bool same(const std::vector<int16_t>& a, std::initializer_list<int> e) {
    if (a.size() != e.size()) return false;
    size_t i = 0;
    for (int x : e) if (a[i++] != x) return false;
    return true;
}

// ---------------------------------------------------------------------------------------------------------------- CWAV
static void test_cwav_pcm() {
    WaveInfo w;
    std::vector<int16_t> o;
    Bytes f = make_cwav(1, false, 22050, 0, 3, {pcm16_ch({100, -200, 300})});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok, "a PCM16 CWAV reads");
    CHECK(w.encoding == WaveEncoding::Pcm16 && w.channels == 1 && w.sample_rate == 22050 && w.sample_count == 3 && !w.loop && !w.stream, "its fields");
    CHECK(wave_decode_channel(w, f.data(), f.size(), 0, &o) && same(o, {100, -200, 300}), "PCM16 samples are the stored ones");
    f = make_cwav(0, false, 32000, 0, 3, {pcm8_ch({1, -2, 127})});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok && wave_decode_channel(w, f.data(), f.size(), 0, &o) && same(o, {256, -512, 32512}), "PCM8 is scaled by 256, as the DSP does");
    f = make_cwav(1, false, 32000, 0, 2, {pcm16_ch({5, 6}), pcm16_ch({-5, -6})});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.channels == 2, "two channels");
    CHECK(wave_decode_channel(w, f.data(), f.size(), 1, &o) && same(o, {-5, -6}), "the second channel's own run");
    CHECK(!wave_decode_channel(w, f.data(), f.size(), 2, &o) && o.empty(), "a channel past the count is refused");
}

static void test_cwav_adpcm() {
    WaveInfo w;
    std::vector<int16_t> o;
    // coefficients all zero, predictor 0: s = ((n << (11 + scale)) + 0x400) >> 11 = n << scale for a signed nibble n
    Ch c = adpcm_ch(join({frame_n(0, 0, {1, 2, 3, 0xF, 0xE, 7, 8}), frame_n(0, 2, {1, 0xF})}));   // 8 is -8; F is -1; E is -2
    Bytes f = make_cwav(2, false, 32000, 0, 16, {c});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.encoding == WaveEncoding::DspAdpcm, "an ADPCM CWAV reads");
    CHECK(wave_decode_channel(w, f.data(), f.size(), 0, &o), "decodes");
    CHECK(same(o, {1, 2, 3, -1, -2, 7, -8, 0, 0, 0, 0, 0, 0, 0, 4, -4}), "frame one n, frame two n << 2 (hand-worked)");
    // predictor 1 with c[2] = 2048 (a coefficient of 1.0 on y1), c[3] = 0: s = (n << scale) + y1, starting from yn1 = 10
    Ch d = adpcm_ch(frame_n(1, 0, {1, 1, 1, 0xF}));
    d.coefs[2] = 2048;
    d.yn1 = 10;
    f = make_cwav(2, false, 32000, 0, 4, {d});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok && wave_decode_channel(w, f.data(), f.size(), 0, &o) && same(o, {11, 12, 13, 12}), "the history is the stored yn1 and carries on");
    // y2: c[3] = 2048 adds the sample before the last
    Ch e = adpcm_ch(frame_n(1, 0, {0, 0, 0, 0}));
    e.coefs[3] = 2048;
    e.yn1 = 7;
    e.yn2 = 9;
    f = make_cwav(2, false, 32000, 0, 4, {e});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok && wave_decode_channel(w, f.data(), f.size(), 0, &o) && same(o, {9, 7, 9, 7}), "y2 is used: 9, then 7 (the old y1), then 9, then 7");
    // loop info
    Ch g = adpcm_ch(join({frame_n(0, 0, {1}), frame_n(0, 0, {2})}));
    g.loop_yn1 = 3;
    g.loop_yn2 = 4;
    g.loop_pred_scale = 0x10;
    f = make_cwav(2, true, 32000, 14, 28, {g});
    CHECK(cwav_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.loop && w.loop_start == 14 && w.sample_count == 28 && w.adpcm[0].loop_yn1 == 3 && w.adpcm[0].loop_yn2 == 4 && w.adpcm[0].loop_pred_scale == 0x10, "loop start, end and loop history");
    std::vector<uint8_t> raw;
    CHECK(wave_channel_bytes(w, f.data(), f.size(), 0, 14, &raw) && raw.size() == 8 && raw[0] == 0 && raw[1] == 0x20, "bytes from the loop start are the second frame");
    CHECK(!wave_channel_bytes(w, f.data(), f.size(), 0, 7, &raw) && raw.empty(), "a start inside an ADPCM frame is refused");
}

static void test_cwav_refusals() {
    WaveInfo w;
    Bytes f = make_cwav(1, false, 32000, 0, 2, {pcm16_ch({1, 2})});
    Bytes g = f;
    g[0] = 'X';
    CHECK(cwav_read(g.data(), g.size(), &w) == WaveStatus::BadMagic && w.channels == 0, "a wrong magic");
    g = f; g[4] = 0xFE; g[5] = 0xFF;
    CHECK(cwav_read(g.data(), g.size(), &w) == WaveStatus::BadBom, "a big-endian mark");
    g = f; g.resize(0x30);
    CHECK(cwav_read(g.data(), g.size(), &w) != WaveStatus::Ok, "truncated");
    g = f;
    g.at(0x40 + 8) = 9;   // encoding 9
    CHECK(cwav_read(g.data(), g.size(), &w) == WaveStatus::BadInfo, "an unknown encoding");
    g = f;
    for (int i = 0; i < 4; i++) g.at(0x40 + 8 + 0xC + i) = 0xFF;   // 4 billion samples
    CHECK(cwav_read(g.data(), g.size(), &w) == WaveStatus::TooBig && w.sample_count == 0, "a sample count past the cap");
    g = f;
    for (int i = 0; i < 4; i++) g.at(0x40 + 8 + 0x14 + i) = i == 0 ? 9 : 0;   // nine channels
    CHECK(cwav_read(g.data(), g.size(), &w) == WaveStatus::UnsupportedChannels, "nine channels");
    g = f;
    g.at(0x40 + 8 + 0xC) = 0xFF;   // 255 samples: more than the data holds
    CHECK(cwav_read(g.data(), g.size(), &w) != WaveStatus::Ok, "more samples than bytes");
}

// ---------------------------------------------------------------------------------------------------------------- CSTM
static StreamSpec stereo_adpcm() {
    StreamSpec s;
    s.enc = 2; s.rate = 32728; s.block_size = 16; s.block_samples = 28; s.last_size = 7; s.last_samples = 10; s.last_padded = 16;   // the stored last size can stop mid-frame, as the real files' do
    s.samples = 28 + 10;
    // block 0: both channels two frames; block 1: one frame, 10 samples used
    s.blocks.push_back({join({frame_n(0, 0, {1, 2, 3}), frame_n(0, 0, {4, 5, 6})}), join({frame_n(0, 1, {1, 1}), frame_n(0, 1, {2, 2})})});
    s.blocks.push_back({frame_n(0, 0, {7, 7, 7, 7, 7, 7, 7, 7, 7, 7}), frame_n(0, 0, {0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF, 0xF})});
    s.ch.resize(2);
    return s;
}

static void test_cstm_blocks() {
    WaveInfo w;
    std::vector<int16_t> o;
    StreamSpec s = stereo_adpcm();
    Bytes f = make_cstm(s);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.stream, "a CSTM reads");
    CHECK(w.channels == 2 && w.sample_rate == 32728 && w.sample_count == 38 && w.block_count == 2 && w.block_size == 16 && w.last_block_padded == 16 && !w.loop, "its fields");
    CHECK(w.has_seek && !w.has_regions && w.seek_entry_bytes == 4 && w.seek_interval == 0x3800, "the seek block is noticed, regions are not");
    CHECK(wave_decode_channel(w, f.data(), f.size(), 0, &o) && o.size() == 38, "channel 0 decodes to the sample count");
    CHECK(o[0] == 1 && o[1] == 2 && o[2] == 3 && o[14] == 4 && o[15] == 5 && o[16] == 6 && o[28] == 7 && o[37] == 7, "channel 0: frame by frame across the block seam (hand-worked)");
    CHECK(wave_decode_channel(w, f.data(), f.size(), 1, &o) && o[0] == 2 && o[1] == 2 && o[14] == 4 && o[15] == 4 && o[28] == -1 && o[37] == -1, "channel 1 is its own run: scale 1 doubles, F is -1");
    std::vector<uint8_t> raw;
    CHECK(wave_channel_bytes(w, f.data(), f.size(), 1, 28, &raw) && raw.size() == 8, "from the second block: its last frame, padding dropped");
    s.regions = true;
    f = make_cstm(s);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.has_regions, "a region block is noticed");
    s.seek = false; s.regions = false;
    f = make_cstm(s);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && !w.has_seek, "no seek block");
}

static void test_cstm_loop_and_pcm() {
    WaveInfo w;
    std::vector<int16_t> o;
    StreamSpec s = stereo_adpcm();
    s.loop = true; s.ls = 28;
    s.ch[0].loop_pred_scale = 0x30; s.ch[0].loop_yn1 = -5; s.ch[0].loop_yn2 = 6;
    Bytes f = make_cstm(s);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.loop && w.loop_start == 28 && w.adpcm[0].loop_pred_scale == 0x30 && w.adpcm[0].loop_yn1 == -5 && w.adpcm[0].loop_yn2 == 6, "loop start and the loop context");
    // a loop start past the end is held at the end
    s.ls = 99;
    f = make_cstm(s);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.loop_start == 38, "a loop start past the end is clamped");
    // PCM16 stereo stream, one block of 3 samples
    StreamSpec p;
    p.enc = 1; p.rate = 32000; p.block_size = 6; p.block_samples = 3; p.last_size = 6; p.last_samples = 3; p.last_padded = 8; p.samples = 3;
    p.blocks.push_back({Bytes{10, 0, 0xF6, 0xFF, 20, 0}, Bytes{1, 1, 2, 1, 3, 1}});
    p.ch.resize(2);
    f = make_cstm(p);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && wave_decode_channel(w, f.data(), f.size(), 0, &o) && same(o, {10, -10, 20}), "PCM16 stream channel 0");
    CHECK(wave_decode_channel(w, f.data(), f.size(), 1, &o) && same(o, {257, 258, 259}), "PCM16 stream channel 1");
    p.enc = 3;
    f = make_cstm(p);
    CHECK(cstm_read(f.data(), f.size(), &w) == WaveStatus::Ok && w.encoding == WaveEncoding::ImaAdpcm && !wave_decode_channel(w, f.data(), f.size(), 0, &o) && o.empty(), "IMA-ADPCM is read but not decoded");
}

static void test_cstm_refusals() {
    WaveInfo w;
    StreamSpec s = stereo_adpcm();
    Bytes f = make_cstm(s);
    Bytes g = f;
    g[0] = 'X';
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::BadMagic, "a wrong magic");
    g = f;
    g.resize(g.size() - 20);
    CHECK(cstm_read(g.data(), g.size(), &w) != WaveStatus::Ok && w.channels == 0, "data cut short");
    // zero channels, nine channels, a block count of 0 and of 4 million
    const size_t si = 0x40 + 8 + 0x18;
    g = f; g[si + 2] = 0;
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::UnsupportedChannels, "no channels");
    g = f; g[si + 2] = 9;
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::UnsupportedChannels, "nine channels");
    g = f; g[si + 0x10] = 0; g[si + 0x11] = 0;
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::TooBig, "no blocks");
    g = f; g.at(si + 0x13) = 0x7F;
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::TooBig, "an absurd block count");
    g = f; g.at(si + 0x14) = 0; g.at(si + 0x15) = 0;
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::BadInfo, "a zero block size");
    g = f; g.at(si + 0x34) = 0xFF; g.at(si + 0x35) = 0xFF; g.at(si + 0x36) = 0xFF; g.at(si + 0x37) = 0xFF;
    CHECK(cstm_read(g.data(), g.size(), &w) == WaveStatus::Truncated, "a sample data offset that wraps");
}

// ---------------------------------------------------------------------------------------------------------------- CWAR
static void test_cwar() {
    Bytes a = make_cwav(1, false, 32000, 0, 2, {pcm16_ch({1, 2})});
    Bytes b = make_cwav(1, false, 22050, 0, 1, {pcm16_ch({9})});
    Bytes f = make_cwar({a, Bytes(), b});
    std::vector<CwarWave> v;
    CHECK(cwar_read(f.data(), f.size(), &v) == WaveStatus::Ok && v.size() == 3, "a three-entry archive reads");
    CHECK(v[0].size == a.size() && v[1].size == 0 && v[2].size == b.size(), "sizes, and the empty entry has none");
    WaveInfo w;
    CHECK(cwav_read(f.data() + v[2].offset, (size_t)v[2].size, &w) == WaveStatus::Ok && w.sample_rate == 22050 && w.sample_count == 1, "the third wave reads from its slice");
    CHECK(cwav_read(f.data() + v[0].offset, (size_t)v[0].size, &w) == WaveStatus::Ok && w.sample_rate == 32000, "and the first");
    Bytes g = f;
    g[0] = 'X';
    CHECK(cwar_read(g.data(), g.size(), &v) == WaveStatus::BadMagic && v.empty(), "a wrong magic");
    g = f;
    g.at(0x40 + 8) = 0xFF; g.at(0x40 + 9) = 0xFF; g.at(0x40 + 10) = 0xFF; g.at(0x40 + 11) = 0x7F;
    CHECK(cwar_read(g.data(), g.size(), &v) == WaveStatus::BadInfo, "an absurd wave count");
    g = f;
    g.at(0x40 + 8 + 4 + 8) = 0xFF; g.at(0x40 + 8 + 4 + 9) = 0xFF; g.at(0x40 + 8 + 4 + 10) = 0xFF;
    CHECK(cwar_read(g.data(), g.size(), &v) == WaveStatus::Truncated, "a wave that runs past the file");
}

// A one-program bank: key 60 of every velocity plays wave row 0 = wave 1 of wave archive 0, region fields: root key only
static Bytes mini_bank() {
    B p;   // the INFO payload
    p.ref(0x100, 0x10); p.ref(0x101, 0x20);
    p.u32(1); p.u32(0x05000000); p.u32(1); p.pad(0x20);   // the wave table
    p.u32(1); p.ref(0x5900, 0x0C);                          // the program table: one instrument, 12 bytes on
    p.ref(0x6000, 8); p.ref(0x5901, 8);                     // the key selector (direct), whose child is the velocity selector
    p.ref(0x6000, 8); p.ref(0x5901, 8);                     // ... direct again, whose child is the region
    p.u32(0); p.u32(1); p.u32(60);                          // the region: wave row 0, mask 1, root key 60
    B f;
    f.str("CBNK"); f.u16(0xFEFF); f.u16(0x20); f.u32(0x01000000); f.u32(0); f.u16(1); f.u16(0);
    f.ref(0x5800, 0x20); f.u32((uint32_t)(8 + p.size()));
    f.pad(0x20);
    f.str("INFO"); f.u32((uint32_t)(8 + p.size()));
    f.cat(p.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}
// A sequence of one note (key 60, velocity 127, 48 ticks long) then the end of the track, after overriding the envelope to its
// instant settings (attack, decay, sustain and release 127 = 0xD0..0xD3), since a region with no envelope field has the slow default.
static Bytes mini_cseq(const Bytes& pre = Bytes(), const Bytes& post = Bytes()) {
    B d;
    d.str("DATA"); d.u32((uint32_t)(8 + pre.size() + 12 + post.size()));
    d.cat(pre);
    for (int c = 0xD0; c <= 0xD3; c++) { d.u8(c); d.u8(0x7F); }
    d.u8(0x3C); d.u8(0x7F); d.u8(0x30); d.u8(0xFF);
    d.cat(post);
    B f;
    f.str("CSEQ"); f.u16(0xFEFF); f.u16(0x40); f.u32(0x01000000); f.u32(0); f.u16(1); f.u16(0);
    f.ref(0x5000, 0x40); f.u32((uint32_t)d.size());
    f.pad(0x40);
    f.cat(d.v);
    f.at32(0xC, (uint32_t)f.size());
    return f.v;
}

// ---------------------------------------------------------------------------------------------------------------- CSAR
struct Rig {
    Bytes wave_a, wave_b, cwar, cwsd, cgrp, bank, csar;
    explicit Rig(const Bytes& pre = Bytes(), const Bytes& post = Bytes(), uint32_t mask = 1, uint8_t prio = 10, const std::vector<TrackSpec>& tracks = {}, const uint8_t* sends = nullptr) {
        wave_a = make_cwav(1, false, 32000, 0, 2, {pcm16_ch({11, 12})});
        wave_b = make_cwav(1, true, 32000, 1, 3, {pcm16_ch({21, 22, 23})});
        cwar = make_cwar({wave_a, wave_b});
        // the wave id table: row 0 is wave 1 of wave archive 0, row 1 is wave 0 of it; wave sound entry 1 uses row 0
        cwsd = make_cwsd({{0x05000000, 1}, {0x05000000, 0}}, {{1, 1.0f, 64}, {0, 1.5f, 80}});
        cgrp = make_cgrp({{3, cwsd}});
        bank = mini_bank();
        CsarSpec s;
        s.cwar = cwar; s.cwsd = cwsd; s.cgrp = cgrp; s.bank = bank; s.cseq = mini_cseq(pre, post); s.seq_mask = mask; s.seq_prio = prio; s.stream_tracks = tracks;
        if (sends) { s.stream_send_main = sends[0]; s.stream_send_a = sends[1]; s.stream_send_b = sends[2]; }
        csar = make_csar(s);
    }
};

static void test_csar_tables() {
    Rig r;
    Csar c;
    CHECK(c.parse(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "the made-up archive parses");
    CHECK(c.string_count() == 6 && c.sounds().size() == 3 && c.banks().size() == 1 && c.wave_archives().size() == 1 && c.groups().size() == 1 && c.sound_groups().size() == 1 && c.player_count() == 2 && c.files().size() == 6, "every table has its entries");
    CHECK(c.sounds()[0].kind == SoundKind::Stream && c.sounds()[1].kind == SoundKind::Wave && c.sounds()[2].kind == SoundKind::Sequence, "kinds from the detail reference");
    CHECK(c.sounds()[0].volume == 90 && c.sounds()[1].volume == 100 && c.sounds()[2].volume == 40, "volumes");
    CHECK(c.sounds()[1].file_id == 3 && c.sounds()[1].player_id == 0x04000001 && c.sounds()[1].flags == 0xC0020107u && c.sounds()[1].detail == 1, "a wave sound: its file, player, flags and entry index");
    CHECK(c.find("SE_WAVE") == 0x01000001 && c.find("GRP_ONE") == 0x06000000 && c.find("BNK_ONE") == 0x03000000 && c.find("nothing") == 0xFFFFFFFFu, "names find their item ids");
    CHECK(c.sound_name(0) == "SE_STREAM" && c.sound_name(2) == "SE_SEQ" && c.sound_name(9).empty(), "a sound's name");
    CHECK(c.files()[0].kind == CsarFile::External && c.files()[0].path == "stream/test.bcstm", "an external file's path");
    CHECK(c.files()[1].kind == CsarFile::Internal && c.files()[3].kind == CsarFile::InGroup, "an internal file and one held by a group");
    CsarFileView v;
    CHECK(c.file_view(1, &v) && v.size == r.cwar.size() && memcmp(v.data, "CWAR", 4) == 0, "an internal file is a slice of the archive");
    CHECK(c.file_view(3, &v) && v.size == r.cwsd.size() && memcmp(v.data, "CWSD", 4) == 0 && c.group_files_found() == 1, "a group-held file is found inside its group");
    CHECK(!c.file_view(0, &v) && !c.file_view(99, &v) && v.data == nullptr, "an external file and a missing id are not views");
    CHECK(c.banks()[0].file_id == 4 && c.wave_archives()[0].file_id == 1 && c.groups()[0].file_id == 2, "the files of the banks, wave archives and groups");
}

static void test_wave_sound_resolution() {
    Rig r;
    Csar c;
    CsarFileView v;
    CsarWaveRef ref;
    CHECK(c.parse(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "parses");
    // the sound's entry 1 is {row 0, pitch 1.5, pan 80}; row 0 of the id table is wave 1 of wave archive 0
    CHECK(c.resolve_wave(c.sounds()[1], &ref) && ref.archive_index == 0 && ref.wave_index == 1 && ref.pitch == 1.5f && ref.pan == 80, "the sound resolves to wave 1 with its pitch and pan");
    CsarSound s = c.sounds()[1];
    s.detail = 0;
    CHECK(c.resolve_wave(s, &ref) && ref.wave_index == 0 && ref.pitch == 1.0f && ref.pan == 64, "entry 0 uses row 1 (wave 0)");
    WaveInfo w;
    CHECK(c.wave_view(ref, &v) && cwav_read(v.data, v.size, &w) == WaveStatus::Ok && w.sample_count == 2 && !w.loop, "wave 0 of the archive is the first made-up wave");
    s.detail = 1;
    CHECK(c.resolve_wave(s, &ref) && ref.archive_index == 0 && ref.wave_index == 1, "entry 1 uses row 0 (wave 1)");
    CHECK(c.wave_view(ref, &v) && cwav_read(v.data, v.size, &w) == WaveStatus::Ok && w.sample_count == 3 && w.loop && w.loop_start == 1, "wave 1 is the looping one");
    s.detail = 2;
    CHECK(!c.resolve_wave(s, &ref), "an entry past the table does not resolve");
    CHECK(!c.resolve_wave(c.sounds()[0], &ref), "a stream is not a wave sound");
    ref.wave_index = 5;
    CHECK(!c.wave_view(ref, &v) && v.data == nullptr, "a wave past the archive");
    ref.wave_index = 0; ref.archive_index = 3;
    CHECK(!c.wave_view(ref, &v), "an archive past the table");
    // the CWSD alone
    CwsdWave cw;
    CHECK(cwsd_entry_count(r.cwsd.data(), r.cwsd.size()) == 2 && cwsd_read_entry(r.cwsd.data(), r.cwsd.size(), 1, &cw) && cw.archive_item == 0x05000000 && cw.wave_index == 1 && cw.pan == 80 && cw.pitch == 1.5f, "the wave sound file");
    CHECK(!cwsd_read_entry(r.cwsd.data(), r.cwsd.size(), 2, &cw) && cw.archive_item == 0, "an entry past the end is refused and cleared");
    Bytes bad = r.cwsd;
    // a NaN pitch and a zero pitch are refused
    const size_t q = 0x20 + 8 + 0x10 + 4 + 16 + 4 + 16;   // the first entry: after the wave id table (2 rows) and the entry table (2 refs)
    const uint32_t nan_bits = 0x7FC00000;
    for (int i = 0; i < 4; i++) bad.at(q + 0x20 + i) = (uint8_t)(nan_bits >> (8 * i));
    CHECK(!cwsd_read_entry(bad.data(), bad.size(), 0, &cw), "a NaN pitch is refused");
    for (int i = 0; i < 4; i++) bad.at(q + 0x20 + i) = 0;
    CHECK(!cwsd_read_entry(bad.data(), bad.size(), 0, &cw), "a zero pitch is refused");
}

static void test_csar_refusals() {
    Rig r;
    Csar c;
    Bytes g = r.csar;
    g[0] = 'X';
    CHECK(c.parse(g.data(), g.size()) == CsarStatus::BadMagic, "a wrong magic");
    g = r.csar; g[4] = 0xFE; g[5] = 0xFF;
    CHECK(c.parse(g.data(), g.size()) == CsarStatus::BadBom, "a wrong byte order mark");
    {   // a string with no terminating NUL
        g = r.csar;
        for (size_t i = 0; i + 9 < g.size(); i++)
            if (memcmp(&g[i], "SE_STREAM", 9) == 0) { g[i + 9] = 'X'; break; }
        CHECK(c.parse(g.data(), g.size()) == CsarStatus::BadStrings && c.string_count() == 0, "a string that does not end in NUL is refused");
    }
    g = r.csar; g.resize(0x30);
    CHECK(c.parse(g.data(), g.size()) != CsarStatus::Ok && c.sounds().empty(), "truncated, and nothing left behind");
    g = r.csar;
    const size_t strg = 0x40;
    for (int i = 0; i < 4; i++) g.at(strg + 8 + 0x10 + i) = 0xFF;   // 4 billion strings
    CHECK(c.parse(g.data(), g.size()) != CsarStatus::Ok && c.string_count() == 0, "an absurd string count");
    // a sound whose detail is of an unknown kind
    CHECK(c.parse(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "(the good one parses again after refusals)");
    c.clear();
    CHECK(c.sounds().empty() && c.find("SE_WAVE") == 0xFFFFFFFFu, "clear empties everything");
}

// ---------------------------------------------------------------------------------------------------------------- the player
static bool give_stream(void* user, const std::string& path, std::vector<uint8_t>* out) {
    const Bytes* b = (const Bytes*)user;
    if (path != "stream/test.bcstm") return false;
    *out = *b;
    return true;
}

static std::vector<int> run_frames(mixer::Mixer& m, int n, std::vector<int>* right) {
    std::vector<int> l;
    for (int f = 0; f < n; f++) {
        int16_t out[kFrameSamples * 2];
        m.mix_frame(out);
        for (uint32_t i = 0; i < kFrameSamples; i++) { l.push_back(out[2 * i]); right->push_back(out[2 * i + 1]); }
    }
    return l;
}

static void test_player_stream_routing() {
    Rig r;
    mixer::Mixer m;
    SoundPlayer p(&m);
    p.set_sequence_tables(SeqTables::defaults());
    // a looping PCM16 stereo stream: left 8000 constant, right -4000 constant; loop from sample 160 of 480
    StreamSpec s;
    s.enc = 1; s.loop = true; s.rate = 32728; s.ls = 160; s.samples = 480;
    s.block_size = 960; s.block_samples = 480; s.last_size = 960; s.last_samples = 480; s.last_padded = 960;
    Bytes l, rr;
    for (int i = 0; i < 480; i++) { l.push_back(8000 & 0xFF); l.push_back(8000 >> 8); rr.push_back((uint8_t)(-4000 & 0xFF)); rr.push_back((uint8_t)((-4000 >> 8) & 0xFF)); }
    s.blocks.push_back({l, rr});
    s.ch.resize(2);
    Bytes stream = make_cstm(s);
    p.set_external_files(&give_stream, &stream);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::NoArchive, "no archive yet");
    CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "the archive loads");
    {
        SoundPlayer bare(&m);   // no tables set: waves and streams go through the same pan and gain tables as sequences, so they are refused too
        bare.set_external_files(&give_stream, &stream);
        CHECK(bare.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok && bare.play_by_name("SE_STREAM") == PlayStatus::NoTables && bare.playing() == 0,
              "a stream is refused without the sound tables, never played on a stand-in");
    }
    CHECK(p.play_by_name("nothing") == PlayStatus::UnknownName, "an unknown name");
    CHECK(p.play_by_name("GRP_ONE") == PlayStatus::NotASound, "a name that is not a sound");
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::Ok && p.playing() == 1, "a stream plays");
    std::vector<int> right;
    std::vector<int> left = run_frames(m, 6, &right);
    // volume 90 of 127, left voice to the left only, right voice to the right only; a constant signal stays constant once running
    const double vol = 90.0 / 127.0;
    CHECK(std::fabs(left[800] - 8000 * vol) < 8000 * vol * 0.02, "the left channel plays on the left at the sound's volume");
    CHECK(std::fabs(right[800] - (-4000 * vol)) < 4000 * vol * 0.02, "the right channel plays on the right");
    CHECK(left[800] > 0 && right[800] < 0, "and not the other way round");
    p.reap();
    CHECK(p.playing() == 1, "a looping stream is still playing after more than its length");
    int v0 = -1;
    for (int v = 0; v < mixer::kVoices; v++) if (m.allocated(v)) { v0 = v; break; }
    CHECK(v0 >= 0 && m.play_position(v0) < 320, "the playhead is inside the loop, not past it");
    p.stop_all();
    CHECK(p.playing() == 0 && !m.allocated(v0), "stop frees the voices");
    // a four channel stream whose entry has no tracks: its channels alternate left and right at full level
    StreamSpec q;
    q.enc = 1; q.loop = true; q.rate = 32728; q.ls = 160; q.samples = 480;
    q.block_size = 960; q.block_samples = 480; q.last_size = 960; q.last_samples = 480; q.last_padded = 960;
    const int level[4] = {1000, 2000, 3000, 4000};
    std::vector<Bytes> blk;
    for (int c = 0; c < 4; c++) {
        Bytes b;
        for (int i = 0; i < 480; i++) { b.push_back((uint8_t)(level[c] & 0xFF)); b.push_back((uint8_t)(level[c] >> 8)); }
        blk.push_back(b);
    }
    q.blocks.push_back(blk);
    q.ch.resize(4);
    Bytes stream4 = make_cstm(q);
    p.set_external_files(&give_stream, &stream4);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::Ok, "a four channel stream plays");
    std::vector<int> right4;
    std::vector<int> left4 = run_frames(m, 6, &right4);
    CHECK(std::fabs(left4[800] - (1000 + 3000) * vol) < 4000 * vol * 0.02 && std::fabs(right4[800] - (2000 + 4000) * vol) < 6000 * vol * 0.02,
          "channels 0 and 2 play on the left, 1 and 3 on the right, each at the sound's volume");
    p.stop_all();
}

// A stream's tracks (game 0x41A728): read from the entry, then each channel is a voice on its track, centered when the track is mono.
static void test_player_stream_tracks() {
    {
        Rig plain;
        Csar c;
        CHECK(c.parse(plain.csar.data(), plain.csar.size()) == CsarStatus::Ok && c.sounds()[0].tracks.empty(), "an entry with no track table has no tracks");
    }
    // a four channel stream: two stereo tracks (volumes 127 and 63), channels 0,1 and 2,3
    std::vector<TrackSpec> two(2);
    two[0].channels = {0, 1};
    two[1].channels = {2, 3}; two[1].volume = 63; two[1].send_main = 100;
    Rig r(Bytes(), Bytes(), 1, 10, two);
    Csar c;
    CHECK(c.parse(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "the archive with tracks parses");
    const CsarSound& s0 = c.sounds()[0];
    CHECK(s0.tracks.size() == 2 && s0.tracks[0].channels == std::vector<uint8_t>({0, 1}) && s0.tracks[1].channels == std::vector<uint8_t>({2, 3}) &&
              s0.tracks[0].volume == 127 && s0.tracks[1].volume == 63 && s0.tracks[1].pan == 64 && s0.tracks[1].send_main == 100,
          "two tracks with their channels, volumes and sends");
    CHECK(c.sounds()[1].tracks.empty() && c.sounds()[2].tracks.empty(), "only a stream sound has tracks");

    mixer::Mixer m;
    SoundPlayer p(&m);
    p.set_sequence_tables(SeqTables::defaults());
    auto four = [&](const int level[4]) {
        StreamSpec q;
        q.enc = 1; q.loop = true; q.rate = 32728; q.ls = 160; q.samples = 480;
        q.block_size = 960; q.block_samples = 480; q.last_size = 960; q.last_samples = 480; q.last_padded = 960;
        std::vector<Bytes> blk;
        for (int k = 0; k < 4; k++) {
            Bytes b;
            for (int i = 0; i < 480; i++) { b.push_back((uint8_t)(level[k] & 0xFF)); b.push_back((uint8_t)(level[k] >> 8)); }
            blk.push_back(b);
        }
        q.blocks.push_back(blk);
        q.ch.resize(4);
        return make_cstm(q);
    };
    const int level[4] = {1000, 2000, 3000, 4000};
    Bytes stream4 = four(level);
    CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "the player loads it");
    p.set_external_files(&give_stream, &stream4);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::Ok, "the four channel stream plays");
    std::vector<int> right;
    std::vector<int> left = run_frames(m, 6, &right);
    const double vol = 90.0 / 127.0, t2 = (63.0 / 127.0) * (100.0 / 127.0);   // track volume, and the main send applies to what reaches the speakers
    CHECK(std::fabs(left[800] - (1000 + 3000 * t2) * vol) < 4000 * vol * 0.02 && std::fabs(right[800] - (2000 + 4000 * t2) * vol) < 6000 * vol * 0.02,
          "each stereo track plays left and right at its own volume and main send (127 and 63, 100)");
    p.stop_all();

    // two mono tracks on a two channel stream: both channels are centered, each at 0.7071 on each side
    std::vector<TrackSpec> mono(2);
    mono[0].channels = {0}; mono[1].channels = {1};
    Rig rm(Bytes(), Bytes(), 1, 10, mono);
    SoundPlayer pm(&m);
    pm.set_sequence_tables(SeqTables::defaults());
    StreamSpec s;
    s.enc = 1; s.loop = true; s.rate = 32728; s.ls = 160; s.samples = 480;
    s.block_size = 960; s.block_samples = 480; s.last_size = 960; s.last_samples = 480; s.last_padded = 960;
    Bytes l, rr;
    for (int i = 0; i < 480; i++) { l.push_back(8000 & 0xFF); l.push_back(8000 >> 8); rr.push_back((uint8_t)(-4000 & 0xFF)); rr.push_back((uint8_t)((-4000 >> 8) & 0xFF)); }
    s.blocks.push_back({l, rr});
    s.ch.resize(2);
    Bytes stream2 = make_cstm(s);
    CHECK(pm.load_archive(rm.csar.data(), rm.csar.size()) == CsarStatus::Ok, "the mono tracks archive loads");
    pm.set_external_files(&give_stream, &stream2);
    CHECK(pm.play_by_name("SE_STREAM") == PlayStatus::Ok, "a stream of two mono tracks plays");
    std::vector<int> rt;
    std::vector<int> lt = run_frames(m, 6, &rt);
    const double want = (8000 - 4000) * 0.70710678 * vol;
    CHECK(std::fabs(lt[800] - want) < 4000 * vol * 0.03 && std::fabs(rt[800] - want) < 4000 * vol * 0.03,
          "both channels play in the middle: the sum of the two at 0.7071 on each side, not one on each side");
    pm.stop_all();

    // a channel no track holds is not played, and a track's pan byte moves a mono track
    std::vector<TrackSpec> one(1);
    one[0].channels = {0}; one[0].pan = 127;
    Rig ro(Bytes(), Bytes(), 1, 10, one);
    SoundPlayer po(&m);
    po.set_sequence_tables(SeqTables::defaults());
    CHECK(po.load_archive(ro.csar.data(), ro.csar.size()) == CsarStatus::Ok, "the one track archive loads");
    po.set_external_files(&give_stream, &stream2);
    CHECK(po.play_by_name("SE_STREAM") == PlayStatus::Ok, "plays");
    std::vector<int> ro_r;
    std::vector<int> ro_l = run_frames(m, 6, &ro_r);
    CHECK(std::fabs(ro_l[800]) < 8000 * vol * 0.03 && std::fabs(ro_r[800] - 8000 * vol) < 8000 * vol * 0.03,
          "channel 1 is on no track and silent; channel 0 is a mono track panned hard right by its pan byte");
    po.stop_all();

    // a track table the game could not hold leaves the sound without tracks (the plain routing), never reads outside the archive
    {
        std::vector<TrackSpec> five(5);
        for (TrackSpec& t : five) t.channels = {0};
        Rig rf(Bytes(), Bytes(), 1, 10, five);
        Csar cf;
        CHECK(cf.parse(rf.csar.data(), rf.csar.size()) == CsarStatus::Ok && cf.sounds()[0].tracks.empty(), "five tracks (the game holds four) leave the stream without tracks");
        std::vector<TrackSpec> wide(1);
        wide[0].channels = {0, 1, 2};
        Rig rw(Bytes(), Bytes(), 1, 10, wide);
        Csar cw;
        CHECK(cw.parse(rw.csar.data(), rw.csar.size()) == CsarStatus::Ok && cw.sounds()[0].tracks.empty(), "a track of three channels (the game holds two) is refused");
        std::vector<TrackSpec> okay(4);
        for (size_t k = 0; k < 4; k++) okay[k].channels = {(uint8_t)k};
        okay[3].pan = 10;
        Rig r4(Bytes(), Bytes(), 1, 10, okay);
        Csar c4;
        CHECK(c4.parse(r4.csar.data(), r4.csar.size()) == CsarStatus::Ok && c4.sounds()[0].tracks.size() == 4 && c4.sounds()[0].tracks[3].pan == 10, "four tracks of one channel are read");
    }
}

// The effect sends and the filters of a stream's track (game 0x41A728, 0x414730): the sends reach the mixer's effect buses, the one-pole
// value and the biquad drive the voice's filters. The filter tables here are made up (the game's are read from the player's code.bin).
static void test_player_stream_effects() {
    // what the archive entry carries
    std::vector<TrackSpec> tr(1);
    tr[0].channels = {0, 1}; tr[0].send_a = 127; tr[0].send_b = 30; tr[0].lpf = 0x10; tr[0].bq_type = 2; tr[0].bq_value = 77;
    const uint8_t sound_sends[3] = {100, 20, 40};
    {
        Rig r(Bytes(), Bytes(), 1, 10, tr, sound_sends);
        Csar c;
        CHECK(c.parse(r.csar.data(), r.csar.size()) == CsarStatus::Ok && c.sounds()[0].tracks.size() == 1, "the archive with sends parses");
        const CsarStreamTrack& t = c.sounds()[0].tracks[0];
        CHECK(t.send_a == 127 && t.send_b == 30 && t.lowpass_freq == 0x10 && t.biquad_type == 2 && t.biquad_value == 77, "a track's sends, one-pole value and biquad");
        CHECK(c.sounds()[0].send_main == 100 && c.sounds()[0].send_a == 20 && c.sounds()[0].send_b == 40, "the sound's own sends");
    }
    SeqTables tab = SeqTables::defaults();
    FilterTables& ft = tab.snd.filter;
    ft.valid = true;
    for (int i = 0; i < 23; i++) ft.cutoff_hz[i] = (uint16_t)(80 + 100 * i);
    for (int i = 0; i < 256; i++) {
        const double a = 6.283185307179586 * i / 256.0, b = 6.283185307179586 * (i + 1) / 256.0;
        ft.cos_table[i][0] = (float)std::sin(a); ft.cos_table[i][1] = (float)std::cos(a);
        ft.cos_table[i][2] = (float)(std::sin(b) - std::sin(a)); ft.cos_table[i][3] = (float)(std::cos(b) - std::cos(a));
    }
    for (int t = 0; t < 5; t++) for (int r = 0; r < 122; r++) for (int k = 0; k < 5; k++) ft.biquad[t][r][k] = 0;
    ft.biquad[0][55][0] = 4096;   // type 1, row 55: a quarter of the input
    auto render = [&](const TrackSpec& spec, int frames, std::vector<int>* right, const uint8_t* own = nullptr) {
        std::vector<TrackSpec> one(1, spec);
        one[0].channels = {0, 1};
        Rig r(Bytes(), Bytes(), 1, 10, one, own);
        mixer::Mixer m;
        SoundPlayer p(&m);
        p.set_sequence_tables(tab);
        StreamSpec s;
        s.enc = 1; s.loop = true; s.rate = 32728; s.ls = 160; s.samples = 480;
        s.block_size = 960; s.block_samples = 480; s.last_size = 960; s.last_samples = 480; s.last_padded = 960;
        Bytes l;
        for (int i = 0; i < 480; i++) { l.push_back(8000 & 0xFF); l.push_back(8000 >> 8); }
        s.blocks.push_back({l, l});
        s.ch.resize(2);
        Bytes bytes = make_cstm(s);
        CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "loads");
        p.set_external_files(&give_stream, &bytes);
        CHECK(p.play_by_name("SE_STREAM") == PlayStatus::Ok, "plays");
        std::vector<int> left = run_frames(m, frames, right);
        p.stop_all();
        return left;
    };
    std::vector<int> br, ar, dr, lr, qr;
    TrackSpec base;
    const std::vector<int> bl = render(base, 70, &br);
    TrackSpec a = base; a.send_a = 127;
    const std::vector<int> al = render(a, 70, &ar);
    TrackSpec d = base; d.send_b = 127;
    const std::vector<int> dl = render(d, 70, &dr);
    bool same_first = true, differ_later = false, d_same = true, d_differ = false, a_before_d = false;
    for (size_t i = 0; i < bl.size(); i++) {
        if (i < 160) same_first = same_first && al[i] == bl[i];
        if (i >= 160 * 4 && al[i] != bl[i]) differ_later = true;
        if (i < 160 * 53) d_same = d_same && dl[i] == bl[i];
        else if (dl[i] != bl[i]) d_differ = true;
        if (i >= 160 * 4 && i < 160 * 53 && al[i] != bl[i]) a_before_d = true;
    }
    CHECK(same_first && differ_later && a_before_d, "send A feeds the reverb: the first frame is as without it, the return follows within a few frames");
    CHECK(d_same && d_differ, "send B feeds the delay: nothing is heard for 260 ms (53 frames), then the echo");
    // the sound's own sends add to the track's
    std::vector<int> or_, ob;
    const uint8_t own_a[3] = {127, 127, 0}, own_b[3] = {127, 0, 127};
    const std::vector<int> oa = render(base, 70, &or_, own_a);
    const std::vector<int> od = render(base, 70, &ob, own_b);
    bool oa_differs = false, od_differs = false;
    for (size_t i = 160 * 4; i < bl.size(); i++) { oa_differs = oa_differs || oa[i] != bl[i]; if (i >= 160 * 53) od_differs = od_differs || od[i] != bl[i]; }
    CHECK(oa_differs && od_differs, "the sound's own sends reach the effects too");
    // the one-pole filter: the byte 0x10 is the value 0.25 (one quarter of the middle), 380 Hz from the made-up table: the first sample is b0 / 32768 of the open one
    TrackSpec lp = base; lp.lpf = 0x10;
    const std::vector<int> ll = render(lp, 6, &lr);
    int16_t b0, a1;
    game_mono_filter(ft, 380, &b0, &a1);
    CHECK(bl[0] > 1000 && std::fabs((double)ll[0] / bl[0] - b0 / 32768.0) < 0.02, "the one-pole filter: the first sample is b0 / 32768 of the open one");
    CHECK(ll[1] > ll[0] && ll[0] < bl[0] * 0.5, "it rises towards the level instead of stepping to it");
    // the biquad: type 1 with the value 64 / 127 reads row 55, which here passes a quarter
    TrackSpec bq = base; bq.bq_type = 1; bq.bq_value = 64;
    const std::vector<int> ql = render(bq, 6, &qr);
    CHECK(std::fabs((double)ql[800 % ql.size()] / bl[800 % bl.size()] - 0.25) < 0.01, "the biquad's row: a quarter of the level");
    TrackSpec bq9 = base; bq9.bq_type = 9; bq9.bq_value = 64;
    const std::vector<int> q9 = render(bq9, 6, &qr);
    CHECK(q9[400] == bl[400], "a biquad type the game has no filter for leaves the sound as it was");
}

static void test_player_sequence() {
    Rig r;
    mixer::Mixer m;
    SoundPlayer p(&m);
    CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "loads");
    CHECK(p.play_by_name("SE_SEQ") == PlayStatus::NoTables && p.sequences_playing() == 0, "without envelope tables a sequence is refused, never played on a stand-in");
    CHECK(!p.set_sequence_tables_from_code(nullptr, 0) && p.play_by_name("SE_SEQ") == PlayStatus::NoTables, "tables that cannot be read from the game's code leave the player without");
    p.set_sequence_tables(SeqTables::defaults());
    const CsarSound& sq = p.archive().sounds()[2];
    CHECK(sq.kind == SoundKind::Sequence && sq.seq_alloc_mask == 1 && sq.seq_start == 0 && sq.seq_priority == 10 && !sq.seq_release_fix && sq.seq_banks.size() == 1 && sq.seq_banks[0] == 0x03000000u, "the sequence sound's detail: mask, start, priority, release flag, one bank");
    CHECK(p.play_by_name("SE_SEQ") == PlayStatus::Ok && p.sequences_playing() == 1 && p.playing() == 0, "a sequence starts; its first note comes with the first frame");
    p.run_frame();
    CHECK(p.playing() == 1, "the first tick starts a voice for the note");
    int v0 = -1;
    for (int v = 0; v < mixer::kVoices; v++) if (m.allocated(v)) { v0 = v; break; }
    CHECK(v0 >= 0 && m.state(v0) == mixer::State::Play, "the voice is a mixer voice that plays");
    std::vector<int> right;
    std::vector<int> left = run_frames(m, 3, &right);
    // the wave is the looping one (21, 22, 23: loop from 1); a PCM16 voice at volume 40/127 of the sound, full note volume, centered
    bool sounds = false, soundsr = false;
    for (int x : left) sounds = sounds || x != 0;
    for (int x : right) soundsr = soundsr || x != 0;
    CHECK(sounds && soundsr && left[400] == right[400], "the note is heard, and centered: both sides the same");
    CHECK(p.sequences_playing() == 1, "the sequence is still running");
    // the note is 48 ticks (0.5 s, about 102 frames); then the track ends, its voice is released and the sequence is over
    for (int f = 0; f < 140; f++) { p.run_frame(); std::vector<int> rr; run_frames(m, 1, &rr); }
    p.reap();
    CHECK(p.sequences_playing() == 0 && p.playing() == 0 && !m.allocated(v0), "after its length the note is released and the sequence is over");
    // stop_all stops a running sequence and frees its voices
    CHECK(p.play_by_name("SE_SEQ") == PlayStatus::Ok, "plays again");
    p.run_frame();
    CHECK(p.playing() == 1, "a voice again");
    p.stop_all();
    CHECK(p.sequences_playing() == 0 && p.playing() == 0, "stop_all stops the sequence and its voices");
    // a damaged sequence file is refused, not played
    Bytes bad = r.csar;
    Csar c;
    CHECK(c.parse(bad.data(), bad.size()) == CsarStatus::Ok, "parses");
    CsarFileView v;
    CHECK(c.file_view(c.sounds()[2].file_id, &v), "the sequence file");
    bad[(size_t)(v.data - bad.data())] = 'X';
    SoundPlayer q(&m);
    q.set_sequence_tables(SeqTables::defaults());
    CHECK(q.load_archive(bad.data(), bad.size()) == CsarStatus::Ok, "the damaged archive still parses");
    CHECK(q.play_by_name("SE_SEQ") == PlayStatus::BadSequence && q.sequences_playing() == 0, "a sequence file with a wrong magic is refused");
}

// The first mixer voice in use and its step; plays a sequence made from `pre` and `post` one frame and reports what the mixer got
struct SeqProbe { int voices = 0; double step = 0; int peak_l = 0, peak_r = 0; };
static SeqProbe probe_sequence(const Bytes& pre, const Bytes& post, uint32_t mask) {
    Rig r(pre, post, mask);
    mixer::Mixer m;
    SoundPlayer p(&m);
    p.set_sequence_tables(SeqTables::defaults());
    SeqProbe out;
    if (p.load_archive(r.csar.data(), r.csar.size()) != CsarStatus::Ok || p.play_by_name("SE_SEQ") != PlayStatus::Ok) return out;
    p.run_frame();
    int first = -1;
    for (int v = 0; v < mixer::kVoices; v++) if (m.allocated(v)) { out.voices++; if (first < 0) first = v; }
    if (first >= 0) out.step = m.step(first);
    std::vector<int> right;
    std::vector<int> left = run_frames(m, 2, &right);
    for (int x : left) out.peak_l = std::max(out.peak_l, std::abs(x));
    for (int x : right) out.peak_r = std::max(out.peak_r, std::abs(x));
    return out;
}

static void test_player_sequence_params() {
    const SeqProbe base = probe_sequence({}, {}, 1);
    CHECK(base.voices == 1 && base.step > 0 && base.peak_l > 0 && base.peak_l == base.peak_r, "the plain sequence: one voice, centered");
    // the sound's volume is 40 of 127: the wave's samples are 21..23, so the peak is far under 21 (full volume would be 23)
    CHECK(base.peak_l >= 1 && base.peak_l < 12, "the sequence sound's own volume (40 / 127) is applied");
    const SeqProbe up = probe_sequence({0xC3, 0x0C}, {}, 1);   // transpose +12: an octave
    CHECK(std::fabs(up.step / base.step - 2.0) < 1e-6, "an octave up doubles the mixer's step");
    const SeqProbe right = probe_sequence({0xDC, 0x7F}, {}, 1);   // initial pan 0x7F: all the way right
    CHECK(right.peak_l == 0 && right.peak_r > 0, "a pan to the far right is heard on the right only");
    const SeqProbe left = probe_sequence({0xDC, 0x00}, {}, 1);
    CHECK(left.peak_r == 0 && left.peak_l > 0, "and far left on the left only");
    // a second track opened at offset 17 (5 + 8 + 4 bytes in) plays its own note; the sound's mask allows it only when bit 1 is set
    const Bytes open = {0x88, 0x01, 0x00, 0x00, 0x11};
    const Bytes track1 = {0xC7, 0x00, 0x3C, 0x7F, 0x7F, 0x80, 0x7F, 0xFF};
    CHECK(probe_sequence(open, track1, 3).voices == 2, "with the mask allowing track 1 its note sounds too");
    CHECK(probe_sequence(open, track1, 1).voices == 1, "with only track 0 allowed the open is refused");
}

// With all 24 mixer voices busy, a sequence note is let in only if its priority is not under the lowest one playing (the waves here
// are 128): a sequence of priority 100 (+64 for the track = 164) takes the oldest voice, one of priority 10 (74) is turned away.
static void test_player_sequence_priority() {
    for (int high = 0; high < 2; high++) {
        Rig r({0xC3, 0x0C}, {}, 1, high ? 100 : 10);   // transposed an octave, so its voice is told apart by its step
        mixer::Mixer m;
        SoundPlayer p(&m);
        p.set_sequence_tables(SeqTables::defaults());
        CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "loads");
        for (int i = 0; i < mixer::kVoices; i++) CHECK(p.play_by_name("SE_WAVE") == PlayStatus::Ok, "a wave sound takes each voice");
        double base = m.step(0);
        CHECK(p.play_by_name("SE_SEQ") == PlayStatus::Ok, "the sequence starts");
        p.run_frame();
        int doubled = 0;
        for (int v = 0; v < mixer::kVoices; v++) if (m.allocated(v) && std::fabs(m.step(v) / base - 2.0 / 1.5) < 1e-6) doubled++;   // the wave sound's own pitch is 1.5
        CHECK(doubled == (high ? 1 : 0), high ? "the higher-priority note takes a voice (the oldest wave is dropped)" : "the lower-priority note is turned away");
    }
}

static void test_player_wave_and_finish() {
    Rig r;
    mixer::Mixer m;
    SoundPlayer p(&m);
    p.set_sequence_tables(SeqTables::defaults());
    CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok, "loads");
    // SE_WAVE: wave sound entry 1 -> wave 1, the looping one (3 samples, loop from 1)
    CHECK(p.play_by_name("SE_WAVE") == PlayStatus::Ok && p.playing() == 1, "a wave sound plays by name");
    p.reap();
    CHECK(p.playing() == 1, "its loop keeps it alive");
    int wv = -1;
    for (int v = 0; v < mixer::kVoices; v++) if (m.allocated(v)) { wv = v; break; }
    CHECK(wv >= 0 && std::fabs(m.step(wv) - 32000.0 / mixer::kDspRate * 1.5) < 1e-9, "the wave's rate and the sound's pitch (1.5) set the voice's step");
    p.stop_all();
    // a non-looping stream finishes and is reaped
    StreamSpec s;
    s.enc = 1; s.rate = 32728; s.samples = 3; s.block_size = 6; s.block_samples = 3; s.last_size = 6; s.last_samples = 3; s.last_padded = 8;
    s.blocks.push_back({Bytes{1, 0, 2, 0, 3, 0}, Bytes{1, 0, 2, 0, 3, 0}});
    s.ch.resize(2);
    Bytes stream = make_cstm(s);
    p.set_external_files(&give_stream, &stream);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::Ok, "a short stream");
    std::vector<int> right;
    run_frames(m, 3, &right);
    p.reap();
    CHECK(p.playing() == 0, "once its last sample has played, reap frees it");
    int left = 0;
    for (int v = 0; v < mixer::kVoices; v++) left += m.allocated(v);
    CHECK(left == 0, "no voice is left allocated");
    // a stream the callback cannot find
    p.set_external_files(nullptr, nullptr);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::MissingFile, "no way to fetch the stream file");
    Bytes junk(20, 0);
    p.set_external_files(&give_stream, &junk);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::BadFile, "a stream file that is not a CSTM");
    // voices run out: more sounds than the mixer has voices
    p.set_external_files(&give_stream, &stream);
    int ok = 0;
    for (int i = 0; i < 20; i++) ok += p.play_by_name("SE_STREAM") == PlayStatus::Ok;
    int used = 0;
    for (int v = 0; v < mixer::kVoices; v++) used += m.allocated(v);
    CHECK(ok == 20, "every start is accepted: a full mixer takes back its oldest voice");
    CHECK(p.playing() == (size_t)(mixer::kVoices / 2) && used == mixer::kVoices, "twelve stereo sounds fill the 24 voices; the eight oldest were stopped whole");
    p.stop_all();
    used = 0;
    for (int v = 0; v < mixer::kVoices; v++) used += m.allocated(v);
    CHECK(used == 0 && p.playing() == 0, "stop frees every voice");
}

// A mono ADPCM stream: frame 0 is 14 samples, predictor 1 with c[2] = 2048 (s = (n << scale) + y1), so a frame of zero nibbles
// holds whatever history it starts from. The loop's stored history is what makes the loop's level.
static Bytes mono_adpcm(bool loop, uint32_t ls, uint32_t samples, const Bytes& frames, int16_t loop_y1) {
    StreamSpec s;
    s.enc = 2; s.loop = loop; s.rate = 32728; s.ls = ls; s.samples = samples;
    s.block_size = (uint32_t)frames.size(); s.block_samples = samples; s.last_size = (uint32_t)frames.size(); s.last_samples = samples; s.last_padded = (uint32_t)frames.size();
    s.blocks.push_back({frames});
    s.ch.resize(1);
    s.ch[0].coefs[2] = 2048;
    s.ch[0].loop_yn1 = loop_y1;
    return make_cstm(s);
}

static void test_player_loop_context() {
    Rig r;
    mixer::Mixer m;
    SoundPlayer p(&m);
    p.set_sequence_tables(SeqTables::defaults());
    std::vector<int> right;
    // frame 0 is 14 samples of silence (predictor 0, nibbles 0); frame 1 is predictor 1 with zero nibbles: it holds the history it
    // starts from. The loop starts at frame 1 with stored history 5000, so the loop is a steady 5000 (from the stored history,
    // not from the 0 the first pass reaches the frame with).
    Bytes stream = mono_adpcm(true, 14, 28, join({frame_n(0, 0, {}), frame_n(1, 0, {})}), 5000);
    p.set_external_files(&give_stream, &stream);
    CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok && p.play_by_name("SE_STREAM") == PlayStatus::Ok, "a mono looping ADPCM stream");
    std::vector<int> l = run_frames(m, 2, &right);
    const double level = 5000.0 * 90.0 / 127.0 * 0.70710678;   // a mono wave sits at the pan curve's middle, sqrt(1/2) (game 0x4138A8)
    CHECK(std::fabs(l[22] - level) < level * 0.03, "the first time round, the loop frame starts from the loop's stored history");
    CHECK(std::fabs(l[200] - level) < level * 0.03, "and so does every later time round");
    CHECK(std::fabs(l[5]) < 50, "the part before the loop is the silent frame, played once");
    p.stop_all();
    // a loop that starts inside a frame: samples 0..6 are 0 and 7..13 are 3 << 11 = 6144 (predictor 0, scale 11)
    stream = mono_adpcm(true, 7, 14, frame_n(0, 11, {0, 0, 0, 0, 0, 0, 0, 3, 3, 3, 3, 3, 3, 3}), 0);
    p.set_external_files(&give_stream, &stream);
    CHECK(p.play_by_name("SE_STREAM") == PlayStatus::Ok, "an unaligned loop plays");
    l = run_frames(m, 2, &right);
    const double lv = 6144.0 * 90.0 / 127.0 * 0.70710678;
    CHECK(std::fabs(l[100] - lv) < lv * 0.03 && std::fabs(l[250] - lv) < lv * 0.03, "its loop is the decoded 7..13, not the bytes at a half frame");
    p.stop_all();
}

static void test_player_unaligned_loop() {
    // an ADPCM loop that starts off a frame is played from decoded samples, so the loop is exact
    Rig r;
    mixer::Mixer m;
    SoundPlayer p(&m);
    p.set_sequence_tables(SeqTables::defaults());
    StreamSpec s = stereo_adpcm();
    s.loop = true; s.ls = 7;
    Bytes stream = make_cstm(s);
    p.set_external_files(&give_stream, &stream);
    CHECK(p.load_archive(r.csar.data(), r.csar.size()) == CsarStatus::Ok && p.play_by_name("SE_STREAM") == PlayStatus::Ok, "an unaligned ADPCM loop plays");
    std::vector<int> right;
    run_frames(m, 4, &right);
    p.reap();
    CHECK(p.playing() == 1, "and keeps looping");
    p.stop_all();
}

// ---------------------------------------------------------------------------------------------------------------- hostile
// Every prefix of each made-up file, and every byte damaged in turn: nothing may crash, read out of bounds or hang.
static void shake(const Bytes& f, void (*use)(const Bytes&)) {
    for (size_t n = 0; n <= f.size(); n += (f.size() > 400 ? 3 : 1)) use(Bytes(f.begin(), f.begin() + (long)n));
    for (size_t i = 0; i < f.size(); i++) {
        for (int k = 0; k < 3; k++) {
            Bytes g = f;
            g[i] = k == 0 ? 0xFF : k == 1 ? 0x00 : (uint8_t)(g[i] ^ 0x80);
            use(g);
        }
    }
}
static void use_cwav(const Bytes& b) {
    WaveInfo w;
    if (cwav_read(b.data(), b.size(), &w) == WaveStatus::Ok) {
        std::vector<int16_t> o;
        for (int c = 0; c < w.channels; c++) wave_decode_channel(w, b.data(), b.size(), c, &o);
    }
}
static void use_cstm(const Bytes& b) {
    WaveInfo w;
    if (cstm_read(b.data(), b.size(), &w) == WaveStatus::Ok) {
        std::vector<int16_t> o;
        std::vector<uint8_t> raw;
        for (int c = 0; c < w.channels; c++) { wave_decode_channel(w, b.data(), b.size(), c, &o); wave_channel_bytes(w, b.data(), b.size(), c, w.loop_start, &raw); }
    }
}
static void use_cwar(const Bytes& b) {
    std::vector<CwarWave> v;
    if (cwar_read(b.data(), b.size(), &v) == WaveStatus::Ok)
        for (const CwarWave& w : v) if (w.size) use_cwav(Bytes(b.begin() + (long)w.offset, b.begin() + (long)(w.offset + w.size)));
}
static void use_cwsd(const Bytes& b) {
    CwsdWave w;
    const uint32_t n = cwsd_entry_count(b.data(), b.size());
    for (uint32_t i = 0; i < n + 1 && i < 4; i++) cwsd_read_entry(b.data(), b.size(), i, &w);
}
static void use_csar(const Bytes& b) {
    Csar c;
    if (c.parse(b.data(), b.size()) != CsarStatus::Ok) return;
    CsarFileView v;
    CsarWaveRef ref;
    for (size_t i = 0; i < c.files().size(); i++) c.file_view((uint32_t)i, &v);
    for (const CsarSound& s : c.sounds()) if (c.resolve_wave(s, &ref)) c.wave_view(ref, &v);
    c.find("SE_WAVE");
}

static void test_hostile() {
    Rig r;
    shake(make_cwav(2, true, 32000, 14, 28, {adpcm_ch(join({frame_n(0, 0, {1}), frame_n(0, 0, {2})})), adpcm_ch(join({frame_n(0, 0, {1}), frame_n(0, 0, {2})}))}), use_cwav);
    shake(make_cstm(stereo_adpcm()), use_cstm);
    shake(r.cwar, use_cwar);
    shake(r.cwsd, use_cwsd);
    shake(r.csar, use_csar);
    CHECK(true, "no crash, no out-of-bounds read, no hang over every prefix and every damaged byte");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    albw_test::loadGameTablesFromEnv();   // the game's tables the sound's effects read
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {
        {"cwav_pcm", test_cwav_pcm},
        {"cwav_adpcm", test_cwav_adpcm},
        {"cwav_refusals", test_cwav_refusals},
        {"cstm_blocks", test_cstm_blocks},
        {"cstm_loop_and_pcm", test_cstm_loop_and_pcm},
        {"cstm_refusals", test_cstm_refusals},
        {"cwar", test_cwar},
        {"csar_tables", test_csar_tables},
        {"wave_sound_resolution", test_wave_sound_resolution},
        {"csar_refusals", test_csar_refusals},
        {"player_stream_routing", test_player_stream_routing},
        {"player_stream_tracks", test_player_stream_tracks},
        {"player_stream_effects", test_player_stream_effects},
        {"player_sequence", test_player_sequence},
        {"player_sequence_params", test_player_sequence_params},
        {"player_sequence_priority", test_player_sequence_priority},
        {"player_wave_and_finish", test_player_wave_and_finish},
        {"player_unaligned_loop", test_player_unaligned_loop},
        {"player_loop_context", test_player_loop_context},
        {"hostile", test_hostile},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("sound_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
