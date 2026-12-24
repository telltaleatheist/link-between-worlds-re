// The screen buffer holder (holder_2c3034.h), decompiled by hand.
#include "game/graphics/holder_2c3034.h"

#include <cstring>
#include <new>

#include "crt/arm_memcpy.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/common/actors.h"
#include "game/common/entry_actor.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_leaves.h"
#include "game/engine/vec_math.h"
#include "game/effect/effect_tables.h"
#include "game/graphics/display.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sdk/gr_texture.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

namespace {

// Where the original builds its list: 0x584 bytes of its stack, outside the FCRAM.
constexpr uint32_t kStackList3ds = 0x0FFFF000;

}  // namespace

Holder2C3034* Holder2C3034::sInstance;
sead::SingletonDisposer<Holder2C3034>* Holder2C3034::sSingletonDisposer_;
int32_t Holder2C3034::sWords[2] = {-1, -1};
uint32_t Holder2C3034::sWords2[2] = {0, 0};
uint32_t Holder2C3034::sWidth = 0xF0;
uint32_t Holder2C3034::sHeight = 0x190;

// 0x002C3034
Holder2C3034* Holder2C3034::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Holder2C3034));   // 0x0010CEE0
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        Holder2C3034* h = new (block) Holder2C3034(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &h->singletonDisposer;
        sInstance = h;
    }
    return sInstance;
}

// 0x002C30B4
void Holder2C3034::deleteSingleton_() { sInstance = nullptr; }

// 0x002C2FFC
void Holder2C3034::endFrame() {
    for (sead::ListNode* n = list.front(); n != list.end(); n = n->next)
        static_cast<sead::TListNode<FollowingView>*>(n)->data->clear(true);
}

// 0x002C3304. The list is the shader holder's fixed part (0x003CBF44) up to its twelve entries, padded and ended; the
// mode's commands come from 0x003CB2E0, which enters 0x003CB2EC, the same code as 0x003CD000.
Holder2C3034::Holder2C3034(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    GxAllocator* const gx = GxAllocator::sInstance;   // 0x0070BB50
    if (!gx)   // FIX (A): docs/fixes.md
        originalFaults(0x002C335C, "no graphics allocator: its slot +0x08 read through null");
    vram = gx->allocate(0x30000, 0x101, 0, sWidth * 2 * sHeight);   // slot +0x08 (0x001B7C24)

    uint32_t list_[0x584 / 4];
    uint32_t* const start = list_;
    albw_gfx::record::tell_list_begins();
    uint32_t* out = fixedCommands(start, 0, 3);
    tellNoInputs();
    out[0] = 0;
    out[1] = 0x000F0201;
    out[2] = 0;
    out[3] = 0x000F0202;
    uint32_t* const block = out + 4;
    std::memset(block, 0, 0x98);   // 0x00110490
    block[1] = 0x823F0203;
    uint32_t* entry = block + 0x98 / 4;
    for (uint32_t i = 0; i < 12; ++i) {
        entry[0] = i;
        entry[1] = 0x803F0232;
        entry[2] = entry[3] = entry[4] = entry[5] = 0;
        entry += 6;
    }
    out = padList(start, entry, 8);
    out = endCommands(out, true);   // 0x003CC030
    commandWords = uint32_t(out - start);
    const uint32_t bytes = commandWords * 4;
    void* copy = sead::tryAllocFromCurrentHeap(bytes, 0x10, bytes);   // 0x0058FAAC
    if (!copy)   // FIX (A): docs/fixes.md
        originalFaults(crt::memcpyFirstAccess(0, kStackList3ds, bytes), "no room for the holder's command list: copied into null");
    commands = static_cast<uint32_t*>(copy);
    std::memcpy(commands, start, bytes);   // 0x0010E3C4
    albw_gfx::record::tell_list_ends(sead::Heap::address3dsOf(commands));
}

namespace {

// 0x0054D264: the framework's words for a screen (+0x16C, the second pair for the bottom's) written at `at`; the end.
uint32_t putFrameworkWords(uint32_t at, int screen) {
    const auto& fw = *static_cast<const AppFramework*>(EngineSingleton::sInstance->m1C);
    const AppFramework::Pair16C& words = fw.m16C[screen == 2];
    const uint32_t bytes = 4 * words.m00;
    if (bytes)
        std::memcpy(gpu::commandSpace(at, words.m00, crt::memcpyFirstAccess(at, 0, bytes)), words.buffer, bytes);   // 0x0010E3C4
    if (bytes)
        albw_gfx::record::tell_call(words.buffer);
    return at + bytes;
}

}  // namespace

