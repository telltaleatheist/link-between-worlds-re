// Shadow Links that arrive as you play (decisions #806 and #690, docs/streetpass.md section 6). StreetPass needs other people; offline
// the Meadow would stay empty. So one new challenger arrives for each 15 minutes the game has run (the game clock, never wall time), up to
// the game's 20 signs, each under an invented handle from shared/strings.csv, with hearts, upgrades and items drawn from what the player
// has reached and scored by the game's own bounty rule (src/game/streetpass/bounty_rule). A challenger is queued in the StreetPass box as
// the 60-byte body the game's validator (0x00560A68) accepts. The same save and play time always give the same challengers.
//
// What is the game's and what is ours: the bounty rule scores the 0x40-byte battle record; how a received 60-byte body becomes that record
// is not located (docs/streetpass.md section 4), so `record_of` is our reading of it (hearts in quarter hearts at byte 8, the two 0-2 parts
// at bytes 10 and 11, the two items at 0xC to 0xF). The window that matches a challenger to the player, the arrival rate and the names are
// ours too. Not called by the game yet.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "../fs/save_store.h"
#include "../input/toml_lite.h"
#include "../text/string_table.h"
#include "streetpass_box.h"

namespace albw_system {

constexpr int kGameMaxSigns = 20;                      // the Meadow's slot table (0x0023E144, docs/streetpass.md)
constexpr int kBattleItems = 12;                        // the item ids a Shadow Link may carry (the table at 0x00694E87)
extern const int kBattleItemIds[kBattleItems];          // 1 to 9, 15, 16, 17
constexpr int kMaxNames = 1000;

struct ShadowLinksConfig {
    bool enabled = true;                  // key enabled
    int minutes_per_arrival = 15;         // minutes of game time for one arrival (1 to 1440)
    int max_signs = kGameMaxSigns;        // arrivals stop while this many are waiting (1 to 20)
};

extern const char* const kShadowLinksTable;   // "shadow_links"
ShadowLinksConfig shadow_links_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
ShadowLinksConfig parse_shadow_links_config(const std::string& text, std::vector<std::string>* problems);
std::string shadow_links_default_settings_section();

// What the player has reached, read from the save (ALBW-80 fills it): the pieces the matching uses.
struct Progress {
    int max_hearts = 3;                      // 3 to 20
    uint8_t item_level[kBattleItems] = {};   // for each of kBattleItemIds: 0 not owned, 1 or 2 the level owned
    int sword = 0;                           // 0 to 2
    int armor = 0;                           // 0 to 2
    int challenges_done = 0;                 // 0 to 50
};

struct Challenger {
    ShadowLinkFields fields;
    int bounty = 0;       // the game's rule on record_of(fields)
};

// Our reading of how a body fills the battle record (see above). Fills the 0x40 bytes.
void record_of(const ShadowLinkFields& f, uint8_t record[0x40]);

// Draws one challenger for the n-th arrival: hearts within 2 of the player's (3 to 20), each upgrade at the player's level or one above
// (0 to 2), items from the ones the player owns or the first one not yet owned, at the owned level or one above, and a challenge count up
// to three above the player's. Deterministic in (progress, seed, index).
Challenger make_challenger(const Progress& p, uint64_t seed, uint32_t index, const std::u16string& name);

// The names of shared/strings.csv, shadow.name_001, _002, ... until a key is missing (at most kMaxNames), as UTF-16.
std::vector<std::u16string> load_shadow_names(const albw_text::StringTable& table);
// The n-th arrival's name: a shuffle of the whole list for each round of the list's length, seeded; none repeats within a round.
std::u16string pick_shadow_name(const std::vector<std::u16string>& names, uint64_t seed, uint32_t n);

// A seed from bytes of the save (FNV-1a, 64 bits), so each save has its own challengers.
uint64_t shadow_seed_from_bytes(const uint8_t* data, size_t n);

class ShadowLinks {
public:
    ShadowLinks(const ShadowLinksConfig& config, StreetPassBox* box, std::vector<std::u16string> names);

    // Binds the store (open, in the per-user saves folder) and reads the saved state: the arrivals so far and the part-way time. A
    // missing or damaged file is a new game. `seed` is the save's seed (shadow_seed_from_bytes).
    albw_fs::SaveStatus load(albw_fs::SaveStore* store, uint64_t seed);
    // Where the progress comes from each time a challenger is drawn.
    void set_progress_source(std::function<Progress()> source) { progress_ = source; }

    // The logic steps the game clock has run in total (the first call sets the baseline; a smaller value adds nothing).
    void advance_to(uint64_t steps_run);
    void advance(uint64_t steps);          // the same, as a plain amount of game time

    uint32_t arrivals() const { return arrivals_; }
    uint64_t remainder_steps() const { return remainder_; }
    uint64_t steps_per_arrival() const { return per_; }
    albw_fs::SaveStatus flush();
    bool dirty() const { return dirty_; }

    static const char* file_name();
    static constexpr size_t kSavedSize = 20;
    static bool saved_file_ok(const std::string& name, const uint8_t* data, size_t n);

private:
    albw_fs::SaveStatus save();
    void earn(uint64_t steps);

    ShadowLinksConfig cfg_;
    StreetPassBox* box_;
    std::vector<std::u16string> names_;
    std::function<Progress()> progress_;
    uint64_t per_;
    uint64_t seed_ = 0;
    uint32_t arrivals_ = 0;        // challengers made so far (counts the ones the player has already fought)
    uint64_t remainder_ = 0;
    bool dirty_ = false;
    bool have_base_ = false;
    uint64_t base_ = 0;
    albw_fs::SaveStore* store_ = nullptr;
};

}  // namespace albw_system
