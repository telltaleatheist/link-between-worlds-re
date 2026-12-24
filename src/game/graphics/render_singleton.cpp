// The render task's third singleton (render_singleton.h), decompiled by hand.
#include "game/graphics/render_singleton.h"

#include <cstring>

#include "game/actor/actor_profile.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/engine/mtx_math.h"
#include "game/graphics/display.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_frame.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/holder_2c3034.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/state_commands.h"
#include "game/graphics/viewport.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/heap.h"
#include "game/sead/task_scene.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

uint32_t gCullingWaitGuard = 0;
int64_t gCullingWait = 0;

RenderSingleton* RenderSingleton::sInstance;
sead::SingletonDisposer<RenderSingleton>* RenderSingleton::sSingletonDisposer_;
uint32_t RenderSingleton::sNoMeshes;
void (*RenderSingleton::sTail)(RenderSingleton*) = &RenderSingleton::tail;

namespace {

// 0x007A96F0, the 3x4 identity.
constexpr float kIdentity34[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};

// The GPU memory objects' sizes and record counts (0x0069C64C).
constexpr uint32_t kGpuMemory[3][2] = {{0x57000, 0x20}, {0x10000, 0x20}, {0x8000, 0x20}};

// Where the original builds its command lists: its stack, outside the FCRAM, so the upload copies them first.
constexpr uint32_t kStackLists3ds = 0x0FFFF000;

// `new T` from the current heap (0x0010BAB4), made with its own 3DS address; null with no room.
template <class T>
T* makeInCurrentHeap() {
    void* block = sead::allocFromCurrentHeap(T::k3dsSize, sizeof(T));
    return block ? new (block) T(sead::Heap::address3ds(block)) : nullptr;
}

// The ending of the two lists copied to the heap: padded to 16 bytes, padded again so the two end words finish a
// 16-byte line, and ended; the list's words.
uint32_t finishHeapList(uint32_t* start, uint32_t* end) {
    end = padList(start, end, 0);
    end = padList(start, end, 8);
    end = endCommands(end, true);   // 0x003CC030
    return uint32_t(end - start);
}

// A finished list copied to a block of the current heap (0x0058FAAC, aligned to 0x10) by 0x0010E3C4.
HeapCommands copyToHeap(const uint32_t* list, uint32_t words) {
    HeapCommands c;
    c.block = static_cast<uint32_t*>(sead::tryAllocFromCurrentHeap(words * 4, 0x10, words * 4));
    if (!c.block)
        originalFaults(0x0010E4D8, "no room for a command list: it is copied to null");
    mem_cpy(c.block, list, words * 4);
    c.words = words;
    return c;
}

}  // namespace

// 0x0025EDD0
CullingThread::CullingThread(uint32_t address3ds)
    : sead::Thread("Culling", nullptr, [] {
          sead::Thread::Params p;
          p.priority = 0x10;
          p.flag6C = 1;
          p.value70 = 0x7FFFFFFF;
          p.stackSize = 0x1000;
          p.queueSize = 0x20;
          return p;
      }(), address3ds) {
    setIdealProcessor(1);   // 0x0049BE9C
}

// 0x0025ED4C
void CullingThread::calc(sead::MessageQueue::Element) {
    if (m8C) {
        if (!Holder2330F8::sInstance)   // FIX (A)
            originalFaults(0x0010C0CC, "no culling singleton: its lock (+0xB8E8) read through null");
        Holder2330F8::sInstance->cullHandedOver();   // 0x00232F40
    }
    if (!(gCullingWaitGuard & 1) && gCullingWaitGuard == 0) {   // 0x00100174: the guard taken
        gCullingWaitGuard = 1;
        gCullingWait = nn::os::kTicksPerSecond / 1000;   // 0x0011624C
    }
    sleep(gCullingWait);   // 0x0049BCF4
}

// 0x002FEA9C
GpuMemoryObject::GpuMemoryObject(uint32_t address3ds)
    : disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds) {}

namespace {

DisplayState* displayState(bool enter = true) {   // 0x00715160
    DisplayState* const state = DisplayState::sInstance;
    if (!state)   // FIX (A)
        originalFaults(enter ? 0x0010E0E8 : 0x0010E160, "no display state: its lock is read through null");
    return state;
}

}  // namespace

