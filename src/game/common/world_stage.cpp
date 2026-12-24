// A stage made ready and dropped (world_stage.h), decompiled by hand. docs/world-frame.md, "A stage made ready" and "A stage dropped".
#include "game/common/world_stage.h"

#include "game/actor/actor_profile.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/app/streetpass.h"
#include "game/collision/file_tree.h"
#include "game/common/actors.h"
#include "game/common/camera_area.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/demo/demo.h"
#include "game/effect/effect_holder.h"
#include "game/effect/effect_system.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/shadow_shapes.h"
#include "game/sead/exp_heap.h"
#include "game/sound/sound_system.h"

namespace albw {

ArrivalParts gArrivalParts = {
    [](Object00711010*) { notPorted(0x001DCD9C); },
    [](StreetPassMgr*) { notPorted(0x004C65B8); },
    [](Object0070C8E0* map) { map->makeStage(); },
    Object00711010::putLink,
    [](StreetPassMgr*) { notPorted(0x004C6838); },
    [] { notPorted(0x004B1A6C); },
    [](Demo*) { notPorted(0x004B0A0C); },
    [](Object007142C8*) { notPorted(0x00519594); },
    [](SaveData*) { notPorted(0x004C40E8); },
    [](const Room& room) { sound::SoundSystem::stageMade(sound::SoundSystem::sInstance, room); },
    [] { sound::SoundSystem::stageEntered(sound::SoundSystem::sInstance); },
    [](StreetPassMgr*) { notPorted(0x004C77C8); },
    [] { sound::SoundSystem::stageLeft(sound::SoundSystem::sInstance); },
    [](Object007142C8*) { notPorted(0x0051C900); },
    [](Demo*) { notPorted(0x00122DC0); },
    [](GameThread*) { notPorted(0x0025D4F4); },
};

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "an object the stage needs is not there: used through null");
    return *object;
}

constexpr uint32_t kFissuresOpen = 0x1FE;   // the save's flag

// Whether the walls of a place of this kind have their fissures: in the fields and their like once the story has opened them, in
// every other from the start.
bool fissuresIn(int32_t kind) {
    switch (kind) {
    case 0:
    case 2:
    case 4:
    case 8:
    case 0x26:
        return there(Object0070B728::sInstance, 0x00584BB0).flag(kFissuresOpen);   // 0x00584B94
    default:
        return true;
    }
}

bool isDungeon(int32_t kind) { return static_cast<uint32_t>(kind) - 9 <= 0xC; }

}  // namespace

// --- the stage made ready ---

