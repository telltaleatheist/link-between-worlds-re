#include "save_progress.h"

#include <algorithm>
#include <vector>

namespace albw_system {

uint32_t save_crc32(const uint8_t* data, size_t n) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        crc ^= data[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

namespace {

// Block byte 1 is the maximum life in quarter hearts (0x001DF478 writes 12 for a new game; the file-select 0x0047F9CC shows byte >> 2 hearts).
int hearts_of(uint8_t quarters) { return std::clamp<int>(quarters / 4, 3, 20); }

// An item byte (block + 8 + id, loaded by 0x002554A0, which resets a value of 6 or more to 0): 0 none, 1 and 2 owned at the first level, 3 to 5 a
// higher level. Our two-level reading for matching.
uint8_t level_of(uint8_t v) {
    if (v == 0 || v >= 6) return 0;
    return v <= 2 ? 1 : 2;
}

// Sword and clothes are item bytes 0 and 31 with values 2 to 5 (0x00537B38 maps the sword's 2, 3, 4, 5 to levels 0 to 3; 0x002554A0 keeps item 31 only
// in 2 to 5). Anything else is the lowest tier.
int tier_of(uint8_t v) { return (v >= 2 && v <= 5) ? std::min(v - 2, 2) : 0; }

}  // namespace

Progress progress_from_block(const uint8_t* b) {
    Progress p;
    p.max_hearts = hearts_of(b[1]);
    for (int i = 0; i < kBattleItems; i++) {
        int id = kBattleItemIds[i];
        p.item_level[i] = (id >= 0 && id < kItemCount) ? level_of(b[8 + id]) : 0;
    }
    p.sword = tier_of(b[8 + 0]);
    p.armor = tier_of(b[8 + 31]);
    p.challenges_done = 0;
    return p;
}

SlotStatus read_slot_progress(const uint8_t* slot, size_t n, Progress* out, bool check_crc) {
    *out = Progress();
    if (!slot || n != kSlotSize) return SlotStatus::WrongSize;
    if (check_crc) {
        uint32_t stored = slot[kSlotPart1Crc] | (uint32_t)slot[kSlotPart1Crc + 1] << 8 | (uint32_t)slot[kSlotPart1Crc + 2] << 16 |
                          (uint32_t)slot[kSlotPart1Crc + 3] << 24;
        if (save_crc32(slot, kSlotPart1Crc) != stored) return SlotStatus::BadChecksum;
    }
    *out = progress_from_block(slot + kPlayerBlock);
    return SlotStatus::Ok;
}

std::function<Progress()> make_progress_source(std::function<bool(std::vector<uint8_t>*)> fetch) {
    return [fetch]() {
        Progress p;
        std::vector<uint8_t> bytes;
        if (fetch && fetch(&bytes)) read_slot_progress(bytes.data(), bytes.size(), &p);
        return p;
    };
}

}  // namespace albw_system
