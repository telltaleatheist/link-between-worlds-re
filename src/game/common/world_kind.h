// A kind of place made ready and dropped (docs/world-frame.md, "A kind made ready", "A kind dropped"): what the two call that is
// not ported.
#ifndef ALBW_GAME_COMMON_WORLD_KIND_H
#define ALBW_GAME_COMMON_WORLD_KIND_H

#include <cstdint>

namespace sead {
class TaskBase;
struct TaskFactoryArg;
}  // namespace sead

namespace albw {

class TaskCourse;
struct Object00706E20;
struct Object00711010;
struct Object0070B728;
struct Object007142C8;
struct Room;

// Each stops at its address, but for the sound's three. The tests put their own answers in their place.
struct KindParts {
    void (*makeLinkModels)(Object00711010* self);                                     // 0x005183A4
    void (*makeMenus)(Object007142C8* self);                                          // 0x0051A350
    void (*makeSound)(const Room& room);                                              // 0x004EA08C, on the sound system
    void (*enterSound)();                                                             // 0x004E985C, the same
    void (*dropActors)(Object00706E20& actors);                                       // 0x004C45C4
    void (*dropSound)();                                                              // 0x004E977C
    void (*dropMenus)(Object007142C8* self);                                          // 0x00518D08
    // 0x002D455C on the part of 12 bytes numbered `i` at `owner`'s +0x694, with 0x11, 0 and 1.
    void (*tellPart694)(void* owner, int32_t i);
    sead::TaskBase* (*makeTaskStage)(void* block, const sead::TaskFactoryArg& arg);   // 0x00518CCC
};
extern KindParts gKindParts;

// The three slots of the task of the kind of place (TaskCourse).
void prepareCourse(TaskCourse& task);   // 0x0014B0D0
void enterCourse();                     // 0x0014B0C0
void exitCourse();                      // 0x0014B08C

// 0x00688770: the task of the stage, "TaskStage" (0xBC bytes), made in the heap the argument names; null with no room.
void* createTaskStage(void* arg);

}  // namespace albw

#endif