// 0x004EE8DC
void Object00709DF8::prepareStage() {
    m60 = 1;
    m78[2] = 0;
    if (next.kind != -1) {
        room = next;
        next.kind = -1;
        there(Object0070C8E0::sInstance, 0x00582278).row(room.kind, room.number);   // its answer is not used
    }

    // The stage's own memory: all there is, or halves, for this field and the next one walked to.
    const bool two = walkedBetween(&room);
    sead::Heap& all = there(sead::HeapMgr::getCurrentHeap(), two ? 0x004EE950 : 0x004EE9E8);
    const uint32_t size = static_cast<uint32_t>(all.getMaxAllocatableSize(0x80));
    if (two) {
        const uint32_t each = (size >> 1) - 0x40;
        memory[0] = sead::ExpHeap::create(each, "TaskStage0", &all, 1, false);
        memory[1] = sead::ExpHeap::create(each, "TaskStage1", &all, 1, false);
    } else {
        memory[0] = memory[1] = sead::ExpHeap::create(size - 0x40, "TaskStage01", &all, 1, false);
    }
    const bool fissures = fissuresIn(room.kind);
    gFissures = there(EngineSingleton::sInstance, 0x004EEA54).m25 != 3 && fissures;
    m6A = 0;

    const ArrivalParts& parts = gArrivalParts;
    const sead::ScopedCurrentHeapSetter current(memory[0]);
    parts.makeLinkModels(Object00711010::sInstance);
    Object0070C8E0& map = there(Object0070C8E0::sInstance, 0x00582278);
    const sead::SafeString& name = there(map.row(room.kind, room.number), 0x004EEAAC).name;
    name.assureTermination();
    sead::FormatFixedSafeString<256> archive("%s.szs", name.cstr());
    there(ResourceRoot::sInstance, 0x001E0750).makeBootRecord(4, archive);
    there(display::AssetSingleton::sInstance, 0x00271724).prepareStage(room);
    if (StreetPassMgr::sPlay)
        parts.beginBattle(StreetPassMgr::sPlay);
    Object00706E20::makeStageShared(Object00706E20::sInstance);
    there(CameraAreas::sInstance, 0x00394794).clear();
    CameraValues::takeStage(CameraValues::sInstance);
    parts.makePlace(&map);
    parts.putLink(Object00711010::sInstance, map.m10, map.m28);
    there(PlayCamera::sInstance, 0x004ED2FC).placeForStage();
    if (StreetPassMgr::sPlay)
        parts.placeShadowLink(StreetPassMgr::sPlay);
    if (object00709DF8Is8Or26()) {
        parts.clearDemo();
        parts.makeDemo(Demo::sInstance);
    }
    there(Object0070ADB0::sInstance, 0x004CCFF4).pitch = 0.0f;   // 0x004CCFF0
    parts.makeMenus(Object007142C8::sInstance);
    if (room.kind == 8 && room.number == 8)
        parts.keepSave(SaveData::sInstance);
    Object70A500::startLinks(Object70A500::sInstance, false);
    parts.makeSound(room);
    if (room.kind == 0 && room.number == 0x2A) {
        there(sead::TaskRender::sInstance, 0x004EEC0C).m211 = 1;
        EngineSingleton::sInstance->clearBottom(true);
    }
    if (room.kind == 5 && room.number == 9)
        there(display::ShadowShapes::sInstance, 0x004EEC38).m151 = 1;
    m60 = 0;
    m65 = 1;
}

// 0x004C457C
void Object00706E20::makeStageShared(Object00706E20* self) {
    StageShared* const made = game_new<StageShared>();   // 0x0010BAB4
    there(self, 0x004C45BC).stageShared = made;
}

// 0x003280C4
void CameraValues::takeStage(CameraValues* self) {
    const Room& room = there(Object00709DF8::sInstance, 0x003280CC).room;
    CameraValues& values = there(self, 0x003280DC);
    if (static_cast<uint32_t>(static_cast<int32_t>(room.kind)) >= 0x40)   // FIX (A): docs/fixes.md
        originalFaults(0x003280DC, "a kind outside the 64 with camera values: what lies past their table is read as one");
    const sead::ObjArray<CameraRow>& rows = values.rows[room.kind];
    const CameraRow* const row = static_cast<uint32_t>(rows.size()) > static_cast<uint32_t>(room.number) ? rows.at(room.number) : nullptr;
    values.now = there(row, 0x003280F4);
}

// 0x004C8DE8
void Object70A500::startLinks(Object70A500* self, bool keepCounters) {
    Object70A500& links = there(self, 0x004C8DF0);
    links.m298 = 1;
    if (!keepCounters)
        return;
    if (PoolCounters* const counters = there(links.pool40, 0x004C8E00).counters)
        counters->held = &links.quiet;
}

// --- the stage dropped ---

// 0x004EFCE8
void Object00709DF8::dropStage() {
    const ArrivalParts& parts = gArrivalParts;
    m60 = 1;
    m66 = 0;
    there(display::ShadowShapes::sInstance, 0x001B9674).dropStage();
    Object70A500::stopLinks(Object70A500::sInstance);
    there(display::AssetSingleton::sInstance, 0x002738E4).dropStage(0);
    Object00706CC8& waits = there(Object00706CC8::sInstance, 0x004EFD34);
    waits.entries.clear();
    waits.ending.ptrNum = 0;
    there(Object00706E20::sInstance, 0x0052FD88).dropStage();
    there(Object0070C8E0::sInstance, 0x004AD92C).dropStage();
    if (StreetPassMgr::sPlay)
        parts.endBattle(StreetPassMgr::sPlay);
    there(Object0070B728::sInstance, 0x004CD4E0).dropStage();   // 0x004CE004
    parts.dropSound();
    parts.dropMenus(Object007142C8::sInstance);
    if (Demo::sInstance)
        parts.dropDemo(Demo::sInstance);
    dropActorGroup(1);
    memory[0] = nullptr;
    memory[1] = nullptr;
    mD4 = nullptr;
    roomD8.kind = -1;
    there(there(effect::EffectHolder::sInstance, 0x003F7D70).system, 0x001104A8).clear();
    there(sead::TaskRender::sInstance, 0x004EFE00).m211 = 0;
    there(EngineSingleton::sInstance, 0x0014AC28).clearBottom(false);
    display::ShadowShapes::sInstance->m151 = 0;
}