// 0x002C30E8
void Holder2C3034::drawViews(Holder2C3034* self, int screen) {
    if (!self)
        originalFaults(0x002C30F4, "no screen buffer holder: the count of its views read through null");
    if (!self->list.count)
        return;
    gpu::appendRecord();   // 0x00601468
    RenderSingleton* const rs = RenderSingleton::sInstance;
    for (sead::ListNode *n = self->list.front(), *next = n->next; n != self->list.end(); n = next, next = n->next) {
        FollowingView& view = *static_cast<sead::TListNode<FollowingView>*>(n)->data;
        gpu::CommandCursor cursor(gpu::State::instance().cursor);
        view.clear(false);   // slot +0x10
        if (!rs)
            originalFaults(0x001329BC, "no render singleton: its first camera set read through null");
        cursor.at = rs->stereoSets[0]->putFog(cursor.at);   // 0x0026EB74
        if (self->commands)
            cursor.call(sead::Heap::address3dsOf(self->commands), 4 * self->commandWords);
        view.draw(cursor);   // slot +0x14
        cursor.at = putFrameworkWords(cursor.at, screen);
        cursor.finish();
    }
    gpu::endList();   // 0x005FFDC0
    rs->poolC.array.ptrNum = 0;
}

namespace {

FollowingView* viewOf(const sead::ListNode* n) { return static_cast<const sead::TListNode<FollowingView>*>(n)->data; }

}  // namespace

// 0x0049F500 with 0x00689C48, which compares the nodes' views.
void Holder2C3034::dropRepeats(sead::ListImpl& list) {
    if (list.count <= 1)
        return;
    for (sead::ListNode* first = list.front(); first != list.end(); first = first->next) {
        for (sead::ListNode* n = first->next; n != list.end();) {
            if (!n)
                originalFaults(0x00689C4C, "a node with none after it in the holder's list: its view read through null");
            sead::ListNode* const later = n;
            n = n->next;
            if (viewOf(first) == viewOf(later))
                list.erase(later);
        }
    }
}

// 0x002C2F88
void Holder2C3034::add(Holder2C3034* self, FollowingView* view) {
    if (!view)
        originalFaults(0x002C2F9C, "no view for the holder's list: the list it is in read through null");
    if (!self)
        originalFaults(0x0010F1DC, "no screen buffer holder: its list's end read through null");
    self->list.pushBackMember(&view->node);
    dropRepeats(self->list);
}

// 0x002C32C8. The holder's own count goes down, whichever list the view was in.
void Holder2C3034::remove(Holder2C3034* self, FollowingView* view) {
    if (!view)
        originalFaults(0x002C32DC, "no view to take out of the holder's list: the list it is in read through null");
    if (!view->node.list)
        return;
    view->node.list = nullptr;
    view->node.erase_();
    if (!self)
        originalFaults(0x002C32F4, "no screen buffer holder: the count of its views read through null");
    --self->list.count;
}

// 0x002C3098
void Holder2C3034::useDepth(const Holder2C3034* self, sead::ScreenSetup& setup, int32_t w, int32_t h) {
    if (!self)
        originalFaults(0x002C30A4, "no screen buffer holder: its depth buffer read through null");
    setup.m28 = 0;
    setup.m24 = self->vram;
    setup.m2C = w;
    setup.m30 = h;
}

// 0x0030022C
FollowingView::FollowingView(HeapNullOption option, uint32_t address3ds) : sead::IDisposer(nullptr, option, address3ds) {
    const float eye[3] = {0.0f, 0.0f, 10.0f}, up[3] = {0.0f, 1.0f, 0.0f};
    for (int i = 0; i < 3; ++i) {
        camera.eye[i] = eye[i];
        camera.target[i] = 0.0f;
        camera.up[i] = up[i];
    }
}

// 0x003C1EA0
FollowingView::~FollowingView() {
    if (sead::ListImpl* const in = node.list) {
        node.list = nullptr;
        in->erase(&node);
    }
}

