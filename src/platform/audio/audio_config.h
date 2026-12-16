// The [audio] table of settings.toml: volume, mute and the buffer policy's two sizes. Read from the parsed settings
// document like the other modules' tables (docs/config.md).
#pragma once
#include <string>
#include <vector>

#include "../input/toml_lite.h"

namespace albw_audio {

struct AudioConfig {
    int volume = 100;      // percent of full amplitude, 0 to 100 (linear)
    bool mute = false;
    int target_ms = 50;    // the queue is kept near this much sound; playing starts when it is reached
    int max_ms = 250;      // past this much queued, the oldest whole frames are dropped
};

extern const char* const kAudioTable;   // "audio"

// Reads only [audio] over the defaults. Unknown keys in [audio] and bad values are reported in `problems` (when not null);
// a bad value keeps the default.
AudioConfig audio_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems);
// The same from a text holding just [audio] (a convenience for tests and tools).
AudioConfig parse_audio_config(const std::string& text, std::vector<std::string>* problems);

// This module's commented section of the default settings file.
std::string default_settings_section();

}  // namespace albw_audio
