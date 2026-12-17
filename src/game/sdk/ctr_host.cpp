// The 3DS system calls of the start-up, answered through the host table (ctr_host.h).
#include "game/sdk/ctr_host.h"

#include <cstdio>

#include "game/common/not_ported.h"

namespace albw {
namespace sdk {

namespace {

uint64_t sStandInTick;

uint64_t standInTick() {
    sStandInTick += kStandInTickStep;
    return sStandInTick;
}
uint32_t standInThreadId() { return kStandInThreadId; }
int32_t standInPriority() { return kMainThreadPriority; }
void standInFsInitialize() {}
uint32_t standInRomSize(int32_t, int32_t, bool) { return kStandInRomWorkSize; }
int32_t standInMountRom(int32_t, int32_t, void*, uint32_t, bool) { return 0; }

constexpr int32_t kMaxStandInThreads = 16;
ThreadStart sStarted[kMaxStandInThreads];
int32_t sStartedCount;

uint32_t standInStartThread(const ThreadStart& start) {
    if (sStartedCount < kMaxStandInThreads)
        sStarted[sStartedCount] = start;
    ++sStartedCount;
    if (start.handleOut)
        *start.handleOut = kStandInThreadHandleBase + static_cast<uint32_t>(sStartedCount);
    return kStandInThreadId + static_cast<uint32_t>(sStartedCount);
}

Host sHost = {standInTick,        standInThreadId, standInPriority,   standInFsInitialize,
              standInRomSize,     standInMountRom, standInStartThread};

}  // namespace

const Host kStandIns = {standInTick,    standInThreadId, standInPriority,   standInFsInitialize,
                        standInRomSize, standInMountRom, standInStartThread};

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

}  // namespace sdk
}  // namespace albw

namespace nn {
namespace os {
uint64_t GetSystemTick() { return albw::sdk::host().systemTick(); }
uint32_t GetCurrentThreadId() { return albw::sdk::host().currentThreadId(); }
int32_t GetCurrentThreadPriority() { return albw::sdk::host().currentThreadPriority(); }
uint32_t StartThread(const albw::sdk::ThreadStart& start) { return albw::sdk::host().startThread(start); }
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
