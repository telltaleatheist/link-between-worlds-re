// Our side of startup_render.py's operations (the render task's prepare and what it makes), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_RENDER_OPS_H
#define ALBW_TESTS_OBJECTS_RENDER_OPS_H

#include <string>
#include <vector>

#include "game/common/object_0070b800.h"
#include "game/sead/framework.h"
#include "game/sead/heap.h"

namespace sead {
class TaskBase;
}

namespace objtest {

// Runs the operation `text` when it is one of startup_render.py's: returns true, with its answer, the blocks line and
// the heaps whose trees the state lists. `fw` is the framework main made; `calls` the call log.
bool renderOp(const std::string& text, sead::GameFrameworkCtr* fw, std::vector<std::string>& calls, std::string& answer,
              std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The address of a heap in one of the resource root's last three slots: closing slot 1 destroys those heaps and leaves
// the pointers (startup_first.py, 'rzroot').
uint32_t sceneHeapAddress(const sead::Heap* heap);

// After 'rpwire' ran the prepare to a stop at `address`: true, with the stop's answer and what start-ups C to F made
// (startup_render.py, 'rpwire'); false when no 'rpwire' is running.
bool wireStopLine(uint32_t address, bool faults, std::string& answer, std::string& blocks);

// What a drawing leaves in the interface's draw info and first drawer; and that drawer's rows and colors, which nothing
// writes when it is made, cleared.
std::string drawerState(const albw::Object70B800& ui);
void clearDrawerRows(albw::Object70B800& ui);

// The heap 'rtask' made last, null before any.
sead::Heap* renderHeap();
// The task 'rtask' made last, null before any.
sead::TaskBase* renderTask();

}  // namespace objtest

#endif
