// Our side of the operations of tests/objects/world_read.py.
#ifndef ALBW_TESTS_OBJECTS_WORLD_OPS_H
#define ALBW_TESTS_OBJECTS_WORLD_OPS_H

#include <string>
#include <vector>

#include "game/sead/heap.h"

namespace albw {
class AppFramework;
struct Object00711010;
struct Object007142C8;
}  // namespace albw

namespace objtest {

// Runs `text` when it is one of world_read.py's operations; false when it is not.
bool worldOp(const std::string& text, const albw::AppFramework* framework, std::string& answer, std::string& blocks,
             std::vector<const sead::Heap*>& heaps);

// What 'wowhole' answers.
void wholeWorld(const albw::AppFramework* framework, std::string& answer, std::string& blocks);

// What stands for the objects the world's makers that are not ported make, with the 3DS addresses the original's side has them at.
struct WorldStandIns {
    albw::Object00711010* links;
    uint32_t linksAt;
    albw::Object007142C8* playUi;
    uint32_t playUiAt;
};

// From now on every one of albw::gWorldParts is answered so, for a scene that makes the world itself; what was called
// since the last time.
void answerWorld(const WorldStandIns& with);
std::string takeWorldLog();

}  // namespace objtest

#endif
