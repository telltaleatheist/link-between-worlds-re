// The ground under a walker told to the sound, decompiled by hand. docs/sound.md, "The ground under his feet".
#include "game/sound/ground_sound.h"

#include "game/sound/sound_library.h"

namespace albw {
namespace sound {

// 0x004EAA74. Its first argument, the object at 0x00711F50, is not read.
void groundSound(int32_t kind) {
    if (kind)
        soundLibrary().writeGlobalVariable(1, int16_t(kind));   // 0x004102BC
}

}  // namespace sound
}  // namespace albw