namespace {

// `most` words from the current heap (0x0010CEE0); without room, `made` as it was.
void makeWords(FollowingView::Words& made, uint32_t most) {
    if (void* const block = sead::allocFromHeap(4 * most, nullptr, 4, 4 * most)) {
        made.words = static_cast<uint32_t*>(block);
        made.count = 0;
        made.most = most;
    }
}

void keepCount(FollowingView::Words& made, const uint32_t* end) {
    const uint32_t count = uint32_t(end - made.words);
    if (made.most >= count)
        made.count = count;
}

}  // namespace

// 0x002FF8A4
void FollowingView::setUp(FollowingView* self, int32_t w, int32_t h, int32_t most, bool alpha, sead::Heap* heap, uint32_t depth) {
    if (!self)   // FIX (A): docs/fixes.md
        originalFaults(0x002FF8E4, "no view: its picture's format written through null");
    FollowingView& v = *self;
    w = int32_t((uint32_t(w) + 7) & ~7u);
    h = int32_t((uint32_t(h) + 7) & ~7u);
    const uint8_t format = alpha ? 0 : 3;
    v.setup.m04 = format;
    v.pictureBytes = (alpha ? 4u : 2u) * uint32_t(w) * uint32_t(h);

    GxAllocator* const gx = GxAllocator::sInstance;   // 0x0070BB50
    uint32_t bank = 0;
    if (!heap) {
        if (!ResourceRoot::sInstance)
            originalFaults(0x002FF944, "no resource root: its heap read through null");
        heap = ResourceRoot::sInstance->currentHeap;
        if (!gx)
            originalFaults(0x00529810, "no graphics allocator: its bank A region read through null");
        bank = gx->hasVramRoomA(v.pictureBytes, 0x80) ? 0x20000 : gx->hasVramRoomB(v.pictureBytes, 0x80) ? 0x30000 : 0;
        v.flags = bank ? v.flags | kPictureInVram : v.flags & ~uint32_t(kPictureInVram);
        if (!bank && !heap)
            originalFaults(0x002FFA2C, "no heap at the resource root for a view's picture: its vtable read through null");
    }
    v.picture = nullptr;
    if (bank) {
        v.setup.m00 = gx->allocate(bank, 0x101, 0, v.pictureBytes);   // slot +0x08
    } else {
        v.picture = static_cast<uint8_t*>(heap->tryAlloc(v.pictureBytes, 0x80, v.pictureBytes));   // slot +0x18
        v.setup.m00 = v.picture ? sead::Heap::address3ds(v.picture) : 0;
    }
    v.setup.m08 = w;
    v.setup.m0C = h;
    v.setup.m05 = 0;
    v.setup.m10 = v.setup.m14 = v.setup.m18 = v.setup.m1C = 0.0f;
    if (depth) {
        v.setup.m24 = depth;
        v.setup.m28 = 0;
        v.setup.m2C = w;
        v.setup.m30 = h;
    } else {
        Holder2C3034::useDepth(Holder2C3034::sInstance, v.setup, w, h);
    }
    const bool inVram = v.setup.m24 - 0x1F000000u < 0x600000;
    v.flags = inVram ? v.flags | kDepthInVram : v.flags & ~uint32_t(kDepthInVram);
    v.setup.m40 = w;
    v.setup.m44 = h;

    const float size[2] = {float(h), float(w)};
    v.target = game_new<ScreenTarget>(0.0f, 0.0f, float(w), float(h), size, v.setup);

    makeWords(v.screen, 0x18);
    if (!v.screen.words)   // FIX (A): docs/fixes.md
        originalFaults(0x00561B7C, "no room for the words that draw into a view's picture: written through null");
    albw_gfx::record::tell_list_begins();
    keepCount(v.screen, writeScreenCommands(v.setup, v.screen.words, 3, false));   // 0x00561B30
    albw_gfx::record::tell_list_ends(v.screen.words);

    nn::gr::UnitSet set;   // 0x003CD3DC
    set.first.kind = 0;
    set.first.unit.m00 = nn::gx::virtualToPhysical(v.setup.m00);
    set.first.unit.m04 = uint16_t(w);
    set.first.unit.m06 = uint16_t(h);
    set.first.unit.m08 = format;
    set.first.unit.m09 = 0;
    set.first.unit.m0A = 0;
    makeWords(v.texture, 0x32);
    if (!v.texture.words)   // FIX (A): docs/fixes.md
        originalFaults(0x00563230, "no room for the words of a view's texture: written through null");
    albw_gfx::record::tell_list_begins();
    keepCount(v.texture, nn::gr::writeTextureCommands(set, v.texture.words, true));   // 0x00563710
    albw_gfx::record::tell_list_ends(v.texture.words);

    if (void* const block = sead::allocFromCurrentHeap(RenderViewport::k3dsSize, sizeof(RenderViewport))) {
        RenderViewport::checkTarget(v.target);
        v.viewport = new (block) RenderViewport(*v.target, false);
    } else {
        v.viewport = nullptr;
    }
    v.flags &= ~uint32_t(kNewProjection);
    if (!v.viewport)   // FIX (A): docs/fixes.md
        originalFaults(0x002FFCF8, "no room for a view's viewport: its size read through null");
    v.makeProjection();
    v.m178.allocBuffer(most, nullptr, 4);   // 0x0010B380
}