// 0x002FE7B4
void GpuMemoryObject::build(GpuMemoryObject* self, uint32_t size, uint32_t records) {
    DisplayState* const state = displayState();
    state->acquire();   // 0x0010E0E0
    uint32_t saved = 0;
    gpu::query(0x207, &saved);
    uint32_t ids[2];
    for (int i = 0; i < 2; ++i) {
        gpu::makeBlocks(1, &ids[i]);
        gpu::selectBlock(ids[i]);
        gpu::buildBlock(size, records);
        uint32_t answer = 0;
        gpu::query(0x206, &answer);
        if (!self)
            originalFaults(0x0060052C, "no room for a GPU memory object: the block's query is answered through null");
        self->starts[i] = answer;
    }
    gpu::selectBlock(saved);
    state->release();   // 0x0010E15C
    self->blocks[0] = ids[0];
    self->blocks[1] = ids[1];
    self->built = 1;
    self->next = 0;
}

// 0x002FE9A8
void GpuMemoryObject::forget() {
    cursor.moveTo(0);
    firstBytes = 0;
    recorded = 0;
}

// 0x002FE9CC
gpu::CommandCursor& GpuMemoryObject::record() {
    displayState()->acquire();   // 0x0010E0E0
    recording = 1;
    gpu::query(0x207, &previous);
    gpu::selectBlock(blocks[next]);
    gpu::resetBlock();   // 0x005FF760
    uint32_t at = 0;
    gpu::query(0x208, &at);
    cursor.moveTo(at);
    firstBytes = 0;
    recorded = 0;
    albw_gfx::record::tell_list_begins();
    return cursor;
}

void GpuMemoryObject::finish() {
    if (!firstBytes)
        gpu::endList();   // 0x005FFDC0
    albw_gfx::record::tell_list_ends(starts[next]);
    gpu::query(0x208, &ends[next]);
    gpu::selectBlock(previous);
    displayState(false)->release();   // 0x0010E15C
    recording = 0;
    recorded = 1;
    next = uint8_t(1 - next);
}

// 0x002FE86C
void GpuMemoryObject::end() {
    firstBytes = cursor.finish();
    finish();
}

// 0x002FEA3C
void GpuMemoryObject::end(uint32_t bytes) {
    firstBytes = bytes;
    finish();
}

// 0x002FE918
void GpuMemoryObject::play() {
    if (!recorded)
        return;
    const int last = 1 - next;
    if (firstBytes) {
        uint32_t current = 0, address = 0;
        gpu::query(0x207, &current);
        gpu::selectBlock(blocks[last]);
        gpu::query(0x206, &address);
        gpu::selectBlock(current);
        gpu::appendList(address, firstBytes);
    } else if (ends[last] - starts[last] > 0x10) {
        gpu::appendJump(starts[last], ends[last] - starts[last]);
    }
}

// 0x00130334
void RenderSingleton::chooseLayer(uint32_t layer) {
    const uint32_t i = layer < 3 ? layer : 0;
    layerView = stereoSets[i]->usedCamera().view;
    if (layer == 0)
        layerMeshes = &poolB;
    else if (layer < 3)
        layerList = &lists[layer + 1];
    list4C = gpuMemory[i];
}

namespace {

RenderSingleton& layersOf(RenderSingleton* rs) {
    if (!rs)   // FIX (A)
        originalFaults(0x00130344, "no render singleton: its cameras read through null");
    return *rs;
}

constexpr uint8_t kLastWorldLayer = 0xF0;   // a mesh's layer above it is drawn over the world, in the picture's own state

DrawItem* itemOf(const sead::ListNode* n) { return static_cast<const sead::TListNode<DrawItem>*>(n)->data; }

}  // namespace

// 0x001309A4
void RenderSingleton::drawMeshes(gpu::CommandCursor& cursor, int kind) {
    if (sNoMeshes & 1)
        return;
    beginMeshes();
    lockA->lock();
    if (kind == 2)
        layerMeshes = &poolC;
    if (kind == 0 || kind == 2)
        drawArray(cursor, kind);
    else
        drawList(cursor, kind, kind != 1 || m2C18[1]);
    lockA->unlock();
    drawer_told::tellNoOnes();
}

void RenderSingleton::beginMeshes() {
    m14 = 0;
    m18 = m1A = 0xFFFF;
    lastMesh = nullptr;
    m2C = 0;
    m2D = 0xFF;
    m2E = 0xFFFF;
    m28 = 0;
    lights = Object70BB18::sInstance ? &Object70BB18::sInstance->buffers : nullptr;
}

void RenderSingleton::beginStateAgain(gpu::CommandCursor& cursor) {
    m14 = 0;
    m18 = m1A = 0xFFFF;
    if (stateListVram)
        cursor.call(stateListVram, 4 * stateListWords);
}

