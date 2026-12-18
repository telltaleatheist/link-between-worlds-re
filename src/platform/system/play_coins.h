// Play Coins (decision #802): the 3DS counted steps; a PC has no pedometer, so a new player starts with 10 coins and each
// 3 minutes of game time adds 1, up to the game's 300. The game keeps its count in a 20-byte file in the console's shared
// extra data ($coin:/gamecoin.dat); this module is that file for the game: it serves the exact bytes and takes the game's
// write-back as spending only. docs/play-coins.md has the evidence. The game reaches it through GameCoins (game_coins.h).
//
// Time comes from the game clock (albw_clock::GameClock::steps_run(), logic steps of 1/60 s), never from wall time, so a
// paused or stalled game earns nothing and a fast screen earns the same. The count and the part-way remainder persist
// through the save store (src/platform/fs/save_store), so neither can be lost.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "../fs/save_store.h"
#include "../input/toml_lite.h"

namespace albw_system {

// The most coins the game holds: the cap 0x12C that the coin code compares against at 003CE164 and 003CE2E4 and stores
// at 003CE44C to 003CE460 (docs/play-coins.md). The config's cap can be lower, never higher.
constexpr int kGameMaxCoins = 300;
constexpr uint32_t kRecordMagic = 0x4F00;        // the first word of the file (003CE4F8, written by 003CE7DC)
constexpr size_t kRecordSize = 0x14;             // the file's size (003CE6EC creates it at 0x14; 003CE480 reads 0x14)
constexpr uint64_t kStepsPerSecond = 60;

struct PlayCoinsConfig {
    int start = 10;               // coins a new player has (key start, 0 to the cap)
    int minutes_per_coin = 3;     // minutes of game time for one coin (key minutes_per_coin, 1 to 1440)
    int cap = kGameMaxCoins;      // most coins that can be earned up to (key cap, 1 to 300)
};

extern const char* const kPlayCoinsTable;   // "play_coins"

// Reads only [play_coins] over the defaults. Unknown keys and bad values are reported in `problems` (when not null); a bad
// value keeps the default. A start above the cap is reported and set to the cap.
PlayCoinsConfig play_coins_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
PlayCoinsConfig parse_play_coins_config(const std::string& text, std::vector<std::string>* problems);
std::string default_settings_section();

enum class WriteResult {
    Ok,            // spending taken and saved
    Unchanged,     // the same count the game was given: nothing to do
    Raised,        // the write would raise the count: refused, nothing changed
    BadRecord,     // not a whole record with the game's magic: refused, nothing changed
    NotSaved,      // spending taken in memory, but the save store failed: flush() retries
};

class PlayCoins {
public:
    explicit PlayCoins(const PlayCoinsConfig& config = PlayCoinsConfig());

    // Binds the store (already open, in the per-user saves folder) and reads the saved state. A missing file, or one the
    // store set aside as damaged, is a new player: the starting coins. Any other failure of the store is returned, and the
    // module runs from the starting coins, still trying to save later. The store must outlive this object.
    albw_fs::SaveStatus load(albw_fs::SaveStore* store);

    // Adds game time: the logic steps the game clock has run in total. The first call sets the baseline; a smaller value
    // adds nothing. Saves when a coin was earned.
    void advance_to(uint64_t steps_run);
    // Adds `steps` logic steps directly.
    void advance(uint64_t steps);

    int coins() const { return coins_; }
    uint64_t remainder_steps() const { return remainder_; }
    uint64_t steps_per_coin() const { return per_coin_; }

    // The pedometer's total as the game reads it (003CDE88 through 003DB6A0): it is served in the file's +8 field so the
    // game's own update (003CE0B4) finds no new steps and earns nothing of its own. The system service that answers the
    // pedometer must return this same value. 0 by default.
    void set_pedometer_total(uint32_t total) { pedometer_ = total; }
    uint32_t pedometer_total() const { return pedometer_; }

    // The 20 bytes the game reads (003CE480). Remembers the count it was given.
    std::array<uint8_t, kRecordSize> read_file();
    // The game's write-back (003CE5EC): only a whole record at offset 0 with the magic is taken, and only as spending:
    // the coins spent are the count last served minus the count written, taken from the current count.
    WriteResult write_file(const uint8_t* data, size_t n);

    // Saves when something changed since the last save.
    albw_fs::SaveStatus flush();
    bool dirty() const { return dirty_; }
    albw_fs::SaveStatus last_save_status() const { return last_save_; }

    // The saved file's name inside the store, and its size.
    static const char* file_name();
    static constexpr size_t kSavedSize = 16;
    static bool saved_file_ok(const std::string& name, const uint8_t* data, size_t n);

private:
    albw_fs::SaveStatus save();
    void earn(uint64_t steps);

    PlayCoinsConfig cfg_;
    uint64_t per_coin_;
    int coins_;
    uint64_t remainder_ = 0;
    uint32_t pedometer_ = 0;
    int served_ = -1;               // the count last given to the game, -1 before the first read
    bool dirty_ = false;
    bool have_base_ = false;
    uint64_t base_ = 0;
    albw_fs::SaveStore* store_ = nullptr;
    albw_fs::SaveStatus last_save_ = albw_fs::SaveStatus::Ok;
};

}  // namespace albw_system
