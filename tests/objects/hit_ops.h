// Our side of the operations of tests/objects/hit_run.py.
#ifndef ALBW_TESTS_OBJECTS_HIT_OPS_H
#define ALBW_TESTS_OBJECTS_HIT_OPS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"

namespace albw::player {
class HitReceiver;
class Player;
}

namespace objtest {

// What can hit Link, every byte of it; the Player is at `playerAt`.
void hitReceiverImage(BlockImage& img, const albw::player::HitReceiver& receiver, const albw::player::Player& player, uint32_t playerAt);

// Runs `text` when it is one of hit_run.py's operations; false when it is not.
bool hitOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
