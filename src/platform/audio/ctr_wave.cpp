// CWAV, CSTM and CWAR readers: docs/sound.md has every offset and how it was checked.
#include "ctr_wave.h"

#include <cstring>

#include "mixer/adpcm.h"

namespace albw_audio {
namespace {

struct Buf {
    const uint8_t* p;
    size_t n;
    bool has(uint64_t off, uint64_t len) const { return off <= n && len <= n - off; }
    uint16_t u16(uint64_t o) const { return (uint16_t)(p[o] | p[o + 1] << 8); }
    uint32_t u32(uint64_t o) const { return (uint32_t)p[o] | (uint32_t)p[o + 1] << 8 | (uint32_t)p[o + 2] << 16 | (uint32_t)p[o + 3] << 24; }
};

// The common header: magic, byte order mark, and the block table (type, offset, size). Returns the status.
struct Block { uint16_t type; uint32_t off, size; };
WaveStatus read_header(const Buf& b, const char magic[4], std::vector<Block>* blocks) {
    blocks->clear();
    if (!b.has(0, 0x14)) return WaveStatus::Truncated;
    if (memcmp(b.p, magic, 4) != 0) return WaveStatus::BadMagic;
    if (b.u16(4) != 0xFEFF) return WaveStatus::BadBom;
    const uint32_t n = b.u16(0x10);
    if (n > 16 || !b.has(0x14, (uint64_t)n * 12)) return WaveStatus::BadBlock;
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t r = 0x14 + 12 * i;
        Block k{b.u16(r), b.u32(r + 4), b.u32(r + 8)};
        if (!b.has(k.off, 8) || (k.size && !b.has(k.off, k.size))) return WaveStatus::BadBlock;
        blocks->push_back(k);
    }
    return WaveStatus::Ok;
}

const Block* find_block(const std::vector<Block>& v, uint16_t type) {
    for (const Block& k : v) if (k.type == type) return &k;
    return nullptr;
}

bool read_adpcm(const Buf& b, uint64_t a, WaveAdpcm* d) {
    if (!b.has(a, 0x2C)) return false;
    for (int k = 0; k < 16; k++) d->coefs[k] = (int16_t)b.u16(a + 2 * k);
    d->pred_scale = b.u16(a + 0x20);
    d->yn1 = (int16_t)b.u16(a + 0x22);
    d->yn2 = (int16_t)b.u16(a + 0x24);
    d->loop_pred_scale = b.u16(a + 0x26);
    d->loop_yn1 = (int16_t)b.u16(a + 0x28);
    d->loop_yn2 = (int16_t)b.u16(a + 0x2A);
    return true;
}

}  // namespace

uint64_t wave_bytes_for(WaveEncoding e, uint64_t samples) {
    switch (e) {
    case WaveEncoding::Pcm8: return samples;
    case WaveEncoding::Pcm16: return samples * 2;
    case WaveEncoding::DspAdpcm: return (samples + 13) / 14 * 8;
    case WaveEncoding::ImaAdpcm: return (samples + 7) / 8 * 4 + 0;   // not decoded; a size for range checks only
    }
    return 0;
}

WaveStatus cwav_read(const uint8_t* file, size_t size, WaveInfo* info) {
    *info = WaveInfo();
    const Buf b{file, size};
    std::vector<Block> blocks;
    WaveStatus st = read_header(b, "CWAV", &blocks);
    if (st != WaveStatus::Ok) return st;
    const Block* ib = find_block(blocks, 0x7000);
    const Block* db = find_block(blocks, 0x7001);
    if (!ib || !db || memcmp(file + ib->off, "INFO", 4) != 0 || memcmp(file + db->off, "DATA", 4) != 0) return WaveStatus::BadBlock;
    const uint64_t body = (uint64_t)ib->off + 8;
    if (!b.has(body, 0x18)) return WaveStatus::BadInfo;
    WaveInfo w;
    const uint8_t enc = file[body];
    if (enc > 3) return WaveStatus::BadInfo;
    w.encoding = (WaveEncoding)enc;
    w.loop = file[body + 1] != 0;
    w.sample_rate = b.u32(body + 4);
    w.loop_start = b.u32(body + 8);
    w.sample_count = b.u32(body + 0xC);
    if (w.sample_count > kWaveMaxSamples) return WaveStatus::TooBig;
    const uint64_t table = body + 0x14;
    if (!b.has(table, 4)) return WaveStatus::BadInfo;
    const uint32_t nch = b.u32(table);
    if (nch == 0 || nch > (uint32_t)kWaveMaxChannels) return WaveStatus::UnsupportedChannels;
    if (!b.has(table + 4, (uint64_t)nch * 8)) return WaveStatus::BadInfo;
    w.channels = (int)nch;
    const uint64_t payload = (uint64_t)db->off + 8;
    const uint64_t bytes = wave_bytes_for(w.encoding, w.sample_count);
    for (uint32_t c = 0; c < nch; c++) {
        const uint64_t entry = table + b.u32(table + 4 + 8 * c + 4);
        if (!b.has(entry, 0x10)) return WaveStatus::BadInfo;
        const uint64_t start = payload + b.u32(entry + 4);
        if (!b.has(start, bytes)) return WaveStatus::Truncated;
        w.channel_start[c] = start;
        if (w.encoding == WaveEncoding::DspAdpcm) {
            if (b.u16(entry + 8) != 0x0300 || !read_adpcm(b, entry + b.u32(entry + 0xC), &w.adpcm[c])) return WaveStatus::BadInfo;
        }
    }
    if (w.loop_start > w.sample_count) w.loop_start = w.sample_count;
    *info = w;
    return WaveStatus::Ok;
}

