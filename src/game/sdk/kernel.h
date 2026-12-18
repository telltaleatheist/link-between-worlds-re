// The part of the 3DS's kernel the game's threads see: one application core shared by every game thread, handed out
// by strict priority, and the kernel calls nn::os builds its locks, semaphores and queues on (docs/native-objects.md,
// "Threads"). Each game thread is a host thread, but only the one holding the core runs; the core changes hands only
// where the 3DS's could, so the game's threads interleave as they did on the 3DS, on every host and in the tests.
// Threads of the platform layer (audio, rendering, files) never call this.
#ifndef ALBW_GAME_SDK_KERNEL_H
#define ALBW_GAME_SDK_KERNEL_H

#include <cstdint>

namespace albw {
namespace sdk {
namespace kernel {

// svc 0x22's arbitration types that the game's code uses.
enum class Arbitration : int32_t {
    Signal = 0,           // wake up to `value` threads waiting on the address (all when negative)
    WaitIfLessThan = 1,   // wait for a signal when the word at the address is less than `value`
};

// svc 0x08 CreateThread, as nn::os's start (0x00104248) makes it, with the kernel's priority (nn::os maps the game's
// first: ctr_host.cpp). The thread is ready at once; at a higher priority (a lower number) than the caller's it takes
// the core before this returns. `handle` is the host's for the thread. False, and no thread, for a priority outside
// 0 to 0x3F, which the kernel refuses with kResultPriorityRefused.
bool createThread(void (*entry)(void*), void* argument, int32_t priority, uint32_t handle);
constexpr int32_t kLowestPriority = 0x3F;
// A placeholder: the 3DS kernel's own check of the priority and the result it answers are not checked.
constexpr uint32_t kResultPriorityRefused = 0xE0E01BFD;

// svc 0x22 ArbitrateAddress on nn::os's one arbiter. A woken thread of a higher priority takes the core at once.
void arbitrateAddress(int32_t* address, Arbitration type, int32_t value);

// svc 0x0A SleepThread: 0 yields to a ready thread of the same priority (none of a lower one runs); more waits that
// many nanoseconds of virtual time.
void sleepThread(int64_t ns);

// svc 0x24 WaitSynchronization1 with no timeout on a thread's handle: returns once that thread has ended.
void waitThread(uint32_t handle);

// svc 0x23 CloseHandle on a thread's handle, as sead's thread destructor (0x0049C008) closes one it has waited for:
// the handle names no thread from then on. Only an ended thread's handle is closed here; closing a running thread's
// is not modelled and stops the program.
void closeThread(uint32_t handle);

// The running game thread: its handle (0 for the main thread, which the game names by the pseudo-handle) and an
// identity nn::os keeps as a lock's owner (the 3DS keeps the thread's TLS address there).
uint32_t currentThreadHandle();
const void* currentThreadToken();
// The handle of the thread whose token this is.
uint32_t handleOfToken(const void* token);

// The virtual time, in nanoseconds: it moves only when every game thread waits and one waits with a timeout, to that
// timeout.
uint64_t virtualTimeNs();

// What runs first on each new game thread's host thread (the platform's float mode); none by default.
void setThreadSetup(void (*setup)());

}  // namespace kernel
}  // namespace sdk
}  // namespace albw

#endif
