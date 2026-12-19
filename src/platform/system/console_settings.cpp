#include "console_settings.h"

#include <cstdlib>
#include <cstring>

namespace albw_system {

const char* const kConsoleTable = "console";

namespace {

const char* const kLanguages[] = {"japanese", "english", "french",     "german",  "italian", "spanish",
                                  "chinese",  "korean",  "dutch", "portuguese", "russian", "chinese_traditional"};
constexpr int kLanguageCount = static_cast<int>(sizeof(kLanguages) / sizeof(kLanguages[0]));

// UTF-8 to UTF-16 code units; a malformed byte becomes U+FFFD. Stops after `max_chars` characters.
std::vector<uint16_t> utf16(const std::string& s, int max_chars, bool* cut) {
    std::vector<uint16_t> out;
    int chars = 0;
    *cut = false;
    for (size_t i = 0; i < s.size();) {
        uint32_t c = static_cast<uint8_t>(s[i]);
        int n = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
        if (n == 0 || i + n > s.size()) {
            c = 0xFFFD;
            n = 1;
        } else if (n > 1) {
            c &= 0x7F >> n;
            for (int k = 1; k < n; ++k)
                c = (c << 6) | (static_cast<uint8_t>(s[i + k]) & 0x3F);
        }
        i += n;
        if (chars == max_chars) {
            *cut = true;
            break;
        }
        ++chars;
        if (c >= 0x10000) {
            c -= 0x10000;
            out.push_back(static_cast<uint16_t>(0xD800 | (c >> 10)));
            out.push_back(static_cast<uint16_t>(0xDC00 | (c & 0x3FF)));
        } else {
            out.push_back(static_cast<uint16_t>(c));
        }
    }
    return out;
}

}  // namespace

const char* console_language_name(int language) {
    return language >= 0 && language < kLanguageCount ? kLanguages[language] : "";
}

ConsoleSettingsConfig console_config_from_doc(const albw_input::TomlDoc& doc, std::vector<std::string>* problems_out) {
    ConsoleSettingsConfig c;
    std::vector<std::string> problems;
    auto num = [&](const albw_input::TomlValue& v, long long lo, long long hi, int* dst, const char* key) {
        if (v.type == albw_input::TomlValue::kInt && v.num >= lo && v.num <= hi)
            *dst = static_cast<int>(v.num);
        else
            problems.push_back(std::string("console.") + key + ": expected a whole number from " + std::to_string(lo) +
                               " to " + std::to_string(hi) + "; kept " + std::to_string(*dst));
    };
    auto flag = [&](const albw_input::TomlValue& v, bool* dst, const char* key) {
        if (v.type == albw_input::TomlValue::kBool)
            *dst = v.flag;
        else
            problems.push_back(std::string("console.") + key + ": expected true or false; kept " +
                               (*dst ? "true" : "false"));
    };
    for (const auto& kv : doc.values) {
        if (kv.first.compare(0, 8, "console.") != 0)
            continue;   // another module's table
        const albw_input::TomlValue& v = kv.second;
        if (kv.first == "console.region") {
            num(v, 0, 6, &c.region, "region");
        } else if (kv.first == "console.language") {
            int found = -1;
            for (int i = 0; i < kLanguageCount && v.type == albw_input::TomlValue::kString; ++i)
                if (v.str == kLanguages[i])
                    found = i;
            if (found >= 0)
                c.language = found;
            else
                problems.push_back(std::string("console.language: not a language name; kept ") +
                                   console_language_name(c.language));
        } else if (kv.first == "console.country") {
            num(v, 0, 255, &c.country, "country");
        } else if (kv.first == "console.state") {
            num(v, 0, 255, &c.state, "state");
        } else if (kv.first == "console.eula_accepted") {
            flag(v, &c.eula_accepted, "eula_accepted");
        } else if (kv.first == "console.parental_restriction") {
            flag(v, &c.parental_restriction, "parental_restriction");
        } else if (kv.first == "console.user_name") {
            if (v.type != albw_input::TomlValue::kString) {
                problems.push_back("console.user_name: expected text in quotes; kept " + c.user_name);
            } else {
                bool cut = false;
                utf16(v.str, kUserNameChars, &cut);
                c.user_name = v.str;
                if (cut)
                    problems.push_back("console.user_name: longer than 10 characters; the rest is left out");
            }
        } else if (kv.first == "console.stereo_camera") {
            float f[8];
            int n = 0;
            if (v.type == albw_input::TomlValue::kString) {
                const char* p = v.str.c_str();
                char* end = nullptr;
                for (; n < 8; ++n) {
                    f[n] = std::strtof(p, &end);
                    if (end == p)
                        break;
                    p = end;
                }
                while (*p == ' ')
                    ++p;
                if (*p)
                    n = 0;
            }
            if (n == 8)
                std::memcpy(c.stereo_camera, f, sizeof f);
            else
                problems.push_back("console.stereo_camera: expected eight numbers in quotes; kept the defaults");
        } else {
            problems.push_back(kv.first + ": unknown key, ignored");
        }
    }
    if (problems_out)
        *problems_out = problems;
    return c;
}

ConsoleSettingsConfig parse_console_config(const std::string& text, std::vector<std::string>* problems) {
    albw_input::TomlDoc doc = albw_input::parse_toml(text);
    std::vector<std::string> p;
    ConsoleSettingsConfig c = console_config_from_doc(doc, &p);
    for (const std::string& e : doc.errors)
        p.push_back(e);
    if (problems)
        *problems = p;
    return c;
}

std::string console_default_settings_section() {
    ConsoleSettingsConfig d;
    return "# ---- The console's own settings, as a US 3DS would give them to the game. Nothing here needs changing.\n"
           "[console]\n"
           "# The console's language. This copy has english, french and spanish; any other shows english.\n"
           "language = \"" + std::string(console_language_name(d.language)) + "\"\n"
           "# The console's user name (up to 10 characters).\n"
           "user_name = \"" + d.user_name + "\"\n"
           "# The console's region: 0 Japan, 1 the Americas, 2 Europe, 3 Australia, 4 China, 5 Korea, 6 Taiwan.\n"
           "region = " + std::to_string(d.region) + "\n"
           "# The console's country code (49 the United States) and state or province code (0 none).\n"
           "country = " + std::to_string(d.country) + "\n"
           "state = " + std::to_string(d.state) + "\n"
           "# Whether the console's user agreement was accepted.\n"
           "eula_accepted = " + (d.eula_accepted ? "true" : "false") + "\n"
           "# One of the console's parental restrictions (bit 5 of them).\n"
           "parental_restriction = " + (d.parental_restriction ? "true" : "false") + "\n" +
           "# The console's stereo camera settings (eight numbers), read only for the 3D effect.\n"
           "stereo_camera = \"62.0 289.0 76.80 46.08 10.0 5.0 55.58 21.57\"\n";
}

uint8_t ConsoleSettings::region() { return static_cast<uint8_t>(cfg_.region); }

uint8_t ConsoleSettings::language() { return static_cast<uint8_t>(cfg_.language); }

uint8_t ConsoleSettings::country() { return static_cast<uint8_t>(cfg_.country); }

void ConsoleSettings::simpleAddress(uint8_t* out) {
    std::memset(out, 0, kSimpleAddressSize);
    out[2] = static_cast<uint8_t>(cfg_.state);
    out[3] = static_cast<uint8_t>(cfg_.country);
}

bool ConsoleSettings::eulaAgreed() { return cfg_.eula_accepted; }

bool ConsoleSettings::restrictionBit5() { return cfg_.parental_restriction; }

void ConsoleSettings::userName(uint8_t* out) {
    std::memset(out, 0, kUserNameSize);
    bool cut = false;
    const std::vector<uint16_t> units = utf16(cfg_.user_name, kUserNameChars, &cut);
    for (size_t i = 0; i < units.size() && 2 * i + 1 < kUserNameSize; ++i) {
        out[2 * i] = static_cast<uint8_t>(units[i]);
        out[2 * i + 1] = static_cast<uint8_t>(units[i] >> 8);
    }
}

void ConsoleSettings::stereoCamera(uint8_t* out) { std::memcpy(out, cfg_.stereo_camera, kStereoCameraSize); }

}  // namespace albw_system
