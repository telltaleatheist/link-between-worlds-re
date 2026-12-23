// Another place asked for (docs/world-frame.md, "Asking for another place"): what the request calls that the tests answer.
#ifndef ALBW_GAME_COMMON_PLACE_REQUEST_H
#define ALBW_GAME_COMMON_PLACE_REQUEST_H

#include <cstdint>

namespace albw {

namespace sound {
class SoundSystem;
}
class FollowView;
class StageObject;
struct Room;

// The last two are not ported: each stops at its address. The tests put their own answers in their place.
struct PlaceParts {
    void (*tellSoundStage)(sound::SoundSystem* system, const Room& to);   // 0x004EAD1C: another stage of the same kind
    void (*tellSoundPlace)(sound::SoundSystem* system, const Room& to);   // 0x004EB254: another kind of place
    void (*readyRoom)(StageObject* stage, int32_t room, int32_t how);     // 0x002769DC: the room Link walks into made ready
    void (*flatLook)(FollowView& view, float place[3], int32_t& turn);    // 0x0034F08C
};
extern PlaceParts gPlaceParts;

}  // namespace albw

#endif
