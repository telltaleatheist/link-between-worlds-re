// The links between the game's things and their effects and sounds (docs/effects.md, "The links"): the player's file
// Elink/Jack.bin names, for each user ("CommonUser", an actor's kind), the effects it may call for and where each of them
// goes; Sound/Slink.bin does the same for sounds. The binary has no type names; these names are ours.
#ifndef ALBW_GAME_EFFECT_EFFECT_LINKS_H
#define ALBW_GAME_EFFECT_EFFECT_LINKS_H

#include <cstdint>
#include <map>
#include <vector>

#include "game/effect/sound_links.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"

namespace sead {
class Heap;
class LoadedResource;
}  // namespace sead

namespace albw {

struct Pool40;
struct PoolEntry40;
struct PoolEntry48;
class ActorEffects;

namespace display {
class ModelAnimator;
class ModelInstance;
}
namespace effect {
struct Slot288;
}

// Several of a user's calls that go by one name (0x14 bytes in the file).
struct EffectCallGroup {
    const char* name = nullptr;   // +0x04
    uint32_t m08 = 0;             // +0x08
    bool endless = false;         // +0x0C: one of its calls is
    int16_t first = 0, last = -1;   // +0x10, +0x12: which calls they are
};

// One effect a user may call for (0x68 bytes in the file, whose places the offsets are).
struct EffectCall {
    uint32_t index = 0;                 // +0x00: its place among the user's, as the file has it
    EffectCallGroup* group = nullptr;   // +0x04
    int32_t material = -1;              // +0x0C: the numbers its names have in the user's three lists, -1 with none
    int32_t option = -1;                // +0x14
    int32_t light = -1;                 // +0x1C
    int16_t resource = 0;               // +0x24: the effect file its emitter set is in, by its number
    uint16_t set = 0xFFFF;              // +0x26: the set's number in it; 0xFFFF when no file has it
    const char* place = "";             // +0x28: the name of the place it is put at
    uint8_t b30 = 0;                    // +0x30: what it takes of that place (EffectFollow); but for 0, with no such name it needs the
                                        // user's own
    uint8_t b31 = 0;                    // +0x31: 1: it stays where it is put first
    uint8_t b32 = 0;                    // +0x32: 1: it needs that in any case
    uint8_t pauseGroup = 0xFF;          // +0x33
    uint8_t endless = 0;                // +0x34: one of the set's emitters never stops, or the file's +0x3A says so
    uint8_t b37 = 0;                    // +0x37: for a link that is not seen: 0 or 1, it starts no emitters. As it goes on, 0 ends it, 1 stops
                                        // it until the link is seen, 2 holds it still, undrawn, 3 leaves it be
    int16_t ahead = 0;                  // +0x38: the frames it has already gone on for when it starts
    float scale = 0.0f;                 // +0x3C: these three in the place's own directions
    float move[3] = {};                 // +0x40
    float turn[3] = {};                 // +0x4C: in radians, about x, then y, then z
    float color[3] = {};                // +0x58
    float alpha = 0.0f;                 // +0x64
};
// EffectCall::b30: which way an effect is turned and how large it is.
enum EffectFollow : uint8_t {
    kFollowScale = 0,        // as the place is, and as large as its thing
    kFollowScaleAll = 1,     // that, how far off it is put too
    kFollowTurn = 2,         // turned as the place is alone
    kFollowOnlyScale = 3,    // where the place is, as large as its thing, not turned
    kFollowPosition = 4,     // where the place is alone
};

// Something a slot, a state or a clip of the thing's by its name, calls out over time (0x3C bytes in the file: the group it
// calls for is named at +0x08, the frames from and to are at +0x10 and +0x14), with a value the owner is asked for; and the
// slots (0xC bytes).
struct EffectValue {
    uint32_t index = 0;        // +0x00: its place among the user's, as the file has it
    uint32_t m04 = 0;          // +0x04: as the file has it: one that is not 0 goes on when another slot has it too
    const char* slot = "";     // +0x0C
    int32_t from = 0, to = 0;  // +0x10, +0x14: the first frame, and the one after the last
    uint16_t flags = 0;        // +0x18 (EffectValueFlag): what it has in place of its call's
    uint8_t once = 0;          // +0x1A: its slot's steps don't start it again
    const char* value = "";    // +0x1C
    float scale = 0.0f;        // +0x20
    float move[3] = {};        // +0x24
    float turn[3] = {};        // +0x30
};
enum EffectValueFlag : uint16_t {
    kValuePlace = 1,           // the owner's value of its name is the place
    kValueScale = 2,
    kValueMove = 4,            // and the next two, one for each axis
    kValueTurn = 0x20,         // likewise
};
struct EffectValueSlot {
    const char* name = "";     // +0x04
    int16_t first = 0, last = -1;   // +0x08, +0x0A
};

// A user's part of the effects' file: what 0x004A21F8 makes of it. The original writes its pointers and numbers over the
// file's own words; here they are kept beside the file (#847).
struct EffectCalls {
    int32_t callCount = 0, valueCount = 0, groupCount = 0, slotCount = 0;   // +0x04, +0x08, +0x0C, +0x10
    std::vector<EffectCall> calls;
    std::vector<EffectCallGroup> groups;
    std::vector<EffectValue> values;
    std::vector<EffectValueSlot> slots;
};

// One of the two files as they are used: its bytes, and what is kept beside them. It goes with the resource.
struct LinkFile {
    LinkFile(const uint8_t* data_, uint32_t size_) : data(data_), size(size_) {}
    LinkFile(const LinkFile&) = delete;
    LinkFile& operator=(const LinkFile&) = delete;
    // The one of a loaded resource, made the first time it is asked for.
    static LinkFile* of(sead::LoadedResource& resource);

