// The row of hearts on the play screen: the hearts that stay as they are, the one that fills and empties, and the flash when one
// is full (docs/game-menus.md, "How the hearts move"). The states' and animations' names are the binary's texts; the class
// names and the other names are ours.
#ifndef ALBW_GAME_COMMON_HEART_ROW_H
#define ALBW_GAME_COMMON_HEART_ROW_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"
#include "game/sead/ptr_array.h"

namespace nw {
namespace lyt {
class GameParts;
class Pane;
class Parts;
}
}

namespace albw {

// Parts that hold the same layout, drawn together: the first draws for the rest (0x1C bytes; 0x00232818).
class PartsBatch {
public:
    static constexpr uint32_t k3dsSize = 0x1C;
    explicit PartsBatch(int32_t room);   // 0x00232818: room for that many

    // Both take a part of the game's own (0x0070B884). FIX (A): with another or none the original goes through null.
    void setFirst(nw::lyt::Pane* part);   // 0x002327BC: `part` draws for the others
    void add(nw::lyt::Pane* part);         // 0x002326C0: `part` is drawn by the first; nothing for one that is in it already
    void clear();                          // 0x00232750: each of them draws itself again

    // The drawing's side (src/game/layout/drawer_batch.cpp).
    void measure();   // 0x002325F8: how far each of the others is from the first
    // 0x0023256C: the first's matrix moved to where other `i` is; false, and nothing moved, when pane number `pane` doesn't show in that one.
    bool placeOther(float mtx[12], uint32_t i, uint32_t pane) const;

    // 12 bytes on the 3DS.
    struct Drawn {
        float away[3];
    };

    nw::lyt::GameParts* first = nullptr;   // +0x00
    sead::PtrArrayImpl others{0, 0, nullptr};   // +0x04
    int32_t drawnNum = 0;                  // +0x10
    int32_t drawnMax = 0;                  // +0x14
    Drawn* drawn = nullptr;                // +0x18: for each of the others, left as the heap's memory was until it is drawn
};

// A heart that stays as it is, full or empty (0x34 bytes; vtable 0x006F7F30).
struct StillHeart : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x34;
    nw::lyt::Parts* part = nullptr;   // +0x20
    LayoutPlay look;                  // +0x24: State: frame 0 empty, 1 full
    uint8_t full = 0;                 // +0x30
};

// The filling heart's three states, each with its enter and frame handlers' addresses (the table at 0x006A6AE0). None has an
// exit handler.
#define ALBW_FILLING_HEART_STATES(X) \
    X(Wait, 0x004A4B38, 0x004A4BA4)  \
    X(Down, 0x00231774, 0x004A4B70)  \
    X(Up, 0x004A4AE0, 0x004A4B3C)

// The heart life is added to and taken from, a quarter at a time (0xA0 bytes; 0x004A4BD4, vtable 0x006F7EA4).
struct FillingHeart : UiNode1B6E04 {
    static constexpr uint32_t k3dsSize = 0xA0;
    // The first eight are Life0-1 to Life4-3: the way up from q quarters is number 2q, played backward, and the way down 2q - 1.
    static constexpr int16_t kFull = 7, kComeIn = 8, kSetInactive = 9, kSetActive = 0xA, kWaitActive = 0xB, kAnims = 0xC;
#define ALBW_STATE_NAME(name, entryAt, frameAt) name,
    enum HeartState : int8_t { ALBW_FILLING_HEART_STATES(ALBW_STATE_NAME) kStates };
#undef ALBW_STATE_NAME
    enum Flag : uint8_t {
        kActive = 1,   // told to beat, or to stop
        kIsNew = 2,    // a heart that was just got: it sounds as it comes in
        kFlag4 = 4,    // cleared as a quarter moves; nothing that is ported sets it
    };

    FillingHeart(LayoutHolder* screen, const sead::SafeString& name);

    void startIn() override;      // 0x004A4AC4
    bool inEnded() override;      // 0x001B6AAC, which runs on into 0x001B6AFC
    void startShown() override;   // 0x004A4A0C
    void shown() override;        // 0x004A4908: its state's frame
    virtual void sound();         // slot +0x3C (0x00581314)

    // 0x004A4860: at rest with `filled` quarters of it full, `active` and `isNew` its flags.
    void reset(uint32_t filled, bool active, bool isNew);
    // 0x004A4980: told to beat, or to stop, `rate` frames a step; nothing when kActive says so already. The flag is set either way.
    void setBeating(bool on, float rate);

#define ALBW_STATE_HANDLERS(name, entryAt, frameAt) \
    void enter##name();                             \
    void execute##name();
    ALBW_FILLING_HEART_STATES(ALBW_STATE_HANDLERS)
#undef ALBW_STATE_HANDLERS

