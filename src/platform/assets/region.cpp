#include "region.h"

#include <set>

namespace albw_assets {

namespace {
// The parts of a path "/a/b/c": empty when it has an empty part, ".", ".." or no leading slash.
bool split(const std::string& p, std::vector<std::string>* parts) {
    parts->clear();
    if (p.empty() || p[0] != '/') return false;
    size_t i = 1;
    while (i <= p.size()) {
        size_t j = p.find('/', i);
        if (j == std::string::npos) j = p.size();
        std::string part = p.substr(i, j - i);
        if (part.empty() || part == "." || part == "..") return false;
        parts->push_back(part);
        i = j + 1;
    }
    return !parts->empty();
}
}  // namespace

RegionInfo find_region(const std::vector<std::string>& paths) {
    RegionInfo r;
    std::set<std::string> boots, folders;       // region folders holding RegionBoot.szs; every top-level folder holding a file
    std::vector<std::string> parts;
    for (const std::string& p : paths) {
        if (!split(p, &parts) || parts.size() < 2) continue;
        folders.insert(parts[0]);
        if (parts.size() == 2 && parts[1] == "RegionBoot.szs" && parts[0].find('_') == std::string::npos) boots.insert(parts[0]);
    }
    if (!boots.empty()) r.region = *boots.begin();
    std::set<std::string> prefixes;                 // (sets keep their names in order, so the language folders come out sorted)
    for (const std::string& f : folders) {
        size_t u = f.find('_');
        if (u == std::string::npos || u == 0 || u + 1 == f.size()) continue;
        std::string pre = f.substr(0, u);
        if (!r.region.empty() && pre != r.region) continue;
        prefixes.insert(pre);
        r.language_folders.push_back(f);
    }
    if (r.region.empty() && prefixes.size() == 1) r.region = *prefixes.begin();
    if (r.region.empty()) r.language_folders.clear();
    else r.boot_archive = boots.count(r.region) ? "/" + r.region + "/RegionBoot.szs" : "";
    return r;
}

}  // namespace albw_assets
