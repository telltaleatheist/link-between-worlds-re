#include "viewer.h"

#include <SDL3/SDL.h>

#include <algorithm>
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
    std::vector<std::string> problems;
    if (!strings_csv.empty() && !strings_.load_file(strings_csv, &problems)) notes_.push_back("The text file " + strings_csv + " could not be read; the overlay shows its keys.");
    if (!romfs_.open(dump_path)) {
        *why = "The game dump could not be read: " + romfs_.error();
        return false;
    }
    files_.reset(new albw_fs::GameFiles(&romfs_));

    std::vector<albw_fs::RomfsEntry> arcs;
    if (!files_->list(kArchiveFolder, &arcs)) {
        *why = "The dump has no Archive folder, so it is not this game's dump (or it is damaged).";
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
    albw_assets::ByamlNode root;
    std::string err;
    if (lang_folder_.empty() || !read_all("World/Byaml/Message.byaml", &bytes) || !albw_assets::byaml_parse(bytes.data(), bytes.size(), &root, &err)) {
        notes_.push_back("The game's messages were not found: text boxes show their own default text.");
        return;
    }
    for (const auto& set : root.fields)
        for (const albw_assets::ByamlNode& it : set.second.items)
            if (it.kind == albw_assets::ByamlKind::String) stem_set_.insert({it.s, set.first});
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
            *out = albw_assets::message_display_text(m, &rep);
            if (rep.markers) counts_.with_marker++;
            if (rep.only_markers) counts_.only_marker++;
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
    if (code_bin.empty()) {
        notes_.push_back("No code.bin was given, so the sound tables are missing: no music. Pass --code-bin or set [viewer] code_bin.");
        return;
    }
    FILE* f = fopen(code_bin.c_str(), "rb");
    std::vector<uint8_t> code;
    if (f) {
        uint8_t buf[65536];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, f)) > 0) code.insert(code.end(), buf, buf + n);
        fclose(f);
    }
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

void Viewer::step(const PadState& pad) {
    steps_++;
    const uint32_t p = pad.pressed;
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
    // the audio, paced by steps: the frames this step is owed, mixed and handed to the output
    if (player_) {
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

const albw_ui::RasterImage& Viewer::image() {
    if (base_dirty_) render_base();
    composed_ = base_;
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
    if (!music_name_.empty()) draw_text(&composed_, tr("viewer.music", {{"name", music_name_}}), 6, 6);
    if (!notice_.empty()) draw_text(&composed_, notice_, 6, 6);
    return composed_;
}

}  // namespace albw_viewer
