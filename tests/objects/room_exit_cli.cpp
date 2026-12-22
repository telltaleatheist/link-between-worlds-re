// The tests' side of src/game/common/room_exit.h: each line on stdin is one call, a letter and hex numbers, and each
// answer is a line (tests/differential/test_room_exit.py).
//
//   x ARG0 ARG10 ARG11   exitRoom, into a room of 0x55s
//   m KIND NUMBER        mapLeavesOut
//   r KIND M998          rupeeRushRoom
#include <cstdint>
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "game/common/room_exit.h"
#include "game/common/stage_file.h"

static std::string shown(const albw::Room& r) {
    char s[64];
    std::snprintf(s, sizeof s, "%x %x %x %x", uint8_t(r.kind), uint32_t(r.number), uint16_t(r.m08), r.m0A);
    return s;
}

int main() {
    albw_test::installQuietFaults();
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string op;
        in >> op >> std::hex;
        std::vector<uint32_t> v;
        for (uint32_t x; in >> x;) v.push_back(x);
        albw::Room room;
        if (op == "x") {
            albw::Placement exit;
            exit.arg0 = uint16_t(v.at(0));
            exit.arg10 = uint16_t(v.at(1));
            exit.arg11 = uint16_t(v.at(2));
            room.kind = 0x55;
            room.number = 0x55555555;
            room.m08 = 0x5555;
            room.m0A = 0x55;
            const bool leads = albw::exitRoom(&room, exit);
            std::printf("%d %s\n", leads ? 1 : 0, shown(room).c_str());
            continue;
        }
        room.kind = int8_t(v.at(0));
        if (op == "m") {
            room.number = int32_t(v.at(1));
            std::printf("%d\n", albw::mapLeavesOut(room) ? 1 : 0);
        }
        if (op == "r") std::printf("%s\n", shown(albw::rupeeRushRoom(room, int32_t(v.at(1)))).c_str());
    }
    return 0;
}