// 0x003C1C08
void EyeView::clear(bool atOnce) {
    if (!toDraw)
        return;
    if (atOnce) {
        if (flags & kPictureInVram)
            return;
        if (!picture && pictureBytes)
            originalFaults(0x001104A8, "a view's picture had no room: filled through null");
        if (picture)
            std::memset(picture, 0xFF, pictureBytes);   // 0x001164C4
    } else if (flags & kPictureInVram) {
        clearScreen(setup, 3, false);   // 0x003CB5F0
    } else {
        setup.m34 = 1.0f;
        clearScreen(setup, 2, false);
    }
}

// 0x003C1D1C
void EyeView::draw(gpu::CommandCursor& cursor) {
    if (!toDraw)
        return;
    RenderSingleton* const rs = RenderSingleton::sInstance;
    if (!rs)
        originalFaults(0x001329BC, "no render singleton: its first camera set read through null");
    rs->chooseEye(leftEye ? 0 : 1, 0);
    const float* const seen = rs->drawnCamera->view;
    const float* const finished = rs->drawnFinishedProjection();
    const uint32_t bytes = 4 * screen.count;
    if (bytes)
        std::memcpy(gpu::commandSpace(cursor.at, screen.count, crt::memcpyFirstAccess(cursor.at, 0, bytes)), screen.words, bytes);   // 0x0010E3C4
    if (bytes)
        albw_gfx::record::tell_call(screen.words);
    cursor.at += bytes;
    if (!viewport)
        originalFaults(0x003C1DAC, "a view with no viewport: its commands read through null");
    const RenderViewport& over = static_cast<const RenderViewport&>(*viewport);
    if (over.commands)
        cursor.call(sead::Heap::address3ds(over.commands), 4 * over.words);
    cursor.at = rs->putView(cursor.at, seen, finished, 0x00131268);   // 0x00131244
    rs->chooseLayer(0);
    rs->drawMeshes(cursor, 2);
    toDraw = 0;
    Holder2C3034::remove(Holder2C3034::sInstance, this);
}

namespace {

// The far scenery's instances (MapVRSimple, MapVRHera, MapVRSky: the classes over 0x006EE49C) with flag 1, or without it.
void setFarSceneryFlag(RenderSingleton& rs, const Object00706E20& actors, bool on) {
    for (sead::ListNode* n = rs.list50.front(); n != rs.list50.end(); n = n->next) {
        ModelInstance* const instance = static_cast<sead::TListNode<ModelInstance>*>(n)->data;
        if (!instance) {
            if (on)
                originalFaults(0x0012FA90, "a node with no instance in the list of them: its world pair read through null");
            continue;
        }
        if (!instance->world)
            continue;
        const Actor* const actor = Object00706E20::find(&actors, instance->world->m04);
        if (actor && actorIsMapVR(actor->kind()))
            instance->flags = on ? instance->flags | 1u : instance->flags & ~1u;
    }
}

}  // namespace

