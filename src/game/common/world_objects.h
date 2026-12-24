// The world's objects that the rest of the game asks about, through the pointers at 0x0070B728, 0x0070C8E0, 0x0070D858,
// 0x0070FB60 and the like: most are made by the world's making (world_start.cpp, docs/world-frame.md). What each is has not been
// traced beyond the members here.
#ifndef ALBW_GAME_COMMON_WORLD_OBJECTS_H
#define ALBW_GAME_COMMON_WORLD_OBJECTS_H

#include <cstdint>

#include "game/common/object_0070b800.h"
#include "game/common/state_mgr.h"
#include "game/sead/delegate.h"
#include "game/sead/delegate_event.h"
#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/obj_array.h"
#include "game/sead/ptr_array.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"
#include "game/sead/str_tree_map.h"

namespace sead {
struct ControllerBase;
}

namespace albw {

class CommonText;
class DimScreen;
class DimScreenB;
struct RupeeCount;
struct UiNode4B9A10;

class Actor;
class ByamlIter;
class DungeonMap;
class PlayScreen;
class StageObject;
struct StageRoom;
struct HeapSafeString;
class LinkModels;
struct UiNode;
namespace player {
class Player;
class PlayerPart604;
class StateMachine;
struct WallWay;
}
namespace display {
class BchResource;
class ModelInstance;
}

// 0x00120B44: the bit an event flag's id has in the flag array, through the game's table at 0x0069BC52 (read from the
// player's code.bin; docs/saves.md, "The flag array"). Bit 0 is no flag.
uint32_t flagBit(uint32_t id);

// An event (0x30 bytes on the 3DS, vtable 0x006EE328): something that holds the game while it runs, such as a door or a talk. It
// waits in the queues of the object at 0x0070B728, which keeps the one that runs at its +0x44. Each kind of event is a class of
// its own (docs/world-frame.md, "The events").
class Object0070B728Part44 : public sead::IDisposer {
public:
    Object0070B728Part44() : IDisposer(nullptr, HeapNullOption::NoHeap, 0) {}   // the tests' own, in no heap
    // 0x00502768: it joins the current heap; `rank` is its +0x13, `leaves` its +0x11.
    Object0070B728Part44(uint32_t address3ds, int8_t rank, uint8_t leaves)
        : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), m11(leaves), m13(rank) {}
    ~Object0070B728Part44() override;   // 0x005027C4: the events let go of it (Object0070B728::forget)
    Object0070B728Part44(const Object0070B728Part44&) = delete;
    Object0070B728Part44& operator=(const Object0070B728Part44&) = delete;

    virtual void start() {   // +0x10 (0x00502738): it runs from now on
        if (onStart)
            onStart->invoke();
    }
    virtual void interrupted() {}          // +0x14 (0x00502734): a more urgent one runs, and it waits
    virtual void resumed() {}              // +0x18 (0x00502760): it runs again
    virtual bool step() { return false; }  // +0x1C (0x00502758): a frame; true, it is over
    virtual void end() {                   // +0x20 (0x00502718)
        if (onEnd)
            onEnd->invoke();
    }
    virtual void withdrawn() {}            // +0x24 (0x00502754): taken out of the queues
    virtual void forgotten() {}            // +0x28 (0x00502764): its object goes while it runs
    // +0x2C (0x0058B708): whether `actor` goes on while it runs.
    virtual bool checkActor(const Actor& actor) { return onCheck && onCheck->invoke(actor); }

    // Whether it waits in a queue.
    bool waits() const { return nodes[0].next || nodes[0].prev || nodes[1].next || nodes[1].prev; }

    uint8_t m10 = 0;    // +0x10: 1, it moves the camera itself (Object0070B728::cameraEventWaits)
    uint8_t m11 = 0;    // +0x11: it goes when Link leaves the stage, or when a way into one starts (0x004CD4D4)
    uint8_t m12 = 0;    // +0x12: it may interrupt one of a lower rank
    int8_t m13 = 0;     // +0x13: its rank among those that wait
    sead::IDelegate* onStart = nullptr;   // +0x14
    sead::IDelegate* onEnd = nullptr;     // +0x18
    sead::IDelegateR1<bool, const Actor&>* onCheck = nullptr;   // +0x1C: asked of an actor by an event that knows of none itself
    sead::TListNode<Object0070B728Part44> nodes[2]{sead::TListNode<Object0070B728Part44>(this),
                                                   sead::TListNode<Object0070B728Part44>(this)};   // +0x20, +0x28: one for each queue
};

// The +0x44 whose run-time type is the object at 0x006F650C (0x004C5100 and 0x0016D47C ask for it): the event of a way in, as far
// as others ask for it (way_in_event.h).
class Object006F650C : public Object0070B728Part44 {
public:
    using Object0070B728Part44::Object0070B728Part44;

    uint8_t m7C = 0;   // +0x7C: 2 or 3, the queue's actors are made a few a frame; 3, those of "TYP" 9 all at once first
};

// The object at 0x0070B728: the events, waiting in two queues, those told of them, and the live copy of the save's flag array
// (docs/world-frame.md, docs/saves.md).
struct Object0070B728 {
    static constexpr uint32_t k3dsSize = 0xCC;
    // What is told as an event starts or ends.
    using Event = sead::DelegateEvent<Object0070B728Part44*>;

    static Object0070B728* sInstance;                                    // 0x0070B728
    static sead::SingletonDisposer<Object0070B728>* sSingletonDisposer_;   // 0x0070B72C
    // 0x004CD6EC: made once in `heap` (the current heap when null); with no room, null.
    static Object0070B728* createInstance(sead::Heap* heap);
    // 0x004CD8BC, the disposer's destructor (vtable 0x006F80C8) past its check: every listener let go, the instance too.
    static void deleteSingleton_();

