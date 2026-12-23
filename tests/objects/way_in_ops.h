// Our side of the operations of tests/objects/way_in.py: the event of a way in and what it calls.
#ifndef ALBW_TESTS_OBJECTS_WAY_IN_OPS_H
#define ALBW_TESTS_OBJECTS_WAY_IN_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace albw {
class WayInEvent;
}

namespace objtest {

class BlockImage;

// The event written out at the 3DS address `at`, but for its places in the queues; its delegates at `told`.
void wayInEventImage(BlockImage& img, const albw::WayInEvent& event, uint32_t at, uint32_t told);
// One of its fields given by way_in.py's name for it.
void wayInField(albw::WayInEvent& event, const std::string& name, uint32_t v);

// Runs `text` when it is one of way_in.py's operations; false when it is not.
bool wayInOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
