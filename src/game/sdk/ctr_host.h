// The 3DS system calls the game's start-up makes, as the game calls them (nn::os, nn::fs, nn::dbg), each answered
// through one table of host functions (docs/native-objects.md, "The start-up"; docs/fixes.md, FIX (A) rows). The
// table starts with fixed stand-ins, so the tests and headless runs give the same answers every time; the platform
// layer installs the host's own (src/platform/ctr/ctr_host.cpp). Game code never reaches the host except through it.
#ifndef ALBW_GAME_SDK_CTR_HOST_H
#define ALBW_GAME_SDK_CTR_HOST_H

#include <cstdint>

namespace albw {
namespace sdk {

// What the game gives nn::os to start a thread (0x00104248, called from sead::Thread::start 0x0049BD4C): the thread's
// entry function and argument, the top of its stack and its priority. The host answers with the thread's handle; the
// kernel (kernel.h) runs it (docs/native-objects.md, "Threads").
struct ThreadStart {
    void (*entry)(void*) = nullptr;   // sead::Thread::threadEntry (0x0049BBCC) for sead's threads
    const void* argument = nullptr;   // the sead::Thread it runs
    uint32_t stackTop3ds = 0;      // the stack's 3DS address plus its size
    int32_t priority = 0;          // the 3DS's priority
    int32_t idealProcessor = 0;    // -2: any
    uint32_t* handleOut = nullptr; // where the thread's OS handle goes (the 8-byte object's first word)
};

struct Host {
    uint64_t (*systemTick)();             // svc 0x28 GetSystemTick: 268,111,856 ticks a second
    uint32_t (*currentThreadId)();        // svc 0x37 GetThreadId on the running thread
    int32_t (*currentThreadPriority)();   // svc 0x0B GetThreadPriority on the running thread
    // nn::fs: the RomFS mount the file-device manager makes at start-up.
    void (*fsInitialize)();
    uint32_t (*romRequiredMemorySize)(int32_t maxFile, int32_t maxDirectory, bool useCache);
    int32_t (*mountRom)(int32_t maxFile, int32_t maxDirectory, void* workMemory, uint32_t workSize, bool useCache);
    // svc 0x08 CreateThread (through nn::os 0x00104248): the new thread's handle. The kernel runs the thread.
    uint32_t (*startThread)(const ThreadStart& start);
    // svc 0x37 GetThreadId on a thread's handle.
    uint32_t (*threadId)(uint32_t handle);
    // The console's own requests, as nn::applet keeps them. A PC has none: the stand-ins answer no.
    bool (*homePressed)();         // 0x003E46A4: the HOME button, not answered yet
    void (*forgetHomePress)();     // 0x00105804
    bool (*powerPressed)();        // 0x003E5120
    bool (*sleepAsked)();          // 0x00104F68: the console closed, and the program asked whether it may sleep
    void (*answerSleep)(bool yes);   // 0x00104A2C
};

const Host& host();
void installHost(const Host& host);

// The stand-ins: the tick counts up by kStandInTickStep from kStandInTickStep at each call; the main thread is
// kStandInThreadId at the main thread's priority, 0x30 (the exheader's), and the nth thread started has the handle
// kStandInThreadHandleBase + n and the id kStandInThreadId + n; the RomFS mount succeeds and asks for
// kStandInRomWorkSize bytes.
extern const Host kStandIns;
constexpr uint64_t kStandInTickStep = 0x10000;
constexpr uint32_t kStandInThreadHandleBase = 0xD000;   // the handle of the nth thread started is this plus n
constexpr uint32_t kStandInThreadId = 0x20;
constexpr int32_t kMainThreadPriority = 0x30;
constexpr uint32_t kStandInRomWorkSize = 0x1000;
void resetStandIns();   // the tick count back to its start
// The starts the stand-in has answered, in order.
const ThreadStart* standInStartedThreads(int32_t* count);

// nn::dbg's panic (0x0010A98C, given a result code): the original stops the program. So does ours, with a message.
[[noreturn]] void panic(const char* what, uint32_t result);
// nn::err's fatal error (0x0010AC24, given a result and the caller's address; through 0x00104560 the console shows its
// error screen and stops): ours stops the program with a message, as the panic does.
[[noreturn]] void fatalError(const char* what, uint32_t result);

}  // namespace sdk
}  // namespace albw

namespace nn {
namespace os {
uint64_t GetSystemTick();        // 0x0010DA24 (nn::os::Tick's constructor: the tick into an 8-byte value)
// The ticks in a second, the word at 0x00715458 the static initializer 0x005B95F4 sets (its +0x08 and +0x10 the
// largest and smallest tick spans).
constexpr int64_t kTicksPerSecond = 268111856;
// 0x00104338, nn::os::Thread::Sleep: 13,431 ns or more through svc 0x0A; less is a counted spin (0x00106348).
void Sleep(int64_t ns);
// A span of ticks as nanoseconds, inlined in 0x0049BCF4: the upper 64 bits of the 96-bit product of the span (its high
// word signed) and 0x3_BAD34AEE (2^32 times 10^9 over the tick rate, rounded).
int64_t TickSpanToNanoseconds(int64_t ticks);
uint32_t GetCurrentThreadId();   // 0x0010EAE8 on the pseudo-handle 0xFFFF8000 (0x006B2DAC)
int32_t GetCurrentThreadPriority();   // 0x0010F228 on the main thread's handle (0x00716124)
// 0x00104248 (svc 0x08, the handle into the thread's object, the thread to the kernel), then 0x0010EAE8 on the thread
// made: its id. A failure would panic (0x0010A98C).
uint32_t StartThread(const albw::sdk::ThreadStart& start);
int32_t KernelPriority(int32_t priority);   // 0x001042B8, inside 0x00104248
void WaitThread(uint32_t handle);   // svc 0x24 WaitSynchronization1 on a thread's handle, no timeout (in 0x0049BE50)
void CloseThread(uint32_t handle);  // svc 0x23 CloseHandle on an ended thread's handle (in 0x0049C008)
void SleepThread(int64_t ns);       // svc 0x0A SleepThread (0x00106388 with 0: a yield)
}  // namespace os

namespace fs {
void Initialize();                                                          // 0x00108010
uint32_t GetRomRequiredMemorySize(int32_t maxFile, int32_t maxDirectory, bool useCache);   // 0x0010D0F4
// 0x0010D150
int32_t MountRom(int32_t maxFile, int32_t maxDirectory, void* workMemory, uint32_t workSize, bool useCache);
}  // namespace fs
}  // namespace nn

#endif
