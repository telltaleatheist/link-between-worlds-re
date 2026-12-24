// Our side of the operation of tests/objects/world_kind_read.py.
#ifndef ALBW_TESTS_OBJECTS_WORLD_KIND_OPS_H
#define ALBW_TESTS_OBJECTS_WORLD_KIND_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace albw {
class AppFramework;
}

namespace objtest {

// Runs `text` when it is world_kind_read.py's operation; false when it is not.
bool worldKindOp(const std::string& text, const albw::AppFramework* framework, std::string& answer, std::string& blocks,
                 std::vector<const sead::Heap*>& heaps);

// One more thing called, for the answer of the next operation; and the stage's task the game's own from here on, with the actors'
// end (world_stage_ops.cpp).
void noteKind(const std::string& text);
void makeRealStages();

}  // namespace objtest

#endif
