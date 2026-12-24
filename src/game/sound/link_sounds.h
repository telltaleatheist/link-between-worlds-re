// The sounds Link's states ask for that are his own (docs/link.md, "Off a ledge"), decompiled by hand.
#ifndef ALBW_GAME_SOUND_LINK_SOUNDS_H
#define ALBW_GAME_SOUND_LINK_SOUNDS_H

namespace albw {
namespace sound {

class SoundSystem;

// 0x004EB5E8: he lands: "SE_PL_LANDING", or the one of the ground he lands on.
void landing(SoundSystem& sound);

}  // namespace sound
}  // namespace albw

#endif
