// sead's threads as the start-up makes them: the thread manager and the main thread (docs/native-objects.md, "The
// start-up"). The 3DS's thread-local slot and blocking queue are replaced by the host's (FIX (A), docs/fixes.md).
#ifndef ALBW_GAME_SEAD_THREAD_H
#define ALBW_GAME_SEAD_THREAD_H

#include <cstdint>

#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {

class Heap;

// sead::MessageQueue, a thread's queue of messages (at +0x1C of a thread). Its buffer comes from the heap; the 3DS's
// nn::os::BlockingQueue over it (0x001103B0) is not made: nothing posts a message yet.
class MessageQueue {
public:
    MessageQueue();   // 0x0010F924
    // 0x0010F8E8: a buffer of `size` messages from `heap` (the current heap when null); nothing for a size under 1.
    void allocate(int32_t size, Heap* heap);

    intptr_t* buffer;   // +0x00
    int32_t capacity;   // the size given to the blocking queue (nn::os's, +0x04 on)
};

// sead::Thread (vtable 0x006F751C, a second vtable at +0x18). Only what the start-up writes is here.
class Thread : public IDisposer {
public:
    // A thread with no queue and no OS thread behind it, for code that needs only a current heap (the tests).
    Thread();
    // 0x0010EFDC: the main thread's form, over the running OS thread `osThread` (0x00716124 for the main thread).
    Thread(Heap* heap, uint32_t osThread, uint32_t threadId, uint32_t address3ds);

    // 0x0010F88C: the 3DS's priority (0x18 to 0x3F) as sead counts it.
    static int32_t calcPriority(int32_t ctrPriority);

    SafeString name;           // +0x10: "sead::MainThread" (0x006B2DB0)
    MessageQueue messageQueue; // +0x1C
    uint32_t m54 = 0;          // +0x54
    uint32_t m58 = 0;          // +0x58
    uint32_t m5C = 0;          // +0x5C
    Thread* m60 = nullptr;     // +0x60: the thread itself
    uint32_t m64 = 0;          // +0x64
    Heap* currentHeap = nullptr;   // +0x68
    uint8_t m6C = 0;           // +0x6C
    int32_t m70 = 0;           // +0x70: 0x7FFFFFFF
    uint32_t threadId = 0;     // +0x74: the OS thread's id
    uint32_t m78 = 0;          // +0x78
    uint32_t osThread = 0;     // +0x7C: the 3DS address of the nn::os::Thread object (0x00716124)
    uint32_t m80 = 0;          // +0x80
    int32_t priority = 0;      // +0x84
    int32_t m88 = 0;           // +0x88: -2
};

// sead::MainThread (vtable 0x006F4EB8, 0x8C bytes): the thread the game starts on.
class MainThread : public Thread {
public:
    static constexpr uint32_t k3dsSize = 0x8C;
    MainThread(Heap* heap, uint32_t osThread, uint32_t threadId, uint32_t address3ds)
        : Thread(heap, osThread, threadId, address3ds) {}
    ~MainThread() override;   // 0x0048A2A0: not ported; stops the program if reached (docs/native-objects.md)
};

// sead::ThreadMgr (vtable 0x006F7E20, 0x28 bytes; its instance at 0x00715430, its singleton disposer at 0x00715434).
// The thread running the caller was a TLS slot whose index the manager held at +0x24 (0x0010EDCC took it, 0x0010E294
// reads it, 0x0010EDBC writes it); here it is a C++ thread_local (FIX (A)).
class ThreadMgr {
public:
    static constexpr uint32_t k3dsSize = 0x28;

    static ThreadMgr* instance();
    static void setInstance(ThreadMgr* mgr);
    static ThreadMgr* createInstance(Heap* heap);   // 0x0010DB24

    // 0x0010E250, with the singleton disposer before it (made with `disposerHeap`, at `address3ds` + 4).
    ThreadMgr(Heap* disposerHeap, uint32_t address3ds);
    // One outside any heap, for the tests that need only a running thread.
    ThreadMgr();
    // Slot +0x04 (0x004A15B8) is not ported: only the singleton disposer's destructor runs it, and that stops first.
    virtual ~ThreadMgr() {}

    // 0x0010E1C8, which falls into 0x0010E1CC: the main thread made in `heap` and set as the running thread.
    void initMainThread(Heap* heap);
    Thread* getCurrentThread() const;      // 0x0010E294
    void setCurrentThread(Thread* thread); // 0x0010EDBC

    static ThreadMgr* sInstance;                                // 0x00715430
    static SingletonDisposer<ThreadMgr>* sSingletonDisposer_;   // 0x00715434
    static void deleteSingleton_();   // what 0x004A1568 does past its check: not ported, stops the program

    SingletonDisposer<ThreadMgr> singletonDisposer;   // +0x04
    ListImpl threads;                                 // +0x14
    MainThread* mainThread = nullptr;                 // +0x20
};

}  // namespace sead

#endif