    const uint8_t* const data;
    const uint32_t size;
    std::map<uint32_t, EffectCalls> users;       // by their place in the file: the effects'
    std::map<uint32_t, SoundCalls> soundUsers;   // the sounds'
};

// What is found under a name: the file and the place in it; no file when nothing is.
struct LinkFound {
    LinkFile* file = nullptr;
    uint32_t at = 0;
    explicit operator bool() const { return file != nullptr; }
};

// Room for sixteen files, kept for an owner (0x10 bytes; vtable 0x006F7E34 from 0x004A2704, 0x006F7FD8 from 0x004A6D24).
struct LinkFiles {
    static constexpr uint32_t k3dsSize = 0x10;
    // 0x004A2704 (0x004A6D24): `count` places from `heap`, cleared (0x001164F4).
    LinkFiles(uint32_t vtable_, const void* owner_, sead::Heap* heap, int32_t count_);
    void clear(int32_t i);        // 0x004A26B0: place `i` emptied; every one for an `i` below 0
    int32_t add(LinkFile* file);  // 0x004A2658 (0x004A6CD4): in the first empty place; its number, -1 with none
    // 0x005810A4: the effects' user of that name, in the first file that has it. A file that is not one of version 9 is
    // passed over.
    LinkFound findEffects(const Pool40& pool, const char* name) const;
    // 0x00581850: the sounds' user of that name, in files of version 0x32. The original writes the place of the file's
    // names into what it finds (+0x1C).
    LinkFound findSounds(const char* name) const;

    uint32_t vtable;              // +0x00
    int32_t count;                // +0x04
    LinkFile** files = nullptr;   // +0x08
    const void* owner;            // +0x0C
};

// What has effects: it is asked where the place of a name is.
class EffectOwner {
public:
    // The virtual +0x00: the matrix (or the value) it has by that name; null for none.
    virtual const float* placeOf(const char* name) = 0;

protected:
    ~EffectOwner() = default;
};

// What an effect link is asked for with (0x24 bytes on a caller's stack).
struct EffectLinkArg {
    // 0x003529A0, which runs on into 0x004A20EC.
    EffectLinkArg(const char* name_, EffectOwner* owner_) : name(name_), owner(owner_) {}

    const char* name;                  // +0x00: the user's
    EffectOwner* owner;                // +0x04
    const float* matrix = nullptr;     // +0x08
    const float* position = nullptr;   // +0x0C
    const float* scale = nullptr;      // +0x10: none: 1, 1, 1
    int32_t lists = 1;                 // +0x14: how many of the link's `lists`
    int32_t m18 = -1;                  // +0x18: the links' +0x28 and +0x20 when it is not -1
    int32_t m1C = -1;                  // +0x1C: their +0x24 and +0x1C
    uint32_t m20 = 0;                  // +0x20
};

struct NameList;
struct EffectUser;

// A user's part of the file, or none (0x28 bytes).
struct EffectUserFile {
    static constexpr uint32_t k3dsSize = 0x28;
    EffectUserFile(EffectUser* user_, Pool40* pool_) : user(user_), pool(pool_) {}   // 0x004A25C8
    // 0x004A21EC and 0x004A21F8: what is found taken in: its names looked up in the user's lists and the pool's, its effects
    // in the effect system's files.
    void take(const LinkFound& found);
    const EffectCallGroup* findGroup(const char* name) const;   // 0x00111008: null for none
    const EffectValueSlot* findSlot(const char* name) const;    // 0x001102AC: null for none
    // 0x001113A0: the call of `group` that fits a ground, an option and a light best: one that asks for all three just so, else
    // the first with the best of what it asks for. One that asks for another does not fit. Null for none.
    const EffectCall* findCall(const EffectCallGroup& group, int32_t material, int32_t option, int32_t light) const;

