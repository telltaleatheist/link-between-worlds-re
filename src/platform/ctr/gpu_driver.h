// The GPU driver the program gives the game: its records are dropped and its lists done at once, as nothing draws them
// yet. Its waits for the screens' refresh are the game clock's steps (src/platform/clock/step_wait.h), and with a
// renderer each refresh shows the picture the game named (docs/renderer.md).
#ifndef ALBW_PLATFORM_CTR_GPU_DRIVER_H
#define ALBW_PLATFORM_CTR_GPU_DRIVER_H

#include <cstdint>

#include "../clock/step_wait.h"
#include "../gfx/renderer/screen_buffers.h"
#include "game/graphics/gpu_memory.h"

namespace albw_ctr {

class ClockedGpuDriver final : public albw::gpu::GpuDriver {
public:
    // `screens` null: no picture is made.
    ClockedGpuDriver(albw_clock::StepWait* steps, albw_gfx::ScreenBuffers* screens) : steps_(steps), screens_(screens) {}

    void sendRecords() override {}
    uint32_t readRegister(uint32_t) override { return 0; }
    void flush(uint32_t, uint32_t) override {}
    void lockQueue() override {}
    void unlockQueue() override {}
    void waitForRefresh() override {
        steps_->wait_for_step();
        if (screens_)
            screens_->refresh();
    }
    void showPicture(const Picture& picture) override {
        if (screens_)
            screens_->show_next(picture.screen == 0 ? albw_gfx::ScreenBuffers::Top : albw_gfx::ScreenBuffers::Bottom, picture.left);
    }

private:
    albw_clock::StepWait* steps_;
    albw_gfx::ScreenBuffers* screens_;
};

}  // namespace albw_ctr

#endif
