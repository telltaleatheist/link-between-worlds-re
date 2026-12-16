// The instrument bank reader: docs/sequencer.md has every offset, the game addresses behind them and how each was checked.
#include "ctr_bank.h"

#include <cstring>

namespace albw_audio {
namespace {
constexpr uint32_t kMaxPrograms = 1u << 16, kMaxWaves = 1u << 20;
constexpr uint16_t kSelDirect = 0x6000, kSelRange = 0x6001, kSelIndex = 0x6002;   // game 0x56ED08
constexpr uint16_t kProgramRegion = 0x5900;   // game 0x56EDBC; 0x5903 is an empty program
}  // namespace

void Bank::clear() {
    d_ = nullptr;
    n_ = 0;
    info_ = programs_at_ = waves_at_ = 0;
    programs_ = waves_ = 0;
}

BankStatus Bank::parse(const uint8_t* data, size_t size) {
    clear();
    d_ = data;
    n_ = size;
    auto fail = [&](BankStatus s) { clear(); return s; };
    if (size < 0x28) return fail(BankStatus::Truncated);
    if (memcmp(data, "CBNK", 4) != 0) return fail(BankStatus::BadMagic);
    if (u16(4) != 0xFEFF) return fail(BankStatus::BadBom);
    const uint32_t blocks = u16(0x10);
    if (blocks > 8 || !has(0x14, (uint64_t)blocks * 12)) return fail(BankStatus::BadBlock);
    uint64_t off = 0, sz = 0;
    bool found = false;
    for (uint32_t i = 0; i < blocks && !found; i++) {
        const uint64_t r = 0x14 + 12 * (uint64_t)i;
        if (u16(r) == 0x5800) { off = u32(r + 4); sz = u32(r + 8); found = true; }
    }
    if (!found || !has(off, sz) || sz < 0x18 || memcmp(data + off, "INFO", 4) != 0) return fail(BankStatus::BadBlock);
    info_ = off + 8;
    // Two references: the wave table (0x100) and the program table (0x101).
    if (u16(info_) != 0x100 || u16(info_ + 8) != 0x101) return fail(BankStatus::BadInfo);
    waves_at_ = info_ + u32(info_ + 4);
    programs_at_ = info_ + u32(info_ + 0xC);
    if (!has(waves_at_, 4) || !has(programs_at_, 4)) return fail(BankStatus::BadInfo);
    waves_ = u32(waves_at_);
    programs_ = u32(programs_at_);
    if (waves_ > kMaxWaves || programs_ > kMaxPrograms || !has(waves_at_ + 4, (uint64_t)waves_ * 8) || !has(programs_at_ + 4, (uint64_t)programs_ * 8))
        return fail(BankStatus::BadInfo);
    return BankStatus::Ok;
}

bool Bank::select(uint64_t ref, uint32_t value, uint64_t* node) const {
    if (!has(ref, 8)) return false;
    const uint16_t type = u16(ref);
    const uint64_t r2 = ref + u32(ref + 4);   // wrap-safe: ref is inside the file and the offset is 32-bit
    if (!has(r2, 4)) return false;
    uint64_t target;
    if (type == kSelDirect) {
        if (!has(r2, 8)) return false;
        target = r2 + u32(r2 + 4);
    } else if (type == kSelRange) {
        const uint32_t count = u32(r2);
        const uint64_t aligned = ((uint64_t)count + 3) & ~(uint64_t)3;
        if (!has(r2 + 4, aligned + (uint64_t)count * 8)) return false;
        uint32_t i = 0;
        while (i < count && d_[r2 + 4 + i] < value) i++;   // the first upper key at or above the value
        if (i >= count) return false;
        target = r2 + u32(r2 + 4 + aligned + 8 * (uint64_t)i + 4);
    } else if (type == kSelIndex) {
        if (!has(r2, 4)) return false;
        const uint32_t lo = d_[r2], hi = d_[r2 + 1];
        if (value < lo || value > hi || !has(r2 + 4, (uint64_t)(hi - lo + 1) * 8)) return false;
        target = r2 + u32(r2 + 4 + 8 * (uint64_t)(value - lo) + 4);
    } else {
        return false;
    }
    if (!has(target, 8)) return false;
    *node = target;
    return true;
}

bool Bank::find(uint32_t program, uint32_t key, uint32_t velocity, BankRegion* out) const {
    if (!d_ || program >= programs_) return false;
    const uint64_t pe = programs_at_ + 4 + 8 * (uint64_t)program;
    if (u16(pe) != kProgramRegion) return false;   // 0x5903 is an empty program
    const uint64_t inst = programs_at_ + u32(pe + 4);
    uint64_t keynode, region;
    if (!select(inst, key, &keynode) || !select(keynode, velocity, &region)) return false;
    // The region: the wave's row in the wave table, then a presence mask and the fields it names, in order (game 0x56D40C: field
    // n is the word after the mask, counting only the fields whose bits are set below and at n).
    if (!has(region, 8)) return false;
    const uint32_t row = u32(region);
    const uint32_t mask = u32(region + 4);
    if (row >= waves_) return false;
    const uint64_t w = waves_at_ + 4 + 8 * (uint64_t)row;
    BankRegion r;
    r.wave_archive_item = u32(w);
    r.wave_index = u32(w + 4);
    if (r.wave_index == 0xFFFFFFFFu) return false;
    auto field = [&](int n, uint32_t* v) {
        if (!(mask >> n & 1)) return false;
        int idx = 0;
        for (int b = 0; b <= n; b++) idx += mask >> b & 1;
        const uint64_t at = region + 4 + 4 * (uint64_t)idx;
        if (!has(at, 4)) return false;
        *v = u32(at);
        return true;
    };
    uint32_t v;
    if (field(0, &v)) r.root_key = v & 0xFF;
    if (field(1, &v)) r.volume = v & 0xFF;
    if (field(2, &v)) r.pan = v & 0xFF;
    if (field(3, &v)) memcpy(&r.tune, &v, 4);   // the game reads the float only when its bit is set
    if (field(4, &v)) { r.ignore_note_off = (v & 0xFF) != 0; r.flag_b = v >> 8 & 0xFF; r.flag_c = v >> 16 & 0xFF; }
    if (field(9, &v)) {
        // an offset from the region to a reference whose own offset leads to the five envelope bytes
        const uint64_t ref = region + v;
        if (!has(ref, 8)) return false;
        const uint64_t e = ref + u32(ref + 4);
        if (!has(e, 5)) return false;
        r.attack = d_[e]; r.decay = d_[e + 1]; r.sustain = d_[e + 2]; r.hold = d_[e + 3]; r.release = d_[e + 4];
    }
    *out = r;
    return true;
}

}  // namespace albw_audio
