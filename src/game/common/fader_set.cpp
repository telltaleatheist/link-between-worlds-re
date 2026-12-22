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

}  // namespace albw