// 0x0012F914
bool RenderSingleton::makeEyeViews() {
    if (!Object70B800::captureHidden(Object70B800::sInstance))
        return false;
    sead::TaskRender* const task = sead::TaskRender::sInstance;
    if (!task)
        originalFaults(0x0012F93C, "no render task: its heap for captures read through null");
    if (!task->captureFader)
        originalFaults(0x0012F940, "no heap for captures: its vtable read through null");
    task->captureFader->freeAll();   // slot +0x28
    eyeHeap = sead::ExpHeap::create(0, "UraTex", task->captureFader, 1, false);
    sead::ScopedCurrentHeapSetter current(eyeHeap);
    for (int i = 0; i < 2; ++i) {
        void* const block = sead::allocFromCurrentHeap(EyeView::k3dsSize, sizeof(EyeView));   // 0x0010BAB4
        EyeView* const view = block ? new (block) EyeView(sead::Heap::address3ds(block)) : nullptr;
        eyeViews[i] = view;
        FollowingView::setUp(view, 0xF0, 0x190, 1, false, eyeHeap, 0);
        view->leftEye = i == 0;
        Holder2C3034::add(Holder2C3034::sInstance, view);   // 0x002FF5BC
        view->under = 1;
        view->toDraw = 1;
    }
    const Object00706E20* const actors = Object00706E20::sInstance;
    if (!actors)   // the views stay
        return false;
    setFarSceneryFlag(*this, *actors, true);
    if (!eyeHeap)
        originalFaults(0x0012FB50, "no room for the views' heap: its vtable read through null");
    eyeHeap->adjust();   // slot +0x14
    return true;
}

// 0x0012F8E8
void RenderSingleton::addToPictures(RenderSingleton* rs, MeshDraw* mesh) {
    if (!rs)
        originalFaults(0x0012F8F0, "no render singleton: its array of meshes read through null");
    sead::PtrArrayImpl& to = rs->poolC.array;
    if (to.ptrNum < to.ptrNumMax)
        to.ptrs[to.ptrNum++] = mesh;
}

// 0x004CE008
void ModelInstance::putInPictures(int32_t on) {
    flags = on == 1 ? flags & ~4u : flags | 4u;
    if (!on)
        return;
    for (const sead::PtrArrayImpl* const list : {&meshes, &meshes68})
        for (int32_t i = 0; i < list->ptrNum; ++i)
            RenderSingleton::addToPictures(RenderSingleton::sInstance, static_cast<MeshDraw*>(list->ptrs[i]));
}

// 0x001303C8
void RenderSingleton::takeRoom(RenderSingleton* rs, int32_t room) {
    const Object00706E20* const actors = Object00706E20::sInstance;
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!actors || !link)
        return;
    const uint32_t links = Object0070FB60::actorNumber(link);
    if (!rs)
        originalFaults(0x00130408, "no render singleton: its array of meshes emptied through null");
    rs->poolC.array.ptrNum = 0;
    for (sead::ListNode* n = rs->list50.front(); n != rs->list50.end(); n = n->next) {
        ModelInstance* const instance = static_cast<sead::TListNode<ModelInstance>*>(n)->data;
        if (!instance || !instance->world || instance->world->m04 == links)
            continue;
        const Actor* const actor = Object00706E20::find(actors, instance->world->m04);
        if (!actor || !actor->record.isIn(room))
            continue;
        instance->putInPictures(1);
        instance->flags |= 1;
    }
}

// 0x0012F62C
void RenderSingleton::dropEyeViews() {
    eyeViews[0] = eyeViews[1] = nullptr;
    if (!eyeHeap)
        originalFaults(0x0012F66C, "no heap of the eyes' views: its vtable read through null");
    eyeHeap->destroy();   // slot +0x10; the views leave the holder's list with it
    eyeHeap = nullptr;
    if (const Object00706E20* const actors = Object00706E20::sInstance)
        setFarSceneryFlag(*this, *actors, false);
}

void FollowingView::clear(bool) { notPorted(0x002FF4C0); }
void FollowingView::draw(gpu::CommandCursor&) { notPorted(0x002FF5D0); }

// 0x003C1C74
void EyeView::layUnder() const {
    if (!under)
        return;
    static const float kBlack[4] = {0.0f, 0.0f, 0.0f, 1.0f};   // sead's Color4f::cBlack (0x0079DFAC)
    ScreenTarget& target = *static_cast<sead::GameFrameworkCtr*>(EngineSingleton::sInstance->m1C)->m11C;
    target.clear(2, kBlack, 1.0f, 0);   // slot +0x14
    if (flags & kPictureInVram) {
        gpu::appendLineCopy({setup.m00, int32_t(pictureBytes), 0, target.setup.m00, int32_t(pictureBytes), 0, pictureBytes});   // 0x005FF064
    } else {
        gpu::driver().flushDataCache(nullptr, setup.m00, pictureBytes);   // 0x003E35DC
        gpu::appendCopy(setup.m00, target.setup.m00, pictureBytes);   // 0x005FF314
    }
}

