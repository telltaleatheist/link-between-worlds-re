// Our side of the actor operations of tests/objects/actor_make.py.
#ifndef ALBW_TESTS_OBJECTS_ACTOR_OPS_H
#define ALBW_TESTS_OBJECTS_ACTOR_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of actor_make.py's operations; false when it is not.
bool actorOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The actors' object as these operations answer with it, its queue's records and heaps.
std::string actorState(const std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