    static const EffectCalls kNone;       // 0x007161D8: a user with nothing
    const EffectCalls* calls = &kNone;    // +0x00
    const EffectCalls* taken = &kNone;    // +0x04: the same, but for a user whose version is wrong
    EffectUser* user;                     // +0x20
    Pool40* pool;                         // +0x24
};

// A user of a name in a heap (0x34 bytes): what its links share.
struct EffectUser {
    static constexpr uint32_t k3dsSize = 0x34;
    EffectUser(const char* name_, sead::Heap* heap_, Pool40* pool_);   // 0x004A27A4
    void read(const LinkFiles* files);   // 0x004A2754: its part of the file taken in, unless it is

    sead::TListNode<EffectUser> node{this};   // +0x00
    const char* name;                         // +0x08
    EffectUserFile* file;                     // +0x0C
    sead::ListImpl links;                     // +0x10: their `node`s
    int32_t m1C = 0;                          // +0x1C: where in a link its node is
    NameList* materials = nullptr;            // +0x20
    NameList* options = nullptr;              // +0x24
    NameList* lights = nullptr;               // +0x28
    sead::Heap* heap;                         // +0x2C
    uint32_t m30 = 0;                         // +0x30
};

// Where one of a link's effects goes: a matrix, and a position with it when the matrix is the owner's own (8 bytes).
struct EffectPlace {
    const float* matrix;
    const float* position;
};

// An effect a link has started: its entry, and the number it had then; once the entry has another, the effect is over (8 bytes,
// by value).
struct EffectLink;
struct EffectPlayed {
    PoolEntry40* entry = nullptr;
    uint32_t id = 0;
    bool own() const;   // inlined: its entry is still its own
    void end() const;   // inlined: 0x00110848 with its entry while that is still its own
    void fadeOut() const;   // 0x004A3788: the same, but its emitters fade out though the effect is not an endless one
    bool goes() const;  // 0x005811E8: it goes on: by its two flags, or by its set of emitters, still its own and with one alive
    void place(const float matrix[12]) const;   // inlined: PoolEntry40::place while its entry is its own
    void drop() const;  // inlined: it is over at once, and its emitters gone, while its entry is its own
    // 0x00352128: an effect of that name now, in place of what it was, which is told to end; with no link, nothing.
    void startIn(EffectLink* link, const char* name);
};

// A value a link has asked its owner for, and what goes on for it (0x10 bytes).
struct EffectLinkValue {
    const float* value;    // +0x00
    EffectPlayed played;   // +0x04: 0x004A1D4C clears its entry alone
    uint8_t started = 0;   // +0x0C: it was, since its slot was; left as the heap's memory was until then
};

// One of a link's lists of the effects that go (0xC bytes; 0x004A1AE0 clears the first word alone).
struct EffectLinkList {
    const EffectValueSlot* slot = nullptr;   // +0x00: what it goes through now
    int32_t frame = 0;                       // +0x04: where it is; left as the heap's memory was until then, as the next
    int32_t last = 0;                        // +0x08: where it was as it was last stepped
};

// What an effect is started with (0x10 bytes on the caller's stack).
struct EffectStart {
    const EffectCallGroup* group = nullptr;   // +0x00: null for none by that name
    const EffectCall* call = nullptr;         // +0x04: which of its calls; 0x00110DF0 finds it
    const EffectValue* value = nullptr;       // +0x08: what it is started for, and that one's list; null for one by itself
    EffectLinkList* list = nullptr;           // +0x0C
};

// The effects of one thing (0x5C bytes).
struct EffectLink {
    static constexpr uint32_t k3dsSize = 0x5C;
    EffectLink(const EffectLinkArg& arg, Pool40* pool_, EffectUser* user_, sead::Heap* heap);   // 0x004A210C
    void setUp(sead::Heap* heap);   // 0x004A1BFC: its user's part of the file, and room for what it asks for
    void findPlaces();              // 0x004A1D58: each of its effects' places and its values, asked of its owner
    // 0x004A19EC: the effects that go in `list` let go of, to end by themselves, and the list emptied.
    void closeList(EffectLinkList* list);
    void emptyLists();              // what 0x004A1B00 and 0x004A1FCC do with its lists
    void reset();                   // 0x004A1B00: the same for every effect it has going, and its lists emptied
    // 0x0010F958: its list `how` goes through the slot of that name from `frame` on, or through none: the values that frame is
    // among are started, and what the slot before had going is told to end, but for what a value of the new one goes on with.
    void play(const char* name, int32_t frame, int32_t how);
    void play(EffectLinkList& list, const char* name, int32_t frame);   // 0x0010F970
    void play(EffectLinkList& list, const EffectValueSlot* slot, int32_t frame);   // 0x0010FD9C
    // 0x001107D8: the effect a value names started for a list.
    EffectPlayed startValue(const EffectValue& value, EffectLinkList& list);
    // 0x00110DF0: an effect of a group for a ground, an option and a light. None when no call fits and the group is not endless,
    // or no entry is free. FIX (A): none has the number 0; the original leaves there what a register held.
    EffectPlayed start(EffectStart what, int32_t material, int32_t option, int32_t light);
    // 0x004A1F20: each list stepped, then each effect it has going (0x004A2934); those that are over are taken out.
    void step();
    // 0x004A1860: a list's values whose frame has come started, and those whose last one is past told to end.
    void stepList(EffectLinkList& list);
    void letGo();                   // 0x004A1FCC: every effect it has going ended, its lists emptied, and it leaves its user

