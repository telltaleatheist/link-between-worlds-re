// The windows the owner of the game's windows (Object007142C8, world_objects.h) makes to last as long as the scene, and what
// of them is ported: the two dimming screens, the mini-games' common text, the rupee count and the duel's holder; the play
// screen is play_screen.h (docs/game-menus.md, "The owner of the windows"). The layouts', animations' and panes' names are
// the binary's texts, the other names are ours.
#ifndef ALBW_GAME_COMMON_PLAY_UI_H
#define ALBW_GAME_COMMON_PLAY_UI_H

#include <cstdint>

#include "game/common/layout_holder.h"
#include "game/common/world_objects.h"

namespace nw {
namespace lyt {
class Pane;
}
}

namespace albw {

// A screen that dims the picture, Cm_ScreenB (0x74 bytes; 0x0043B4F0, vtable 0x006F1564): +0x84 of the owner.
class DimScreen : public UiNode4B9A10 {
public:
    static constexpr uint32_t k3dsSize = 0x74;
    explicit DimScreen(uint32_t address3ds);
    void startIn() override;    // 0x0043B484
    void startOut() override;   // 0x0043B4B8

    uint8_t inMenus = 0;   // +0x71: set, it is among the open menus while it is up
};

// The other one (0x74 bytes; 0x00486E28, vtable 0x006F3FA8), in front of the menus' input: +0x88 of the owner.
class DimScreenB : public UiNode4B9A10 {
public:
    static constexpr uint32_t k3dsSize = 0x74;
    explicit DimScreenB(uint32_t address3ds);
    void startIn() override;   // 0x00486DDC
    void hide() override;      // 0x00486E00
};

// The mini-games' common words, Gm_MGCommonText (0x88 bytes; 0x0044F34C, vtable 0x006F1AF4): +0x110 of the owner.
class CommonText : public UiNode4B9A10 {
public:
    static constexpr uint32_t k3dsSize = 0x88;
    static constexpr int32_t kWords = 5;
    enum Word : int32_t { kStart, kTimeUp, kFinish, kPlayBall, kFailure };

    explicit CommonText(uint32_t address3ds);
    void shown() override;   // 0x0044F2B8: a word goes out as soon as it is in
    // 0x0044F2BC: that word alone, coming in; nothing while one is up, and no word at all for a number past them.
    void show(int32_t word);

    nw::lyt::Pane* words[kWords] = {};   // +0x74
};

// One of the rupee count's parts, as far as the count uses them: their classes and their maker (0x004B92E4) are not ported.
struct RupeeRow : UiNode232540 {
    virtual void tellKind() = 0;   // slot +0x40
    virtual bool wanted() = 0;     // slot +0x44: it is to be shown
};

// The rupee count (0x78 bytes; 0x001E38D4): +0x130 of the owner. Its states' code but for Idle's is not ported.
struct RupeeCount {
    static constexpr uint32_t k3dsSize = 0x78;
    static constexpr uint32_t kNode3dsSize = 0x74;
    static constexpr int32_t kRows = 4;
    enum State : int8_t { kIdle, kItemIn, kItemOut, kStates };
    enum Flag : uint8_t {
        kOff = 1,     // nothing of it is stepped, in two kinds of place
        kStays = 2,   // its node stays on with no part to show
    };

    RupeeCount();
    // 0x001E3704: a step: its state's, the parts that show one after another, and its node on while there are any.
    void step();
    void tellKind();   // 0x001E3294, as a kind of place is made ready

    void enterIdle();   // 0x00231444
    void stepIdle() {}  // 0x001E38D0
    void enterItemIn();   // 0x001E3338, not ported, as the three below
    void stepItemIn();    // 0x001E3270
    void enterItemOut();   // 0x001E3688
    void stepItemOut();    // 0x001E3304

    LayoutPlay play;                     // +0x00
    uint32_t m08 = 0;                    // +0x08
    StateMgr<RupeeCount> machine;        // +0x0C
    UiNode4B9A10* node = nullptr;        // +0x30
    PtrArrayBuffer<kRows> idle;          // +0x34: the parts at rest
    PtrArrayBuffer<kRows> showing;       // +0x50: those to show, the first the one that is up
    uint32_t m6C = 0, m70 = 0;           // +0x6C
    uint8_t flags = 0;                   // +0x74
};

// The duel's holder (0x48 bytes; 0x0014D78C, vtable 0x006C7D60): a disposer of the current heap. +0x12C of the owner.
struct DuelHolder : sead::IDisposer, Object007142C8::Part12C {
    static constexpr uint32_t k3dsSize = 0x48;
    explicit DuelHolder(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}
};

// What makes the windows, each given the block the owner took for it (the original's size), and the maker of the rupee
// count's parts. Those not ported stop at their addresses; the tests put their own answers in their place, and one for
// the common text, whose pictures' textures are not ported (0x001678B8).
struct PlayUiParts {
    Object007142C8::Part80* (*makeBasePage)(void* block, uint8_t* saved);   // 0x0043E278, with the owner's +0x136
    UiNode4B9A10* (*makePause)(void* block);                                // 0x00442EAC
    Object007142C8::GameOver* (*makeGameOver)(void* block);                 // 0x0046C0FC
    UiNode4B9A10* (*makeWipe)(void* block);                                 // 0x00462CB0
    void (*makeRupeeRows)(RupeeCount& count);                               // 0x004B92E4
    CommonText* (*makeCommonText)(void* block, uint32_t address3ds);         // 0x0044F34C, ported
};
extern PlayUiParts gPlayUiParts;

}  // namespace albw

#endif