    Object0070B728() = default;   // the tests' own, in no heap
    // Inlined in 0x004CD6EC, after the disposer.
    Object0070B728(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x004CD7C8: `slot` told of the events from now on, unless the engine's +0x25 is 2. FIX (A): with no object the original
    // reads the list through null.
    static void listen(Object0070B728* self, Event::Slot& slot);
    // 0x004CD878: `slot` out of the event it listens to; the object is not used.
    static void unlisten(Object0070B728* self, Event::Slot& slot);
    // 0x004CDA94: the same whatever the engine's byte. FIX (A): the same.
    static void connect(Object0070B728* self, Event::Slot& slot);

    // 0x00584B1C: false with no +0x44, no actor or an actor passed over (+0x2D7); true when the actor's +0x2E0 has
    // bit 2 or its +0x2CC is the word Link's object's +0x2C points to; otherwise +0x44's virtual +0x2C's answer.
    bool checkActor(const Actor* actor);

    // 0x00584AA0: whether an event that moves the camera itself waits in either queue.
    bool cameraEventWaits() const;

    // The queue's own (world_step.cpp; docs/world-frame.md, "The events").
    // 0x004CDBEC: a frame: the event that runs steps, and ends when it says so; every listener is told of the one that runs, or
    // of none; the next one starts. Then which groups of effects go on.
    static void step(Object0070B728* self);
    // 0x004CD960: with none running, the last of those interrupted goes on, else the first that waits starts, and takes a step.
    // False when one runs already.
    bool startNext();
    // 0x004CDDEC: `event` asked for, while events may be (+0x10): it runs at once over one it may interrupt, else it waits behind
    // those of its rank. False when it is none, runs or waits already, or none may be asked for.
    bool ask(Object0070B728Part44* event);
    // 0x004CDB2C: `event` taken out of the queues, and told so; false when it is none or waits in neither.
    bool withdraw(Object0070B728Part44* event);
    // 0x004CD6A4: the same, or when it is the one that runs, ended and let go of; false when it is neither.
    bool endOrWithdraw(Object0070B728Part44* event);
    // 0x004CD668, as an event's object goes: withdrawn, and when it runs, let go of.
    void forget(Object0070B728Part44* event);
    // 0x004CD4D4: those that go with the stage (+0x11) dropped; when the one that runs was, or none runs, the next starts.
    void dropStage();
    // 0x00584A38 (place_request.cpp): whether `event` neither runs nor waits.
    bool isFree(const Object0070B728Part44* event) const;

    sead::SingletonDisposer<Object0070B728> singletonDisposer;   // +0x00
    uint8_t m10 = 0;                       // +0x10: an event may be asked for
    // +0x14: the events that wait, by rank, and those interrupted; their nodes at +0x20 and +0x28
    sead::OffsetList queues[2];
    Event changed;                         // +0x34
    Object0070B728Part44* m44 = nullptr;   // +0x44: the event that runs
    uint32_t flags[32] = {};   // +0x48: 1,024 bits

    // 0x004CDF40: the flag `id` set or cleared; nothing for an id whose bit is 0.
    void setFlag(uint32_t id, bool value);
    // 0x00584B94: whether the flag `id` is set (the array's bit 0 for an id whose bit is 0).
    bool flag(uint32_t id) const;

    const sead::ControllerBase* mC8 = nullptr;   // +0xC8: what the last of the game's input's four wrappers holds

private:
    // checkActor's own; Link's word is read by the instruction at `at`.
    bool holds(const Actor* actor, uint32_t at) const;
};

// A row of Mapdata.byaml as the object at 0x0070C8E0 keeps it (32 bytes on the 3DS; docs/sound.md, "Room music"), as
// 0x001BAABC makes it: no group, the three texts empty. The texts point into the file's bytes, which the resource root
// keeps.
struct MapRow {
    static constexpr uint32_t k3dsSize = 0x20;
    uint32_t group = 0;              // +0x00: the sound group
    sead::SafeString name;           // +0x04 (its text at +0x08)
    sead::SafeString description;    // +0x0C
    sead::SafeString author;         // +0x14
    uint32_t m1C = 0;                // +0x1C
};

// A stage of a course: the origin added to the places of everything in it (three floats on the 3DS).
struct StageOrigin {
    float v[3] = {};
};

}  // namespace albw

template <>
struct sead::TreeValue3ds<albw::StageOrigin> {
    static constexpr uint32_t kSize = 0xC;
};

namespace albw {

// An icon of a course's list (0x38 bytes on the 3DS; made by 0x001BAA38). The names follow the file's keys.
struct MapIcon {
    static constexpr uint32_t k3dsSize = 0x38;
    float pos[3] = {};                // +0x00: "POS"
    float scr[2] = {};                // +0x0C: "SCR"
    uint32_t kind = 0x40000000;       // +0x14: a bit for the icon's kind ("ARG"'s first number, 0x001BBB20's table)
    int16_t m18 = 0;                  // +0x18
    int16_t m1A = 0;                  // +0x1A: "ARG" 1
    int32_t index = -1;               // +0x1C: its place in the list
    HeapSafeString* msg = nullptr;    // +0x20: "MSG", null with none
    uint8_t m24 = 0;                  // +0x24: 0x001BB924's flag, 1 or 0
    int32_t m28 = 0;                  // +0x28: "ARG" 2
    int16_t m2C = 0;                  // +0x2C: "ARG" 3
    uint8_t m2E = 0;                  // +0x2E
    uint8_t m30 = 0;                  // +0x30: "ARG" 4 (this and the rest left as the heap had them when not in the file)
    uint8_t m31 = 0;                  // +0x31: "ARG" 5
    int16_t m32 = 0;                  // +0x32: "ARG" 6
    int16_t m34 = 0;                  // +0x34: "ARG" 7
};

// A list of icons (8 bytes on the 3DS).
struct MapIcons {
    uint32_t count = 0;         // +0x00
    MapIcon* icons = nullptr;   // +0x04
};

// An entry of a course's "CLP" (4 bytes; made by 0x002DFF6C): a room of a dungeon as its map has it (dungeon_map.h).
struct MapClip {
    int16_t m00 = 0;   // +0x00: its floor
    int16_t m02 = 0;   // +0x02: its number among the floor's rooms
};
struct MapClipList;
struct Room;

// The rows of one room kind, and the course file read for it (0x16C bytes on the 3DS; made by 0x001BC1BC, which sets
// +0x00 to +0x0C and clears +0x10 to +0x18 and +0xE8 to +0x16C; the groups at +0x1C stay as the memory was there, 0
// here). The object at 0x0070C8E0 keeps 0x40 of them and points at the current one (+0x40).
struct MapKind {
    // 0x001BAC90: `rows` rows made in the current heap (new[], its cookie the size 0x20 and the count) when it is above
    // 0 and the heap has room; +0x00 is set to `rows` either way.
    void allocate(int32_t rows);
    // 0x0052A07C: flag `id` of the current row's +0x1C, and 0x001BB754 sets or clears it. The set is the row's one word:
    // an id of 32 or more reaches the following rows of the block, each one's group and +0x1C; ours stops at a row's
    // strings and past the block (FIX (A), docs/fixes.md).
    bool flag(uint32_t id) const;
    void setFlag(uint32_t id, bool on);
    // 0x001BBF24: the row `number` made the current one, the first when there are no more than that.
    void setRow(uint32_t number);
    // 0x0052A0A0: where the stage `name` lies in the world, from the course's "SET"; 0, 0, 0 for one it does not name.
    void stageOrigin(float* out, const sead::SafeString& name) const;

    // 0x001BB8F4 and 0x001BB724: flag `id` of the set at +0x13C (bank 2) and of the one at +0x11C (bank 3) set or
    // cleared. An id past its set reaches the next one, as reading does; past the object ours stops (FIX (A)).
    void setFlag13C(uint32_t id, bool on);
    void setFlag11C(uint32_t id, bool on);

    // 0x002E0024 (it reads the current kind at the object's +0x40): the floor's place among the dungeon's, from "FLR"'s
    // first two: the first's distance from 0 added, less one; one more when the second is below 0, and one more when the
    // two have opposite signs.
    int32_t floorPlace(int32_t floor) const;

