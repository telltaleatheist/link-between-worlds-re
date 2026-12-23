// The game's holder of one layout and its animations (0x74 bytes; 0x00168434), and the two interface nodes the
// singleton at 0x0070B800 makes with one each at start-up: the HOME button's (Cm_HomeBtnB) and the loading icon's
// (Mn_LoadIconT) (docs/startup-world.md, "Start-up G-b"). The binary has no type names; these are ours.
#ifndef ALBW_GAME_COMMON_LAYOUT_HOLDER_H
#define ALBW_GAME_COMMON_LAYOUT_HOLDER_H

#include <cstdint>

#include "game/common/object_0070b800.h"
#include "game/layout/animation.h"
#include "game/layout/layout.h"
#include "game/sead/safe_string.h"

namespace albw {

// One of the holder's animations (0x38 bytes; 0x00168204 after 0x003FD92C).
struct LayoutAnim {
    LayoutAnim() = default;   // 0x00168204

    nw::lyt::AnimResource res;                   // +0x00
    nw::lyt::AnimTransformBasic* anim = nullptr; // +0x10: cleared by 0x0016773C, not by the constructor
    float frame = 0.0f, lastFrame = 0.0f;        // +0x14: the frame it is at, and the one before
    float speed = 1.0f;                          // +0x1C: frames a step
    float frames = 0.0f;                         // +0x20: the animation's frame count, once bound
    uint32_t turns = 0;                          // +0x24: the times a looping one has gone round
    uint8_t loop = 0;                            // +0x28: the animation's loop byte is 1, once bound
    uint32_t m2C = 0;                            // +0x2C: written only when bound
    float sentFrame = -3.40282347e+38f;          // +0x30: the frame its panes were last set at; -FLT_MAX (0x0016825C)
    uint8_t started = 1;                         // +0x34: its panes set at the next update even at that frame
    uint8_t playing = 0;                         // +0x35
    bool bound = false;                          // ours: +0x2C written
};

// The static SafeString 0x001677CC makes the first time behind its guard (0x0070B8B0): "Localize" at 0x0070B8B4.
extern uint32_t gLocalizeGuard;

class LayoutHolder {
public:
    static constexpr uint32_t k3dsSize = 0x74;
    LayoutHolder() = default;   // 0x00168434
    LayoutHolder(const LayoutHolder&) = delete;
    LayoutHolder& operator=(const LayoutHolder&) = delete;

    // 0x001673D0: the name kept, a game layout made from the current heap and built from "<name>.bflyt" through the
    // layout singleton's ring of archives (with `searcher`, or an object of the caller's stack when null), then each text
    // box and picture under its root looked at in turn.
    void load(const sead::SafeString& name_, nw::lyt::TextSearcher* searcher);
    // 0x00168100: over the layout of `parent_`'s part named `part`, `parent_` kept; the layout's own name kept. The part is given back.
    nw::lyt::Parts* attach(LayoutHolder* parent_, const sead::SafeString& part);
    // 0x0016773C: room for `n` animations from the current heap (none for 0 or less), each one's transform cleared.
    void allocAnims(int32_t n);
    // 0x00166C20: animation `index` (the first for one past the count) read from "<name>_<anim>.bflan", a transform made
    // for it in the layout and bound to `group`, or with none to each group its tag names, disabled.
    void bindAnim(int32_t index, const sead::SafeString& anim, nw::lyt::Group* group);
    // 0x001672F8: animation `index` (the first for one past the count) played from `from`, `speed_` frames a step; nothing
    // when it already is. A backward one asked for from 0 starts at its end.
    void play(int32_t index, float from, float speed_);
    // 0x00168260: animation `index` stopped where it is (none below 0).
    void stop(int32_t index);
    // 0x001683EC: every animation stopped.
    void stopAll();
    // 0x001670E0: the panes set where a playing animation has moved, unless something else moves them (+0x10); true when
    // their matrices are to be made again.
    bool update();
    // 0x001682A8: every playing animation moved on by its speed: round again when it loops, else stopped at its end.
    void step();
    // Animation `index`, the first for one past the count, as the original picks it everywhere; FIX (A): with none, the
    // original reads through null at `reader`.
    LayoutAnim& at(int32_t index, uint32_t reader);
    // 0x001677CC: a picture whose user name is "Localize" given the texture of the player's language.
    void localizePicture(nw::lyt::Picture* picture);

