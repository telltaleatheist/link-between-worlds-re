// The actors' profiles (docs/actors.md, "The profiles"): one per actor id, which the game's static initializers make
// (0x0019B51C, 640 of them) and keep in the table at 0x00727C28. Only what the start-up reads is here: each profile's
// id and the model files 0x0019B064 loads for it, and what making an actor asks of it (docs/stages.md, "The actors made,
// ported"). The kinds that are ported have their native create function in place of the original's code address (+0x04).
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

// How big a kind's shape is, as a share of its entry's scale (0x10 bytes; 0x00118528).
struct ActorShape {
    int16_t type = 0;                       // +0x00: Shape::Type; 0 for none
    uint16_t m02 = 0;                       // +0x02
    float scale[3] = {1.0f, 1.0f, 1.0f};    // +0x04
};

// One of a kind's shadows (0x1C bytes; 0x00119A18). It is made from sead's (1, 1, 1), which on the 3DS is itself made only after
// every profile is (0x005A8AD0), so the scale begins as 0.
struct ActorShadowRow {
    int16_t shape = 0;                      // +0x00: which of the shadows' shapes (0x0015137C); below 0, none
    uint8_t m02 = 0;                        // +0x02
    uint8_t kind = 0;                       // +0x03: set, it is in the second of the shadows' two lists
    float scale[3] = {0.0f, 0.0f, 0.0f};    // +0x04
    float offset[3] = {0.0f, 0.0f, 0.0f};   // +0x10: from the actor
};

// How a kind answers what touches it (0x38 bytes; 0x003A117C). Only whether it is set is read by what is ported.
struct ActorReaction {
    uint32_t m34 = 0;   // +0x34: 0, it is not
};

// The values are what the static initializers leave in all 640. What the player's Archive/ActorProfile.szs changes of them
// (Object00706E20::makeHeaps) is not ported.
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
    float m34 = 400.0f;          // +0x34: how far from the camera's middle its actors are still seen, squared; below 0 any
    ActorShape shapes[4];        // +0x38
    ActorShadowRow shadows[4];   // +0x78
    ActorReaction reactions[4];  // +0xE8
    sead::LoadedResource* models[0x20] = {};        // +0x1C8: 0x0019B51C clears them
};

// 0x0019B04C: the profile for `id` (the table at 0x00727C28); an id past the table gives the first's.
ActorProfile* actorProfile(uint32_t id);

// The kind's name (its SafeStrings at +0x0C and +0x1C, both the game's table's at 0x00729028).
const char* actorName(const ActorProfile& profile);
// 0x0054DE00: a profile's reaction `index`, null past the four.
const ActorReaction* actorReaction(const ActorProfile& profile, uint32_t index);

// 0x0019B064: each of the profile's model files ("Actor/<name>.bch", from the game's tables) not loaded yet, loaded
// through the render manager (0x00504D48) from the "World" archive, from the device 0x001E2444 finds unless
// `anyDevice`, made in `heap` (the current heap when null).
void loadActorModels(ActorProfile& profile, bool anyDevice, sead::Heap* heap);

// 0x002610A0: the model files of every actor in `group` (the game's tables) loaded (0x0019B064).
void loadActorGroup(int32_t group);

}  // namespace albw

#endif
