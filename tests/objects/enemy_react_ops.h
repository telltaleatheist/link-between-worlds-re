// Our side of the operation of tests/objects/enemy_react_read.py.
#ifndef ALBW_TESTS_OBJECTS_ENEMY_REACT_OPS_H
#define ALBW_TESTS_OBJECTS_ENEMY_REACT_OPS_H

#include <string>
#include <vector>

#include "block_image.h"

namespace objtest {

// Runs `text` when it is enemy_react_read.py's operation; false when it is not.
bool enemyReactOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
