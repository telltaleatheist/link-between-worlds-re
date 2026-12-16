#include "audio_config.h"

namespace albw_audio {

const char* const kAudioTable = "audio";

AudioConfig audio_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems_out) {
    AudioConfig c;
    std::vector<std::string> problems;
    auto get_int = [&](const char* key, long long lo, long long hi, int* dest) {
        auto it = doc.values.find(std::string("audio.") + key);
        if (it == doc.values.end()) return;
        if (it->second.type == albw_input::TomlValue::kInt && it->second.num >= lo && it->second.num <= hi) {
            *dest = (int)it->second.num;
        } else {
            problems.push_back(std::string("audio.") + key + ": expected a whole number from " + std::to_string(lo) + " to " +
                               std::to_string(hi) + "; kept " + std::to_string(*dest));
        }
    };
    get_int("volume", 0, 100, &c.volume);
    get_int("target_ms", 10, 1000, &c.target_ms);
    get_int("max_ms", 20, 5000, &c.max_ms);
    auto m = doc.values.find("audio.mute");
    if (m != doc.values.end()) {
        if (m->second.type == albw_input::TomlValue::kBool) c.mute = m->second.flag;
        else problems.push_back("audio.mute: expected true or false; kept false");
    }
    if (c.max_ms < c.target_ms + 20) {
        problems.push_back("audio.max_ms: must be at least target_ms + 20; using " + std::to_string(c.target_ms + 200));
        c.max_ms = c.target_ms + 200;
    }
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 6, "audio.") != 0) continue;   // another module's table
        if (kv.first != "audio.volume" && kv.first != "audio.mute" && kv.first != "audio.target_ms" && kv.first != "audio.max_ms")
            problems.push_back(kv.first + ": unknown key, ignored");
    }
    if (problems_out) *problems_out = problems;
    return c;
}

AudioConfig parse_audio_config(const std::string& text, std::vector<std::string>* problems) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p;
    AudioConfig c = audio_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors) p.push_back(e);
    if (problems) *problems = p;
    return c;
}

std::string default_settings_section() {
    AudioConfig d;
    return "# ---- Sound.\n"
           "[audio]\n"
           "# How loud, in percent of full volume (0 to 100).\n"
           "volume = " + std::to_string(d.volume) + "\n"
           "# true silences the game without changing the volume.\n"
           "mute = false\n"
           "# How much sound is kept ready, in milliseconds (10 to 1000). More is safer against stutter; less answers sooner.\n"
           "target_ms = " + std::to_string(d.target_ms) + "\n"
           "# The most sound that may wait, in milliseconds (at least target_ms + 20). Past this the oldest sound is dropped.\n"
           "max_ms = " + std::to_string(d.max_ms) + "\n";
}

}  // namespace albw_audio
