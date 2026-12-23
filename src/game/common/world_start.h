// The world's making and its end (docs/world-frame.md, "Made and made ready"): what they call that is not ported, and the task
// they make for the kind of place.
#ifndef ALBW_GAME_COMMON_WORLD_START_H
#define ALBW_GAME_COMMON_WORLD_START_H

#include <cstdint>

#include "game/sead/task_scene.h"

namespace sead {
class Heap;
}

namespace albw {

class CollisionMgr;
class SaveData;
struct Object00711010;
struct Object007142C8;

// The task of the kind of place the game is in, "TaskCourse" (vtable 0x006C7C44, 0xC0 bytes).
class TaskCourse : public sead::Task48D088 {
public:
    static constexpr uint32_t k3dsSize = 0xC0;

    TaskCourse(const sead::TaskFactoryArg& arg, uint32_t address3ds);   // 0x0014B148
    void prepare() override;   // +0x28: 0x0014B0D0
    void enter() override;     // +0x30: 0x0014B0C0
    void exit() override;      // +0x34: 0x0014B08C

    // 0x0014AFE8: the stage's task gives way to a new one of its own kind, under the same parent, by the fade `fade`; false with none
    // or when a fade is on. 0x0014B00C: this task itself gives way to a new course, which is stored in `result`, its stage with it.
    static bool changeStage(TaskCourse* course, int32_t fade);
    static bool change(sead::TaskBase* course, sead::TaskBase** result, int32_t fade);

    sead::TaskBase* stage = nullptr;   // +0xBC: the task of the stage
};
// 0x006881E4: made in the heap the argument names; null with no room.
void* createTaskCourse(void* arg);

// What the world calls, in the order it does. Those not ported stop at their address. The tests put their own answers in their
// place.
struct WorldParts {
    void (*setUpLights)();                             // 0x00271494, on the object at 0x0070BC60
    void (*makeScreens)(sead::Heap* heap);             // 0x004C6668, only while the engine's +0x25 is 0
    void (*makeCollisionLoader)(CollisionMgr& mgr);    // 0x004AB3EC: the rest of the collision's constructor
    void (*makeLinkModels)(sead::Heap* heap);          // 0x005183CC: the object at 0x00711010
    void (*setUpLinkModels)(Object00711010* self);     // 0x005182D0
    void (*makeCameraValues)(sead::Heap* heap);        // 0x00328114
    void (*makePlayUi)(sead::Heap* heap);              // 0x0051AA64: the object at 0x007142C8
    void (*setUpPlayUi)(Object007142C8* self);         // 0x005191F4
    void (*makeProgress)(sead::Heap* heap);            // 0x00171E8C: the object at 0x0070D858
    void (*prepareCourse)(TaskCourse& task);           // 0x0014B0D0
    void (*enterCourse)(TaskCourse& task);             // 0x0014B0C0
    void (*exitCourse)(TaskCourse& task);              // 0x0014B08C
    void (*leaveLinkModels)(Object00711010* self);     // 0x00518488
    void (*dropCollisionLoader)(CollisionMgr& mgr);    // 0x004A99E0: what 0x004AB3EC made let go of
};
extern WorldParts gWorldParts;

}  // namespace albw

#endif
