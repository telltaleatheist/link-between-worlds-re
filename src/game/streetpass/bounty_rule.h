// The game's bounty rule for a Shadow Link's 0x40-byte battle record, and the value of one battle item (docs/streetpass.md, "The battle
// record, the bounty and the Gramps duel"). Both are self-contained arithmetic on the record's bytes.
#ifndef ALBW_GAME_STREETPASS_BOUNTY_RULE_H
#define ALBW_GAME_STREETPASS_BOUNTY_RULE_H

#include <cstdint>

namespace albw {

constexpr int kBountyMin = 50;    // 0x00558500
constexpr int kBountyMax = 999;   // 0x00558514

// 0x004F04C4: what an item is worth in a bounty, from its level (1 or 2; only 2 counts as the higher level) and id (0 to 28; others give 0).
int shadow_item_value(uint32_t level, uint32_t id);

// 0x005583F8: the rupees a win pays, from the record's bytes (health in quarter hearts at 8 and the other fields as docs/streetpass.md lists them).
// Byte 0 not 0 gives 5 (the Gramps duel); otherwise the weights add up and the total is held between 50 and 999.
int shadow_bounty(const uint8_t record[0x40]);

}  // namespace albw

#endif
