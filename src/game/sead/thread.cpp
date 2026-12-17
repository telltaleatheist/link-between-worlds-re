// sead's thread manager and main thread, decompiled by hand (docs/native-objects.md, "The start-up").
#include "game/sead/thread.h"

#include "game/common/not_ported.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/heap.h"

namespace sead {

namespace {

thread_local Thread* tCurrentThread;   // FIX (A): the TLS slot ThreadMgr held at +0x24

constexpr uint32_t kMainOsThread = 0x00716124;   // the 3DS address of nn::os's main thread object

}  // namespace

ThreadMgr* ThreadMgr::sInstance;
SingletonDisposer<ThreadMgr>* ThreadMgr::sSingletonDisposer_;

// 0x0010F924 sead::MessageQueue::MessageQueue
MessageQueue::MessageQueue() : buffer(nullptr), capacity(0) {}

// 0x0010F8E8 sead::MessageQueue::allocate. FIX (A): the 3DS's blocking queue over the buffer (0x001103B0) is not
// made; the capacity is kept for the host's queue.
void MessageQueue::allocate(int32_t size, Heap* heap) {
    if (size <= 0)
        return;
    buffer = static_cast<intptr_t*>(
        allocFromHeap(static_cast<uint32_t>(size) * 4, heap, 4, static_cast<std::size_t>(size) * sizeof(intptr_t)));
    capacity = size;
}

Thread::Thread() : IDisposer(0u) {}

// 0x0010EFDC sead::Thread::Thread (the form over a running OS thread)
Thread::Thread(Heap* heap, uint32_t osThread_, uint32_t threadId_, uint32_t address3ds)
    : IDisposer(address3ds), name("sead::MainThread") {
    m6C = 1;
    m70 = 0x7FFFFFFF;
    threadId = threadId_;
    m78 = 1;
    osThread = osThread_;
    priority = calcPriority(nn::os::GetCurrentThreadPriority());   // svc 0x0B; a failure would panic (0x0010A98C)
    m88 = -2;
    messageQueue.allocate(0x20, heap);
}

// 0x0049BEAC sead::Thread::Thread (a thread of its own)
Thread::Thread(const char* name_, Heap* heap, const Params& params, uint32_t address3ds)
    : IDisposer(address3ds), name(name_) {
    stackSize = params.stackSize;
    m6C = params.flag6C;
    m70 = params.value70;
    priority = params.priority;
    m88 = -2;
    messageQueue.allocate(params.queueSize, heap);
    stack = allocFromHeap(params.stackSize, heap, 4, params.stackSize);
    stack3ds = stack ? Heap::address3ds(stack) : 0;
    OsThreadObject* os = albw::game_new_in<OsThreadObject>(heap, 4);
    osThread = os ? Heap::address3ds(os) : 0;
    osObject = os;
    if (ThreadMgr* mgr = ThreadMgr::instance())
        mgr->threads.pushBackMember(&listNode);
}

// 0x0049BBCC
void Thread::threadEntry(void*) {
    albw::notPorted(0x0049BBCC);
}

// 0x0049BD4C
bool Thread::start() {
    if (m78 != 0)
        return false;
    albw::sdk::ThreadStart info;
    info.entry = &Thread::threadEntry;
    info.argument = this;
    info.stackTop3ds = stack3ds + stackSize;
    info.priority = priority;
    info.idealProcessor = m88;
    info.handleOut = osObject ? &osObject->handle : nullptr;
    threadId = nn::os::StartThread(info);
    if (m78 == 0)
        m78 = 1;
    return true;
}

// 0x0010F88C
int32_t Thread::calcPriority(int32_t ctrPriority) {
    if (ctrPriority >= 0x20)
        return ctrPriority - 0x20;
    if (ctrPriority >= 0x18)
        return static_cast<int32_t>(static_cast<uint32_t>(ctrPriority - 0x18) + 0x5109D500u);
    return static_cast<int32_t>(static_cast<uint32_t>(ctrPriority) + 0x6C8DA500u);
}

MainThread::~MainThread() {
    albw::notPorted(0x0048A2A0);
}

ThreadMgr* ThreadMgr::instance() { return sInstance; }
void ThreadMgr::setInstance(ThreadMgr* mgr) { sInstance = mgr; }

// 0x0010E250 sead::ThreadMgr::ThreadMgr. FIX (A): no TLS slot is taken (0x0010EDCC); the running thread starts as none.
ThreadMgr::ThreadMgr(Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds + 4) {
    tCurrentThread = nullptr;
}

ThreadMgr::ThreadMgr() {
    tCurrentThread = nullptr;
}

// 0x0010DB24 sead::ThreadMgr::createInstance
ThreadMgr* ThreadMgr::createInstance(Heap* heap) {
    if (!sInstance) {
        void* block = allocFromHeap(k3dsSize, heap, 4, sizeof(ThreadMgr));
        if (!block)
            albw::originalFaults(0x0010DA88, "no room for the thread manager: its disposer at 0x4 (0x0010DA7C)");
        sInstance = new (block) ThreadMgr(heap, Heap::address3ds(block));
        sSingletonDisposer_ = &sInstance->singletonDisposer;
    }
    return sInstance;
}

// 0x0010E1C8, falling into 0x0010E1CC sead::ThreadMgr::initMainThread
void ThreadMgr::initMainThread(Heap* heap) {
    const uint32_t id = nn::os::GetCurrentThreadId();   // svc 0x37; a failure would panic (0x0010A98C)
    void* block = allocFromHeap(MainThread::k3dsSize, heap, 4, sizeof(MainThread));
    MainThread* thread =
        block ? new (block) MainThread(heap, kMainOsThread, id, Heap::address3ds(block)) : nullptr;
    mainThread = thread;
    setCurrentThread(thread);
}

// 0x0010E294
Thread* ThreadMgr::getCurrentThread() const { return tCurrentThread; }

// 0x0010EDBC
void ThreadMgr::setCurrentThread(Thread* thread) { tCurrentThread = thread; }

// 0x004A1568 past its check: the manager's destructor (0x004A15B8) is not ported.
void ThreadMgr::deleteSingleton_() {
    albw::notPorted(0x004A15B8);
}

}  // namespace sead
