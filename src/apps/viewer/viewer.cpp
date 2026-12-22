#include "viewer.h"

#include "code_bin.h"
#include "game/common/game_tables.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstring>

#include "focus_nav.h"
#include "font_layout.h"
#include "page_targets.h"
#include "region.h"
#include "sarc.h"
#include "yaz0.h"

namespace albw_viewer {

using albw_input::PadState;
using namespace albw_input;

static const char* const kArchiveFolder = "Archive";
static const char* const kSoundArchive = "World/Sound/Jack.bcsar";
static const char* const kSoundFolder = "World/Sound/";
static const char* const kFontArchive = "US/RegionBoot.szs";
constexpr size_t kMaxSequences = 16;     // "a few sequence sounds" on X

static bool ends_with(const std::string& s, const char* suffix) {
    size_t n = strlen(suffix);
    return s.size() >= n && s.compare(s.size() - n, n, suffix) == 0;
}
static std::string stem(const std::string& file) { return file.substr(0, file.rfind('.')); }

namespace {
constexpr const char* kMapLayout = "Gm_FieldMap";
constexpr int kMapButtons = 4, kMapButtonsX = 2, kMapButtonsY = 202, kMapButtonH = 28, kMapButtonGap = 4;
constexpr int kMapButtonW[kMapButtons] = {70, 60, 60, 112};   // the bell's name is the longest
int map_button_x(int i) { int x = kMapButtonsX; for (int k = 0; k < i; k++) x += kMapButtonW[k] + kMapButtonGap; return x; }
// The box of the map on the touch screen: B_AreaMap_00 sits at the middle of N_Root_00, which Gm_FieldMap puts at (-15, 16) from the layout's center.
constexpr int kMapCenterX = 160 - 15, kMapCenterY = 120 - 16;
constexpr int kMapStickDeadZone = 8192;   // of 32767: a right-stick push smaller than this does not pan
}  // namespace

bool Viewer::on_map_page() const { return map_ && menu_ && page_ == kMapLayout; }

Viewer::Viewer() { base_.width = composed_.width = kScreenWidth; base_.height = composed_.height = kScreenHeight; }
Viewer::~Viewer() = default;

bool Viewer::read_all(const std::string& path, std::vector<uint8_t>* out) {
    std::unique_ptr<albw_fs::GameFile> f = files_->open(path);
    if (!f) return false;
    out->assign((size_t)f->size(), 0);
    return out->empty() || f->read_at(0, out->data(), out->size()) == out->size();
}

std::string Viewer::tr(const std::string& key, const std::map<std::string, std::string>& args) const {
    if (!strings_.has_key(key)) return key;
    return strings_.format(key, args);
}

bool Viewer::open(const std::string& dump_path, const std::string& code_bin, const std::string& strings_csv, std::string* why) {
    dump_path_ = dump_path;
    code_checked_ = false;
    std::vector<std::string> problems;
    if (!strings_csv.empty() && !strings_.load_file(strings_csv, &problems)) notes_.push_back("The text file " + strings_csv + " could not be read; the overlay shows its keys.");
    if (!romfs_.open(dump_path)) {
        *why = "The game dump could not be read: " + romfs_.error();
        return false;
    }
    files_.reset(new albw_fs::GameFiles(&romfs_));

    std::vector<albw_fs::RomfsEntry> arcs;
    if (!files_->list(kArchiveFolder, &arcs)) {
        const rekit::ds::Info& in = romfs_.info();
        *why = "The dump has no Archive folder, so it is not this game's dump (it reads as " + (in.product.empty() ? std::string("an unknown title") : in.product + ", " + in.region) +
               "), or it is damaged.";
        return false;
    }
    std::set<std::string> parts;
    for (const albw_fs::RomfsEntry& a : arcs) {
        if (a.is_dir || a.name.compare(0, 4, "Lyt_") != 0 || !ends_with(a.name, ".arc")) continue;
        const std::string base = std::string(kArchiveFolder) + "/" + a.name;
        std::vector<albw_fs::RomfsEntry> blyt, timg;
        if (!files_->list(base + "/blyt", &blyt)) {
            notes_.push_back(a.name + " has no layouts or could not be read; skipped.");
            continue;
        }
        for (const albw_fs::RomfsEntry& e : blyt) {
            if (e.is_dir || !ends_with(e.name, ".bflyt")) continue;
            const std::string name = stem(e.name);
            if (layouts_.count(name)) continue;
            std::vector<uint8_t> bytes;
            LayoutEntry le;
            if (!read_all(base + "/blyt/" + e.name, &bytes) || albw_assets::layout_parse(bytes.data(), bytes.size(), &le.layout) != albw_assets::LayoutStatus::Ok) {
                notes_.push_back("The layout " + e.name + " is damaged; skipped.");
                continue;
            }
            le.archive = a.name;
            for (const albw_assets::LayoutPane& p : le.layout.panes)
                if (p.kind == albw_assets::PaneKind::Part) parts.insert(p.part_layout);
            layouts_[name] = std::move(le);
        }
        if (files_->list(base + "/timg", &timg))
            for (const albw_fs::RomfsEntry& e : timg)
                if (!e.is_dir) texture_archive_.insert({e.name, a.name});
    }
    // A page of the touch screen: a layout 320 wide that no other layout uses as a part (docs/touch-screen.md).
    for (const auto& kv : layouts_)
        if (kv.second.layout.width == kScreenWidth && !parts.count(kv.first)) pages_.push_back(kv.first);
    if (pages_.empty()) {
        *why = "The dump holds no touch screen pages: it is not this game's dump (or it is damaged).";
        return false;
    }

    resolver_ = [this](const std::string& name) -> const albw_assets::Layout* {
        auto it = layouts_.find(name);
        return it == layouts_.end() ? nullptr : &it->second.layout;
    };
    res_.texture = [this](const std::string& name) -> const albw_ui::RasterTexture* {
        auto it = textures_.find(name);
        if (it != textures_.end()) return &it->second;
        if (texture_missing_.count(name)) return nullptr;
        auto where = texture_archive_.find(name);
        std::vector<uint8_t> bytes;
        albw_ui::RasterTexture t;
        if (where == texture_archive_.end() || !read_all(std::string(kArchiveFolder) + "/" + where->second + "/timg/" + name, &bytes) ||
            !albw_ui::raster_texture_from_bflim(bytes.data(), bytes.size(), &t)) {
            texture_missing_.insert(name);
            return nullptr;
        }
        return &(textures_[name] = std::move(t));
    };
    res_.font = [this](const std::string&) -> const albw_ui::RasterFont* { return have_font_ ? &font_ : nullptr; };
    res_.message_for = [this](const std::string& layout, const std::string& parts, const std::string& label, std::string* text) {
        return text_for(layout, parts, label, text);
    };

    load_messages();
    load_font();
    load_message_colors();
    load_music(code_bin);
    set_page(0);
    return true;
}

// The message font is `<region>/Font/MessageFont.bffnt` inside the region's boot archive (the game's font table at 0x0013B020 names MessageFont.bffnt and
// HyliaFont.bffnt and builds "%s/Font" at 0x0013B40C); the archive keeps no names, and the hash of "US/Font/MessageFont.bffnt" (key 0x65) is the larger
// font's (docs/fonts.md). The game's own file-name check of the region prefix: not checked, it is the region folder's name here.
void Viewer::load_font() {
    const std::string region = region_.region;
    const std::string arc = region_.boot_archive.empty() ? std::string(kFontArchive) : region_.boot_archive.substr(1);   // "US/RegionBoot.szs"
    std::vector<uint8_t> bytes;
    if (read_all(arc + "/" + region + "/Font/MessageFont.bffnt", &bytes) && albw_ui::raster_font_from_bffnt(bytes.data(), bytes.size(), &font_)) {
        have_font_ = true;
        return;
    }
    notes_.push_back("The message font was not found in the dump; names show in the window title only.");
}

// The colors a message's color tag picks from: the CLR1 section of "World/Message/CTRJack.msbp" in the boot archive (the game's own path strings are at
// 0x0069E948; the name's hash is the archive entry's). Without it colored words keep the box's color.
void Viewer::load_message_colors() {
    const std::string arc = region_.boot_archive.empty() ? std::string(kFontArchive) : region_.boot_archive.substr(1);
    std::vector<uint8_t> bytes;
    std::vector<albw_assets::MsgColor> colors;
    std::string why;
    if (!read_all(arc + "/World/Message/CTRJack.msbp", &bytes) || !albw_assets::msbp_read_colors(bytes.data(), bytes.size(), &colors, &why)) {
        notes_.push_back("The message colors were not found in the dump" + (why.empty() ? std::string() : " (" + why + ")") + "; colored words use the box's color.");
        return;
    }
    res_.message_colors.clear();
    for (const albw_assets::MsgColor& c : colors) {
        albw_assets::LayoutRgba l;
        l.r = c.r; l.g = c.g; l.b = c.b; l.a = c.a;
        res_.message_colors.push_back(l);
    }
}

bool Viewer::give_stream(void* user, const std::string& path, std::vector<uint8_t>* out) {
    return static_cast<Viewer*>(user)->read_all(std::string(kSoundFolder) + path, out);
}

void Viewer::use_sequence_tables(const albw_audio::SeqTables& t) {
    if (!player_) return;
    player_->set_sequence_tables(t);
    have_tables_ = true;
}

// The text of a page: Message.byaml lists, for each message set (Boot, FieldLight, ...), the layouts whose messages it holds; a set's file is
// "<language>/<LanguageBoot|set>.szs", and a layout's messages are its "<language>/<layout>.msbt" inside (found by the hash of that name, as the
// font is). A text box's label is looked up in the page's file, with the names of the parts around it put in front joined by '_' first.
void Viewer::load_messages() {
    std::vector<std::string> paths;
    romfs_.for_each_file([&](const std::string& p, uint64_t) { paths.push_back(p); });
    region_ = albw_assets::find_region(paths);
    int n = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&n);
    std::string system;
    if (locales && n > 0 && locales[0]->language) { system = locales[0]->language; }
    SDL_free(locales);
    lang_folder_ = albw_assets::choose_language(region_.language_folders, language_setting_, system);
    std::vector<uint8_t> bytes;
    if (!lang_folder_.empty() && read_all("World/Byaml/Message.byaml", &bytes)) stem_set_ = read_message_sets(bytes);
    if (stem_set_.empty()) notes_.push_back("The game's messages were not found: text boxes show their own default text.");
}

