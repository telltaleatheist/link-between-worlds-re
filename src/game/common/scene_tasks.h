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
    // 0x0025D9A0: the resource root's scene slot opened anew (0x001E1750), the render singleton started again, the scene's
    // own prepare, then the task's heap shrunk to what it holds (0x0049F734).
    void prepare() override;
    void enter() override;     // 0x0025D994: the scene's own enter
    // 0x0025D92C: the effects cleared, the scene's own exit, the resource root's scene slot closed (0x001E0EF8), and the
    // engine's settings put back: the first display mode, +0x20 set and the framework's +0x18B cleared.
    void exit() override;
    void slot58() override;    // 0x0025D920: the scene's own frame
    virtual void prepareScene() {}   // +0x5C
    virtual void enterScene() {}     // +0x60
    virtual void calcScene() {}      // +0x64
    virtual void exitScene() {}      // +0x68
};

// "TaskFileFormatCheck" (vtable 0x006E5B40, 0xE4 bytes): the first scene.
class TaskFileFormatCheck : public SceneTask25D9E8 {
public:
    static constexpr uint32_t k3dsSize = 0xE4;
    enum State : int8_t { Wait, Preparing, Prepared, Ask, Confirm, DeleteStart, Deleting, Deleted, DeleteEnd, kStates };

    TaskFileFormatCheck(const sead::TaskFactoryArg& arg, uint32_t address3ds);   // 0x0037B310

    // 0x0037AFFC: the StreetPass object and the messages' window made, then the state Wait and the singleton at 0x00712588's
    // +0x16 set.
    void prepareScene() override;
    // 0x0037AED4: the save data opened with the Save thread, the engine's +0x20, the second display mode and the
    // framework's +0x18B set, and applets allowed.
    void enterScene() override;
    // 0x0037AE48: the singleton at 0x00712588's +0x16 cleared, the state's handler, the frame counted.
    void calcScene() override;
    // +0x68 is 0x0037AED0: nothing.

    // The states' handlers (the table at 0x006A48D0; none has an exit). Those not ported stop the program; enterDeleting
    // does nothing.
    void enterWait();            // 0x0037B080: Preparing at once when the save's status is past 1
    // 0x0037B2B8: the frames left (+0xBC) counted down, Ask when A, B, X and Y are all held; once none is left, the
    // next scene asked for each frame until it is given.
    void executeWait();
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

    int16_t mBC = 6;         // +0xBC: the frames Wait lets pass
    uint16_t mBE = 0xFFFF;   // +0xBE
    StateMgr<TaskFileFormatCheck> state;   // +0xC0
};

// 0x00688458, its factory.
void* createTaskFileFormatCheck(void* arg);

// The factories the engine tells scenes apart by (0x0014AA1C). The first, the main game's, and the last two are not
// ported: each stops the program.
void* createTask00688254(void* arg);
void* createTask00688340(void* arg);   // the scene after the first, "TaskFileSelect" (file_select.h)
void* createTask00688308(void* arg);
void* createTask00688378(void* arg);

}  // namespace albw

#endif
