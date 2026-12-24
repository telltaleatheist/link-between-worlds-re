// Kind 20 of Link's state actions (docs/link.md, "What a scene does with him"): 0x7E OneAnm to 0x90 DemoNoMainGame, the states
// that scenes, warps, the broom and what carries him along put him in. Vtable 0x006DD720. What a frame of them does (0x002D8484)
// is not ported.
#ifndef ALBW_GAME_PLAYER_ACTION_SCENE_H
#define ALBW_GAME_PLAYER_ACTION_SCENE_H

#include <cstdint>

#include "game/common/fader_set.h"
#include "game/player/state_action.h"

namespace albw {
class Actor006F64F4;
struct Rail;

namespace player {

// The cover laid over the screens as he sinks into a warp's floor (0x40 bytes, vtable 0x006E6DEC).
class SceneCover final : public ScreenCover {
public:
    SceneCover(uint32_t address3ds, StateMachine* machine_) : ScreenCover(HeapNullOption::NoHeap, address3ds), machine(machine_) {}
    void covered() override;   // 0x0038F194: he is put at `place` and asked to come up there (WarpFloorIn)

    StateMachine* machine;                   // +0x38
    const StageEntrance* place = nullptr;    // +0x3C: its place and, at its +0x18, his way there
};

class SceneAction : public StateAction {
public:
    SceneAction(Player* player_, StateMachine* machine_);   // 0x002DA3A4
    ~SceneAction();                                         // 0x002DA4B8
    SceneAction(const SceneAction&) = delete;
    SceneAction& operator=(const SceneAction&) = delete;
    void enter(const StateChange& change);                  // 0x002D7168
    void frame(int16_t state, uint32_t flag);               // 0x002D8484
    void hit() {}

    // 0x005469FC: how long the curve from the first point of `along` to its last is, in 20 straight pieces that start where +0x70 does.
    float railLength(const albw::Rail& along) const;

    const albw::Rail* rail = nullptr;   // +0x70: RailWalk's, one of the stage's
    uint8_t m74 = 0;               // +0x74: which handles of its points the curve takes: not 0, the first's first and the last's second
    uint8_t m75 = 0;               // +0x75: cleared as he goes into a warp
    uint8_t m76 = 0;               // +0x76: cleared as something takes him along
    uint8_t m77 = 0;               // +0x77: cleared by BroomLandA
    uint8_t m78 = 2;               // +0x78: cleared by RailWalk, and so is +0x7C
    uint32_t m7C = 0;              // +0x7C
    float m80[3] = {};             // +0x80: where the rail begins
    float m8C = 0.0f;              // +0x8C: how long it is
    uint32_t actor = 0;            // +0x90: the number of the actor that takes him: a warp, a broom, a bandit
    float m94[3] = {};             // +0x94: where he goes: into the warp, or DemoWalkToTarget's end
    uint32_t mA0 = 0;              // +0xA0: cleared by each warp
    float mA4 = 0.0f;              // +0xA4: how fast his motion played as he stepped on a warp's floor
    float mA8[3] = {};             // +0xA8: half of it is taken off his place as he comes up from a floor
    uint32_t mB4;                  // +0xB4: the way he faced as the kind began
    SceneCover cover;              // +0xB8
    int8_t mF8 = 0;                // +0xF8: not 0, the cover has a place
    uint8_t mF9 = 0;               // +0xF9: the warp is of the type at 0x00725FB8,
    uint8_t mFA = 0;               // +0xFA: and its +0x478 is 1
    uint8_t mFB = 0;               // +0xFB: set by WarpFloorOut
    uint8_t mFC = 0;               // +0xFC: set by WarpHoleOut
    uint8_t mFD = 0;               // +0xFD: what comes after OneAnm's motion, by the motion
    int16_t mFE = 0;               // +0xFE: the motion that comes after 0x9B; the constructor leaves it
    float m100[3];                 // +0x100: where the camera looks as he rides the broom
    float m10C[3];                 // +0x10C: where he was as he got on it
    float m118[3] = {};            // +0x118
    int16_t m124 = -1;             // +0x124: CrossResult's motion
    int32_t m128 = -1;             // +0x128
    uint8_t m12C = 0;              // +0x12C

private:
    void playBoth(int32_t motion, bool fade, int32_t frames);
    void enterOneAnm(const StateChange& change);
};

// 0x0019C330: the effect "Go" of an actor he steps on, when it has effects.
void startGo(Actor006F64F4& actor);

}  // namespace player
}  // namespace albw

#endif
