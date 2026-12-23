// The game's framework object and main's start, decompiled by hand.
#include "game/app/app_framework.h"

#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/app/game_threads.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/common/object_0070b800.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_frame.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/gpu_start.h"
#include "game/common/not_ported.h"
#include "game/graphics/gx_allocator.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/gx.h"
#include "game/sdk/os_memory.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "game/sead/method_tree.h"
#include "game/sead/task_scene.h"
#include "game/sound/sound_system.h"
#include "platform/gfx/record/draw_record.h"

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

// 0x00322CF4
void AppFramework::initGraphics(sead::Heap* heap, const float top[2], const float bottom[2]) {
    using namespace display;
    if (createArg.allocator) {
        createArg.allocator->m04 = 1;
        gpu::startManagerWith(createArg.allocator);
        createArg.allocator->m04 = 0;
    } else {
        // No allocator in the creation argument: a heap of its own (its size at +0x90) and an object over it that gives
        // the hooks. Its allocate and free are not ported (0x004995A4, 0x00499590).
        sead::ExpHeap* own = sead::ExpHeap::create(createArg.m40, "sead::DefaultGfxMemoryMgrCtr", heap, 1, false);
        FallbackHooks* hooks = game_new_in<FallbackHooks>(own, 4, own);
        if (!hooks)
            originalFaults(0x00322D90, "no room for the hooks object: the original writes through a null pointer");
        hooks->m04 = 1;
        gpu::startManagerWith(hooks);
        hooks->m04 = 0;
    }
    block184 = gpu::makeBlock(0x80, 8);
    for (int i = 0; i < 2; ++i)
        blocks128[i] = gpu::makeBlock(createArg.m34, createArg.m38);
    for (int i = 0; i < 2; ++i) {
        gpu::selectBlock(blocks128[i]);
        gpu::setBlockWord38(&blockCallback);
        gpu::setRecordFlag(-1);
    }
    gpu::selectBlock(blocks128[0]);
    static const uint32_t kTypesA[3] = {0x20000, 0x30000, 0x20000};   // 0x006A4524 and 0x006A4530
    static const uint32_t kTypesB[3] = {0x30000, 0x30000, 0x30000};   // 0x006A453C
    struct Group {
        uint32_t* ids;
        uint32_t select;
        uint32_t count1, count2;
        const uint32_t* types;
    };
    const Group groups[3] = {{buffers130, 0x400, uint32_t(createArg.m00), uint32_t(createArg.m04), kTypesA},
                             {buffers15C, 0x410, uint32_t(createArg.m00), uint32_t(createArg.m04), kTypesA},
                             {buffers13C, 0x401, uint32_t(createArg.m08), uint32_t(createArg.m0C), kTypesB}};
    for (const Group& g : groups) {
        gpu::makeBuffers(3, g.ids);
        gpu::selectActive(g.select);
        for (uint32_t i = 0; i < 3; ++i) {
            gpu::selectBuffer(g.ids[i]);
            gpu::typedBuffer(createArg.m44, g.count1, g.count2, g.types[i]);
        }
    }
    const int32_t w = int32_t(createArg.m00) > int32_t(createArg.m08) ? int32_t(createArg.m00) : int32_t(createArg.m08);
    const int32_t h = int32_t(createArg.m04) > int32_t(createArg.m0C) ? int32_t(createArg.m04) : int32_t(createArg.m0C);
    setUpScreenBuffers(screens, w, h, 0x20000, 3, 0x30000, 3);
    m11C = game_new_in<ScreenTarget>(heap, 4, float(int32_t(createArg.m10)), float(int32_t(createArg.m14)), 240.0f,
                                     400.0f, top, screens);
    m120 = game_new_in<ScreenTarget>(heap, 4, float(int32_t(createArg.m18)), float(int32_t(createArg.m1C)), 240.0f,
                                     320.0f, bottom, screens);
    selectTarget(m11C);
    DisplayState* state = nullptr;
    if (void* block = sead::allocFromHeap(DisplayState::k3dsSize, heap, 4, sizeof(DisplayState)))
        state = new (block) DisplayState(sead::Heap::address3ds(block));
    DisplayState::sInstance = state;
    if (!state)
        originalFaults(0x0049F2CC, "no room for the display state: the original reads it through a null pointer");
    state->updateRenderState();
    for (int i = 0; i < 2; ++i) {
        uint32_t* words = static_cast<uint32_t*>(sead::allocFromHeap(0x80, heap, 4, 0x80));
        if (words) {
            m16C[i].buffer = words;
            m16C[i].m04 = 0x20;
            m16C[i].m00 = 0;
        }
    }
    Pair16C* const pairs[2] = {&m16C[0], &m16C[1]};
    ScreenTarget* const targets[2] = {m11C, m120};
    for (int i = 0; i < 2; ++i) {
        // 0x00561B30 for each target's copy of the setup, for all its buffers and the four words before; the count of
        // words written is kept when the buffer holds it.
        if (!pairs[i]->buffer)
            originalFaults(0x00561B50, "no buffer: the original writes through a null pointer");
        if (!targets[i])
            originalFaults(0x00561B60, "no screen target: the original reads its setup through a null pointer");
        albw_gfx::record::tell_list_begins();
        uint32_t* end = writeScreenCommands(targets[i]->setup, pairs[i]->buffer, 7, true);
        albw_gfx::record::tell_list_ends(pairs[i]->buffer);
        const uint32_t n = uint32_t(end - pairs[i]->buffer);
        if (pairs[i]->m04 >= n)
            pairs[i]->m00 = n;
    }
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
    {
        const float top[2] = {400.0f, 240.0f};      // the two screens' sizes main hands the slot (0x00101188 to 0x00101198)
        const float bottom[2] = {320.0f, 240.0f};
        made.framework->initGraphics(made.graphicSystemHeap, top, bottom);
    }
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
        sound::SoundSystem::createInstance(nullptr);
    }
    return made;
}

