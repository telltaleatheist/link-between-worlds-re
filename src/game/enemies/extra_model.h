// A model that goes with an enemy's own: held by a joint of it, or put somewhere of its own. The enemy's list of them is at its +0x884;
// they are made by 0x0026186C and 0x00261A8C (vtable 0x006D7124), which are not ported. Its functions are in enemy_draw.cpp.
#ifndef ALBW_GAME_ENEMIES_EXTRA_MODEL_H
#define ALBW_GAME_ENEMIES_EXTRA_MODEL_H

#include <cstdint>

#include "game/sead/list.h"

namespace albw {

namespace display {
class ModelAnimator;
class ModelInstance;
}  // namespace display

namespace enemies {

class Enemy;

struct ExtraModel {
    // 0x0026171C: put at `place`, tipped and turned by `pitch` and `yaw` (with no `yaw`, not at all), or, with no `place`, where the
    // joint of the enemy's model is; its animations go a step on, but while the enemy's reaction holds them. FIX (A): what is not there is
    // read through null.
    void pose(const float* place, const uint32_t* yaw, const uint32_t* pitch);

    Enemy* enemy = nullptr;                        // +0x10
    display::ModelInstance* model = nullptr;       // +0x18
    display::ModelAnimator* motions = nullptr;     // +0x1C
    display::ModelAnimator* materials = nullptr;   // +0x20
    uint8_t asBig = 0;                             // +0x24: as big as the enemy's model
    uint8_t moves = 0;                             // +0x25: its animations and joints are done here
    sead::TListNode<ExtraModel> node{this};        // +0x28
    int32_t joint = -1;                            // +0x30: below 0, none
};

}  // namespace enemies
}  // namespace albw

#endif
