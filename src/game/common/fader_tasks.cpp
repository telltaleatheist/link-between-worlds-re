// The start-up's fader tasks (fader_tasks.h), decompiled by hand.
#include "game/common/fader_tasks.h"

#include <new>

#include "game/common/fader_set.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/graphics/primitive_renderer.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"

namespace albw {

// 0x0048E128
void FaderTaskBase::setSteps(int32_t out, int32_t wait, int32_t in) {
    m1D8 = out;
    m1DC = out + wait;
    m1E0 = out + wait + in;
}

namespace {

sead::Task::MakeArg const& makeOf(const sead::TaskFactoryArg& a) { return *a.make; }

// The factories' shared body (0x00688420 and its like): the task's 3DS size from the heap the make argument names, at
// alignment 4 (0x0010CF28), then its constructor; null with no room.
template <class T>
void* makeTask(void* arg) {
    const auto* a = static_cast<const sead::TaskFactoryArg*>(arg);
    void* block = sead::allocFromHeap(T::k3dsSize, a->make->heapForIndex(), 4, sizeof(T));
    return block ? new (block) T(*a, sead::Heap::address3ds(block)) : nullptr;
}

// A fader's interface node, from the current heap (0x0010BAB4); null with no room.
template <class T>
T* makeNode() {
    void* const block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return block ? new (block) T(sead::Heap::address3ds(block)) : nullptr;
}

}  // namespace

// 0x0037AD48; the name's text is at 0x0037AD90.
TaskCircleWipe::TaskCircleWipe(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "TaskCircleWipe", address3ds, arg.parameter) {}

// 0x006882B8 to 0x006882E8; the name's text is at 0x006882F4.
FaderNone::FaderNone(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "FaderNone", address3ds, arg.parameter) {}

// 0x0034B60C; the name's text is at 0x0034B65C.
BootLoadFader::BootLoadFader(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "BootLoadFader", address3ds, arg.parameter) {}

// 0x003C21F4
SimpleFader::SimpleFader(const sead::TaskFactoryArg& arg, const char* name_, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, name_, address3ds, arg.parameter) {}

// 0x006886B8 to 0x006886E0; the name's text is at 0x006886E8.
SimpleWhite::SimpleWhite(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : SimpleFader(arg, "SimpleWhite", address3ds) {
    color[0] = color[1] = color[2] = 0.9f;   // 0x3F666666
    color[3] = 1.0f;
}

// 0x003AF0E4, 0x003C49EC, 0x003C209C and 0x00429DF4; the name's text is at 0x006A48B8. FIX (A): two of them clear
// the capture's +0x94 even when there was no room for it, a write through null.
MosaicFader::MosaicFader(const sead::TaskFactoryArg& arg, Kind kind_, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "MosaicFader", address3ds, arg.parameter), kind(kind_) {
    if (void* block = sead::allocFromCurrentHeap(MosaicCapture::k3dsSize, sizeof(MosaicCapture)))   // 0x0010BAB4
        capture = new (block) MosaicCapture();   // 0x00231EE4, then the class's own fields
    if (kind == kAD94 || kind == kB0CC) {
        if (!capture)
            originalFaults(kind == kAD94 ? 0x003C4A7C : 0x00429E88, "no mosaic capture: its +0x94 cleared at null");
        capture->m94 = 0;
    }
}

// 0x003BC2F0
CaptureFader::CaptureFader(const sead::TaskFactoryArg& arg, const sead::SafeString& name_, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, name_.cstr(), address3ds, arg.parameter) {
    if (void* block = sead::allocFromCurrentHeap(ScreenCapture::k3dsSize, sizeof(ScreenCapture)))   // 0x0010BAB4
        capture = new (block) ScreenCapture();   // 0x00231EE4
}

// 0x00688564 to 0x0068857C; the name's text is at 0x00688588.
CapFaderUraOmote::CapFaderUraOmote(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : CaptureFader(arg, sead::SafeString("CapFader_UraOmote"), address3ds) {}

// 0x003BC894; the name's text is at 0x003BC8D4.
LoadingFaderBattleOut::LoadingFaderBattleOut(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : CaptureFader(arg, sead::SafeString("LoadingFaderBattleOut"), address3ds) {}

namespace {

const char* const kLoadingStates[6] = {"cState_MatAnim", "cState_Wait",     "cState_TopIn",
                                       "cState_InfoIn",  "cState_Out",      "cState_WipeOpen"};

struct LoadingRow {
    StateMgr<LoadingFader>::Func enter, execute;
};
// The table at 0x006A4AF4 (no exit handlers).
const LoadingRow kLoadingRows[6] = {
    {nullptr, &LoadingFader::executeMatAnim},
    {nullptr, &LoadingFader::executeWait},
    {&LoadingFader::enterTopIn, &LoadingFader::executeTopIn},
    {&LoadingFader::enterInfoIn, &LoadingFader::executeInfoIn},
    {&LoadingFader::enterOut, &LoadingFader::executeOut},
    {&LoadingFader::enterWipeOpen, &LoadingFader::executeWipeOpen},
};

}  // namespace

// 0x003AA5D0; the name's text is at 0x003AA90C.
LoadingFader::LoadingFader(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : CaptureFader(arg, sead::SafeString("LoadingFader"), address3ds) {
    state.owner = this;
    state.allocTables(6, nullptr, nullptr, 0x003AA664, 0x003AA6CC);   // 0x0010BA78
    state.allocNames(6);   // 0x0010CEE0 with the array's cookie, 0x0010BDF0 for each
    for (int32_t i = 0; i < 6; ++i) {
        state.setStateName(i, sead::SafeString(kLoadingStates[i]), 0x0010BEE4);   // 0x0010BEC4
        state.enter[i] = kLoadingRows[i].enter;
        state.execute[i] = kLoadingRows[i].execute;
        state.exit[i] = nullptr;
    }
}

void LoadingFader::executeMatAnim() { notPorted(0x003AA098); }
void LoadingFader::executeWait() { notPorted(0x003AA594); }
void LoadingFader::enterTopIn() { notPorted(0x003AA104); }
void LoadingFader::executeTopIn() { notPorted(0x003A9FB0); }
void LoadingFader::enterInfoIn() { notPorted(0x003AA130); }
void LoadingFader::executeInfoIn() { notPorted(0x003A9FF8); }
void LoadingFader::enterOut() { notPorted(0x003AA080); }
void LoadingFader::executeOut() { notPorted(0x003AA540); }
void LoadingFader::enterWipeOpen() { notPorted(0x003AA2D4); }
void LoadingFader::executeWipeOpen() {}   // 0x003AA100: bx lr

// 0x003BCA74; the name's text is at 0x003BCAEC.
TaskCircleWipeLayout::TaskCircleWipeLayout(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "TaskCircleWipe", address3ds, arg.parameter) {
    layout = makeNode<WipeNode>();   // 0x00462CB0
    registerNode(layout, 8);         // 0x004B9958
}

// 0x003A0528; the name's text is at 0x003A05A4.
LoadingFaderLayout::LoadingFaderLayout(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "LoadingFader", address3ds, arg.parameter) {
    layout = makeNode<FaderLoadIconNode>();   // 0x0043BDF4
    registerNode(layout, 8);                  // 0x004B9958
}

// 0x00323C94; the name's text is at 0x00323D24.
LoadingFaderSteps::LoadingFaderSteps(const sead::TaskFactoryArg& arg, uint32_t address3ds)
    : FaderTaskBase(makeOf(arg), arg.mgr, "LoadingFader", address3ds, arg.parameter) {
    layout = makeNode<FaderLoadIconNode>();   // 0x0043BDF4
    registerNode(layout, 8);                  // 0x004B9958
}

void* createTask006883B0(void* arg) { return makeTask<LoadingFaderSteps>(arg); }
void* createTask00688420(void* arg) { return makeTask<TaskCircleWipe>(arg); }
void* createTask006885D8(void* arg) { return makeTask<TaskCircleWipeLayout>(arg); }
void* createTask00688490(void* arg) { return makeTask<LoadingFaderLayout>(arg); }
void* createTask006884C8(void* arg) { return makeTask<LoadingFader>(arg); }

namespace {
struct SimpleBlack : SimpleFader {
    SimpleBlack(const sead::TaskFactoryArg& arg, uint32_t address3ds) : SimpleFader(arg, "SimpleBlack", address3ds) {}
};
template <MosaicFader::Kind K>
struct MosaicOf : MosaicFader {
    MosaicOf(const sead::TaskFactoryArg& arg, uint32_t address3ds) : MosaicFader(arg, K, address3ds) {}
};
}  // namespace

void* createTask00688648(void* arg) { return makeTask<SimpleBlack>(arg); }   // the name's text is at 0x00688684
void* createTask00688690(void* arg) { return makeTask<SimpleWhite>(arg); }
void* createTask00688500(void* arg) { return makeTask<MosaicOf<MosaicFader::k904C>>(arg); }
void* createTask00688700(void* arg) { return makeTask<MosaicOf<MosaicFader::kAD94>>(arg); }
void* createTask00688610(void* arg) { return makeTask<MosaicOf<MosaicFader::kAA90>>(arg); }
void* createTask00688738(void* arg) { return makeTask<MosaicOf<MosaicFader::kB0CC>>(arg); }
void* createTask00688538(void* arg) { return makeTask<CapFaderUraOmote>(arg); }
void* createTask0068828C(void* arg) { return makeTask<FaderNone>(arg); }
void* createTask006885A0(void* arg) { return makeTask<LoadingFaderBattleOut>(arg); }
void* createTask006883E8(void* arg) { return makeTask<BootLoadFader>(arg); }

// 0x0012C6C4. FIX (A): a fader there was no room to make an icon for reads it through null.
void LoadingFaderSteps::onStep(const int32_t& step) {
    if (step != 0 && step != 3)
        return;
    if (!layout)
        originalFaults(step == 0 ? 0x0012C700 : 0x0012C6DC, "a loading fader with no icon");
    if (step == 3) {
        if (layout->state == UiNode::kHidden && layout->next == UiNode::kHidden)
            layout->next = UiNode::kIn;
    } else if (layout->state == UiNode::kShown && layout->next == UiNode::kShown) {
        layout->leave();   // 0x0012C718
    }
}

// 0x0034B4F0
void BootLoadFader::onStep(const int32_t& step) {
    if (step == 0)
        Object70B800::dropLoadIcon(Object70B800::sInstance);
}

// 0x0034B58C: once the next task is there, the wait goes on until the start-up's icon has come in and gone again.
void BootLoadFader::onCount() {
    if (m1E9 != 2 || !m1E8 || m1DC > m1D4)
        return;
    const Object70B800* const ui = Object70B800::sInstance;
    if (Object70B800::loadIconShown(ui)) {
        Object70B800::dismissLoadIcon(ui);
        m1D4 = int32_t(uint32_t(m1DC) - 1);
    }
    if (!Object70B800::loadIconHidden(ui))
        m1D4 = int32_t(uint32_t(m1DC) - 1);
}

sead::Heap* MosaicCapture::make(uint8_t, uint8_t, bool) { notPorted(0x002FE1B4); }
void MosaicCapture::enterSleep() { notPorted(0x002FE3D0); }
void MosaicCapture::enterReady() { notPorted(0x002FE2DC); }
void MosaicCapture::executeReady() { notPorted(0x002FE0A4); }
void MosaicFader::onCount() { notPorted(0x003AF0BC); }
void MosaicFader::onStep(const int32_t&) {
    switch (kind) {
    case k904C: notPorted(0x003AEEB4);
    case kAD94: notPorted(0x003C4950);
    case kAA90: notPorted(0x003C1FC4);
    case kB0CC: notPorted(0x00429D40);
    }
}
void MosaicFader::frameEnded() { notPorted(0x002FE724); }
void CaptureFader::frameEnded() { notPorted(0x00323A64); }
void CaptureFader::onCount() { notPorted(0x003BC2A8); }
void CaptureFader::onStep(const int32_t&) { notPorted(0x003BBBD4); }

void TaskCircleWipe::drawCover(const ScreenDraw&) { notPorted(0x0037A9E8); }
void BootLoadFader::drawCover(const ScreenDraw&) { notPorted(0x0034B520); }
void SimpleFader::drawCover(const ScreenDraw&) { notPorted(0x003C2184); }
void MosaicFader::drawCover(const ScreenDraw&) { notPorted(0x003AEF7C); }
void CaptureFader::drawCover(const ScreenDraw&) { notPorted(0x003BC218); }
void LoadingFaderBattleOut::drawCover(const ScreenDraw&) { notPorted(0x003BC77C); }
void LoadingFader::drawCover(const ScreenDraw&) { notPorted(0x003AA330); }
void TaskCircleWipeLayout::drawCover(const ScreenDraw&) { notPorted(0x003BC9B4); }
void LoadingFaderLayout::drawCover(const ScreenDraw&) { notPorted(0x003A0464); }

// 0x00323BFC
void LoadingFaderSteps::drawCover(const ScreenDraw& arg) {
    renderState.writeCommands();   // 0x0057EAC0
    const float twice = m1E4 * 2.0f;
    const float color[4] = {0.0f, 0.0f, 0.0f, albw_fcmp_hs(twice, 1.0f) ? 1.0f : twice};
    // 0x00539418: one quad over the viewport
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;   // 0x00715190
    sead::PrimitiveRenderer::begin(r);
    r->drawQuad(sead::PrimitiveRenderer::quadOver(*arg.viewport, color));
    sead::PrimitiveRenderer::end(r);
    if (arg.screen != 2) {
        if (!Object70B800::sInstance)   // FIX (A)
            originalFaults(0x001150C0, "no game UI to draw the loading icon");
        Object70B800::sInstance->drawNode(layout);
    }
}

}  // namespace albw