    // 0x001BAD4C: the course file of the kind `kind` (World/Byaml/<name>_course.byaml, the name 0x00120024's) read into
    // this one, from the current heap: the kind's flags, its Maiamai and icons, the other world's icons (both for the
    // field kinds, 0 to 5 and 0x16 to 0x1A), the floors, the stages' origins (at most `stageCount`) and the clips. A
    // dungeon's kind (9 to 0x15) also sets the room at 0x00709DF8's +0x30. docs/stages.md, "The game's course reader".
    void readCourse(int32_t kind, int32_t stageCount);
    // 0x001BBF3C: the kind's flags from the save's entry `kind` into the set at +0x11C, and the set at +0x15C from the
    // entry `kind`, or for a field kind its world's (0 Hyrule's, 1 Lorule's). Nothing when the save's current slot has
    // +0x1600 set, nor for the kind -1 or one of 0x20 or more.
    void loadFlags(int32_t kind);
    // 0x001BC07C: the same back into the save, under the same conditions.
    void saveFlags(int32_t kind) const;
    // 0x001BAAF4: the flags put in the save's entry `kind`, then the stages, both lists of icons, the clips and the counters given
    // back. The rows and the flags stay; the icons' texts go with their heap.
    void dropCourse(int32_t kind);
    // 0x001BB788: the course's "KST": nine counters made, and each Maiamai not yet in the set at +0x15C counted in its
    // group (one past the counters in the first) and its group kept by its number.
    void readMaiamai(const ByamlIter& course);
    // 0x001BB924: the course's "ICN" read into `list`, each icon's +0x24 set when `flag` is not 0.
    static void readIcons(MapIcons& list, const ByamlIter& course, uint32_t flag);

    // 0x0052A378 (dungeon_map.cpp): of the rooms on `floor` those Link has seen (their bit of the set at +0x15C) put in `out`, as
    // far as it has room, and how many; 0 with no list, no "CLP", or in a `room` that is no dungeon's.
    static int32_t seenClips(const MapKind* self, MapClipList* out, const Room& room, int32_t floor);

    static constexpr uint32_t kMaiamaiNumbers = 0x66;   // up to +0xE8

    int32_t m00 = -1;         // +0x00: the count asked for, -1 before any is
    int16_t floors[5] = {1, 1, 1, 0, 0};   // +0x04: "FLR"
    MapRow* m10 = nullptr;    // +0x10: the current row (setRow)
    uint32_t counterCount = 0;       // +0x14
    int32_t* counters = nullptr;     // +0x18: the Maiamai not yet found, by group
    int16_t groups[kMaiamaiNumbers] = {};   // +0x1C: a Maiamai's group, by its number
    uint32_t count = 0;       // +0xE8
    MapRow* rows = nullptr;   // +0xEC
    sead::StrTreeMap<StageOrigin, 0x41> stages;   // +0xF0: "SET", the stages by name
    MapIcons icons;           // +0x104: its own icons
    MapIcons otherIcons;      // +0x10C: the other world's
    uint32_t clipCount = 0;   // +0x114
    MapClip* clips = nullptr; // +0x118: "CLP"
    // +0x11C to +0x16C: three flag sets in one run, cleared together by 0x001BC1BC (0x001BC220 to 0x001BC26C): words 0
    // to 7 the set at +0x11C (0x0052A05C; 0x20 bytes, the length 0x001BBF84 copies to the save), 8 to 15 the one at
    // +0x13C (0x0052A1B4; up to the next), 16 to 19 the one at +0x15C (0x0052A01C; 0x10 bytes, copied by 0x001BC070).
    // A read past one set reads the next, as the original's does.
    uint32_t bits11C[20] = {};

private:
    // The word `id` reaches from the current row's +0x1C; `at` the instruction that reads it.
    uint32_t& flagWord(uint32_t id, uint32_t at) const;
};

// What the game remembers of one stage of the current kind (0x38 bytes on the 3DS): a bit for each entry's serial, set once
// the thing is taken, opened or used up for good (docs/stages.md, "Making a kind ready"). Cleared by 0x0063ADA0.
struct StageState {
    static constexpr uint32_t k3dsSize = 0x38;
    static constexpr uint32_t kWords = 14;
    uint32_t bits[kWords] = {};
};

// Three words of flags (0xC bytes on the 3DS, cleared by 0x0063ADE0).
struct PlaceFlags {
    static constexpr uint32_t k3dsSize = 0xC;
    uint32_t bits[3] = {};
};

// A list of them that its owner keeps for the places of the current kind (0xC bytes on the 3DS; 0x002E011C makes one and
// 0x004AD590 puts it in the object at 0x0070C8E0's list, which makes them anew for each kind).
struct PlaceFlagList {
    int32_t m00 = -1;              // +0x00
    uint32_t count = 0;            // +0x04
    PlaceFlags* flags = nullptr;   // +0x08
};

// The floors of a dungeon visited last, oldest first (sead's RingBuffer layout, 0x10 bytes on the 3DS).
struct FloorRing {
    int32_t* buffer = nullptr;   // +0x00
    int32_t most = 0;            // +0x04
    int32_t first = 0;           // +0x08: the oldest one's place
    int32_t count = 0;           // +0x0C

    int32_t& at(int32_t i) const;
    void pushBack(int32_t value);   // nothing when it is full
    void popFront();                // nothing when it is empty
    // The two oldest taken out and put back, `value` last when it is one of them (inlined in 0x004AC884 and 0x004AD1F4). A ring
    // that says it holds fewer than one gives what its first place holds.
    void renew(int32_t value);
};

// Where MapIcon.byaml puts an icon: the second and third numbers of its "Param", then the first (three floats on the 3DS).
struct MapIconPlace {
    float v[3] = {};
};

// One of the 32 entries at +0x7730 (0x1C bytes on the 3DS; made by 0x00371554): a timer. What they are for is not traced.
struct MapEntry1C {
    static constexpr uint32_t k3dsSize = 0x1C;
    void step();   // a frame (inlined in 0x004AD81C)

    uint32_t m00 = 0;
    float m04 = 0.0f;   // +0x04: the time
    float m08 = 0.0f;   // +0x08: the time a frame before
    float m0C = 1.0f;   // +0x0C: what a frame adds
    float m10 = 0.0f;   // +0x10: its end
    uint32_t m14 = 0;   // +0x14: how often it went round
    uint8_t m18 = 0;    // +0x18: it goes round; else it stays between 0 and its end
};

// The squares of the field's map: which area each of the 8 by 8 belongs to, as its place among GameTables::mapAreas; -1 for none.
extern int8_t gMapSquares[8][8];   // 0x00766C10: there, pointers to the areas
extern bool gMapSquaresMade;       // 0x0070C4B4: there, the areas' pointer, null until they are made
void makeMapSquares();             // 0x001B9688, once

}  // namespace albw

template <>
struct sead::TreeValue3ds<albw::MapIconPlace> {
    static constexpr uint32_t kSize = 0xC;
};