// 0x00130160
void RenderSingleton::drawArray(gpu::CommandCursor& cursor, int kind) {
    if (!layerMeshes)
        originalFaults(0x0048C430, "no layer chosen: its meshes read through null");
    layerMeshes->array.heapSort(&DrawItem::compare);   // 0x00429EE4
    for (int32_t i = 0; i < layerMeshes->array.ptrNum; ++i) {
        DrawItem* const item = static_cast<DrawItem*>(layerMeshes->array.ptrs[i]);
        if (lastMesh && lastMesh->layer > kLastWorldLayer && item->layer <= kLastWorldLayer)
            beginStateAgain(cursor);
        if (item->draw(uint8_t(kind), cursor))
            lastMesh = item;
    }
}

// 0x001304F0
void RenderSingleton::drawList(gpu::CommandCursor& cursor, int kind, bool all) {
    if (!layerList)
        originalFaults(0x0049F444, "no layer chosen: its meshes read through null");
    layerList->sort(+[](const sead::ListNode* a, const sead::ListNode* b) -> int {   // 0x00429F14
        return DrawItem::compare(itemOf(a), itemOf(b));
    });
    for (const sead::ListNode* n = layerList->front(); n != layerList->end();) {
        DrawItem* const item = itemOf(n);
        if (!(all || item->layer > kLastWorldLayer) || !item->draw(uint8_t(kind), cursor)) {
            n = n->next;
            continue;
        }
        lastMesh = item;
        n = n->next;
        if (item->layer > kLastWorldLayer && n != layerList->end() && itemOf(n)->layer <= kLastWorldLayer)
            beginStateAgain(cursor);
    }
}

// 0x0013066C
void RenderSingleton::recordLayer0(RenderSingleton* self) {
    RenderSingleton& rs = layersOf(self);
    rs.chooseLayer(0);
    if (!rs.layerMeshes->array.ptrNum || rs.m2C18[6] & 1)
        return rs.list4C->forget();
    rs.drawMeshes(rs.list4C->record(), 0);
    rs.list4C->end();
}

// 0x00130AA0. The cameras' slot +0x18 gives an eye's: 1 the left one's (0x0055A3C8).
void RenderSingleton::recordLayer1(RenderSingleton* self) {
    RenderSingleton& rs = layersOf(self);
    rs.chooseLayer(1);
    if (!rs.layerList->count || rs.m2C18[6] & 8)
        return rs.list4C->forget();
    if (rs.m2C18[7] & 1)
        Object70BB18::giveLastRows(Object70BB18::sInstance, rs.stereoSets[1]->cameras[0].view, rs.stereoSets[1]->cameras[1].view);
    rs.drawMeshes(rs.list4C->record(), 3);
    rs.list4C->end();
}

// 0x0013117C
void RenderSingleton::recordLayer2(RenderSingleton* self) {
    RenderSingleton& rs = layersOf(self);
    rs.chooseLayer(2);
    if (!rs.layerList->count || rs.m2C18[6] & 0x10)
        return rs.list4C->forget();
    gpu::CommandCursor& cursor = rs.list4C->record();
    Object70BB18::giveLastRows(Object70BB18::sInstance, rs.stereoSets[2]->cameras[0].view, rs.stereoSets[2]->cameras[1].view);
    rs.drawMeshes(cursor, 4);
    rs.list4C->end();
}

// 0x0012FC20
void RenderSingleton::chooseEye(int screen, uint32_t layer) {
    const uint32_t i = layer < 3 ? layer : 0;
    if (screen == 0 || screen == 1) {
        StereoCameraSet& set = *stereoSets[i];
        drawnSet = &set;
        drawnCamera = &set.cameras[screen];                    // slot +0x18 (0x0055A3C8), 1 for the left eye
        set.eyeFrustum(frustum, m2C10, m2C14, screen);         // 0x0055A478
        drawnProjection = &frustum;
    } else if (screen == 2) {
        CameraSet& set = *cameraSets[i];
        drawnSet = &set;
        drawnCamera = &set.usedCamera();                       // slot +0x18 (0x0053AB78)
        drawnProjection = &set.usedProjectionObject();   // slot +0x20 (0x0053AB64)
    }
}

// 0x0057D5C4 on the projection chosen.
const float* RenderSingleton::drawnFinishedProjection() {
    if (!drawnProjection)   // FIX (A): a screen that chooses no eye, before any was chosen
        originalFaults(0x0057D5CC, "no projection to draw with: whether it is to be made read through null");
    return drawnProjection == &frustum ? frustum.finishedMatrix() : drawnSet->usedFinishedProjection();
}

// 0x00130C1C
void RenderSingleton::drawView(gpu::CommandCursor* cursor) {
    const float* const projection = drawnFinishedProjection();   // the callers'
    drawView(cursor, drawnCamera->view, projection);
}

