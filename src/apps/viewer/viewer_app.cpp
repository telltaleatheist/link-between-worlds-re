#include "viewer_app.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>

#include "audio_config.h"
#include "data_files.h"
#include "folders.h"
#include "game_clock.h"
#include "pad_input.h"
#include "settings.h"
#include "viewer.h"
#include "../../platform/system/float_mode.h"

namespace albw_viewer {

using namespace albw_input;

Args parse_args(int argc, const char* const* argv) {
    Args a;
    for (int i = 1; i < argc; i++) {
        const std::string s = argv[i];
        auto value = [&](std::string* to) {
            const size_t eq = s.find('=');
            if (eq != std::string::npos) { *to = s.substr(eq + 1); return true; }
            if (i + 1 < argc) { *to = argv[++i]; return true; }
            a.error = "The option " + s + " needs a value.";
            return false;
        };
        const std::string name = s.substr(0, s.find('='));
        std::string v;
        if (s == "--help" || s == "-h") a.help = true;
        else if (s == "--headless") a.headless = true;
        else if (s == "--pages") a.all_pages = true;
        else if (s == "--music-counts") a.music_counts = true;
        else if (s == "--menu") a.menu = true;
        else if (s == "--hud") a.hud = true;
        else if (name == "--scene") {
            if (value(&a.scene) && s.find('=') == std::string::npos && i + 1 < argc && std::string(argv[i + 1]).find_first_not_of("0123456789") == std::string::npos && argv[i + 1][0] != 0)
                a.scene_room = atoi(argv[++i]);
        }
        else if (name == "--language") { if (value(&a.language)) {} }
        else if (name == "--dump") { if (value(&a.dump)) {} }
        else if (name == "--code-bin") { if (value(&a.code_bin)) {} }
        else if (name == "--write-dir") { if (value(&a.write_dir)) {} }
        else if (name == "--strings") { if (value(&a.strings)) {} }
        else if (name == "--script") { if (value(&a.script)) {} }
        else if (name == "--dump-png") { if (value(&a.png_dir)) {} }
        else if (name == "--frames") {
            if (value(&v)) {
                char* end = nullptr;
                a.frames = strtol(v.c_str(), &end, 10);
                if (v.empty() || *end || a.frames < 0) a.error = "--frames takes a whole number of steps.";
            }
        } else if (s.compare(0, 2, "--") != 0 && a.dump.empty()) a.dump = s;   // a bare path is the dump
        else a.error = "Unknown option " + s + ". --help lists them.";
        if (!a.error.empty()) break;
    }
    return a;
}

bool parse_script(const std::string& text, std::vector<ScriptEvent>* out, std::string* why) {
    out->clear();
    size_t pos = 0;
    int line_no = 0;
    while (pos <= text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        line_no++;
        line = line.substr(0, line.find('#'));
        char action[32];
        long frame, len = 1;
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        const int got = sscanf(line.c_str(), "%ld %31s %ld", &frame, action, &len);
        if (got < 2 || frame < 0 || len < 1) {
            *why = "Script line " + std::to_string(line_no) + " is not \"<frame> <button> [<steps held>]\".";
            return false;
        }
        static const char* const ok[] = {"L", "R", "UP", "DOWN", "LEFT", "RIGHT", "A", "B", "X", "Y", "START", "SELECT", "ZL", "ZR", "shot",
                                  "LSTICK_UP", "LSTICK_DOWN", "LSTICK_LEFT", "LSTICK_RIGHT", "RSTICK_UP", "RSTICK_DOWN", "RSTICK_LEFT", "RSTICK_RIGHT"};
        bool known = false;
        for (const char* k : ok) known = known || strcmp(k, action) == 0;
        if (!known) {
            *why = "Script line " + std::to_string(line_no) + ": \"" + action + "\" is not a button.";
            return false;
        }
        out->push_back({frame, action, len});
    }
    return true;
}

static uint32_t button_bit(const std::string& n) {
    static const struct { const char* name; uint32_t bit; } t[] = {
        {"L", kL}, {"R", kR}, {"UP", kDpadUp}, {"DOWN", kDpadDown}, {"LEFT", kDpadLeft}, {"RIGHT", kDpadRight},
        {"A", kA}, {"B", kB}, {"X", kX}, {"Y", kY}, {"START", kStart}, {"SELECT", kSelect}, {"ZL", kZL}, {"ZR", kZR}};
    for (const auto& e : t) if (n == e.name) return e.bit;
    return 0;
}

static bool save_picture(const albw_ui::RasterImage& img, const std::string& path) {
    SDL_Surface* s = SDL_CreateSurfaceFrom((int)img.width, (int)img.height, SDL_PIXELFORMAT_RGBA32, (void*)img.rgba.data(), (int)img.width * 4);
    if (!s) return false;
    const bool ok = SDL_SavePNG(s, path.c_str());
    SDL_DestroySurface(s);
    return ok;
}

// The settings: the file in the write folder (made with every default on first run), the viewer's own table, the audio table.
struct Config {
    std::string dump, code_bin, language = "auto";
    int scale = 0;                    // 0: as large as the window allows
    albw_audio::AudioConfig audio;
    albw_clock::ClockConfig clock;
    albw_input::InputConfig input = albw_input::default_config();
    std::vector<std::string> problems;
};

static std::string viewer_section() {
    return "# ---- The viewer program (docs/viewer.md).\n[viewer]\n"
           "# The game dump to read: a decrypted .3ds image of your own cartridge. Empty: give it once on the command line (--dump); it is written here after it checks out.\n"
           "dump = \"\"\n"
           "# For developers: a code.bin file to use instead of the one inside the dump (which is read and checked in memory). Leave empty.\n"
           "code_bin = \"\"\n"
           "# Window pixels per screen pixel: 0 sizes the picture to the window (a whole number of pixels), 1 to 8 fixes it.\n"
           "scale = 0\n"
           "\n# ---- The game's own text (docs/messages.md).\n[text]\n"
           "# The language to show the game's text in: auto (the system's), or English, French, Spanish ... (what your dump holds). Falls back to English.\n"
           "language = \"auto\"\n";
}

static Config load_config(const albw_fs::Folders& folders) {
    Config c;
    std::vector<albw_settings::Section> sections = albw_settings::builtin_sections();
    sections.push_back({"viewer", {"viewer", "text"}, viewer_section()});
    albw_settings::write_default_settings(folders.settings_file, albw_settings::default_settings_text(sections));
    TomlDoc doc;
    if (!albw_settings::load_settings_file(folders.settings_file, &doc, &c.problems)) c.problems.push_back("The settings file could not be read; every default is used.");
    for (const std::string& p : albw_settings::document_problems(doc, sections)) c.problems.push_back(p);
    auto str = [&](const char* key) { auto it = doc.values.find(key); return it == doc.values.end() ? std::string() : it->second.str; };
    c.dump = str("viewer.dump");
    c.code_bin = str("viewer.code_bin");
    if (!str("text.language").empty()) c.language = str("text.language");
    auto sc = doc.values.find("viewer.scale");
    if (sc != doc.values.end() && sc->second.type == TomlValue::kInt && sc->second.num >= 0 && sc->second.num <= 8) c.scale = (int)sc->second.num;
    c.audio = albw_audio::audio_config_from_doc(doc, &c.problems);
    c.clock = albw_clock::clock_config_from_doc(doc, &c.problems);
    c.input = albw_input::input_config_from_doc(doc, &c.problems);
    return c;
}

static bool open_folders(const Args& a, albw_fs::Folders* f, std::string* why) { return albw_fs::resolve_folders(a.write_dir, f, why, true); }

static const char* kUsage =
    "viewer [--dump <game.3ds>] [--code-bin <code.bin> (developers)] [--write-dir <folder>] [--strings <strings.csv>] [--menu] [--hud] [--scene <stage> [room]] [--music-counts (developers)]\n"
    "       [--headless --frames N [--script <file>] [--dump-png <folder>]]\n"
    "The dump and code.bin may also be set in settings.toml under [viewer]. docs/viewer.md has the controls.\n";

static bool open_viewer(Viewer* v, const Args& a, const Config& c, const albw_fs::Folders& folders, std::string* why) {
    const std::string dump = !a.dump.empty() ? a.dump : c.dump;
    if (dump.empty()) {
        *why = "No game dump yet. Run the program once with --dump <your decrypted .3ds file>, or write its path as dump = \"...\" under [viewer] in " + folders.settings_file +
               ". It is remembered after that.";
        return false;
    }
    std::string strings = a.strings;
    if (strings.empty()) albw_fs::find_program_data_file("strings.csv", &strings);   // empty when not found: the overlay shows its keys
    v->set_language(!a.language.empty() ? a.language : c.language);
    std::string states;
    if (albw_fs::find_program_data_file("page_states.toml", &states)) {   // not found: every page opens by the by-name rule
        size_t n = 0;
        void* data = SDL_LoadFile(states.c_str(), &n);
        if (data) {
            v->set_page_states(std::string((const char*)data, n));
            SDL_free(data);
        }
    }
    if (!v->open(dump, !a.code_bin.empty() ? a.code_bin : c.code_bin, strings, why)) return false;
    if (v->code_checked() && dump != c.dump) {   // found and checked: the next run needs nothing
        std::string full = dump;
        const bool absolute = !full.empty() && (full[0] == '/' || full[0] == '\\' || (full.size() > 2 && full[1] == ':'));
        if (!absolute) { const char* cwd = SDL_GetCurrentDirectory(); if (cwd) { full = std::string(cwd) + "/" + dump; SDL_free((void*)cwd); } }
        albw_settings::remember_setting(folders.settings_file, "viewer", "dump", full);
    }
    v->set_stick_repeat(c.input.stick_threshold, c.input.repeat_delay, c.input.repeat_interval);
    if (a.hud || !a.scene.empty()) {
        std::string hud_file;
        size_t hn = 0;
        void* hd = albw_fs::find_program_data_file("hud.toml", &hud_file) ? SDL_LoadFile(hud_file.c_str(), &hn) : nullptr;
        if (!hd) { *why = "hud.toml was not found or could not be read (docs/viewer.md says where the program looks for its data)."; return false; }
        v->set_hud(std::string((const char*)hd, hn));
        SDL_free(hd);
        if (!a.scene.empty()) {
            std::string cond_file;
            size_t cn = 0;
            void* cd = albw_fs::find_program_data_file("room_music.toml", &cond_file) ? SDL_LoadFile(cond_file.c_str(), &cn) : nullptr;
            if (cd) {
                std::set<int> flags;
                std::vector<std::string> errs;
                albw_viewer::parse_room_music_conditions(std::string((const char*)cd, cn), &flags, &errs);
                SDL_free(cd);
                for (const std::string& e : errs) fprintf(stderr, "room_music.toml: %s\n", e.c_str());
                v->set_music_flags(flags);
            }
            v->set_scene(a.scene, a.scene_room);
        }
    }
    std::string menu_file;
    const bool have_menu_file = albw_fs::find_program_data_file("menu.toml", &menu_file);
    if (!have_menu_file && a.menu) { *why = "menu.toml was not found (docs/viewer.md says where the program looks for its data)."; return false; }
    if (!have_menu_file) return true;
    size_t n = 0;
    void* data = SDL_LoadFile(menu_file.c_str(), &n);
    if (!data) { if (a.menu) { *why = "menu.toml could not be read."; return false; } return true; }
    const std::string menu_text((const char*)data, n);
    SDL_free(data);
    albw_ui::MenuConfig mc;
    albw_ui::parse_menu(menu_text, &mc);
    v->set_skip_prompt(mc.skip_page, mc.skip_button);
    return a.menu ? v->set_menu(menu_text, why) : true;
}

int run_headless(const Args& a, HeadlessResult* r, std::string* why) {
    if (!albw::enter_game_float_mode(why)) return 1;   // this thread runs the game loop: the 3DS's float mode, checked
    albw_fs::Folders folders;
    if (!open_folders(a, &folders, why)) return 2;
    const Config cfg = load_config(folders);
    std::vector<ScriptEvent> script;
    if (!a.script.empty()) {
        size_t n = 0;
        void* data = SDL_LoadFile(a.script.c_str(), &n);
        if (!data) { *why = "The script file " + a.script + " could not be read."; return 2; }
        const bool ok = parse_script(std::string((const char*)data, n), &script, why);
        SDL_free(data);
        if (!ok) return 2;
    }
    if (!a.png_dir.empty() && !SDL_CreateDirectory(a.png_dir.c_str())) { *why = "The picture folder could not be made."; return 2; }
    Viewer v;
    if (!open_viewer(&v, a, cfg, folders, why)) return 3;
    v.audio().open();            // with SDL_AUDIO_DRIVER=dummy this is a silent device; without a device the frames are only counted
    v.apply_audio_config(cfg.audio);
    if (a.music_counts) {
        Viewer::RoomMusicCounts c;
        if (!v.room_music_counts(&c)) { *why = "The room music counts could not be made (the sound archive, code.bin's tables or Mapdata.byaml is missing)."; r->notes = v.notes(); return 3; }
        r->have_music_counts = true;
        const int vals[7] = {c.scenes, c.found, c.with_conditions, c.not_found, c.no_choice, c.null_entry, c.not_in_archive};
        for (int i = 0; i < 7; i++) r->music_counts[i] = vals[i];
        r->notes = v.notes();
        return 0;
    }
    if (a.all_pages) {
        for (size_t i = 0; i < v.page_count(); i++) {
            v.set_page((int)i);
            for (int n = 0; n < 400 && v.animation_playing(); n++) v.step(PadState());
            const Viewer::TextCounts c = v.text_counts();
            char line[256];
            snprintf(line, sizeof line, "%02d %s: message=%d marker=%d only_marker=%d empty_message=%d default=%d no_text=%d colored=%d targets=%zu", (int)i + 1, v.page_name().c_str(),
                     c.from_message, c.with_marker, c.only_marker, c.empty, c.default_text, c.no_text, c.colored, v.target_count());
            r->page_lines.push_back(line);
            for (const std::string& m : v.text_misses()) r->page_lines.push_back("    no message: " + m);
            r->text_from_message += c.from_message; r->text_with_marker += c.with_marker; r->text_only_marker += c.only_marker;
            r->text_default += c.default_text; r->text_empty += c.empty; r->text_none += c.no_text;
            if (!a.png_dir.empty()) {
                snprintf(line, sizeof line, "%02d_%s.png", (int)i + 1, v.page_name().c_str());
                if (save_picture(v.image(), a.png_dir + "/" + line)) r->pictures++;
            }
        }
        r->page = v.page_index(); r->pages = (int)v.page_count(); r->page_name = v.page_name(); r->notes = v.notes();
        return 0;
    }
    albw_clock::GameClock clock(cfg.clock);
    uint64_t now = 0;
    clock.begin_frame(now);
    uint32_t held_before = 0;
    for (long f = 0; f < a.frames; f++) {
        now += 16666667ull;       // one step's worth of display time, frame after frame
        clock.begin_frame(now);
        uint32_t down = 0;
        bool shot = f == a.frames - 1;
        PadState pad;
        for (const ScriptEvent& e : script) {
            if (e.action == "shot") { if (e.frame == f) shot = true; continue; }
            if (f < e.frame || f >= e.frame + e.frames) continue;
            const int16_t full = (int16_t)albw_input::kStickMax;
            if (e.action == "LSTICK_UP") pad.lstick_y = full;
            else if (e.action == "LSTICK_DOWN") pad.lstick_y = -full;
            else if (e.action == "LSTICK_LEFT") pad.lstick_x = -full;
            else if (e.action == "LSTICK_RIGHT") pad.lstick_x = full;
            else if (e.action == "RSTICK_UP") pad.rstick_y = full;
            else if (e.action == "RSTICK_DOWN") pad.rstick_y = -full;
            else if (e.action == "RSTICK_LEFT") pad.rstick_x = -full;
            else if (e.action == "RSTICK_RIGHT") pad.rstick_x = full;
            else down |= button_bit(e.action);
        }
        pad.held = down;
        pad.pressed = down & ~held_before;
        pad.released = held_before & ~down;
        held_before = down;
        while (clock.next_step()) v.step(pad);
        if (shot && !a.png_dir.empty()) {
            char name[64];
            snprintf(name, sizeof name, "frame_%05ld.png", f);
            if (save_picture(v.image(), a.png_dir + "/" + name)) r->pictures++;
        }
        r->frames++;
    }
    r->steps = clock.steps_run();
    r->page = v.page_index();
    r->pages = (int)v.page_count();
    r->page_name = v.page_name();
    r->focus = v.focus();
    r->focus_name = v.focus_name();
    r->shown_name = v.shown_name();
    r->music = v.music_name();
    r->room_music = v.room_music();
    r->audio_frames = v.audio_frames();
    r->audio_peak = v.audio_peak();
    r->notes = v.notes();
    r->game_float_mode = albw::float_mode_flushes();   // still the 3DS's mode after the run
    return 0;
}

static void say(const char* title, const std::string& text, bool window) {
    fprintf(stderr, "%s\n", text.c_str());
    if (window) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, text.c_str(), nullptr);
}

