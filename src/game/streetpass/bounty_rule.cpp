#include "bounty_rule.h"

namespace albw {

int shadow_item_value(uint32_t level, uint32_t id) {   // 0x004F04C4
    switch (id) {
        case 1: case 2: case 3: case 4: case 5: case 6: case 7: case 8: case 9:
            return level == 2 ? 100 : 50;
        case 10: case 11:
            return level == 2 ? 80 : 10;
        case 12: case 13: case 21: case 26:
            return 1;
        case 14: case 18: case 27: case 28:
            return 40;
        case 15: case 16: case 17:
            return 80;
        case 19: case 22:
            return 20;
        case 20:
            return 60;
        case 23: case 24:
            return 10;
        case 25:
            return 30;
        default:
            return 0;
    }
}

int shadow_bounty(const uint8_t* r) {   // 0x005583F8
    if (r[0] != 0) return 5;
    int total = 0;
    if (r[1] != 0) total = 50;
    if (r[2] != 0) total += 30;
    if (r[3] != 0) total += 50;
    if (r[4] != 0) total += 100;
    const int health = (int8_t)r[8];
    if (health > 12) {
        const int v = (health - 12) * 10;                  // 10 for each full heart over 3, rounded toward zero in quarters
        total += (v + (int)((uint32_t)(v >> 31) >> 30)) >> 2;
    }
    const int s9 = (int8_t)r[9];
    if (s9 == 1) total += 100; else if (s9 == 2) total += 150; else if (s9 == 3) total += 200;
    const int s10 = (int8_t)r[10];
    if (s10 == 1) total += 50; else if (s10 == 2) total += 100;
    const int s11 = (int8_t)r[11];
    if (s11 == 1) total += 50; else if (s11 == 2) total += 100;
    total += shadow_item_value(r[0xc], r[0xe]);
    total += shadow_item_value(r[0xd], r[0xf]);
    if (total < kBountyMin) return kBountyMin;
    if (total > kBountyMax) return kBountyMax;
    return total;
}

}  // namespace albw