    StateMgr<FillingHeart> heartState;   // +0x38
    LayoutPlay change;                   // +0x5C: SetActive or SetInactive
    LayoutPlay beat;                     // +0x68: WaitActive
    LayoutPlay life;                     // +0x74: Life0-1 to Life4-3
    LayoutPlay m80, m8C;                 // +0x80: nothing that was read uses them
    float speed = 1.0f;                  // +0x98: how fast a quarter moves
    uint8_t quarters = 4;                // +0x9C
    uint8_t flags = kActive;             // +0x9D
};

// The flash over a heart that has just become full (0x2C bytes; 0x004A51FC, vtable 0x006F7EEC).
struct FullHeartEffect : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x2C;
    void setUp(LayoutHolder* screen, const sead::SafeString& name);   // 0x004A50E8: nothing once it has a layout
    void startIn() override;   // 0x004A519C: hidden until it is played
    void hide() override;      // 0x004A51D0
    LayoutPlay flash;          // +0x20: FullEffects
};

// 0x004A523C: a heart's root pane shown or hidden; nothing with no layout or no root.
void showRoot(const UiNode232540& node, bool on);

// The row itself (0x198 bytes; 0x0038AAF4, vtable 0x006E6C20). It has no layout of its own: its hearts are parts of the screen's.
class HeartRow : public UiNode {
public:
    static constexpr uint32_t k3dsSize = 0x198;
    static constexpr int32_t kHearts = 20;
    static constexpr int32_t kStill = kHearts - 1;
    static constexpr int32_t kFlashes = 3;
    static constexpr int32_t kOneRow = 40;   // more quarters than this, and the row goes up to make room for a second
    using Name = sead::FormatFixedSafeString<32>;

    HeartRow(LayoutHolder* screen, const Name (&names)[kHearts]);

    void update() override;       // 0x0038A5C0
    void step() override;         // 0x0038A948: then the batches filled again
    void startIn() override;      // 0x001B692C, which runs on into the filling heart's 0x001B6A48
    void shown() override;        // 0x0038A61C
    void startOut() override;     // 0x0038A88C
    void hide() override;         // 0x0038AA68
    virtual int32_t life() const = 0;      // slot +0x38 (0x00100ABB in this class: a pure virtual)
    virtual int32_t maxLife() const = 0;   // slot +0x3C (the same)
    virtual void placeRow();               // slot +0x40 (0x0038A8EC): up or down at once, for the most life
    virtual void goTo(int32_t heart);      // slot +0x44 (0x0038A85C): the filling heart told to go to heart `heart`
    virtual bool readsLife() const { return true; }   // slot +0x48 (0x0055B294): every heart is set again as the row comes in

    void setMove(LayoutHolder* screen, int16_t anim);   // 0x0038A928: what moves the row up; nothing with no layout
    void setAll();                 // 0x0038A674: every heart as Link's life is
    void follow();                 // 0x0038A2D4: a frame at rest: a quarter up or down when what it shows isn't Link's life
    void arrive();                 // 0x00389F74: the filling heart gone over to `to`, once it has stopped beating
    void flash(int32_t heart);     // 0x0038A4C8: the first flash that is free, over heart `heart`

    PtrArrayBuffer<kStill> still;       // +0x1C: the hearts that stay, from the first; the filling one stands in no place here
    FillingHeart* filling = nullptr;    // +0x74
    int32_t at = 0;                     // +0x78: the heart the filling one is
    int32_t to = 0;                     // +0x7C: the one it is to be
    PartsBatch* fullOnes = nullptr;     // +0x80: null when there was no room
    PartsBatch* emptyOnes = nullptr;    // +0x84
    FullHeartEffect* flashes = nullptr; // +0x88: the first of kFlashes
    float places[kHearts][3];           // +0x8C: where each heart's part is in the file
    LayoutPlay move;                    // +0x17C: Position
    int32_t shownMax = 0;               // +0x188
    int32_t shownLife = 0;              // +0x18C
    float speed = 1.0f;                 // +0x190: 2 while it is more than a heart behind
    enum Flag : uint8_t { kMovedUp = 1, kGoing = 2 };
    uint8_t flags = 0;                  // +0x194

private:
    StillHeart* stillAt(int32_t i) const;   // null for one it has not
    const float* place(int32_t i) const { return places[uint32_t(i) < uint32_t(kHearts) ? i : 0]; }
};

// The play screen's (vtable 0x006D78CC): Link's life.
class PlayHeartRow : public HeartRow {
public:
    using HeartRow::HeartRow;

    void startIn() override;              // 0x00273ADC
    bool inEnded() override;              // 0x00273ABC: once the screen it is under is shown, and stays so
    void hide() override;                 // 0x00273AF8
    int32_t life() const override;        // 0x0053AE18: 0 with no Link
    int32_t maxLife() const override;     // 0x0053ADFC: the same
    void placeRow() override {}           // 0x00273AF4: the screen does it
    bool readsLife() const override { return reads != 0; }   // 0x0053AE34

    int8_t reads = 1;                     // +0x195: set by the screen for the next time it comes in
};

}  // namespace albw

#endif