void RenderSingleton::drawView(gpu::CommandCursor* cursor, const float* view, const float* projection) {
    gpu::CommandCursor own;
    const bool alone = !cursor;
    if (alone) {
        gpu::endList();   // 0x005FFDC0
        uint32_t at = 0;
        gpu::query(0x208, &at);
        own = gpu::CommandCursor(at);
        cursor = &own;
    }
    if (fixedListVram)
        cursor->call(fixedListVram, 4 * fixedListWords);
    if (stateListVram)
        cursor->call(stateListVram, 4 * stateListWords);
    const sead::TaskRender* const task = sead::TaskRender::sInstance;
    if (!task)   // FIX (A)
        originalFaults(alone ? 0x00130FAC : 0x00130D78, "no render task: the viewport it draws over read through null");
    if (!task->m1B8)   // FIX (A)
        originalFaults(alone ? 0x00130FB0 : 0x00130D7C, "no viewport being drawn over: its commands read through null");
    const RenderViewport& viewport = *task->m1B8;
    if (viewport.commandsVram || viewport.commands)
        cursor->call(viewport.commands ? sead::Heap::address3dsOf(viewport.commands) : viewport.commandsVram, 4 * viewport.words);
    cursor->at = putView(cursor->at, view, projection, alone ? 0x00131058 : 0x00130E18);
    if (alone)
        cursor->finish();
}

// 0x00131244: each matrix with the uniform's number before it and a word after it that is left as it was.
uint32_t RenderSingleton::putView(uint32_t at, const float* view, const float* projection, uint32_t writer) const {
    uint32_t* const out = gpu::commandSpace(at, 0x90 / 4, writer);
    out[0] = m2B60[2] | 0x80000000;
    out[1] = 0x000F02C0;
    mtx44_to_shader_constants(out + 2, projection, 0x00FF02C1);          // 0x00115108
    out[20] = m2B58[2] | 0x80000000;
    out[21] = 0x000F02C0;
    mtx34_to_shader_constants(out + 22, view, 0x00BF02C1);               // 0x001150CC
    drawer_told::tellRows(m2B60[2], projection, 4);
    drawer_told::tellRows(m2B58[2], view, 3);
    return at + 0x90;
}

namespace {

// A cursor where the current block is written next, for a layer drawn there and then.
gpu::CommandCursor beginList() {
    gpu::endList();   // 0x005FFDC0
    uint32_t at = 0;
    gpu::query(0x208, &at);
    return gpu::CommandCursor(at);
}

}  // namespace

// 0x003BB918 to 0x003BBA3C
void RenderSingleton::drawAlone(RenderSingleton* rs, const ModelInstance* instance, const float* view, const float* projection) {
    if (!rs)   // FIX (A)
        originalFaults(0x003BB930, "no render singleton to draw a model alone: written through null");
    rs->beginMeshes();
    rs->layerView = view;
    clearLastScreen(2, false);   // 0x00323158
    gpu::CommandCursor cursor = beginList();
    rs->drawView(&cursor, view, projection);
    for (int32_t i = 0; i < instance->meshes.ptrNum; ++i)
        static_cast<DrawItem*>(static_cast<MeshDraw*>(instance->meshes.ptrs[i]))->draw(7, cursor);   // slot +0x08
    drawer_told::tellNoOnes();
    cursor.finish();
}

// 0x001321B8
void RenderSingleton::drawLayer0(RenderSingleton* self, int screen) {
    if (!self)   // FIX (A)
        originalFaults(screen == 2 ? 0x00132278 : screen == 0 || screen == 1 ? 0x0013225C : 0x0013220C,
                       "no render singleton: what it draws with read through null");
    RenderSingleton& rs = *self;
    if (screen == 2) {
        rs.list4C = nullptr;
        rs.layerView = rs.cameraSets[0]->usedCamera().view;
        rs.layerList = &rs.lists[1];
        if (!rs.layerList->count || rs.m2C18[6] & 2)
            return;
        gpu::CommandCursor cursor = beginList();
        rs.chooseEye(screen, 0);
        rs.drawView(&cursor);
        rs.drawMeshes(cursor, 1);
        cursor.finish();
        return;
    }
    const EyeView* under = nullptr;
    if (screen == 0 || screen == 1) {
        under = rs.eyeViews[screen];
        rs.list4C = rs.gpuMemory[0];
    }
    rs.chooseEye(screen, 0);
    rs.drawView(nullptr);
    if (!rs.list4C)   // FIX (A): a screen that chooses no list, after the bottom screen's
        originalFaults(0x00132234, "no recorded list: whether it holds anything read through null");
    if (!rs.list4C->recorded)
        return;
    if (under)
        under->layUnder();   // 0x003C1C74
    rs.list4C->play();
}