namespace albw {

// The object at 0x0070C8E0, which keeps the course and the stage the game is in, and Mapdata.byaml's rows by their kind (read
// in by 0x004AB7F0).
struct Object0070C8E0 {
    static constexpr uint32_t k3dsSize = 0x7AC0;
    static constexpr int32_t kMostIcons = 0x40;
    using IconMap = sead::StrTreeMap<MapIconPlace, 0x41>;

    static Object0070C8E0* sInstance;                                    // 0x0070C8E0
    static sead::SingletonDisposer<Object0070C8E0>* sSingletonDisposer_;   // 0x0070C8E4
    // 0x004AC7EC: made once in `heap` (the current heap when null); with no room, null.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x004ACDC0, the disposer's destructor (vtable 0x006F8010) past its check

    Object0070C8E0() = default;   // the tests' own, in no heap, with nothing read
    // 0x004ADB44, after the disposer: the map's squares made, Mapdata.byaml and MapIcon.byaml read.
    Object0070C8E0(sead::Heap* disposerHeap, uint32_t address3ds);
    // 0x004ACE20: World/Byaml/MapIcon.byaml loaded through the resource root and read: each entry's place kept by its "Name";
    // a number its "Param" lacks is 0. An entry with no "Name" is passed over.
    void readMapIcons();

    // 0x004AC000, from 0x004EECD4 when the player comes to a world, a set of caves or a dungeon: the kind of the room at
    // 0x00709DF8's +0x18 made the current one (+0x40), its stages' states and each list of `placeFlags` made anew, all
    // clear, its course file read (0x001BAD4C) and its common model file loaded (+0x7728). For the file select
    // (0x00712468's +0x25 is 2) the save's flags first (Object00709DF8Part138::giveFlags). docs/stages.md, "Making a
    // kind ready".
    void makeKindReady();
    // 0x004AB5F8: the kind's state given back: its stages', the floors visited, its course (MapKind::dropCourse) and each list of
    // place flags. The current kind stays the current one.
    void dropKind();
    // 0x004AD918 (world_stage.cpp): the demos' model file let go, what a dungeon's place flags hold cleared, and no stage.
    void dropStage();
    // 0x0027A4DC: the kind's extra model file loaded: vr_Omote for Hyrule (0), vr_Ura for Lorule (1), the audience for the
    // battles (0x18 to 0x1A), none for another.
    static void loadKindModel(int32_t kind);
    // 0x004AD758: the flags of the kind of the room at 0x00709DF8's +0x18 from the save (MapKind::loadFlags).
    void loadKindFlags();
    // 0x004ACDF4: the current kind's flags at +0x11C cleared.
    void clearFlags11C();
    // 0x004AB708 (place_request.cpp): what is remembered of every stage of the kind cleared, and each list of `placeFlags`.
    void forgetStages();
    // 0x004AD81C, a frame of the stage: its rooms, the timers, and the music's part (WorldStepParts::stepMusic).
    static void step(Object0070C8E0* self);
    // 0x004AD9E8: flag `id` of the set `bank` (flagOf's) set or cleared; when that changes it, the actors that wait on it
    // are told (Object00706E20::flagChanged). Nothing for the id 0; for another bank nothing changes.
    void setFlag(uint32_t id, uint32_t bank, uint32_t value);

    // 0x005822A0: flag `id` of the set `bank`: 0 its own (+0x76A4), 1 to 3 +0x40's (MapKind::flag, +0x13C, +0x11C),
    // 4 the save's (0x0070B728's flag, the id's low halfword; false with no save). False for the id 0 or another
    // bank. A flag past its set reads the next set of the run, up to +0x40's +0x16C (docs/fixes.md).
    bool flagOf(uint32_t id, uint32_t bank) const;

    // 0x00581AD8: whether the serial's bit is set in the current stage's row (the first with no row for the stage). A serial
    // of 448 or more reads the next rows'.
    bool serialTaken(int32_t serial) const;
    // 0x004AB6A8: that bit set or cleared.
    void setSerialTaken(uint32_t serial, bool taken);

    // 0x004ACBA0: in each list of place flags, the place `place` cleared; the first one's when the list has none such.
    void forgetFloorPlaces(int32_t place);
    // 0x004AD1F4: a floor of the dungeon come to (`left` 0; held to 0 to 10): it is put newest in the ring. When it is not
    // there yet and two or more are, the oldest is dropped with what is remembered of it. With `left` what is remembered of the floor goes, but for the floor 0.
    void visitFloor(int32_t floor, uint32_t left);

    // stage_made.cpp. 0x004ABA98: the place the world's room (Object00709DF8::room) names comes into being: in a heap of its own
    // ("MapMgr", in the current one) the stage object is made and loaded, moved to where the course says it lies, and the entrance
    // Link comes in by is kept (+0x10). The stage there was goes to +0x3C. docs/stages.md, "A place comes into being, ported".
    void makeStage();
    // 0x004AC884: a place of the fields, the houses, the caves or the battles (the kinds 0 to 5 and 0x16 to 0x1A) come to: it is
    // put newest in the ring. When it is not there and the ring is full, the oldest is dropped with what is remembered of it.
    void visitPlace(const Room& place);
    // 0x005821DC: whether the field's map `id` is neither the one Link is in nor the one he just left (+0x7704 and +0x7708).
    static bool isOtherMap(const Object0070C8E0* map, uint32_t id);

    // The camera held in the area of the room Link is in (StageRoom::holdCamera, holdCameraMove): false with none.
    bool holdCamera(float push[3], const float place[3], const float followed[3]);   // 0x00581DF8
    bool holdCameraMove(float push[3], const float to[3], const float followed[3], const float from[3]);   // 0x005820C8
    // 0x00581B24: the stage's room `number`, null below 0 or with no stage; 0x00581C5C: the room Link is in (the stage's
    // +0x15B40), null the same way.
    const StageRoom* roomOf(int32_t number) const;
    const StageRoom* currentRoom() const;

    // 0x00582178 (dungeon_map.cpp): MapKind::seenClips of the current kind and the place the game is in; 0 while the world's +0x61
    // is set.
    static int32_t seenClips(const Object0070C8E0* self, MapClipList* out, int32_t floor);

    // 0x004ACC38: the room Link is in; null with no stage, or when the stage's +0x15B40 is no room of it.
    StageRoom* stageRoom() const;
    // Of the room Link is in, whether a camera may be held in it or not (no stage, or no room: -1, 0 and 0.0): its number,
    // its camera area's `turned` and the least height of its box.
    static int32_t roomNumber(const Object0070C8E0* map);   // 0x00581D60
    static int8_t roomTurned(const Object0070C8E0* map);    // 0x00581DAC
    static float roomFloor(const Object0070C8E0* map);      // 0x00581F68

