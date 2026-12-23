// The fader set at 0x00712450 (fader_set.h), decompiled by hand.
#include "game/common/fader_set.h"

#include <new>

#include "crt/arm_arith.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/common/fader_tasks.h"
#include "game/graphics/display.h"
#include "game/graphics/primitive_renderer.h"
#include "game/graphics/viewport.h"
#include "game/sead/heap.h"
#include "game/sead/task.h"
#include "game/sead/task_mgr.h"

namespace albw {

FaderSet* FaderSet::sInstance;
sead::SingletonDisposer<FaderSet>* FaderSet::sSingletonDisposer_;

// 0x0014A250
FaderSet* FaderSet::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(FaderSet));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        FaderSet* s = new (block) FaderSet(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &s->singletonDisposer;
        sInstance = s;
    }
    return sInstance;
}

// 0x0014A3D8
void FaderSet::deleteSingleton_() { sInstance = nullptr; }

// 0x0014A28C to 0x0014A2E8
FaderSet::FaderSet(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds) {}

void* (*const kFaderFactories[FaderSet::kTasks])(void*) = {
    createTask006883B0, createTask00688420, createTask006885D8, createTask00688490,
    createTask006884C8, createTask00688648, createTask00688690, createTask00688500,
    createTask00688700, createTask00688610, createTask00688738, createTask00688538,
    createTask0068828C, createTask006885A0, createTask006883E8};

// 0x0014A354
// FIX (A): the original takes any index and reads past the 15 tasks.
sead::Task* FaderSet::start(int32_t i) {
    if (uint32_t(i) >= uint32_t(kTasks))
        originalFaults(0x0014A394, "a fader past the set's 15");
    for (sead::TaskBase* t : tasks) {
        if (!t)
            originalFaults(0x0014A36C, "a place of the fader set with no task: its +0x1E9 is read through null");
        if (static_cast<sead::Task*>(t)->m1E9 != 0)
            return nullptr;
    }
    if (list.count > 0)
        return nullptr;
    auto* fader = static_cast<FaderTaskBase*>(tasks[i]);
    fader->reset();
    if (!EngineSingleton::sInstance)
        originalFaults(0x0014A3B0, "no engine singleton: the framework is read through null");
    static_cast<AppFramework*>(EngineSingleton::sInstance->m1C)->m168 |= 7;
    return i == 12 ? nullptr : fader;
}

namespace {

FaderSetEntry& entryOf(sead::ListNode* node) { return *static_cast<sead::TListNode<FaderSetEntry>*>(node)->data; }

}  // namespace

// 0x0014A310
void FaderSet::endFrame() {
    for (sead::TaskBase* t : tasks) {
        if (!t)
            originalFaults(0x0014A324, "a place of the fader set with no task: its state read through null");
        auto* const fader = static_cast<FaderTaskBase*>(t);
        if (fader->m1E9 != 0)
            fader->frameEnded();
    }
}

// 0x003673F4; a frame's part is the word at 0x0036745C.
ScreenCover::ScreenCover(HeapNullOption option, uint32_t address3ds) : IDisposer(nullptr, option, address3ds) {
    m10 = 0x1E;
    m12 = 2;
    m17 = 3;
    inStep = outStep = albw_f32_from_bits(0x3D088889);   // 1/30
}

// 0x0036746C. FIX (A): with no set the original reads its list through null.
ScreenCover::~ScreenCover() {
    if (!FaderSet::sInstance)
        originalFaults(0x0036748C, "no fader set: its list read through null");
    sead::ListImpl& list = FaderSet::sInstance->list;
    if (list.indexOf(&node) >= 0)
        list.erase(&node);
}

// 0x0036720C. FIX (A): as above.
void ScreenCover::start(uint32_t in, uint32_t hold, uint32_t out, uint32_t color_, uint8_t screens, bool add) {
    m17 = screens;
    m10 = uint16_t(in);
    m12 = uint16_t(hold);
    m14 = uint16_t(out);
    if (color_ <= kGray) {
        const float shade = color_ == kBlack ? 0.0f : color_ == kWhite ? 1.0f : 0.91f;
        color[0] = color[1] = color[2] = shade;
        color[3] = 0.0f;
    }
    inStep = in == 0 ? 0.0f : 1.0f / float(in);
    outStep = out == 0 ? 0.0f : 1.0f / float(out);
    if (!add)
        return;
    if (!FaderSet::sInstance)
        originalFaults(0x003672D8, "no fader set: its list read through null");
    sead::ListImpl& list = FaderSet::sInstance->list;
    if (list.indexOf(&node) < 0)
        list.pushBack(&node);
}

// 0x00367328
bool ScreenCover::finished() {
    if (paused)
        return false;
    if (m10 != 0) {
        --m10;
        color[3] = albw_vfp_mls(1.0f, float(m10), inStep);
        if (m10 == 0)
            covered();
    } else if (m12 != 0) {
        --m12;
        color[3] = 1.0f;
    } else if (m14 != 0) {
        --m14;
        color[3] = float(m14) * outStep;
        if (m14 == 0) {
            ended();
            return true;
        }
    }
    return false;
}

// 0x00520A8C
bool FaderSet::covered(const FaderSet* set) {
    if (!set)
        originalFaults(0x00520A9C, "no fader set: its first task read through null");
    for (sead::TaskBase* t : set->tasks) {
        if (!t)
            originalFaults(0x00520AA0, "a place of the fader set with no task: its vtable read through null");
        if (static_cast<FaderTaskBase*>(t)->covers())
            return true;
    }
    if (set->list.count <= 0)
        return false;
    bool first = false, second = false;
    for (sead::ListNode* n = set->list.front(); n != set->list.end(); n = n->next) {
        const FaderSetEntry& e = entryOf(n);
        if (e.m10 != 0 || e.m12 == 0)
            continue;
        if (e.m17 & 1)
            first = true;
        if (e.m17 & 2)
            second = true;
    }
    return first && second;
}

