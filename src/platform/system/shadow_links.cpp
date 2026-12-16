#include "shadow_links.h"

#include <algorithm>
#include <cstring>

#include "../../game/streetpass/bounty_rule.h"

namespace albw_system {

using albw_fs::SaveStatus;

const int kBattleItemIds[kBattleItems] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17};
const char* const kShadowLinksTable = "shadow_links";
static const char* const kFileName = "ShadowLinks.bin";

// ---- the seeded generator (splitmix64: the same on every platform) ----------------------------------------------------------------
namespace {
struct Rng {
    uint64_t s;
    uint64_t next() {
        uint64_t z = (s += 0x9E3779B97F4A7C15ull);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
        return z ^ (z >> 31);
    }
    int below(int n) { return n <= 1 ? 0 : (int)(next() % (uint64_t)n); }
};
void put32(uint8_t* p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
uint32_t get32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
}  // namespace

// ---- settings ----------------------------------------------------------------------------------------------------------------------

ShadowLinksConfig shadow_links_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems_out) {
    ShadowLinksConfig c;
    std::vector<std::string> problems;
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 13, "shadow_links.") != 0) continue;
        const albw_input::TomlValue& v = kv.second;
        if (kv.first == "shadow_links.enabled") {
            if (v.type == albw_input::TomlValue::kBool) c.enabled = v.flag;
            else problems.push_back("shadow_links.enabled: expected true or false; kept " + std::string(c.enabled ? "true" : "false"));
        } else if (kv.first == "shadow_links.minutes_per_arrival" || kv.first == "shadow_links.max_signs") {
            const bool minutes = kv.first == "shadow_links.minutes_per_arrival";
            const long long hi = minutes ? 1440 : kGameMaxSigns;
            int* dst = minutes ? &c.minutes_per_arrival : &c.max_signs;
            if (v.type == albw_input::TomlValue::kInt && v.num >= 1 && v.num <= hi) *dst = (int)v.num;
            else problems.push_back(kv.first + ": expected a whole number from 1 to " + std::to_string(hi) + "; kept " + std::to_string(*dst));
        } else {
            problems.push_back(kv.first + ": unknown key, ignored");
        }
    }
    if (problems_out) *problems_out = problems;
    return c;
}

ShadowLinksConfig parse_shadow_links_config(const std::string& text, std::vector<std::string>* problems) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p;
    ShadowLinksConfig c = shadow_links_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors) p.push_back(e);
    if (problems) *problems = p;
    return c;
}

std::string shadow_links_default_settings_section() {
    ShadowLinksConfig d;
    return "# ---- Shadow Links (StreetPass). Offline, challengers arrive in StreetPass Meadow as you play, under invented names.\n"
           "[shadow_links]\n"
           "# Turn the arrivals off by setting this to false. Shadow Links already waiting stay.\n"
           "enabled = true\n"
           "# Minutes the game is actually running for each new challenger (1 to 1440). A paused game counts nothing.\n"
           "minutes_per_arrival = " + std::to_string(d.minutes_per_arrival) + "\n"
           "# No new challenger arrives while this many are waiting (1 to 20, the most the Meadow shows).\n"
           "max_signs = " + std::to_string(d.max_signs) + "\n";
}

// ---- the challengers ---------------------------------------------------------------------------------------------------------------

void record_of(const ShadowLinkFields& f, uint8_t r[0x40]) {
    memset(r, 0, 0x40);
    r[8] = (uint8_t)(f.hearts * 4);   // health in quarter hearts (0x005583F8 counts what is above 12, the 3 hearts everyone starts with)
    r[10] = (uint8_t)f.part_a;
    r[11] = (uint8_t)f.part_b;
    if (f.item_a) { r[0xc] = f.mode_a == 2 ? 2 : 1; r[0xe] = (uint8_t)f.item_a; }
    if (f.item_b) { r[0xd] = f.mode_b == 2 ? 2 : 1; r[0xf] = (uint8_t)f.item_b; }
}

