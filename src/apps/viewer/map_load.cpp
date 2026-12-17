#include "map_load.h"

#include <algorithm>

#include "bch.h"
#include "byaml.h"
#include "stage.h"
#include "texture.h"

namespace albw_viewer {

namespace {

void note(MapWorldData* out, const std::string& n) {
    if (std::find(out->notes.begin(), out->notes.end(), n) == out->notes.end()) out->notes.push_back(n);
}

bool read_byaml(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& rd, const std::string& path, albw_assets::ByamlNode* root, std::string* why) {
    std::vector<uint8_t> b;
    if (!rd(path, &b)) { *why = "is not in the player's copy"; return false; }
    return albw_assets::byaml_parse(b.data(), b.size(), root, why);
}

// The map texture: World/Layout/MapTexture/Lyt_Field<Light|Dark>.bch holds FieldLLight / FieldLDark, 512 x 512. A 3DS texture is stored from its bottom
// row up, so the rows are turned over to put north at the top (the first stored row is the bottom: docs/map.md).
void load_art(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& rd, const std::string& kind, MapWorldData* out) {
    const std::string path = "World/Layout/MapTexture/Lyt_Field" + kind + ".bch";
    std::vector<uint8_t> file;
    if (!rd(path, &file)) { note(out, "the map picture " + path + " is not in the player's copy; the map is drawn without it"); return; }
    albw_assets::BchInfo info;
    if (albw_assets::bch_read(file.data(), file.size(), &info) != albw_assets::BchStatus::Ok) { note(out, "the map picture could not be read; the map is drawn without it"); return; }
    for (const albw_assets::TextureInfo& t : info.textures) {
        if (t.name != "FieldL" + kind || t.width != (uint32_t)albw_ui::kMapTextureSize || t.height != (uint32_t)albw_ui::kMapTextureSize) continue;
        if (t.offset + t.size > file.size()) break;
        std::vector<uint8_t> px((size_t)t.width * t.height * 4, 0);
        if (albw_gfx::decode(t.format, file.data() + t.offset, (size_t)t.size, t.width, t.height, px.data(), px.size()) != albw_gfx::DecodeStatus::Ok) break;
        out->art.width = t.width;
        out->art.height = t.height;
        out->art.rgba.resize(px.size());
        for (uint32_t y = 0; y < t.height; y++) std::copy(px.begin() + (size_t)y * t.width * 4, px.begin() + (size_t)(y + 1) * t.width * 4, out->art.rgba.begin() + (size_t)(t.height - 1 - y) * t.width * 4);
        return;
    }
    note(out, "the map texture FieldL" + kind + " is not in " + path + "; the map is drawn without it");
}

}  // namespace

void load_map_world(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& rd, albw_ui::MapWorld world, MapWorldData* out) {
    *out = MapWorldData();
    const std::string kind = world == albw_ui::MapWorld::Hyrule ? "Light" : "Dark";
    load_art(rd, kind, out);
    albw_assets::ByamlNode course;
    std::string why;
    if (!read_byaml(rd, "World/Byaml/Field" + kind + "_course.byaml", &course, &why)) { note(out, "the course file Field" + kind + "_course.byaml " + why + "; the map has no markers"); return; }
    std::vector<albw_assets::CourseStage> stages;
    if (!albw_assets::course_stages_from_byaml(course, &stages, &why)) { note(out, "the course file's stage list could not be read (" + why + "); the map has no markers"); return; }
    std::vector<albw_assets::CourseMaiamai> kst;
    if (albw_assets::course_maiamai_from_byaml(course, &kst, &why)) out->total = (int)kst.size();
    out->stages_listed = (int)stages.size();
    for (const albw_assets::CourseStage& cs : stages) {
        albw_assets::ByamlNode root;
        albw_assets::Stage st;
        if (!read_byaml(rd, "World/Byaml/" + cs.name + "_stage.byaml", &root, &why) || !albw_assets::stage_from_byaml(root, &st, &why)) {
            note(out, "the stage " + cs.name + " could not be read (" + why + "); its Maiamai are not marked");
            continue;
        }
        out->stages_read++;
        for (const albw_assets::MaiamaiPlace& m : albw_assets::maiamai_in_stage(st)) {
            albw_ui::MapMarker k;
            k.number = m.number;
            k.x = cs.origin[0] + m.position[0];      // the spawner adds the stage's origin to an actor's position (0x00279D34)
            k.z = cs.origin[2] + m.position[2];
            out->markers.push_back(k);
        }
    }
    std::sort(out->markers.begin(), out->markers.end(), [](const albw_ui::MapMarker& a, const albw_ui::MapMarker& b) { return a.number < b.number; });
}

}  // namespace albw_viewer
