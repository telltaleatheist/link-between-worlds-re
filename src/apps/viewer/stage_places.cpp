#include "stage_places.h"

#include <utility>

#include "game/common/byaml_iter.h"
#include "game/common/room_exit.h"
#include "game/common/stage_file.h"

namespace albw_viewer {

bool read_stage(const std::vector<uint8_t>& file, StagePlaces* out, std::string* why) {
    *out = StagePlaces();
    const auto fail = [&](const std::string& what) {
        *out = StagePlaces();
        *why = what;
        return false;
    };
    if (file.size() < 16) return fail("shorter than a BYAML header");
    const albw::ByamlIter root(file.data(), uint32_t(file.size()));
    if (!root.root) return fail("not a BYAML file the game reads");
    for (const bool objects : {true, false}) {
        const char* const name = objects ? "Objs" : "System";
        albw::ByamlIter list;
        if (!root.tryGetIterByKey(&list, name) || !list.root) return fail(std::string("no ") + name + " list");
        const int32_t n = list.getSize();
        for (int32_t i = 0; i < n; i++) {
            albw::ByamlIter entry;
            list.tryGetIterByIndex(&entry, i);
            int32_t id = 0;
            if (!entry.tryGetIntByKey(&id, "ID")) return fail("an entry has no ID");
            albw_gfx::cpu::ScenePlacement p;
            if (!albw::readPlace(p.scale, p.rotation, p.position, entry)) return fail("an entry has no SRT");
            albw::Placement numbers;
            if (!numbers.readNumbers(entry)) return fail("an entry's ARG or FLG is not what the game reads");
            const char* text = nullptr;
            if (entry.tryGetStringByKey(&text, "NME")) p.name = text;
            if (objects) {
                StageObject o;
                o.id = id;
                o.number = numbers.arg0;
                for (int k = 0; k < 3; k++) o.position[k] = p.position[k];
                o.leads = albw::exitRoom(&o.to, numbers);
                out->objects.push_back(o);
            } else if (id == 7) {
                out->entrances.push_back({numbers.arg0, {p.position[0], p.position[1], p.position[2]}});
            }
            out->placed.push_back(std::move(p));
        }
    }
    return true;
}

}  // namespace albw_viewer
