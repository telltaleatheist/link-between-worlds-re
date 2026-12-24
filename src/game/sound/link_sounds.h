// The sounds Link's states ask for that are his own (docs/link.md, "Off a ledge"), decompiled by hand.
#ifndef ALBW_GAME_SOUND_LINK_SOUNDS_H
#define ALBW_GAME_SOUND_LINK_SOUNDS_H

#include "game/sead/safe_string.h"

namespace albw {

class Actor006F64F4;

namespace sound {

class Part10A464;
class SoundSystem;

// 0x004EB5E8: he lands: "SE_PL_LANDING", or the one of the ground he lands on.
void landing(SoundSystem& sound);
// 0x004EAF8C: his voice: one of three versions of the sound `name`, never the one before; `name` itself when it has none. Given to `record`.
void speak(SoundSystem& sound, const sead::SafeString& name, Part10A464* record);
// 0x004EB418: something thrown by `by`, or with none by him; and with `speaks` his voice as he does.
void thrown(SoundSystem& sound, Actor006F64F4* by, bool speaks);
// 0x004EBA98: a swing of his sword, by how good it is: "SE_PL_Sword_SWING" and those that follow it in the archive.
void swordSwung(SoundSystem& sound);

// 0x004EBA34: his sword put away, while the byte at +0x80 is set.
void swordPutAway(SoundSystem& sound);

}  // namespace sound
}  // namespace albw

#endif