// 0x00101288
void runFramework(StartUp& made) {
    sead::Heap* root = sead::HeapMgr::sRootHeaps.count > 0 ? sead::HeapMgr::sRootHeaps.items[0] : nullptr;
    made.framework->run(root, made.runArg, made.runArg2.m00, made.runArg2.m04);
}

void startFramework(StartUp& made) {
    sead::Heap* root = sead::HeapMgr::sRootHeaps.count > 0 ? sead::HeapMgr::sRootHeaps.items[0] : nullptr;
    made.framework->startRun(root, made.runArg, made.runArg2.m00, made.runArg2.m04);
}

// 0x00322460
void AppFramework::frame() {
    display::DisplayState* const display = display::DisplayState::sInstance;
    if (!display)
        originalFaults(0x0010E0E8, "no display state: its lock is read through null");
    display->acquire();
    gpu::selectBlock(blocks128[m148]);
    calc();     // slot +0x6C
    const auto slot = [this](uint32_t address, void (AppFramework::*own)()) {
        if (sFrameSlot)
            sFrameSlot(this, address);
        else
            (this->*own)();
    };
    slot(0x00323180, &AppFramework::drawScreens);   // +0x68
    slot(0x0032259C, &AppFramework::showFrame);
    display->release();
    m158 = 0;
    slot(0x00322880, &AppFramework::waitForRefresh);
    display->acquire();
    if (!m158)
        m158 = 1;
    gpu::selectBlock(blocks128[m148]);
    if (gpu::GpuDriver* driver = gpu::State::instance().driver)   // all of the device memory: no one block of ours
        driver->flushDataCache(nullptr, nn::os::GetDeviceMemoryAddress(), nn::os::GetDeviceMemorySize());
    gpu::startList();
    m148 = 1 - m148;
    gpu::selectBlock(blocks128[m148]);
    m124 = uint32_t(int32_t(m124 + 1) % 3);
    display->release();
    if (m28 == 1 && m14C == 2) {
        if (gpu::GpuDriver* driver = gpu::State::instance().driver)
            driver->showLcds();   // 0x00104914
        m28 = 2;
    }
    if (int32_t(m14C) <= 2)
        ++m14C;
}

// 0x00323164
void AppFramework::calc() {
    Framework105C64::calc();
    Singleton007125B0::sInstance->wakeAll();   // main has made it
}

void (*AppFramework::sFrameSlot)(AppFramework*, uint32_t) = nullptr;

// 0x00323180
void AppFramework::drawScreens() {
    // sead's DynamicCast to the dual-screen manager (its type record 0x0072766C)
    auto* const trees = dynamic_cast<sead::MethodTreeMgr49546C*>(methodTreeMgr);
    display::selectTarget(m11C);
    clearLayer(0xC);
    if (!trees)
        originalFaults(0x00490B68, "no dual-screen method tree manager: its tree's lock is read through null");
    trees->topRootDraw.call();     // 0x0049A020
    copyTop();
    display::selectTarget(m11C);
    clearLayer(0xF);
    trees->rightRootDraw.call();   // 0x00490B58
    copyRight();
    if (!m189) {
        display::selectTarget(m120);
        clearLayer(9);
        trees->btmRootDraw.call();   // 0x0049A018
        copyBottom();
    }
    display::selectTarget(m11C);
}

// 0x00496358
void AppFramework::clearLayer(int32_t layer) {
    if ((layer == 9 && !(m168 & 4)) || (layer == 0xC && !(m168 & 1)) || (layer == 0xF && !(m168 & 2)))
        return;
    display::selectTarget(screenTarget(layer));   // slot +0x18
    const float color[4] = {createArg.m24, createArg.m28, createArg.m2C, createArg.m30};
    display::currentTarget()->clear(7, color, 1.0f, 0);   // 0x0049F3C4
}

