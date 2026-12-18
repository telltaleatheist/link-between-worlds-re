// sead's thread manager and main thread, decompiled by hand (docs/native-objects.md, "The start-up").
#include "game/sead/thread.h"

#include <cstring>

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
MessageQueue::MessageQueue() {}

// 0x0010F8E8 sead::MessageQueue::allocate
void MessageQueue::allocate(int32_t size, Heap* heap) {
    if (size <= 0)
        return;
    buffer = static_cast<Element*>(
        allocFromHeap(static_cast<uint32_t>(size) * 4, heap, 4, static_cast<std::size_t>(size) * sizeof(Element)));
    if (buffer)   // zeros where the 3DS leaves the heap's bytes: nothing reads a slot before it is written
        std::memset(buffer, 0, static_cast<std::size_t>(size) * sizeof(Element));
    queue.Initialize(buffer, size);
}

// 0x0048C0C0
void MessageQueue::freeBuffer() {
    queue.Finalize();
    if (buffer) {
        freeBlock(buffer);   // 0x0058FA08
        buffer = nullptr;
    }
}

// 0x0048C144
MessageQueue::~MessageQueue() {
    freeBuffer();
    queue.Finalize();   // 0x00676724
}

// 0x0048C11C
bool MessageQueue::push(Element message, BlockType block) {
    if (block != BlockType::Blocking)
        return queue.TryEnqueue(message);
    queue.Enqueue(message);
    return true;
}

// 0x0048C098
bool MessageQueue::jam(Element message, BlockType block) {
    if (block != BlockType::Blocking)
        return queue.TryJam(message);
    queue.Jam(message);
    return true;
}

// 0x00676500
MessageQueue::Element MessageQueue::pop(BlockType block) {
    if (block == BlockType::Blocking)
        return queue.Dequeue();
    Element message;
    return queue.TryDequeue(&message) ? message : 0;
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

// 0x0049C008
Thread::~Thread() {
    ThreadMgr* mgr = ThreadMgr::sInstance;
    if (!mgr)
        return;   // the queue's destructor (a member) and IDisposer's follow
    if (mgr->mainThread != this) {
        if (listNode.list) {
            listNode.list = nullptr;
            listNode.erase_();   // 0x0010F1F8
            mgr->threads.count -= 1;
        }
        if (m78 == 1) {
            Thread::quitAndWaitDone(false);
        } else if (m78 == 2 || m78 == 3) {
            nn::os::WaitThread(osObject->handle);   // a failure would panic (0x0010A98C)
            osObject->made = 1;
            m78 = 4;
        }
        // 0x0010C180 then svc 0x23, twice over (the second finds the handle closed)
        for (int i = 0; i < 2; ++i) {
            OsThreadObject* os = osObject;
            if (!os) {
                if (i == 0)
                    albw::originalFaults(0x0010C188, "no OS thread object: its flag is read through null");
                break;
            }
            if (!os->made) {
                nn::os::WaitThread(os->handle);
                os->made = 1;
            }
            if (os->handle) {
                nn::os::CloseThread(os->handle);
                os->handle = 0;
            }
        }
        if (osObject) {
            freeBlock(osObject);   // 0x0058FA5C; +0x7C keeps the address
            osObject = nullptr;
        }
        freeBlock(stack);   // 0x0058FA08 (nothing for null); +0x80 keeps the address
        stack = nullptr;
    }
    messageQueue.freeBuffer();
}

// 0x0049BBCC
void Thread::threadEntry(void* argument) {
    Thread* t = static_cast<Thread*>(argument);
    ThreadMgr::instance()->setCurrentThread(t);
    t->threadId = nn::os::GetCurrentThreadId();   // 0x0010EAE8; a failure would panic (0x0010A98C)
    t->m78 = 1;
    t->run();
    t->m78 = 3;
}

// 0x0049BCB8
void Thread::run() {
    for (;;) {
        const MessageQueue::Element message = messageQueue.pop(static_cast<MessageQueue::BlockType>(m6C));
        if (message == m70)
            return;
        calc(message);
    }
}

// 0x0048C0EC
bool Thread::sendMessage(MessageQueue::Element message, MessageQueue::BlockType block) {
    if (message == 0 || m78 == 3 || m78 == 4 || message == m70)
        return false;
    return messageQueue.push(message, block);
}

// 0x0049BC70
void Thread::quit(bool isJam) {
    if (m78 == 3 || m78 == 4)
        return;
    if (m78 == 1)
        m78 = 2;
    if (isJam)
        messageQueue.jam(m70, MessageQueue::BlockType::Blocking);
    else
        messageQueue.push(m70, MessageQueue::BlockType::Blocking);
}

// 0x0049BE50
void Thread::waitDone() {
    if (m78 == 0 || m78 == 4)
        return;
    if (!osObject)
        albw::originalFaults(0x0049BE68, "no OS thread object");
    nn::os::WaitThread(osObject->handle);   // svc 0x24 with no timeout; a failure would panic (0x0010A98C)
    osObject->made = 1;
    m78 = 4;
}

// 0x0049BC38
void Thread::quitAndWaitDoneThroughSlot24(bool isJam) { quitAndWaitDone(isJam); }

// 0x0049BC44
void Thread::quitAndWaitDone(bool isJam) {
    quit(isJam);
    waitDone();
}

// Slot +0x3C of sead::Thread's vtable is the pure-virtual entry: the 3DS stops there.
void Thread::calc(MessageQueue::Element) {
    albw::stopProgram(albw::kExitGameStopped, "the game stopped: sead::Thread's pure virtual function (slot +0x3C) was called");
}

// 0x0048FA94
void DelegateThread::calc(MessageQueue::Element message) { delegate->invoke(this, message); }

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

// 0x0049BCF4
void Thread::sleep(int64_t ticks) { nn::os::Sleep(nn::os::TickSpanToNanoseconds(ticks)); }   // 0x00104338

}  // namespace sead
