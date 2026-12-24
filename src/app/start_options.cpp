#include "start_options.h"

#include <cstdio>

#include "rekit/sdl/setup_serve.h"

namespace albw_app {

StartOptions parse_start(const std::vector<std::string>& given) {
    StartOptions o;
    // --write-dir goes with every question, before or after it.
    std::vector<std::string> args;
    for (size_t i = 0; i < given.size(); ++i) {
        if (given[i] == "--write-dir") {
            if (i + 1 < given.size())
                o.write_dir = given[++i];
        } else if (given[i].rfind("--write-dir=", 0) == 0) {
            o.write_dir = given[i].substr(12);
        } else {
            args.push_back(given[i]);
        }
    }
    size_t at = 0;
    if (!args.empty()) {
        const std::string& a = args[0];
        const bool alone = args.size() == 1;
        if (a == "--status" || a == "--version" || a == "--help" || a == "-h") {
            o.what = a == "--status" ? StartOptions::Status : a == "--version" ? StartOptions::Version : StartOptions::Help;
            if (!alone)
                o.unknown = args[1];
            return o;
        }
        if (a == "--setup") {
            const std::vector<std::string> rest(args.begin() + 1, args.end());
            if (rekit::sdl::serves_setup(rest)) {
                o.what = StartOptions::ServeSetup;
                o.serve = rest;
                return o;
            }
            const bool then_play = !rest.empty() && rest[0] == "--then-play";
            o.what = then_play ? StartOptions::SetupPlay : StartOptions::Setup;
            at = then_play ? 2 : 1;
        }
    }
    for (; at < args.size(); ++at) {
        const std::string& a = args[at];
        const auto value = [&](std::string* out) {
            if (at + 1 >= args.size() || args[at + 1].empty())
                return o.unknown = a, false;
            return *out = args[++at], true;
        };
        std::string size;
        if (a == "--windowed") {
            o.windowed = true;
        } else if (a == "--nosound") {
            o.nosound = true;
        } else if (a == "--hidden" || a == "--hidden-window") {
            o.hidden = true;
        } else if (a == "--ready-file") {
            value(&o.ready_file);
        } else if (a == "--picture") {
            value(&o.picture);
        } else if (a == "--window") {
            char x = 0, rest = 0;
            if (value(&size) && (std::sscanf(size.c_str(), "%5d%c%5d%c", &o.width, &x, &o.height, &rest) != 3 || x != 'x' || o.width < 320 ||
                                 o.height < 200 || o.width > 16384 || o.height > 16384))
                o.unknown = a + " " + size;
        } else {
            o.unknown = a;
        }
        if (!o.unknown.empty())
            return o;
    }
    return o;
}

}  // namespace albw_app