    // 0x005229AC: the first pane named `name`, from the layout's root down; null when none.
    nw::lyt::Pane* findPane(const sead::SafeString& name_) const;
    // 0x00167E04: `pane` (nothing when null) shown or hidden; one that was hidden and is shown sets +0x70's bit 1.
    void setVisible(nw::lyt::Pane* pane, bool visible);

    nw::lyt::GameLayout* layout = nullptr;   // +0x00: null when there was no room
    LayoutHolder* parent = nullptr;          // +0x04: the holder its layout hangs under
    uint32_t animCount = 0;                  // +0x08
    LayoutAnim* anims = nullptr;             // +0x0C
    uint32_t m10 = 0;                        // +0x10
    nw::lyt::ListLink m14;                   // +0x14: a list, empty
    uint32_t m1C = 0;                        // +0x1C: its count
    uint32_t m20 = 0;                        // +0x20: -1, then 0
    sead::FixedSafeString<0x40> name;        // +0x24 (vtable 0x006F5C98)
    // +0x70: 1 a playing animation moved its panes, 2 its matrices are to be made again, 4 it is waiting for that, 8 its
    // parents' are too
    uint8_t flags = 0;
};

// 0x0016739C (both nodes' slot +0x38): a holder from the current heap kept at +0x1C, then loaded (0x001673D0) with
// `name` and `searcher`. FIX (A): with no room, the original loads it through null.
LayoutHolder* loadNodeLayout(UiNode232540& node, const sead::SafeString& name, nw::lyt::TextSearcher* searcher);

// The HOME button's node (0x74 bytes; 0x004388EC, vtable 0x006F137C, its disposer's 0x006F13D0): Cm_HomeBtnB and its
// animation InOut.
struct HomeButtonNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x74;
    explicit HomeButtonNode(uint32_t address3ds);
    void startShown() override;   // 0x004388C4: hidden again
};

// The loading icon's node (0x80 bytes; 0x0044578C, vtable 0x006F19E8, its disposer's 0x006F1A3C): Mn_LoadIconT and its
// animations Loop, In and Out.
struct LoadIconNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x80;
    explicit LoadIconNode(uint32_t address3ds);

    void startIn() override;   // 0x00445754
    void hide() override;      // 0x00445774

    LayoutPlay turning;                      // +0x74: Loop
};

// The title's black and its copyright line, Mn_TitleT (0x8C bytes; 0x00487038, vtable 0x006F4070, its disposer's
// 0x006F40C4): In and Out of the black's group and of the copyright's. Coming in it only holds the black's Out at its end.
struct UiNode6F4070 : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x8C;
    using UiNode4B9A10::UiNode4B9A10;
    explicit UiNode6F4070(uint32_t address3ds);
    void startIn() override;   // 0x00487030

    LayoutPlay held;                         // +0x74
    LayoutPlay m80;                          // +0x80: started as the title waits
};

// The title's backdrop and its "press a button" line, Mn_TitleB (0x8C bytes; 0x00486EE8, vtable 0x006F400C, its
// disposer's 0x006F4060): it comes in held at the start of In, which the scene then plays with Wait; its Out is never played.
struct UiNode6F400C : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x8C;
    using UiNode4B9A10::UiNode4B9A10;
    explicit UiNode6F400C(uint32_t address3ds);

    LayoutPlay m74;                          // +0x74
    LayoutPlay m80;                          // +0x80
};

