// The player's picture settings: the [video] table of settings.toml (docs/config.md).
#pragma once
#include <string>
#include <vector>

#include "../../input/toml_lite.h"

namespace albw_gfx {

struct VideoConfig {
    int window_width = 800, window_height = 480;   // the 3DS's top screen, twice its size
    bool fullscreen = false;
    bool vsync = true;                             // off: a picture is shown at once, even in the middle of the screen's refresh
};

extern const char* const kVideoTable;   // "video"

// The table's values; a missing key keeps its default, an unknown one or a bad value is reported and ignored.
VideoConfig video_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
// This module's commented section of the default settings file.
std::string default_video_section();

}  // namespace albw_gfx