const albw_assets::MessageFile* Viewer::message_file(const std::string& stem) {
    auto it = msgfiles_.find(stem);
    if (it != msgfiles_.end()) return it->second.get();
    std::unique_ptr<albw_assets::MessageFile> mf;
    auto set = stem_set_.find(stem);
    if (set != stem_set_.end()) {
        const std::string arc = set->second == "Boot" ? "LanguageBoot.szs" : set->second + ".szs";
        std::vector<uint8_t> bytes;
        std::unique_ptr<albw_assets::MessageFile> f(new albw_assets::MessageFile());
        if (read_all(lang_folder_ + "/" + arc + "/" + lang_folder_ + "/" + stem + ".msbt", &bytes) &&
            albw_assets::msg_read(bytes.data(), bytes.size(), f.get()) == albw_assets::MsgStatus::Ok)
            mf = std::move(f);
    }
    return (msgfiles_[stem] = std::move(mf)).get();
}

bool Viewer::text_for(const std::string& layout, const std::string& parts, const std::string& label, std::string* out) {
    std::vector<std::string> stems = {page_};
    if (layout != page_) stems.push_back(layout);   // a part's own layout may have a file of its own
    for (const std::string& stem : stems) {
        const albw_assets::MessageFile* mf = message_file(stem);
        if (!mf) continue;
        const std::string keys[2] = {parts.empty() ? label : parts + "_" + label, label};
        for (int k = 0; k < 2; k++) {
            albw_assets::Message m;
            if (mf->message(keys[k], &m) != albw_assets::MsgStatus::Ok) continue;
            albw_assets::MessageTextReport rep;
            *out = albw_assets::message_display_text(m, &rep, true);
            if (rep.markers) counts_.with_marker++;
            if (rep.only_markers) counts_.only_marker++;
            if (rep.colored) counts_.colored++;
            return true;
        }
    }
    misses_.push_back(layout + "|" + parts + "|" + label);
    return false;
}

void Viewer::load_music(const std::string& code_bin) {
    if (!read_all(kSoundArchive, &csar_bytes_)) {
        notes_.push_back("The sound archive is not in the dump: no music.");
        return;
    }
    // code.bin first: the game's tables in it (game_tables.h) give the player's reverb its default sizes.
    std::vector<uint8_t> code;
    std::string why;
    const bool code_read = albw_fs::load_code_bin(dump_path_, code_bin, &code, &why) == albw_fs::CodeBinStatus::Ok;
    if (code_read) albw::loadGameTables(code.data(), code.size());
    if (!albw::gameTablesLoaded()) {
        notes_.push_back((code_read ? std::string("code.bin is cut short.") : why) + " No music.");
        return;
    }
    player_.reset(new albw_audio::SoundPlayer(&mixer_));
    albw_audio::CsarStatus st = player_->load_archive(csar_bytes_.data(), csar_bytes_.size());
    if (st != albw_audio::CsarStatus::Ok) {
        notes_.push_back("The sound archive is damaged: no music.");
        player_.reset();
        return;
    }
    player_->set_external_files(&Viewer::give_stream, this);
    const std::vector<albw_audio::CsarSound>& snd = player_->archive().sounds();
    for (size_t i = 0; i < snd.size(); i++) {
        const std::string& n = player_->archive().sound_name(i);
        if (n.empty()) continue;
        if (snd[i].kind == albw_audio::SoundKind::Stream) streams_.push_back(n);
        else if (snd[i].kind == albw_audio::SoundKind::Sequence && seqs_.size() < kMaxSequences) seqs_.push_back(n);
    }
    if (!code_read) {
        notes_.push_back(why + " No music.");
        return;
    }
    code_checked_ = code_bin.empty();   // a developer's own code.bin is not checked
    if (code.empty() || !player_->set_sequence_tables_from_code(code.data(), code.size())) {
        notes_.push_back("The sound tables could not be read from code.bin: no music.");
        return;
    }
    have_tables_ = true;
}

