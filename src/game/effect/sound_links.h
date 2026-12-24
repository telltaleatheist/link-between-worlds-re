// The links between the game's things and their sounds (docs/effects.md, "The links"; effect_links.h has those to effects): the
// player's file Sound/Slink.bin names, for each user (an actor's kind), what it calls out and the sounds each call makes. The
// binary has no type names; these names are ours.
#ifndef ALBW_GAME_EFFECT_SOUND_LINKS_H
#define ALBW_GAME_EFFECT_SOUND_LINKS_H

#include <cstdint>
#include <vector>

#include "game/sead/list.h"
#include "game/sound/sound_ranges.h"

namespace sead {
class Heap;
}  // namespace sead

namespace albw {

struct Pool48;
struct NameList;
struct LinkFound;
struct SoundUser;

namespace sound {
class Entry109994;
}  // namespace sound

// What a thing's sounds are made for: it gives each a sound object, takes it back (its virtuals +0x00 and +0x04, 0x0029788C and
// 0x002978EC) and is asked where the place of a name is. Every actor with sounds has one, at its +0x408.
class SoundOwner {
public:
    // The virtual +0x00: a sound object for one of its sounds, or null. +0x04: one given back.
    virtual sound::Entry109994* takeObject() = 0;
    virtual void giveBack(sound::Entry109994* object) = 0;
    // The virtual +0x08 (0x00540AF8, which asks the thing itself, EffectOwner::placeOf): the matrix of that name; null for none.
    virtual const float* placeOf(const char* name) = 0;

protected:
    ~SoundOwner() = default;
};

// Several of a user's sounds that go by one name (0xC bytes in the file, whose places the offsets are).
struct SoundCallGroup {
    const char* name = "";          // +0x04
    int16_t first = 0, last = -1;   // +0x08, +0x0A: which sounds they are
};

// One of a user's sounds (0x44 bytes in the file).
struct SoundCall {
    SoundCallGroup* group = nullptr;   // +0x04
    int32_t material = 0;              // +0x0C: the numbers its names have in the user's two lists, 0xFFFF with none
    int32_t option = 0;                // +0x14
    uint32_t sound = 0;                // +0x1C: its number in the sound archive
    const char* place = "";            // +0x3C: the name of the place it is at
    uint8_t b42 = 0;                   // +0x42: the two numbers are the file's own
};

// What a thing calls out, a state or a clip of its (0xC bytes in the file).
struct SoundSlot {
    const char* name = "";          // +0x04
    int16_t first = 0, last = -1;   // +0x08, +0x0A: which of the slots' calls are its
};

// One thing made to sound by a slot (0x3C bytes in the file).
struct SoundSlotCall {
    SoundSlot* slot = nullptr;   // +0x04
    int32_t start = 0;           // +0x10: the frame it starts at
    int32_t end = 0;             // +0x14: the frame it is over at; below 0 none
    uint32_t called = 0;         // +0x08: a sound's number in the archive with bit 4 of `flags` set, else one of the user's
                                 // groups; +0x0C is where a group of that number is, a sound's number too
    uint16_t flags = 0;          // +0x18
};

// A user's part of the sounds' file: what 0x004A693C makes of it. The original writes its pointers and numbers over the
// file's own words; here they are kept beside the file (#847). There may be more calls than the header says, where a range
// names one past them.
struct SoundCalls {
    int32_t groupCount = 0, slotCount = 0, callCount = 0, slotCallCount = 0;   // +0x0C, +0x10, +0x14, +0x18
    std::vector<SoundCallGroup> groups;
    std::vector<SoundSlot> slots;
    std::vector<SoundCall> calls;
    std::vector<SoundSlotCall> slotCalls;
    // The same records as sound_ranges.h reads them, one a group, a call and a slot's call.
    std::vector<sound::RangeName> rangeNames;
    std::vector<sound::RangeEntry> ranges;
    std::vector<sound::RangeEntryB> slotRanges;
};

// A user's part of the file, or none (0x24 bytes; +0x04 to +0x18 are its tables' places in the file).
struct SoundUserFile {
    static constexpr uint32_t k3dsSize = 0x24;
    SoundUserFile(SoundUser* user_, Pool48* pool_) : user(user_), pool(pool_) {}   // 0x004A6C38

