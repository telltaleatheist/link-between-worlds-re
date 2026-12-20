// The sound archive reader: docs/sound.md has every offset and how it was checked.
#include "csar.h"

#include <cmath>
#include <cstring>

#include "ctr_wave.h"

namespace albw_audio {
namespace {

constexpr uint32_t kMaxStrings = 1u << 20, kMaxNodes = 1u << 21, kMaxTable = 1u << 20, kMaxPath = 1024;

struct Buf {
    const uint8_t* p;
    size_t n;
    bool has(uint64_t off, uint64_t len) const { return off <= n && len <= n - off; }
    uint16_t u16(uint64_t o) const { return (uint16_t)(p[o] | p[o + 1] << 8); }
    uint32_t u32(uint64_t o) const { return (uint32_t)p[o] | (uint32_t)p[o + 1] << 8 | (uint32_t)p[o + 2] << 16 | (uint32_t)p[o + 3] << 24; }
};

struct Sec { uint32_t off = 0, size = 0; bool found = false; };

// The file header's block table: finds the block of `type`.
bool find_sec(const Buf& b, uint16_t type, Sec* s) {
    if (!b.has(0, 0x14)) return false;
    const uint32_t n = b.u16(0x10);
    if (n > 16 || !b.has(0x14, (uint64_t)n * 12)) return false;
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t r = 0x14 + 12 * (uint64_t)i;
        if (b.u16(r) != type) continue;
        s->off = b.u32(r + 4);
        s->size = b.u32(r + 8);
        s->found = b.has(s->off, s->size) && s->size >= 8;
        return s->found;
    }
    return false;
}

// A table: a count and one {type, pad, offset} reference per entry, offsets from the table's own start. Returns the entry
// positions, or fails if anything leaves the buffer.
bool read_table(const Buf& b, uint64_t table, uint16_t entry_type, std::vector<uint64_t>* pos) {
    pos->clear();
    if (!b.has(table, 4)) return false;
    const uint32_t n = b.u32(table);
    if (n > kMaxTable || !b.has(table + 4, (uint64_t)n * 8)) return false;
    pos->reserve(n);
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t r = table + 4 + 8 * (uint64_t)i;
        if (b.u16(r) != entry_type) { pos->push_back(UINT64_MAX); continue; }   // an absent entry
        const uint64_t at = table + b.u32(r + 4);
        if (!b.has(at, 4)) return false;
        pos->push_back(at);
    }
    return true;
}

}  // namespace

void Csar::clear() {
    d_ = nullptr;
    n_ = 0;
    sounds_.clear();
    sound_groups_.clear();
    banks_.clear();
    wave_archives_.clear();
    groups_.clear();
    files_.clear();
    names_.clear();
    labels_.clear();
    sound_names_.clear();
    group_held_.clear();
    strings_ = group_files_ = 0;
    players_.clear();
    player_info_ = CsarPlayerInfo();
    have_player_info_ = false;
}

