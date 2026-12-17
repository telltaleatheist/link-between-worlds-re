// The game's framework object and main's start, decompiled by hand.
#include "game/app/app_framework.h"

#include "game/app/resource_root.h"
#include "game/common/not_ported.h"
#include "game/graphics/gx_allocator.h"
#include "game/sdk/gx.h"
#include "game/sdk/os_memory.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"

namespace albw {

namespace {
constexpr uint32_t kRootHeapMemoryAddress = 0x08040000;   // in the 3DS application heap
constexpr uint32_t kRootHeapMemorySize = 0x20000;
constexpr uint32_t kHeapBeforeMain = 0x60000;             // the heap made before main (os_memory.cpp)
}  // namespace

// 0x00102070
AppFramework::AppFramework(const CreateArg& arg) : sead::Framework105C64(arg) {}

AppFramework::~AppFramework() {
    notPorted(0x0054D2A8);
}

// 0x00100F68 main, to the framework's run at 0x00101288
StartUp runStartUp() {
    const uint32_t freeMemory = nn::os::GetAppMemorySize() - nn::os::GetUsingMemorySize() - kHeapBeforeMain;
    nn::os::SetDeviceMemorySize(freeMemory & ~0xFFFu);

    sead::Framework::InitializeArg initArg;
    initArg.heapSize = nn::os::GetDeviceMemorySize();
    sead::GameFramework::initialize(initArg);   // through 0x00105C5C and 0x00105C60, which only pass it on

    sead::Heap* rootHeapMemory =
        sead::ExpHeap::create(kRootHeapMemoryAddress, kRootHeapMemorySize, "RootHeapMemory", false);
    sead::HeapMgr::sRootHeaps.pushBack(rootHeapMemory);
    sead::Heap* root = sead::HeapMgr::sRootHeaps.count > 0 ? sead::HeapMgr::sRootHeaps.items[0] : nullptr;

    StartUp made;
    made.frameworkHeap = sead::ExpHeap::create(0, "Framework", root, 1, false);
    if (!made.frameworkHeap)
        originalFaults(0x00101130, "no room for the Framework heap: it is shrunk through a null pointer");
    {
        sead::ScopedCurrentHeapSetter current(made.frameworkHeap);
        GxAllocator::createInstance(nullptr);
    }

    sead::GameFrameworkCtr::CreateArg arg;
    arg.m00 = 0xF0;
    arg.m04 = 0x190;
    arg.m08 = 0xF0;
    arg.m24 = 0.0f;
    arg.m28 = 0.0f;
    arg.m2C = 0.0f;
    arg.m30 = 1.0f;
    arg.allocator = GxAllocator::sInstance;
    arg.m44 = 0x8D62;   // GL_RGB565's number
    made.framework = game_new_in<AppFramework>(made.frameworkHeap, 4, arg);
    made.frameworkHeap->adjust();

    made.graphicSystemHeap = sead::ExpHeap::create(0, "GraphicSystem", root, 1, false);
    GxAllocator::sInstance->fcramHeap = made.graphicSystemHeap;
    // Here main calls the framework's slot +0x98 (0x00322CF4) with "GraphicSystem" and the two screens' sizes (400 by
    // 240, 320 by 240): the GPU's memory manager, not ported, skipped (docs/native-objects.md, "The start-up").
    AppFramework::selectDisplayMode(false);
    if (!made.graphicSystemHeap)
        originalFaults(0x001011BC, "no room for the GraphicSystem heap: it is shrunk through a null pointer");
    made.graphicSystemHeap->adjust();
    GxAllocator::sInstance->fcramHeap = nullptr;
    {
        sead::ScopedCurrentHeapSetter current(root);
        ResourceRoot::createInstance(root);
        Singleton007125B0::createInstance(root);
        Singleton00712588::createInstance(root);
        gSingleton00712588At00712470 = Singleton00712588::sInstance;
        // Here main calls 0x00103230 with no heap: the sound system's start, not ported, skipped.
    }
    return made;
}

// 0x00101288
void runFramework(StartUp& made) {
    sead::Heap* root = sead::HeapMgr::sRootHeaps.count > 0 ? sead::HeapMgr::sRootHeaps.items[0] : nullptr;
    made.framework->run(root, made.runArg, made.runArg2.m00, made.runArg2.m04);
}

// 0x00103198
void AppFramework::selectDisplayMode(bool second) {
    nn::gx::setDisplayMode(second ? 0x702 : 0x700);
}

}  // namespace albw