void Viewer::set_page(int index) {
    if (pages_.empty()) return;
    const int n = (int)pages_.size();
    page_index_ = ((index % n) + n) % n;
    page_ = pages_[page_index_];
    load_page();
}

void Viewer::set_page_states(const std::string& toml_text) {
    albw_ui::parse_page_states(toml_text, &states_);
    have_states_ = true;
    for (const std::string& err : states_.errors) notes_.push_back("page_states: " + err);
}

albw_assets::Layout Viewer::posed_layout() const {
    albw_assets::Layout posed = layouts_.at(page_).layout;
    for (const albw_assets::Anim& a : anims_) albw_assets::apply_anim(&posed, a, albw_assets::anim_frame(a, (float)anim_frame_));
    for (const Hold& h : holds_) albw_ui::pose_hold(&posed, h.anim, h.group, h.at_last);
    return posed;
}

void Viewer::load_page() {
    const LayoutEntry& e = layouts_[page_];
    anims_.clear();
    holds_.clear();
    anim_end_ = 0;
    std::vector<albw_fs::RomfsEntry> files;
    std::vector<std::string> stems;
    if (files_->list(std::string(kArchiveFolder) + "/" + e.archive + "/anim", &files))
        for (const albw_fs::RomfsEntry& f : files)
            if (!f.is_dir && ends_with(f.name, ".bflan") && f.name.compare(0, page_.size() + 1, page_ + "_") == 0) stems.push_back(stem(f.name));
    const bool complete = have_states_ && states_.is_complete(page_);
    std::vector<size_t> by_name;
    if (!complete) by_name = albw_ui::open_animation_indexes(page_, stems);
    for (size_t i : by_name) {
        std::vector<uint8_t> bytes;
        albw_assets::Anim a;
        if (!read_all(std::string(kArchiveFolder) + "/" + e.archive + "/anim/" + stems[i] + ".bflan", &bytes) ||
            albw_assets::anim_parse(bytes.data(), bytes.size(), &a) != albw_assets::AnimStatus::Ok)
            continue;
        anim_end_ = std::max(anim_end_, (int)a.frame_size);
        anims_.push_back(std::move(a));
    }
    if (have_states_)
        for (const albw_ui::PageHold* h : albw_ui::holds_for_page(states_, page_)) {
            std::vector<uint8_t> bytes;
            Hold hold;
            if (!read_all(std::string(kArchiveFolder) + "/" + e.archive + "/anim/" + page_ + "_" + h->anim + ".bflan", &bytes) ||
                albw_assets::anim_parse(bytes.data(), bytes.size(), &hold.anim) != albw_assets::AnimStatus::Ok) {
                notes_.push_back("page_states: the animation " + page_ + "_" + h->anim + " (row " + h->id + ") could not be read.");
                continue;
            }
            hold.group = h->group;
            hold.at_last = h->at_last;
            holds_.push_back(std::move(hold));
        }
    anim_frame_ = 0;
    playing_ = !anims_.empty();
    shown_name_.clear();
    focus_ = -1;
    refresh_targets();
}

void Viewer::refresh_targets() {
    targets_.clear();
    const albw_assets::Layout posed = posed_layout();
    albw_ui::page_targets(posed, {}, 0.0f, resolver_, &targets_);
    if (on_map_page()) {   // our own buttons in a row under the map (docs/map.md)
        static const char* const names[kMapButtons] = {"Our_Maiamai", "Our_World", "Our_Zoom", "Our_Bell"};
        for (int i = 0; i < kMapButtons; i++) {
            albw_ui::PageTarget t;
            t.name = names[i];
            t.nav.x0 = (float)map_button_x(i);
            t.nav.x1 = t.nav.x0 + (float)kMapButtonW[i];
            t.nav.y0 = (float)kMapButtonsY;
            t.nav.y1 = (float)(kMapButtonsY + kMapButtonH);
            targets_.push_back(t);
        }
    }
    std::vector<albw_ui::NavTarget> nav;
    for (const albw_ui::PageTarget& t : targets_) nav.push_back(t.nav);
    links_ = albw_ui::build_navigation(nav);
    if (focus_ < 0 || focus_ >= (int)nav.size() || !nav[focus_].enabled) focus_ = albw_ui::first_target(nav);
    base_dirty_ = true;
}

std::string Viewer::focus_name() const { return focus_ >= 0 && focus_ < (int)targets_.size() ? targets_[focus_].name : std::string(); }

void Viewer::move_focus(int dir) {
    if (focus_ < 0 || focus_ >= (int)links_.size()) return;
    const albw_ui::NavLinks& l = links_[focus_];
    const int to = dir == 0 ? l.up : dir == 1 ? l.down : dir == 2 ? l.left : l.right;
    if (to >= 0) focus_ = to;
}

void Viewer::play_music(bool stream) {
    std::vector<std::string>& list = stream ? streams_ : seqs_;
    int& next = stream ? stream_next_ : seq_next_;
    if (!player_ || !have_tables_ || list.empty()) {
        music_name_.clear();
        notice_ = tr("viewer.no_music");
        return;
    }
    player_->stop_all();
    const std::string name = list[next % list.size()];
    next = (next + 1) % (int)list.size();
    notice_.clear();
    if (player_->play_by_name(name) == albw_audio::PlayStatus::Ok) music_name_ = name;
    else { music_name_.clear(); notice_ = tr("viewer.cannot_play", {{"name", name}}); }
}

bool Viewer::show_layout(const std::string& layout) {
    for (size_t i = 0; i < pages_.size(); i++)
        if (pages_[i] == layout) { set_page((int)i); return true; }
    return false;
}

bool Viewer::set_menu(const std::string& toml_text, std::string* why) {
    albw_ui::MenuConfig cfg;
    albw_ui::parse_menu(toml_text, &cfg);
    for (const std::string& err : cfg.errors) notes_.push_back("menu: " + err);
    std::vector<albw_ui::MenuPage> kept;
    for (const albw_ui::MenuPage& pg : cfg.pages) {
        if (layouts_.count(pg.layout)) kept.push_back(pg);
        else notes_.push_back("menu: the page " + pg.id + " names the layout " + pg.layout + ", which this dump does not have; it is left out.");
    }
    cfg.pages = kept;
    if (cfg.pages.empty()) { *why = "The menu holds no page the dump can show. Check the page list in menu.toml."; return false; }
    menu_.reset(new albw_ui::MenuState(cfg));
    albw_ui::MapConfig mcfg;
    albw_ui::parse_map_config(toml_text, &mcfg);
    for (const std::string& err : mcfg.errors) notes_.push_back("menu: " + err);
    map_.reset(new albw_ui::MapView(mcfg));
    set_skip_prompt(cfg.skip_page, cfg.skip_button);
    show_layout(cfg.pages[0].layout);
    return true;
}

