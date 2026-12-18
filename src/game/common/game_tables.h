// The one place the game's own tables read from the player's code.bin live (docs/native-objects.md, "The game's tables
// from code.bin"): the platform layer fills them once from the player's ExeFS code, and the tests from ALBW_CODE_BIN.
// Each is read a byte at a time, so the host's byte order doesn't matter. Nothing here is ever in the repository.
#ifndef ALBW_GAME_COMMON_GAME_TABLES_H
#define ALBW_GAME_COMMON_GAME_TABLES_H

#include <cstddef>
#include <cstdint>

namespace albw {

// One row of sead's atan table: the angle (a full turn is 2^32) at the row's start and its slope over the row.
struct AtanRow {
    uint32_t base;
    float slope;
};

struct GameTables {
    AtanRow atan[129];        // 0x006C53D8: atan(i / 128) for i from 0 to 128 (the last row's base is 0x20000000, 45 degrees)
    uint32_t filterSizes[3];  // 0x00716150: nn::snd's reverb's default comb and all-pass lengths, in samples
};

// Fills the tables from the player's code.bin (the code segment mapped at 0x00100000); false if it is too short.
bool loadGameTables(const uint8_t* code, std::size_t size);
// The tables; with none loaded the program stops (a set-up error, not the game's).
const GameTables& gameTables();
bool gameTablesLoaded();

}  // namespace albw

#endif
