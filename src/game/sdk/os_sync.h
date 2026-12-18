// nn::os's critical section, light semaphore and blocking queue, as the game's code has them: plain words changed
// with atomic loads and stores, and the kernel's address arbiter (svc 0x22, src/game/sdk/kernel.h) to wait and wake
// (docs/native-objects.md, "Threads"). The words are the 3DS's, so the order threads wake and take a lock in follows
// from the same steps. The 3DS's exclusive loads and stores need no counterpart: one game thread runs at a time, and
// the core changes hands under the kernel's mutex.
#ifndef ALBW_GAME_SDK_OS_SYNC_H
#define ALBW_GAME_SDK_OS_SYNC_H

#include <cstdint>

namespace nn {
namespace os {

// 0x0C bytes. The counter is 1 when free and -(1 + n) when held with n threads waiting.
class CriticalSection {
public:
    void Initialize();   // 0x0010DEB0 (0x0010818C sets the counter)
    void Enter();        // 0x0010C0C0, with 0x0010BFD4 and its slow path 0x0010BFFC
    void Leave();        // 0x0010C160, with 0x0010A938
    bool TryEnter();     // 0x003CD8E8 (0x003CD8E0 gives it this+0x10: the sead lock's), with 0x003CD764

    int32_t counter = 0;            // +0x00
    const void* owner = nullptr;    // +0x04: the holding thread (the 3DS: its TLS address)
    int32_t count = -1;             // +0x08: times the owner holds it
};

// The lock word nn::os's critical section and light event share: 1 when free, -(1 + n) when held with n threads
// waiting. Taking it (0x0010BFD4, with its slow path 0x0010BFFC) waits while it is held; giving it back (0x0010A938)
// wakes one waiter.
void lockCounter(int32_t* counter);
void unlockCounter(int32_t* counter);

// 8 bytes: the state and a lock word. The state is 1 when signaled and -2 when not, for an event that stays signaled
// until cleared; 0 when signaled and -1 when not, for one that a single wait clears.
class LightEvent {
public:
    void Initialize(bool manualClear);   // 0x00104164 (0x0010818C sets the lock)
    void Signal();                       // 0x001080D4: the waiters woken (one, for an event a wait clears)
    void Wait();                         // 0x0010A7BC: until signaled; an event a wait clears is cleared
    bool TryWait();                      // 0x0010A884: whether it was signaled, clearing it as a wait would
    void Clear();                        // 0x0010A8D4

    int32_t state = 0;   // +0x00
    int32_t lock = 0;    // +0x04
};

// 8 bytes: a count, the threads waiting, and the most the count may reach.
class LightSemaphore {
public:
    void Acquire();                   // 0x003CD7B4
    int32_t Release(int32_t count);   // 0x003CD868: the count before

    int32_t value = 0;      // +0x00
    int16_t waiting = 0;    // +0x04
    int16_t max = 0;        // +0x06: not set until the queue's start
};

// 0x34 bytes: a ring of messages over a buffer it is given.
class BlockingQueue {
public:
    void Initialize(intptr_t* buffer, int32_t capacity);   // 0x001103B0
    bool TryEnqueue(intptr_t message);                     // 0x00676328: false when full
    void Enqueue(intptr_t message);                        // 0x0067660C: waits for room
    bool TryJam(intptr_t message);                         // 0x00676478: at the front; false when full
    void Jam(intptr_t message);                            // 0x006763A8: at the front, waiting for room
    bool TryDequeue(intptr_t* message);                    // 0x0067629C: false when empty
    intptr_t Dequeue();                                    // 0x00676530: waits for a message
    // 0x006766E8, and the destructor 0x00676724 the same: the lock's count set to -1.
    void Finalize() { lock.count = -1; }

    intptr_t* buffer = nullptr;      // +0x00
    LightSemaphore notEmpty;         // +0x04: what a receiver waits on
    LightSemaphore notFull;          // +0x0C: what a sender waits on
    CriticalSection lock;            // +0x14
    uint32_t capacity = 0;           // +0x20
    uint32_t first = 0;              // +0x24
    int32_t count = 0;               // +0x28
    int32_t receiversWaiting = 0;    // +0x2C
    int32_t sendersWaiting = 0;      // +0x30
};

}  // namespace os
}  // namespace nn

#endif
