// The game's view, the singleton at 0x00708998 (made by 0x004ED408 with 0x004ED898; not ported): the camera of the upper
// screen. The sound's 3D update keeps the pointer (sound_parts.h).
#ifndef ALBW_GAME_COMMON_GAME_VIEW_H
#define ALBW_GAME_COMMON_GAME_VIEW_H

#include "game/sound/sound_parts.h"

namespace albw {

struct Object00708998 {
    struct Part18 {
        int32_t m10C = 0;        // +0x10C: below 0, the post-effect filter takes its first rates
        float matrix[12] = {};   // +0x118: 3x4, a place in the world to one about the camera's middle
    };
    Part18* m18 = nullptr;   // +0x18

    static const Object00708998* instance() { return static_cast<const Object00708998*>(sound::gView00708998); }
};

}  // namespace albw

#endif