    sead::SingletonDisposer<Object0070C8E0> singletonDisposer;   // +0x00
    float m10[6] = {};              // +0x10
    uint32_t m28 = 0;               // +0x28
    int16_t m2C = 0;                // +0x2C
    int16_t m2E[3] = {};            // +0x2E: -1 when made
    HeapSafeString* m34 = nullptr;  // +0x34: the entrance's name; from +0x10 on it is the one Link came in by (StageEntrance)
    StageObject* stage = nullptr;   // +0x38: the stage Link is in (stage_object.h)
    // +0x3C: the stage before that one, until it is taken down (whichever is, 0x0027735C clears this). Both belong to their heaps.
    StageObject* lastStage = nullptr;
    MapKind* m40 = nullptr;    // +0x40: the current kind, one of `kinds` (0x004AC03C)
    MapKind kinds[0x40];       // +0x44
    float origin[3] = {};           // +0x5B44: where the stage lies in the world, added to the places its file gives
    uint32_t stageNumber = 0;       // +0x5B50: the stage's number in its kind
    uint32_t m5B54 = 0;             // +0x5B54
    sead::SafeString names[3];      // +0x5B58
    IconMap icons;                  // +0x5B70, over the nodes at +0x5B84 (0x006F4F70 their vtable)
    alignas(IconMap::Node) unsigned char iconMemory[kMostIcons][sizeof(IconMap::Node)];
    FloorRing visited;              // +0x7684, over the two at +0x7694
    int32_t visitedFloors[2] = {};  // +0x7694: left as the heap had them
    uint32_t stateCount = 0;        // +0x769C
    StageState* states = nullptr;   // +0x76A0: a row for each stage of the kind (made by 0x004AC000)
    uint32_t m76A4[2] = {};    // +0x76A4: 64 flag bits (both words cleared at 0x004ABB04)
    sead::PtrArray<PlaceFlagList> placeFlags{};   // +0x76AC, over the 16 at +0x76B8
    void* placeFlagPtrs[0x10];                      // +0x76B8: left as the heap had them
    uint32_t m76F8[3] = {};     // +0x76F8
    uint32_t mapHere = 0;       // +0x7704: the field's map Link is in, by its number (set by 0x004AD554)
    uint32_t mapLeft = 0;       // +0x7708: the one he was in before, until it is gone
    float keptPlace[3] = {};    // +0x770C: a place kept to come back to (+0x7ABD, by 0x004ACC90)
    uint32_t keptAngle = 0;     // +0x7718
    uint32_t keptRoom = 0;      // +0x771C: its room, the low halfword read
    int32_t m7720 = -1;         // +0x7720
    int8_t m7724 = -1;          // +0x7724
    // +0x7728: the current kind's common model file, which the models' names are looked for in last, when 0x0070BC24
    // has none (0x00234610)
    display::BchResource* bch7728 = nullptr;
    display::BchResource* bch772C = nullptr;   // +0x772C: the demos' (the kind 8), loaded with the place
    uint32_t m7730 = 0;   // +0x7730: how many timers run, 0 for a new kind (what else writes it is not traced)
    int32_t m7734 = 0x20;       // +0x7734: how many +0x7738 can hold
    MapEntry1C* m7738 = m773C;  // +0x7738
    MapEntry1C m773C[0x20];     // +0x773C
    uint8_t m7ABC = 0;   // +0x7ABC: 0 and no camera is held in a room (what sets it is not traced)
    uint8_t placeKept = 0;   // +0x7ABD: with no entrance, Link comes in at `keptPlace` (then 0 again)
    uint8_t m7ABE = 0;   // +0x7ABE: set when a MapVRSimple, MapVRHera or MapVRSky is queued by the loader
    uint8_t m7ABF = 0;   // +0x7ABF

    // 0x00582260: the row `number` of the kind `kind`. A kind of 0x40 or more (unsigned) is read as 2, and a number
    // below 0 or not below the kind's +0x00 as 0; the first row when the number is not below the count. Null when
    // the kind has no rows.
    const MapRow* row(int32_t kind, int32_t number) const;
    // 0x004AB7F0: World/Byaml/Mapdata.byaml loaded through the resource root (0x001E1EDC) and read: its "numeric" list
    // gives each kind its count of rows (kind i the list's entry i), then each row of its "scene" list goes into its
    // kind's row of its number (the first row when the number is not below the count). A row the reader cannot get
    // ends the reading. docs/sound.md, "Room music".
    void readMapdata();
};

// The object at 0x00706CC8: things that wait, each with two counts of steps: when the one from +0x20 is done it goes among those
// that are ending, and when the one from +0x1C is done there it is gone. What puts them in is not traced.
struct Object00706CC8 {
    static constexpr uint32_t k3dsSize = 0x5B0;
    static constexpr int32_t kMost = 0x20;
    struct Entry {
        static constexpr uint32_t k3dsSize = 0x24;
        int32_t ending = 0;    // +0x1C
        int32_t waiting = 0;   // +0x20
    };

    static Object00706CC8* sInstance;                                    // 0x00706CC8
    static sead::SingletonDisposer<Object00706CC8>* sSingletonDisposer_;   // 0x00706CCC
    // 0x00260D10: made once in `heap` (the current heap when null); with no room, null.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x00260DFC, the disposer's destructor (vtable 0x006EF68C) past its check

    Object00706CC8(sead::Heap* disposerHeap, uint32_t address3ds);   // inlined in 0x00260D10

    // 0x00260E30: those ending first, then every one there is. FIX (A): one that ends and is not among the others makes the
    // original write through the word before their pointers.
    void step();

    sead::SingletonDisposer<Object00706CC8> singletonDisposer;   // +0x000
    sead::FixedObjArray<Entry, kMost> entries;                   // +0x010
    sead::PtrArray<Entry> ending{};                              // +0x524
    void* endingPtrs[kMost];                                     // +0x530: left as the heap had them
};

// The object at 0x0070ADB0: how steeply the play's camera looks down, from 0 (40 degrees) to 1 (80).
struct Object0070ADB0 {
    static constexpr uint32_t k3dsSize = 0x24;

    static Object0070ADB0* sInstance;                                    // 0x0070ADB0
    static sead::SingletonDisposer<Object0070ADB0>* sSingletonDisposer_;   // 0x0070ADB4
    // 0x004CD000: made once in `heap` (the current heap when null). FIX (A): with no room the original writes its disposer at
    // the address 0x10.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x004CD40C, the disposer's destructor (vtable 0x006F80B8) past its check

    Object0070ADB0(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x004CD45C: 1 while there is no camera.
    void step();

    sead::SingletonDisposer<Object0070ADB0> singletonDisposer;   // +0x10, made before the rest
    sead::IDisposer own;                                         // +0x00: the object is a disposer itself (vtable 0x006EBEE0)
    float pitch = 0.0f;                                          // +0x20
};

// The object at 0x0070D858: the race that is on, one of nine kinds, with its time in frames.
struct Object0070D858 {
    static constexpr uint32_t k3dsSize = 0x2F8;

