#include "message_sets.h"

#include <set>

#include "game/common/byaml_iter.h"
#include "game/common/object_0070a500.h"

namespace albw_viewer {

std::map<std::string, std::string> read_message_sets(const std::vector<uint8_t>& file) {
    std::map<std::string, std::string> out;
    if (file.size() < 16) return out;   // shorter than the header the reader reads
    std::set<std::string> names = {"Boot"};
    for (int32_t kind = 0; kind < 64; kind++) names.insert(albw::lightSettingName(kind).cstr());
    const albw::ByamlIter root(file.data(), uint32_t(file.size()));
    for (const std::string& name : names) {
        albw::ByamlIter set;
        if (!root.tryGetIterByKey(&set, name.c_str())) continue;
        const int32_t n = set.getSize();
        for (int32_t i = 0; i < n; i++) {
            const char* layout = nullptr;
            if (set.tryGetStringByIndex(&layout, i)) out.insert({layout, name});
        }
    }
    return out;
}

}  // namespace albw_viewer
