// Link's own sounds (link_sounds.h).
#include "game/sound/link_sounds.h"

#include "game/player/player.h"
#include "game/sound/link_steps.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

// 0x004EB5E8
void landing(SoundSystem& sound) {
    if (!sound.player)
        return;
    sead::FixedSafeString<64> name;
    name.copy(sead::SafeString("SE_PL_LANDING"));   // 0x00688F58
    namedByGround(sound, name);
    name.assureTermination();
    sound.player->playSound(sead::SafeString(name.cstr()), nullptr);
}

}  // namespace sound
}  // namespace albw
