// Our side of startup_boot.py's operations (the engine singleton and the boot records), run from startup_cli.cpp.
#ifndef ALBW_TESTS_OBJECTS_BOOT_OPS_H
#define ALBW_TESTS_OBJECTS_BOOT_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"
#include "game/sead/task.h"

namespace objtest {

// Runs the operation `text` when it is one of startup_boot.py's ('bsing', 'bdel', 'bheap', 'binv', 'bfake', 'brec'):
// returns true, with its answer, the blocks line and the heaps whose trees the state lists. `calls` is the log the
// state prints (the loader's calls are put in it).
// The root task 'bprep' gives the engine's prepare: the task 'ktask' made last (startup_cli.cpp sets it).
void setRootTask(sead::TaskBase* task);

bool bootOp(const std::string& text, sead::Heap* root, std::vector<std::string>& calls, std::string& answer,
            std::string& blocks, std::vector<const sead::Heap*>& heaps);

// The three game threads after 'bprep', with the list of the parked and the array of the busy (startup_boot.py's thread_pieces).
class BlockImage;
void gameThreadsImage(BlockImage& image);

}  // namespace objtest

#endif
