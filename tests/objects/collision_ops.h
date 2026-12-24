// Our side of the operation of tests/objects/collision_read.py.
#ifndef ALBW_TESTS_OBJECTS_COLLISION_OPS_H
#define ALBW_TESTS_OBJECTS_COLLISION_OPS_H

#include <string>
#include <vector>

#include "block_image.h"
#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is collision_read.py's operation; false when it is not.
bool collisionOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The places of its colliders in a list named in `img`.
void collisionNodes(BlockImage& img);
// Those, and its targets'.
void nameColliders(BlockImage& img);

}  // namespace objtest

#endif
