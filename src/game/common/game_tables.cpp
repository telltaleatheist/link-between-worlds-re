// The game's tables from code.bin (game_tables.h).
#include "game/common/game_tables.h"

#include <cstring>

#include "game/common/not_ported.h"

namespace albw {

namespace {

constexpr uint32_t kCodeBase = 0x00100000;
constexpr uint32_t kAtanTable = 0x006C53D8;
constexpr uint32_t kFilterSizes = 0x00716150;

GameTables gTables;
bool gLoaded = false;

uint32_t word(const uint8_t* code, uint32_t address) {
    const uint8_t* p = code + (address - kCodeBase);
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

}  // namespace

bool loadGameTables(const uint8_t* code, std::size_t size) {
    if (size < kFilterSizes - kCodeBase + sizeof(gTables.filterSizes))
        return false;
    for (uint32_t i = 0; i < 129; ++i) {
        gTables.atan[i].base = word(code, kAtanTable + 8 * i);
        const uint32_t bits = word(code, kAtanTable + 8 * i + 4);
        std::memcpy(&gTables.atan[i].slope, &bits, 4);
    }
    for (uint32_t i = 0; i < 3; ++i)
        gTables.filterSizes[i] = word(code, kFilterSizes + 4 * i);
    gLoaded = true;
    return true;
}

bool gameTablesLoaded() { return gLoaded; }

const GameTables& gameTables() {
    if (!gLoaded)
        stopProgram(kExitNotPorted, "the game's tables from code.bin are not loaded (albw::loadGameTables)");
    return gTables;
}

}  // namespace albw
