// The actors' profiles (docs/actors.md, "The profiles"): one per actor id, which the game's static initializers make
// (0x0019B51C, 640 of them) and keep in the table at 0x00727C28. Only what the start-up reads is here: each profile's
// id and the model files 0x0019B064 loads for it. The actor stories give each profile its native create function, in
// place of the original's code address (+0x04).
#ifndef ALBW_GAME_ACTOR_ACTOR_PROFILE_H
#define ALBW_GAME_ACTOR_ACTOR_PROFILE_H

#include <cstdint>

namespace sead {
class Heap;
class LoadedResource;
}  // namespace sead

namespace albw {

constexpr uint32_t kActorIds = 0x280;

struct ActorProfile {
    uint32_t id = 0;                                // +0x08
    uint8_t m20 = 1;                                // +0x20 (0x003250B4): 1, an entry of a room file is made at all
    // +0x21 (0x003250B8): how an entry with a serial waits for its room: 1 or 2 in the stage's list, else it does not
    uint8_t m21 = 1;
    sead::LoadedResource* models[0x20] = {};        // +0x1C8: 0x0019B51C clears them
};

// 0x0019B04C: the profile for `id` (the table at 0x00727C28); an id past the table gives the first's.
ActorProfile* actorProfile(uint32_t id);

// 0x0019B064: each of the profile's model files ("Actor/<name>.bch", from the game's tables) not loaded yet, loaded
// through the render manager (0x00504D48) from the "World" archive, from the device 0x001E2444 finds unless
// `anyDevice`, made in `heap` (the current heap when null).
void loadActorModels(ActorProfile& profile, bool anyDevice, sead::Heap* heap);

// 0x002610A0: the model files of every actor in `group` (the game's tables) loaded (0x0019B064).
void loadActorGroup(int32_t group);

}  // namespace albw

#endif
