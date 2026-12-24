// The light singleton at 0x0070BB18 (0xFAC bytes): the lights' GPU buffers, two arrays of the lights' objects, the
// colors, two "LightHeap" heaps and the two lights made from World/Environment/LightSet's cmn_eflight.bch
// (docs/render-task.md, "The light singleton"). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070BB18_H
#define ALBW_GAME_COMMON_OBJECT_0070BB18_H

#include <cstdint>

#include "game/graphics/light_buffers.h"
#include "game/graphics/light_ctrl.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
class LoadedResource;
class SafeString;
}  // namespace sead

namespace albw {
struct LightColorSet;

// What an entry's +0x24 is (0xA4 bytes, vtable 0x006E62DC, made in 0x001B7660), and its +0x20's base: the places some of
// the area's color sets have their light at, one that follows Link and two an environment may fix. Link's StageIn gives each
// its place (0x003879AC).
struct Object006E62DC {
    static constexpr uint32_t k3dsSize = 0xA4;
    static constexpr int32_t kItems = 18;
    virtual ~Object006E62DC() = default;
    // Slot +0x08, 0x003879FC, once a frame: the first place moved toward one on the way from Link to the camera (or the
    // camera's own, flag 8), the other two taken along unless they are fixed, and each item's color set put at its own.
    virtual void step();
    virtual void readFollow();    // slot +0x14, 0x00387CE4: how far from Link, and how fast, by +0xA2
    virtual void beforeStep() {}   // slot +0x18, 0x003879A8
    void putFrom(const float link[3]);   // 0x003879AC: the first place put on its way from Link at `link`
    // Inline in 0x001B7660 and 0x001B7070: the color set numbered `set` put at `place` from now on, unless it is at one
    // already. FIX (A): with no room for it the original writes through null, at `pc`.
    void addItem(uint16_t set, int8_t place, uint32_t pc);

    // A color set to put at one of the places (4 bytes on the 3DS).
    struct Item {
        uint16_t set = 0;     // +0x00: of the 51
        uint8_t m02 = 0;      // +0x02: handed on with it (0x0016B0E4 does not read it)
        int8_t place = 0;     // +0x03
    };
    enum Flag : uint16_t {
        kPlaced = 1,        // it has been stepped once
        kOn = 2,
        kMoved = 4,         // Link was on the Out stairs at the last step
        kAtCamera = 8,
        kFixed1 = 0x10,     // the second place is fixed
        kFixed2 = 0x20,     // the third
    };
    int32_t count = 0;        // +0x04 (+0x08 is their room, 18, and +0x0C points to them)
    Item items[kItems];       // +0x10
    float places[3][3] = {};  // +0x58
    float distance = 0.0f;    // +0x7C: from Link's place toward the camera
    float rate = 0.0f;        // +0x80: the part of the way left it goes each frame
    float wantedRate = 0.0f;  // +0x84
    uint32_t moveCount = 0;   // +0x88: after a landing: the frames done
    uint32_t moveFrames = 0;  // +0x8C: of these
    float moveStep = 0.0f;    // +0x90: how much the rate grows each of them
    float way[3] = {0.0f, 1.0f, 0.0f};   // +0x94: from Link toward the camera (sead's Vector3f::ey, 0x007A923C, until then)
    uint16_t flags = 0;       // +0xA0
    int8_t follow = 0;        // +0xA2: the environment's "follow"
};
// What its +0x20 is, in a dark area (0x168 bytes, vtable 0x006E757C; docs/lighting-setup.md, "A dark place"): the lights of
// the file the environment names for it, and the one of them that shines, faded from one to the next as its level changes.
struct Object006E757C : Object006E62DC {
    static constexpr uint32_t k3dsSize = 0x168;
    static constexpr int32_t kLevels = 5;
    // 0x0039ABB8: `file`'s lights taken in, the light of each level found by its name (the first with none of that name), and
    // `shown` made a copy of the first. The answer is `shown`.
    display::LightList* setUp(display::BchResource* file, sead::Heap* heap);
    void readFollow() override;    // 0x0039ADF0: once its fade is done, how far from Link and how fast, by its level
    void beforeStep() override;    // 0x0039A96C: its level found, and the light, the distance and the sets' color a step nearer
    void moveFollow(float share);  // 0x0039A8C8: how far and how fast, `share` of the way to what its level asks for

