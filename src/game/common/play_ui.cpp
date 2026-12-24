// The owner of the game's windows and what of its lasting windows is ported (play_ui.h; docs/game-menus.md, "The owner of
// the windows"). FIX (A), at each originalFaults: the original goes through null there (docs/fixes.md).
#include "game/common/play_ui.h"

#include <cstring>
#include <new>

#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b850.h"
#include "game/common/object_0070b898.h"
#include "game/common/play_screen.h"
#include "game/sead/exp_heap.h"
#include "game/sead/frame_heap.h"
#include "game/sead/heap.h"

namespace albw {

PlayUiParts gPlayUiParts = {
    [](void*, uint8_t*) -> Object007142C8::Part80* { notPorted(0x0043E278); },
    [](void*) -> UiNode4B9A10* { notPorted(0x00442EAC); },
    [](void*) -> Object007142C8::GameOver* { notPorted(0x0046C0FC); },
    [](void*) -> UiNode4B9A10* { notPorted(0x00462CB0); },
    [](RupeeCount&) { notPorted(0x004B92E4); },
    [](void* block, uint32_t address3ds) { return new (block) CommonText(address3ds); },
};

namespace {

constexpr int16_t kInOut = 0;
constexpr uint32_t kBuriedBits = 0x107, kDimBits = 0x238, kOnceBits = 0x24;

bool up(const UiNode& n) { return n.state != UiNode::kHidden || n.next != UiNode::kHidden; }

// Shown and staying so, or coming in with that asked for.
bool there(const UiNode& n) { return n.state == UiNode::kIn || (n.state == UiNode::kShown && n.next == UiNode::kShown); }

void setPlay(LayoutPlay& play, LayoutHolder* holder, LayoutPlay::Mode mode) {
    play.layout = holder;
    play.index = kInOut;
    play.mode = mode;
}

// What the two dimming screens' constructors share: InOut, played forward in and backward out.
void buildDimmer(UiNode4B9A10& node, const char* layout) {
    LayoutHolder* const holder = loadNodeLayout(node, sead::SafeString(layout), nullptr);   // slot +0x38
    holder->allocAnims(1);
    holder->bindAnim(0, sead::SafeString("InOut"), nullptr);
    setPlay(node.in, holder, LayoutPlay::Forward);
    setPlay(node.out, holder, LayoutPlay::Backward);
}

Object70B850& menus(uint32_t at) {
    if (!Object70B850::sInstance)
        originalFaults(at, "no open menus at 0x0070B850: read through null");
    return *Object70B850::sInstance;
}

// A block of the current heap (0x0010BAB4) for a `T`, or nothing.
template <class T>
T* make() {
    void* const block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return block ? new (block) T(sead::Heap::address3ds(block)) : nullptr;
}

// The same for a window that is not ported: `ctor` given the block. Ours takes room for a node besides.
template <class Ctor>
auto makeNotPorted(uint32_t size3ds, const Ctor& ctor) -> decltype(ctor(static_cast<void*>(nullptr))) {
    void* const block = sead::allocFromCurrentHeap(size3ds, sizeof(UiNode4B9A10) + size3ds);
    return block ? ctor(block) : nullptr;
}

}  // namespace

// --- the two dimming screens ---

// 0x0043B4F0
DimScreen::DimScreen(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    buildDimmer(*this, "Cm_ScreenB");
    m0F = 0x40;
    m18 |= 0x40;
}

// 0x0043B484
void DimScreen::startIn() {
    UiNode1B6E04::startIn();   // 0x001B6C04
    if (inMenus)
        menus(0x00166570).push(this);
}

// 0x0043B4B8
void DimScreen::startOut() {
    UiNode1B6E04::startOut();   // 0x001B6D40
    if (!inMenus)
        return;
    menus(0x00166628).remove(this);
    inMenus = 0;
}

// 0x00486E28
DimScreenB::DimScreenB(uint32_t address3ds) : UiNode4B9A10(3, address3ds) {
    buildDimmer(*this, "Cm_ScreenB");
    m0F = 0x11;
    m18 |= 0x40;
}

// 0x00486DDC
void DimScreenB::startIn() {
    UiNode1B6E04::startIn();   // 0x001B6C04
    menus(0x00166570).push(this);
}

// 0x00486E00
void DimScreenB::hide() {
    menus(0x00166628).remove(this);
    UiNode1B6E04::hide();   // 0x001B6DE0
}

// --- the mini-games' common words ---

// 0x0044F34C
CommonText::CommonText(uint32_t address3ds) : UiNode4B9A10(0, address3ds) {
    LayoutHolder* const holder = loadNodeLayout(*this, sead::SafeString("Gm_MGCommonText"), nullptr);   // slot +0x38
    holder->allocAnims(1);
    holder->bindAnim(0, sead::SafeString("InOut"), nullptr);
    setPlay(in, holder, LayoutPlay::Forward);
    in.holdAtStart();   // 0x002313DC
    static const char* const kNames[kWords] = {"N_Start_00", "N_TimeUp_00", "N_Finish_00", "N_PlayBall", "N_Failure_00"};
    for (int32_t i = 0; i < kWords; ++i) {
        words[i] = holder->findPane(sead::SafeString(kNames[i]));   // 0x005229AC
        holder->setVisible(words[i], false);
    }
    registerNode(this, 2);   // 0x004B9958
}

// 0x0044F2B8
void CommonText::shown() { leave(); }   // 0x0012C718

// 0x0044F2BC
void CommonText::show(int32_t word) {
    if (up(*this))
        return;
    for (int32_t i = 0; i < kWords; ++i)
        if (words[i])
            m1C->setVisible(words[i], i == word);
    next = UiNode::kIn;
}

// --- the rupee count ---

// 0x001E38D4
RupeeCount::RupeeCount() {
    void* const block = sead::allocFromCurrentHeap(kNode3dsSize, sizeof(UiNode4B9A10));
    node = block ? new (block) UiNode4B9A10(0, sead::Heap::address3ds(block)) : nullptr;   // 0x004B9A10
    if (!node)
        originalFaults(0x001E39AC, "no room for the rupee count's node: its layout loaded through null");
    LayoutHolder* const holder = loadNodeLayout(*node, sead::SafeString("Gm_RupeeT"), nullptr);   // slot +0x38
    static const char* const kAnims[4] = {"In", "Out", "InItemSelect", "OutItemSelect"};
    holder->allocAnims(4);
    for (int32_t i = 0; i < 4; ++i)
        holder->bindAnim(i, sead::SafeString(kAnims[i]), nullptr);   // 0x00166C20
    registerNode(node, 2);                                          // 0x004B9958

    machine.owner = this;
    machine.allocTables(kStates, nullptr, nullptr, 0x001E3AA0, 0x001E3AE4);
    machine.allocNames(kStates);
    // The other two states' handlers (0x001E3338, 0x001E3270, 0x001E3688, 0x001E3304) are not ported.
    machine.setStateName(kIdle, sead::SafeString("cState_Idle"), 0x001E3B94);
    machine.enter[kIdle] = &RupeeCount::enterIdle;
    machine.execute[kIdle] = &RupeeCount::stepIdle;
    machine.setStateName(kItemIn, sead::SafeString("cState_ItemIn"), 0x001E3C9C);
    machine.enter[kItemIn] = &RupeeCount::enterItemIn;
    machine.execute[kItemIn] = &RupeeCount::stepItemIn;
    machine.setStateName(kItemOut, sead::SafeString("cState_ItemOut"), 0x001E3D70);
    machine.enter[kItemOut] = &RupeeCount::enterItemOut;
    machine.execute[kItemOut] = &RupeeCount::stepItemOut;
    machine.changeState(kIdle);   // 0x0065CD54

    static const char* const kPanes[4] = {"N_KimoB_00", "N_KimoY_00", "N_KimoP_00", "N_GameCoin_00"};
    for (const char* const name : kPanes)
        holder->setVisible(holder->findPane(sead::SafeString(name)), false);
}

void RupeeCount::enterItemIn() { notPorted(0x001E3338); }
void RupeeCount::stepItemIn() { notPorted(0x001E3270); }
void RupeeCount::enterItemOut() { notPorted(0x001E3688); }
void RupeeCount::stepItemOut() { notPorted(0x001E3304); }

// 0x00231444, which runs on into the animation's stop
void RupeeCount::enterIdle() { play.stop(); }   // 0x00231448

// 0x001E3704
void RupeeCount::step() {
    if (flags & kOff)
        return;
    machine.executeState(0x001E3758);
    if (showing.array.ptrNum != 0) {
        const auto first = [this](uint32_t at) {
            UiNode* const n = static_cast<RupeeRow*>(showing.ptrs[0]);
            if (!n)
                originalFaults(at, "no part first in the rupee count's row: read through null");
            return n;
        };
        if (!up(*first(0x001E37A0))) {
            void* row = nullptr;
            if (showing.array.ptrNum > 0) {
                row = showing.ptrs[0];
                showing.array.erase(0, 1);
            }
            if (idle.array.ptrNum < idle.array.ptrNumMax)
                idle.ptrs[idle.array.ptrNum++] = row;
            if (showing.array.ptrNum != 0)
                first(0x001E381C)->next = UiNode::kIn;
        }
    }
    int32_t n = idle.array.ptrNum;
    for (int32_t i = 0; i < n;) {
        RupeeRow* const row = static_cast<RupeeRow*>(idle.ptrs[i]);
        if (!row)
            originalFaults(0x001E3838, "no part among the rupee count's: read through null");
        if (!row->wanted()) {
            ++i;
            continue;
        }
        if (showing.array.ptrNum == 0)
            row->next = UiNode::kIn;
        if (showing.array.ptrNum < showing.array.ptrNumMax)
            showing.ptrs[showing.array.ptrNum++] = row;
        idle.array.erase(i, 1);   // 0x0048C320
        --n;
    }
    if ((flags & kStays) || showing.array.ptrNum != 0)
        node->m18 &= ~4u;
    else
        node->m18 |= 4u;
}

// 0x001E3294
void RupeeCount::tellKind() {
    flags = 0;
    if (!Object00709DF8::sInstance)
        originalFaults(0x001E32B0, "no object at 0x00709DF8: its room's kind is read through null");
    const int32_t kind = Object00709DF8::sInstance->room.kind;
    if (kind == 7 || kind == 0x25)
        flags = kOff;
    for (int32_t i = 0; i < idle.array.ptrNum; ++i) {
        RupeeRow* const row = static_cast<RupeeRow*>(idle.ptrs[i]);
        if (!row)
            originalFaults(0x001E32E4, "no part among the rupee count's: read through null");
        row->tellKind();
    }
}

// --- the owner ---

// 0x0051AA64
void Object007142C8::createInstance(sead::Heap* heap) {
    if (sInstance)
        return;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object007142C8));   // 0x0010CEE0
    if (!block)
        originalFaults(0x0010DA88, "no room for the windows' owner: its disposer built at address 4");
    Object007142C8* const made = new (block) Object007142C8(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &made->singletonDisposer;
    sInstance = made;
}