void Viewer::set_hud(const std::string& toml_text) {
    hud_.reset(new albw_ui::HudConfig());
    albw_ui::parse_hud(toml_text, hud_.get());
    for (const std::string& err : hud_->errors) notes_.push_back("hud: " + err);
    hud_state_ = albw_ui::HudState();
    hud_state_.max_hearts = 10;
    hud_state_.quarters = 36;
    hud_state_.rupees = 125;
    hud_state_.energy = hud_state_.energy_max = 100;
    hud_state_.x_item = 0;
    hud_state_.y_item = 1;
    hud_layer_key_.clear();
}

// The pad's keys while the HUD's values are the thing being looked at (the viewer's own keys for pages are not in use then): up and down the
// life by a quarter, left and right the hearts held, A and B the rupees by one, L and R by a hundred, X and Y the gauge by a tenth, Start the
// large gauge, the left stick the X and Y items.
void Viewer::hud_keys(const PadState& pad, int stick_x, int stick_y) {
    albw_ui::HudState& s = hud_state_;
    const uint32_t p = pad.pressed;
    if (p & kDpadRight) s.max_hearts++;
    if (p & kDpadLeft) s.max_hearts--;
    s.max_hearts = std::max(1, std::min(albw_ui::kHudMaxHearts, s.max_hearts));
    if (p & kDpadUp) s.quarters++;
    if (p & kDpadDown) s.quarters--;
    s.quarters = std::max(0, std::min(s.max_hearts * 4, s.quarters));
    if (p & kA) s.rupees += 1;
    if (p & kB) s.rupees -= 1;
    if (p & kR) s.rupees += 100;
    if (p & kL) s.rupees -= 100;
    s.rupees = std::max(0, std::min(albw_ui::kHudRupeeCap, s.rupees));
    if (s.energy_max <= 0) s.energy_max = 100;
    if (p & kY) s.energy += s.energy_max / 10;
    if (p & kX) s.energy -= s.energy_max / 10;
    s.energy = std::max(0, std::min(s.energy_max, s.energy));
    if (p & kStart) s.gauge_large = !s.gauge_large;
    const int slots = albw_ui::kHudItemSlots;
    if (stick_x) s.x_item = std::max(-1, std::min(slots - 1, s.x_item + stick_x));
    if (stick_y) s.y_item = std::max(-1, std::min(slots - 1, s.y_item + stick_y));
}

// The HUD drawn for the current values and put on `canvas` at (x, y); redrawn only when the values or the strength changed.
void Viewer::draw_hud_layer(albw_ui::RasterImage* canvas, int x, int y, int strength) {
    const albw_ui::HudState& s = hud_state_;
    const std::string key = std::to_string(s.max_hearts) + "," + std::to_string(s.quarters) + "," + std::to_string(s.rupees) + "," + std::to_string(s.energy) +
                            "," + std::to_string(s.energy_max) + "," + std::to_string(s.gauge_large) + "," + std::to_string(s.x_item) + "," +
                            std::to_string(s.y_item) + "," + std::to_string(strength);
    if (key != hud_layer_key_) {
        albw_ui::HudArt art;
        art.layout = resolver_;
        art.res = res_;
        art.anim = [this](const std::string& name, albw_assets::Anim* out) {
            const LayoutEntry* best = nullptr;
            size_t best_len = 0;
            for (const auto& kv : layouts_)
                if (kv.first.size() > best_len && name.compare(0, kv.first.size() + 1, kv.first + "_") == 0) { best = &kv.second; best_len = kv.first.size(); }
            std::vector<uint8_t> bytes;
            return best && read_all(std::string(kArchiveFolder) + "/" + best->archive + "/anim/" + name + ".bflan", &bytes) &&
                   albw_assets::anim_parse(bytes.data(), bytes.size(), out) == albw_assets::AnimStatus::Ok;
        };
        std::vector<std::string> missing;
        albw_ui::draw_hud(*hud_, s, art, kHudViewWidth, kHudViewHeight, strength, &hud_layer_, &missing);
        for (const std::string& m : missing) {
            const std::string note = "hud: " + m + " is not in this dump; what needs it is left out.";
            if (std::find(notes_.begin(), notes_.end(), note) == notes_.end()) notes_.push_back(note);
        }
        hud_layer_key_ = key;
    }
    albw_ui::compose_over(canvas, hud_layer_, x, y, 100);
}

static void put_px(albw_ui::RasterImage* img, int x, int y, uint8_t r, uint8_t g, uint8_t b, int a);

std::string Viewer::scene_key() const {
    return scene_stage_ + "#" + std::to_string(scene_room_) + "@" + std::to_string(kHudViewWidth) + "x" + std::to_string(kHudViewHeight);
}

bool Viewer::render_scene_now(albw_gfx::cpu::SceneResult* out) {
    if (scene_render_) return scene_render_(scene_stage_, scene_room_, out, &scene_report_);
    return scene_loader_->render(scene_stage_, scene_room_, out, &scene_report_);
}

bool Viewer::set_scene(const std::string& stage, int room) {
    scene_stage_ = stage;
    scene_room_ = room;
    scene_loader_.reset(new SceneLoader([this](const std::string& p, std::vector<uint8_t>* o) { return read_all(p, o); }));
    scene_cache_.clear();
    scene_report_ = SceneReport();
    scene_ok_ = scene_cache_.get(scene_key(), [this](albw_gfx::cpu::SceneResult* r) { return render_scene_now(r); }) != nullptr;
    for (const std::string& n : scene_report_.notes) notes_.push_back("scene: " + n);
    if (!scene_ok_) notes_.push_back("scene: " + stage + " could not be drawn; the stand-in view is shown instead.");
    start_room_music(stage);
    return scene_ok_;
}

// The room's music (docs/viewer.md, "The room's music"): the game's own choice for the stage's room (game_side.h), started through the sound
// player. Nothing is guessed: a room the game chooses nothing for plays nothing and says so.
void Viewer::start_room_music(const std::string& stage) {
    room_music_name_.clear();
    auto none = [&](const std::string& why) { notes_.push_back("room music: " + stage + ": " + why + "; nothing plays."); };
    if (!music_ready()) { none("the sound archive or its tables are not loaded"); return; }
    std::string why;
    if (!start_game_side(dump_path_, &why)) { none("the game's side could not start (" + why + ")"); return; }
    albw::Room room;
    if (!game_room(stage, &room)) { none("it is not in Mapdata.byaml's scene list"); return; }
    const std::string name = game_room_music(room);
    if (name.empty()) { none("the game chooses no music for it"); return; }
    if (player_->archive().find(name) == 0xFFFFFFFFu) { none(name + " is not in the sound archive"); return; }
    player_->stop_all();
    if (player_->play_by_name(name) != albw_audio::PlayStatus::Ok) { none(name + " could not be played"); return; }
    room_music_name_ = name;
    music_name_ = name;
    notice_.clear();
}