Challenger make_challenger(const Progress& p, uint64_t seed, uint32_t index, const std::u16string& name) {
    Rng rng{seed ^ ((uint64_t)(index + 1) * 0xA24BAED4963EE407ull)};
    rng.next();
    Challenger c;
    ShadowLinkFields& f = c.fields;
    const int mine = std::min(std::max(p.max_hearts, 3), 20);
    const int lo = std::max(3, mine - 2), hi = std::min(20, mine + 2);
    f.hearts = lo + rng.below(hi - lo + 1);
    const int sword = std::min(std::max(p.sword, 0), 2), armor = std::min(std::max(p.armor, 0), 2);
    f.part_a = sword + rng.below(std::min(2, sword + 1) - sword + 1);
    f.part_b = armor + rng.below(std::min(2, armor + 1) - armor + 1);
    // the items the player owns, and the first one not owned yet
    int cand[kBattleItems], n = 0, beyond = -1;
    for (int i = 0; i < kBattleItems; i++) {
        if (p.item_level[i] > 0) cand[n++] = i;
        else if (beyond < 0) beyond = i;
    }
    if (beyond >= 0) cand[n++] = beyond;
    auto set_item = [&](int slot, int idx) {
        const int owned = std::min<int>(p.item_level[idx], 2);
        const int level = owned == 0 ? 1 : std::min(2, owned + rng.below(2));
        const int id = kBattleItemIds[idx];
        const int mode = id <= 11 ? level : 1;   // the validator checks an item below 12 only when the mode is not 1 (docs/streetpass.md)
        if (slot == 0) { f.item_a = id; f.mode_a = mode; } else { f.item_b = id; f.mode_b = mode; }
    };
    const int first = rng.below(n);
    set_item(0, cand[first]);
    if (n >= 2) {
        int second = rng.below(n - 1);
        if (second >= first) second++;
        set_item(1, cand[second]);
    } else {
        f.item_b = 0;
        f.mode_b = 1;
    }
    f.challenges = rng.below(std::min(50, std::max(p.challenges_done, 0) + 3) + 1);
    f.name = name;
    uint8_t rec[0x40];
    record_of(f, rec);
    c.bounty = albw::shadow_bounty(rec);
    return c;
}

// ---- the names ---------------------------------------------------------------------------------------------------------------------

static std::u16string utf8_to_u16(const std::string& s) {
    std::u16string out;
    for (size_t i = 0; i < s.size();) {
        const uint8_t b = (uint8_t)s[i];
        uint32_t cp = b;
        int extra = 0;
        if (b >= 0xF0) { cp = b & 7; extra = 3; } else if (b >= 0xE0) { cp = b & 15; extra = 2; } else if (b >= 0xC0) { cp = b & 31; extra = 1; }
        for (int k = 1; k <= extra && i + k < s.size(); k++) cp = (cp << 6) | ((uint8_t)s[i + k] & 63);
        i += 1 + extra;
        if (cp >= 0x10000) { cp -= 0x10000; out += (char16_t)(0xD800 + (cp >> 10)); out += (char16_t)(0xDC00 + (cp & 0x3FF)); }
        else out += (char16_t)cp;
    }
    return out;
}

std::vector<std::u16string> load_shadow_names(const albw_text::StringTable& table) {
    std::vector<std::u16string> names;
    for (int i = 1; i <= kMaxNames; i++) {
        char key[32];
        snprintf(key, sizeof key, "shadow.name_%03d", i);
        if (!table.has_key(key)) break;
        names.push_back(utf8_to_u16(table.get(key)));
    }
    return names;
}

std::u16string pick_shadow_name(const std::vector<std::u16string>& names, uint64_t seed, uint32_t n) {
    if (names.empty()) return u"Shadow";
    const uint32_t count = (uint32_t)names.size(), round = n / count, k = n % count;
    std::vector<uint32_t> perm(count);
    for (uint32_t i = 0; i < count; i++) perm[i] = i;
    Rng rng{seed ^ ((uint64_t)(round + 1) * 0xD1B54A32D192ED03ull)};
    for (uint32_t i = count - 1; i > 0; i--) std::swap(perm[i], perm[(uint32_t)(rng.next() % (i + 1))]);
    return names[perm[k]];
}

uint64_t shadow_seed_from_bytes(const uint8_t* data, size_t n) {
    uint64_t h = 0xCBF29CE484222325ull;
    for (size_t i = 0; i < n; i++) { h ^= data[i]; h *= 0x100000001B3ull; }
    return h;
}

// ---- the arrivals ------------------------------------------------------------------------------------------------------------------

