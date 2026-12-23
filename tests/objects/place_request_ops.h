// Our side of the operations of tests/objects/place_request.py: another place asked for.
#ifndef ALBW_TESTS_OBJECTS_PLACE_REQUEST_OPS_H
#define ALBW_TESTS_OBJECTS_PLACE_REQUEST_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of place_request.py's operations; false when it is not.
bool placeRequestOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
