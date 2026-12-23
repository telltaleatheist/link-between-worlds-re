// Our side of the operations of tests/objects/link_events.py: Link's seven events, made and run.
#ifndef ALBW_TESTS_OBJECTS_LINK_EVENTS_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_EVENTS_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

// Runs `text` when it is one of link_events.py's operations; false when it is not.
bool linkEventsOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