    display::LightList all;      // +0xA4: the file's lights
    display::LightList shown;    // +0xF8: the one that shines
    int8_t levelLights[kLevels] = {};   // +0x14C: each level's light, by its place in `all` (setUp gives them)
    // +0x154: 0 with nothing lit, 1 with item 0xC in one of the Player's places, 2 and 3 the same with one more light counted, 4 with two;
    // -1 at first
    int32_t level = -1;
    uint32_t fadeCount = 0;           // +0x158: the frames done
    uint32_t fadeFrames = 0xFFFF;     // +0x15C: of these
    float fadeStep = 0x1.0001p-16f;     // +0x160: a frame's part of the whole
    int32_t litCount = 0;             // +0x164: the lights counted since the last step (0x0016BAF8, not ported)
};

// The lights of an area (0x38 bytes, vtable 0x006CEEEC): the array at +0x90 holds up to eight of them, and two more stand
// at +0xEFC.
struct Object70BB18Entry {
    static constexpr uint32_t k3dsSize = 0x38;
    // Its making, inline where one is made: no sets, both numbers -1.
    void make();
    // 0x001B7980, its one slot: its sets and numbers taken away, and the blocks at +0x20 and +0x24 given back.
    void release();
    // 0x001B78E0: its set `place` (0 to 5, else the first) made the one of the 51 its number and the place give, with the
    // lights `list`, and `color` its color and the one it fades to.
    void giveSet(uint32_t place, display::LightList* list, const float color[4]);
    // 0x001B7660: giveSet, then, for a list whose first light shines from a place (kind 0xA), the set given that place by the
    // object at +0x24 (made in `heap` the first time), and the set's row of the GPU's lights marked as changed.
    void giveLights(uint32_t place, display::LightList* list, const float color[4], sead::Heap* heap);
    // 0x001B7070: the object at +0x20 (made in `heap` the first time) given the lights of `file`, and the first, third and
    // fourth sets the one it shows, black.
    void giveDarkness(display::BchResource* file, sead::Heap* heap);
    // Inline in both: the set numbered `number`'s row of the GPU's lights marked as changed, at `pc`.
    static void markRow(uint32_t number, uint32_t pc);
    // 0x001B74C0, once a frame: while its fade runs, each of its sets' lights moved toward the lights they are of and
    // the set's color toward its second one; then its two objects' steps.
    void step();
    // 0x001B6F24: a fade of `frames_` frames (at least one) from `old`'s look begun: each of its sets that has a color of its
    // own, as `old`'s in the same place has, takes `old`'s lights and color.
    void fadeFrom(const Object70BB18Entry* old, int32_t frames_);