bool Viewer::room_music_counts(RoomMusicCounts* out) {
    *out = RoomMusicCounts();
    std::string why;
    if (!player_ || !start_game_side(dump_path_, &why)) { if (!why.empty()) notes_.push_back("room music: " + why); return false; }
    const albw::Object0070C8E0* map = albw::Object0070C8E0::sInstance;
    for (int32_t kind = 0; kind < 0x40; kind++) {
        const albw::MapKind& k = map->kinds[kind];
        for (uint32_t i = 0; k.rows && i < k.count; i++) {
            const std::string stage = k.rows[i].name.cstr();
            if (stage.empty() || !files_->open("Archive/" + stage + ".szs")) continue;
            out->scenes++;
            albw::Room room;
            room.kind = int8_t(kind);
            room.number = int32_t(i);
            if (game_room_music(room).empty()) out->no_choice++;
            else out->found++;
        }
    }
    return true;
}

// The game view under the HUD: the room's picture (drawn once, kept) at `strength` percent over the stand-in color, or the stand-in color alone.
void Viewer::draw_game_view(albw_ui::RasterImage* canvas, int y0, int strength) {
    const albw_gfx::cpu::SceneResult* r = nullptr;
    if (scene_ok_) r = scene_cache_.get(scene_key(), [this](albw_gfx::cpu::SceneResult* o) { return render_scene_now(o); });
    for (int y = 0; y < kHudViewHeight; y++)
        for (int x = 0; x < kHudViewWidth; x++) {
            uint8_t px[3] = {0x1E, 0x24, 0x30};
            if (r && x < r->width && y < r->height) {
                const uint8_t* s = &r->rgba[((size_t)y * r->width + x) * 4];
                for (int c = 0; c < 3; c++) px[c] = (uint8_t)((px[c] * (100 - strength) + s[c] * strength) / 100);
            }
            put_px(canvas, x, y0 + y, px[0], px[1], px[2], 255);
        }
}

const albw_ui::RasterImage& Viewer::hud_view() {
    hud_canvas_.width = kHudViewWidth;
    hud_canvas_.height = kHudViewHeight;
    hud_canvas_.rgba.assign((size_t)kHudViewWidth * kHudViewHeight * 4, 0);
    draw_game_view(&hud_canvas_, 0, 100);
    draw_hud_layer(&hud_canvas_, 0, 0, 100);
    return hud_canvas_;
}

void Viewer::set_stick_repeat(int threshold_percent, int delay, int interval) {
    rstick_x_.configure(threshold_percent, delay, interval);
    lstick_x_.configure(threshold_percent, delay, interval);
    lstick_y_.configure(threshold_percent, delay, interval);
}

void Viewer::set_skip_prompt(const std::string& page, const std::string& button) {
    skip_page_ = page;
    skip_button_ = button;
}

static uint32_t button_bit_of(const std::string& n) {
    static const struct { const char* name; uint32_t bit; } t[] = {
        {"a", kA}, {"b", kB}, {"x", kX}, {"y", kY}, {"l", kL}, {"r", kR}, {"zl", kZL}, {"zr", kZR}, {"start", kStart}, {"select", kSelect}};
    for (const auto& e : t) if (n == e.name) return e.bit;
    return 0;
}

const albw_viewer::MapWorldData& Viewer::map_data() {
    const int w = map_ && map_->world() == albw_ui::MapWorld::Lorule ? 1 : 0;
    if (!map_loaded_[w]) {
        map_loaded_[w] = true;
        albw_viewer::load_map_world(map_read_ ? map_read_ : [this](const std::string& path, std::vector<uint8_t>* out) { return read_all(path, out); },
                                    map_course_ ? map_course_ : [this](albw_ui::MapWorld world, MapCourse* out, std::string* why) {
                                        return start_game_side(dump_path_, why) && game_course(world == albw_ui::MapWorld::Lorule ? 1 : 0, out, why);
                                    },
                                    w ? albw_ui::MapWorld::Lorule : albw_ui::MapWorld::Hyrule, &map_data_[w]);
        for (const std::string& n : map_data_[w].notes) notes_.push_back("map: " + n);
    }
    return map_data_[w];
}

// What one of the map page's buttons does, by its target's name.
void Viewer::map_press(const std::string& which) {
    if (which == "Our_Maiamai") map_->toggle_maiamai();
    else if (which == "Our_World") map_->switch_world();
    else if (which == "Our_Zoom") { if (map_->zoom_level() + 1 >= map_->zoom_count()) { while (map_->zoom_level() > 0) map_->zoom_out(); } else map_->zoom_in(); }
    else if (which == "Our_Bell") shown_name_ = tr("map.btn.bell");   // no warp code yet: the button shows its name only
}

// The map page's bindings (menu.toml's [map]) and the right stick, which pans a zoomed-in map.
void Viewer::map_keys(const PadState& pad) {
    const albw_ui::MapConfig& c = map_->config();
    const struct { const std::string* button; const char* target; } binds[] = {{&c.maiamai_button, "Our_Maiamai"}, {&c.world_button, "Our_World"},
        {&c.bell_button, "Our_Bell"}};
    for (const auto& b : binds)
        if (!b.button->empty() && (pad.pressed & button_bit_of(*b.button))) map_press(b.target);
    if (!c.zoom_in_button.empty() && (pad.pressed & button_bit_of(c.zoom_in_button))) map_->zoom_in();
    if (!c.zoom_out_button.empty() && (pad.pressed & button_bit_of(c.zoom_out_button))) map_->zoom_out();
    if (map_->zoom_level() > 0) {
        auto axis = [](int v) { return std::abs(v) < kMapStickDeadZone ? 0.0f : (float)v / (float)albw_input::kStickMax; };
        map_->pan_by(axis(pad.rstick_x) * (float)c.pan_speed, -axis(pad.rstick_y) * (float)c.pan_speed);   // stick up is positive; the map's y runs down
    }
}

