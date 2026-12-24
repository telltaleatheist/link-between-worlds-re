// The light singleton's two lights (0x0070BB18's +0xF9C): each a state machine over the lights of the light set's
// file (World/Environment/LightSet's cmn_eflight.bch) and a copy of one it fades (docs/render-task.md, "The lights").
// The binary has no type names; these names are ours, the states' are the binary's.
#ifndef ALBW_GAME_GRAPHICS_LIGHT_CTRL_H
#define ALBW_GAME_GRAPHICS_LIGHT_CTRL_H

#include <cstdint>

#include "game/common/state_mgr.h"
#include "game/sdk/h3d_model.h"
#include "game/sead/ptr_array.h"

namespace sead {
class Heap;
}  // namespace sead

namespace albw {
namespace display {

class BchResource;
struct LightBuffers;

// One light of the file, copied (0x70 bytes, 0x002FF488): the record's 0x6C bytes and the record or light it was
// copied from (+0x6C). A word copied from the file keeps where it was read (BchWordFrom), so that a pointer in it is
// the place it names, as h3d's copies are; a word written since holds its own bytes.
struct LightInstance {
    static constexpr uint32_t k3dsSize = 0x70;
    static constexpr uint32_t kWords = 0x6C / 4;

    LightInstance();   // 0x002FF488

    // What +0x6C points to: one of the file's records, or another copy.
    struct Source {
        const LightInstance* instance = nullptr;
        BchWordFrom record;   // the record's start
        bool isSet() const { return instance || record.file; }
    };

    // The word at `off` as the original reads it (a pointer word, the address it names).
    uint32_t word(uint32_t off) const;
    float floatAt(uint32_t off) const;
    void setWord(uint32_t off, uint32_t value);
    void setByte(uint32_t off, uint8_t value);
    // Whether its name (the text its first word is at) is `name`, as the original compares them inline; `readAt` is where it
    // reads the text.
    bool named(const char* name, uint32_t readAt) const;
    // The 0x6C bytes copied (0x0010E3C4) from a record of `file` at `record`, or from another copy.
    void copyFrom(const H3dResource& file, BchRef record, uint32_t faultAt);
    void copyFrom(const LightInstance& other);
    // 0x002FF068: faded toward `from` by `t`: its four colors (+0x30, +0x34, +0x38, +0x3C, three bytes each) scaled
    // by 1 - t (the source's colors are not read); for kinds 0xA and 0xB, +0x54 and +0x58 taken (with `take`) or
    // moved toward the source's and +0x4C taken; for kinds 9 and 0xB, the direction (+0x40) moved toward the
    // source's and made unit length.
    void fadeToward(const Source& from, bool take, float t);
    // 0x002FEC08: moved toward `from` by `t`: its four colors toward the source's; the rest as fadeToward, but for kinds
    // 0xA and 0xB nothing of a source of kind 9.
    void moveToward(const Source& from, bool take, float t);

    // How a light gets its place in the picture (docs/render-task.md): it is light `number` of row `row` of the GPU's
    // buffers, seen by the two eyes' views.
    // 0x002FEB78: put at `position` (+0x1C) and written, on when it is on itself (+0x29) and `on` is set.
    void give(LightBuffers& to, uint16_t row, uint32_t number, const float position[3], const float left[12],
              const float right[12], bool on);
    // 0x00567904: the row's lighting state: whether it is on, its kind, its LUTs, its reach and its four colors.
    void writeState(LightBuffers& to, uint16_t row, uint32_t number) const;
    // 0x00567AFC: where it is (or which way it shines, kind 9), and which way a spot light looks (kind 0xB), for each eye
    // into the table's row, the left one's into the lighting state too.
    void writePlace(LightBuffers& to, uint16_t row, uint32_t number, const float left[12], const float right[12]) const;
    // 0x00567734: the same for one view, into the lighting state alone; nothing for a light that is off.
    void writePlaceFor(LightBuffers& to, uint16_t row, uint32_t number, const float view[12]) const;

    uint8_t bytes[0x6C] = {};
    BchWordFrom from[kWords];   // a word still the file's, where it was read
    Source source;              // +0x6C
};

// One list of copies (0x54 bytes, 0x00270DFC): up to 16, the light set's resource, and flags.
struct LightList {
    static constexpr uint32_t k3dsSize = 0x54;

    LightList();   // 0x00270DFC

