// The input library's side as the game's code reaches it (game/sdk/input_library.h).
#include "game/sdk/input_library.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The library when none is set: each call stops the program at the library function it stands for.
class NoLibrary final : public InputLibrary {
public:
    void initialize() override { notPorted(0x00101434); }
    PadReader* makePadReader() override { notPorted(0x003D5684); }
    const void* touchPanelDevice() override { notPorted(0x003D37F4); }
    AccelerometerReader* makeAccelerometerReader() override { notPorted(0x003D52C4); }
    bool readPad(PadReader*, PadStatus*) override { notPorted(0x003D3800); }
    bool readTouchPanel(TouchPanelReader*, TouchPanelStatus*) override { notPorted(0x003D48F4); }
    bool readAccelerometer(AccelerometerReader*, AccelerometerStatus*) override { notPorted(0x003D4D38); }
    void convertAccelerometer(AccelerometerReader*, float*, int32_t, const AccelerometerStatus*) override {
        notPorted(0x003D4DFC);
    }
    bool readDebugPad(void*, void*) override { notPorted(0x003D3904); }
    void normalizeStick(PadReader*, float*, float*, int16_t, int16_t) override { notPorted(0x003D566C); }
};

NoLibrary gNoLibrary;
InputLibrary* gLibrary = &gNoLibrary;

}  // namespace

InputLibrary& inputLibrary() { return *gLibrary; }

void setInputLibrary(InputLibrary* library) { gLibrary = library ? library : &gNoLibrary; }

}  // namespace albw
