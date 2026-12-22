// The tests' side of src/game/common/entry_actor.h: each line on stdin is one call, a letter and hex numbers, and each
// answer is a line (tests/differential/test_entry_actor.py).
//
//   p ID            entryPlace
//   a PLACE         entryActor
//   e ID            actorOfEntryId
//   t               the two tables as they were read from code.bin: every ID, then every actor's number
//   n NUMBER        the actor's name
//   m ADDR WORD...  whether loadGameTables takes code.bin with these words changed (then the real one is read again)
//   s SIZE          whether it takes code.bin cut to this many bytes
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "game/common/entry_actor.h"
#include "game/common/game_tables.h"

int main() {
    albw_test::installQuietFaults();
    const char* path = std::getenv("ALBW_CODE_BIN");
    std::ifstream file(path ? path : "", std::ios::binary);
    const std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
    const std::vector<uint8_t> code(bytes.begin(), bytes.end());
    if (!albw::loadGameTables(code.data(), code.size())) {
        std::fprintf(stderr, "entry_actor_cli: code.bin's tables could not be read\n");
        return 1;
    }
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string op;
        in >> op >> std::hex;
        std::vector<uint32_t> v;
        for (uint32_t x; in >> x;) v.push_back(x);
        if (op == "p") std::printf("%x\n", uint32_t(albw::entryPlace(v.at(0))));
        if (op == "a") {
            std::fflush(stdout);
            std::printf("%x\n", uint32_t(albw::entryActor(int32_t(v.at(0)))));
        }
        if (op == "e") std::printf("%x\n", uint32_t(albw::actorOfEntryId(int32_t(v.at(0)))));
        if (op == "n") std::printf("%s\n", albw::gameTables().actorNames[v.at(0)]);
        if (op == "t") {
            for (uint16_t id : albw::gameTables().entryIds) std::printf("%x ", id);
            for (int32_t actor : albw::gameTables().entryActors) std::printf("%x ", uint32_t(actor));
            std::printf("\n");
        }
        if (op == "m" || op == "s") {
            std::vector<uint8_t> changed = code;
            if (op == "s") changed.resize(v.at(0));
            else
                for (size_t i = 0; i + 1 < v.size(); i += 2)
                    for (int k = 0; k < 4; ++k) changed.at(v[i] - 0x00100000 + k) = uint8_t(v[i + 1] >> 8 * k);
            std::printf("%d\n", albw::loadGameTables(changed.data(), changed.size()) ? 1 : 0);
            if (!albw::loadGameTables(code.data(), code.size())) return 1;
        }
    }
    return 0;
}
