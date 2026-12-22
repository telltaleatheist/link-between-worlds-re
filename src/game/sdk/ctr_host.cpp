// The 3DS system calls of the start-up, answered through the host table (ctr_host.h).
#include "game/sdk/ctr_host.h"

#include <cstdio>

#include "game/common/not_ported.h"
#include "game/sdk/kernel.h"

namespace albw {
namespace sdk {

namespace {

uint64_t sStandInTick;

uint64_t standInTick() {
    sStandInTick += kStandInTickStep;
    return sStandInTick;
}
uint32_t standInThreadIdOf(uint32_t handle) { return kStandInThreadId + (handle - kStandInThreadHandleBase); }
uint32_t standInThreadId() {
    const uint32_t handle = kernel::currentThreadHandle();
    return handle ? standInThreadIdOf(handle) : kStandInThreadId;
}
int32_t standInPriority() { return kMainThreadPriority; }
void standInFsInitialize() {}
uint32_t standInRomSize(int32_t, int32_t, bool) { return kStandInRomWorkSize; }
int32_t standInMountRom(int32_t, int32_t, void*, uint32_t, bool) { return 0; }
bool never() { return false; }
void nothing() {}
void noAnswer(bool) {}

constexpr int32_t kMaxStandInThreads = 16;
ThreadStart sStarted[kMaxStandInThreads];
int32_t sStartedCount;

uint32_t standInStartThread(const ThreadStart& start) {
    if (sStartedCount < kMaxStandInThreads)
        sStarted[sStartedCount] = start;
    ++sStartedCount;
    return kStandInThreadHandleBase + static_cast<uint32_t>(sStartedCount);
}

Host sHost = {standInTick,    standInThreadId, standInPriority,    standInFsInitialize,
              standInRomSize, standInMountRom, standInStartThread, standInThreadIdOf,
              never,         nothing,         never,             never,
              noAnswer};

}  // namespace

const Host kStandIns = {standInTick,    standInThreadId, standInPriority,    standInFsInitialize,
                        standInRomSize, standInMountRom, standInStartThread, standInThreadIdOf,
                        never,         nothing,         never,             never,
                        noAnswer};

const ThreadStart* standInStartedThreads(int32_t* count) {
    *count = sStartedCount < kMaxStandInThreads ? sStartedCount : kMaxStandInThreads;
    return sStarted;
}

const Host& host() { return sHost; }
void installHost(const Host& host_) { sHost = host_; }
void resetStandIns() {
    sStandInTick = 0;
    sStartedCount = 0;
}

void panic(const char* what, uint32_t result) {
    std::fprintf(stderr, "the game stopped: %s ", what);
    char line[32];
    std::snprintf(line, sizeof line, "(result 0x%08X)", static_cast<unsigned>(result));
    stopProgram(kExitGameStopped, line);
}

// 0x0010AC24
void fatalError(const char* what, uint32_t result) {
    std::fprintf(stderr, "the game stopped with a fatal error: %s ", what);
    char line[32];
    std::snprintf(line, sizeof line, "(result 0x%08X)", static_cast<unsigned>(result));
    stopProgram(kExitGameStopped, line);
}

}  // namespace sdk
}  // namespace albw

namespace nn {
namespace os {
uint64_t GetSystemTick() { return albw::sdk::host().systemTick(); }
uint32_t GetCurrentThreadId() { return albw::sdk::host().currentThreadId(); }
int32_t GetCurrentThreadPriority() { return albw::sdk::host().currentThreadPriority(); }
// 0x001042B8: the game's priority as the kernel's. 0 to 0x20 lie 0x20 above; two ranges of large values (nn::os's
// own, not named) map to 0x18 to 0x3F and 0 to 0x40; anything else is -1, which the kernel refuses.
int32_t KernelPriority(int32_t priority) {
    const uint32_t p = static_cast<uint32_t>(priority);
    if (p <= 0x20)
        return static_cast<int32_t>(p + 0x20);
    if (p + 0xAEF62B00u <= 0x27)
        return static_cast<int32_t>(p + 0xAEF62B00u + 0x18);
    const uint32_t r = p + 0x93725B00u;
    return r > 0x40 ? -1 : static_cast<int32_t>(r);
}

uint32_t StartThread(const albw::sdk::ThreadStart& start) {
    const uint32_t handle = albw::sdk::host().startThread(start);
    if (!albw::sdk::kernel::createThread(start.entry, const_cast<void*>(start.argument),
                                         KernelPriority(start.priority), handle))
        // sead's start panics on the refusal (0x0049BDE0): its summary is not 3, out of resource
        albw::sdk::panic("the kernel refused the thread's priority", albw::sdk::kernel::kResultPriorityRefused);
    if (start.handleOut)
        *start.handleOut = handle;
    return albw::sdk::host().threadId(handle);
}
void WaitThread(uint32_t handle) { albw::sdk::kernel::waitThread(handle); }
void CloseThread(uint32_t handle) { albw::sdk::kernel::closeThread(handle); }
void SleepThread(int64_t ns) { albw::sdk::kernel::sleepThread(ns); }
int64_t TickSpanToNanoseconds(int64_t ticks) {
    constexpr uint32_t kLow = 0xBAD34AEE;
    const uint64_t t = static_cast<uint64_t>(ticks);
    const uint32_t lo = static_cast<uint32_t>(t), hi = static_cast<uint32_t>(t >> 32);
    const uint64_t ns = (static_cast<uint64_t>(hi * 3u) << 32) + ((static_cast<uint64_t>(lo) * kLow) >> 32) +
                        static_cast<uint64_t>(static_cast<int64_t>(static_cast<int32_t>(hi)) * kLow) +
                        static_cast<uint64_t>(lo) * 3u;
    return static_cast<int64_t>(ns);
}

// 0x00104338
void Sleep(int64_t ns) {
    if (ns >= 0x3477) {
        SleepThread(ns);   // 0x00106394
        return;
    }
    // FIX (A): the original spins in 0x00106348 for a count worked out from the 3DS's clock (two a loop); a host's
    // spin of that count is no time at all, and no game thread can run meanwhile on the one core either way, so ours
    // returns at once (docs/fixes.md)
}
}  // namespace os

namespace fs {
void Initialize() { albw::sdk::host().fsInitialize(); }
uint32_t GetRomRequiredMemorySize(int32_t maxFile, int32_t maxDirectory, bool useCache) {
    return albw::sdk::host().romRequiredMemorySize(maxFile, maxDirectory, useCache);
}
int32_t MountRom(int32_t maxFile, int32_t maxDirectory, void* workMemory, uint32_t workSize, bool useCache) {
    return albw::sdk::host().mountRom(maxFile, maxDirectory, workMemory, workSize, useCache);
}
}  // namespace fs
}  // namespace nn