void Viewer::menu_keys(const PadState& pad) {
    const uint32_t p = pad.pressed;
    const int stick_turn = rstick_x_.step(pad.rstick_x), stick_x = lstick_x_.step(pad.lstick_x), stick_y = lstick_y_.step(pad.lstick_y);
    const std::vector<albw_ui::MenuPage>& pages = menu_->config().pages;
    if (p & kSelect) {
        menu_->toggle();
        if (menu_->is_open()) show_layout(pages[(size_t)menu_->page()].layout);
        return;
    }
    if (!menu_->is_open()) {
        if (hud_) hud_keys(pad, stick_x, stick_y);
        return;
    }
    if (p & kB) { menu_->close(); return; }
    int turn = stick_turn;
    if (on_map_page()) {
        if (map_->zoom_level() > 0) turn = 0;   // zoomed in, the right stick pans the map
        map_keys(pad);
    }
    const int dir = (p & kR) ? 1 : (p & kL) ? -1 : turn;
    if (dir) {
        slide_old_ = page_image();
        if (menu_->turn(dir)) show_layout(pages[(size_t)menu_->page()].layout);
    }
    if (p & kDpadUp) move_focus(0);
    if (p & kDpadDown) move_focus(1);
    if (p & kDpadLeft) move_focus(2);
    if (p & kDpadRight) move_focus(3);
    if (stick_y > 0) move_focus(0);
    if (stick_y < 0) move_focus(1);
    if (stick_x < 0) move_focus(2);
    if (stick_x > 0) move_focus(3);
    if (p & kA) {
        const std::string n = focus_name();
        if (on_map_page() && n.compare(0, 4, "Our_") == 0) map_press(n);
        else shown_name_ = n;
    }
}

void Viewer::step(const PadState& pad) {
    steps_++;
    uint32_t pressed = pad.pressed;
    if (!skip_page_.empty() && page_ == skip_page_ && (pressed & button_bit_of(skip_button_)) && !targets_.empty()) {
        shown_name_ = targets_[0].name;     // the skip button: no game code acts on it yet
        pressed &= ~button_bit_of(skip_button_);   // and the viewer's own use of that button is not also done
    }
    if (menu_) {
        menu_->step();
        menu_keys(pad);
        if (playing_) {
            anim_frame_++;
            if (anim_frame_ >= anim_end_) { anim_frame_ = anim_end_; playing_ = false; }
            refresh_targets();
        }
        run_audio_step();
        return;
    }
    if (hud_) {
        hud_keys(pad, lstick_x_.step(pad.lstick_x), lstick_y_.step(pad.lstick_y));
        run_audio_step();
        return;
    }
    const uint32_t p = pressed;
    if (p & kR) set_page(page_index_ + 1);
    if (p & kL) set_page(page_index_ - 1);
    if (p & kDpadUp) move_focus(0);
    if (p & kDpadDown) move_focus(1);
    if (p & kDpadLeft) move_focus(2);
    if (p & kDpadRight) move_focus(3);
    if (p & kA) shown_name_ = focus_name();
    if (p & kStart) {
        anim_frame_ = 0;
        playing_ = !anims_.empty();
        refresh_targets();
    }
    if (p & kY) play_music(true);
    if (p & kX) play_music(false);
    if (playing_) {
        anim_frame_++;
        if (anim_frame_ >= anim_end_) { anim_frame_ = anim_end_; playing_ = false; }
        refresh_targets();
    }
    run_audio_step();
}

// The audio, paced by steps: the frames this step is owed, mixed and handed to the output. Every mode does this, so a room's music plays under the
// HUD and the menu as well as on the plain pages.
void Viewer::run_audio_step() {
    if (!player_) return;
    int16_t lr[320];
    for (int n = audio_.frames_owed_this_step(); n > 0; n--) {
        player_->run_frame();
        mixer_.mix_frame(lr);
        for (int i = 0; i < 320; i++) audio_peak_ = std::max(audio_peak_, (int)std::abs((int)lr[i]));
        audio_.submit_frame(lr);
        audio_frames_++;
    }
    if (steps_ % 60 == 0) player_->reap();
}

void Viewer::render_base() {
    albw_assets::Layout posed = posed_layout();
    albw_ui::RasterOptions opt;
    opt.scale = 1;
    opt.clear_rgba = 0xFF303030u;
    albw_ui::RasterImage img;
    counts_ = TextCounts();
    misses_.clear();
    albw_ui::RasterReport rep;
    const bool drawn = albw_ui::render_layout(posed, resolver_, res_, opt, &img, &rep);
    counts_.from_message = rep.text_from_message;
    counts_.default_text = rep.text_default;
    counts_.empty = rep.text_empty;
    counts_.no_text = rep.text_no_message;
    if (drawn && img.width == kScreenWidth && img.height == kScreenHeight) base_ = std::move(img);
    else {
        base_.rgba.assign((size_t)kScreenWidth * kScreenHeight * 4, 0x30);
        base_.width = kScreenWidth;
        base_.height = kScreenHeight;
    }
    base_dirty_ = false;
}

static void put_px(albw_ui::RasterImage* img, int x, int y, uint8_t r, uint8_t g, uint8_t b, int a) {
    if (x < 0 || y < 0 || x >= (int)img->width || y >= (int)img->height) return;
    uint8_t* d = img->at((uint32_t)x, (uint32_t)y);
    d[0] = (uint8_t)((d[0] * (255 - a) + r * a) / 255);
    d[1] = (uint8_t)((d[1] * (255 - a) + g * a) / 255);
    d[2] = (uint8_t)((d[2] * (255 - a) + b * a) / 255);
    d[3] = 255;
}

// Text in the game's font, white on a dark box, its top left at (x, y).
void Viewer::draw_text(albw_ui::RasterImage* img, const std::string& text, int x, int y) {
    if (text.empty() || !have_font_) return;
    albw_assets::TextLayout tl = albw_assets::layout_utf8(font_.font, text.c_str(), text.size(), 512);
    for (int yy = -2; yy < tl.height + 2; yy++)
        for (int xx = -3; xx < tl.width + 3; xx++) put_px(img, x + xx, y + yy, 0, 0, 0, 200);
    for (const albw_assets::GlyphQuad& q : tl.quads) {
        if (q.sheet >= font_.sheets.size()) continue;
        const albw_ui::RasterTexture& sh = font_.sheets[q.sheet];
        for (int gy = 0; gy < q.dst_h && gy < (int)q.src_h; gy++)
            for (int gx = 0; gx < q.dst_w && gx < (int)q.src_w; gx++) {
                const uint32_t sx = q.src_x + gx, sy = q.src_y + gy;
                if (sx >= sh.width || sy >= sh.height) continue;
                put_px(img, x + q.dst_x + gx, y + q.dst_y + gy, 255, 255, 255, sh.rgba[((size_t)sy * sh.width + sx) * 4 + 3]);
            }
    }
}


// One map texel at a fractional place, blended between the four around it; false when the place is off the texture.
static bool sample_map(const albw_ui::RasterImage& art, float u, float v, uint8_t rgb[3]) {
    if (u < 0 || v < 0 || u > (float)art.width - 1 || v > (float)art.height - 1) return false;
    const int x0 = (int)u, y0 = (int)v, x1 = std::min(x0 + 1, (int)art.width - 1), y1 = std::min(y0 + 1, (int)art.height - 1);
    const float fx = u - (float)x0, fy = v - (float)y0;
    for (int c = 0; c < 3; c++) {
        const float top = art.at((uint32_t)x0, (uint32_t)y0)[c] * (1 - fx) + art.at((uint32_t)x1, (uint32_t)y0)[c] * fx;
        const float bot = art.at((uint32_t)x0, (uint32_t)y1)[c] * (1 - fx) + art.at((uint32_t)x1, (uint32_t)y1)[c] * fx;
        rgb[c] = (uint8_t)(top * (1 - fy) + bot * fy + 0.5f);
    }
    return true;
}

