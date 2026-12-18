// The game's tables (src/game/common/game_tables.h) for a test program, from the player's code.bin that ALBW_CODE_BIN
// names, as the platform layer fills them from the player's dump. Without it the tables stay unloaded, and code that
// reads them stops the program with a message saying so.
#ifndef ALBW_TESTS_OBJECTS_GAME_TABLES_ENV_H
#define ALBW_TESTS_OBJECTS_GAME_TABLES_ENV_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "game/common/game_tables.h"

namespace albw_test {

inline bool loadGameTablesFromEnv() {
    const char* path = std::getenv("ALBW_CODE_BIN");
    if (!path)
        return false;
    FILE* file = std::fopen(path, "rb");
    if (!file)
        return false;
    std::vector<uint8_t> code(8u << 20);
    code.resize(std::fread(code.data(), 1, code.size(), file));
    std::fclose(file);
    return albw::loadGameTables(code.data(), code.size());
}

}  // namespace albw_test

#endif