CsarStatus Csar::parse(const uint8_t* data, size_t size) {
    clear();
    const Buf b{data, size};
    if (!b.has(0, 0x14)) return CsarStatus::Truncated;
    if (memcmp(data, "CSAR", 4) != 0) return CsarStatus::BadMagic;
    if (b.u16(4) != 0xFEFF) return CsarStatus::BadBom;
    Sec strg, info, file;
    if (!find_sec(b, 0x2000, &strg) || !find_sec(b, 0x2001, &info) || !find_sec(b, 0x2002, &file)) return CsarStatus::BadSection;
    if (memcmp(data + strg.off, "STRG", 4) != 0 || memcmp(data + info.off, "INFO", 4) != 0 || memcmp(data + file.off, "FILE", 4) != 0)
        return CsarStatus::BadSection;

    // ---- strings and the name lookup
    std::vector<std::string> strs;
    {
        const uint64_t body = (uint64_t)strg.off + 8;
        if (!b.has(body, 0x10) || b.u16(body) != 0x2400 || b.u16(body + 8) != 0x2401) return CsarStatus::BadStrings;
        const uint64_t st = body + b.u32(body + 4), lk = body + b.u32(body + 0xC);
        if (!b.has(st, 4) || !b.has(lk, 8)) return CsarStatus::BadStrings;
        const uint32_t n = b.u32(st);
        if (n > kMaxStrings || !b.has(st + 4, (uint64_t)n * 12)) return CsarStatus::TooBig;
        strs.resize(n);
        for (uint32_t i = 0; i < n; i++) {
            const uint64_t r = st + 4 + 12 * (uint64_t)i;
            const uint64_t at = st + b.u32(r + 4), len = b.u32(r + 8);
            if (b.u16(r) != 0x1F01 || len == 0 || len > kMaxPath || !b.has(at, len) || data[at + len - 1] != 0) { clear(); return CsarStatus::BadStrings; }
            strs[i].assign((const char*)data + at, (size_t)len - 1);
        }
        const uint32_t nodes = b.u32(lk + 4);
        if (nodes > kMaxNodes || !b.has(lk + 8, (uint64_t)nodes * 20)) { clear(); return CsarStatus::BadStrings; }
        for (uint32_t i = 0; i < nodes; i++) {
            const uint64_t r = lk + 8 + 20 * (uint64_t)i;
            if (b.u16(r) != 1) continue;   // not a leaf
            const uint32_t sid = b.u32(r + 12), item = b.u32(r + 16);
            if (sid >= n) { clear(); return CsarStatus::BadStrings; }
            names_[strs[sid]] = item;
            labels_[item] = strs[sid];
        }
        strings_ = n;
    }

    // ---- the info tables
    const uint64_t ib = (uint64_t)info.off + 8;
    uint64_t table_at[7];
    bool have[7] = {};
    uint64_t player_info_at = 0;
    for (uint32_t k = 0; k < 8 && b.has(ib + 8 * (uint64_t)k, 8); k++) {
        const uint16_t t = b.u16(ib + 8 * (uint64_t)k);
        if (t >= 0x2100 && t <= 0x2106) { table_at[t - 0x2100] = ib + b.u32(ib + 8 * (uint64_t)k + 4); have[t - 0x2100] = true; }
        if (t == 0x220B) player_info_at = ib + b.u32(ib + 8 * (uint64_t)k + 4);
    }
    if (player_info_at && b.has(player_info_at, 14)) {
        for (int k = 0; k < 7; k++) player_info_.values[k] = (uint16_t)b.u16(player_info_at + 2 * (uint64_t)k);
        have_player_info_ = true;
    }
    for (int k = 0; k < 7; k++) if (!have[k]) { clear(); return CsarStatus::BadInfo; }
    std::vector<uint64_t> pos;

    // files first: sounds name them
    if (!read_table(b, table_at[6], 0x220A, &pos)) { clear(); return CsarStatus::BadInfo; }
    files_.resize(pos.size());
    for (size_t i = 0; i < pos.size(); i++) {
        if (pos[i] == UINT64_MAX || !b.has(pos[i], 8)) { clear(); return CsarStatus::BadInfo; }
        const uint16_t t = b.u16(pos[i]);
        const uint64_t at = pos[i] + b.u32(pos[i] + 4);
        CsarFile& f = files_[i];
        if (t == 0x220C) {
            if (!b.has(at, 12)) { clear(); return CsarStatus::BadInfo; }
            const uint64_t off = (uint64_t)file.off + 8 + b.u32(at + 4), len = b.u32(at + 8);
            if (!b.has(off, len)) { clear(); return CsarStatus::BadInfo; }
            f.kind = CsarFile::Internal;
            f.offset = off;
            f.size = len;
        } else if (t == 0x220D) {
            size_t len = 0;
            while (at + len < size && data[at + len] != 0 && len <= kMaxPath) len++;
            if (at + len >= size || len > kMaxPath) { clear(); return CsarStatus::BadInfo; }
            f.kind = CsarFile::External;
            f.path.assign((const char*)data + at, len);
        } else {
            f.kind = CsarFile::InGroup;
        }
    }

    auto items = [&](int k, uint16_t type, std::vector<CsarItem>* out) {
        if (!read_table(b, table_at[k], type, &pos)) return false;
        out->resize(pos.size());
        for (size_t i = 0; i < pos.size(); i++) if (pos[i] != UINT64_MAX && b.has(pos[i], 4)) (*out)[i].file_id = b.u32(pos[i]);
        return true;
    };
    if (!items(1, 0x2206, &banks_) || !items(3, 0x2207, &wave_archives_) || !items(5, 0x2208, &groups_) || !items(4, 0x2204, &sound_groups_)) {
        clear();
        return CsarStatus::BadInfo;
    }
    if (!read_table(b, table_at[2], 0x2209, &pos)) { clear(); return CsarStatus::BadInfo; }
    players_.resize(pos.size());
    for (size_t i = 0; i < pos.size(); i++) {
        if (pos[i] == UINT64_MAX || !b.has(pos[i], 8)) { clear(); return CsarStatus::BadInfo; }
        CsarPlayer& pl = players_[i];
        pl.playable = b.u32(pos[i]);
        const uint32_t flags = b.u32(pos[i] + 4);
        if (flags >> 1 & 1) {   // optional value 1 (0x0056D40C): after the word, one word per flag set up to and with it
            const uint64_t at = pos[i] + 4 + 4 * (uint64_t)((flags & 1) + 1);
            if (!b.has(at, 4)) { clear(); return CsarStatus::BadInfo; }
            pl.heap_size = b.u32(at);
        }
    }

    if (!read_table(b, table_at[0], 0x2200, &pos)) { clear(); return CsarStatus::BadInfo; }
    sounds_.resize(pos.size());
    for (size_t i = 0; i < pos.size(); i++) {
        const uint64_t p = pos[i];
        if (p == UINT64_MAX || !b.has(p, 0x18)) { clear(); return CsarStatus::BadInfo; }
        CsarSound& s = sounds_[i];
        s.file_id = b.u32(p);
        s.player_id = b.u32(p + 4);
        s.volume = data[p + 8];
        s.flags = b.u32(p + 0x14);
        // 0x0056D40C: optional value `bit` follows the word at +4k, k counting the word's set bits up to and with it.
        auto option = [&](uint32_t bit, uint32_t* v) {
            if (!(s.flags >> bit & 1)) return true;
            uint64_t k = 0;
            for (uint32_t i = 0; i <= bit; i++) k += s.flags >> i & 1;
            if (!b.has(p + 0x14 + 4 * k, 4)) return false;
            *v = b.u32(p + 0x14 + 4 * k);
            return true;
        };
        uint32_t v11 = 0;
        uint32_t v2 = 0x40;
        if (!option(31, &s.user_param) || !option(30, &s.user_word) || !option(0x11, &v11) || !option(2, &v2)) { clear(); return CsarStatus::BadInfo; }
        if (s.flags >> 2 & 1) {
            s.player_priority = uint8_t(v2);
            s.actor_player = uint8_t(v2 >> 8);
        }
        s.has_user_param = s.flags >> 31 & 1;
        s.track_byte = uint8_t(v11 & 1);   // 0x0056B928
        if (s.flags >> 8 & 1) {
            uint32_t off = 0;
            if (!option(8, &off) || !b.has(p + off, 10)) { clear(); return CsarStatus::BadInfo; }
            s.has_3d = true;
            s.d3_flags = b.u32(p + off);
            const uint32_t ratio = b.u32(p + off + 4);
            std::memcpy(&s.d3_ratio, &ratio, 4);
            s.d3_curve = data[p + off + 8];
            s.d3_m09 = data[p + off + 9];
        }
        const uint16_t dt = b.u16(p + 0xC);
        if (dt < 0x2201 || dt > 0x2203) { clear(); return CsarStatus::BadInfo; }
        s.kind = (SoundKind)(dt - 0x2200);
        if (s.kind == SoundKind::Wave) {
            const uint64_t at = p + b.u32(p + 0x10);
            if (!b.has(at, 4)) { clear(); return CsarStatus::BadInfo; }
            s.detail = b.u32(at);
        } else if (s.kind == SoundKind::Stream) {
            // The detail (docs/sound.md): the track count at +0x20, then a reference to each track's entry (relative to +0x20). A track
            // entry is volume, pan, span and a flags byte, a reference to a byte table (a count and the channel numbers) at +4, and a
            // reference to its sends (main, A, B) at +0xC. Anything that does not fit leaves the sound without tracks.
            const uint64_t at = p + b.u32(p + 0x10);
            if (b.has(at, 0x24)) {
                const uint32_t nt = b.u32(at + 0x20);
                bool ok = nt >= 1 && nt <= 4 && b.has(at + 0x24, (uint64_t)nt * 8);
                std::vector<CsarStreamTrack> tr;
                for (uint32_t k = 0; ok && k < nt; k++) {
                    const uint64_t ti = at + 0x20 + b.u32(at + 0x24 + 8 * (uint64_t)k + 4);
                    const uint64_t bt = ti + b.u32(ti + 8);
                    const uint64_t sd = ti + b.u32(ti + 0x10);
                    if (!b.has(ti, 0x17) || !b.has(bt, 4) || !b.has(sd, 4)) { ok = false; break; }
                    const uint32_t nc = b.u32(bt);
                    if (nc < 1 || nc > 2 || !b.has(bt + 4, nc)) { ok = false; break; }
                    CsarStreamTrack t;
                    t.volume = data[ti];
                    t.pan = data[ti + 1];
                    t.span = data[ti + 2];
                    t.send_main = data[sd];
                    t.send_a = data[sd + 1];
                    t.send_b = data[sd + 2];
                    t.lowpass_freq = data[ti + 0x14];
                    t.biquad_type = data[ti + 0x15];
                    t.biquad_value = data[ti + 0x16];
                    for (uint32_t q = 0; q < nc; q++) t.channels.push_back(data[bt + 4 + q]);
                    tr.push_back(t);
                }
                if (ok) s.tracks = tr;
                // the sound's own sends: the reference at +0x10 (type 0x220F) to main, A and B
                if (b.u16(at + 0x10) == 0x220F) {
                    const uint64_t sd = at + b.u32(at + 0x14);
                    if (b.has(sd, 3)) { s.send_main = data[sd]; s.send_a = data[sd + 1]; s.send_b = data[sd + 2]; }
                }
            }
        } else if (s.kind == SoundKind::Sequence) {
            // The detail: a reference to the bank table (+0), the track mask (+8), the start offset (+0x10), then the priority and
            // the release flag as two bytes (+0x14). The bank table is a count and one item id per bank.
            const uint64_t at = p + b.u32(p + 0x10);
            if (!b.has(at, 0x18)) { clear(); return CsarStatus::BadInfo; }
            s.seq_alloc_mask = b.u32(at + 8);
            s.seq_start = b.u32(at + 0x10);
            s.seq_priority = data[at + 0x14];
            s.seq_release_fix = data[at + 0x15] != 0;
            const uint64_t bt = at + b.u32(at + 4);
            if (b.has(bt, 4)) {
                const uint32_t nb = b.u32(bt);
                if (nb <= 8 && b.has(bt + 4, (uint64_t)nb * 4))
                    for (uint32_t k = 0; k < nb; k++) s.seq_banks.push_back(b.u32(bt + 4 + 4 * (uint64_t)k));
            }
        }
    }

    d_ = data;
    n_ = size;
    sound_names_.assign(sounds_.size(), std::string());
    for (const auto& kv : names_)
        if (item_type(kv.second) == kItemSound && item_index(kv.second) < sound_names_.size()) sound_names_[item_index(kv.second)] = kv.first;

    // ---- files held only by groups: each group is a CGRP file listing {file id, offset, size} into its own FILE block
    for (const CsarItem& g : groups_) {
        CsarFileView gv;
        if (g.file_id >= files_.size() || files_[g.file_id].kind != CsarFile::Internal) continue;
        gv.data = data + files_[g.file_id].offset;
        gv.size = (size_t)files_[g.file_id].size;
        const Buf gb{gv.data, gv.size};
        Sec gi, gf;
        if (gv.size < 0x14 || memcmp(gv.data, "CGRP", 4) != 0 || gb.u16(4) != 0xFEFF || !find_sec(gb, 0x7800, &gi) || !find_sec(gb, 0x7801, &gf)) continue;
        const uint64_t body = (uint64_t)gi.off + 8;
        if (!gb.has(body, 4)) continue;
        const uint32_t n = gb.u32(body);
        if (n > kMaxTable || !gb.has(body + 4, (uint64_t)n * 8)) continue;
        for (uint32_t i = 0; i < n; i++) {
            const uint64_t e = body + gb.u32(body + 4 + 8 * (uint64_t)i + 4);
            if (!gb.has(e, 16) || gb.u16(e + 4) != 0x1F00) continue;
            const uint32_t fid = gb.u32(e);
            const uint64_t off = (uint64_t)gf.off + 8 + gb.u32(e + 8), len = gb.u32(e + 12);
            if (!gb.has(off, len) || fid >= files_.size() || files_[fid].kind != CsarFile::InGroup || group_held_.count(fid)) continue;
            CsarFileView v;
            v.data = gv.data + off;
            v.size = (size_t)len;
            group_held_[fid] = v;
        }
    }
    group_files_ = group_held_.size();
    return CsarStatus::Ok;
}