// The map's marks, each told by its shape alone: a small diamond for a Maiamai, a larger heart for a heart piece. '#' is the edge, 'o' the inside.
constexpr int kMarkSize = 9;
static const char* const kMaiamaiMark[kMarkSize] = {"         ", "   ###   ", "  ##o##  ", " ##ooo## ", " #ooooo# ", " ##ooo## ", "  ##o##  ", "   ###   ", "         "};
static const char* const kHeartMark[kMarkSize] = {" ##   ## ", "#oo# #oo#", "#ooo#ooo#", "#ooooooo#", "#ooooooo#", " #ooooo# ", "  #ooo#  ", "   #o#   ", "    #    "};

// The dark doorway a mark stands in when the thing lies behind the door there.
constexpr int kDoorwaySize = 13;
static const char* const kDoorway[kDoorwaySize] = {"    ooooo    ", "  oo#####oo  ", " o#########o ", " o#########o ", "o###########o", "o###########o", "o###########o",
                                                   "o###########o", "o###########o", "o###########o", "o###########o", "o###########o", "ooooooooooooo"};

template <int N>
static void draw_mark(albw_ui::RasterImage* img, const char* const (&mark)[N], int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    for (int dy = 0; dy < N; dy++)
        for (int dx = 0; dx < N; dx++) {
            const char c = mark[dy][dx];
            const int px = x + dx - N / 2, py = y + dy - N / 2;
            if (c == '#') put_px(img, px, py, 0, 0, 0, 255);
            else if (c == 'o') put_px(img, px, py, r, g, b, 255);
        }
}

// The map page's own drawing over the layout (docs/map.md): the map texture in the area map's box at the zoom and pan, the Maiamai's and the heart
// pieces' marks placed by the game's transform (in a doorway when the thing lies behind a door), the buttons' words and the world's name.
void Viewer::draw_map(albw_ui::RasterImage* img) {
    const albw_viewer::MapWorldData& d = map_data();
    const float scale = map_->scale();
    const int half = albw_ui::kMapBoxSize / 2;
    for (int y = -half; y < half; y++)
        for (int x = -half; x < half; x++) {
            uint8_t rgb[3] = {0x18, 0x1C, 0x24};
            if (!d.art.rgba.empty()) {
                const float u = (float)(albw_ui::kMapTextureSize / 2) + map_->pan_x() + ((float)x + 0.5f) / scale - 0.5f;
                const float v = (float)(albw_ui::kMapTextureSize / 2) + map_->pan_y() + ((float)y + 0.5f) / scale - 0.5f;
                if (!sample_map(d.art, u, v, rgb)) { rgb[0] = 0x18; rgb[1] = 0x1C; rgb[2] = 0x24; }
            }
            put_px(img, kMapCenterX + x, kMapCenterY + y, rgb[0], rgb[1], rgb[2], 255);
        }
    // A mark's place on the screen; false when the mark, `r` pixels to each side of it, wouldn't be whole inside the box.
    auto place = [&](const albw_ui::MapMarker& m, int r, int* px, int* py) {
        float sx = 0, sy = 0;
        map_->to_screen(m.x, m.z, (float)kMapCenterX, (float)kMapCenterY, &sx, &sy);
        *px = (int)std::lround(sx);
        *py = (int)std::lround(sy);
        return *px >= kMapCenterX - half + r && *px < kMapCenterX + half - r && *py >= kMapCenterY - half + r && *py < kMapCenterY + half - r;
    };
    map_markers_drawn_ = map_hearts_drawn_ = 0;
    if (map_->maiamai_on()) {
        int px = 0, py = 0;
        for (const auto* marks : {&d.markers, &d.hearts})   // every doorway first, so none hides a mark beside it
            for (const albw_ui::MapMarker& m : *marks)
                if (m.behind_door && place(m, kDoorwaySize / 2, &px, &py)) draw_mark(img, kDoorway, px, py, 235, 215, 170);
        for (const albw_ui::MapMarker& m : d.markers) {
            if (!place(m, m.behind_door ? kDoorwaySize / 2 : 3, &px, &py)) continue;
            map_markers_drawn_++;
            draw_mark(img, kMaiamaiMark, px, py, 255, m.rescued ? 200 : 255, m.rescued ? 40 : 255);   // gold once rescued, white while not
            if (map_->zoom_level() > 0) draw_text(img, std::to_string(m.number), px + 5, py - 8);
        }
        for (const albw_ui::MapMarker& m : d.hearts) {
            if (!place(m, m.behind_door ? kDoorwaySize / 2 : 4, &px, &py)) continue;
            map_hearts_drawn_++;
            draw_mark(img, kHeartMark, px, py, 235, 60, 80);
        }
    }
    const std::string world = tr(map_->world() == albw_ui::MapWorld::Hyrule ? "map.world.hyrule" : "map.world.lorule");
    std::string head = world;
    if (map_->zoom_level() > 0) head += "  " + tr("map.zoom", {{"percent", std::to_string(map_->config().zoom_percent[(size_t)map_->zoom_level()])}});
    draw_text(img, head, kMapCenterX - half + 4, kMapCenterY - half + 3);
    if (map_->maiamai_on()) {
        draw_text(img, tr(d.total > (int)d.markers.size() ? "map.count_some" : "map.count", {{"count", std::to_string(d.markers.size())}, {"total", std::to_string(d.total)}}), kMapCenterX - half + 4, kMapCenterY + half - 20);
        if (!d.hearts.empty() && have_font_) {   // the heart pieces' own count in the bottom right corner: their mark and the number
            const std::string n = std::to_string(d.hearts.size());
            const int x = kMapCenterX + half - 4 - albw_assets::layout_utf8(font_.font, n.c_str(), n.size(), 512).width, y = kMapCenterY + half - 20;
            for (int dy = -2; dy < 18; dy++)
                for (int dx = -14; dx < -3; dx++) put_px(img, x + dx, y + dy, 0, 0, 0, 200);   // the number's dark box, carried on under the mark
            draw_text(img, n, x, y);
            draw_mark(img, kHeartMark, x - 8, y + 8, 235, 60, 80);
        }
    }
    static const char* const keys[kMapButtons] = {"map.btn.maiamai", "map.btn.world", "map.btn.zoom", "map.btn.bell"};
    for (int i = 0; i < kMapButtons; i++) {
        const int x0 = map_button_x(i), bw = kMapButtonW[i];
        for (int y = 0; y < kMapButtonH; y++)
            for (int x = 0; x < bw; x++) {
                const bool edge = x == 0 || y == 0 || x == bw - 1 || y == kMapButtonH - 1;
                const bool lit = i == 0 && map_->maiamai_on();
                put_px(img, x0 + x, kMapButtonsY + y, edge ? 255 : (lit ? 120 : 40), edge ? 255 : (lit ? 100 : 44), edge ? 255 : (lit ? 20 : 56), 255);
            }
        const std::string t = tr(keys[i]);
        int w = 0;
        if (have_font_) w = albw_assets::layout_utf8(font_.font, t.c_str(), t.size(), 512).width;
        draw_text(img, t, x0 + (bw - w) / 2, kMapButtonsY + 6);
    }
}

