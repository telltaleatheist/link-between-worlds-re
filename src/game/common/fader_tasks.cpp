// The start-up's fader tasks (fader_tasks.h), decompiled by hand.
#include "game/common/fader_tasks.h"

#include <new>

#include "game/common/fader_set.h"
#include "game/common/layout_holder.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/graphics/primitive_renderer.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_singleton.h"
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

void LoadingFaderBattleOut::drawCover(const ScreenDraw&) { notPorted(0x003BC77C); }

namespace {

// 0x00539418: one quad of `color` over all of the viewport.
void coverWith(const display::Viewport& viewport, const float color[4]) {
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;   // 0x00715190
    sead::PrimitiveRenderer::begin(r);
    r->drawQuad(sead::PrimitiveRenderer::quadOver(viewport, color));
    sead::PrimitiveRenderer::end(r);
}

// How opaque a cover is: twice as far as the fade is, 1 from the middle on, and for a NaN.
float twiceAsFar(float amount) {
    const float twice = amount * 2.0f;
    return albw_fcmp_hs(twice, 1.0f) ? 1.0f : twice;
}

void coverBlack(const display::Viewport& viewport, float alpha) {
    const float color[4] = {0.0f, 0.0f, 0.0f, alpha};
    coverWith(viewport, color);
}

void coverPale(const display::Viewport& viewport, float alpha) {
    const float color[4] = {0.9f, 0.91f, 0.9f, alpha};   // 0x3F666666, 0x3F68F5C3
    coverWith(viewport, color);
}

// Whether a fader's picture of the screen is there to be drawn (the capture's state 2).
bool pictureReady(const ScreenCapture* capture, uint32_t reader) {
    if (!capture)   // FIX (A)
        originalFaults(reader, "a fader with no screen capture: its state read through null");
    return capture->state.current == 2;
}

}  // namespace

// 0x0034B520
void BootLoadFader::drawCover(const ScreenDraw& arg) {
    renderState.writeCommands();   // 0x0057EAC0
    coverBlack(*arg.viewport, twiceAsFar(m1E4));
}

// 0x003C2184
void SimpleFader::drawCover(const ScreenDraw& arg) {
    display::RenderStateObject().writeCommands();   // 0x00491260, 0x0057EAC0
    const float shown[4] = {color[0], color[1], color[2], twiceAsFar(m1E4)};
    coverWith(*arg.viewport, shown);
}

// 0x0037A9E8. The ball is in the world, one above where Link stands, 15 across from its middle when nothing is covered. It is
// drawn into the stencil alone; the black then goes over every pixel it did not touch. FIX (A): with no Link or no world drawn
// the original reads through null.
void TaskCircleWipe::drawCover(const ScreenDraw& arg) {
    if (albw_f32_bits(m1E4) == 0x3F800000 || arg.screen == 2)
        return coverBlack(*arg.viewport, m1E4);
    using State = display::DisplayState;
    State& d = *State::sInstance;   // 0x00715160
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;   // 0x00715190
    const float closed = twiceAsFar(m1E4);
    d.setStencilTest(true);
    d.setDepthTest(false);
    d.setDepthWrite(false);
    d.setColorWrite(false, false, false, false);
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link)
        originalFaults(0x0037AAB0, "no Link for the circle to close on: his place read through null");
    if (!link->m1C)
        originalFaults(0x0037AAB4, "Link with no place: read through null");
    const float at[3] = {link->m1C->m00, link->m1C->m04 + 1.0f, link->m1C->m08};
    d.setStencilCompare(State::kAlways, 0x80, 0x80);
    d.setStencilChange(State::kKeep, State::kReplace, State::kReplace);
    float model[12];
    mtx34_identity(model);                              // 0x0011593C
    scale_twelve_floats(reinterpret_cast<uint8_t*>(model), (1.0f - closed) * 15.0f);   // 0x00491AFC
    model[3] = at[0];
    model[7] = at[1];
    model[11] = at[2];
    r->setModel(model);
    display::RenderSingleton* const world = display::RenderSingleton::sInstance;   // 0x0070B960
    if (!world)
        originalFaults(0x0037AB44, "no render singleton: the world's projection read through null");
    sead::PrimitiveRenderer::setProjection(r, world->drawnFinishedProjection());
    if (!world->drawnCamera)
        originalFaults(0x001151EC, "no camera the world was drawn with: its view read through null");
    sead::PrimitiveRenderer::setCamera(r, *world->drawnCamera);
    const float white[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    sead::PrimitiveRenderer::begin(r);
    r->drawBall(white, white);
    sead::PrimitiveRenderer::end(r);

    d.setColorWrite(true, true, true, true);
    display::OrthoProjection projection;   // 0x004928E8: one by one
    const display::LookAtCamera camera = display::LookAtCamera::atOrigin();
    sead::PrimitiveRenderer::setProjection(r, projection);
    sead::PrimitiveRenderer::setCamera(r, camera);
    static const float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007A96F0
    r->setModel(kIdentity);
    d.setStencilCompare(State::kNotEqual, 0x80, 0x80);
    d.setStencilChange(State::kKeep, State::kKeep, State::kKeep);
    const float black[4] = {0.0f, 0.0f, 0.0f, 1.0f};
    sead::PrimitiveRenderer::Quad all;
    all.size[0] = all.size[1] = 1.0f;
    sead::PrimitiveRenderer::begin(r);
    r->drawQuad(all.setColor(black, black));
    sead::PrimitiveRenderer::end(r);
    d.setDepthTest(true);
    d.setDepthWrite(true);
    d.setStencilTest(false);
}

