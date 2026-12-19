// The system settings' side as the game's code reaches it (game/sdk/system_settings.h).
#include "game/sdk/system_settings.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The settings when none are set: each read stops the program at the library function it stands for.
class NoSettings final : public SystemSettings {
public:
    uint8_t region() override { notPorted(0x003D25A0); }
    uint8_t language() override { notPorted(0x003D239C); }
    uint8_t country() override { notPorted(0x003D2360); }
    void simpleAddress(uint8_t*) override { notPorted(0x003D2490); }
    bool eulaAgreed() override { notPorted(0x003D2410); }
    bool restrictionBit5() override { notPorted(0x003D252C); }
    void userName(uint8_t*) override { notPorted(0x003D23D8); }
    void stereoCamera(uint8_t*) override { notPorted(0x00108630); }
};

NoSettings gNoSettings;
SystemSettings* gSettings = &gNoSettings;

}  // namespace

SystemSettings& systemSettings() { return *gSettings; }

void setSystemSettings(SystemSettings* settings) { gSettings = settings ? settings : &gNoSettings; }

}  // namespace albw
