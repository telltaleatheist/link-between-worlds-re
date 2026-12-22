// The shadow shapes (shadow_shapes.h), decompiled by hand.
#include "game/graphics/shadow_shapes.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "game/sdk/h3d_model.h"

namespace albw {
namespace display {

namespace {

const char kNoText[] = "";                         // 0x006C57E0
const char kWorld[] = "World";                     // 0x001B92B0
const char kShadowFile[] = "Actor/ShadowCmn.bch";  // 0x001B9294
const char kOne[] = "%s";                          // 0x001B92C4
const char kOneF[] = "%s_f";                       // 0x001B9364
const char kOneB[] = "%s_b";                       // 0x001B936C
const char kPlane[] = "plane";                     // 0x001B92C8
// The SafeStrings the static initializer 0x005CDBA8 sets at 0x0074F7E8; the last three are not read here.
const char* const kShapeNames[8] = {"cone", "pyramid", "cube", "cylinder", "ShadowBoomerang", "KnucleMaster",
                                    "Togegoma", "DeguRock"};

// 0x00533400 on the loaded file, by a name made with `format` (0x006896BC, a FormatFixedSafeString<32>).
BchModel* shape(const BchResource* file, const char* format, const char* name) {
    if (!file)
        originalFaults(0x0053340C, "no shadow file: its models read through null");
    const sead::FormatFixedSafeString<32> text(format, name);
    return findModel(*file, sead::SafeString(text.cstr()));
}

// A shadow model's states' first material: flag 0x800 set (0x001B912C to 0x001B913C).
void markFirstMaterial(const ModelInstance& inst, uint32_t at) {
    if (!inst.states)
        originalFaults(at, "an instance with no states: its first material read through null");
    if (!inst.states->states)
        originalFaults(at + 4, "an instance with no materials: its first one's flags read through null");
    inst.states->states[0].flags = static_cast<uint16_t>(inst.states->states[0].flags | 0x800);
}

}  // namespace

// 0x005189DC: the base (its constructor inlined), then its own.
ShadowDraw::ShadowDraw(ShadowShapes* owner_, BchModel* shape_, uint8_t first_, uint8_t second_)
    : owner(owner_), shape(shape_), first(first_), second(second_) {
    layer = first ? 0x70 : 0x71;
    mesh07 = second ? 1 : 0;
    keyHigh = packed();
    keyLow = materialWord;
}

ShadowShapes* ShadowShapes::sInstance;
sead::SingletonDisposer<ShadowShapes>* ShadowShapes::sSingletonDisposer_;

// 0x001B8DCC
ShadowShapes* ShadowShapes::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(ShadowShapes));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        ShadowShapes* s = new (block) ShadowShapes(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &s->singletonDisposer;
        s->setUp();
        sInstance = s;
    }
    return sInstance;
}

// 0x001B93DC
void ShadowShapes::deleteSingleton_() { sInstance = nullptr; }

ShadowShapes::ShadowShapes(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    for (sead::OffsetList& l : lists)
        l.offset = 0x10;
}