    // 0x00171E8C: made once in `heap` (the current heap when null); with no room, none.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x0017234C, past the disposer's check
    Object0070D858() = default;       // the tests' own, in no heap
    Object0070D858(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {}   // 0x00172828

    // 0x001725D0, from the world's step: nothing with no race on or while bit 1 of +0x2B4 holds it, or before the play's
    // interface lets it begin. Else a frame more when the race's own step says so (the count stops at its most), and the
    // race's end asked for: with a limit that is reached, it ends as 1, but for the kinds 6 to 8, whose frames stay at the
    // limit. FIX (A): with no object the original reads through null.
    static void step(Object0070D858* self);

    // 0x001726E0: what the save keeps of it (0x60 bytes) copied to +0x10, and bit 0 of +0x2B4 set.
    void load(const uint8_t* saved);
    // 0x00320D34, which runs on into 0x00320D48, as the scene ends: bit 0 of +0x2B4 and what the save keeps of it cleared.
    // FIX (A): with no object the original reads through null.
    static void forgetSaved(Object0070D858* self);

    sead::SingletonDisposer<Object0070D858> singletonDisposer;   // +0x00 (vtable 0x006EF61C)
    uint8_t m10[0x60] = {};   // +0x10
    uint8_t m70 = 9;      // +0x70: the race on, 0 to 8; 9 none
    // The functions of each race, from the table at 0x0069E980, which the constructor makes four lists of delegates of
    // (+0x74, +0x104, +0x194 and +0x224): as it begins, each frame (whether it counts), whether it may be over, and as it
    // ends, given how. None is ported: a null one stops by its function's address.
    using Ask = int32_t (*)(Object0070D858& race);
    Ask steps[9] = {};
    Ask overs[9] = {};
    sead::IDelegate1<int32_t>* ends[9] = {};
    static const uint32_t kBegins[9], kSteps[9], kOvers[9], kEnds[9];
    uint32_t m2B4 = 4;    // +0x2B4: bit 0 the save's part taken, 1 held, 2 begun
    uint32_t m2B8 = 0;    // +0x2B8
    int64_t m2C0 = -1;    // +0x2C0
    uint32_t m2C8 = 0;    // +0x2C8
    uint8_t m2D4 = 5;     // +0x2D4: how the last one ended
    uint32_t m2D8 = 0;    // +0x2D8: +0x2C8 as it ended
    int32_t m2DC;         // +0x2DC: the frames left as it ended, -1 with no limit; until then as the heap's memory was
    uint32_t m2CC = 0, m2D0 = 0;   // +0x2CC
    // What the races' own functions keep; none is ported.
    uint8_t m2E0 = 0, m2E1 = 0xFF, m2E2 = 0xFF, m2E3 = 0, m2E4 = 3;   // +0x2E0
    uint16_t m2E6 = 0x4B, m2E8 = 0x41;                                // +0x2E6
    uint8_t m2EA = 0, m2EB = 0, m2EC = 0, m2EE = 3;                   // +0x2EA
    uint32_t m2F0 = 0;                                                // +0x2F0
    uint8_t m2F4 = 4, m2F5 = 0xFF;                                    // +0x2F4

    // 0x00172018: the race on, if any, ended as `how`: the frames it ran and had left kept, its end run, and none on
    // from then.
    void end(int32_t how);
    // 0x001720C8
    void cancel() { end(3); }

    // 0x00523958: +0x2C8 over +0x2C0 as floats, held to 0 to 1 (a NaN passed through); 0 when +0x70 is 9 or +0x2C0
    // is -1.
    float fraction() const;
    // 0x00523718: +0x2C0's low word less +0x2C8, in seconds (frames over 60, as a float from the unsigned count);
    // 0 when +0x70 is 9, +0x2C0 is -1 or the difference is negative as a signed word.
    float seconds() const;

    static Object0070D858* sInstance;                                      // 0x0070D858
    static sead::SingletonDisposer<Object0070D858>* sSingletonDisposer_;   // 0x0070D85C
};

// The object at 0x00711010 (0x18 bytes): Link's models and motions, and the Player (docs/link-models.md).
struct Object00711010 {
    static constexpr uint32_t k3dsSize = 0x18;

    Object00711010() = default;   // one the tests make outside any heap
    Object00711010(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {}

    // 0x005183CC: made once in `heap` (the current heap when null), then Link's models and motions in the current heap; with no
    // room, none.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // 0x00518454 past its check: the models are left to their heap

    // 0x005183A4, when a kind of place is made ready: what the Player keeps by the kind (docs/link-models.md, "A new kind of
    // place"), the models it would make given the shadows' first mode. FIX (A): what is not there is used through null.
    static void prepareKind(Object00711010* self);

    sead::SingletonDisposer<Object00711010> singletonDisposer;   // +0x00
    LinkModels* models = nullptr;                                // +0x10
    player::Player* m14 = nullptr;                               // +0x14: Link

    // 0x005182D0, as his world is made ready: Link made (Object00706E20::spawnActor) where nothing is, and kept. FIX (A): with
    // no object it is used through null.
    static void makeLink(Object00711010* self);
    // 0x001DCD9C, as a stage is made ready, which runs on into 0x001DCDA4: his models and motions (Player::makeModels). FIX (A): the same.
    static void makeModels(Object00711010* self);
    // 0x001DB8D8, as a stage is made: he is put at `place`, turned by `way`. FIX (A): the same.
    static void putLink(Object00711010* self, const float place[3], uint32_t way);
    // 0x00518488, as his world ends: he stands still (Player::stand). FIX (A): the same.
    static void leaveLink(Object00711010* self);

    // 0x001DB518, which runs on into 0x001DB520, when a kind of place is dropped: what Link does with the things he holds is
    // over, and his +0x614's +0x7C is 0. FIX (A): with none of them the original goes through null.
    static void dropKind(Object00711010* self);

    // 0x001DBC94, which runs on into 0x001DBC9C: +0x14's own from the save's part `saved` in the main game; nothing in a
    // scene of another kind. The main game's part is not ported.
    static void load(const Object00711010* object, const uint8_t* saved);

    static Object00711010* sInstance;                                       // 0x00711010
    static sead::SingletonDisposer<Object00711010>* sSingletonDisposer_;   // 0x00711014
};

// The owner of the game's windows (the binary's "UIMgrGame", at 0x007142C8; 0x344 bytes; 0x0051CC00, vtable 0x006EF588,
// its disposer's 0x006F8184; docs/game-menus.md, "The owner of the windows"). The members that are windows of classes not
// ported are views of what is used of them.
struct Object007142C8 {
    static constexpr uint32_t k3dsSize = 0x344;

    // 0x0051AA64: made once in `heap` (the current heap when null).
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_() { sInstance = nullptr; }   // its destructor (0x0051CD80) does nothing
    Object007142C8() = default;                               // one the tests make outside any heap
    Object007142C8(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds + 4) {}   // 0x0051CC00
    // 0x005191F4, as the scene is made: the windows that last as long as it, in their order (play_ui.cpp).
    void makeWindows();
    // 0x0051C3C8, each step.
    void step();
    // 0x0058DDB0: whether the play screen is to be hidden.
    bool hidesPlayScreen() const;