uint32_t Csar::find(const std::string& name) const {
    auto it = names_.find(name);
    return it == names_.end() ? 0xFFFFFFFFu : it->second;
}

const char* Csar::label(uint32_t id) const {
    auto it = labels_.find(id);
    return it == labels_.end() ? nullptr : it->second.c_str();
}

const std::string& Csar::sound_name(size_t index) const {
    static const std::string none;
    return index < sound_names_.size() ? sound_names_[index] : none;
}

bool Csar::file_view(uint32_t file_id, CsarFileView* out) const {
    *out = CsarFileView();
    if (file_id >= files_.size()) return false;
    const CsarFile& f = files_[file_id];
    if (f.kind == CsarFile::Internal) {
        out->data = d_ + f.offset;
        out->size = (size_t)f.size;
        return true;
    }
    if (f.kind == CsarFile::InGroup) {
        auto it = group_held_.find(file_id);
        if (it == group_held_.end()) return false;
        *out = it->second;
        return true;
    }
    return false;
}

// ---- the wave sound data file
namespace {
bool cwsd_open(const uint8_t* file, size_t size, Buf* b, uint64_t* body) {
    *b = Buf{file, size};
    if (!b->has(0, 0x14) || memcmp(file, "CWSD", 4) != 0 || b->u16(4) != 0xFEFF) return false;
    Sec s;
    if (!find_sec(*b, 0x6800, &s) || memcmp(file + s.off, "INFO", 4) != 0) return false;
    *body = (uint64_t)s.off + 8;
    return b->has(*body, 0x10);
}
}  // namespace