    Object70BB18Entry* m00 = nullptr;   // +0x00: the next free slot, while the slot is free
    int16_t m04 = 0;                    // +0x04: its number: six times it is its first set's among the 51
    int16_t m06 = 0;                    // +0x06: the rooms it is for, by their +0x3FC
    // +0x08: its color sets; the first's number (+0x04) is secondNumberOf's answer, the fourth's firstNumberOf's
    LightColorSet* sets[6] = {};
    Object006E757C* m20 = nullptr;      // +0x20
    Object006E62DC* m24 = nullptr;      // +0x24
    uint32_t count = 0;                 // +0x28: the fade's frames done
    uint32_t frames = 0;                // +0x2C: of these
    float share = 0.0f;                 // +0x30: a frame's part of the whole
    uint8_t fading = 0;                 // +0x34
    uint8_t m35 = 0;                    // +0x35: whether +0x20 says if the fourth set has a color of its own
};

// One of the 32 lists of lights the array at +0x7C holds (0x54 bytes).
struct Object70BB18Item {
    static constexpr uint32_t k3dsSize = 0x54;
    Object70BB18Item* m00 = nullptr;   // +0x00: the next free slot, while the slot is free (over the list's count)
    display::LightList list;           // +0x00
};

// A pair of colors and their settings (0x38 bytes, 0x00234AA4): 51 at +0x284 and 6 at +0xDAC.
struct LightColorSet {
    static constexpr uint32_t k3dsSize = 0x38;
    display::LightList* m00 = nullptr;             // +0x00: its lights
    // +0x04: its number among the 51, which is the material states' number too: six times its entry's +0x04 and its place
    // in it. 0x001B78E0 and 0x001B7070 write it with the entry; the constructor does not.
    uint32_t m04 = 0;
    float m08 = 0.0f, m0C = 0.0f, m10 = 0.0f;      // +0x08 (the float at 0x00234B24)
    uint8_t m14 = 0, m15 = 1, m16 = 1, m17 = 1;    // +0x14
    // +0x18: its color, and the one it fades to (0x006A8B44's 0.0 and 0x006A8B40's 1.0)
    float colors[2][4] = {{0, 0, 0, 1}, {0, 0, 0, 1}};
};

// The singleton's members past its disposer (+0x00, LightSingleton's): the tests' stand-ins are made as these alone.
struct Object70BB18 {
    static constexpr uint32_t k3dsSize = 0xFAC;

    static Object70BB18* sInstance;   // 0x0070BB18
    // 0x0016B550: made once in `heap` (the current heap when null); null when there is no room.
    static Object70BB18* createInstance(sead::Heap* heap);

    Object70BB18() = default;
    Object70BB18(const Object70BB18&) = delete;
    Object70BB18& operator=(const Object70BB18&) = delete;

    // 0x0014FF58: the first of the two lights flashes at `place` for a sword that comes back: 0 and 1 as its number says, no other.
    // FIX (A): with no singleton or no light it is read through null.
    static void flashSword(const float place[3], uint32_t sword);

    // 0x00522DDC: +0xF74's fourth set's number, or 3 when either is null. Type 2's model instances give it to
    // 0x004CE804 as their material states' number.
    uint32_t stateNumber() const;
    // 0x00522C70 and 0x00522D28: the number for the room `room`, of the first entry (+0x90) for that room's kind (its
    // +0x3FC, -1 for no room): of its +0x14, 3 with none; of its +0x08, 0 with none. With no entry for it stateNumber's
    // and colorSetNumber's. The second takes the room Link is in when there is no such room.
    static uint32_t firstNumberOf(const Object70BB18* lights, int32_t room);
    static uint32_t secondNumberOf(const Object70BB18* lights, int32_t room);

    // 0x00522E00: the color set in use (of the 51 at +0x284): +0xF74's first set's number, or 0 when either is null.
    static uint32_t colorSetNumber(const Object70BB18* lights);

    // 0x0016AAAC, from the render singleton's calc: with a scene running and the lights on (+0xF74 set, +0xFA7 and
    // +0xFA8 clear), the lights stepped, each color set's row of the GPU's lights filled from its lists, the table's
    // commands written, and how much the first light looks along the camera kept at +0xF88. `left` and `right` are
    // the first stereo set's two cameras' views.
    static void calc(Object70BB18* self, const float left[12], const float right[12]);
    void step(const float left[12], const float right[12]);
    // 0x0016B990, before a layer's meshes are drawn by a camera of its own: the last three color sets' rows filled as calc does,
    // for that camera's eyes. Not while the lights are off (+0xFA7).
    static void giveLastRows(Object70BB18* self, const float left[12], const float right[12]);
    // Inline in both: row `row`'s lights given their places.
    void giveRow(int32_t row, const float left[12], const float right[12]);
    // 0x0016C058, before the bottom screen's last layer is drawn: those rows filled for one view, with their lists' lights alone.
    static void giveLastRowsFor(Object70BB18* self, const float view[12]);
    // Inline in 0x00132784: the current block's next record is the one the table's lists in use wait for, and is marked.
    static void waitForTable(Object70BB18* self);
    // 0x0016AA24, after it: every row's light and every list marked as not changed (docs/render-task.md).
    static void endLayers(Object70BB18* self);
    // 0x0016B6A4, at a frame's end: the table's other pair of lists used next, nothing written in it yet.
    void turnTable();