// 0x003AEF7C
void MosaicFader::drawCover(const ScreenDraw& arg) {
    float alpha = twiceAsFar(m1E4);
    if (arg.screen != 2 && m1D4 != 0 && pictureReady(capture, 0x003AEFC4)) {
        alpha = 1.0f;
        const bool whole = capture->m90 != capture->m92;
        if (!whole && m1E9 == 3)
            alpha = float(capture->m91) / 8.0f;
        if (whole || m1E9 == 3 || capture->m91 != 0)
            return capture->drawOver(arg.screen == 0, alpha);   // 0x00532CC0
    }
    if (!capture)   // FIX (A)
        originalFaults(0x003AF048, "a mosaic fader with no capture: the color of its cover read through null");
    capture->m94 != 0 ? coverBlack(*arg.viewport, alpha) : coverPale(*arg.viewport, alpha);
}

// 0x003BC218
void CaptureFader::drawCover(const ScreenDraw& arg) {
    if (arg.screen == 2)
        coverBlack(*arg.viewport, twiceAsFar(m1E4));
    else if (m1D4 != 0 && pictureReady(capture, 0x003BC23C))
        notPorted(0x003BB8EC);   // its picture, on a model of its own
}

// 0x003AA330
void LoadingFader::drawCover(const ScreenDraw& arg) {
    if (m1E9 == 3 || arg.screen == 2) {
        renderState.writeCommands();   // 0x0057EAC0
        coverBlack(*arg.viewport, twiceAsFar(m1E4));
    } else if (m1D4 > 0 && pictureReady(capture, 0x003AA368)) {
        notPorted(arg.screen == 0 ? 0x00169A80 : 0x003BB8EC);   // its picture, on models that move (0x003AA37C to 0x003AA3E0)
    }
    if (state.current == WipeOpen)
        return;
    if (m1E9 == 2) {
        prepareNode.setPauseFlag(1);
        if (Object00709DF8* const world = Object00709DF8::sInstance)
            world->m66 = 1;
    }
    if (covers())   // slot +0x64
        state.executeState(0x003AA4F0);
}

// 0x003BC9B4
void TaskCircleWipeLayout::drawCover(const ScreenDraw& arg) {
    if (arg.screen == 2) {
        float alpha = m1E4 * 2.0f;
        if (alpha < 0.0f)   // a NaN stays one
            alpha = 0.0f;
        else if (alpha > 1.0f)
            alpha = 1.0f;
        coverBlack(*arg.viewport, alpha);
    } else if (layout && m1E9 == 1) {
        layout->bringIn();
    } else if (layout && m1E9 == 3) {
        layout->sendOut();
    }
}

// 0x003A0464. FIX (A): a fader there was no room to make an icon for reads it through null.
void LoadingFaderLayout::drawCover(const ScreenDraw& arg) {
    renderState.writeCommands();   // 0x0057EAC0
    coverPale(*arg.viewport, twiceAsFar(m1E4));
    const bool covered = covers();   // slot +0x64
    if (!layout)
        originalFaults(0x003A04D4, "a loading fader with no icon");
    if (covered) {
        if (layout->state == UiNode::kHidden && layout->next == UiNode::kHidden)
            layout->next = UiNode::kIn;
    } else if (layout->state == UiNode::kShown && layout->next == UiNode::kShown) {
        layout->leave();   // 0x0012C718
    }
}

// 0x00323BFC
void LoadingFaderSteps::drawCover(const ScreenDraw& arg) {
    renderState.writeCommands();   // 0x0057EAC0
    coverBlack(*arg.viewport, twiceAsFar(m1E4));
    if (arg.screen != 2) {
        if (!Object70B800::sInstance)   // FIX (A)
            originalFaults(0x001150C0, "no game UI to draw the loading icon");
        Object70B800::sInstance->drawNode(layout);
    }
}

}  // namespace albw