    sead::TListNode<EffectLink> node{this};    // +0x00
    Pool40* pool;                              // +0x08
    EffectUser* user;                          // +0x0C
    EffectOwner* owner;                        // +0x10
    const float* matrix;                       // +0x14: the identity with none
    const float* ownMatrix;                    // +0x18: as it was given
    const float* position;                     // +0x1C
    const float* scale;                        // +0x20
    int32_t m24 = -1, m28 = -1;                // +0x24, +0x28
    int32_t room = -1;                         // +0x2C: the kind of place
    ActorEffects* effects = nullptr;           // +0x30
    uint8_t m34 = 0;                           // +0x34
    EffectLinkList* lists = nullptr;           // +0x38
    int32_t listCount;                         // +0x3C
    uint8_t unseen = 0;                        // +0x42: its thing's model is not drawn, in the first pass at least
    sead::ListImpl playing;                    // +0x44: the PoolEntry40s
    int32_t m50 = 0;                           // +0x50: where in one its node is
    EffectPlace* places = nullptr;             // +0x54: one a call
    EffectLinkValue* values = nullptr;         // +0x58: one a value
};

// 0x004A3968: a link made for `arg` in `heap` (the current one when null), with a user of that name in that heap, made when
// there is none.
EffectLink* makeEffectLink(Pool40& pool, const EffectLinkArg& arg, sead::Heap* heap);

// 0x004A323C: where an effect is to be, how it is turned and how large: its call's numbers, or its value's in their place, on the
// place it was started for.
void placeEffect(float out[12], const EffectCall& call, const EffectValue* value, const EffectLink& link);

// 0x00714AB0: the next effect's number, never 0.
extern uint32_t gEffectNumber;
// 0x004A1B9C: the link's effects of that name started, with what it keeps for all of them.
EffectPlayed startEffect(EffectLink& link, const char* name);

// What keeps a thing's effects and sounds going (vtable 0x006E34E8, 0x40 bytes; an actor's is at its +0x324).
class ActorEffects final : public sead::IDisposer {
public:
    static constexpr uint32_t k3dsSize = 0x40;
    // How an effect is called for by name (0x0010F958's last argument).
    enum How { kFrom = 0, kState = 1, kNow = 2 };

    // 0x003529C0: it joins the current heap.
    explicit ActorEffects(uint32_t address3ds)
        : sead::IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}
    ActorEffects() : sead::IDisposer(nullptr, HeapNullOption::NoHeap, 0) {}
    // 0x00352A28: nothing without links. While links are stepped (Object70A500's +0x298), "onFinish" called for and a last step
    // of each, when +0x3A is set; while they are not, its effects let go of. Then both links let go.
    ~ActorEffects() override;

    // 0x003525AC: its links made, once, put among those stepped each frame, and "onInitialize" called for, then what its
    // states and its clip are at. With `sounds` its sounds' link is made first, for that. No link is made for a user no file has
    // when there are no sounds either.
    void start(const EffectLinkArg& arg, SoundOwner* sounds);
    // 0x0010DBBC: the effects and sounds of that name, from that frame; nothing for no name.
    void play(const sead::SafeString& name, float frame, How how);
    void play(const sead::SafeString& name, float frame) { play(name, frame, kFrom); }   // 0x0010DBB4
    // 0x00352210: how far the clip has come that calls for those in `line` of its links' lists.
    void logFrame(int32_t line, float frame);
    // 0x003524B0, each frame links are stepped: how far its model's first clip has come told to its links' first lists, whether
    // the model is drawn, and both links stepped; the sounds' not while the sounds are paused. Nothing without effects.
    void step();
    // 0x0035227C: the kind of ground its effects, and then its sounds, are for; nothing without effects.
    void setGround(int32_t kind);
    void setOption(int32_t option);   // 0x003521F0: the same for the option they are for

