// Our side of the operation of tests/objects/enemy_draw_read.py.
#ifndef ALBW_TESTS_OBJECTS_ENEMY_DRAW_OPS_H
#define ALBW_TESTS_OBJECTS_ENEMY_DRAW_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace objtest {

// Runs `text` when it is enemy_draw_read.py's operation; false when it is not.
bool enemyDrawOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
