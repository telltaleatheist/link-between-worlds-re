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
class ByamlIter;
struct Placement;

constexpr uint32_t kActorIds = 0x280;
constexpr uint32_t kHitWeapons = 0x12;

// How big a kind's shape is, as a share of its entry's scale (0x10 bytes; 0x00118528). It begins as 0, not 1: as ActorShadowRow's.
struct ActorShape {
    int16_t type = 0;                       // +0x00: Shape::Type; 0 for none
    uint16_t m02 = 0;                       // +0x02: 1 once the actor's file has it
    float scale[3] = {0.0f, 0.0f, 0.0f};    // +0x04
};

// One of a kind's shadows (0x1C bytes; 0x00119A18). It is made from sead's (1, 1, 1), which on the 3DS is itself made only after
// every profile is (0x005A8AD0), so the scale begins as 0.
struct ActorShadowRow {
    int16_t shape = 0;                      // +0x00: which of the shadows' shapes (0x0015137C); below 0, none
    uint8_t m02 = 0;                        // +0x02: 1 once the actor's file has it
    uint8_t kind = 0;                       // +0x03: set, it is in the second of the shadows' two lists
    float scale[3] = {0.0f, 0.0f, 0.0f};    // +0x04
    float offset[3] = {0.0f, 0.0f, 0.0f};   // +0x10: from the actor
};

// How a kind hits, and what hits do to it (0x38 bytes; 0x003A117C). Only whether it is set is read by what is ported; the
// fields are named for what the actors' files call them (docs/stages.md, "The player's profiles").
struct ActorReaction {
    int16_t attack = 0;        // +0x00: "A_Attack"
    int16_t life = 4;          // +0x02: "D_Life"
    int16_t targetList = 0;    // +0x04: "A_Group", which of the lists of targets (targetListName)
    int16_t damage = -1;       // +0x06: "A_Damage", the way the one hit is hurt: 0 normal, 1 middle, 2 big ... 9 ice; -1 none
    int16_t element = -1;      // +0x08: "A_DmgAttr": 0 normal, 1 fire, 2 sand, 3 ice; -1 none of them
    int16_t weapon = -1;       // +0x0A: "A_Weapon", what it hits as (hitWeaponName): 0x1F none; -1 unknown
    int16_t drops = 0;         // +0x0C: "D_Release", what it leaves behind (dropName); -1 none of them
    int16_t taken[kHitWeapons] = {};   // +0x0E: how it takes each kind of hit; low byte 0, it isn't touched (0x00589E40)
    uint16_t m32 = 0;          // +0x32: nothing sets it, but a list of shapes or shadows that is too long
    uint32_t m34 = 0;          // +0x34: 0, it is not set
};

// The values are what the static initializers leave in all 640; the player's Archive/ActorProfile.szs changes most of them
// (Object00706E20::makeHeaps, readActorProfile).
struct ActorProfile {
    // The actor made in the current heap from its record, or null (0x004C4884 calls it). None: not ported.
    Actor* (*make)(const Placement& record) = nullptr;   // +0x04
    uint32_t id = 0;                                // +0x08
    const float* modelSize = nullptr;               // +0x14: how big its model is (GameTables::actorModelSizes)
    uint8_t m20 = 1;                                // +0x20 (0x003250B4): 1, an entry of a room file is made at all
    // +0x21 (0x003250B8): how an entry with a serial waits for its room: 1 or 2 in the stage's list, else it does not
    // (the player's files set it to 2 for eight kinds, 0x00324AC4)
    uint8_t m21 = 1;
    uint8_t m22 = 0;             // +0x22: 1 for the lights' first number of its room, else their second (Actor::lightsNumber)
    uint8_t m23 = 0;             // +0x23: 2 sets bits 16 and 19 of its models' instances' flags (0x004CE0BC)
    int32_t person = -1;         // +0x24: "ExtraName", one of the 85 people and places (personName); -1 none
    uint32_t m28 = 4;            // +0x28: KB of heap for each link of a record of "TYP" 9
    uint32_t m2C = 0;            // +0x2C: a float's bits, 0.0; its models' instances copy it, and the next
    uint32_t m30 = 0x3F000000;   // +0x30: 0.5
    float m34 = 400.0f;          // +0x34: how far from the camera's middle its actors are still seen, squared; below 0 any
    ActorShape shapes[4];        // +0x38
    ActorShadowRow shadows[4];   // +0x78
    ActorReaction reactions[4];  // +0xE8
    sead::LoadedResource* models[0x20] = {};        // +0x1C8: 0x0019B51C clears them

    // 0x0054DD3C: its shadow `i`, null past the four; 0x0054DD54: whether the actor's file has that one.
    const ActorShadowRow* shadow(uint32_t i) const { return i < 4 ? &shadows[i] : nullptr; }
    bool hasShadow(uint32_t i) const { return i < 4 && shadows[i].m02 != 0; }
};

// 0x0019B04C: the profile for `id` (the table at 0x00727C28); an id past the table gives the first's.
ActorProfile* actorProfile(uint32_t id);

// The kind's name (its SafeStrings at +0x0C and +0x1C, both the game's table's at 0x00729028).
const char* actorName(const ActorProfile& profile);
// 0x0054DE00: a profile's reaction `index`, null past the four.
const ActorReaction* actorReaction(const ActorProfile& profile, uint32_t index);

// 0x00324AC4: what an actor's own file says put in its profile. What it leaves out stays as it was, but for the type of a shape
// or a shadow it has and the numbers of a reaction's `taken`, which are then 0.
void readActorProfile(ActorProfile& profile, const ByamlIter& file);

// The names of the numbers in a profile. 0x0011FBD4: what is left behind; `drop` below 0x19.
const char* dropName(uint32_t drop);
// 0x00433B08: what hits; -1 "Unknown", 0x1F "None", else below kHitWeapons.
const char* hitWeaponName(int32_t weapon);
// 0x00434C3C: a list of targets (docs/collision.md, "Who is hit"); `list` below 15.
const char* targetListName(uint32_t list);
// 0x00436824: a person or place of ActorProfile::person; "Unknown" for any other.
const char* personName(uint32_t person);
// The numbers of the names: 0x0011F890, 0x00433944, 0x004349EC, 0x0043377C, 0x00434AB8 and 0x00436758. For no name of its list
// each gives -1, but the list of targets 0, "Unknown".
int32_t findDrop(const char* name);
int32_t findHitWeapon(const char* name);
int32_t findTargetList(const char* name);
int32_t findDamage(const char* name);
int32_t findElement(const char* name);
int32_t findPerson(const char* name);

// 0x0019B064: each of the profile's model files ("Actor/<name>.bch", from the game's tables) not loaded yet, loaded
// through the render manager (0x00504D48) from the "World" archive, from the device 0x001E2444 finds unless
// `anyDevice`, made in `heap` (the current heap when null).
void loadActorModels(ActorProfile& profile, bool anyDevice, sead::Heap* heap);

// 0x002610A0: the model files of every actor in `group` (the game's tables) loaded (0x0019B064).
void loadActorGroup(int32_t group);
// 0x0026110C: the model files of every actor in `group` forgotten by its profile (0x0019B4D4); nothing for the group 0.
void dropActorGroup(int32_t group);

}  // namespace albw

#endif
