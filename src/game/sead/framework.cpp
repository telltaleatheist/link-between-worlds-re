// sead's framework: the start-up and the framework's constructors, decompiled by hand.
#include "game/sead/framework.h"

#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/sead/heap.h"
#include "game/sead/method_tree.h"
#include "game/sead/random.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/task_mgr.h"
#include "game/sead/thread.h"

namespace sead {

namespace {

Framework1097FC* sFramework1097FC;   // 0x00714FA8

Heap* firstRootHeap() {   // inlined at each use: the first root heap, or none
    return HeapMgr::sRootHeaps.count > 0 ? HeapMgr::sRootHeaps.items[0] : nullptr;
}

// One manager's heap made inside `parent` from all its free space, the manager made there with it current, and the
// heap shrunk to what it holds (inlined twice in 0x0010B480).
template <class Mgr>
void createManagerHeap(Heap* parent, const char* name, uint32_t adjustCall) {
    Heap* heap = ExpHeap::create(parent->getMaxAllocatableSize(4), name, parent, 1, false);
    if (!heap)
        albw::originalFaults(adjustCall, "no room for a manager's heap: it is shrunk through a null pointer");
    {
        ScopedCurrentHeapSetter current(heap);
        Mgr::createInstance(heap);
        heap->adjust();
    }
}

}  // namespace

// 0x0010CDB8 sead::Framework::initialize
void Framework::initialize(const InitializeArg& arg) {
    if (arg.arena)
        HeapMgr::initialize(arg.arena);
    else
        HeapMgr::initialize(arg.heapSize);
    Heap* root = firstRootHeap();
    Heap* heap = ExpHeap::create(0, "sead::ThreadMgr", root, 1, false);
    ThreadMgr::createInstance(heap);
    ThreadMgr::instance()->initMainThread(heap);
    heap->adjust();
    GlobalRandom::createInstance(root);
}

// 0x0010B480 sead::GameFramework::initialize
void GameFramework::initialize(const InitializeArg& arg) {
    Framework::initialize(arg);
    Heap* root = firstRootHeap();
    if (!root)
        albw::originalFaults(0x0010B4AC, "no root heap: its free space is asked through a null pointer");
    Heap* systemManagers = ExpHeap::create(root->getMaxAllocatableSize(4), "sead::SystemManagers", root, 1, false);
    if (!systemManagers)
        albw::originalFaults(0x0010B4E8, "no room for sead::SystemManagers: its free space is asked through null");
    createManagerHeap<ResourceMgr>(systemManagers, "sead::ResourceMgr", 0x0010B550);
    createManagerHeap<FileDeviceMgr>(systemManagers, "sead::FileDeviceMgr", 0x0010B5C8);
    systemManagers->adjust();
}

// 0x0010DA3C sead::Framework::Framework
Framework::Framework() = default;

// 0x0010CA4C sead::GameFramework::GameFramework
GameFramework::GameFramework() : m48(callback10D3D0) {}

void GameFramework::callback10D3D0(int32_t) {
    albw::notPorted(0x0010D3D0);
}

// 0x0010BF5C
ScreenSetup::ScreenSetup() : m20(this), m3C(this) {}

// 0x0010B880 sead::GameFrameworkCtr::GameFrameworkCtr: the two ticks are read one after the other.
GameFrameworkCtr::GameFrameworkCtr(const CreateArg& arg) : createArg(arg) {
    tickB0 = nn::os::GetSystemTick();
    tickB8 = nn::os::GetSystemTick();
}

// 0x001097FC
Framework1097FC::Framework1097FC(const CreateArg& arg) : GameFrameworkCtr(arg) {
    tick150 = nn::os::GetSystemTick();
    sFramework1097FC = this;
}

Framework1097FC* Framework1097FC::instance() { return sFramework1097FC; }

// 0x004A12E0
void Framework105C64::run(Heap* rootHeap, const TaskCreateArg& createArg, uint32_t stackSize, int32_t priority) {
    slot28();
    Heap* heap = ExpHeap::create(0, "sead::MethodTreeMgr", rootHeap, 1, false);   // the text at 0x004A13B4
    methodTreeMgr = createMethodTreeMgr(heap);
    if (!heap)
        albw::originalFaults(0x004A1350, "no room for the method tree manager's heap: it is shrunk through a null pointer");
    heap->adjust();
    methodTreeHeap = heap;
    TaskMgr::InitializeArg arg;
    arg.createArg = &createArg;
    arg.heap = rootHeap;
    arg.framework = this;
    if (stackSize != 0)
        arg.stackSize = stackSize;
    if (priority != -1)
        arg.priority = priority;
    taskMgr = TaskMgr::create(arg);
}   // the original goes on to slot +0x2C (0x00496678): not ported yet


// 0x0049AE90
MethodTreeMgr* Framework105C64::createMethodTreeMgr(Heap* heap) { return MethodTreeMgr49546C::create(heap); }

}  // namespace sead