const albw_ui::RasterImage& Viewer::page_image() {
    if (base_dirty_) render_base();
    composed_ = base_;
    if (on_map_page()) draw_map(&composed_);
    if (focus_ >= 0 && focus_ < (int)targets_.size()) {   // the highlight: a yellow frame two pixels thick with a dark edge
        const albw_ui::NavTarget& t = targets_[focus_].nav;
        const int x0 = (int)t.x0, y0 = (int)t.y0, x1 = (int)t.x1 - 1, y1 = (int)t.y1 - 1;
        for (int k = 0; k < 4; k++) {
            const bool edge = k == 0 || k == 3;
            const uint8_t r = edge ? 0 : 255, g = edge ? 0 : 220, b = 0;
            const int o = k - 2;
            for (int x = x0 - o; x <= x1 + o; x++) { put_px(&composed_, x, y0 - o, r, g, b, 255); put_px(&composed_, x, y1 + o, r, g, b, 255); }
            for (int y = y0 - o; y <= y1 + o; y++) { put_px(&composed_, x0 - o, y, r, g, b, 255); put_px(&composed_, x1 + o, y, r, g, b, 255); }
        }
    }
    if (!shown_name_.empty()) draw_text(&composed_, tr("viewer.button", {{"name", shown_name_}}), 6, kScreenHeight - 32);
    if (!skip_page_.empty() && page_ == skip_page_) {   // the cutscene skip prompt, in the bottom right corner
        const std::string text = tr("menu.skip", {{"button", albw_ui::button_label(skip_button_)}});
        int tw = 0, th = 0, x = 0, y = 0;
        if (have_font_) {
            const albw_assets::TextLayout tl = albw_assets::layout_utf8(font_.font, text.c_str(), text.size(), 512);
            tw = tl.width;
            th = tl.height;
        }
        albw_ui::corner_origin((int)composed_.width, (int)composed_.height, tw, th, 8, &x, &y);
        draw_text(&composed_, text, x, y);
    }
    if (!music_name_.empty()) draw_text(&composed_, tr("viewer.music", {{"name", music_name_}}), 6, 6);
    if (!notice_.empty()) draw_text(&composed_, notice_, 6, 6);
    return composed_;
}

// A picture copied into the menu's canvas at (x0, y0), each pixel `scale` pixels wide, clipped to the canvas.
static void blit(albw_ui::RasterImage* dst, const albw_ui::RasterImage& src, int x0, int y0, int scale) {
    for (int y = 0; y < (int)src.height * scale; y++) {
        const int dy = y0 + y;
        if (dy < 0 || dy >= (int)dst->height) continue;
        for (int x = 0; x < (int)src.width * scale; x++) {
            const int dx = x0 + x;
            if (dx < 0 || dx >= (int)dst->width) continue;
            memcpy(dst->at((uint32_t)dx, (uint32_t)dy), src.at((uint32_t)(x / scale), (uint32_t)(y / scale)), 4);
        }
    }
}

// The menu's picture: a dimmed solid color for the game view, the header strip, and the page (sliding in from the side while it turns).
void Viewer::draw_menu() {
    menu_canvas_.width = kMenuWidth;
    menu_canvas_.height = kMenuHeight;
    menu_canvas_.rgba.assign((size_t)kMenuWidth * kMenuHeight * 4, 0);
    for (size_t i = 0; i < menu_canvas_.rgba.size(); i += 4) { menu_canvas_.rgba[i] = 0x1E; menu_canvas_.rgba[i + 1] = 0x24; menu_canvas_.rgba[i + 2] = 0x30; menu_canvas_.rgba[i + 3] = 255; }
    // the room behind the menu: whole while the menu is shut, dimmed to the HUD's dim strength while it is open
    if (scene_ok_) draw_game_view(&menu_canvas_, kMenuHeader, menu_->is_open() ? 35 : 100);
    const std::vector<albw_ui::MenuPage>& pages = menu_->config().pages;
    if (!menu_->is_open()) {
        if (hud_) draw_hud_layer(&menu_canvas_, 0, kMenuHeader, 100);
        else draw_text(&menu_canvas_, tr("menu.hint"), 8, kMenuHeader + 6);
        return;
    }
    const albw_ui::RasterImage& pg = page_image();
    const int scale = albw_ui::largest_scale(kScreenWidth, kScreenHeight, kMenuWidth, kMenuHeight - kMenuHeader);
    const int x0 = (kMenuWidth - kScreenWidth * scale) / 2, y0 = kMenuHeader + (kMenuHeight - kMenuHeader - kScreenHeight * scale) / 2;
    if (menu_->sliding()) {
        const float pr = menu_->slide_progress();
        const int d = menu_->slide_dir();
        blit(&menu_canvas_, slide_old_, x0 - d * (int)(pr * kMenuWidth), y0, scale);
        blit(&menu_canvas_, pg, x0 + d * (int)((1.0f - pr) * kMenuWidth), y0, scale);
    } else {
        blit(&menu_canvas_, pg, x0, y0, scale);
    }
    if (hud_ && hud_->dim_under_menu) draw_hud_layer(&menu_canvas_, 0, kMenuHeader, hud_->dim_percent);
    for (int y = 0; y < kMenuHeader; y++)
        for (int x = 0; x < kMenuWidth; x++) put_px(&menu_canvas_, x, y, 0, 0, 0, 230);
    const int cell = kMenuWidth / (int)pages.size();
    for (size_t i = 0; i < pages.size(); i++) {
        const std::string text = tr(pages[i].label);
        int w = 0;
        if (have_font_) w = albw_assets::layout_utf8(font_.font, text.c_str(), text.size(), 512).width;
        const int cx = (int)i * cell + cell / 2;
        draw_text(&menu_canvas_, text, cx - w / 2, 2);
        if ((int)i == menu_->page())
            for (int y = kMenuHeader - 3; y < kMenuHeader - 1; y++)
                for (int x = cx - w / 2 - 3; x < cx - w / 2 + w + 3; x++) put_px(&menu_canvas_, x, y, 255, 220, 0, 255);
    }
}

const albw_ui::RasterImage& Viewer::image() {
    if (!menu_ && hud_) return hud_view();
    if (!menu_) return page_image();
    draw_menu();
    return menu_canvas_;
}

}  // namespace albw_viewer
