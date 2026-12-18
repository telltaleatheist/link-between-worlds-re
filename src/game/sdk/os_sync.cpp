// nn::os's critical section, light semaphore and blocking queue (os_sync.h).
#include "game/sdk/os_sync.h"

#include "game/sdk/kernel.h"

namespace nn {
namespace os {

namespace kernel = albw::sdk::kernel;
using kernel::Arbitration;

// 0x0010DEB0
void CriticalSection::Initialize() {
    counter = 1;   // 0x0010818C
    owner = nullptr;
    count = 0;
}

// 0x0010BFD4: free, so taken
void lockCounter(int32_t* counter) {
    if (*counter > 0) {
        *counter = -*counter;
        return;
    }
    // 0x0010BFFC: counted among the waiters while it is held, then taken once it is freed
    for (;;) {
        if (*counter < 0) {
            *counter -= 1;
            for (;;) {
                kernel::arbitrateAddress(counter, Arbitration::WaitIfLessThan, 0);
                if (*counter > 0) {
                    *counter = 1 - *counter;
                    return;
                }
            }
        }
        if (*counter > 0) {
            *counter = -*counter;
            return;
        }
    }
}

// 0x0010A938: freed, and one waiter woken when there are any
void unlockCounter(int32_t* counter) {
    *counter = -*counter;
    if (*counter > 1)
        kernel::arbitrateAddress(counter, Arbitration::Signal, 1);
}

// 0x0010C0C0
void CriticalSection::Enter() {
    const void* me = kernel::currentThreadToken();
    if (owner != me) {
        lockCounter(&counter);
        owner = me;
    }
    count += 1;
}

// 0x003CD8E8: taken at once when it is free or this thread holds it, else not taken and not waited for.
bool CriticalSection::TryEnter() {
    const void* me = kernel::currentThreadToken();
    if (owner != me) {
        // 0x003CD764: free when the counter is above 0, then it is negated (the original's exclusive store: no retry,
        // one game thread being on the core)
        if (counter <= 0)
            return false;
        counter = -counter;
        owner = me;
    }
    count += 1;
    return true;
}

// 0x0010C160
void CriticalSection::Leave() {
    count -= 1;
    if (count != 0)
        return;
    owner = nullptr;
    unlockCounter(&counter);
}

// 0x00104164
void LightEvent::Initialize(bool manualClear) {
    lock = 1;
    state = manualClear ? -2 : -1;
}

// 0x001080D4. The original's exclusive stores need no retry: one game thread is on the core at a time.
void LightEvent::Signal() {
    if (state == -1) {
        state = 0;
        kernel::arbitrateAddress(&state, Arbitration::Signal, 1);
    } else if (state == -2) {
        lockCounter(&lock);
        state = 1;
        kernel::arbitrateAddress(&state, Arbitration::Signal, -1);
        unlockCounter(&lock);
    }
}

// 0x0010A7BC. An event that stays signaled returns after its first wake without looking again.
void LightEvent::Wait() {
    for (;;) {
        const int32_t s = state;
        if (s == 1)
            return;
        if (s == -2) {
            kernel::arbitrateAddress(&state, Arbitration::WaitIfLessThan, 0);
            return;
        }
        if (s == 0) {
            state = -1;   // taken: the original's exchange of 0 for -1
            return;
        }
        kernel::arbitrateAddress(&state, Arbitration::WaitIfLessThan, 0);
    }
}

// 0x0010A884
bool LightEvent::TryWait() {
    if (state == 1)
        return true;
    if (state != 0)
        return false;
    state = -1;
    return true;
}

// 0x0010A8D4
void LightEvent::Clear() {
    if (state == 1) {
        lockCounter(&lock);
        state = -2;
        unlockCounter(&lock);
    } else if (state == 0) {
        state = -1;
    }
}

// 0x003CD7B4
void LightSemaphore::Acquire() {
    for (;;) {
        if (value > 0) {
            value -= 1;
            return;
        }
        waiting = static_cast<int16_t>(waiting + 1);
        kernel::arbitrateAddress(&value, Arbitration::WaitIfLessThan, 1);
        waiting = static_cast<int16_t>(waiting - 1);
    }
}

// 0x003CD868
int32_t LightSemaphore::Release(int32_t n) {
    const int32_t before = value;
    value = max - n < before ? max : before + n;
    if (before <= 0 || waiting > 0)
        kernel::arbitrateAddress(&value, Arbitration::Signal, n);
    return before;
}

// 0x001103B0
void BlockingQueue::Initialize(intptr_t* buffer_, int32_t capacity_) {
    buffer = buffer_;
    capacity = static_cast<uint32_t>(capacity_);
    first = 0;
    count = 0;
    receiversWaiting = 0;
    sendersWaiting = 0;
    notEmpty.value = 0;
    notEmpty.waiting = 0;
    notEmpty.max = 0x7FFF;
    notFull.value = 0;
    notFull.waiting = 0;
    notFull.max = 0x7FFF;
    lock.Initialize();
}

// 0x00676328
bool BlockingQueue::TryEnqueue(intptr_t message) {
    lock.Enter();
    if (capacity <= static_cast<uint32_t>(count)) {
        lock.Leave();
        return false;
    }
    buffer[(static_cast<uint32_t>(count) + first) % capacity] = message;
    count += 1;
    if (receiversWaiting > 0)
        notEmpty.Release(1);
    lock.Leave();
    return true;
}

// 0x0067660C
void BlockingQueue::Enqueue(intptr_t message) {
    sendersWaiting += 1;
    for (;;) {
        lock.Enter();
        if (capacity > static_cast<uint32_t>(count))
            break;
        lock.Leave();
        notFull.Acquire();
    }
    buffer[(first + static_cast<uint32_t>(count)) % capacity] = message;
    count += 1;
    if (receiversWaiting > 0)
        notEmpty.Release(1);
    lock.Leave();
    sendersWaiting -= 1;
}

// 0x00676478
bool BlockingQueue::TryJam(intptr_t message) {
    lock.Enter();
    if (capacity <= static_cast<uint32_t>(count)) {
        lock.Leave();
        return false;
    }
    first = (first + capacity - 1) % capacity;
    buffer[first] = message;
    count += 1;
    if (receiversWaiting > 0)
        notEmpty.Release(1);
    lock.Leave();
    return true;
}

// 0x006763A8
void BlockingQueue::Jam(intptr_t message) {
    sendersWaiting += 1;
    for (;;) {
        lock.Enter();
        if (capacity > static_cast<uint32_t>(count))
            break;
        lock.Leave();
        notFull.Acquire();
    }
    first = (capacity + first - 1) % capacity;
    buffer[first] = message;
    count += 1;
    if (receiversWaiting > 0)
        notEmpty.Release(1);
    lock.Leave();
    sendersWaiting -= 1;
}

// 0x0067629C
bool BlockingQueue::TryDequeue(intptr_t* message) {
    lock.Enter();
    if (count <= 0) {
        lock.Leave();
        return false;
    }
    *message = buffer[first];
    first = (first + 1) % capacity;
    count -= 1;
    if (sendersWaiting > 0)
        notFull.Release(1);
    lock.Leave();
    return true;
}

// 0x00676530
intptr_t BlockingQueue::Dequeue() {
    receiversWaiting += 1;
    for (;;) {
        lock.Enter();
        if (count > 0)
            break;
        lock.Leave();
        notEmpty.Acquire();
    }
    const intptr_t message = buffer[first];
    first = (first + 1) % capacity;
    count -= 1;
    if (sendersWaiting > 0)
        notFull.Release(1);
    lock.Leave();
    receiversWaiting -= 1;
    return message;
}

}  // namespace os
}  // namespace nn
