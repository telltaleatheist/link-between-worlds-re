// The world made with everything it holds, and its end (object_00709df8.h, world_objects.h, world_start.h), decompiled by hand.
// docs/world-frame.md, "Made and made ready".
#include "game/common/world_start.h"

#include <cstring>
#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/collision/collision_mgr.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/camera_area.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070b898.h"
#include "game/common/object_0070bb18.h"
#include "game/common/play_camera.h"
#include "game/common/world_kind.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/model_instance.h"
#include "game/sead/heap.h"
#include "game/sead/task_mgr.h"

namespace albw {

WorldParts gWorldParts = {
    [] { display::AssetSingleton::setUpLights(); },
    [](sead::Heap*) { notPorted(0x004C6668); },
    [](CollisionMgr& mgr) { mgr.makeLoader(); },
    [](sead::Heap* heap) { Object00711010::createInstance(heap); },
    Object00711010::makeLink,
    CameraValues::createInstance,
    Object007142C8::createInstance,
    [](Object007142C8* self) {
        if (!self)
            originalFaults(0x00519218, "no windows' owner: written through null");
        self->makeWindows();
    },
    Object0070D858::createInstance,
    [](TaskCourse& task) { albw::prepareCourse(task); },
    [](TaskCourse&) { albw::enterCourse(); },
    [](TaskCourse&) { albw::exitCourse(); },
    Object00711010::leaveLink,
    [](CollisionMgr& mgr) { mgr.dropLoader(); },
};

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "an object the world needs is not there: used through null");
    return *object;
}

// sead's createInstance with the disposer inside: made once, in `heap` (the current heap when null); with no room, none.
template <class T>
void create(sead::Heap* heap) {
    if (T::sInstance)
        return;
    void* const block = sead::allocFromHeap(T::k3dsSize, heap, 4, sizeof(T));   // 0x0010CEE0
    if (!block) {
        T::sSingletonDisposer_ = nullptr;
        return;
    }
    T* const made = new (block) T(heap, sead::Heap::address3ds(block));
    T::sSingletonDisposer_ = &made->singletonDisposer;
    T::sInstance = made;
}

int32_t oneLess(int32_t v) { return static_cast<int32_t>(static_cast<uint32_t>(v) - 1u); }   // the count wraps

}  // namespace

// --- the world ---

// 0x004EEFA0
void Object00709DF8::createInstance(sead::Heap* heap) { create<Object00709DF8>(heap); }

// 0x004EFE54
Object00709DF8::Object00709DF8(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds),
      m60(1),
      m61(1),
      m62(1),
      m65(1),
      listener(address3ds + 0x98, this),
      archiveMaker(this, &Object00709DF8::makeArchive) {}

// 0x004EE6C8
void Object00709DF8::make(sead::TaskMgr& mgr, sead::TaskBase& task, Object00709DF8Part14& scene) {
    const WorldParts& parts = gWorldParts;
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();   // 0x002DF3E4
    m14 = &scene;
    parts.setUpLights();
    if (there(EngineSingleton::sInstance, 0x004EE70C).m25 == 0)
        parts.makeScreens(nullptr);
    CollisionMgr::createInstance(nullptr);
    Object0070B728::createInstance(nullptr);
    Object0070B728::listen(Object0070B728::sInstance, listener);
    Object0070C8E0::createInstance(nullptr);
    Object00706CC8::createInstance(nullptr);
    Object00706E20::createInstance(nullptr);
    there(Object00706E20::sInstance, 0x004C5930).makeHeaps(nullptr);
    display::ModelInstance::sShadowMode = 1;   // for the models made here
    parts.makeLinkModels(nullptr);
    parts.setUpLinkModels(Object00711010::sInstance);
    display::ModelInstance::sShadowMode = -1;
    parts.makeCameraValues(nullptr);
    CameraAreas::createInstance(nullptr);
    PlayCamera::createInstance(nullptr);
    parts.makePlayUi(nullptr);
    parts.setUpPlayUi(Object007142C8::sInstance);
    Object0070ADB0::createInstance(nullptr);
    parts.makeProgress(nullptr);
    SaveData& save = there(SaveData::sInstance, 0x004EE7E0);
    if (there(save.current, 0x004EE7E8).bytes()[0x1600] == 0)
        save.giveCurrent();
    scene.makeScene();
    RunArg arg(2, createTaskCourse);
    arg.parent = &task;
    course = mgr.createTask(arg);
}

// 0x004EFCA0
void Object00709DF8::leave() {
    gWorldParts.leaveLinkModels(Object00711010::sInstance);
    there(Object70BB18::sInstance, 0x0016C708).mFA7 = 1;   // 0x002738B0, 0x0016C704
    Object007142C8::leave();
    Object0070D858::forgetSaved(Object0070D858::sInstance);
}

