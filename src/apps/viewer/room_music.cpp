#include "room_music.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "toml_lite.h"

namespace albw_viewer {

namespace {

uint32_t word_at(const uint8_t* code, size_t size, uint32_t address, bool* ok) {
    if (address < kCodeBinBase || (uint64_t)address - kCodeBinBase + 4 > size) { *ok = false; return 0; }
    const uint8_t* p = code + (address - kCodeBinBase);
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// The text at a code address: printable ASCII up to a NUL, at most 64 characters.
bool string_at(const uint8_t* code, size_t size, uint32_t address, std::string* out) {
    out->clear();
    if (address < kCodeBinBase || (uint64_t)address - kCodeBinBase >= size) return false;
    for (size_t i = address - kCodeBinBase; i < size && out->size() <= 64; i++) {
        const uint8_t c = code[i];
        if (c == 0) return true;
        if (c < 0x20 || c > 0x7E) return false;
        out->push_back((char)c);
    }
    return false;
}

bool read_pointer_table(const uint8_t* code, size_t size, uint32_t base, int n, std::vector<std::string>* names, std::vector<bool>* nulls,
                        const char* what, std::string* why) {
    names->clear();
    nulls->clear();
    for (int i = 0; i < n; i++) {
        bool ok = true;
        const uint32_t p = word_at(code, size, base + 4 * (uint32_t)i, &ok);
        std::string s;
        if (!ok) { *why = std::string("the ") + what + " table is outside code.bin"; return false; }
        if (p == 0) { names->push_back(std::string()); nulls->push_back(true); continue; }
        if (!string_at(code, size, p, &s)) { *why = std::string("an entry of the ") + what + " table does not point at a name"; return false; }
        names->push_back(s);
        nulls->push_back(false);
    }
    return true;
}

// A format with exactly one %d and no other %.
bool one_number_format(const std::string& f) {
    size_t at = f.find('%');
    return at != std::string::npos && f.compare(at, 2, "%d") == 0 && f.find('%', at + 1) == std::string::npos;
}

std::string with_number(const std::string& format, int n) {
    const size_t at = format.find("%d");
    return format.substr(0, at) + std::to_string(n) + format.substr(at + 2);
}

// The state of one choice: the name being built, the flags asked about, and the four marks the code keeps on its stack (0x005382AC: [sp] light,
// [sp+4] dark, [sp+0x10] the blacksmith's, [sp+0x14] the walkway).
struct Choice {
    const RoomMusicTables& t;
    const RoomMusicInput& in;
    std::string out;
    std::vector<int> consulted;
    bool null_entry = false;
    bool light = false, dark = false, smith = false, walkway = false;

    Choice(const RoomMusicTables& tt, const RoomMusicInput& ii) : t(tt), in(ii) {}

    // FlagMgr::check at 0x00584B94
    bool flag(int id) {
        if (std::find(consulted.begin(), consulted.end(), id) == consulted.end()) consulted.push_back(id);
        return in.flags.count(id) != 0;
    }
    bool playing(const std::string& name) const { return in.playing.count(name) != 0; }   // 0x00540A70
    const std::string& F(int i) const { return t.field[(size_t)i]; }
    const std::string& D(int i) { if (t.dungeon_null[(size_t)i]) null_entry = true; return t.dungeon[(size_t)i]; }

    // 0x00538B5C to 0x00538C9C: the light field's name, with its intro and first-time variants. (The master sword's variant at 0x00538B78 to
    // 0x00538BB4 needs Link's state and is not part of a room that has no Link.)
    void light_tail() {
        out = F(0);
        if (playing(F(1))) { out = F(1); return; }
        if (flag(1) && !flag(0xE1)) { out = F(2); return; }
        if (!flag(0xA6)) out = F(1);
    }

    // 0x00538CAC to 0x00538DE0: the dark field.
    void dark_tail() {
        if (playing(F(5))) { out = F(5); return; }
        if (playing(F(7)) || flag(0x29E)) { out = F(7); return; }
        const bool intro = playing(F(6)) || in.entry_check || !flag(0x20A);
        out = intro ? F(6) : F(5);
    }

    // 0x00538DF0 to 0x00538EA0: the last castle's music grows with four flags.
    void walkway_tail() {
        int c = 0;
        if (flag(0x2C6)) c++;
        if (flag(0x2C8)) c++;
        if (flag(0x2CA)) c++;
        if (flag(0x2CC)) c++;
        if (in.room.group == 0x17) {
            if (c != 4) { out.clear(); return; }
            out = F(10);
        } else {
            out = F(10);
            if (c <= 0) return;
        }
        out += with_number(t.level_format, c + 1);
    }

    // The conditions shared by kind 0 and groups 27 and 30: the flags that silence a Hyrule field while a scene plays (0x00538438 to 0x005384C8).
    bool telepathy_blocks() {
        return flag(0x174) && flag(0x156) && !flag(0x175) && !flag(0x176) && !playing(t.telepathy);
    }

    // The room has no group (0x0053835C).
    void by_kind() {
        const int k = in.room.kind;
        if (k == 4 || k == 5 || k == 0x16 || k == 0x17) { out = F(12); return; }
        if (k >= 0x1B) return;
        switch (k) {
            case 0:
                if (flag(0xFB) && !flag(0x136)) return;
                if (telepathy_blocks()) return;
                light_tail();
                return;
            case 1: dark_tail(); return;
            case 2: light_tail(); return;
            case 7: out = F(16); return;
            case 8:
                if ((uint32_t)in.room.sub < 10) out = with_number(t.demo_format, in.room.sub + 1);
                return;
            case 9:
                if (in.room.sub == 2 && !flag(0xFA)) { out = t.event_medium; return; }
                out = D(0);
                return;
            case 12:
                if (in.room.sub != 5) { out = D(3); return; }
                if (flag(0x1A4)) return;
                out = F(24);
                return;
            case 20: walkway_tail(); return;
            case 24: case 25: case 26: out = F(20); return;
            default:
                if (k >= 10 && k <= 19) out = D(k - 9);
                return;   // kinds 3, 6, 21 and the rest: nothing is chosen
        }
    }

    // The room has a group (0x005386A0 and the cases it reaches).
    void by_group() {
        const int g = in.room.group, k = in.room.kind;
        switch (g) {
            case 1:
                if (flag(0x104)) { out = t.rental_shop; break; }
                if (!flag(0x6E)) {
                    if (flag(0xD2)) out = F(22);
                    else if (flag(7)) out = F(2);
                } else if (flag(0xD2)) {
                    out = F(22);
                }
                break;
            case 10:
                if (flag(0x136)) out = F(9);
                break;
            case 13:
                out = flag(0x144) ? F(13) : F(23);
                break;
            case 0x17: walkway = true; break;
            case 0x18: case 0x19:
                if (k == 0 || k == 2 || k == 4 || k == 9 || k == 10 || k == 11 || k == 12 || k == 0x12 || k == 0x16) light = true;
                else dark = true;
                break;
            case 0x1B: light = !telepathy_blocks(); break;
            case 0x1C: case 0x1D:
                if (!flag(0x69) || flag(0x6E)) light = true;
                else out = F(21);
                break;
            case 0x1E:
                if (flag(0xFB) && !flag(0x134)) { out = t.hyrule_barrier; break; }
                if (!flag(0x136) || flag(0x19A)) light = true;
                break;
            case 0x1F:
                if (flag(0x20A)) dark = true;
                break;
            case 0x24: smith = true; break;
            default: break;
        }
        if (out.empty()) {   // 0x00538AA0: the group's own entry
            if (g >= 0 && g < kGroupNames && t.group_null[(size_t)g]) null_entry = true;
            else if (g >= 0 && g < kGroupNames) out = t.group[(size_t)g];
        }
        if (smith || light) light_tail();
        else if (dark) dark_tail();
        else if (walkway) walkway_tail();
    }
};

}  // namespace

bool read_room_music_tables(const uint8_t* code, size_t size, RoomMusicTables* out, std::string* why) {
    *out = RoomMusicTables();
    std::vector<bool> none;
    if (!read_pointer_table(code, size, 0x007121C0, kFieldNames, &out->field, &none, "field", why)) return false;
    for (bool b : none)
        if (b) { *why = "the field table holds a null pointer"; return false; }
    if (!read_pointer_table(code, size, 0x00712390, kDungeonNames, &out->dungeon, &out->dungeon_null, "dungeon", why)) return false;
    if (!read_pointer_table(code, size, 0x007122D4, kGroupNames, &out->group, &out->group_null, "group", why)) return false;
    // The start-up code at 0x005C1AE4 fills the entries the file leaves null, from the field table: group 3, 7, 10, 13 and 21 and dungeon entry 3.
    const struct { std::vector<std::string>* tab; std::vector<bool>* nul; size_t at; size_t from; } init[] = {
        {&out->group, &out->group_null, 3, 11}, {&out->group, &out->group_null, 7, 12}, {&out->group, &out->group_null, 13, 12},
        {&out->group, &out->group_null, 10, 8}, {&out->group, &out->group_null, 21, 14}, {&out->dungeon, &out->dungeon_null, 3, 9}};
    for (const auto& i : init) {
        (*i.tab)[i.at] = out->field[i.from];
        (*i.nul)[i.at] = false;
    }
    struct { uint32_t at; std::string* dst; bool format; } lit[] = {{0x005385F4, &out->telepathy, false}, {0x0053860C, &out->event_medium, false},
        {0x00538940, &out->demo_format, true}, {0x0053894C, &out->rental_shop, false}, {0x00538960, &out->hyrule_barrier, false},
        {0x00538EF8, &out->level_format, true}};
    for (auto& l : lit) {
        if (!string_at(code, size, l.at, l.dst) || l.dst->empty() || (l.format && !one_number_format(*l.dst))) {
            *why = "a name or format the room music reads is not where the US build keeps it";
            return false;
        }
    }
    return true;
}

RoomMusic choose_room_music(const RoomMusicTables& t, const RoomMusicInput& in) {
    RoomMusic r;
    if (t.field.size() != (size_t)kFieldNames || t.dungeon.size() != (size_t)kDungeonNames || t.group.size() != (size_t)kGroupNames) return r;
    Choice c(t, in);
    if (in.room.group != 0) c.by_group();
    else c.by_kind();
    r.consulted = c.consulted;
    if (c.null_entry && c.out.empty()) r.status = RoomMusicStatus::NullEntry;
    else if (!c.out.empty()) { r.status = RoomMusicStatus::Chosen; r.name = c.out; }
    return r;
}

bool scene_rows_from_byaml(const albw_assets::ByamlNode& root, std::vector<SceneRow>* out, int* skipped, std::string* why) {
    out->clear();
    *skipped = 0;
    const albw_assets::ByamlNode* list = root.find("scene");
    if (!list || list->kind != albw_assets::ByamlKind::Array) { *why = "Mapdata.byaml has no scene list"; return false; }
    for (const albw_assets::ByamlNode& row : list->items) {
        if (row.kind != albw_assets::ByamlKind::Array || row.items.size() != 6 || row.items[0].kind != albw_assets::ByamlKind::String ||
            !row.items[2].is_number() || !row.items[3].is_number() || !row.items[5].is_number()) {
            (*skipped)++;
            continue;
        }
        SceneRow s;
        s.name = row.items[0].s;
        s.kind = (int)row.items[2].as_int();
        s.sub = (int)row.items[3].as_int();
        s.group = (int)row.items[5].as_int();
        out->push_back(s);
    }
    return true;
}

void parse_room_music_conditions(const std::string& text, std::set<int>* flags, std::vector<std::string>* errors) {
    flags->clear();
    const albw_input::TomlDoc d = albw_input::parse_toml(text);
    errors->insert(errors->end(), d.errors.begin(), d.errors.end());
    using albw_input::TomlValue;
    for (const std::string& table : d.tables) {
        if (table.compare(0, 10, "condition.") != 0) continue;
        auto f = d.values.find(table + ".flag");
        auto v = d.values.find(table + ".viewer_value");
        char* end = nullptr;
        long id = -1;
        if (f != d.values.end() && f->second.type == TomlValue::kString) id = strtol(f->second.str.c_str(), &end, 0);
        if (f == d.values.end() || f->second.type != TomlValue::kString || f->second.str.empty() || *end != 0 || id < 0 || id > 0xFFFF) {
            errors->push_back("[" + table + "]: flag is a number in quotes, such as \"0x136\"");
            continue;
        }
        if (v == d.values.end()) continue;
        if (v->second.type != TomlValue::kBool) { errors->push_back("[" + table + "]: viewer_value is true or false"); continue; }
        if (v->second.flag) flags->insert((int)id);
    }
}

}  // namespace albw_viewer