// 0x005191F4
void Object007142C8::makeWindows() {
    void* const duel = sead::allocFromCurrentHeap(DuelHolder::k3dsSize, sizeof(DuelHolder));
    m12C = duel ? new (duel) DuelHolder(sead::Heap::address3ds(duel)) : nullptr;   // 0x0014D78C
    if (!EngineSingleton::sInstance)
        originalFaults(0x00519220, "no engine singleton: its +0x25 is read through null");
    if (EngineSingleton::sInstance->m25 != 0)
        return;
    if (!Object70B898::sInstance)
        originalFaults(0x00503CC4, "no layout archives at 0x0070B898: read through null");
    Object70B898::sInstance->loadArchive(8, nullptr);   // 0x00503CA4
    sead::Heap* const parent = sead::HeapMgr::getCurrentHeap();
    sead::FrameHeap* const frame = sead::FrameHeap::create(0, "UIMgrGame", parent, 1, false);   // 0x004A107C
    sead::Heap* const before = frame ? sead::HeapMgr::setCurrentHeap_(frame) : nullptr;

    slot1.heap = sead::ExpHeap::create(0x11800, "UIMgrGameMsgShare", nullptr, 1, false);   // 0x0010B954
    slot1.table = &table1;

    m80 = makeNotPorted(0x1A0, [this](void* at) { return gPlayUiParts.makeBasePage(at, m136); });
    registerNode(m80 ? m80->node : nullptr, 4);   // 0x004B9958
    dimScreen = make<DimScreen>();
    registerNode(dimScreen, 4);
    dimScreenB = make<DimScreenB>();
    registerNode(dimScreenB, 0x10);
    playScreen = make<PlayScreen>();   // 0x00440404
    registerNode(playScreen, 2);
    pause = makeNotPorted(0xCC, gPlayUiParts.makePause);
    registerNode(pause, 8);
    gameOver = makeNotPorted(0xD0, gPlayUiParts.makeGameOver);
    registerNode(gameOver ? gameOver->node : nullptr, 2);
    wipe = makeNotPorted(0x98, gPlayUiParts.makeWipe);
    registerNode(wipe, 8);
    void* const count = sead::allocFromCurrentHeap(RupeeCount::k3dsSize, sizeof(RupeeCount));
    rupeeCount = count ? new (count) RupeeCount : nullptr;
    if (!rupeeCount)
        originalFaults(0x004B92EC, "no room for the rupee count: its node is read through null");
    gPlayUiParts.makeRupeeRows(*rupeeCount);
    void* const text = sead::allocFromCurrentHeap(CommonText::k3dsSize, sizeof(CommonText));
    m110 = text ? gPlayUiParts.makeCommonText(text, sead::Heap::address3ds(text)) : nullptr;   // 0x0044F34C
    if (!frame)
        originalFaults(0x0051940C, "no heap for the windows: adjusted through null");
    frame->adjust();
    sead::HeapMgr::setCurrentHeap_(before);
}