// 0x001B8EDC
void ShadowShapes::setUp() {
    RenderMgr::LoadArg a;
    a.arg.path = sead::SafeString(kNoText);
    a.arg.alignment = 0x20;
    a.arg.archiveName = sead::SafeString(kWorld);
    a.arg.b34 = 7;
    a.arg.b35 = 2;
    a.arg.b36 = 0xF;
    a.arg.b37 = 0;
    a.arg.b38 = 0;
    a.name = sead::SafeString(kShadowFile);
    a.m4C = 1;
    const BchResource* const file = static_cast<const BchResource*>(RenderMgr::load(RenderMgr::sInstance, a));

    // The shapes: the first as its "_f" and "_b" models, the "_f" one kept as the first shape.
    for (int i = 0; i < 5; ++i) {
        if (i == 0) {
            coneF = shape(file, kOneF, kShapeNames[0]);
            coneB = shape(file, kOneB, kShapeNames[0]);
            shapes[0] = coneF;
        } else {
            shapes[i] = shape(file, kOne, kShapeNames[i]);
        }
        const BchModel* const m = shapes[i];
        if (!m)   // FIX (A): docs/fixes.md
            originalFaults(0x001B900C, "a shadow shape the file lacks: its box read through null");
        ShapeBounds& b = bounds[i];
        b.model = m;
        for (int k = 0; k < 3; ++k)
            b.center[k] = (m->boxMin[k] + m->boxMax[k]) * 0.5f;
        for (int k = 0; k < 3; ++k)
            b.half[k] = (m->boxMax[k] - m->boxMin[k]) * 0.5f;
    }

    ModelInstanceArg arg;
    arg.resourceName = sead::SafeString(kNoText);
    arg.modelName = sead::SafeString(kNoText);
    arg.type = 1;
    arg.mode = 1;
    arg.ownStates = 1;
    arg.layer = 0xC4;
    if (!file)
        originalFaults(0x0053340C, "no shadow file: its models read through null");
    arg.model = findModel(*file, sead::SafeString(kPlane));   // 0x00533400
    arg.flags |= 1;
    plane = createModelInstance(arg);   // 0x002C2D00
    if (!plane)
        originalFaults(0x001B9108, "no plane instance: its slot +0x10 read through null");
    plane->setLayer(0x72);   // slot +0x10
    plane->setShown(0);      // 0x004CF478
    markFirstMaterial(*plane, 0x001B9130);

    ModelInstanceArg arg2;
    arg2.resourceName = sead::SafeString(kNoText);
    arg2.modelName = sead::SafeString(kNoText);
    arg2.source = plane;
    arg2.flags = 1;
    arg2.type = 1;
    arg2.mode = 1;
    arg2.ownStates = 1;
    arg2.layer = 0xC4;
    plane2 = createModelInstance(arg2);   // 0x002C2D00
    if (!plane2)
        originalFaults(0x001B91A4, "no second plane instance: its slot +0x10 read through null");
    plane2->setLayer(0x72);
    plane2->setMeshes07(1);   // 0x004D0134
    plane2->setShown(0);
    markFirstMaterial(*plane2, 0x001B91D8);

    // Each from the current heap (0x0010BAB4); left null with no room.
    struct {
        BchModel* model;
        uint8_t first, second;
    } const kinds[4] = {{coneF, 1, 0}, {coneB, 0, 0}, {coneF, 1, 1}, {coneB, 0, 1}};
    for (int i = 0; i < 4; ++i) {
        void* const block = sead::allocFromCurrentHeap(ShadowDraw::k3dsSize, sizeof(ShadowDraw));
        draws[i] = block ? new (block) ShadowDraw(this, kinds[i].model, kinds[i].first, kinds[i].second) : nullptr;
    }
    ready = 1;
}

namespace {

// 0x0074F7B8, made on the first step behind the guard 0x0070BCD8: 16 times as large, one unit in front of the camera.
constexpr float kPlaneInView[12] = {16.0f, 0, 0, 0, 0, 16.0f, 0, 0, 0, 0, 16.0f, -1.0f};

}  // namespace

// 0x001B9410
void ShadowShapes::step(ShadowShapes* self) {
    if (!self)
        originalFaults(0x001B941C, "no shadow shapes: +0x150 read through null");
    if (!self->ready)
        return;
    RenderSingleton* const render = RenderSingleton::sInstance;
    for (int kind = 0; kind < 2; ++kind) {
        const bool on = self->lists[kind].count != 0 && self->m151 == 0;
        ModelInstance* const plane = kind == 0 ? self->plane : self->plane2;
        plane->setShown(on);   // 0x004CF478
        if (on) {
            if (!render)
                originalFaults(0x001329BC, "no render singleton: its first camera set read through null");
            plane->flags |= 0x40000000;
            mtx34_multiply(plane->matrix80, render->stereoSets[0]->inverseView, kPlaneInView);   // 0x001157FC
            gCalcParts.placeInstance(plane);                                                     // 0x004CEAF0
        }
        for (int i = 0; i < 2; ++i) {
            ShadowDraw* const draw = self->draws[2 * kind + i];
            if (!draw)   // FIX (A): docs/fixes.md
                originalFaults(0x001B9558, "no draw for a kind of shadow: its +0x95 written through null");
            draw->m95 = on;
            if (on)
                RenderSingleton::listDraw(render, draw, false);
            else
                RenderSingleton::unlistDraw(render, draw, false);
        }
    }
    AssetSingleton* const assets = AssetSingleton::sInstance;
    if (!assets)
        originalFaults(0x001B9614, "no scene singleton: its colors read through null");
    const uint32_t* const colors = assets->colors.list(2);
    self->plane->states->states[0].m50 = colors[0];
    self->plane2->states->states[0].m50 = colors[assets->colors.counts[2] > 1 ? 1 : 0];
}

}  // namespace display
}  // namespace albw
