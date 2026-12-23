// Our side of the operations of tests/objects/follow_read.py: the parts of the view that follows Link.
#ifndef ALBW_TESTS_OBJECTS_FOLLOW_OPS_H
#define ALBW_TESTS_OBJECTS_FOLLOW_OPS_H

#include <cstdint>
#include <string>
#include <vector>

#include "game/common/actors.h"
#include "game/sead/heap.h"

namespace objtest {

constexpr uint32_t kFollowTower = 0x20368000;   // follow_read.py's TOWER
albw::TowerCameraTag& followTower();

// Runs `text` when it is one of follow_read.py's operations; false when it is not.
bool followOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