namespace {

// This frame's of a screen's three buffers, read at `pc`. For a +0x124 above 2, which the frame never leaves, the
// original reads the word after the three.
uint32_t frameBuffer(const uint32_t (&buffers)[3], uint32_t frame, uint32_t pc) {
    if (frame > 2)   // FIX (A)
        originalFaults(pc, "a frame above 2: a buffer's id read past the three");
    return buffers[frame];
}

}  // namespace

void AppFramework::copyTop() {
    display::copyScreen(frameBuffer(buffers130, m124, 0x0049AAE8), screens, int32_t(createArg.m10), int32_t(createArg.m14), 0x500, 0);
}
void AppFramework::copyRight() {
    display::copyScreen(frameBuffer(buffers15C, m124, 0x0049AE78), screens, int32_t(createArg.m10), int32_t(createArg.m14), 0x500, 0);
}
void AppFramework::copyBottom() {
    display::copyScreen(frameBuffer(buffers13C, m124, 0x0049AAB0), screens, int32_t(createArg.m18), int32_t(createArg.m1C), 0x500, 0);
}

// 0x0032259C
void AppFramework::showFrame() {
    if (int32_t(m14C) <= 0)
        return;
    gpu::selectBlock(blocks128[1 - m148]);
    uint32_t busy = 0;
    gpu::query(0x201, &busy);
    if (busy)
        gpu::waitForList();
    gpu::stopList();
    gpu::resetBlock();
    const uint32_t last = uint32_t(int32_t(m124 + 2) % 3);
    if (last > 2)   // FIX (A)
        originalFaults(0x00322610, "a frame below 0: a buffer's id read before the three");
    gpu::selectActive(0x400);
    gpu::selectBuffer(buffers130[last]);
    gpu::selectActive(0x410);
    gpu::selectBuffer(buffers15C[last]);
    uint32_t screens = 0x400;
    if (!m18A) {
        gpu::selectActive(0x401);
        gpu::selectBuffer(buffers13C[last]);
        screens = 0x402;
    }
    gpu::showPictures(screens);
    answerHome();
    answerKeyboard();
    Singleton00712588::step(Singleton00712588::sInstance);
    if (sdk::host().powerPressed())
        notPorted(0x0010173C);
    if (sead::TaskRender* const render = sead::TaskRender::sInstance)
        render->endFrame();
    gpu::selectBlock(blocks128[m148]);
}

// 0x00322944
void AppFramework::answerHome() {
    const sdk::Host& console = sdk::host();
    if (!console.homePressed())
        return;
    Object70B800* const ui = Object70B800::sInstance;
    const bool signOn = ui && ui->homeSignOn();
    const Singleton00712588* const sleep = Singleton00712588::sInstance;
    if (!sleep)   // FIX (A)
        originalFaults(0x00322988, "no sleep state: read through null");
    const EngineSingleton* const engine = EngineSingleton::sInstance;
    if (!engine)   // FIX (A)
        originalFaults(0x003229A0, "no engine singleton: its Save thread read through null");
    if (!engine->save)   // FIX (A)
        originalFaults(0x003229A4, "no Save thread: its state read through null");
    const SaveData* const data = SaveData::sInstance;
    const bool saving = engine->save->state != 0 || (data && data->m9C0 != 1);
    if (sleep->m10 == 0 && !saving && !signOn)
        notPorted(0x0010173C);
    console.forgetHomePress();
    if (ui && !signOn)
        ui->showHomeSign();
}

// 0x0032274C
void AppFramework::answerKeyboard() {
    const GameInput* const input = GameInput::sInstance;
    if (!input)   // FIX (A)
        originalFaults(0x00322760, "no input: whether the keyboard is asked for read through null");
    if (!input->m671)
        return;
    const Singleton00712588* const sleep = Singleton00712588::sInstance;
    if (!sleep)   // FIX (A)
        originalFaults(0x00322774, "no sleep state: read through null");
    if (sleep->m10 == 0)
        notPorted(0x0010173C);
}

// 0x00322880
void AppFramework::waitForRefresh() {
    m18A = m189;
    m188 = 1;
    const int32_t last = int32_t(mA0), now = gpu::vblankCount(0x402);
    // the count goes back to 0 after 0x7FFFFFFE
    uint32_t passed = last <= now ? uint32_t(now) - uint32_t(last) : 0x7FFFFFFEu - uint32_t(last) + uint32_t(now);
    while (createArg.m20 > passed) {
        display::DisplayState* const display = display::DisplayState::sInstance;
        if (!display)   // FIX (A)
            originalFaults(0x003228DC, "no display state: its vtable read through null");
        display->waitForRefresh();
        m188 = 0;
        ++passed;
    }
    m189 = m188 && m18B ? m189 == 0 : 0;
    mA0 = uint32_t(gpu::vblankCount(0x402));
}

// 0x00103198
void AppFramework::selectDisplayMode(bool second) {
    nn::gx::setDisplayMode(second ? 0x702 : 0x700);
}

}  // namespace albw
