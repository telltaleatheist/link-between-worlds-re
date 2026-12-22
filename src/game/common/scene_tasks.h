// The base of the game's scene tasks and the first scene the start-up asks for (docs/render-task.md, "The first
// scene"). The names of the task and its states are the constructor's texts; the base's name is its constructor's address.
#ifndef ALBW_GAME_COMMON_SCENE_TASKS_H
#define ALBW_GAME_COMMON_SCENE_TASKS_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/sead/task_scene.h"

namespace albw {

// A scene's task (vtable 0x006D6B1C, 0xBC bytes). Its own slots, +0x5C to +0x68, are what its prepare, enter, method
// and exit call; here they do nothing (0x0025D91C, 0x0025D918, 0x0025D910, 0x0025D914).
class SceneTask25D9E8 : public sead::Task48D088 {
public:
    SceneTask25D9E8(const sead::TaskFactoryArg& arg, const char* name_, uint32_t address3ds);   // 0x0025D9E8
    void prepare() override;   // 0x0025D9A0. Not ported: stops the program.
    void enter() override;     // 0x0025D994. Not ported: stops the program.
    void exit() override;      // 0x0025D92C. Not ported: stops the program.
    void slot58() override;    // 0x0025D920. Not ported: stops the program.
};

// "TaskFileFormatCheck" (vtable 0x006E5B40, 0xE4 bytes): the first scene.
class TaskFileFormatCheck : public SceneTask25D9E8 {
public:
    static constexpr uint32_t k3dsSize = 0xE4;
    enum State : int8_t { Wait, Preparing, Prepared, Ask, Confirm, DeleteStart, Deleting, Deleted, DeleteEnd, kStates };

    TaskFileFormatCheck(const sead::TaskFactoryArg& arg, uint32_t address3ds);   // 0x0037B310

    // The states' handlers (the table at 0x006A48D0; none has an exit). Each but enterDeleting, which does
    // nothing, stops the program.
    void enterWait();            // 0x0037B080
    void executeWait();          // 0x0037B2B8
    void enterPreparing();       // 0x0037B224
    void executePreparing();     // 0x0037B124
    void enterPrepared();        // 0x0037B1F4
    void executePrepared();      // 0x0037B0AC
    void enterAsk();             // 0x0037AFC4
    void executeAsk();           // 0x0037B254
    void enterConfirm();         // 0x0037B1C0
    void executeConfirm();       // 0x0037AF34
    void enterDeleteStart();     // 0x0037B234
    void executeDeleteStart();   // 0x0037B174
    void enterDeleting();        // 0x0037B1F0
    void executeDeleting();      // 0x0037B054
    void enterDeleted();         // 0x0037B1E0
    void executeDeleted();       // 0x0037AF94
    void enterDeleteEnd();       // 0x0037B214
    void executeDeleteEnd();     // 0x0037B0E8

    uint16_t mBC = 6;        // +0xBC
    uint16_t mBE = 0xFFFF;   // +0xBE
    StateMgr<TaskFileFormatCheck> state;   // +0xC0
};

// 0x00688458, its factory.
void* createTaskFileFormatCheck(void* arg);

}  // namespace albw

#endif