// 0x004EE86C. The original also has an answer for kind 0x20, which its own first check never lets through.
bool Object00709DF8::walkedBetween(const Room* to) {
    const Room& room = there(to, 0x004EE86C);
    if (room.kind == 0)
        return room.number != 0 && room.number != 0x25 && room.number != 0x2C;
    if (room.kind == 1)
        return room.number != 0 && room.number != 0x26;
    return false;
}

// --- the task of the kind of place ---

// 0x0014B148
TaskCourse::TaskCourse(const sead::TaskFactoryArg& arg, uint32_t address3ds) : Task48D088(arg, "TaskCourse", address3ds) {
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();   // 0x002DF3E4
}
void TaskCourse::prepare() { gWorldParts.prepareCourse(*this); }
void TaskCourse::enter() { gWorldParts.enterCourse(*this); }
void TaskCourse::exit() { gWorldParts.exitCourse(*this); }

// 0x006881E4
void* createTaskCourse(void* arg) {
    const auto* const a = static_cast<const sead::TaskFactoryArg*>(arg);
    void* const block = sead::allocFromHeap(TaskCourse::k3dsSize, a->make->heapForIndex(), 4, sizeof(TaskCourse));   // 0x0010CF28
    return block ? new (block) TaskCourse(*a, sead::Heap::address3ds(block)) : nullptr;
}

// --- the collision ---

// 0x004A90B8
void CollisionMgr::createInstance(sead::Heap* heap) { create<CollisionMgr>(heap); }

// 0x004AB348
CollisionMgr::CollisionMgr(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    gWorldParts.makeCollisionLoader(*this);
}

void CollisionMgr::deleteSingleton_() {
    gWorldParts.dropCollisionLoader(*sInstance);
    sInstance = nullptr;
}

// --- the events ---

// 0x004CD6EC
Object0070B728* Object0070B728::createInstance(sead::Heap* heap) {
    create<Object0070B728>(heap);
    return sInstance;
}

// FIX (A): with no input the original keeps the address 0x4D0.
Object0070B728::Object0070B728(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds),
      mC8(GameInput::sInstance ? &GameInput::sInstance->wrapper(3)->base : nullptr) {
    queues[0].offset = 0x20;
    queues[1].offset = 0x28;
}

// 0x004CD7C8
void Object0070B728::listen(Object0070B728* self, Event::Slot& slot) {
    if (there(EngineSingleton::sInstance, 0x004CD7D0).m25 != 2)
        there(self, 0x0010F1DC).changed.connect(&slot);
}

// 0x004CD878
void Object0070B728::unlisten(Object0070B728*, Event::Slot& slot) { slot.release(); }

// --- the course and the stage ---

int8_t gMapSquares[8][8];
bool gMapSquaresMade;

// 0x001B9688
void makeMapSquares() {
    if (gMapSquaresMade)
        return;
    gMapSquaresMade = true;
    std::memset(gMapSquares, -1, sizeof gMapSquares);
    for (int8_t i = 0; i < kMapAreas; ++i) {
        const MapArea& area = gameTables().mapAreas[i];
        if (area.apart)
            continue;
        gMapSquares[area.row][area.column] = i;
        if (area.wide) {
            gMapSquares[area.row][area.column + 1] = i;
            gMapSquares[area.row + 1][area.column] = i;
            gMapSquares[area.row + 1][area.column + 1] = i;
        }
    }
}

// 0x004AC7EC
void Object0070C8E0::createInstance(sead::Heap* heap) { create<Object0070C8E0>(heap); }

// 0x004ADB44
Object0070C8E0::Object0070C8E0(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    for (int16_t& v : m2E)
        v = -1;
    icons.useNodes(iconMemory, kMostIcons);
    visited.buffer = visitedFloors;
    visited.most = 2;
    placeFlags.setBuffer(0x10, placeFlagPtrs);
    m7ABC = 1;
    makeMapSquares();
    readMapdata();
    readMapIcons();
}

// 0x004ACE20
void Object0070C8E0::readMapIcons() {
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString("Byaml/MapIcon.byaml");
    arg.archiveName = sead::SafeString("World");
    arg.b38 = 1;
    const sead::NamedResource& file = there(ResourceRoot::sInstance->load(arg), 0x004ACEB0);   // 0x001E1EDC
    const ByamlIter top(file.data, file.dataSize);
    const int32_t count = top.getSize();
    for (int32_t i = 0; i < count; ++i) {
        ByamlIter entry;
        const char* name = nullptr;
        if (!top.tryGetIterByIndex(&entry, i) || !entry.tryGetStringByKey(&name, "Name"))
            continue;
        float param[3] = {};
        ByamlIter list;
        if (entry.tryGetIterByKey(&list, "Param"))
            for (int32_t k = 0; k < 3; ++k)
                list.tryGetFloatByIndex(&param[k], k);
        icons.put(sead::SafeString(name), MapIconPlace{{param[1], param[2], param[0]}});
    }
}

// --- what waits ---

Object00706CC8* Object00706CC8::sInstance;
sead::SingletonDisposer<Object00706CC8>* Object00706CC8::sSingletonDisposer_;