    // A window of one of the three slots, as far as the owner reads it: none of their classes is ported.
    struct Window : UiNode {
        uint8_t m88 = 0;   // +0x88: 2 leaves the play screen up
    };
    struct SlotTable {
        int32_t count = 0;    // +0x00: the kinds
        uint32_t makers = 0;  // +0x04: the 3DS address of their table of makers
    };
    // A place for one window at a time (+0x14, +0x48 and +0x64; the slots' own code is not ported).
    struct Slot {
        const SlotTable* table = nullptr;   // +0x04
        sead::Heap* heap = nullptr;         // +0x08
        Window* window = nullptr;           // +0x0C: the one that is there
        int16_t kind = -1;                  // +0x10
    };

    sead::SingletonDisposer<Object007142C8> singletonDisposer;   // +0x04
    Slot slot1;                                                  // +0x14: the messages'
    uint16_t m26 = 0, m28 = 0, m2A = 0, m2C = 0;                 // +0x26
    uint32_t m30 = 0, m34 = 0, m38 = 0;                          // +0x30
    int32_t m3C = -1;                                            // +0x3C
    SlotTable table1{17, 0x007142E0};                                            // +0x40
    Slot slot2;                                                  // +0x48: the shops', Gear's and the maps'
    SlotTable table2{6, 0x00714368};                                            // +0x5C
    Slot slot3;                                                  // +0x64
    SlotTable table3{4, 0x00714398};                                            // +0x78
    // 0x0051C60C, as the world's scene ends: the archive of the play's layouts (8) let go while the engine's +0x25 is 0.
    static void leave();

    // What +0x80's +0x158 keeps for it: two machines, whose handlers are its class's, which is not ported: whoever makes one
    // gives its machines the tables.
    struct Part158 {
        struct State {
            int8_t m3C = 0;   // +0x3C
        };
        StateMgr<Part158> stateCC;   // +0xCC
        StateMgr<Part158> stateF0;   // +0xF0
        State* m1F4 = nullptr;       // +0x1F4
        State* m1F8 = nullptr;       // +0x1F8

        // 0x00476BA8 (0x00476BA0 on +0x80): the machine at +0xF0 put in its state 0xB when that at +0xCC is in its state 2, or
        // when either part's +0x3C is 1 to 5; that at +0xCC then goes to 2 as well.
        void close();
    };
    struct Part80 {
        const void* m148 = nullptr;    // +0x148: what of it is open now
        DungeonMap* m150 = nullptr;    // +0x150
        Part158* m158 = nullptr;   // +0x158
        UiNode4B9A10* node = nullptr;   // ours: the node the page is (its class is not ported)
    };
    Part80* m80 = nullptr;   // +0x80
    // 0x0051AA0C, as Link goes through a crack: +0x80's +0x158 closed, when there is a +0x80.
    void leavePart80();
    // 0x0051B20C (which goes on to 0x0043D874), as Link is in another room: the map covered anew when it is open.
    void roomChanged();

    // What the duel's holder keeps (+0x10 on; DuelHolder, play_ui.h).
    struct Part12C {
        uint8_t m10 = 0;            // +0x10
        uint8_t m11 = 0;            // +0x11
        uint8_t m12 = 0;            // +0x12
        uint8_t m13 = 0;            // +0x13
        uint32_t m14[5] = {};       // +0x14
        UiNode* window = nullptr;   // +0x28: the duel's window, which the play screen hides for
        uint32_t m2C[7] = {};       // +0x2C
    };
    static constexpr uint32_t kOrder = 20;
    // Game over, as far as the owner reads it (its class is not ported).
    struct GameOver {
        UiNode4B9A10* node = nullptr;   // ours, as Part80's
        uint8_t mC5 = 0;                // +0xC5: it is up
    };
    uint32_t m8C = 0;                   // +0x8C
    uint32_t mA0 = 0, mB0 = 0;          // +0xA0, +0xB0
    DimScreen* dimScreen = nullptr;     // +0x84 (play_ui.h)
    DimScreenB* dimScreenB = nullptr;   // +0x88
    uint32_t mD4[4] = {};               // +0xD4
    PlayScreen* playScreen = nullptr;   // +0xE4 (play_screen.h)
    // +0xE8: the wheel of items (0x0045F6B0), as far as a slot of the Items page writes it.
    struct ItemWheel {
        uint16_t m122 = 0;   // +0x122
    };
    ItemWheel* itemWheel = nullptr;
    UiNode4B9A10* pause = nullptr;      // +0xEC
    GameOver* gameOver = nullptr;       // +0xF0
    UiNode4B9A10* wipe = nullptr;       // +0xF4
    const UiNode* itemGuide = nullptr;   // +0xF8: the item's name and text on the top screen (0x004445BC)
    uint32_t mFC[5] = {};               // +0xFC
    CommonText* m110 = nullptr;         // +0x110: the mini-games' common text (play_ui.h); a race waits while it is up
    const void* m114 = nullptr;         // +0x114: the play screen hides while it is set
    const void* m118 = nullptr;         // +0x118: the dimming screen is kept away while it is set
    uint32_t m11C[4] = {};              // +0x11C
    // 0x0058DCB8. FIX (A): with no object the original reads through null.
    static bool letsRaceBegin(const Object007142C8* self);
    Part12C* m12C = nullptr;   // +0x12C
    RupeeCount* rupeeCount = nullptr;   // +0x130 (play_ui.h)
    int8_t m134 = -1;                   // +0x134
    // +0x136: what the save keeps of it. +0xF0 of it are 20 numbers, each of 0 to 19 once (0x00320CF8 puts them in order),
    // and +0x104 after them a number below 5.
    uint8_t m136[0x200] = {};
    uint32_t m338 = 0;         // +0x338
    uint8_t m33C = 0, m33D = 0;   // +0x33C
    // +0x33E: bits; 0x80 as Link goes through a crack, 0x107 hide the play screen, 0x238 bring the dimming screen (0x24 of
    // them for the one step).
    uint16_t m33E = 0;

    // 0x0051C84C, in the main game only: the save's 0x200 bytes taken, the 20 numbers put in order when one of 0 to 19 is
    // not there, and the number after them held to 4.
    void load(const uint8_t* saved);

    uint8_t m340 = 0;          // +0x340