// The title logo's node, Mn_TitleLogoT (0x88 bytes; 0x00489264, vtable 0x006F4328, its disposer's 0x006F437C): InTitle,
// then held at the end of that, then its flash (InTriForce) with a sound; Out. Its pane N_JP_00 is hidden.
struct TitleLogoNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x88;
    using UiNode4B9A10::UiNode4B9A10;
    explicit TitleLogoNode(uint32_t address3ds);
    void startIn() override;   // 0x00489230
    void shown() override;     // 0x00489174
    void hide() override;      // 0x00489248

    LayoutPlay flash;                        // +0x74
    uint32_t stage = 0;                      // +0x80: 0 coming in, 1 to be held, 2 to flash, 3 flashed
    uint8_t m84 = 0;                         // +0x84
};

// A fader's loading icon's node (0x8C bytes; 0x0043BDF4, vtable 0x006F162C, its disposer's 0x006F1680): Cm_LoadIconT,
// its animations Loop, In and Out, and the panes of its three pictures, the third alone shown.
struct FaderLoadIconNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x8C;
    explicit FaderLoadIconNode(uint32_t address3ds);
    void startIn() override;   // 0x0043BC1C
    void hide() override;      // 0x0043BDAC
    enum Picture : int32_t { kFront, kBack, kFrontBack };
    void show(int32_t picture);   // 0x0043BD0C (place_request.cpp): that picture alone; any other number is kFrontBack

    LayoutPlay turning;                      // +0x74: Loop
    nw::lyt::Pane* front = nullptr;          // +0x80: N_Omote_00
    nw::lyt::Pane* back = nullptr;           // +0x84: N_Ura_00
    nw::lyt::Pane* frontBack = nullptr;      // +0x88: N_OmoteUra_00
};

// The circle wipe's node (0x98 bytes; 0x00462CB0, vtable 0x006F24C8, its disposer's 0x006F251C): Cm_Wipe, its
// animations In and Out, and its picture P_Wipe_00.
struct WipeNode : UiNode4B9A10 {
    static constexpr uint32_t k3dsSize = 0x98;
    explicit WipeNode(uint32_t address3ds);
    void draw(UiTextDrawer& drawer, Object70B800Matrices& info) override;   // 0x00462B00: its center given to its picture first
    void startIn() override;      // 0x004626DC
    bool inEnded() override;      // 0x00462590
    void startShown() override;   // 0x004626B4
    void shown() override;        // 0x00462548
    void startOut() override;     // 0x004628B0
    bool outEnded() override;     // 0x00462800

    // 0x00462AA0: brought in from hidden, unless it is in or on its way (told to come in, or shown and to stay so); each part as
    // long as its animation takes.
    void bringIn();
    // 0x00462A34: sent out, as if it had been shown, unless it is gone or told to go; likewise.
    void sendOut();
    void centerOnLink();   // 0x00462924: the circle's center where Link is on the screen, held within it; nothing with no Link
    void center();         // 0x00462760: the circle back in the middle, and its picture's texture not moved

    float centerX = 0.0f, centerY = 0.0f, depth = 0.0f;   // +0x74: -1 to 1 across the screen and up it
    uint8_t onLink = 0;         // +0x80: the center is where Link was seen, not the middle
    uint8_t follow = 0;         // +0x81: the circle stays on Link as he moves
    uint8_t byPlace = 1;        // +0x82: Link's own place (+0x1C), or else a joint's of his model
    // How many frames it comes in, stays and goes out in, each below 0 for as long as the animation takes, and how many it has
    // been at it. Not written by the constructor.
    float inFrames = 0.0f, shownFrames = 0.0f, outFrames = 0.0f;   // +0x84
    uint32_t frame = 0;         // +0x90
    nw::lyt::Picture* wipe = nullptr;           // +0x94: null when the pane named is no picture
};

// 0x004B9958: `node` put in the singleton's list of nodes (0x0012ED04), its +0x68 set to `order`.
void registerNode(UiNode4B9A10* node, uint32_t order);

}  // namespace albw

#endif