// 0x002FF73C
void FollowingView::clearInstances(FollowingView* self) {
    if (!self)
        originalFaults(0x002FF740, "no view: what its picture is taken of cleared through null");
    self->m178.ptrNum = 0;
    self->instance = nullptr;
}

// 0x002FF74C
void FollowingView::addInstance(FollowingView* self, const ModelInstance* of, bool first) {
    if (!self)
        originalFaults(first ? 0x002FF754 : 0x002FF758, "no view: an instance given to it through null");
    if (first)
        self->instance = of;
    if (self->m178.indexOf(of) >= 0)
        return;
    self->m178.pushBack(const_cast<ModelInstance*>(of));
    if (!first && !self->instance)
        self->instance = of;
}

// 0x002FF7D0
void FollowingView::dropInstance(FollowingView* self, const ModelInstance* of) {
    if (!self)
        originalFaults(0x002FF7D8, "no view: an instance taken out of it through null");
    const int32_t at = self->m178.indexOf(of);
    if (at >= 0)
        self->m178.erase(at, 1);   // 0x0048C320
    if (self->instance == of)
        self->instance = self->m178.ptrNum != 0 ? static_cast<const ModelInstance*>(self->m178.ptrs[0]) : nullptr;
}

// 0x002FFDE8
void FollowingView::step() {
    if (flags & kStill)
        return;
    if (instance) {
        const float* const at = instance->matrix104;
        float s, k, turned[9];
        // 0x004D8A88: the turn about y, from the table at 0x006C3AB8, which holds the effects' first 256 rows
        static_assert(sizeof(effect::SineRow) == 16, "a row is four floats");
        angle_table_pair(*reinterpret_cast<const SinCosTable*>(effect::sineRows()), &s, &k, turn);   // 0x00115154
        const float about[9] = {k, 0.0f, s, 0.0f, 1.0f, 0.0f, -s, 0.0f, k};
        multiply_mtx34_mtx33(reinterpret_cast<uint8_t*>(turned), reinterpret_cast<const uint8_t*>(at),
                             reinterpret_cast<const uint8_t*>(about));   // 0x004916EC
        mtx34_transform_point_copy(camera.target, at, offset);           // 0x00115CA8
        const float back[3] = {turned[2], turned[5], turned[8]};
        vec3_sub(camera.eye, camera.target, back);                       // 0x00115C70
        camera.up[0] = at[1];
        camera.up[1] = at[5];
        camera.up[2] = at[9];
        vec3_normalize(camera.up);                                       // 0x00115DC8
        camera.updateMatrix(camera.view);                                // slot +0x10
        mtx34_inverse(inverse, camera.view);                             // 0x0011558C
    }
    if (!(flags & kNewProjection))
        return;
    flags &= ~uint32_t(kNewProjection);
    if (!viewport)
        originalFaults(0x002FFF00, "a view with no viewport: its size read through null");
    makeProjection();
}

// The end of 0x002FFDE8, and in 0x002FF8A4.
void FollowingView::makeProjection() {
    const float top = 1.0f / m164;
    const float aspect = (viewport->max[0] - viewport->min[0]) / (viewport->max[1] - viewport->min[1]);
    const float right = aspect * top, left = -(aspect * top), bottom = -top;
    const float overHeight = 1.0f / (top - bottom), overWidth = 1.0f / (right - left);
    std::memset(projection, 0, sizeof projection);
    projection[0] = overWidth * 2.0f;
    projection[3] = -((right + left) * overWidth);
    projection[5] = overHeight * 2.0f;
    projection[7] = -((top + bottom) * overHeight);
    projection[10] = 0.025f;   // 0x002FFFB8
    projection[11] = -0.25f;
    projection[15] = 1.0f;
}

// 0x002C329C
void Holder2C3034::step(Holder2C3034* self) {
    if (!self)
        originalFaults(0x002C32A4, "no holder of the views: its list read through null");
    for (sead::ListNode* n = self->list.front(); n != self->list.end(); n = n->next)
        static_cast<sead::TListNode<FollowingView>*>(n)->data->step();
}

}  // namespace display
}  // namespace albw