    static Object007142C8* sInstance;   // 0x007142C8
    static sead::SingletonDisposer<Object007142C8>* sSingletonDisposer_;   // 0x007142CC
};

struct CameraSubject;
struct StageEntrance;

// The object at 0x0070FB60: Link, for the rest of the game to ask about. The Player's constructor (0x001DEA54) makes it
// (0x003614CC), and 0x003613F0 gives it the Player (+0x10) and places in him: +0x1C is the Player's +0x3D0.
struct Object0070FB60 {
    static constexpr uint32_t k3dsSize = 0x30;
    Object0070FB60() = default;   // one the tests make outside any heap
    Object0070FB60(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {}

    // 0x003614CC: made once in `heap` (the current heap when null); with no room, none.
    static void createInstance(sead::Heap* heap);
    static void deleteSingleton_();   // its disposer's (vtable 0x006EF7DC)
    // 0x003613F0: Link and his state machine given, and the places of his that others ask for. FIX (A): with no object or no
    // Player it is used through null.
    static void setUp(Object0070FB60* self, player::Player* player, player::StateMachine* machine);

    sead::SingletonDisposer<Object0070FB60> singletonDisposer;   // +0x00
    player::Player* m10 = nullptr;           // +0x10: Link
    player::StateMachine* m14 = nullptr;     // +0x14: his state machine (his +0x614)
    player::PlayerPart604* m18 = nullptr;    // +0x18: his +0x604
    float* m1C = nullptr;                    // +0x1C: his +0x3D0: where he is
    float* m20 = nullptr;                    // +0x20: his +0x3DC: how far he moves in a frame
    uint32_t* m24 = nullptr;                 // +0x24: his +0x3E8: the angle he looks at
    player::WallWay* m28 = nullptr;          // +0x28: his +0x5AC
    uint32_t* m2C = nullptr;                 // +0x2C: his +0x620

    // 0x00537C00: what is in bottle `n` (items 0x12 to 0x16), 0xE when he does not have it or `n` is past them. FIX (A):
    // with no object or no Player it is read through null.
    static uint32_t bottleContents(const Object0070FB60* link, uint32_t n);

    // 0x001DD0C0 (falling into 0x001DD0C8), when the area's lights change: the numbers his models take for their material
    // states, `set0` for his own and those he holds at +0x630, `set3` for +0x604's, whose meshes' +0x89 is told `own`;
    // then slot +0x68 of the actor +0x620 names, when it is of the class 0x006F6314.
    static void setLights(const Object0070FB60* link, uint32_t set0, uint32_t set3, uint8_t own);

    // 0x001DBE44 (falling into 0x001DBE4C): Link put at `place`, turned by `angle`, and the lights of each area with him.
    // FIX (A): with no object, no Player or no lights the original goes through null.
    static void putAt(const float place[3], uint32_t angle);
    // 0x005568E8: his number among the actors. FIX (A): with no object or no Player the original reads through null.
    static uint32_t actorNumber(const Object0070FB60* link);

    // 0x00537B38 (falling into 0x00537B48): +0x10's +0x40C's +0x28 as a kind: 2 to 5 give 0 to 3, any other 4.
    int32_t part10Kind() const;

    // 0x005568B0: +0x10's byte +0x598 (what it is in play is not traced: the second music machine's PlayerDownResurge
    // waits for it).
    uint8_t part10Byte598() const;

    // 0x00546258: how full his energy is, 0 to 1 (energy_gauge.cpp); 0x00556A74: what he can do where he stands
    // (action_prompt.cpp).
    static float energy(const Object0070FB60* link);
    static uint8_t actionKind(const Object0070FB60* link);
    // 0x005568A4: the most his life can be, four to a heart; 0x00556984 and 0x005569F8: his two kinds of small key
    // (PlayerItems::m25 and m24). FIX (A), the three: with no object or no Player they are read through null.
    static uint8_t maxLife(const Object0070FB60* link);
    static uint8_t firstKeys(const Object0070FB60* link);
    static uint8_t otherKeys(const Object0070FB60* link);

    // 0x00361658: bit 1 of the Player's +0x2E0 set.
    void setPlayerBit1();

    // 0x0055693C (0x0053ECF8 inline): where the joint at the model's +0x80 is.
    void jointPosition(float out[3]) const;

    // 0x00556E7C: whether +0x14's +0x42 (a signed halfword) is `value`.
    bool part14Is(int32_t value) const;

    // 0x0053F9B8, which runs on into 0x0053F9C0: +0x14's +0xC0.
    static int8_t part14ByteC0(const Object0070FB60* object);

    // 0x0053FF30, which runs on into 0x0053FF38: whether the state +0x14's +0x42 numbers has flag 0x4000 (kStates).
    bool stateFlag4000() const;

    // 0x0053FD24, which runs on into 0x0053FD30: +0x14's check53FD30 with 0. Asked before Link goes over into the next field.
    static bool check53FD24(const Object0070FB60* link);
    // 0x0053F400, which runs on into 0x0053F408: the angle he aims at (+0x14's +0x48's +0x58); 0 with no +0x48.
    uint32_t aimAngle() const;

    // 0x005569BC and 0x00556A04: whether it is 0x67; whether it is 0x68, 0x69 or 0x6A.
    bool part14Is67() const;
    // 0x00556D48: whether +0x14's +0x70 is the +0x44 of the object at 0x0070B728, when that has one.
    bool part14Has44() const;
    bool part14Is68To6A() const;

    // 0x00361580: +0x14's byte +0x7C set to `value`.
    static void setPart14Byte7C(Object0070FB60* object, uint8_t value);

    // 0x00556A44: the Player's answer for the item `item`; false for one that is none of the 0x18.
    static bool hasItem(const Object0070FB60* link, uint32_t item);
    // 0x0055696C: how good the Player's item `item` is. FIX (A): with no object or no Player it is read through null.
    static int32_t itemLevel(const Object0070FB60* object, int32_t item);
    // place_request.cpp: 0x00292528 (falling into 0x00292530), as another place is asked for: the event of a way in asked for as it
    // is, of no kind yet, when his machine lets him go.
    static void holdForPlace(Object0070FB60* link);
    // 0x002923B0 (falling into 0x002923B8): in his state 0x5F, he walks in by `entrance`, whose way in is `dir`, `along` of it still
    // to go; false in another state or when the event was not taken.
    static bool walkIn(Object0070FB60* link, const StageEntrance& entrance, const float dir[3], float along);

    // 0x00556E64: whether +0x28's +0x04 is not exactly 1.0 (its bits compared).
    bool part28Not1() const;

    // 0x0052E94C (falling into 0x0052E954): what the play camera asks of Link, all of it written.
    static void tellCamera(CameraSubject& out);

    static Object0070FB60* sInstance;                                      // 0x0070FB60
    static sead::SingletonDisposer<Object0070FB60>* sSingletonDisposer_;   // 0x0070FB64
};

// What the camera looks after, as Link tells it (0x34 bytes on the caller's stack: 0x004ED2F4, 0x004ED740).
struct CameraSubject {
    uint8_t m00 = 0;                 // +0x00: his +0x618's +0x2C
    const float* place = nullptr;    // +0x04: where he is
    float m08 = 0.0f;                // +0x08
    uint32_t way = 0;                // +0x0C: the angle he goes by
    float m10[3] = {};               // +0x10
    uint16_t m1C = 0;                // +0x1C: bit 0, he stands still; bit 1, his +0x604's +0x324's bit 3
    uint16_t m1E = 0;                // +0x1E
    const player::WallWay* m20 = nullptr;   // +0x20
    uint32_t m24 = 0;                // +0x24
    float floor = 0.0f;              // +0x28: his room's least height
    uint8_t m2C = 0;                 // +0x2C: his +0x614's +0x42 is 0x67
};

}  // namespace albw

#endif