// 0x001326D8
void RenderSingleton::drawLayer1(RenderSingleton* self, int screen) {
    if (!self)   // FIX (A)
        originalFaults(0x001326E8, "no render singleton: whether it clears read through null");
    RenderSingleton& rs = *self;
    const uint8_t clears = rs.m2C18[4];
    rs.list4C = rs.gpuMemory[1];
    if (!rs.list4C->recorded)
        return;
    rs.chooseEye(screen, 1);
    rs.drawView(nullptr);
    if (clears)
        clearLastScreen(2, false);   // 0x00323158
    rs.list4C->play();
}

// 0x00132784
void RenderSingleton::drawLayer2(RenderSingleton* self, int screen) {
    if (!self)   // FIX (A)
        originalFaults(screen == 2 ? 0x00132850 : 0x001327B0, "no render singleton: what it draws with read through null");
    RenderSingleton& rs = *self;
    Object70BB18* const lights = Object70BB18::sInstance;
    if (screen == 2) {
        rs.list4C = nullptr;
        rs.layerView = rs.cameraSets[2]->usedCamera().view;
        rs.layerList = &rs.lists[4];
        if (rs.layerList->count && !(rs.m2C18[6] & 0x20)) {
            Object70BB18::giveLastRowsFor(lights, rs.cameraSets[2]->usedCamera().view);   // 0x0016C058
            gpu::CommandCursor cursor = beginList();
            rs.chooseEye(screen, 2);
            rs.drawView(&cursor);
            rs.drawMeshes(cursor, 5);
            cursor.finish();
        }
        Object70BB18::endLayers(lights);   // 0x0016AA24
        return;
    }
    rs.list4C = rs.gpuMemory[2];
    if (rs.list4C->recorded) {
        rs.chooseEye(screen, 2);
        rs.drawView(nullptr);
        rs.list4C->play();
    }
    if (screen == 0)
        Object70BB18::waitForTable(lights);
}

// 0x0012F77C
RenderSingleton* RenderSingleton::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(RenderSingleton));   // 0x0010CEE0
        if (!block)
            originalFaults(0x0010DA88, "no room for the render singleton: its disposer is made at 4");
        RenderSingleton* s = new (block) RenderSingleton(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &s->singletonDisposer;
        sInstance = s;
    }
    return sInstance;
}

// 0x001304A0, the disposer's slot 0 (vtable 0x006EF5A8), past its check.
void RenderSingleton::deleteSingleton_() { notPorted(0x001304A0); }

// 0x00133410
void RenderSingleton::destroy(RenderSingleton* self) {
    self->culling->quitAndWaitDoneThroughSlot24(false);   // slot +0x20
    self->lockB->~CriticalSection();   // 0x0049116C
    self->lockA->~CriticalSection();
}

