// The energy gauge on the play screen (docs/game-menus.md, "The energy gauge"). The animations', groups' and states' names are
// the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_ENERGY_GAUGE_H
#define ALBW_GAME_COMMON_ENERGY_GAUGE_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/state_mgr.h"
#include "game/common/world_objects.h"
#include "game/sead/delegate.h"

namespace albw {

// The six states, each with its enter, frame and exit handlers (the table at 0x006A640C).
#define ALBW_GAUGE_STATES(X)                                               \
    X(Plus, &EnergyGauge::enterPlus, &EnergyGauge::executePlus, nullptr)   \
    X(DownLoop, &EnergyGauge::enterDownLoop, &EnergyGauge::executeDownLoop, nullptr) \
    X(DownOnce, &EnergyGauge::enterDownOnce, &EnergyGauge::executeDownOnce, nullptr) \
    X(Minus, &EnergyGauge::enterMinus, &EnergyGauge::executeMinus, nullptr) \
    X(EventStart, &EnergyGauge::enterEventStart, &EnergyGauge::executeEventStart, &EnergyGauge::exitEventStart) \
    X(MaskWait, nullptr, &EnergyGauge::executeMaskWait, nullptr)

// 0x130 bytes; 0x0031C7D4, vtable 0x006E06EC. A part of the screen's layout.
struct EnergyGauge : UiNode232540 {
    static constexpr uint32_t k3dsSize = 0x130;
    enum Anim : int16_t {
        kComeIn = 0, kBar, kFollow, kColorConsumeLoop, kColorConsume, kFailedColor, kConsumeLoop, kConsume, kFailed, kOnOffCaution,
        kCaution, kAnims
    };
#define ALBW_STATE_NAME(name, enterAt, frameAt, exitAt) k##name,
    enum GaugeState : int8_t { ALBW_GAUGE_STATES(ALBW_STATE_NAME) kStates };
#undef ALBW_STATE_NAME

    // Told at each step of the events which one runs.
    class Listener : public Object0070B728::Event::Slot {
    public:
        using Delegate = sead::Delegate1<EnergyGauge, Object0070B728Part44*>;
        Listener(uint32_t address3ds, EnergyGauge* gauge, Delegate::Method method)
            : Object0070B728::Event::Slot(address3ds, &delegate), delegate(gauge, method) {}
        Delegate delegate;
    };

    EnergyGauge(LayoutHolder* screen, const sead::SafeString& name, uint32_t address3ds);

    void startIn() override;   // 0x0031C2F4
    void shown() override;     // 0x0031C110: it follows Link's energy

    void show(bool on);        // 0x0031C064: its root pane shown or hidden
    void setToLink();          // 0x0031C3A4: as full as Link's energy, at once

    void enterPlus() {}              // 0x0031C588
    void executePlus();              // 0x0031C754
    void enterDownLoop();            // 0x0031C5E8
    void executeDownLoop();          // 0x0031C464
    void enterDownOnce();            // 0x0031C634
    void executeDownOnce();          // 0x0031C4B0
    void enterMinus();               // 0x0031C590
    void executeMinus();             // 0x0031C0B8
    void enterEventStart();          // 0x0031C740
    void executeEventStart() {}      // 0x0031C5E4
    void exitEventStart(int32_t);    // 0x0031C72C
    void executeMaskWait() {}        // 0x0031C58C
    void eventsStepped(Object0070B728Part44* running);   // 0x0031C6F4

    Object0070B728Part44 event;        // +0x20: what goes on while it is filled for the first time
    StateMgr<EnergyGauge> machine;     // +0x50
    LayoutPlay comeIn;                 // +0x74: In
    LayoutPlay bar, follow;            // +0x80: Progress, on the bar and on what trails it
    LayoutPlay colorLoop, loop;        // +0x98: ColorConsume_Loop and Consume_Loop, while energy goes on being used
    LayoutPlay color, action;          // +0xB0: ColorConsume or ColorFarlire, and Consume or Failure
    LayoutPlay caution, warn;          // +0xC8: OnOffCaution and Caution, while it is used up
    float now = 0.0f;                  // +0xE0: Link's energy, 0 to 1 when in range
    float before = 0.0f;               // +0xE4: the frame before's
    uint8_t follows = 0;               // +0xE8: it shows Link's energy from now on
    uint8_t cautioning = 0;            // +0xE9
    uint8_t powersUp = 0;              // +0xEA: set as the larger one comes for the first time
    int32_t wait = -1;                 // +0xEC: the frames since something was used, -1 when the trail is where it belongs
    float frames = 0.0f;               // +0xF0: how long Progress is
    Listener listener;                 // +0xF4

private:
    // The bar at frame `at`, set on the animation itself.
    void setBar(float at, uint32_t reader);
};

}  // namespace albw

#endif
