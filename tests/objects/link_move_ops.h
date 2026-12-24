// Our side of the operation of tests/objects/link_move_read.py.
#ifndef ALBW_TESTS_OBJECTS_LINK_MOVE_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_MOVE_OPS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"

namespace albw::player {
class Player;
class PlayerPart604;
}  // namespace albw::player

namespace objtest {

// Where the 3DS has what how Link stands and moves was made with.
struct MoveOf {
    uint32_t player, contacts, part5FC;
};
// How he stands and moves and the flat Link, every byte of both; 0 where the 3DS has what the heap had.
void linkMoveImage(BlockImage& image, const albw::player::PlayerPart604& move, const albw::player::Player& player, const MoveOf& of);

// The number at +`at` of how he stands and moves (link_move_read.py's FIELDS) made `v`; false when there is none there.
bool linkMovePut(albw::player::PlayerPart604& move, uint32_t at, uint32_t v);

// Runs `text` when it is link_move_read.py's operation; false when it is not.
bool linkMoveOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
