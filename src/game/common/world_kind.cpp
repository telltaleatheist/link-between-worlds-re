// A kind of place made ready and dropped (world_kind.h), decompiled by hand. docs/world-frame.md, "A kind made ready" and "A kind
// dropped".
#include "game/common/world_kind.h"

#include <cstring>
#include <new>

#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070a500.h"
#include "game/common/object_00709df8.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/common/world_stage.h"
#include "game/common/world_start.h"
#include "game/effect/effect_holder.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/render_singleton.h"
#include "game/message/msg_mgr.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/frame_heap.h"
#include "game/sead/task_mgr.h"
#include "game/sound/sound_system.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"

namespace albw {

KindParts gKindParts = {
    [](Object00711010* self) { Object00711010::prepareKind(self); },
    [](Object007142C8*) { notPorted(0x0051A350); },
    [](const Room& room) { sound::SoundSystem::kindMade(sound::SoundSystem::sInstance, room); },
    [] { sound::SoundSystem::kindEntered(sound::SoundSystem::sInstance); },
    [](Object00706E20& actors) { actors.deleteMarked(); },
    [] { sound::SoundSystem::kindDropped(sound::SoundSystem::sInstance); },
    [](Object007142C8*) { notPorted(0x00518D08); },
    [](void*, int32_t) { notPorted(0x002D455C); },
    [](void* block, const sead::TaskFactoryArg& arg) -> sead::TaskBase* { return new (block) TaskStage(arg, sead::Heap::address3ds(block)); },
};

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "an object the kind of place needs is not there: used through null");
    return *object;
}

// The kind's name (0x00120024).
sead::SafeString nameOf(int32_t kind) {
    if (kind < 0 || kind >= 0x40)   // FIX (A): docs/fixes.md
        originalFaults(0x001001A6, "a kind outside the 64 with a name: what lies past their table is read as a text");
    return lightSettingName(kind);
}

// The place the engine was asked for (+0x1138), forgotten there.
Room takeAsked(EngineSingleton& engine) {
    Room room;
    room.kind = static_cast<int8_t>(engine.m1138);
    room.number = static_cast<int32_t>(engine.m113C);
    room.m08 = static_cast<int16_t>(engine.m1140);
    room.m0A = engine.m1142;
    engine.m1138 = 0xFF;
    return room;
}

}  // namespace

// --- the kind made ready ---

// 0x004EECD4
void Object00709DF8::prepareKind() {
    m61 = 1;
    m60 = 1;
    m78[1] = 0;
    EngineSingleton* const engine = EngineSingleton::sInstance;
    if (m62)
        next = takeAsked(there(engine, 0x004EED18));
    const uint8_t what = there(engine, 0x004EED24).m25;
    if (what == 2)
        next = there(m14, 0x004EED40).roomE0;
    else if (what == 3)
        next = there(m14, 0x004EED58).roomBC;
    m62 = 0;
    if (next.kind != -1) {
        room = next;
        next.kind = -1;
        there(Object0070C8E0::sInstance, 0x00582278).row(room.kind, room.number);   // its answer is not used
    }

    captureHeap = nullptr;
    const uint32_t kind = static_cast<uint32_t>(static_cast<int32_t>(room.kind));
    if (kind - 9 <= 0xC || kind - 0x18 <= 2)   // the dungeons and the battles
        captureHeap = sead::FrameHeap::create(0x80200, "CaptureDungeon", there(ResourceRoot::sInstance, 0x004EEDE0).currentHeap, 1, false);

    const sead::SafeString name = nameOf(room.kind);
    name.assureTermination();
    sead::FormatFixedSafeString<256> archive("%s.szs", name.cstr());
    there(ResourceRoot::sInstance, 0x001E0750).makeBootRecord(3, archive);
    effect::EffectHolder::prepareKind(effect::EffectHolder::sInstance, room.kind);
    there(display::AssetSingleton::sInstance, 0x0027231C).prepareKind(room);
    there(Object00706E20::sInstance, 0x004C4764).makeKindHeaps(walkedBetween(&room) || room.kind == 7 || room.kind >= 0x24);
    there(Object0070C8E0::sInstance, 0x004AC01C).makeKindReady();
    gKindParts.makeLinkModels(Object00711010::sInstance);
    there(PlayCamera::sInstance, 0x004ED3B0).setBack();
    const sead::SafeString set = nameOf(room.kind);
    set.assureTermination();
    MsgMgr::prepareKind(MsgMgr::sInstance, set);
    gKindParts.makeMenus(Object007142C8::sInstance);
    gKindParts.makeSound(room);
    room24 = room;
    room3C = room;
    there(display::RenderSingleton::sInstance, 0x004EEF3C).m2C18[2] = 1;
    m61 = 0;
}

// --- the kind dropped ---

