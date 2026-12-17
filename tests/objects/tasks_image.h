// What the framework's run (0x004A12E0) allocates and writes, as native objects written out in the 3DS layout for
// tests/objects/block_image.h: the method tree manager, the task manager, the Prepare Thread with its delegate, queue
// and OS object, the first task and the request pool, and the few words the run writes into blocks that were there
// already (the framework's three, the thread manager's list). tests/objects/startup_run.py reads the original's side.
#ifndef ALBW_TESTS_OBJECTS_TASKS_IMAGE_H
#define ALBW_TESTS_OBJECTS_TASKS_IMAGE_H

#include <cstdint>
#include <map>
#include <string>

#include "block_image.h"
#include "game/sead/framework.h"

namespace objtest {

// The 3DS address of each text the original's code holds that the objects point at (read from the original by the
// test and given to us), by its characters. A text not given stops the program.
void setLiterals(const std::map<std::string, uint32_t>& literals);

// Everything the run made, from the framework it ran on.
void writeRun(BlockImage& image, const sead::Framework105C64& framework);

}  // namespace objtest

#endif
