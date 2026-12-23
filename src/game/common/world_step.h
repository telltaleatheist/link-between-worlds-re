// What the world's step (Object00709DF8::step, 0x004EFB10) calls of the parts apart from it.
#ifndef ALBW_GAME_COMMON_WORLD_STEP_H
#define ALBW_GAME_COMMON_WORLD_STEP_H

namespace albw {

class Demo;
class PlayCamera;
class StreetPassMgr;
struct Object00709DF8;
struct Object0070D858;
struct Object007142C8;
namespace sound {
class SoundSystem;
}

// In the order the step comes to them. All but the camera's stop at their address: they are not ported. The tests put their own
// answers in their place.
struct WorldStepParts {
    void (*stepMessage)(void* open);                    // 0x0030C78C: the message open
    void (*stepDemo)(Demo* demo);                       // 0x004B77C4: the cutscene, when there is one
    void (*stepCamera)(PlayCamera* camera);             // 0x004ED740: PlayCamera::step
    void (*stepMusic)(sound::SoundSystem* sound);       // 0x004EA15C
    void (*stepShadowLinks)(StreetPassMgr* mgr);        // 0x004C6DD0: StreetPass's, when there are any
    void (*stepPlayUi)(Object007142C8* ui);             // 0x0051C3C8
    void (*stepRace)(Object0070D858* race);             // 0x001725D0
    void (*stepOver)(Object00709DF8* world);            // 0x004EF7EC: into the next stage
};
extern WorldStepParts gWorldStepParts;

}  // namespace albw

#endif
