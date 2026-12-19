// nn::cfg, the console's system settings, as the game's code reaches it: the seven reads 0x00297AD8 makes when the
// engine singleton is prepared (docs/regions.md), and the stereo camera settings the render singleton's cameras read. The platform layer answers them (FIX (A), docs/fixes.md).
#ifndef ALBW_GAME_SDK_SYSTEM_SETTINGS_H
#define ALBW_GAME_SDK_SYSTEM_SETTINGS_H

#include <cstdint>

namespace albw {

class SystemSettings {
public:
    static constexpr uint32_t kSimpleAddressSize = 0x1008;
    static constexpr uint32_t kUserNameSize = 0x18;
    static constexpr uint32_t kStereoCameraSize = 0x20;

    // 0x003D25A0 (over 0x003D2564, cfg:u's GetRegion): the console's region (1 for the Americas).
    virtual uint8_t region() = 0;
    // 0x003D239C: config block 0xA0002, the console's language (1 English, 2 French, 5 Spanish, ...).
    virtual uint8_t language() = 0;
    // 0x003D2360: config block 0xB0000's top byte, the country.
    virtual uint8_t country() = 0;
    // 0x003D2490: config blocks 0xB0000 (4 bytes), 0xB0001 and 0xB0002 (0x800 bytes each: the country's and the
    // state's names) and 0xB0003 (two halfwords), one after the other.
    virtual void simpleAddress(uint8_t* out) = 0;
    // 0x003D2410: whether config block 0xD0000's EULA version is at least the title's own.
    virtual bool eulaAgreed() = 0;
    // 0x003D252C: bit 5 of config block 0xC0000's first word (the parental controls' restrictions).
    virtual bool restrictionBit5() = 0;
    // 0x003D23D8: the first 0x18 bytes of config block 0xA0000 (the console's user name, UTF-16).
    virtual void userName(uint8_t* out) = 0;
    // 0x00108630 (cfg:u's GetConfigInfoBlk2, between nn::cfg's Initialize 0x0010140C and Finalize 0x001024E0, in
    // 0x003E22D4): config block 0x50005, the stereo camera settings (eight floats).
    virtual void stereoCamera(uint8_t* out) = 0;

protected:
    ~SystemSettings() = default;
};

// The settings the game's code reads, set by the platform layer (or a test). With none set, a read stops the program
// as not ported at the library function it stands for.
SystemSettings& systemSettings();
void setSystemSettings(SystemSettings* settings);

}  // namespace albw

#endif
