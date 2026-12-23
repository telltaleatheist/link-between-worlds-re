#include "video_config.h"

namespace albw_gfx {

const char* const kVideoTable = "video";

VideoConfig video_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems) {
    using albw_input::TomlValue;
    VideoConfig c;
    const auto say = [&](const std::string& what) {
        if (problems)
            problems->push_back(what);
    };
    const auto size = [&](const std::string& key, const TomlValue& v, int low, int* out) {
        if (v.type == TomlValue::kInt && v.num >= low && v.num <= 16384)
            *out = int(v.num);
        else
            say(key + ": expected a whole number from " + std::to_string(low) + " to 16384; kept " + std::to_string(*out));
    };
    const auto yes = [&](const std::string& key, const TomlValue& v, bool* out) {
        if (v.type == TomlValue::kBool)
            *out = v.flag;
        else
            say(key + ": expected true or false; kept " + (*out ? "true" : "false"));
    };
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 6, "video.") != 0)
            continue;   // another module's table
        const std::string key = kv.first.substr(6);
        if (key == "window_width")
            size(kv.first, kv.second, 400, &c.window_width);
        else if (key == "window_height")
            size(kv.first, kv.second, 240, &c.window_height);
        else if (key == "fullscreen")
            yes(kv.first, kv.second, &c.fullscreen);
        else if (key == "vsync")
            yes(kv.first, kv.second, &c.vsync);
        else
            say(kv.first + ": unknown key, ignored");
    }
    return c;
}

std::string default_video_section() {
    const VideoConfig c;
    const auto word = [](bool b) { return std::string(b ? "true" : "false"); };
    return "# ---- The picture.\n"
           "[video]\n"
           "# The window's size when the game starts. The 3DS's top screen is 400 by 240.\n"
           "window_width = " + std::to_string(c.window_width) + "\n"
           "window_height = " + std::to_string(c.window_height) + "\n"
           "# true fills the whole screen.\n"
           "fullscreen = " + word(c.fullscreen) + "\n"
           "# true shows each picture with the screen's refresh, so it never tears. false shows it a little sooner.\n"
           "vsync = " + word(c.vsync) + "\n";
}

}  // namespace albw_gfx
