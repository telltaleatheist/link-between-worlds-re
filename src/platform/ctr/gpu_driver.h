// The GPU driver the program gives the game: its records are dropped and its lists done at once, since what is drawn is
// what the game's code told our renderer (docs/draw-record.md). Its waits for the screens' refresh are the game clock's
// steps (src/platform/clock/step_wait.h): with a renderer the frame told until then is drawn, and the refresh shows the
// picture the game named (docs/renderer.md).
#ifndef ALBW_PLATFORM_CTR_GPU_DRIVER_H
#define ALBW_PLATFORM_CTR_GPU_DRIVER_H

#include <cstdint>

#include "../clock/step_wait.h"
#include "../gfx/renderer/frame_drawer.h"
#include "game/graphics/gpu_memory.h"
#include "game/sdk/gx.h"

namespace albw_ctr {

class ClockedGpuDriver final : public albw::gpu::GpuDriver {
public:
    struct Drawing {
        albw_gfx::record::Recorder* told;
        albw_gfx::FrameDrawer* drawer;
        albw_gfx::ScreenBuffers* screens;
    };
    // `drawing` null: no picture is made.
    ClockedGpuDriver(albw_clock::StepWait* steps, const Drawing* drawing) : steps_(steps), drawing_(drawing) {}

    void sendRecords() override {}
    uint32_t readRegister(uint32_t) override { return 0; }
    void flush(uint32_t, uint32_t) override {}
    void lockQueue() override {}
    void unlockQueue() override {}
    void waitForRefresh() override {
        if (drawing_)   // before the wait: the game's other threads run in it
            drawing_->drawer->draw(drawing_->told->end_frame());
        steps_->wait_for_step();
        if (drawing_)
            drawing_->screens->refresh();
    }
    void showPicture(const Picture& picture) override {
        if (drawing_)
            drawing_->screens->show_next(picture.screen == 0 ? albw_gfx::ScreenBuffers::Top : albw_gfx::ScreenBuffers::Bottom,
                                         nn::gx::virtualToPhysical(picture.left));
    }

private:
    albw_clock::StepWait* steps_;
    const Drawing* drawing_;
};

}  // namespace albw_ctr

#endif