    // 0x0016B5B8, from the change of area: the entry of the area `area` (by its +0x06) made the one shown, faded in from the
    // one before over `frames` frames, the model instances and Link told. Nothing when none is shown yet.
    static void useArea(Object70BB18* self, int32_t area, float frames);
    // A place's light made ready and dropped (place_light.cpp; docs/lighting-setup.md, "A place's light").
    // 0x0016AF1C, once, from the world's making: the two lists of lights every place has (+0xF6C, +0xF70), from the light
    // set's "gt_common.bch" (another file in the title scene and in the credits) and "cross_info_f.bch", given to the last
    // three color sets by the second of the pair at +0xEFC; the items at +0x7C all given back.
    static void setUp(Object70BB18* self);
    // 0x0016B444, as Link comes into the room `room` (its number kept at +0xFA5): the entry of the area `area` made the one shown at
    // once, nothing faded, and the two lights faded out. In a dark area of a battle's place (the kinds 0x18 to 0x1A) bit 3 of
    // the render singleton's +0x2C1F is set, else it is cleared.
    static void enterRoom(Object70BB18* self, int32_t room, int32_t area);
    // 0x0016B2E4: the file `name` of the light set's folder loaded; null when there is no such file.
    static display::BchResource* loadLightSet(const sead::SafeString& name);
    // 0x0016B1B8, for a new stage: nothing shown, the first 48 color sets and their rows of the GPU's lights as they start
    // out, the areas' entries given back and the other of the two "LightHeap"s emptied for the new ones.
    static void prepareStage(Object70BB18* self);
    // 0x0016C710, when a stage is dropped: as prepareStage but for the rows and the heaps, the items given back and the two
    // lights faded out. With `keep` the shown entry's color sets are kept at +0xDAC, and the items they are lit by.
    static void dropStage(Object70BB18* self, int32_t keep);
    // 0x0016A91C: an entry added for the area `area`; false when there is one.
    static bool addArea(Object70BB18* self, int32_t area);
    // 0x0016B110: the area `area`'s set `place` given the lights of the file `name`; false when there is no such file.
    static bool giveAreaLights(Object70BB18* self, uint32_t place, int32_t area, const sead::SafeString& name, const float color[4]);
    // 0x0016C494: the area `area` made dark, lit by the file `name`; false when there is no such file.
    static bool giveAreaDarkness(Object70BB18* self, const sead::SafeString& name, int32_t area);
    // 0x0016C588: the list of the lights of the file `name`: the one of the 32 that has it, or a new one with the file loaded;
    // null when there is no such file.
    display::LightList* listOf(const sead::SafeString& name);
    // Inline in these: the entry of the area `area`, null with none. FIX (A): a null entry is read through, at `pc`.
    Object70BB18Entry* areaEntry(int32_t area, uint32_t pc) const;
    // 0x0016A910 and 0x0016B438 (upstream's matched copies are the ones counted): +0xFA8 set, the lights off.
    static void turnOff(Object70BB18* self, uint32_t at);

    // Inline in prepareStage and dropStage: the first 48 color sets without lights, and the entries given back.
    void clearColorSet(uint32_t i);
    void releaseEntries();
    // Inline in setUp and dropStage: item `i` given back to the free ones (still in the array), and `num` of the array's
    // places from `i` closed up (0x0048C320).
    void freeItem(int32_t i);
    void eraseItems(int32_t i, int32_t num);

