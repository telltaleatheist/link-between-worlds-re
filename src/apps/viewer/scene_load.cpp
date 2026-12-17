#include "scene_load.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstring>

#include "byaml.h"
#include "bch_model.h"
#include "stage.h"
#include "yaz0.h"

namespace albw_viewer {

using namespace albw_gfx::cpu;

namespace {

constexpr float kLinkHalfHeight = 0.85f;   // Link's model is 1.7 tall, so the camera looks at the middle of him

void note(SceneReport* rep, const std::string& n) {
    if (std::find(rep->notes.begin(), rep->notes.end(), n) == rep->notes.end()) rep->notes.push_back(n);
}

std::shared_ptr<std::vector<uint8_t>> copy_entry(const albw_fs::Sarc& s, const albw_fs::SarcEntry& e) {
    return std::make_shared<std::vector<uint8_t>>(s.data(e), s.data(e) + e.size);
}

}  // namespace

bool SceneLoader::load_archive(const std::string& path, std::shared_ptr<albw_fs::Sarc>* out) {
    std::vector<uint8_t> raw;
    if (!read_(path, &raw)) return false;
    auto bytes = std::make_shared<std::vector<uint8_t>>();
    if (albw_fs::yaz0_is(raw.data(), raw.size())) {
        if (albw_fs::yaz0_decompress(raw.data(), raw.size(), 256u << 20, bytes.get()) != albw_fs::Yaz0Status::Ok) return false;
    } else {
        *bytes = std::move(raw);
    }
    auto s = std::make_shared<albw_fs::Sarc>();
    if (!s->open(bytes)) return false;
    *out = s;
    return true;
}

void SceneLoader::add_texture_source(std::shared_ptr<const std::vector<uint8_t>> file) {
    TexSource ts;
    ts.file = std::move(file);
    if (albw_assets::bch_read(ts.file->data(), ts.file->size(), &ts.info) != albw_assets::BchStatus::Ok || ts.info.textures.empty()) return;
    sources_.push_back(std::move(ts));
    const size_t si = sources_.size() - 1;
    for (size_t i = 0; i < sources_[si].info.textures.size(); i++) texture_index_.insert({sources_[si].info.textures[i].name, {si, i}});   // the first source to name a texture keeps it
}

void SceneLoader::add_texture_sources(const std::shared_ptr<albw_fs::Sarc>& sarc) {
    for (const albw_fs::SarcEntry& e : sarc->entries()) {
        if (e.size < 4 || std::memcmp(sarc->data(e), "BCH", 3) != 0) continue;
        add_texture_source(copy_entry(*sarc, e));
    }
}

const Texture* SceneLoader::find_texture(const std::string& name) {
    auto d = decoded_.find(name);
    if (d != decoded_.end()) return d->second.valid() ? &d->second : nullptr;
    auto it = texture_index_.find(name);
    Texture t;
    if (it != texture_index_.end()) {
        const TexSource& s = sources_[it->second.first];
        const albw_assets::TextureInfo& ti = s.info.textures[it->second.second];
        if (ti.offset + ti.size <= s.file->size()) {
            t.width = (int)ti.width;
            t.height = (int)ti.height;
            t.rgba.assign((size_t)t.width * t.height * 4, 0);
            if (albw_gfx::decode(ti.format, s.file->data() + ti.offset, (size_t)ti.size, ti.width, ti.height, t.rgba.data(), t.rgba.size()) != albw_gfx::DecodeStatus::Ok) t = Texture();
        }
    }
    return &(decoded_[name] = std::move(t)) == nullptr || !decoded_[name].valid() ? nullptr : &decoded_[name];
}

bool SceneLoader::load_shader_bank() {
    if (shader_tried_) return shader_file_ != nullptr;
    shader_tried_ = true;
    std::shared_ptr<albw_fs::Sarc> boot;
    if (!load_archive("US/RegionBoot.szs", &boot)) return false;
    for (const albw_fs::SarcEntry& e : boot->entries()) {
        if (e.size < 4 || std::memcmp(boot->data(e), "BCH", 3) != 0) continue;
        albw_assets::BchModels m;
        if (albw_assets::bch_read_models(boot->data(e), e.size, &m) != albw_assets::BchStatus::Ok || m.shaders.empty()) continue;
        shader_file_ = copy_entry(*boot, e);
        shader_models_ = m;
        return true;
    }
    return false;
}

const albw_gfx::shader::Program* SceneLoader::find_shader(const std::string& ref, int* entry) {
    if (!load_shader_bank()) return nullptr;
    *entry = std::atoi(ref.c_str());      // the leading number of the name is the program's entry (docs/cpu-render.md)
    auto it = programs_.find(ref);
    if (it != programs_.end()) return it->second.get();
    const albw_assets::ShaderProgram* sp = albw_assets::find_shader_program(shader_models_, ref);
    std::unique_ptr<albw_gfx::shader::Program> p;
    if (sp && sp->binary_offset + (size_t)sp->binary_size <= shader_file_->size()) {
        p.reset(new albw_gfx::shader::Program());
        if (albw_gfx::shader::read_dvlb(shader_file_->data() + sp->binary_offset, sp->binary_size, p.get()) != albw_gfx::shader::Status::Ok) p.reset();
    }
    return (programs_[ref] = std::move(p)).get();
}

bool SceneLoader::render(const std::string& stage, int room, SceneResult* out, SceneReport* rep) {
    *rep = SceneReport();
    rep->room_name.clear();
    std::vector<uint8_t> yb;
    albw_assets::ByamlNode root;
    albw_assets::Stage st;
    std::string err;
    if (!read_("World/Byaml/" + stage + "_stage.byaml", &yb)) { note(rep, "the stage " + stage + " has no stage file in the player's copy"); return false; }
    if (!albw_assets::byaml_parse(yb.data(), yb.size(), &root, &err) || !albw_assets::stage_from_byaml(root, &st, &err)) {
        note(rep, "the stage file of " + stage + " could not be read: " + err);
        return false;
    }
    std::shared_ptr<albw_fs::Sarc> arc;
    if (!load_archive("Archive/" + stage + ".szs", &arc)) { note(rep, "the archive of " + stage + " is not in the player's copy"); return false; }
    sources_.clear();
    texture_index_.clear();
    decoded_.clear();
    const SceneChoice choice = choose_room_models(st, [&](const std::string& n) { return arc->find("World/MapActor/" + n + ".bch") != nullptr; });
    rep->skipped_unnamed = choice.skipped_unnamed;
    rep->skipped_no_model = choice.skipped_no_model;
    rep->skipped_names = choice.skipped_names;
    SceneChoice chosen = choice;
    if (chosen.models.empty()) {
        // No actor names a model (an indoor stage's room actor has no name in the stage file; the name it uses is not traced). The stand-in is
        // the largest MapActor model of the archive whose model name starts like a room's, placed at the origin.
        const albw_fs::SarcEntry* best = nullptr;
        std::string best_name;
        for (const albw_fs::SarcEntry& e : arc->entries()) {
            if (e.size < 4 || std::memcmp(arc->data(e), "BCH", 3) != 0) continue;
            albw_assets::BchModels bm;
            if (albw_assets::bch_read_models(arc->data(e), e.size, &bm) != albw_assets::BchStatus::Ok || bm.models.empty()) continue;
            const std::string& mn = bm.models[0].name;
            static const char* const kRoomPrefix[] = {"idr_", "dgn_", "fld_", "cave_"};
            bool room = false;
            for (const char* p : kRoomPrefix) room = room || mn.compare(0, std::strlen(p), p) == 0;
            if (!room || arc->find("World/MapActor/" + mn + ".bch") != &e) continue;
            if (!best || e.size > best->size) { best = &e; best_name = mn; }
        }
        if (!best) { note(rep, "the stage " + stage + " has no static room model to draw"); return false; }
        ScenePlacement p;
        p.name = best_name;
        for (int i = 0; i < 3; i++) { p.scale[i] = 1; p.rotation[i] = 0; p.position[i] = 0; }
        chosen.models.push_back(p);
        note(rep, "no actor of " + stage + " names its room model; " + best_name + " (the archive's largest room model) stands in, at the origin");
    }

    // Link's own file comes first among the texture sources, then the stage's files, then the shared ones
    std::shared_ptr<albw_fs::Sarc> common;
    std::shared_ptr<const std::vector<uint8_t>> link_file;
    int link_index = -1;
    if (load_archive("Archive/ActorCommon.szs", &common)) {
        const albw_fs::SarcEntry* le = common->find("World/Actor/link.bch");
        if (le) {
            link_file = copy_entry(*common, *le);
            albw_assets::BchModels lm;
            if (albw_assets::bch_read_models(link_file->data(), link_file->size(), &lm) == albw_assets::BchStatus::Ok)
                for (size_t i = 0; i < lm.models.size(); i++)
                    if (lm.models[i].name == "Link_model") link_index = (int)i;
            add_texture_source(link_file);
        }
    }
    if (link_index < 0) note(rep, "Link's model was not found in the player's copy; the room is drawn without him");
    add_texture_sources(arc);
    {   // the course's shared texture files (the castle's walls are in dgn_CastleCommon, the fields' in fld_o_Common, and so on)
        static const char* const kCourse[] = {"cave_Common", "dgn_CastleCommon", "dgn_DarkCommon", "dgn_DokuroCommon", "dgn_EastCommon", "dgn_GanonCommon", "dgn_HagureCommon",
                                              "dgn_HeraCommon", "dgn_IceCommon", "dgn_KameCommon", "dgn_MiniCommon", "dgn_SandCommon", "dgn_WaterCommon", "dgn_WindCommon",
                                              "fld_o_Common", "fld_u_Common", "idr_Common"};
        for (const char* c : kCourse) {
            std::vector<uint8_t> b;
            if (read_(std::string("World/Course/") + c + ".bch", &b)) add_texture_source(std::make_shared<std::vector<uint8_t>>(std::move(b)));
        }
    }
    if (common) add_texture_sources(common);

    // the room's models: every model of each placed file
    std::vector<SceneModel> models;
    std::map<std::string, std::shared_ptr<const std::vector<uint8_t>>> files;
    std::vector<std::pair<size_t, size_t>> piece_ranges;     // the first and one past the last of `models` for each placement
    for (const ScenePlacement& p : chosen.models) {
        auto& f = files[p.name];
        if (!f) {
            const albw_fs::SarcEntry* e = arc->find("World/MapActor/" + p.name + ".bch");
            f = copy_entry(*arc, *e);
        }
        albw_assets::BchModels bm;
        if (albw_assets::bch_read_models(f->data(), f->size(), &bm) != albw_assets::BchStatus::Ok) { note(rep, "the model " + p.name + " could not be read; it is left out"); continue; }
        const size_t first = models.size();
        for (size_t i = 0; i < bm.models.size(); i++) {
            SceneModel m;
            m.label = p.name + "/" + bm.models[i].name;
            m.file = f;
            m.model_index = (int)i;
            for (int k = 0; k < 3; k++) { m.scale[k] = p.scale[k]; m.rotation[k] = p.rotation[k]; m.position[k] = p.position[k]; }
            models.push_back(m);
        }
        piece_ranges.push_back({first, models.size()});
        rep->placed_actors++;
    }
    if (models.empty()) { note(rep, "no room model could be read"); return false; }
    rep->models_drawn = (int)models.size();
    room = std::max(0, std::min((int)piece_ranges.size() - 1, room));
    rep->room_name = chosen.models[(size_t)room].name;

    // the box round the chosen piece, for the camera and for where Link stands
    float lo[3] = {0, 0, 0}, hi[3] = {0, 0, 0};
    bool have = false;
    for (size_t i = piece_ranges[(size_t)room].first; i < piece_ranges[(size_t)room].second; i++) {
        float l[3], h[3];
        if (!scene_model_bounds(models[i], l, h)) continue;
        for (int a = 0; a < 3; a++) {
            if (!have) { lo[a] = l[a]; hi[a] = h[a]; }
            lo[a] = std::min(lo[a], l[a]);
            hi[a] = std::max(hi[a], h[a]);
        }
        have = true;
    }
    if (!have) { note(rep, "the room's models hold no vertices"); return false; }
    SceneCamera cam;
    const float cx = (lo[0] + hi[0]) / 2, cz = (lo[2] + hi[2]) / 2;
    float floor_y = lo[1];
    if (!scene_floor_height(models, cx, cz, &floor_y)) {
        floor_y = lo[1];
        rep->link_where = "the middle of the room, on the lowest point of its model (no floor was found under the middle)";
    } else {
        rep->link_where = "the middle of the room, on its floor (the stage data names no start position: not traced)";
    }
    if (link_index >= 0) {
        SceneModel link;
        link.label = "Link";
        link.file = link_file;
        link.model_index = link_index;
        link.use_rest_pose = true;
        link.position[0] = cx; link.position[1] = floor_y; link.position[2] = cz;
        models.push_back(link);
        rep->link_drawn = true;
    }
    cam.target[0] = cx; cam.target[1] = floor_y + kLinkHalfHeight; cam.target[2] = cz;
    SceneAssets assets;
    assets.texture = [this](const std::string& n) { return find_texture(n); };
    assets.shader = [this](const std::string& r, int* e) { return find_shader(r, e); };
    const bool ok = render_scene(models, assets, cam, out);
    for (const std::string& n : out->notes) note(rep, n);
    return ok;
}

}  // namespace albw_viewer
