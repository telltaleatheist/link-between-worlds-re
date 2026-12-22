// The input library's side as the game's code reaches it (game/sdk/input_library.h).
#include "game/sdk/input_library.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The library when none is set: each call stops the program (noLibrary) at the library function it stands for.
class NoLibrary final : public InputLibrary {
public:
    void initialize() override { noLibrary(0x00101434, "input library"); }
    const void* padDevice() override { noLibrary(0x003D55A8, "input library"); }
    const void* touchPanelDevice() override { noLibrary(0x003D37F4, "input library"); }
    AccelerometerReader* makeAccelerometerReader() override { noLibrary(0x003D52C4, "input library"); }
    int32_t readPadEntries(const void*, PadStatus*, int32_t) override { noLibrary(0x003E5F2C, "input library"); }
    PadSystemState padSystemState() override { noLibrary(0x003CD750, "input library"); }
    bool readTouchPanel(TouchPanelReader*, TouchPanelStatus*) override { noLibrary(0x003D48F4, "input library"); }
    bool readAccelerometer(AccelerometerReader*, AccelerometerStatus*) override {
        noLibrary(0x003D4D38, "input library");
    }
    void convertAccelerometer(AccelerometerReader*, float*, int32_t, const AccelerometerStatus*) override {
        noLibrary(0x003D4DFC, "input library");
    }
    bool readDebugPad(void*, void*) override { noLibrary(0x003D3904, "input library"); }
};

NoLibrary gNoLibrary;
InputLibrary* gLibrary = &gNoLibrary;

}  // namespace

InputLibrary& inputLibrary() { return *gLibrary; }

void setInputLibrary(InputLibrary* library) { gLibrary = library ? library : &gNoLibrary; }

}  // namespace albw
