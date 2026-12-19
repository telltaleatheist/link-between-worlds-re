// The console's system settings the game reads through nn::cfg (src/game/sdk/system_settings.h), answered from the
// settings file's [console] table (FIX (A), docs/fixes.md). The defaults are what a US console gives this US copy, so
// the player has nothing to set: region 1 (the Americas), English, the United States, the EULA accepted, no parental
// restriction and the user name "Link". docs/config.md lists the keys.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../../game/sdk/system_settings.h"
#include "../input/toml_lite.h"

namespace albw_system {

struct ConsoleSettingsConfig {
    int region = 1;                  // key region: 0 Japan, 1 the Americas, 2 Europe, 3 Australia, 4 China, 5 Korea, 6 Taiwan
    int language = 1;                // key language, by name: the console's language number (1 English)
    int country = 49;                // key country: the console's country code (49 the United States)
    int state = 0;                   // key state: the console's state or province code (0 none)
    bool eula_accepted = true;       // key eula_accepted
    bool parental_restriction = false;   // key parental_restriction: bit 5 of the parental controls' restrictions
    std::string user_name = "Link";  // key user_name: up to 10 characters
    // key stereo_camera: config block 0x50005's eight floats, as text. The defaults are the values commonly quoted for
    // it (3dbrew); they are not checked against a console. Only the stereo 3D camera reads them.
    float stereo_camera[8] = {62.0f, 289.0f, 76.80f, 46.08f, 10.0f, 5.0f, 55.58f, 21.57f};
};

constexpr int kUserNameChars = 10;   // the console's limit; the game reads 0x18 bytes (12 UTF-16 units)

extern const char* const kConsoleTable;   // "console"

// Reads only [console] over the defaults. Unknown keys and bad values are reported in `problems` (when not null); a bad
// value keeps the default, and a name longer than 10 characters is cut there and reported.
ConsoleSettingsConfig console_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
ConsoleSettingsConfig parse_console_config(const std::string& text, std::vector<std::string>* problems);
std::string console_default_settings_section();

// The language names the [console] table takes, by the console's numbers (0 japanese ... 11 chinese_traditional).
const char* console_language_name(int language);

class ConsoleSettings final : public albw::SystemSettings {
public:
    explicit ConsoleSettings(const ConsoleSettingsConfig& config = ConsoleSettingsConfig()) : cfg_(config) {}

    uint8_t region() override;
    uint8_t language() override;
    uint8_t country() override;
    // The country and state codes (+2, +3), no country or state names, and no coordinates.
    void simpleAddress(uint8_t* out) override;
    bool eulaAgreed() override;
    bool restrictionBit5() override;
    // The name in UTF-16 (little-endian), the rest of the 0x18 bytes zero.
    void userName(uint8_t* out) override;
    // The eight floats of the key stereo_camera, little-endian.
    void stereoCamera(uint8_t* out) override;

private:
    ConsoleSettingsConfig cfg_;
};

}  // namespace albw_system
