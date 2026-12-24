// A stage made ready and dropped (docs/world-frame.md, "A stage made ready", "A stage dropped"): its task, and what it calls that is
// not ported.
#ifndef ALBW_GAME_COMMON_WORLD_STAGE_H
#define ALBW_GAME_COMMON_WORLD_STAGE_H

#include <cstdint>

#include "game/sead/task_scene.h"

namespace albw {

class Demo;
class GameThread;
class SaveData;
class StreetPassMgr;
struct Object0070C8E0;
struct Object00711010;
struct Object007142C8;
struct Room;

// The task of the stage the game is in, "TaskStage" (vtable 0x006EF524, 0xBC bytes): a child of the TaskCourse.
class TaskStage : public sead::Task48D088 {
public:
    TaskStage(const sead::TaskFactoryArg& arg, uint32_t address3ds);   // 0x00518CCC
    // +0x28: 0x00518C54. The resource slots of the stage are opened, for two stages when the place is walked between, then the world's
    // prepareStage.
    void prepare() override;
    void enter() override;    // +0x30: 0x00518C2C
    void exit() override;     // +0x34: 0x00518BCC
    void slot58() override;   // 0x00518BBC, its method each frame: the console may sleep again
};

// What they call, in the order they do. Those not ported stop at their address. The tests put their own answers in their place.
struct ArrivalParts {
    void (*makeLinkModels)(Object00711010* self);   // 0x001DCD9C: his items' models and the stage's motions
    void (*beginBattle)(StreetPassMgr* play);       // 0x004C65B8
    void (*makePlace)(Object0070C8E0* map);         // 0x004ABA98: the stage itself
    void (*putLink)(Object00711010* self, const float place[3], uint32_t way);   // 0x001DB8D8
    void (*placeShadowLink)(StreetPassMgr* play);   // 0x004C6838
    void (*clearDemo)();                            // 0x004B1A6C with 0
    void (*makeDemo)(Demo* demo);                   // 0x004B0A0C
    void (*makeMenus)(Object007142C8* self);        // 0x00519594
    void (*keepSave)(SaveData* save);               // 0x004C40E8
    void (*makeSound)(const Room& room);            // 0x004E9C00, on the sound system
    void (*enterSound)();                           // 0x004E9584, the same
    void (*endBattle)(StreetPassMgr* play);         // 0x004C77C8
    void (*dropSound)();                            // 0x004EC784
    void (*dropMenus)(Object007142C8* self);        // 0x0051C900
    void (*dropDemo)(Demo* demo);                   // 0x00122DC0, which runs on into 0x00122E08
    void (*endThread)(GameThread* thread);          // 0x0025D4F4
};
extern ArrivalParts gArrivalParts;

}  // namespace albw

#endif
