#include "play_coins.h"

#include <algorithm>
#include <cstring>

namespace albw_system {

using albw_fs::SaveStatus;

const char* const kPlayCoinsTable = "play_coins";
static const char* const kFileName = "PlayCoins.bin";

static void put16(uint8_t* p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t* p, uint32_t v) { put16(p, v & 0xFFFF); put16(p + 2, v >> 16); }
static uint32_t get16(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8); }
static uint32_t get32(const uint8_t* p) { return get16(p) | (get16(p + 2) << 16); }

PlayCoinsConfig play_coins_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems_out) {
    PlayCoinsConfig c;
    std::vector<std::string> problems;
    auto num = [&](const albw_input::TomlValue& v, long long lo, long long hi, int* dst, const char* key) {
        if (v.type == albw_input::TomlValue::kInt && v.num >= lo && v.num <= hi)
            *dst = (int)v.num;
        else
            problems.push_back(std::string("play_coins.") + key + ": expected a whole number from " + std::to_string(lo) +
                               " to " + std::to_string(hi) + "; kept " + std::to_string(*dst));
    };
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 11, "play_coins.") != 0) continue;   // another module's table
        if (kv.first == "play_coins.start") num(kv.second, 0, kGameMaxCoins, &c.start, "start");
        else if (kv.first == "play_coins.minutes_per_coin") num(kv.second, 1, 1440, &c.minutes_per_coin, "minutes_per_coin");
        else if (kv.first == "play_coins.cap") num(kv.second, 1, kGameMaxCoins, &c.cap, "cap");
        else problems.push_back(kv.first + ": unknown key, ignored");
    }
    if (c.start > c.cap) {
        problems.push_back("play_coins.start: above the cap; set to " + std::to_string(c.cap));
        c.start = c.cap;
    }
    if (problems_out) *problems_out = problems;
    return c;
}

PlayCoinsConfig parse_play_coins_config(const std::string& text, std::vector<std::string>* problems) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p;
    PlayCoinsConfig c = play_coins_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors) p.push_back(e);
    if (problems) *problems = p;
    return c;
}

std::string default_settings_section() {
    PlayCoinsConfig d;
    return "# ---- Play Coins (the hint ghosts charge them). The 3DS earned them by walking; here they come from play time.\n"
           "[play_coins]\n"
           "# Coins a new player starts with (0 up to the cap).\n"
           "start = " + std::to_string(d.start) + "\n"
           "# Minutes the game is actually running for each coin earned (1 to 1440). A paused game earns nothing.\n"
           "minutes_per_coin = " + std::to_string(d.minutes_per_coin) + "\n"
           "# Earning stops here (1 to 300, the most the game can hold).\n"
           "cap = " + std::to_string(d.cap) + "\n";
}

PlayCoins::PlayCoins(const PlayCoinsConfig& config) : cfg_(config) {
    cfg_.cap = std::min(std::max(cfg_.cap, 1), kGameMaxCoins);
    cfg_.minutes_per_coin = std::max(cfg_.minutes_per_coin, 1);
    cfg_.start = std::min(std::max(cfg_.start, 0), cfg_.cap);
    per_coin_ = (uint64_t)cfg_.minutes_per_coin * 60 * kStepsPerSecond;
    coins_ = cfg_.start;
}

const char* PlayCoins::file_name() { return kFileName; }

// The saved file: "PCN1", coins (u16), 0 (u16), remainder in steps (u32), CRC-32 of those 12 bytes (u32).
bool PlayCoins::saved_file_ok(const std::string& name, const uint8_t* data, size_t n) {
    if (name != kFileName) return true;
    if (n != kSavedSize || memcmp(data, "PCN1", 4) != 0) return false;
    if (get32(data + 12) != albw_fs::save_crc32(data, 12)) return false;
    return get16(data + 4) <= (uint32_t)kGameMaxCoins;
}