WaveStatus cstm_read(const uint8_t* file, size_t size, WaveInfo* info) {
    *info = WaveInfo();
    const Buf b{file, size};
    std::vector<Block> blocks;
    WaveStatus st = read_header(b, "CSTM", &blocks);
    if (st != WaveStatus::Ok) return st;
    const Block* ib = find_block(blocks, 0x4000);
    const Block* db = find_block(blocks, 0x4002);
    if (!ib || !db || memcmp(file + ib->off, "INFO", 4) != 0 || memcmp(file + db->off, "DATA", 4) != 0) return WaveStatus::BadBlock;
    WaveInfo w;
    w.stream = true;
    w.has_seek = find_block(blocks, 0x4001) != nullptr;
    w.has_regions = find_block(blocks, 0x4003) != nullptr;
    const uint64_t body = (uint64_t)ib->off + 8;   // references inside INFO are relative to here
    if (!b.has(body, 0x18)) return WaveStatus::BadInfo;
    const uint64_t si = body + b.u32(body + 4), ci = body + b.u32(body + 0x14);
    if (!b.has(si, 0x38)) return WaveStatus::BadInfo;
    const uint8_t enc = file[si];
    if (enc > 3) return WaveStatus::BadInfo;
    w.encoding = (WaveEncoding)enc;
    w.loop = file[si + 1] != 0;
    const uint32_t nch = file[si + 2];
    if (nch == 0 || nch > (uint32_t)kWaveMaxChannels) return WaveStatus::UnsupportedChannels;
    w.channels = (int)nch;
    w.sample_rate = b.u32(si + 4);
    w.loop_start = b.u32(si + 8);
    w.sample_count = b.u32(si + 0xC);
    w.block_count = b.u32(si + 0x10);
    w.block_size = b.u32(si + 0x14);
    w.block_samples = b.u32(si + 0x18);
    w.last_block_size = b.u32(si + 0x1C);
    w.last_block_samples = b.u32(si + 0x20);
    w.last_block_padded = b.u32(si + 0x24);
    w.seek_entry_bytes = b.u32(si + 0x28);
    w.seek_interval = b.u32(si + 0x2C);
    if (w.sample_count > kWaveMaxSamples || w.block_count == 0 || w.block_count > kWaveMaxBlocks) return WaveStatus::TooBig;
    if (w.block_size == 0 || w.last_block_padded < w.last_block_size) return WaveStatus::BadInfo;
    const uint64_t payload = (uint64_t)db->off + 8;
    w.data_start = payload + b.u32(si + 0x34);   // the sample-data reference (type 0x1F00 at +0x30, offset at +0x34)
    const uint64_t need = ((uint64_t)w.block_count - 1) * w.block_size * nch + (uint64_t)w.last_block_padded * nch;
    if (!b.has(w.data_start, need)) return WaveStatus::Truncated;
    if (w.encoding == WaveEncoding::DspAdpcm) {
        if (!b.has(ci, 4)) return WaveStatus::BadInfo;
        const uint32_t n = b.u32(ci);
        if (n < nch || !b.has(ci + 4, (uint64_t)n * 8)) return WaveStatus::BadInfo;
        for (uint32_t c = 0; c < nch; c++) {
            const uint64_t entry = ci + b.u32(ci + 4 + 8 * c + 4);
            if (!b.has(entry, 8) || b.u16(entry) != 0x0300) return WaveStatus::BadInfo;
            if (!read_adpcm(b, entry + b.u32(entry + 4), &w.adpcm[c])) return WaveStatus::BadInfo;
        }
    }
    if (w.loop_start > w.sample_count) w.loop_start = w.sample_count;
    *info = w;
    return WaveStatus::Ok;
}

