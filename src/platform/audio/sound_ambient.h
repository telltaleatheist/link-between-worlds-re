// A sound's 3D part as the game's update leaves it (game/sound/sound_parts.h, SoundAmbient3D), in the form command 8
// reads it (sound_command.h): the AmbientParam's +0x30 to +0x4C and the sound actor's +0x58 to +0x60.
#pragma once
#include "game/sound/sound_parts.h"
#include "sound_command.h"

namespace albw_audio {

inline SoundAmbient ambient_of(const albw::sound::SoundAmbient3D& s) {
    const albw::sound::AmbientParam& a = s.param;
    return SoundAmbient{a.volume, a.pitch, a.pan, a.span, a.send, a.m14, a.filter, a.filterKind,
                        s.actorVolume, s.actorPitch, s.actorPan};
}

}  // namespace albw_audio