SaveStatus PlayCoins::load(albw_fs::SaveStore* store) {
    store_ = store;
    store_->set_validator([](const std::string& name, const uint8_t* d, size_t n) {
        return PlayCoins::saved_file_ok(name, d, n) && albw_fs::game_save_file_ok(name, d, n);
    });
    albw_fs::SaveReadResult r;
    SaveStatus st = store_->read(kFileName, &r);
    coins_ = cfg_.start;
    remainder_ = 0;
    if (st == SaveStatus::Ok && r.data.size() == kSavedSize) {
        coins_ = (int)get16(r.data.data() + 4);
        remainder_ = get32(r.data.data() + 8);
        if (remainder_ >= per_coin_) remainder_ = 0;   // saved under a longer interval; start the part-way again
        return SaveStatus::Ok;
    }
    if (st == SaveStatus::NotFound || st == SaveStatus::Corrupt) {
        dirty_ = true;     // a new player: write the file at the first chance
        return SaveStatus::Ok;
    }
    return st;
}

SaveStatus PlayCoins::save() {
    if (!store_) return SaveStatus::NotOpen;
    uint8_t b[kSavedSize];
    memcpy(b, "PCN1", 4);
    put16(b + 4, (uint32_t)coins_);
    put16(b + 6, 0);
    put32(b + 8, (uint32_t)remainder_);
    put32(b + 12, albw_fs::save_crc32(b, 12));
    SaveStatus st = SaveStatus::Ok;
    if (!store_->exists(kFileName)) {
        st = store_->create(kFileName, kSavedSize);
        if (st == SaveStatus::Exists) st = SaveStatus::Ok;
    }
    if (st == SaveStatus::Ok) st = store_->write(kFileName, 0, b, kSavedSize);
    if (st == SaveStatus::Ok) st = store_->commit();
    else store_->rollback();
    last_save_ = st;
    dirty_ = st != SaveStatus::Ok;
    return st;
}

SaveStatus PlayCoins::flush() { return dirty_ ? save() : SaveStatus::Ok; }

void PlayCoins::earn(uint64_t steps) {
    const uint64_t before = remainder_;
    if (coins_ >= cfg_.cap) { remainder_ = 0; dirty_ = dirty_ || before != 0; return; }
    remainder_ += steps;
    uint64_t gain = remainder_ / per_coin_;
    remainder_ %= per_coin_;
    uint64_t room = (uint64_t)(cfg_.cap - coins_);
    if (gain >= room) { gain = room; remainder_ = 0; }
    if (gain) {
        coins_ += (int)gain;
        save();
    } else if (remainder_ != before) {
        dirty_ = true;   // the part-way time, for the next flush
    }
}

void PlayCoins::advance(uint64_t steps) { earn(steps); }

void PlayCoins::advance_to(uint64_t steps_run) {
    if (!have_base_) { have_base_ = true; base_ = steps_run; return; }
    if (steps_run <= base_) return;
    uint64_t d = steps_run - base_;
    base_ = steps_run;
    earn(d);
}

std::array<uint8_t, kRecordSize> PlayCoins::read_file() {
    std::array<uint8_t, kRecordSize> b;
    b.fill(0);
    int shown = std::min(coins_, kGameMaxCoins);
    served_ = shown;
    put32(b.data() + 0x00, kRecordMagic);
    put16(b.data() + 0x04, (uint32_t)shown);    // the coin count
    put16(b.data() + 0x06, 0);                  // coins earned today (the game's own daily limit of 10)
    put32(b.data() + 0x08, pedometer_);         // the step total the game last saw
    put32(b.data() + 0x0C, 0);                  // steps in the day
    put16(b.data() + 0x10, 2000);               // the date of the last update: year, month, day
    b[0x12] = 1;
    b[0x13] = 1;
    return b;
}

WriteResult PlayCoins::write_file(const uint8_t* data, size_t n) {
    if (!data || n != kRecordSize || get32(data) != kRecordMagic) return WriteResult::BadRecord;
    int written = (int)get16(data + 4);
    if (served_ < 0) served_ = std::min(coins_, kGameMaxCoins);
    if (written > served_) return WriteResult::Raised;
    int spent = served_ - written;
    if (spent == 0) return WriteResult::Unchanged;
    coins_ = std::max(coins_ - spent, 0);
    served_ = written;
    return save() == SaveStatus::Ok ? WriteResult::Ok : WriteResult::NotSaved;
}

}  // namespace albw_system