RenderSingleton::RenderSingleton(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds + 4), delegate(this, &RenderSingleton::onDelegate) {
    // The first pool: each slot linked to the next, then the array over its pointers (0x0010B3EC).
    poolA.array.ptrNum = 0;
    poolA.array.ptrNumMax = 0;
    poolA.array.ptrs = nullptr;
    for (int i = 0; i < 0x1FF; ++i)
        poolA.slots[i].next = &poolA.slots[i + 1];
    poolA.slots[0x1FF].next = nullptr;
    poolA.freeHead = &poolA.slots[0];
    poolA.work = &poolA.slots[0];
    poolA.array.setBuffer(0x200, poolA.pointers);
    for (PointerPool* p : {&poolB, &poolC}) {
        p->array.ptrNum = 0;
        p->array.ptrNumMax = 0;
        p->array.ptrs = nullptr;
        p->array.setBuffer(0x200, p->pointers);
    }
    culling = makeInCurrentHeap<CullingThread>();
    mtx33_from_mtx34(m2B84, kIdentity34);
    lockA.make(address3ds + 0x2BAC);
    lockB.make(address3ds + 0x2BC8);

    for (int i = 0; i < 3; ++i) {
        stereoSets[i] = makeInCurrentHeap<StereoCameraSet>();   // 0x00388254
        cameraSets[i] = makeInCurrentHeap<CameraSet>();         // 0x0026ED38
    }
    for (int i = 0; i < 3; ++i) {
        gpuMemory[i] = makeInCurrentHeap<GpuMemoryObject>();   // null with no room: built all the same
        GpuMemoryObject::build(gpuMemory[i], kGpuMemory[i][0], kGpuMemory[i][1]);
    }

    // The fixed commands and the eight-word header with twelve entries, uploaded to VRAM together.
    uint32_t lists[0x100];
    albw_gfx::record::tell_list_begins();
    uint32_t* end = fixedCommands(lists, 0, 3);   // 0x003CCFF4
    albw_gfx::record::tell_list_ends(&fixedListVram);   // its address is known below, as the state's is
    albw_gfx::record::tell_list_begins();
    tellNoInputs();
    albw_gfx::record::tell_list_ends(&stateListVram);
    end = padList(lists, end, 8);
    end = endCommands(end, true);
    const uint32_t fixedWords = uint32_t(end - lists);
    uint32_t* const state = end;
    state[0] = 0;
    state[1] = 0x000F0201;
    state[2] = 0;
    state[3] = 0x000F0202;
    mem_clear(&state[4], 0x98);   // 0x00110490
    state[5] = 0x823F0203;
    uint32_t* entry = &state[4 + 0x98 / 4];
    for (uint32_t i = 0; i < 12; ++i) {
        entry[0] = i;
        entry[1] = 0x803F0232;
        entry[2] = entry[3] = entry[4] = entry[5] = 0;
        entry += 6;
    }
    end = padList(state, entry, 8);
    end = endCommands(end, true);
    const uint32_t stateWords = uint32_t(end - state);
    const uint32_t bytes = fixedWords * 4 + stateWords * 4;
    GxAllocator* gx = GxAllocator::sInstance;   // 0x0070BB50
    if (!gx)
        originalFaults(0x001B7A10, "no graphics allocator: its VRAM is asked for through null");
    const uint32_t vram = gx->allocateVram(bytes, 0x10, 2);   // 0x001B79FC
    uint32_t next = 0;
    if (fixedWords) {
        fixedListVram = (vram + 15) & ~15u;
        next = fixedListVram + fixedWords * 4;
    } else {
        fixedListVram = 0;
    }
    fixedListWords = fixedWords;
    stateListVram = stateWords ? (next + 15) & ~15u : 0;
    stateListWords = stateWords;
    albw_gfx::record::tell_list_moved(&fixedListVram, fixedListVram);
    albw_gfx::record::tell_list_moved(&stateListVram, stateListVram);
    RenderMgr::uploadToVram(lists, kStackLists3ds, vram, bytes);   // 0x00504ED0

    // The blend and depth commands of a state block of the blend's own, copied to the heap.
    StateBlock blend;   // 0x003CBB00
    blend.m00 = 1;
    blend.m01 = 0;
    blend.m02 = 0;
    blend.m03 = 0xC;
    blend.m05 = 0xD;
    blend.m04 = 0;
    blend.m06 = 0;
    blend.m54 = 1;
    blend.m55 = 0;
    blend.m56 = 2;
    albw_gfx::record::tell_list_begins();
    end = blendCommands(blend, lists, false);   // 0x00561EB4
    end = depthCommands(blend, end, true);      // 0x00562488
    depthList = copyToHeap(lists, finishHeapList(lists, end));
    albw_gfx::record::tell_list_ends(sead::Heap::address3dsOf(depthList.block));
    depthListAt6 = depthList.block + 6;

    // The depth and write mask commands of a block with depth writes and no color writes.
    StateBlock mask;
    mask.m54 = 1;
    mask.m55 = 1;
    mask.m56 = 4;
    mask.m50 = 0;
    albw_gfx::record::tell_list_begins();
    end = depthCommands(mask, lists, true);
    maskList = copyToHeap(lists, finishHeapList(lists, end));
    albw_gfx::record::tell_list_ends(sead::Heap::address3dsOf(maskList.block));
    eyeViews[0] = nullptr;
    eyeViews[1] = nullptr;

    if (!culling)
        originalFaults(0x00133364, "no Culling thread: its vtable is read through null");
    culling->start();   // slot +0x14
    culling->m8C = 0;
    sTail(this);
}

// 0x00133378
void RenderSingleton::tail(RenderSingleton* self) {
    EngineSingleton* engine = EngineSingleton::sInstance;   // 0x00712468
    if (!engine)
        originalFaults(0x00133380, "no engine singleton: its word at +0x1C is read through null");
    // 0x001333C8: the object at +0x1C checked through its slot +0x00, sead's type check, against 0x00726A44 (the game's
    // framework's type, made once behind the guard 0x00726A40); not one, or none, is taken as null.
    AppFramework* const framework = dynamic_cast<AppFramework*>(engine->m1C);
    if (!framework)
        originalFaults(0x001333E8, "the engine singleton's +0x1C is not the game's framework: the delegate is stored "
                                   "through null");
    framework->m18C = &self->delegate;
}

// 0x0012FDB4
void RenderSingleton::onDelegate() { notPorted(0x0012FDB4); }

