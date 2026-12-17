// The game's framework object and main's start, decompiled by hand.
#include "game/app/app_framework.h"

#include "game/common/not_ported.h"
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

// 0x00100F68 main, to 0x00101140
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
        // 0x00101E00(nullptr): the graphics system's singleton made in the current heap. Not ported; skipped
        // (docs/native-objects.md, "The start-up").
    }

    sead::GameFrameworkCtr::CreateArg arg;
    arg.m00 = 0xF0;
    arg.m04 = 0x190;
    arg.m08 = 0xF0;
    arg.m24 = 0.0f;
    arg.m28 = 0.0f;
    arg.m2C = 0.0f;
    arg.m30 = 1.0f;
    arg.m3C = 0;        // [0x0070BB50]: the graphics singleton 0x00101E00 would have made
    arg.m44 = 0x8D62;   // GL_RGB565's number
    made.framework = game_new_in<AppFramework>(made.frameworkHeap, 4, arg);
    made.frameworkHeap->adjust();
    return made;
}

}  // namespace albw
