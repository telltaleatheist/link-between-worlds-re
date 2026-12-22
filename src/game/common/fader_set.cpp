// The fader set at 0x00712450 (fader_set.h), decompiled by hand.
#include "game/common/fader_set.h"

#include <new>

#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/common/fader_tasks.h"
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
    : singletonDisposer(disposerHeap, address3ds), listNext(&listNext), listPrev(&listNext) {}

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
    if (listCount > 0)
        return nullptr;
    auto* fader = static_cast<FaderTaskBase*>(tasks[i]);
    fader->reset();
    if (!EngineSingleton::sInstance)
        originalFaults(0x0014A3B0, "no engine singleton: the framework is read through null");
    static_cast<AppFramework*>(EngineSingleton::sInstance->m1C)->m168 |= 7;
    return i == 12 ? nullptr : fader;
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

}  // namespace albw
