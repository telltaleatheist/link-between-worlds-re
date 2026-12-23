// The play screen, Gm_MainGameSceneT: the hearts, the small keys, the energy gauge and the A button's prompt over the picture
// (docs/game-menus.md, "The play screen"). The animations' and panes' names are the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_PLAY_SCREEN_H
#define ALBW_GAME_COMMON_PLAY_SCREEN_H

#include <cstdint>

#include "game/common/heart_row.h"
#include "game/common/layout_holder.h"
#include "game/common/world_objects.h"

namespace nw {
namespace lyt {
class Pane;
}
}

namespace albw {

// The energy gauge, as far as the play screen uses it (0x130 bytes; 0x0031C7D4, vtable 0x006E06EC). Neither its constructor nor
// what it does is ported: gPlayScreenParts.
struct EnergyGauge : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x130;
    static constexpr int16_t kFailedColor = 5, kFailed = 8;   // its animations ColorFarlire and Failure
    static constexpr int8_t kMaskWait = 5;                    // the last of its six states, MaskWait

    explicit EnergyGauge(uint32_t address3ds) : event(address3ds + 0x20, 0, 1) {}

    Object0070B728Part44 event;   // +0x20: what goes on while it is filled for the first time
    int8_t state50 = -1;          // +0x54: its machine's state (the machine is at +0x50)
    LayoutPlay comeIn;            // +0x74: In
    LayoutPlay color;             // +0xB0
    LayoutPlay action;            // +0xBC
    uint8_t follows = 0;          // +0xE8: it shows Link's energy from now on
    uint8_t powersUp = 0;         // +0xEA: set as the larger one comes for the first time
};

// The prompt that says what the A button does, as far as the play screen uses it (0x7C bytes; 0x00199554, vtable 0x006CE02C). The
// same goes for it.
struct ActionPrompt : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x7C;
    enum Flag : uint8_t { kAside = 2, kScreenUp = 4 };
    uint8_t flags = 0;   // +0x79
};

// A small key's place in the row of five (0x44 bytes; vtable 0x006DD634).
struct SmallKey : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x44;
    static constexpr int16_t kComeIn = 0, kSwitch = 1, kGoOut = 2, kAnims = 3;
    enum Kind : uint8_t {
        kOther = 0,   // of Link's +0x430: the look at the start of Switch
        kFirst = 1,   // of his +0x431: the look at its end
        kNone = 2,
    };

    SmallKey(LayoutHolder* screen, const sead::SafeString& name);
    // Both inlined wherever they are used.
    void put(Kind look, bool atOnce);   // here, with that look; its part goes to the front of the row, the next key to its left
    void take(bool atOnce);             // gone; its part goes to the back, but for `atOnce`

    nw::lyt::Pane* part = nullptr;   // +0x20: its part of the screen
    nw::lyt::Pane* row = nullptr;    // +0x24: the pane that is in
    LayoutPlay inOut;                // +0x28: In or Out
    LayoutPlay look;                 // +0x34: Switch
    uint8_t kind = kNone;            // +0x40
};

// The screen (0x180 bytes; 0x00440404, vtable 0x006F16F4, its disposer's 0x006F1748).
class PlayScreen : public UiNode4B9A10 {
public:
    static constexpr uint32_t k3dsSize = 0x180;
    static constexpr int32_t kKeys = 5;
    static constexpr int32_t kGauges = 2;
    static constexpr int16_t kAppearHangonGauge = 0, kPosition = 1, kUp = 2, kDown = 3, kInOut = 4, kInOutMask = 5, kInOutArrow = 6,
                             kLoopArrow = 7, kAnims = 8;

    explicit PlayScreen(uint32_t address3ds);

    void startIn() override;   // 0x0043F768
    void shown() override;     // 0x0043F5C4
    void hide() override;      // 0x00440388

