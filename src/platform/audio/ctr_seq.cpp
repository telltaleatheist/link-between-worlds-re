// The sequence file reader: docs/sequencer.md has every offset and how each was checked.
#include "ctr_seq.h"

#include <cstring>

namespace albw_audio {
namespace {
constexpr uint32_t kMaxLabels = 1u << 16, kMaxName = 256;
}

void SeqFile::clear() {
    code_ = nullptr;
    code_size_ = 0;
    labels_.clear();
}

bool SeqFile::find_label(const std::string& name, uint32_t* offset) const {
    auto it = labels_.find(name);
    if (it == labels_.end()) return false;
    *offset = it->second;
    return true;
}

SeqStatus SeqFile::parse(const uint8_t* d, size_t n) {
    clear();
    auto has = [&](uint64_t off, uint64_t len) { return off <= n && len <= n - off; };
    auto u16 = [&](uint64_t o) { return (uint16_t)(d[o] | d[o + 1] << 8); };
    auto u32 = [&](uint64_t o) { return (uint32_t)d[o] | (uint32_t)d[o + 1] << 8 | (uint32_t)d[o + 2] << 16 | (uint32_t)d[o + 3] << 24; };
    if (n < 0x14) return SeqStatus::Truncated;
    if (memcmp(d, "CSEQ", 4) != 0) return SeqStatus::BadMagic;
    if (u16(4) != 0xFEFF) return SeqStatus::BadBom;
    const uint32_t blocks = u16(0x10);
    if (blocks > 8 || !has(0x14, (uint64_t)blocks * 12)) return SeqStatus::BadBlock;
    uint64_t data_off = 0, data_size = 0, lab_off = 0, lab_size = 0;
    bool got_data = false, got_lab = false;
    for (uint32_t i = 0; i < blocks; i++) {
        const uint64_t r = 0x14 + 12 * (uint64_t)i;
        if (u16(r) == 0x5000) { data_off = u32(r + 4); data_size = u32(r + 8); got_data = true; }
        if (u16(r) == 0x5001) { lab_off = u32(r + 4); lab_size = u32(r + 8); got_lab = true; }
    }
    if (!got_data || !has(data_off, data_size) || data_size < 8 || memcmp(d + data_off, "DATA", 4) != 0) return SeqStatus::BadBlock;
    const uint64_t code = data_off + 8, code_size = data_size - 8;
    std::map<std::string, uint32_t> labels;
    if (got_lab) {
        if (!has(lab_off, lab_size) || lab_size < 12 || memcmp(d + lab_off, "LABL", 4) != 0) return SeqStatus::BadLabels;
        const uint64_t body = lab_off + 8;
        const uint32_t count = u32(body);
        if (count > kMaxLabels || !has(body + 4, (uint64_t)count * 8)) return SeqStatus::BadLabels;
        for (uint32_t i = 0; i < count; i++) {
            const uint64_t rec = body + u32(body + 4 + 8 * (uint64_t)i + 4);
            if (!has(rec, 12) || u16(rec) != 0x1F00) return SeqStatus::BadLabels;
            const uint32_t at = u32(rec + 4), len = u32(rec + 8);
            if (len == 0 || len > kMaxName || !has(rec + 12, len) || at > code_size) return SeqStatus::BadLabels;
            labels[std::string((const char*)d + rec + 12, len - 1)] = at;   // the stored length counts the NUL
        }
    }
    code_ = d + code;
    code_size_ = (size_t)code_size;
    labels_.swap(labels);
    return SeqStatus::Ok;
}

}  // namespace albw_audio
