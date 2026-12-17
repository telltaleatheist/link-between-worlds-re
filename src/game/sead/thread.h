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

// The 8 bytes a thread made by sead keeps its nn::os thread in (a block of the thread's heap, at +0x7C of the thread):
// the OS handle, 0 until the thread starts, and a flag set when made.
struct OsThreadObject {
    static constexpr uint32_t k3dsSize = 8;
    uint32_t handle = 0;   // +0x00
    uint8_t made = 1;      // +0x04
};

// sead::Thread (vtable 0x006F751C, a second vtable at +0x18). Only what the start-up writes is here.
class Thread : public IDisposer {
public:
    // What sead::Thread's constructor 0x0049BEAC is given besides the name and the heap.
    struct Params {
        int32_t priority = 0;       // +0x84: sead's priority (0x0010F88C counts from the 3DS's)
        uint8_t flag6C = 0;         // +0x6C
        int32_t value70 = 0x7FFFFFFF;   // +0x70: a float's slot in the original (vstr s16), here its bits
        uint32_t stackSize = 0;     // +0x54
        int32_t queueSize = 0;      // messages in the queue (+0x1C)
    };

    // A thread with no queue and no OS thread behind it, for code that needs only a current heap (the tests).
    Thread();
    // 0x0010EFDC: the main thread's form, over the running OS thread `osThread` (0x00716124 for the main thread).
    Thread(Heap* heap, uint32_t osThread, uint32_t threadId, uint32_t address3ds);
    // 0x0049BEAC: a thread of its own: queue, stack and OS thread object from `heap`, then in the thread manager's
    // list (when there is a manager).
    Thread(const char* name, Heap* heap, const Params& params, uint32_t address3ds);
    // Slot +0x14 (0x0049BD4C): the OS thread started, once. FIX (A): through the host table, which records the start
    // and runs nothing (#861).
    virtual bool start();

    // 0x0010F88C: the 3DS's priority (0x18 to 0x3F) as sead counts it.
    static int32_t calcPriority(int32_t ctrPriority);

    SafeString name;           // +0x10: "sead::MainThread" (0x006B2DB0)
    MessageQueue messageQueue; // +0x1C
    uint32_t stackSize = 0;    // +0x54
    TListMember<Thread> listNode{this};   // +0x58: its place in the thread manager's list (its data, +0x60, is the
                                          // thread; its list, +0x64, the manager's)
    Heap* currentHeap = nullptr;   // +0x68: 0x0049BEAC leaves it null
    uint8_t m6C = 0;           // +0x6C
    int32_t m70 = 0;           // +0x70: 0x7FFFFFFF
    uint32_t threadId = 0;     // +0x74: the OS thread's id
    uint32_t m78 = 0;          // +0x78: 1 once started (the main thread: always)
    uint32_t osThread = 0;     // +0x7C: the 3DS address of the nn::os::Thread object (0x00716124 for the main thread;
                               // an OsThreadObject block for a thread made by 0x0049BEAC)
    void* stack = nullptr;     // +0x80: the stack, a block of `stackSize` bytes (a thread made by 0x0049BEAC)
    uint32_t stack3ds = 0;     // not in the original: the stack's 3DS address (the word +0x80 holds)
    OsThreadObject* osObject = nullptr;   // not in the original: the block osThread's address is of
    int32_t priority = 0;      // +0x84
    int32_t m88 = 0;           // +0x88: -2
};

// sead::DelegateThread (vtable 0x006F5798, 0x90 bytes): a thread running a delegate, held at +0x8C.
// A delegate a thread runs, 0x10 bytes: a vtable, the object, and a pointer to its member function (the ARM ABI's
// pair), as the task manager's (vtable 0x006F7D28, function 0x0049E3C8).
struct ThreadDelegate {
    static constexpr uint32_t k3dsSize = 0x10;
    uint32_t vtable3ds;       // +0x00
    void* object;             // +0x04
    uint32_t function3ds;     // +0x08
    uint32_t adjust;          // +0x0C
};

class DelegateThread : public Thread {
public:
    static constexpr uint32_t k3dsSize = 0x90;
    // 0x0048FAB0
    DelegateThread(const char* name, ThreadDelegate* delegate_, Heap* heap, const Params& params, uint32_t address3ds)
        : Thread(name, heap, params, address3ds), delegate(delegate_) {}
    ThreadDelegate* delegate;   // +0x8C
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