// 0x00520B48
bool FaderSet::busy(const FaderSet* set) {
    if (!set)
        originalFaults(0x00520B50, "no fader set: its first task read through null");
    for (sead::TaskBase* t : set->tasks) {
        if (!t)
            originalFaults(0x00520B54, "a place of the fader set with no task: its +0x1E9 is read through null");
        if (static_cast<sead::Task*>(t)->m1E9 != 0)
            return true;
    }
    return set->list.count > 0;
}

// 0x0014B6DC to 0x0014B744
void FaderSet::step(FaderSet* set) {
    if (!set)
        originalFaults(0x0014B6E8, "no fader set: its list read through null");
    for (sead::ListNode* n = set->list.front(); n != set->list.end();) {
        sead::ListNode* const next = n->next;
        if (entryOf(n).finished())
            set->list.erase(n);   // 0x0010F1F8
        n = next;
    }
}

// 0x0014A168
void FaderSet::makeTasks(FaderSet* set, sead::TaskBase* parent, sead::TaskMgr* mgr) {
    sead::TaskCreateArg arg;   // 0x0049FA78
    for (int32_t i = 0; i < sead::HeapMgr::sRootHeaps.count; ++i)
        arg.entries[i].adjust = 1;
    arg.parent = parent;
    for (int i = 0; i < kTasks; ++i) {
        arg.m00 = 2;   // a factory
        arg.factory = kFaderFactories[i];
        sead::TaskBase* made = mgr->createTask(arg);   // 0x0049D4A8
        if (!set)
            originalFaults(0x0014A1EC, "no fader set: its first task stored through null");
        set->tasks[i] = made;
    }
}

namespace {

const float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007A96F0

display::DisplayState& displayState(uint32_t pc) {
    display::DisplayState* const d = display::DisplayState::sInstance;   // 0x00715160
    if (!d)
        originalFaults(pc, "no display state: its vtable read through null");
    return *d;
}

// What a cover is drawn with: no depth test, the depth written, blended.
void setCoverState(uint32_t pc) {
    display::DisplayState& d = displayState(pc);
    d.setDepthTest(false);
    d.setDepthWrite(true);
    d.setBlend(true);
}

}  // namespace

// 0x0014A5D4, and inline in 0x0014A40C
void FaderSet::openCovers(const display::Viewport* viewport, uint32_t pc) {
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;   // 0x00715190
    display::Viewport::apply(viewport);
    display::OrthoProjection projection(viewport, 0.0f, 1.0f);
    sead::PrimitiveRenderer::setProjection(r, projection);
    const display::LookAtCamera camera(projection);   // its matrix not made: the identity is given
    sead::PrimitiveRenderer::setCamera(r, camera);
    r->setModel(kIdentity34);
    setCoverState(pc);
}

// 0x003A10E0: the primitive renderer set to draw over `viewport`, a unit deep.
void FaderSet::drawOver(const display::Viewport* viewport) {
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;   // 0x00715190
    display::OrthoProjection projection(viewport, 0.0f, 1.0f);
    display::LookAtCamera camera(projection);
    camera.updateMatrix(camera.view);   // slot +0x10 (0x0057DAC0)
    display::Viewport::apply(viewport);
    sead::PrimitiveRenderer::setProjection(r, projection);
    sead::PrimitiveRenderer::setCamera(r, camera);
    r->setModel(kIdentity34);
}

// 0x0014A40C
void FaderSet::draw(const FaderSet* set, const ScreenDraw& arg) {
    if (Object70B800* const ui = Object70B800::sInstance) {   // 0x0070B800
        if (arg.screen == 2)
            ui->drawBottom();
        else
            ui->drawTop();
    }
    bool begun = false;
    for (int i = 0; i < kTasks; ++i) {
        if (!set)
            originalFaults(0x0014A468, "no fader set: its first task read through null");
        FaderTaskBase* const fader = static_cast<FaderTaskBase*>(set->tasks[i]);
        if (!fader)
            originalFaults(0x0014A46C, "a place of the fader set with no task: its +0x1E9 is read through null");
        if (fader->m1E9 == 0)
            continue;
        if (!begun) {
            openCovers(arg.viewport, 0x0014A4E0);
            begun = true;
        }
        fader->drawCover(arg);
    }
    if (begun) {
        display::DisplayState& d = displayState(0x0014A564);
        d.setDepthTest(true);
        d.setDepthWrite(true);
    }
}

// 0x0014B3D8
void FaderSet::drawCovers(const FaderSet* set, const display::Viewport* viewport, bool first) {
    if (!set)
        originalFaults(0x0014B3F4, "no fader set: its list read through null");
    if (set->list.count <= 0)
        return;
    drawOver(viewport);
    setCoverState(0x0014B414);
    sead::PrimitiveRenderer* const r = sead::PrimitiveRenderer::sInstance;
    displayState(0x0010E0E0).acquire();
    sead::PrimitiveRenderer::begin(r);
    for (sead::ListNode* n = set->list.front(); n != set->list.end(); n = n->next) {
        const FaderSetEntry& e = entryOf(n);
        if (e.m17 & (first ? 1 : 2))
            r->drawQuad(sead::PrimitiveRenderer::quadOver(*viewport, e.color));
    }
    sead::PrimitiveRenderer::end(r);
    displayState(0x0010E15C).release();
}

}  // namespace albw
