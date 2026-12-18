#include "game_coins.h"

namespace albw_system {

namespace {

uint16_t countOf(const std::array<uint8_t, kRecordSize>& record) {
    return static_cast<uint16_t>(record[4] | (record[5] << 8));   // +0x04, the coin count
}

}  // namespace

uint32_t GameCoins::read(uint16_t* count) {
    *count = countOf(coins_->read_file());
    return kResultOk;
}

uint32_t GameCoins::spend(uint16_t* count, uint16_t amount) {
    std::array<uint8_t, kRecordSize> record = coins_->read_file();
    const uint16_t have = countOf(record);
    if (amount > have)
        return kResultNotEnough;
    const uint16_t left = static_cast<uint16_t>(have - amount);
    record[4] = static_cast<uint8_t>(left);
    record[5] = static_cast<uint8_t>(left >> 8);
    coins_->write_file(record.data(), record.size());
    *count = left;
    return kResultOk;
}

}  // namespace albw_system