// 0x001329C4. FIX (A): the original makes the node's place from a null instance as 0 and writes through it; no
// caller passes one.
namespace {

// The argument the start gives 0x002C2D00 for each of its three instances: type 1, mode 1, states of its own, layer
// 0xC4, the model given.
ModelInstanceArg startArg(BchModel* model) {
    ModelInstanceArg a;
    a.resourceName = sead::SafeString("");   // 0x006C57E0
    a.modelName = sead::SafeString("");
    a.model = model;
    a.type = 1;
    a.mode = 1;
    a.ownStates = 1;
    a.layer = 0xC4;
    return a;
}

// The actor whose first model file holds the stencils: the word at 0x006935FC.
constexpr uint32_t kStencilActor = 0x167;

// One stencil instance: model `name` of the actor's first model file, hidden, +0x134 0.0, its layer `layer`.
// FIX (A): with no model file, the original reads its models through null in 0x00533400.
ModelInstance* makeStencil(sead::LoadedResource* file, const char* name, uint8_t layer) {
    BchResource* const res = dynamic_cast<BchResource*>(file);
    if (!res)
        originalFaults(0x0053340C, "no stencil model file: its models read through null");
    ModelInstanceArg a = startArg(findModel(*res, sead::SafeString(name)));   // 0x00533400
    ModelInstance* const inst = createModelInstance(a);   // 0x002C2D00
    inst->m134 = 0;   // 0.0
    inst->flags |= 1;
    inst->setShown(0);   // 0x004CF478
    inst->setLayer(layer);   // slot +0x10
    return inst;
}

}  // namespace

// 0x00132384. FIX (A): with no render manager, no surface file, no camera set, the original reads or writes through
// null (docs/fixes.md).
void RenderSingleton::start() {
    m2C18[6] = 0;   // +0x2C1E
    if (!surface) {
        RenderMgr::LoadArg a;
        a.arg.path = sead::SafeString("");   // 0x006C57E0
        a.arg.alignment = 0x20;
        a.arg.archiveName = sead::SafeString("World");
        a.arg.b34 = 7;
        a.arg.b35 = 2;
        a.arg.b36 = 0xF;
        a.arg.b37 = 0;
        a.arg.b38 = 0;
        a.name = sead::SafeString("Actor/ZSurface.bch");
        a.m4C = 1;
        BchResource* const res = dynamic_cast<BchResource*>(RenderMgr::load(RenderMgr::sInstance, a));   // 0x00504D48
        if (!res)
            originalFaults(0x00132444, "no surface file: its models read through null");
        BchModel* const model = res->models.ptrNum > 0 ? static_cast<BchModel*>(res->models.ptrs[0]) : nullptr;
        ModelInstanceArg ia = startArg(model);
        surface = createModelInstance(ia);   // 0x002C2D00
        surface->setShown(0);   // 0x004CF478
        surface->flags |= 1;
    }
    for (int32_t i = 0; i < 3; ++i) {
        if (!stereoSets[i])
            originalFaults(0x0026ECA0, "no stereo camera set: its eye written through null");
        stereoSets[i]->reset();   // 0x0026EC7C
        if (!cameraSets[i])
            originalFaults(0x0026ECA0, "no camera set: its eye written through null");
        cameraSets[i]->reset();
    }
    if (!stencilSphere) {
        sead::LoadedResource* const file = actorProfile(kStencilActor)->models[0];   // 0x0019B04C
        stencilSphere = makeStencil(file, "StencilSphere", 0xF1);
        stencilPlane = makeStencil(file, "StencilPlane", 0xF2);
    }
}

void RenderSingleton::addInstance(ModelInstance* instance) {
    if (!instance)
        originalFaults(0x001329D8, "no instance: its node read at +0x0C");
    list50.pushBackMember(&instance->singletonNode);
}

// 0x00130B74. FIX (A): no item, or no singleton to link it in, read through null.
void RenderSingleton::listDraw(RenderSingleton* rs, DrawItem* item, bool lock) {
    if (!item)
        originalFaults(0x00130B84, "no item to put in the first draw list: its slot read through null");
    DrawItemSlot& n = item->slots[0];
    if (n.next || n.prev)
        return;
    if (!rs)
        originalFaults(lock ? 0x0010C0CC : 0x0010F1DC, "no render singleton: its first list written through null");
    if (lock)
        rs->lockA->lock();
    rs->lists[0].pushBackMember(&n);
    if (lock)
        rs->lockA->unlock();
}

// 0x001310F4: the first list's count lowered, whichever list the slot named. FIX (A) as above.
void RenderSingleton::unlistDraw(RenderSingleton* rs, DrawItem* item, bool lock) {
    if (!item)
        originalFaults(0x00131104, "no item to take out of the first draw list: its slot read through null");
    DrawItemSlot& n = item->slots[0];
    if (!n.next && !n.prev)
        return;
    if (!rs)
        originalFaults(lock ? 0x0010C0CC : 0x00131158, "no render singleton: its first list's count read through null");
    if (lock)
        rs->lockA->lock();
    if (n.list) {
        n.list = nullptr;
        rs->lists[0].erase(&n);
    }
    if (lock)
        rs->lockA->unlock();
}

