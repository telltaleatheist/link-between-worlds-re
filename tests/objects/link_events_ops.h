// Our side of the operations of tests/objects/link_events.py: Link's seven events, made and run.
#ifndef ALBW_TESTS_OBJECTS_LINK_EVENTS_OPS_H
#define ALBW_TESTS_OBJECTS_LINK_EVENTS_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

class BlockImage;

// Every byte of the seven events `parts` of a machine made in the game's own heaps, but for the tables of their states; what
// nothing has written is 0.
void linkEventsImage(BlockImage& image, void* const (&parts)[7]);

// Runs `text` when it is one of link_events.py's operations; false when it is not.
bool linkEventsOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