// 0x004EE5AC
void Object00709DF8::dropKind() {
    m60 = 1;
    there(display::AssetSingleton::sInstance, 0x0027136C).dropKind();
    Object00706CC8& waits = there(Object00706CC8::sInstance, 0x004EE5D4);
    waits.entries.clear();
    waits.ending.ptrNum = 0;
    Object00711010::dropKind(Object00711010::sInstance);
    there(Object00706E20::sInstance, 0x0052FD88).dropKind();
    there(Object0070C8E0::sInstance, 0x004AB608).dropKind();
    MsgMgr::dropKind(MsgMgr::sInstance);
    there(Object0070B728::sInstance, 0x004CD4E0).dropStage();   // 0x004CD4D0, which runs on into it
    gKindParts.dropSound();
    gKindParts.dropMenus(Object007142C8::sInstance);
    there(there(EngineSingleton::sInstance, 0x004EE66C).backgroundLoad, 0x003AE7CC).waitIdle();
    memory[0] = nullptr;
    memory[1] = nullptr;
    mD4 = nullptr;
    roomD8.kind = -1;
    effect::EffectHolder::dropKind(effect::EffectHolder::sInstance);
    m61 = 1;
}

// 0x001DB518, which runs on into 0x001DB520
void Object00711010::dropKind(Object00711010* self) {
    player::Player* const player = there(self, 0x001DB518).m14;
    const Object00709DF8* const world = Object00709DF8::sInstance;
    const bool own = world && static_cast<uint32_t>(static_cast<int32_t>(world->room.kind)) < 0x20;
    there(player, own ? 0x00255094 : 0x002550B0).part40C.dropKind();
    there(player->m614, 0x001DB53C).m7C = 0;
}

// 0x00255070
void player::PlayerItems::dropKind() {
    if (const Object00709DF8* const world = Object00709DF8::sInstance) {
        const uint32_t kind = static_cast<uint32_t>(static_cast<int32_t>(world->room.kind));
        if (kind < 0x20) {
            m10C[kind] = m24;
            m14C[kind] = m25;
        }
    }
    m24 = 0;
    m25 = 0;
    if (!m20)
        return;
    std::memcpy(mDC, m04, sizeof mDC);
    m28[0x11] = static_cast<int32_t>(m18);
    if (m1C != -1)
        gKindParts.tellPart694(m00, m1C);
    m20 = 0;
}

// 0x004C4364, with 0x004C4870
void Object00706E20::dropKind() {
    sendAway(0, 0);
    gKindParts.dropActors(*this);
    stageShared = nullptr;
    placeFlags = nullptr;
    for (sead::Heap** const heap : {&massUnits, &massHeaps})
        if (*heap) {
            (*heap)->destroy();
            *heap = nullptr;
        }
}

// 0x004AB5F8. The current kind stays (+0x40).
void Object0070C8E0::dropKind() {
    if (states) {
        sead::freeBlock(states);   // 0x0058FA08
        states = nullptr;
        stateCount = 0;
    }
    visited.count = 0;
    visited.first = 0;
    const Object00709DF8& world = there(Object00709DF8::sInstance, 0x004AB63C);
    there(m40, 0x001BAB04).dropCourse(world.room.kind);
    for (int32_t i = 0; i < placeFlags.size(); ++i) {
        PlaceFlagList& list = there(placeFlags.at(i), 0x004AB66C);
        if (list.flags) {
            sead::freeBlock(list.flags);
            list.flags = nullptr;
            list.count = 0;
        }
    }
    placeFlags.ptrNum = 0;
    m7ABE = 0;
}

// --- the task of the kind of place ---

// 0x0014B0D0
void prepareCourse(TaskCourse& task) {
    there(Singleton00712588::sInstance, 0x002DF3E8).setM16();   // 0x002DF3E4
    ResourceRoot& root = there(ResourceRoot::sInstance, 0x001E0F10);
    root.closeSlots(2);   // 0x001E0C38, which runs on into 0x001E0C5C
    root.openSlots(2);
    there(Object00709DF8::sInstance, 0x004EECE8).prepareKind();
    RunArg arg(2, createTaskStage);
    arg.parent = &task;
    task.stage = there(task.taskMgr, 0x0010C0CC).createTask(arg);   // 0x0049D4A0, which runs on into 0x0049D4A8
}

// 0x0014B0C0
void enterCourse() { gKindParts.enterSound(); }

// 0x0014B08C
void exitCourse() {
    there(Object00709DF8::sInstance, 0x004EE5B8).dropKind();
    there(display::RenderSingleton::sInstance, 0x0014B0B0).poolB.array.ptrNum = 0;
}

// 0x00688770
void* createTaskStage(void* arg) {
    const auto* const a = static_cast<const sead::TaskFactoryArg*>(arg);
    void* const block = sead::allocFromHeap(TaskStage::k3dsSize, a->make->heapForIndex(), 4, sizeof(TaskStage));   // 0x0010CF28
    return block ? gKindParts.makeTaskStage(block, *a) : nullptr;
}

}  // namespace albw