uint32_t cwsd_entry_count(const uint8_t* file, size_t size) {
    Buf b{nullptr, 0};
    uint64_t body;
    if (!cwsd_open(file, size, &b, &body) || b.u16(body + 8) != 0x101) return 0;
    const uint64_t t = body + b.u32(body + 12);
    if (!b.has(t, 4)) return 0;
    const uint32_t n = b.u32(t);
    return n > kMaxTable ? 0 : n;
}

bool cwsd_read_entry(const uint8_t* file, size_t size, uint32_t index, CwsdWave* out) {
    *out = CwsdWave();
    Buf b{nullptr, 0};
    uint64_t body;
    if (!cwsd_open(file, size, &b, &body) || b.u16(body) != 0x100 || b.u16(body + 8) != 0x101) return false;
    const uint64_t ids = body + b.u32(body + 4), tab = body + b.u32(body + 12);
    if (!b.has(ids, 4) || !b.has(tab, 4)) return false;
    const uint32_t nid = b.u32(ids), n = b.u32(tab);
    if (n > kMaxTable || nid > kMaxTable || index >= n || !b.has(ids + 4, (uint64_t)nid * 8) || !b.has(tab + 4, (uint64_t)n * 8)) return false;
    const uint64_t q = tab + b.u32(tab + 4 + 8 * (uint64_t)index + 4);
    if (b.u16(tab + 4 + 8 * (uint64_t)index) != 0x4900 || !b.has(q, 0x88)) return false;
    float pitch;
    const uint32_t pb = b.u32(q + 0x20);
    memcpy(&pitch, &pb, 4);
    if (!std::isfinite(pitch) || pitch <= 0.0f) return false;
    // the note: the entry's table at +0x78 (count, then {type 0x4902, offset}); its first word picks a row of the wave id table
    if (b.u32(q + 0x78) == 0 || b.u16(q + 0x7C) != 0x4902) return false;
    const uint64_t note = q + 0x78 + b.u32(q + 0x80);
    if (!b.has(note, 4)) return false;
    const uint32_t row = b.u32(note);
    if (row >= nid) return false;
    out->archive_item = b.u32(ids + 4 + 8 * (uint64_t)row);
    out->wave_index = b.u32(ids + 4 + 8 * (uint64_t)row + 4);
    out->pitch = pitch;
    out->pan = file[q + 0x24];
    return true;
}