// 0x0051C3C8
void Object007142C8::step() {
    EngineSingleton* const engine = EngineSingleton::sInstance;
    if (!engine)
        originalFaults(0x0051C3D8, "no engine singleton: its +0x25 is read through null");
    if (engine->m25 != 0)
        return;
    if (!rupeeCount)
        originalFaults(0x001E3710, "no rupee count: read through null");
    rupeeCount->step();

    if (!playScreen)
        originalFaults(0x0051C3F4, "no play screen: read through null");
    if (there(*playScreen) && hidesPlayScreen())
        playScreen->leave();   // 0x0012C718
    else if (!up(*playScreen) && !hidesPlayScreen())
        playScreen->next = UiNode::kIn;

    if (!dimScreen)
        originalFaults(0x0051C470, "no dimming screen: read through null");
    if (!up(*dimScreen) && !m118 && (m33E & kDimBits))
        dimScreen->next = UiNode::kIn;
    else if (there(*dimScreen) && (m118 || !(m33E & kDimBits)))
        dimScreen->leave();
    m33E &= uint16_t(~kOnceBits);
    engine->setM18B(!slot2.window || !up(*slot2.window));   // 0x0014A980
}

// 0x0058DDB0
bool Object007142C8::hidesPlayScreen() const {
    if (m33E & kBuriedBits)
        return true;
    if (slot1.window && up(*slot1.window) && slot1.window->m88 != 2)
        return true;
    if (object00709DF8Is8Or26())   // 0x004B083C
        return true;
    if (!gameOver)
        originalFaults(0x0058DE0C, "no Game over: read through null");
    if (gameOver->mC5)
        return true;
    if (!m12C)
        originalFaults(0x0058DE1C, "no duel's holder: read through null");
    if (m12C->window && up(*m12C->window))
        return true;
    if (m114)
        return true;
    const Object0070D858* const race = Object0070D858::sInstance;
    if (!race)
        originalFaults(0x0058DE50, "no object at 0x0070D858: the race on is read through null");
    if (race->m70 == 5)
        return static_cast<int8_t>(race->m2E2) <= static_cast<int8_t>(race->m2E3);
    return race->m70 == 0;
}

}  // namespace albw
