// Our side of the operations of tests/objects/way_in.py: the event of a way in and what it calls.
#ifndef ALBW_TESTS_OBJECTS_WAY_IN_OPS_H
#define ALBW_TESTS_OBJECTS_WAY_IN_OPS_H

#include <functional>
#include <string>
#include <vector>

#include "game/common/way_in_event.h"
#include "game/common/world_objects.h"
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

// For way_in_over_ops.cpp: the event 'wimake' made, 'wiready''s +0x80 of the interface, the place of an actor of 'wiactors', a
// line of what was called, and `call` run and told as the operations here are.
albw::WayInEvent& wayInEvent();
albw::Object007142C8::Part80& wayInPart80();
uint32_t wayInActor(const albw::Actor* actor);
void wayInSaid(const std::string& line);
void wayInRun(const std::function<std::string()>& call, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps);

}  // namespace objtest

#endif