    void setUp();              // 0x0043F904: the keys as Link's are, and the rows where they go, at once
    void followKeys();         // 0x0043FC74: a frame: a key more or less when it isn't what Link has
    void showForRoom();        // 0x0043FB44: the gauge and N_Position_00 hidden in two rooms, shown in any other
    void placeMade();          // 0x0043FC58, as a place is made ready: set up, and the hearts too when it comes in
    void readHeartsAgain();    // 0x00440358: the hearts as it comes in next (nothing with no hearts)
    void gaugeFails();         // 0x0043FBE8: the gauge told that there isn't energy enough

    // The first gauge's coming, step by step as an actor's event asks for it (0x0036D994).
    void bringGauge();         // 0x0044036C: the rows make room for it
    void pointAtGauge();       // 0x004400A4: all but it darkened, and an arrow at it
    void startGauge();         // 0x00440124: it comes in and shows Link's energy; once
    void leaveGauge();         // 0x0044015C: the dark and the arrow away again
    void stepPowerUp();        // 0x004401C8: the larger gauge's coming, for as long as powerUp isn't -1

    enum Flag : uint8_t {
        kPromptAside = 1,   // the A button's prompt is to be moved aside
        kFlag2 = 2,         // cleared by setUp; nothing that was read sets it
        kGaugeThere = 4,    // the rows have made room for the gauge
        kFlag8 = 8,         // with kGaugeThere: the row counts as moved once that is over; nothing that was read sets it
        kRowMoved = 0x10,
        kScreenUp = 0x20,   // it went up, for the item guide over it
        kLargeGauge = 0x80,
    };

    HeartRow* hearts = nullptr;           // +0x74: null when there was no room
    FullHeartEffect flashes[HeartRow::kFlashes];   // +0x78
    SmallKey* keys[kKeys];                // +0xFC
    LayoutPlay rowMove;                   // +0x110: AppearHangonGauge, or Position with more than ten hearts
    LayoutPlay m11C;                      // +0x11C: nothing that was read uses it
    LayoutPlay upDown;                    // +0x128: Up or Down
    LayoutPlay mask;                      // +0x134: InOutMask
    LayoutPlay arrow;                     // +0x140: InOutArrow
    LayoutPlay arrowLoop;                 // +0x14C: LoopArrow
    PtrArrayBuffer<kGauges> gauges;       // +0x158: the small one and the large one
    EnergyGauge* gauge = nullptr;         // +0x16C: the one of the two that is in; not written by the constructor
    ActionPrompt* prompt = nullptr;       // +0x170
    uint8_t m174 = 0;                     // +0x174: nothing that was read uses it
    uint8_t otherKeys = 0;                // +0x175: how many of the row are kOther
    uint8_t firstKeys = 0;                // +0x176: and kFirst
    uint8_t flags = kLargeGauge;          // +0x177
    nw::lyt::Pane* position = nullptr;    // +0x178: N_Position_00
    int8_t powerUp = -1;                  // +0x17C: how far the larger gauge's coming is, -1 when none is

private:
    SmallKey& keyAt(int32_t i) const { return *keys[uint32_t(i) < uint32_t(kKeys) ? i : 0]; }
    void playMask(LayoutPlay::Mode mode);
    void playArrow(LayoutPlay::Mode mode);
};

// The functions the screen calls that have no port, each called through a pointer that stops the program at the function's address;
// the tests put their own answers in their places.
struct PlayScreenParts {
    EnergyGauge* (*makeGauge)(LayoutHolder* screen, const sead::SafeString& name);   // 0x0031C7D4, when there is room for it
    void (*showGauge)(EnergyGauge* gauge, bool on);   // 0x0031C064: its root pane shown or hidden
    void (*setGauge)(EnergyGauge* gauge);             // 0x0031C3A4: as full as Link's energy, at once
    ActionPrompt* (*makePrompt)(LayoutHolder* screen, const sead::SafeString& name);   // 0x00199554, the same
    void (*asidePrompt)(ActionPrompt* prompt);        // 0x00199500: moved aside
    void (*backPrompt)(ActionPrompt* prompt);         // 0x001994AC: and back
};
extern PlayScreenParts gPlayScreenParts;

}  // namespace albw

#endif