    // 0x00270C14: a copy of each of the file's lights whose +0x28 has bit 3, after giving the light its LUT entries
    // (0x003FD1EC), in `heap` (the current heap when null).
    void fill(BchResource* lights, sead::Heap* heap);
    // 0x00270B6C: one copy of `from` (the first of the other list) added, in `heap`.
    LightInstance* addCopy(sead::Heap* heap, const LightInstance* from);
    // 0x00270BF8 (upstream's matched copy is the one counted): emptied, its resource and flag bit 0 cleared.
    void clear();
    // 0x00270D04: each of its lights given to row `row` from number `number` on, placed at `center`; on when it is on
    // itself, the list is filled (flag bit 0) and `ownColor` is set.
    void give(LightBuffers& to, int32_t row, uint32_t number, const float center[3], const float left[12],
              const float right[12], bool ownColor);
    // 0x00270A78: the same for one view.
    void giveFor(LightBuffers& to, int32_t row, uint32_t number, const float center[3], const float view[12], bool ownColor);
    // The copy at `i`, or null past the count (the original's unsigned compare).
    LightInstance* at(int32_t i) const {
        return uint32_t(items.ptrNum) > uint32_t(i) ? static_cast<LightInstance*>(items.ptrs[i]) : nullptr;
    }

    sead::PtrArrayImpl items = {0, 0, nullptr};   // +0x00
    void* buffer[16] = {};                        // +0x0C
    BchResource* resource = nullptr;              // +0x4C
    uint8_t flags = 2;                            // +0x50: bit 0 filled, bit 2 a light of kind 0xA or 0xB
    uint8_t m51 = 0;                              // +0x51
};

// One of the two lights (0x74 bytes, 0x0026FCE8).
class LightCtrl {
public:
    static constexpr uint32_t k3dsSize = 0x74;

    LightCtrl();   // 0x0026FCE8
    LightCtrl(const LightCtrl&) = delete;
    LightCtrl& operator=(const LightCtrl&) = delete;

    // 0x0026F2F4: its lights copied from the light set's file (`lights`, in `heap`), the sixteen effects' lights found
    // by name, the first copy made, then state 0 entered.
    void setUp(BchResource* lights, sead::Heap* heap);

    // 0x0026F4EC: the light of `effect` (its place in kLightEffects) set off at `at`, fading in from nothing; not over one that ranks higher.
    void start(uint8_t effect, const float at[3]);
    // 0x0026F910, once a frame: its state's handler; then, for the two "rodfire" effects (7 and 8), its place and reach
    // drawn toward the middle and the spread of the points it was given (+0x50).
    void step();
    // 0x0026FB60: its copy given to row `row` as light `number` while the light shows (+0x71, or any state but Sleep);
    // whether the copy is on.
    bool give(LightBuffers& to, uint16_t row, uint32_t number, const float left[12], const float right[12]);
    // 0x0026FB30: with an effect past the first, fading in or shining, it fades out.
    static void fadeOut(LightCtrl* self);
    // 0x0026F16C: the light held at `position` by its caller, who sets it up in the copy answered: state Manual, which
    // lasts while this is called every frame.
    LightInstance* hold(const float position[3]);

    // The states' handlers (the table at 0x0069C664).
    void enterSleep();     // 0x0026F78C
    void executeSleep();   // 0x0026F4D8
    void enterFadeIn();    // 0x0026F81C
    void executeFadeIn();  // 0x0026F550
    void enterLoop();      // 0x0026F788
    void executeLoop();    // 0x0026FCC0
    void enterFadeOut();   // 0x0026F8D0
    void executeFadeOut(); // 0x0026F67C
    void enterManual();    // 0x0026F8A4
    void executeManual();  // 0x0026F654

    // The light of the effect at +0x08 (effect 0's for a number that is none).
    const LightInstance* effectLight(uint32_t noListAt, uint32_t noLightAt) const;
    // The copy faded, or a stop where the original reads or writes it through null.
    LightInstance& copy(uint32_t noListAt, uint32_t noLightAt) const;

    LightList* lists[2] = {};          // +0x00: the file's lights; the copy faded
    uint8_t m08 = 0xFF;                // +0x08: its effect (kLightEffects), -1 with none
    StateMgr<LightCtrl> state;         // +0x0C
    int8_t effects[16] = {};           // +0x30: the index of each effect's light (kLightEffects), 0 when not found
    uint32_t m40 = 0;                  // +0x40
    float m44[3] = {};                 // +0x44: its place (first sead's Vector3f::zero, 0x007A9260)
    sead::PtrArrayImpl m50 = {0, 0, nullptr};   // +0x50: the points given this frame, over the four at +0x5C
    void* m5C[4] = {};                 // +0x5C
    float m6C = 0.0f;                  // +0x6C: the points' spread
    uint8_t m70 = 0;                   // +0x70: set up
    uint8_t m71 = 1;                   // +0x71: it changed, so the rows it is in are marked and drawn anew
    uint8_t m72 = 0;                   // +0x72: asked for again this frame
    uint8_t m73 = 0;                   // +0x73: given to a row since its last change
};

// The sixteen effects whose lights are found by name (the static initializer 0x005C3F70 makes them as SafeStrings at
// 0x0070BA58, 12 bytes apart).
extern const char* const kLightEffects[16];
// 0x0070BA40: the +0x54 and +0x58 of effect 7's light (the first "rodfire"), set by each light's set-up.
extern uint32_t gLightEffectWords[2];

}  // namespace display
}  // namespace albw

#endif