int run_viewer(int argc, const char* const* argv) {
    Args a = parse_args(argc, argv);
    if (a.help) { fputs(kUsage, stdout); return 0; }
    if (!a.error.empty()) { fprintf(stderr, "%s\n%s", a.error.c_str(), kUsage); return 2; }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD | SDL_INIT_EVENTS)) { fprintf(stderr, "SDL could not start: %s\n", SDL_GetError()); return 1; }
    int code = 0;
    std::string why;
    if (a.headless) {
        HeadlessResult r;
        code = run_headless(a, &r, &why);
        if (code) fprintf(stderr, "%s\n", why.c_str());
        else {
            for (const std::string& n : r.notes) printf("note: %s\n", n.c_str());
            for (const std::string& l : r.page_lines) printf("%s\n", l.c_str());
            if (r.have_music_counts)
                printf("room music: scenes=%d found=%d with_conditions=%d not_found=%d (no_choice=%d null_entry=%d not_in_archive=%d)\n", r.music_counts[0],
                       r.music_counts[1], r.music_counts[2], r.music_counts[3], r.music_counts[4], r.music_counts[5], r.music_counts[6]);
            else if (!a.scene.empty())
                printf("room music: %s\n", r.room_music.empty() ? "none" : r.room_music.c_str());
            if (a.all_pages)
                printf("total: pages=%d message=%d marker=%d only_marker=%d empty_message=%d default=%d no_text=%d pictures=%d\n", r.pages, r.text_from_message,
                       r.text_with_marker, r.text_only_marker, r.text_empty, r.text_default, r.text_none, r.pictures);
            printf("frames=%ld steps=%llu page=%d/%d name=%s focus=%d target=%s shown=%s music=%s audio_frames=%llu audio_peak=%d pictures=%d\n", r.frames,
                   r.steps, r.page + 1, r.pages, r.page_name.c_str(), r.focus, r.focus_name.c_str(), r.shown_name.c_str(), r.music.c_str(), r.audio_frames,
                   r.audio_peak, r.pictures);
        }
        SDL_Quit();
        return code;
    }

    if (!albw::enter_game_float_mode(&why)) { say("Viewer", why, true); SDL_Quit(); return 1; }   // the game loop's thread
    albw_fs::Folders folders;
    if (!open_folders(a, &folders, &why)) { say("Viewer", why, true); SDL_Quit(); return 2; }
    const Config cfg = load_config(folders);
    for (const std::string& p : cfg.problems) fprintf(stderr, "settings: %s\n", p.c_str());
    Viewer v;
    if (!open_viewer(&v, a, cfg, folders, &why)) { say("Viewer", why + "\n\n" + kUsage, true); SDL_Quit(); return 3; }
    for (const std::string& n : v.notes()) fprintf(stderr, "%s\n", n.c_str());
    v.audio().open();
    v.apply_audio_config(cfg.audio);

    const int start_scale = cfg.scale > 0 ? cfg.scale : 2;
    SDL_Window* window = SDL_CreateWindow("Viewer", v.view_width() * start_scale, v.view_height() * start_scale, SDL_WINDOW_RESIZABLE);
    SDL_Renderer* ren = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    SDL_Texture* tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, v.view_width(), v.view_height()) : nullptr;
    if (!tex) {
        say("Viewer", std::string("The window could not be made: ") + SDL_GetError(), true);
        if (ren) SDL_DestroyRenderer(ren);
        if (window) SDL_DestroyWindow(window);
        v.audio().close();   // SDL_Quit destroys the audio stream, so ours goes first
        SDL_Quit();
        return 1;
    }
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
    SDL_SetRenderVSync(ren, 1);

    albw_input::PadInput pads(cfg.input);
    pads.scan_connected();
    albw_clock::GameClock clock(cfg.clock);
    int shown_page = -2;
    bool quit = false;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && e.key.key == SDLK_ESCAPE)) quit = true;
            pads.handle_event(e);
        }
        clock.begin_frame(SDL_GetTicksNS());
        while (clock.next_step()) {
            int nk = 0;
            const bool* keys = SDL_GetKeyboardState(&nk);
            v.step(pads.update(keys, nk));
        }
        if (v.page_index() != shown_page) {
            shown_page = v.page_index();
            const std::string title = "Viewer: " + std::to_string(shown_page + 1) + "/" + std::to_string(v.page_count()) + " " + v.page_name();
            SDL_SetWindowTitle(window, title.c_str());
        }
        const albw_ui::RasterImage& img = v.image();
        SDL_UpdateTexture(tex, nullptr, img.rgba.data(), v.view_width() * 4);
        int w = 0, h = 0;
        SDL_GetCurrentRenderOutputSize(ren, &w, &h);
        int scale = cfg.scale > 0 ? cfg.scale : std::max(1, std::min(w / v.view_width(), h / v.view_height()));
        SDL_FRect dst = {(float)((w - v.view_width() * scale) / 2), (float)((h - v.view_height() * scale) / 2), (float)(v.view_width() * scale), (float)(v.view_height() * scale)};
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderTexture(ren, tex, nullptr, &dst);
        SDL_RenderPresent(ren);
    }
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(window);
    v.audio().close();   // SDL_Quit destroys the audio stream, so ours goes first
    SDL_Quit();
    return 0;
}

}  // namespace albw_viewer
