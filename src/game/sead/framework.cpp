// sead's framework: the start-up and the framework's constructors, decompiled by hand.
#include "game/sead/framework.h"

#include <new>

#include "game/app/main_singletons.h"
#include "game/common/not_ported.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/controller_mgr.h"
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

// 0x0010D3D0
void GameFramework::callback10D3D0(int32_t enter) {
    albw::display::DisplayState* d = albw::display::DisplayState::sInstance;
    if (!d)
        albw::originalFaults(enter ? 0x0010E0E8 : 0x0010E160, "no display state: its lock is read through null");
    if (enter)
        d->acquire();
    else
        d->release();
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
    startRun(rootHeap, createArg, stackSize, priority);
    runLoop();   // slot +0x2C, at 0x004A13A8
}

void Framework105C64::startRun(Heap* rootHeap, const TaskCreateArg& createArg, uint32_t stackSize, int32_t priority) {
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
}

// 0x00496678
void Framework105C64::runLoop() {
    waitForFirstTask();   // slot +0x58
    mainLoop();           // slot +0x60
}

// 0x0048E7E4
void Framework105C64::waitForFirstTask() {
    const int64_t rateTimes10 = nn::os::kTicksPerSecond * 10;   // 0x00715458's 64 bits times 10
    for (;;) {
        albw::display::DisplayState* display = albw::display::DisplayState::sInstance;
        if (!display)
            albw::originalFaults(0x0010E0E8, "no display state: its lock is read through null");
        display->acquire();   // 0x0010E0E0
        if (!taskMgr)
            albw::originalFaults(0x003CD8F4, "no task manager: its lock is read through null");
        taskMgr->beforeCalc();   // 0x0049D1E8
        taskMgr->afterCalc();    // 0x0049D8E0
        display->release();      // 0x0010E15C
        if (taskMgr->m94 || m28)
            break;
        Thread::sleep(rateTimes10 / 1000);   // 10 ms: 0x0011624C (C's signed 64-bit division), then 0x0049BCF4
    }
    if (!methodTreeMgr)
        albw::originalFaults(0x0048E854, "no method tree manager: its slot +0x18 is read through null");
    methodTreeMgr->pauseAll(false);   // slot +0x18
    if (!m28)
        m28 = 1;
}

// 0x0049AD58
void Framework105C64::mainLoop() {
    mA0 = static_cast<uint32_t>(albw::gpu::vblankCount(0x402));   // 0x005FF6E4
    tickB0 = nn::os::GetSystemTick();   // svc 0x28
    tickB8 = nn::os::GetSystemTick();
    for (;;)
        frame();   // slot +0x64
}

// 0x0049A944
void Framework105C64::frame() { albw::notPorted(0x0049A944); }

// 0x00496734
void Framework105C64::calc() {
    if (!taskMgr)
        albw::originalFaults(0x003CD8F4, "no task manager: its lock is read through null");
    if (!methodTreeMgr)
        albw::originalFaults(0x00490B68, "no method tree manager: the calc tree's lock is read near null");
    taskMgr->beforeCalc();                                               // 0x0049D1E8
    static_cast<MethodTreeMgr49A188*>(methodTreeMgr)->rootCalc.call();   // 0x0049A010
    taskMgr->afterCalc();                                                // 0x0049D8E0
}

// 0x0048E670
void Framework105C64::makeSystemTasks(TaskBase* root, const SystemTaskArg& arg) {
    makeInputTask(root);                   // slot +0x38
    makeSingleton00716638(root);           // slot +0x40
    slot44(root);                          // slot +0x44
    slot3C(root, arg.m00);                 // slot +0x3C
    slot48(root, &arg.m08);                // slot +0x48
}

// 0x0048E718
void Framework105C64::makeInputTask(TaskBase* root) {
    albw::ScenePartArg request(2, createControllerMgr);
    request.parent = root;
    TaskCreateArg copy = request;          // 0x00110D44, 0x80 bytes
    copy.callback = ControllerMgr::makeInstance;
    taskMgr->createTask(copy);
}

// 0x0048C18C, which falls into 0x0048C19C
void Framework105C64::makeSingleton00716638(TaskBase* root) {
    Singleton00716638::createInstance(root->made.heaps[root->made.heapIndex]);   // 0x0048C19C, run on into
}

Singleton00716638* Singleton00716638::sInstance = nullptr;
SingletonDisposer<Singleton00716638>* Singleton00716638::sSingletonDisposer_ = nullptr;

// 0x0048C19C
Singleton00716638* Singleton00716638::createInstance(Heap* heap) {
    if (!sInstance) {
        void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(Singleton00716638));
        Singleton00716638* made = block ? new (block) Singleton00716638(heap, Heap::address3ds(block)) : nullptr;
        sSingletonDisposer_ = made ? &made->singletonDisposer : nullptr;
        sInstance = made;
    }
    return sInstance;
}

void Singleton00716638::deleteSingleton_() { albw::notPorted(0x0048C1F8); }


// 0x0049AE90
MethodTreeMgr* Framework105C64::createMethodTreeMgr(Heap* heap) { return MethodTreeMgr49546C::create(heap); }

// 0x0057F3D0
albw::display::ScreenTarget* GameFrameworkCtr::screenTarget(int32_t layer) {
    switch (layer) {
    case 2: case 3: case 4: {
        // sead's DynamicCast to the dual-screen manager (its type record 0x007276C4)
        MethodTreeMgr49A188* trees = dynamic_cast<MethodTreeMgr49A188*>(methodTreeMgr);
        if (!trees)
            albw::originalFaults(layer == 2 ? 0x0057F470 : 0x0057F4D8,
                                 "no dual-screen method tree manager: its screen byte is read through null");
        const uint8_t bottom = layer == 2 ? trees->m390 : trees->m391;
        return bottom ? m120 : m11C;
    }
    case 5: case 6: case 7:
        return m11C;
    case 8: case 9: case 10:
        return m120;
    default:
        return nullptr;
    }
}

// 0x0057FEF0
albw::display::ScreenTarget* Framework105C64::screenTarget(int32_t layer) {
    if (uint32_t(layer - 11) <= 5)
        return m11C;
    return GameFrameworkCtr::screenTarget(layer);
}

}  // namespace sead
