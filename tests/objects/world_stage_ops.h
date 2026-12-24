// Our side of the operation of tests/objects/world_stage_read.py.
#ifndef ALBW_TESTS_OBJECTS_WORLD_STAGE_OPS_H
#define ALBW_TESTS_OBJECTS_WORLD_STAGE_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace albw {
class AppFramework;
}

namespace objtest {

// Runs `text` when it is world_stage_read.py's operation; false when it is not.
bool worldStageOp(const std::string& text, const albw::AppFramework* framework, std::string& answer, std::string& blocks,
                  std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
