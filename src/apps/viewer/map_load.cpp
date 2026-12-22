#include "map_load.h"

#include <algorithm>
#include <tuple>

#include "bch.h"
#include "game/common/entry_actor.h"
#include "game/common/room_exit.h"
#include "stage_places.h"
#include "texture.h"

namespace albw_viewer {

namespace {

void note(MapWorldData* out, const std::string& n) {
    if (std::find(out->notes.begin(), out->notes.end(), n) == out->notes.end()) out->notes.push_back(n);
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

// A door of the field that leads off the map: its place in the world, and the entrance Link comes in by behind it.
struct Door {
    float x, z;
    int32_t entrance;
};

bool read_named(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& rd, const std::string& name, StagePlaces* st, MapWorldData* out) {
    std::vector<uint8_t> file;
    std::string why = "is not in the player's copy";
    if (rd("World/Byaml/" + name + "_stage.byaml", &file) && read_stage(file, st, &why)) return true;
    note(out, "the stage " + name + " could not be read (" + why + "); nothing in it is marked");
    return false;
}

// The door a thing is marked at when several lead to its room. Link can drop from a ledge but not climb one, so a door that comes in no lower than
// the thing goes before one that comes in below it; then the nearest (docs/map.md).
const Door& door_to(const StageObject& thing, const std::vector<Door>& doors, const std::vector<StageEntrance>& entrances) {
    constexpr float kLevel = 0.5f;   // entrances and things on one floor differ by less
    const auto rank = [&](const Door& d) {
        for (const StageEntrance& e : entrances) {
            if (e.number != d.entrance) continue;
            float far = 0;
            for (int k = 0; k < 3; k++) far += (e.position[k] - thing.position[k]) * (e.position[k] - thing.position[k]);
            return std::make_tuple(false, e.position[1] + kLevel < thing.position[1], far);
        }
        return std::make_tuple(true, true, 0.0f);
    };
    return *std::min_element(doors.begin(), doors.end(), [&](const Door& a, const Door& b) { return rank(a) < rank(b); });
}

}  // namespace

void load_map_world(const std::function<bool(const std::string&, std::vector<uint8_t>*)>& rd, const CourseReader& read_course, albw_ui::MapWorld world, MapWorldData* out) {
    *out = MapWorldData();
    const std::string kind = world == albw_ui::MapWorld::Hyrule ? "Light" : "Dark";
    load_art(rd, kind, out);
    MapCourse course;
    std::string why;
    if (!read_course(world, &course, &why)) { note(out, "the course file Field" + kind + "_course.byaml could not be read (" + why + "); the map has no markers"); return; }
    out->total = course.maiamai;
    out->stages_listed = (int)course.stages.size();
    const auto mark = [&](const StageObject& o, float x, float z, bool behind_door) {
        const int32_t actor = albw::actorOfEntryId(o.id);
        const bool heart = actor == albw::kActorMojHeartPiece;
        if (!heart && actor != albw::kActorObjKinSta) return;
        albw_ui::MapMarker k;
        if (!heart) k.number = o.number;
        k.x = x;
        k.z = z;
        k.behind_door = behind_door;
        (heart ? out->hearts : out->markers).push_back(k);
    };
    std::map<std::string, albw::Room> room_of;
    for (const auto& [at, name] : course.rooms) {
        albw::Room& r = room_of[name];
        r.kind = (int8_t)at.first;
        r.number = at.second;
    }
    std::map<std::string, std::vector<Door>> behind;   // the stages the map leaves out, each with the doors that lead there
    for (const MapCourse::Stage& cs : course.stages) {
        const auto room = room_of.find(cs.name);
        if (room != room_of.end() && albw::mapLeavesOut(room->second)) continue;   // the course gives it a place, which the game's map does not use
        StagePlaces st;
        if (!read_named(rd, cs.name, &st, out)) continue;
        out->stages_read++;
        for (const StageObject& o : st.objects) {
            const float x = cs.origin[0] + o.position[0];      // the spawner adds the stage's origin to an actor's position (0x00279D34)
            const float z = cs.origin[2] + o.position[2];
            mark(o, x, z, false);
            const int32_t actor = albw::actorOfEntryId(o.id);
            albw::Room to = o.to;
            if (actor == albw::kActorNpcGameGiriGiri || actor == albw::kActorNpcGameGiriGiriUra) {
                if (room == room_of.end()) continue;
                to = albw::rupeeRushRoom(room->second, 0);
            } else if (actor != albw::kActorAreaChangeScene || !o.leads) {
                continue;
            }
            const auto name = course.rooms.find({to.kind, to.number});
            if (name != course.rooms.end() && albw::mapLeavesOut(to)) behind[name->second].push_back({x, z, to.m08});
        }
    }
    for (const auto& [name, doors] : behind) {
        StagePlaces st;
        if (!read_named(rd, name, &st, out)) continue;
        for (const StageObject& o : st.objects) {
            const Door& d = door_to(o, doors, st.entrances);
            mark(o, d.x, d.z, true);
        }
    }
    std::sort(out->markers.begin(), out->markers.end(), [](const albw_ui::MapMarker& a, const albw_ui::MapMarker& b) { return a.number < b.number; });
}

}  // namespace albw_viewer