// 0x004C5AF0, with 0x004C4870
void Object00706E20::dropStage() {
    sendAway(0, 0);
    deleteMarked();
    stageShared = nullptr;
}

// 0x004C45C4, with 0x004C5080, which runs on into 0x004C4674
void Object00706E20::deleteMarked() {
    queueCount = 0;
    queueFirst = 0;
    for (sead::ListNode *node = fresh.front(), *after; node != fresh.end(); node = after) {
        after = node->next;
        fresh.erase(node);
        gone.pushBack(node);
    }
    for (sead::ListNode *node = living.front(), *after; node != living.end(); node = after) {
        after = node->next;
        if (static_cast<sead::TListNode<Actor>*>(node)->data->m2D7 == 0)
            continue;
        living.erase(node);
        gone.pushBack(node);
    }
    deleteGone();
}

// 0x004AD918
void Object0070C8E0::dropStage() {
    if (bch772C) {
        bch7728 = nullptr;
        bch772C = nullptr;
    }
    if (isDungeon(there(Object00709DF8::sInstance, 0x004AD950).room.kind))
        for (int32_t i = 0; i < placeFlags.size(); ++i) {
            PlaceFlagList& list = there(placeFlags.at(i), 0x004AD980);
            for (int32_t k = 0; k < static_cast<int32_t>(list.count); ++k)
                (&there(list.flags, 0x004AD9B4))[k] = PlaceFlags();
        }
    stage = nullptr;
}

// 0x004C90CC
void Object70A500::stopLinks(Object70A500* self) {
    Object70A500& links = there(self, 0x004C90D0);
    links.m298 = 0;
    if (PoolCounters* const counters = there(links.pool40, 0x004C90D8).counters)
        counters->held = nullptr;
}

// --- the task of the stage ---

// 0x00518CCC
TaskStage::TaskStage(const sead::TaskFactoryArg& arg, uint32_t address3ds) : Task48D088(arg, "TaskStage", address3ds) {
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();   // 0x002DF3E4
}

void TaskStage::prepare() {
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();
    Object00709DF8& world = there(Object00709DF8::sInstance, 0x00518C78);
    const bool two = Object00709DF8::walkedBetween(world.next.kind == -1 ? &world.room : &world.next);
    there(ResourceRoot::sInstance, 0x001E0F10).openStages(two);
    world.prepareStage();
}

void TaskStage::enter() {
    there(EngineSingleton::sInstance, 0x0014A990).m24 = 0;   // 0x0014A98C
    gArrivalParts.enterSound();
}

void TaskStage::exit() {
    there(display::RenderSingleton::sInstance, 0x00518BE4).poolB.array.ptrNum = 0;
    there(Object00709DF8::sInstance, 0x004EFCFC).dropStage();
    there(Singleton007125B0::sInstance, 0x0049F68C).endThreads();
    EngineSingleton& engine = there(EngineSingleton::sInstance, 0x0014AC20);
    engine.m24 = 1;   // 0x0014AC1C
    engine.clearScreens(true);
}

void TaskStage::slot58() { there(Singleton00712588::sInstance, 0x002DF5C4).clearM16(); }

// 0x001E252C
void Singleton007125B0::endThreads() {
    while (sead::ListNode* const node = list20.popFront())
        gArrivalParts.endThread(static_cast<sead::TListNode<GameThread>*>(node)->data);
}

}  // namespace albw