bool Csar::resolve_wave(const CsarSound& s, CsarWaveRef* out) const {
    *out = CsarWaveRef();
    CsarFileView v;
    CwsdWave w;
    if (s.kind != SoundKind::Wave || !file_view(s.file_id, &v) || !cwsd_read_entry(v.data, v.size, s.detail, &w)) return false;
    if (item_type(w.archive_item) != kItemWaveArchive || item_index(w.archive_item) >= wave_archives_.size()) return false;
    out->archive_index = item_index(w.archive_item);
    out->wave_index = w.wave_index;
    out->pitch = w.pitch;
    out->pan = w.pan;
    return true;
}

bool Csar::wave_view(const CsarWaveRef& r, CsarFileView* out) const {
    *out = CsarFileView();
    CsarFileView av;
    std::vector<CwarWave> waves;
    if (r.archive_index >= wave_archives_.size() || !file_view(wave_archives_[r.archive_index].file_id, &av)) return false;
    if (cwar_read(av.data, av.size, &waves) != WaveStatus::Ok || r.wave_index >= waves.size() || waves[r.wave_index].size == 0) return false;
    out->data = av.data + waves[r.wave_index].offset;
    out->size = (size_t)waves[r.wave_index].size;
    return true;
}

}  // namespace albw_audio
