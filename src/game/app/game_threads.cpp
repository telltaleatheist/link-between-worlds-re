// The game's worker threads, decompiled by hand (game/app/game_threads.h).
#include "game/app/game_threads.h"

#include "game/app/main_singletons.h"
#include "game/common/not_ported.h"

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

GameThread::~GameThread() {
    notPorted(0x0025D6E4);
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
      cs(address3ds + 0xB0),
      path(kEmptyPath),
      kind(kWorld) {
    setIdealProcessor(1);
}

BackgroundLoadThread::~BackgroundLoadThread() {
    notPorted(0x003AEAD8);
}

// 0x003AE744. Running a load request (state 1) is not ported.
void BackgroundLoadThread::work() {
    if (requestState == 1)
        notPorted(0x003AE758);
    park();
}

// 0x0025D488
SaveThread::SaveThread(sead::Heap* heap, uint32_t address3ds)
    : GameThread("Save", heap, 0x12, 0x2800, 2, false, address3ds) {}

void SaveThread::work() {
    notPorted(0x0025C280);
}

// 0x0034B2BC
GameCoinThread::GameCoinThread(sead::Heap* heap, uint32_t address3ds)
    : GameThread("GameCoin", heap, 0x13, 0x2800, 2, false, address3ds) {}

// 0x0034B278
bool GameCoinThread::start() {
    mB1 = 0;
    started = 1;
    return sead::Thread::start();
}

void GameCoinThread::resume() {
    notPorted(0x0034B28C);
}

void GameCoinThread::work() {
    notPorted(0x0034B1DC);
}

}  // namespace albw
