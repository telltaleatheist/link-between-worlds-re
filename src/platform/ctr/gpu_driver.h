// The GPU driver the program gives the game: its records are dropped and its lists done at once, as nothing draws them
// yet, and its waits for the screens' refresh are the game clock's steps (src/platform/clock/step_wait.h).
#ifndef ALBW_PLATFORM_CTR_GPU_DRIVER_H
#define ALBW_PLATFORM_CTR_GPU_DRIVER_H

#include <cstdint>

#include "../clock/step_wait.h"
#include "game/graphics/gpu_memory.h"

namespace albw_ctr {

class ClockedGpuDriver final : public albw::gpu::GpuDriver {
public:
    explicit ClockedGpuDriver(albw_clock::StepWait* steps) : steps_(steps) {}

    void sendRecords() override {}
    uint32_t readRegister(uint32_t) override { return 0; }
    void flush(uint32_t, uint32_t) override {}
    void lockQueue() override {}
    void unlockQueue() override {}
    void waitForRefresh() override { steps_->wait_for_step(); }

private:
    albw_clock::StepWait* steps_;
};

}  // namespace albw_ctr

#endif