ShadowLinks::ShadowLinks(const ShadowLinksConfig& config, StreetPassBox* box, std::vector<std::u16string> names)
    : cfg_(config), box_(box), names_(std::move(names)) {
    cfg_.minutes_per_arrival = std::min(std::max(cfg_.minutes_per_arrival, 1), 1440);
    cfg_.max_signs = std::min(std::max(cfg_.max_signs, 1), kGameMaxSigns);
    per_ = (uint64_t)cfg_.minutes_per_arrival * 60 * 60;   // logic steps of 1/60 s
    progress_ = [] { return Progress(); };
}

const char* ShadowLinks::file_name() { return kFileName; }

// The saved file: "SLK1", arrivals (u32), part-way steps (u32), the low 32 bits of the save's seed (u32), CRC-32 of those 16 bytes (u32).
bool ShadowLinks::saved_file_ok(const std::string& name, const uint8_t* data, size_t n) {
    if (name != kFileName) return true;
    return n == kSavedSize && memcmp(data, "SLK1", 4) == 0 && get32(data + 16) == albw_fs::save_crc32(data, 16);
}

SaveStatus ShadowLinks::load(albw_fs::SaveStore* store, uint64_t seed) {
    store_ = store;
    seed_ = seed;
    store_->set_validator([](const std::string& name, const uint8_t* d, size_t n) {
        return ShadowLinks::saved_file_ok(name, d, n) && StreetPassBox::saved_file_ok(name, d, n) && albw_fs::game_save_file_ok(name, d, n);   // the box's file is bound to the same store
    });
    albw_fs::SaveReadResult r;
    SaveStatus st = store_->read(kFileName, &r);
    arrivals_ = 0;
    remainder_ = 0;
    if (st == SaveStatus::Ok && r.data.size() == kSavedSize) {
        if (get32(r.data.data() + 12) == (uint32_t)seed) {   // another save's file starts over
            arrivals_ = get32(r.data.data() + 4);
            remainder_ = get32(r.data.data() + 8);
            if (remainder_ >= per_) remainder_ = 0;
        } else {
            dirty_ = true;
        }
        return SaveStatus::Ok;
    }
    if (st == SaveStatus::NotFound || st == SaveStatus::Corrupt) { dirty_ = true; return SaveStatus::Ok; }
    return st;
}

SaveStatus ShadowLinks::save() {
    if (!store_) return SaveStatus::NotOpen;
    uint8_t b[kSavedSize];
    memcpy(b, "SLK1", 4);
    put32(b + 4, arrivals_);
    put32(b + 8, (uint32_t)remainder_);
    put32(b + 12, (uint32_t)seed_);
    put32(b + 16, albw_fs::save_crc32(b, 16));
    SaveStatus st = SaveStatus::Ok;
    if (!store_->exists(kFileName)) {
        st = store_->create(kFileName, kSavedSize);
        if (st == SaveStatus::Exists) st = SaveStatus::Ok;
    }
    if (st == SaveStatus::Ok) st = store_->write(kFileName, 0, b, kSavedSize);
    if (st == SaveStatus::Ok) st = store_->commit();
    else store_->rollback();
    dirty_ = st != SaveStatus::Ok;
    return st;
}

SaveStatus ShadowLinks::flush() { return dirty_ ? save() : SaveStatus::Ok; }

void ShadowLinks::earn(uint64_t steps) {
    if (!cfg_.enabled) return;
    remainder_ += steps;
    bool changed = false;
    while (remainder_ >= per_) {
        remainder_ -= per_;
        changed = true;
        if (box_->count() >= (size_t)cfg_.max_signs) continue;   // the Meadow is full: that arrival is not made up later
        const uint32_t index = arrivals_;
        const Challenger c = make_challenger(progress_(), seed_, index, pick_shadow_name(names_, seed_, index));
        arrivals_++;
        save();   // counted first: a crash between the two loses one arrival rather than repeating it
        if (box_->add_shadow_link(c.fields) != AddStatus::Ok) { /* the body was refused: it is not queued */ }
        changed = false;
    }
    if (changed) save();
}

void ShadowLinks::advance(uint64_t steps) { earn(steps); }

void ShadowLinks::advance_to(uint64_t steps_run) {
    if (!have_base_) { have_base_ = true; base_ = steps_run; return; }
    if (steps_run <= base_) return;
    const uint64_t d = steps_run - base_;
    base_ = steps_run;
    earn(d);
}

}  // namespace albw_system