    // Its thing's states: the name of each, and the one it is in.
    struct States {
        struct State {
            sead::SafeString name;   // of 0x24 bytes on the 3DS
        };
        int8_t now = -1;                   // +0x04: below 0 for none
        uint32_t count = 0;                // +0x08
        const State* states = nullptr;     // +0x0C
        ActorEffects* effects = nullptr;   // +0x10
    };

private:
    void startSounds(const EffectLinkArg& arg, SoundOwner* owner);   // 0x003525AC's part for the sounds' link

public:
    sead::TListMember<ActorEffects> node{this};  // +0x10: among Object70A500's `list`
    EffectLink* m20 = nullptr;                   // +0x20: its effects
    SoundLink* m24 = nullptr;                    // +0x24: its sounds
    display::ModelInstance* model = nullptr;     // +0x28 (the actor's +0x34C)
    display::ModelAnimator* m2C = nullptr;       // +0x2C: its model's clips, each of which calls for effects by its name
    States* m30 = nullptr;                       // +0x30
    uint16_t m34 = 0, m36 = 0, m38 = 0;          // +0x34, +0x36, +0x38
    uint8_t m3A = 1;                             // +0x3A
    uint8_t playsEffects = 1;                    // +0x3B: its user has names to call for: not for one with calls alone
    uint8_t playsSounds = 1;                     // +0x3C
    uint8_t m3D = 1;                             // +0x3D
};

// "CommonUser" (vtable 0x006F8080, 0x5C bytes): what has the effects that are nobody's own. It has no places.
class CommonEffects final : public EffectOwner {
public:
    static constexpr uint32_t k3dsSize = 0x5C;
    explicit CommonEffects(uint32_t address3ds) : effects(address3ds + 4) {}
    const float* placeOf(const char*) override { return nullptr; }   // 0x0051E964

    ActorEffects effects;   // +0x04
    float position[3];      // +0x44: left as the heap's memory was, and so is `scale`
    float scale[3];         // +0x50
};

// What the links call, for the tests to put their own answers in its place. What is not ported stops at its address.
struct EffectLinkParts {
    using Start = EffectStart;
    void (*play)(EffectLink* link, const char* name, int32_t frame, int32_t how);              // 0x0010F958
    void (*playSounds)(SoundLink* link, const char* name, int32_t frame, int32_t how);         // 0x0010F9AC
    const char* (*clipName)(const display::ModelAnimator& clips, int32_t clip);                 // 0x005229E8
    const EffectCallGroup* (*findGroup)(EffectUserFile* file, const char* name);               // 0x00111008
    EffectPlayed (*start)(EffectLink& link, const Start& what, int32_t m24, int32_t m28, int32_t room);   // 0x00110DF0
    void (*stepEffects)(EffectLink* link);                                                     // 0x004A1F20
    void (*stepSounds)(SoundLink* link);                                                       // 0x004A6784
    void (*endEffect)(PoolEntry40& entry);                                                     // 0x00110848
    void (*endSet)(effect::Slot288& set);                                                      // 0x003F7FA0
    void (*stopSound)(PoolEntry48& entry, int32_t how);                                        // 0x004A6DE0
    uint32_t (*joint)(display::ModelInstance& model, const sead::SafeString& name);            // 0x00564A78: 0xFFFF for none
    // An effect's emitters started; a step of an effect (not 0 once it is over).
    void (*startEmitters)(PoolEntry40& entry, const EffectCall& call);                         // 0x00111AA0
    int32_t (*stepEffect)(PoolEntry40& entry);                                                 // 0x004A2934
    // Not ported: told of an effect that has been given its color, and of each at the end of its step: the lights of the place
    // it is in, and the light it gives. The original calls them as the virtuals +0x0C and +0x10 of the object at the pool's
    // +0x38, the only one of its class.
    void (*colored)(PoolEntry40& entry);                                                       // 0x0020029C
    void (*stepped)(PoolEntry40& entry);                                                       // 0x001FFE2C
    // The sound of an effect's name (sound_play.h).
    void (*soundOf)(SoundLink& link, const char* name);                                        // 0x004A6694
};
extern EffectLinkParts gEffectLinkParts;

}  // namespace albw

#endif