// 0x00260D10
void Object00706CC8::createInstance(sead::Heap* heap) { create<Object00706CC8>(heap); }

Object00706CC8::Object00706CC8(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds) {
    ending.setBuffer(kMost, endingPtrs);
}

void Object00706CC8::deleteSingleton_() { sInstance = nullptr; }

// 0x00260E30
void Object00706CC8::step() {
    for (int32_t i = 0; i < ending.size();) {
        Entry* const e = ending.at(i);
        e->ending = oneLess(e->ending);
        if (e->ending > 0) {
            ++i;
            continue;
        }
        const int32_t place = entries.indexOf(e);
        if (place < 0)
            originalFaults(0x00260EEC, "one that ends is not among the rest: the word before their pointers written through");
        entries.eraseAt(place);
        ending.erase(i, 1);
    }
    for (int32_t i = 0; i < entries.size(); ++i) {
        Entry* const e = entries.at(i);
        e->waiting = oneLess(e->waiting);
        if (e->waiting == 0)
            ending.pushBack(e);
    }
}

// --- the camera's numbers and pitch ---

// 0x00328114
void CameraValues::createInstance(sead::Heap* heap) { create<CameraValues>(heap); }

// 0x003281AC
CameraValues::CameraValues(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds),
      now(CameraRow::kStandard),
      flatOwn(CameraRow::kStandard),
      flat(CameraRow::kStandard),
      flatField(CameraRow::kStandard) {
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString("Byaml/CameraParamStage.byaml");
    arg.archiveName = sead::SafeString("World");
    arg.b36 = 0xF;
    arg.b38 = 1;
    const auto& loaded = there(ResourceRoot::sInstance->load(arg), 0x003282FC);   // 0x001E1EDC
    const ByamlIter file(loaded.data, loaded.dataSize);
    flat.read(file, "FlatAppl");
    flatField.read(file, "FlatApplField");
    flatOwn.read(file, "FlatReal");
    const Object0070C8E0& map = there(Object0070C8E0::sInstance, 0x003283E4);
    for (int32_t kind = 0; kind < 0x40; ++kind) {
        const int32_t count = map.kinds[kind].m00;
        if (count > 0)
            rows[kind].allocBuffer(count);
        for (int32_t i = 0; i < count; ++i)
            there(rows[kind].emplaceBack(CameraRow::kStandard), 0x005611AC).read(file, there(map.row(kind, i), 0x0032849C).name.cstr());
    }
}

// --- the camera's pitch ---

Object0070ADB0* Object0070ADB0::sInstance;
sead::SingletonDisposer<Object0070ADB0>* Object0070ADB0::sSingletonDisposer_;

// 0x004CD000
void Object0070ADB0::createInstance(sead::Heap* heap) {
    if (sInstance)
        return;
    void* const block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(Object0070ADB0));   // 0x0010CEE0
    if (!block)
        originalFaults(0x0010DA88, "no room for the camera's pitch: its disposer written at 0x10");
    auto* const made = new (block) Object0070ADB0(heap, sead::Heap::address3ds(block));
    sSingletonDisposer_ = &made->singletonDisposer;
    sInstance = made;
}

Object0070ADB0::Object0070ADB0(sead::Heap* disposerHeap, uint32_t address3ds)
    : singletonDisposer(disposerHeap, address3ds + 0x10),
      own(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds) {}

void Object0070ADB0::deleteSingleton_() {
    sInstance->own.~IDisposer();   // 0x004CD4CC
    sInstance = nullptr;
}

// 0x004CD45C
void Object0070ADB0::step() {
    const PlayCamera* const camera = PlayCamera::sInstance;
    if (!camera || !camera->view) {
        pitch = 1.0f;
        return;
    }
    constexpr int32_t kLeast = 0x1C71C71C;   // 40 degrees; the most is 80
    int32_t angle = static_cast<int32_t>(camera->view->pitch);
    angle = angle > 2 * kLeast ? 2 * kLeast : angle < kLeast ? kLeast : angle;
    pitch = static_cast<float>(angle - kLeast) * 0x1.2p-29f;   // 0x31100000
}

// --- what ends with the scene ---

// 0x0051C60C
void Object007142C8::leave() {
    if (there(EngineSingleton::sInstance, 0x0051C614).m25 == 0)
        Object70B898::dropArchive(Object70B898::sInstance, 8);
}

// 0x00171E8C
void Object0070D858::createInstance(sead::Heap* heap) { create<Object0070D858>(heap); }

void Object0070D858::deleteSingleton_() { sInstance = nullptr; }

// 0x00320D34, 0x00320D48
void Object0070D858::forgetSaved(Object0070D858* self) {
    Object0070D858& o = there(self, 0x00320D34);
    o.m2B4 &= ~1u;
    std::memset(o.m10, 0, sizeof o.m10);   // 0x001164F4
}

}  // namespace albw