bool wave_channel_bytes(const WaveInfo& info, const uint8_t* file, size_t size, int channel, uint32_t from_sample, std::vector<uint8_t>* out) {
    out->clear();
    const Buf b{file, size};
    if (channel < 0 || channel >= info.channels || from_sample > info.sample_count) return false;
    if (info.encoding == WaveEncoding::ImaAdpcm) return false;
    if (info.encoding == WaveEncoding::DspAdpcm && from_sample % 14 != 0) return false;
    const uint64_t total = wave_bytes_for(info.encoding, info.sample_count);
    const uint64_t skip = info.encoding == WaveEncoding::DspAdpcm ? (uint64_t)from_sample / 14 * 8
                                                                  : (uint64_t)from_sample * (info.encoding == WaveEncoding::Pcm16 ? 2 : 1);
    if (!info.stream) {
        if (!b.has(info.channel_start[channel], total)) return false;
        out->assign(file + info.channel_start[channel] + skip, file + info.channel_start[channel] + total);
        return true;
    }
    std::vector<uint8_t> all;
    all.reserve((size_t)total);
    for (uint32_t k = 0; k < info.block_count && all.size() < total; k++) {
        const bool last = k + 1 == info.block_count;
        const uint64_t base = info.data_start + (uint64_t)k * info.block_size * info.channels;
        const uint64_t at = base + (uint64_t)channel * (last ? info.last_block_padded : info.block_size);
        uint64_t take = last ? info.last_block_padded : info.block_size;   // the padded size: the unpadded one can stop mid-frame
        if (take > total - all.size()) take = total - all.size();
        if (!b.has(at, take)) return false;
        all.insert(all.end(), file + at, file + at + take);
    }
    if (all.size() < total) return false;
    out->assign(all.begin() + (size_t)skip, all.end());
    return true;
}

bool wave_decode_channel(const WaveInfo& info, const uint8_t* file, size_t size, int channel, std::vector<int16_t>* out) {
    out->clear();
    std::vector<uint8_t> raw;
    if (!wave_channel_bytes(info, file, size, channel, 0, &raw)) return false;
    out->resize(info.sample_count);
    switch (info.encoding) {
    case WaveEncoding::Pcm8:
        for (uint32_t i = 0; i < info.sample_count; i++) (*out)[i] = (int16_t)((int8_t)raw[i] * 256);
        return true;
    case WaveEncoding::Pcm16:
        for (uint32_t i = 0; i < info.sample_count; i++) (*out)[i] = (int16_t)(raw[2 * i] | raw[2 * i + 1] << 8);
        return true;
    case WaveEncoding::DspAdpcm: {
        const WaveAdpcm& a = info.adpcm[channel];
        int16_t y1 = a.yn1, y2 = a.yn2;
        for (uint32_t i = 0; i < info.sample_count; i++) {
            const uint8_t* fr = &raw[(size_t)(i / 14) * 8];
            const unsigned k = i % 14, byte = fr[1 + k / 2], nib = (k & 1) ? (byte & 0xF) : (byte >> 4);
            const int16_t s = mixer::adpcm_sample(a.coefs, fr[0], nib, y1, y2);
            y2 = y1;
            y1 = s;
            (*out)[i] = s;
        }
        return true;
    }
    case WaveEncoding::ImaAdpcm: break;
    }
    out->clear();
    return false;
}

WaveStatus cwar_read(const uint8_t* file, size_t size, std::vector<CwarWave>* waves) {
    waves->clear();
    const Buf b{file, size};
    std::vector<Block> blocks;
    WaveStatus st = read_header(b, "CWAR", &blocks);
    if (st != WaveStatus::Ok) return st;
    const Block* ib = find_block(blocks, 0x6800);
    const Block* fb = find_block(blocks, 0x6801);
    if (!ib || !fb || memcmp(file + ib->off, "INFO", 4) != 0 || memcmp(file + fb->off, "FILE", 4) != 0) return WaveStatus::BadBlock;
    const uint64_t table = (uint64_t)ib->off + 8;
    if (!b.has(table, 4)) return WaveStatus::BadInfo;
    const uint32_t n = b.u32(table);
    if (n > kCwarMaxWaves || !b.has(table + 4, (uint64_t)n * 12)) return WaveStatus::BadInfo;
    const uint64_t payload = (uint64_t)fb->off + 8;
    std::vector<CwarWave> v(n);
    for (uint32_t i = 0; i < n; i++) {
        const uint64_t r = table + 4 + 12 * (uint64_t)i;
        if (b.u16(r) != 0x1F00) continue;   // not stored in this archive
        const uint64_t off = payload + b.u32(r + 4), len = b.u32(r + 8);
        if (!b.has(off, len)) return WaveStatus::Truncated;
        v[i].offset = off;
        v[i].size = len;
    }
    *waves = v;
    return WaveStatus::Ok;
}

}  // namespace albw_audio