    static const SoundCalls kNone;      // 0x00716538: a user with nothing
    const SoundCalls* calls = &kNone;   // +0x00
    SoundUser* user;                    // +0x1C
    Pool48* pool;                       // +0x20

    // 0x004A6C10 and 0x004A693C: what is found taken in, or none: its names looked up in the user's lists and in the sound
    // archive. Done again each time, as the original does.
    static void take(SoundUserFile* self, const LinkFound& found);
    int32_t placedCalls() const;             // 0x004A6B8C: how many of its groups' sounds name a place
    const char* placeOf(int32_t i) const;    // 0x004A6B60: the place its `i`th sound names; null for none
};

// A user of a name in a heap (0x2C bytes): what its links share.
struct SoundUser {
    static constexpr uint32_t k3dsSize = 0x2C;
    SoundUser(const char* name_, sead::Heap* heap_, Pool48* pool_);   // 0x004A6D68

    sead::TListNode<SoundUser> node{this};   // +0x00
    const char* name;                        // +0x08
    SoundUserFile* file;                     // +0x0C
    sead::ListImpl links;                    // +0x10: their `node`s
    int32_t m1C = 0;                         // +0x1C: where in a link its node is
    NameList* materials = nullptr;           // +0x20
    NameList* options = nullptr;             // +0x24
    sead::Heap* heap;                        // +0x28
};

// What a sound link is asked for with (0x18 bytes on a caller's stack).
struct SoundLinkArg {
    SoundLinkArg(const char* name_, SoundOwner* owner_) : name(name_), owner(owner_) {}   // 0x004A6848

    const char* name;                  // +0x00: the user's
    SoundOwner* owner;                 // +0x04
    const float* matrix = nullptr;     // +0x08
    const float* position = nullptr;   // +0x0C
    int32_t lists = 1;                 // +0x10: how many of the link's `lists`
    uint8_t b14 = 0;                   // +0x14
};

// One of a link's lists of the sounds that go (0xC bytes; 0x004A6510).
struct SoundLinkList {
    const SoundSlot* m00 = nullptr;   // +0x00: the slot that is going
    int32_t m04 = -1;                 // +0x04: the frame it is at
    int32_t m08 = -1;                 // +0x08: the frame it was stepped to
};

// Where one of a link's sounds is, for each that names a place (8 bytes).
struct SoundPlace {
    int32_t call;         // +0x00: which of the user's
    const float* place;   // +0x04
};

// The sounds of one thing (0x4C bytes).
struct SoundLink {
    static constexpr uint32_t k3dsSize = 0x4C;
    SoundLink(const SoundLinkArg& arg, Pool48* pool_, SoundUser* user_, sead::Heap* heap);   // 0x004A6868
    void setUp(sead::Heap* heap);        // 0x004A6528: its user's part of the file, then its places
    void findPlaces(sead::Heap* heap);   // 0x004A6568: the places its sounds name, asked of its owner, and room for `played`
    // 0x004A7480: every sound it makes stopped, and it leaves its user.
    void letGo();

    sead::TListNode<SoundLink> node{this};   // +0x00
    Pool48* pool;                            // +0x08
    SoundUser* user;                         // +0x0C
    SoundOwner* owner;                       // +0x10
    const float* matrix;                     // +0x14: the identity with none
    const float* position;                   // +0x18
    int32_t m1C = 0xFFFF;                    // +0x1C
    int32_t m20 = 0xFFFF;                    // +0x20
    SoundLinkList* lists;                    // +0x24
    int32_t listCount;                       // +0x28
    SoundPlace* places = nullptr;            // +0x2C
    int32_t placeCount = 0;                  // +0x30
    uint8_t* played = nullptr;               // +0x34: one a slot's call, 0
    uint8_t b38;                             // +0x38
    sead::ListImpl playing;                  // +0x3C: the PoolEntry48s
    int32_t m48 = 0;                         // +0x48: where in one its node is
};

// 0x004A72F4: a link made for `arg` in `heap` (the current one when null), with a user of that name in that heap, made when
// there is none.
SoundLink* makeSoundLink(Pool48& pool, const SoundLinkArg& arg, sead::Heap* heap);

// 0x00581924: the number the sound archive has for a sound's name; -1 while no archive is open or when it is not in it.
uint32_t linkedSoundId(const char* name);

}  // namespace albw

#endif
