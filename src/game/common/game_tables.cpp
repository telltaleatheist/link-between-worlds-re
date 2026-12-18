// The game's tables from code.bin (game_tables.h).
#include "game/common/game_tables.h"

#include <cstring>

#include "game/common/not_ported.h"

namespace albw {

namespace {

constexpr uint32_t kCodeBase = 0x00100000;
constexpr uint32_t kAtanTable = 0x006C53D8;
constexpr uint32_t kFilterSizes = 0x00716150;
constexpr uint32_t kSoundNames = 0x00711FC8;
constexpr uint32_t kSoundRows = 0x007120E4;
constexpr uint32_t kSoundRowNames = 0x00711F90;

GameTables gTables;
bool gLoaded = false;

uint32_t word(const uint8_t* code, uint32_t address) {
    const uint8_t* p = code + (address - kCodeBase);
    return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
}

// The text at `address` into `out` (64 bytes with its zero); false when it is outside the code or longer.
bool text(const uint8_t* code, std::size_t size, uint32_t address, char (&out)[64]) {
    if (address < kCodeBase || address - kCodeBase >= size)
        return false;
    for (uint32_t i = 0; i < 64 && address - kCodeBase + i < size; ++i) {
        out[i] = static_cast<char>(code[address - kCodeBase + i]);
        if (!out[i])
            return true;
    }
    return false;
}

bool loadSoundNames(const uint8_t* code, std::size_t size) {
    for (uint32_t i = 0; i < 71; ++i)
        if (!text(code, size, word(code, kSoundNames + 4 * i), gTables.soundNames[i]))
            return false;
    // 0x005E3428: row i (1 to 7) takes the word kFrom[i] of those at 0x00711F90; 0x00711FB0 takes the eighth (7).
    static const uint32_t kFrom[8] = {0, 6, 2, 1, 0, 3, 4, 5};
    for (uint32_t i = 0; i < 13; ++i) {
        const uint32_t row = kSoundRows + 12 * i;
        const uint32_t name = (i >= 1 && i <= 7) ? word(code, kSoundRowNames + 4 * kFrom[i]) : word(code, row);
        if (!text(code, size, name, gTables.soundRows[i].name))
            return false;
        gTables.soundRows[i].m04 = static_cast<int32_t>(word(code, row + 4));
        gTables.soundRows[i].m08 = static_cast<int32_t>(word(code, row + 8));
    }
    return text(code, size, word(code, kSoundRowNames + 0x1C), gTables.soundName00711FB0);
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
    if (!loadSoundNames(code, size))
        return false;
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