    // 0x0016B8DC: Link's models given the shown entry's numbers for their material states (0x001DD0C0).
    void tellLink();

    uint32_t address3ds = 0;
    display::LightBuffers buffers;                             // +0x10
    // +0x7C: an ObjArray of 32 items over a block of 0xB00 bytes from the current heap, made after the lights
    int32_t items7CNum = 0, items7CMax = 0;   // +0x7C, +0x80
    Object70BB18Item** items7C = nullptr;     // +0x84
    Object70BB18Item* items7CFree = nullptr;  // +0x88
    void* items7CBlock = nullptr;             // +0x8C
    // +0x90: an ObjArray of 8 entries over the slots at +0xA4 and the pointers at +0x264
    int32_t m90 = 0;                       // +0x90: the entries at +0x98
    int32_t m94 = 0;                       // +0x94
    Object70BB18Entry** m98 = nullptr;     // +0x98
    Object70BB18Entry* m9C = nullptr;      // +0x9C: the first free slot
    Object70BB18Entry* mA0 = nullptr;      // +0xA0: the slots
    Object70BB18Entry slotsA4[8];          // +0xA4
    Object70BB18Entry* ptrs264[8] = {};    // +0x264
    LightColorSet colors284[51];           // +0x284
    LightColorSet colorsDAC[6];            // +0xDAC
    Object70BB18Entry pairs[2];            // +0xEFC
    display::LightList* mF6C = nullptr;    // +0xF6C: the lights of "gt_common.bch" (not set by the maker)
    display::LightList* mF70 = nullptr;    // +0xF70: those of "cross_info_f.bch" (the same)
    Object70BB18Entry* mF74 = nullptr;     // +0xF74: the entry of the area shown (0x0016B5B8 finds it by its +0x06)
    uint32_t mF78 = 0;                     // +0xF78
    float mF7C = 1.0f, mF80 = 0.5f, mF84 = 1.0f, mF88 = 0.85f;   // +0xF7C
    sead::Heap* heaps[2] = {};             // +0xF8C: the two "LightHeap"s
    uint8_t mF94 = 0, mF95 = 0xFF;         // +0xF94
    Object70BB18Entry* mF98 = nullptr;     // +0xF98: the entry Link was last told of
    display::LightCtrl* lights[2] = {};    // +0xF9C: the two 0x74-byte lights (0x0026FCE8)
    uint8_t mFA4 = 1, mFA5 = 0xFF, mFA6 = 0, mFA7 = 1, mFA8 = 1;   // +0xFA4
    uint8_t mFA9 = 0;   // +0xFA9: Link's Out stairs set it each frame
    uint8_t mFAA = 0;   // +0xFAA: the byte kind 0's Landing sets
    uint8_t mFAB = 0;   // +0xFAB
    // What the render manager's load of cmn_eflight.bch gave, which the constructor keeps in a register for the lights
    sead::LoadedResource* lightSet = nullptr;
};

// The singleton as 0x0016B550 makes it: its disposer, then the rest.
struct LightSingleton : Object70BB18 {
    static sead::SingletonDisposer<LightSingleton>* sSingletonDisposer_;   // 0x0070BB1C
    // What the singleton disposer's destructor (vtable 0x006EF60C, 0x0016B880) does past its check. Not ported, stops
    // the program.
    static void deleteSingleton_();
    // The making of light `i` (0 or 1) in the constructor's loop: the allocation, 0x0026FCE8 and 0x0026F2F4. The tests
    // put a cut in its place (its whole turn of the loop skipped, the light's place left unwritten).
    static void (*sMakeLight)(LightSingleton& s, int32_t i);
    // 0x0016C9B0, run once the disposer is made in `heap` (0x0010DA7C with option 3); `address3ds_` is the block's.
    LightSingleton(sead::Heap* heap, uint32_t address3ds_);

    sead::SingletonDisposer<LightSingleton> singletonDisposer;   // +0x00
};

}  // namespace albw

#endif