// 0x001300D4
namespace {

// 0x0012F7EC and the others like it: the mesh's slot `s` put at the end of list `l` when its node is unlinked. FIX (A):
// no mesh, read through null at `faultAt` (docs/fixes.md).
void addMesh(RenderSingleton* rs, MeshDraw* mesh, int s, int l, uint32_t faultAt) {
    if (!mesh)
        originalFaults(faultAt, "no mesh to put in a draw list: its slot read through null");
    DrawItemSlot& n = mesh->slots[s];
    if (n.next || n.prev)
        return;
    if (!rs)
        originalFaults(0x0010C0CC, "no render singleton: its lock (+0x2BAC) read through null");
    rs->lockA->lock();
    rs->lists[l].pushBackMember(&n);
    rs->lockA->unlock();
}

// 0x0012FBAC and the others like it: the mesh's slot `s` taken out of its list when its node is linked, the count of
// list `l` lowered, whichever list it was in.
void removeMesh(RenderSingleton* rs, MeshDraw* mesh, int s, int l, uint32_t faultAt) {
    if (!mesh)
        originalFaults(faultAt, "no mesh to take out of a draw list: its slot read through null");
    DrawItemSlot& n = mesh->slots[s];
    if (!n.next && !n.prev)
        return;
    if (!rs)
        originalFaults(0x0010C0CC, "no render singleton: its lock (+0x2BAC) read through null");
    rs->lockA->lock();
    if (n.list) {
        n.list = nullptr;
        n.erase_();
        --rs->lists[l].count;
    }
    rs->lockA->unlock();
}

}  // namespace

void RenderSingleton::addToList1(RenderSingleton* rs, MeshDraw* m) { addMesh(rs, m, 1, 1, 0x0012F7F8); }
void RenderSingleton::removeFromList1(RenderSingleton* rs, MeshDraw* m) { removeMesh(rs, m, 1, 1, 0x0012FBB8); }
void RenderSingleton::addToList2(RenderSingleton* rs, MeshDraw* m) { addMesh(rs, m, 3, 2, 0x0013004C); }
void RenderSingleton::removeFromList2(RenderSingleton* rs, MeshDraw* m) { removeMesh(rs, m, 3, 2, 0x001302B4); }
void RenderSingleton::addToList3(RenderSingleton* rs, MeshDraw* m) { addMesh(rs, m, 4, 3, 0x00130784); }
void RenderSingleton::removeFromList3(RenderSingleton* rs, MeshDraw* m) { removeMesh(rs, m, 4, 3, 0x0013093C); }
void RenderSingleton::addToList4(RenderSingleton* rs, MeshDraw* m) { addMesh(rs, m, 5, 4, 0x001306F0); }
void RenderSingleton::removeFromList4(RenderSingleton* rs, MeshDraw* m) { removeMesh(rs, m, 5, 4, 0x001308C8); }

// 0x0012F880. FIX (A): with no render singleton the array is read through null (docs/fixes.md).
void RenderSingleton::addToDraw(RenderSingleton* rs, MeshDraw* mesh, int32_t lock) {
    if (!rs)
        originalFaults(lock ? 0x0010C0CC : 0x0012F8B0, "no render singleton to give a mesh to draw: read through null");
    if (lock)
        rs->lockA->lock();
    rs->poolB.array.pushBack(static_cast<DrawItem*>(mesh));
    if (lock)
        rs->lockA->unlock();
}

// 0x0051E6D0
bool RenderSingleton::ballInView(const RenderSingleton* self, const float place[3], float radius) {
    if (!self)
        originalFaults(0x0051E6DC, "no render singleton: how many planes its view has read through null");
    const H3dCullView& view = self->views[0];
    for (uint32_t i = 0; i < view.planeCount; ++i) {
        const float* const p = view.planes[i];
        if (radius < (p[1] * place[1] + p[2] * place[2]) + (p[3] + p[0] * place[0]))
            return false;
    }
    return true;
}

PoolSlot* RenderSingleton::takeSlot(ModelInstance* instance) {
    SlotPool& p = poolA;
    if (p.array.ptrNum >= p.array.ptrNumMax)
        return nullptr;
    PoolSlot* const slot = p.freeHead;
    if (slot) {
        p.freeHead = slot->next;
        slot->taken.instance = instance;
        slot->taken.leaving = 0;
    }
    if (p.array.ptrNum < p.array.ptrNumMax)
        p.array.ptrs[p.array.ptrNum++] = slot;
    return slot;
}

}  // namespace display
}  // namespace albw
