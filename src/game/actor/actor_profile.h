// The actors' profiles (docs/actors.md, "The profiles"): one per actor id, which the game's static initializers make
// (0x0019B51C, 640 of them) and keep in the table at 0x00727C28. Only what the start-up reads is here: each profile's
// id and the model files 0x0019B064 loads for it, and what making an actor asks of it (docs/stages.md, "The actors made,
// ported"). The actor stories give each profile its native create function, in place of the original's code address
// (+0x04): none has one yet.
#ifndef ALBW_GAME_ACTOR_ACTOR_PROFILE_H
#define ALBW_GAME_ACTOR_ACTOR_PROFILE_H

#include <cstdint>

namespace sead {
class Heap;
class LoadedResource;
}  // namespace sead

namespace albw {

class Actor;
struct Placement;

constexpr uint32_t kActorIds = 0x280;

// The values are what the static initializers leave in all 640.
struct ActorProfile {
    // The actor made in the current heap from its record, or null (0x004C4884 calls it). None: not ported.
    Actor* (*make)(const Placement& record) = nullptr;   // +0x04
    uint32_t id = 0;                                // +0x08
    uint8_t m20 = 1;                                // +0x20 (0x003250B4): 1, an entry of a room file is made at all
    // +0x21 (0x003250B8): how an entry with a serial waits for its room: 1 or 2 in the stage's list, else it does not
    uint8_t m21 = 1;
    uint8_t m22 = 0;             // +0x22: 1 for the lights' first number of its room, else their second (Actor::lightsNumber)
    uint8_t m23 = 0;             // +0x23: 2 sets bits 16 and 19 of its models' instances' flags (0x004CE0BC)
    uint32_t m28 = 4;            // +0x28: KB of heap for each link of a record of "TYP" 9
    uint32_t m2C = 0;            // +0x2C: a float's bits, 0.0; its models' instances copy it, and the next
    uint32_t m30 = 0x3F000000;   // +0x30: 0.5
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
