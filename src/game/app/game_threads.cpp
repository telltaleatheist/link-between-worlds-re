// The game's worker threads, decompiled by hand (game/app/game_threads.h).
#include "game/app/game_threads.h"

#include "game/app/main_singletons.h"
#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sdk/game_coin_library.h"

namespace albw {

namespace {

sead::Thread::Params gameThreadParams(int32_t priority, uint32_t stackSize, int32_t queueSize, bool waitForMessages) {
    sead::Thread::Params p;
    p.priority = priority;
    p.flag6C = waitForMessages ? 0 : 1;
    p.value70 = 0x7FFFFFFF;
    p.stackSize = stackSize;
    p.queueSize = queueSize;
    return p;
}

}  // namespace

// 0x0025D640
GameThread::GameThread(const char* name_, sead::Heap* heap, int32_t priority_, uint32_t stackSize_, int32_t queueSize,
                       bool waitForMessages, uint32_t address3ds)
    : sead::Thread(name_, heap, gameThreadParams(priority_, stackSize_, queueSize, waitForMessages), address3ds) {
    eventA0.Initialize(false);   // 0x00104164
    eventA8.Initialize(false);
}

// 0x0025D6E4
GameThread::~GameThread() {
    if (!started)
        return;
    Singleton007125B0* list = Singleton007125B0::sInstance;
    if (!list)
        originalFaults(0x0010C0B8, "no list at 0x007125B0: its lock (+0x30) is taken through null");
    list->unpark(this);
    if (m78 != 3 && m78 != 4)
        quitAndWaitDone(true);   // slot +0x24
    else
        Thread::waitDone();      // 0x0049BE50
    started = 0;
}

// 0x0049BD40
bool GameThread::start() {
    started = 1;
    return sead::Thread::start();
}

// 0x0025D5C8
void GameThread::calc(sead::MessageQueue::Element) {
    if (quitAsked) {
        quit(true);   // 0x0049BC70
        return;
    }
    work();
    if (waitAfterWork) {
        waiting = 1;
        eventA8.Wait();
        waitAfterWork = 0;
    }
}

// 0x0025D624
void GameThread::resume() {
    eventA8.Signal();
    waiting = 0;
}

// 0x0025D598, with 0x001E2664 (the list at 0x007125B0)
void GameThread::park() {
    if (!started || quitAsked)
        return;
    Singleton007125B0* list = Singleton007125B0::sInstance;
    if (!list)
        originalFaults(0x0010C0B8, "no list at 0x007125B0: its lock (+0x30) is taken through null");
    list->cs.lock();
    eventA0.Clear();
    list->list10.pushBack(&node90);
    list->cs.unlock();
    if (!eventA0.TryWait())
        eventA0.Wait();
}

const char BackgroundLoadThread::kEmptyPath[] = "";
const char BackgroundLoadThread::kWorld[] = "World";

// 0x003AE8B8: 10 KB of stack, two messages, on processor 1 (0x0049BE9C).
BackgroundLoadThread::BackgroundLoadThread(sead::Heap* heap, uint32_t address3ds)
    : GameThread("BackgroundLoad", heap, 0xF, 0x2800, 2, false, address3ds),
      cs(address3ds + 0xB0) {
    asked.path = sead::SafeString(kEmptyPath);
    asked.archiveName = sead::SafeString(kWorld);
    setIdealProcessor(1);
}

// 0x003AE744. FIX (A): on processor 1 the original has the console give the program 30% of it while the loader runs and 20%
// after (0x00102E08). A PC has no such limit.
void BackgroundLoadThread::work() {
    if (requestState == 1) {
        requestState = 2;
        if (!asked.loader)
            originalFaults(0x003AE778, "a load request with no loader: its vtable is read through null");
        asked.loader->invoke(&asked);
        requestState = 0;
        Singleton00712588* busy = Singleton00712588::sInstance;
        if (!busy)
            originalFaults(0x002DF458, "no singleton at 0x00712588: its array's count is read through null");
        busy->removeBusy(this);
        waitAfterWork = 1;
    }
    park();
}

// 0x003AE7F4
void BackgroundLoadThread::request(const LoadRequest& asked_) {
    asked = asked_;
    resume();   // slot +0x44, before the request is there to be seen
    requestState = 1;
    Singleton00712588* busy = Singleton00712588::sInstance;
    if (!busy)
        originalFaults(0x002DF508, "no singleton at 0x00712588: its array's count is read through null");
    busy->addBusy(this);
}

// 0x003AE7C4
void BackgroundLoadThread::waitIdle() {
    while (requestState != 0)
        Singleton007125B0::sleepFor(4000, false);
}

// 0x003AEAAC
void BackgroundLoadThread::destroyAndFree(BackgroundLoadThread* thread) {
    thread->~BackgroundLoadThread();
    sead::freeBlock(thread);
}

// 0x0025D488
SaveThread::SaveThread(sead::Heap* heap, uint32_t address3ds)
    : GameThread("Save", heap, 0x12, 0x2800, 2, false, address3ds) {}

// 0x0034B2BC
GameCoinThread::GameCoinThread(sead::Heap* heap, uint32_t address3ds)
    : GameThread("GameCoin", heap, 0x13, 0x2800, 2, false, address3ds) {}

// 0x0034B278
bool GameCoinThread::start() {
    spendAsked = 0;
    started = 1;
    return sead::Thread::start();
}

// 0x0034B28C
void GameCoinThread::resume() {
    Singleton00712588* busy = Singleton00712588::sInstance;
    if (!busy)
        originalFaults(0x002DF508, "no singleton at 0x00712588: its array's count is read through null");
    busy->addBusy(this);
    eventA8.Signal();
    waiting = 0;
}

// 0x0034B1DC. A spend's result is not looked at; a read's failure (a negative result) leaves the count 0.
void GameCoinThread::work() {
    GameCoinLibrary& coins = gameCoinLibrary();
    coins.open();
    if (spendAsked) {
        coins.spend(&count, amount);
    } else {
        if (static_cast<int32_t>(coins.read(&count)) < 0)
            count = 0;
        countRead = 1;
    }
    coins.close();
    spendAsked = 0;
    waiting = 1;
    eventA8.Wait();
    waitAfterWork = 0;
    Singleton00712588* busy = Singleton00712588::sInstance;
    if (!busy)
        originalFaults(0x002DF458, "no singleton at 0x00712588: its array's count is read through null");
    busy->removeBusy(this);
}

}  // namespace albw
