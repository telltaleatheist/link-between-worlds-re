#include "game_files.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>

#include <SDL3/SDL.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <limits.h>
#include <stdlib.h>
#endif

namespace albw_fs {

// ---------------------------------------------------------------------------------------------------------- real paths

bool real_path(const std::string& path_utf8, std::string* out) {
#ifdef _WIN32
    wchar_t* w = (wchar_t*)SDL_iconv_string("UTF-16LE", "UTF-8", path_utf8.c_str(), path_utf8.size() + 1);
    if (!w) return false;
    HANDLE h = CreateFileW(w, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    SDL_free(w);
    if (h == INVALID_HANDLE_VALUE) return false;
    std::wstring buf(1024, L'\0');
    DWORD n = GetFinalPathNameByHandleW(h, &buf[0], (DWORD)buf.size(), VOLUME_NAME_DOS);
    if (n >= buf.size()) {
        buf.assign(n + 1, L'\0');
        n = GetFinalPathNameByHandleW(h, &buf[0], (DWORD)buf.size(), VOLUME_NAME_DOS);
    }
    CloseHandle(h);
    if (n == 0 || n >= buf.size()) return false;
    buf.resize(n);
    char* u = SDL_iconv_string("UTF-8", "UTF-16LE", (const char*)buf.c_str(), (buf.size() + 1) * sizeof(wchar_t));
    if (!u) return false;
    *out = u;
    SDL_free(u);
    return true;
#else
    char* r = realpath(path_utf8.c_str(), nullptr);
    if (!r) return false;
    *out = r;
    free(r);
    return true;
#endif
}

static bool is_sep(char c) { return c == '/' || c == '\\'; }

// True when `real` names something strictly inside the folder `root_real` (both resolved real paths).
static bool inside(const std::string& real, const std::string& root_real) {
    std::string r = root_real;
    while (r.size() > 1 && is_sep(r.back())) r.pop_back();
    if (real.size() <= r.size() || real.compare(0, r.size(), r) != 0) return false;
    if (is_sep(r.back())) return true;   // the root itself ends in a separator ("/")
    return is_sep(real[r.size()]);
}

// ---------------------------------------------------------------------------------------------------------- GameFile

GameFile::~GameFile() {
    if (io_) SDL_CloseIO(io_);
}
uint64_t GameFile::size() const { return rom_ ? rom_->size() : size_; }
uint64_t GameFile::tell() const { return rom_ ? rom_->tell() : pos_; }
bool GameFile::seek(uint64_t pos) {
    if (rom_) return rom_->seek(pos);
    if (pos > size_) return false;
    pos_ = pos;
    return true;
}
size_t GameFile::read_at(uint64_t offset, void* buf, size_t n) {
    if (rom_) return rom_->read_at(offset, buf, n);
    if (offset >= size_ || n == 0) return 0;
    if ((uint64_t)n > size_ - offset) n = (size_t)(size_ - offset);
    if (SDL_SeekIO(io_, (Sint64)offset, SDL_IO_SEEK_SET) < 0) return 0;
    return SDL_ReadIO(io_, buf, n);
}
size_t GameFile::read(void* buf, size_t n) {
    if (rom_) return rom_->read(buf, n);
    size_t got = read_at(pos_, buf, n);
    pos_ += got;
    return got;
}

// ---------------------------------------------------------------------------------------------------------- GameFiles

void GameFiles::log_once(const std::string& m) {
    if (!logged_.insert(m).second) return;
    messages_.push_back(m);
    if (log_) log_(m);
}

bool GameFiles::split(const std::string& path, std::vector<std::string>* comps) {
    comps->clear();
    size_t i = 0;
    while (i <= path.size()) {
        size_t j = path.find('/', i);
        if (j == std::string::npos) j = path.size();
        if (j > i) comps->push_back(path.substr(i, j - i));
        i = j + 1;
    }
    for (const std::string& c : *comps)
        if (c == "." || c == "..") return false;
    return true;
}

// A name a mod folder may hold: nothing that changes meaning on some system.
static bool safe_component(const std::string& c) {
    if (c.empty() || c == "." || c == "..") return false;
    for (unsigned char ch : c)
        if (ch < 0x20 || ch == 0x7F || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' || ch == '<' || ch == '>' || ch == '|')
            return false;
    return true;
}

bool GameFiles::add_mod_folder(const std::string& folder, std::string* why) {
    std::string path = folder;
    while (path.size() > 1 && is_sep(path.back()) && !(path.size() == 3 && path[1] == ':')) path.pop_back();
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path.c_str(), &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
        if (why) *why = "\"" + folder + "\" is not a folder";
        return false;
    }
    std::string real;
    if (!real_path(path, &real)) {
        if (why) *why = "\"" + folder + "\" cannot be resolved";
        return false;
    }
    roots_.push_back({path, real});
    return true;
}

namespace {
struct NameScan {
    const std::string* want;
    bool found;
    std::vector<std::string>* all;
};
SDL_EnumerationResult SDLCALL scan_cb(void* ud, const char*, const char* name) {
    NameScan* s = (NameScan*)ud;
    if (s->all) s->all->push_back(name);
    if (s->want && *s->want == name) s->found = true;
    return SDL_ENUM_CONTINUE;
}
}  // namespace

// Walks `comps` below the root, one folder at a time, checking each name exactly as written (the folder may be on a system
// that ignores case), and that the final real path (links followed) is still inside the root.
GameFiles::Hit GameFiles::find_in_root(const Root& r, const std::vector<std::string>& comps, const std::string& what) {
    Hit h;
    std::string cur = r.path;
    for (const std::string& c : comps) {
        if (!safe_component(c)) return h;
        NameScan s{&c, false, nullptr};
        SDL_EnumerateDirectory(cur.c_str(), scan_cb, &s);
        if (!s.found) return h;
        cur += "/" + c;
    }
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(cur.c_str(), &info)) return h;   // a link to nowhere
    if (info.type != SDL_PATHTYPE_FILE && info.type != SDL_PATHTYPE_DIRECTORY) return h;
    if (!comps.empty()) {
        std::string real;
        if (!real_path(cur, &real) || !inside(real, r.real)) {
            log_once("mod " + what + " in \"" + r.path + "\" leads outside the mods folder and is ignored");
            return h;
        }
    }
    h.found = true;
    h.is_dir = info.type == SDL_PATHTYPE_DIRECTORY;
    h.size = h.is_dir ? 0 : (uint64_t)info.size;
    h.path = cur;
    return h;
}

GameFiles::Hit GameFiles::find_mod(const std::vector<std::string>& comps, const std::string& what) {
    for (const Root& r : roots_) {
        Hit h = find_in_root(r, comps, what);
        if (h.found) return h;
    }
    return Hit();
}

std::unique_ptr<GameFile> GameFiles::open(const std::string& path) {
    std::vector<std::string> comps;
    if (!split(path, &comps)) return nullptr;
    std::string what = "file \"" + path + "\"";
    for (const Root& r : roots_) {
        Hit h = find_in_root(r, comps, what);
        if (!h.found || h.is_dir) continue;
        SDL_IOStream* io = SDL_IOFromFile(h.path.c_str(), "rb");
        if (!io) {
            log_once("mod " + what + " cannot be read (" + SDL_GetError() + "); the game's own copy is used");
            continue;
        }
        Sint64 sz = SDL_GetIOSize(io);
        if (sz < 0) {
            SDL_CloseIO(io);
            log_once("mod " + what + " has no readable size; the game's own copy is used");
            continue;
        }
        return std::unique_ptr<GameFile>(new GameFile(io, (uint64_t)sz));
    }
    if (dump_) {
        std::unique_ptr<RomFile> f = dump_->open_file(path);
        if (f) return std::unique_ptr<GameFile>(new GameFile(std::move(f)));
    }
    return nullptr;
}

bool GameFiles::is_file(const std::string& path) {
    std::vector<std::string> comps;
    if (!split(path, &comps)) return false;
    for (const Root& r : roots_) {
        Hit h = find_in_root(r, comps, "file \"" + path + "\"");
        if (h.found && !h.is_dir) return true;
    }
    return dump_ && dump_->is_file(path);
}

bool GameFiles::is_dir(const std::string& path) {
    std::vector<std::string> comps;
    if (!split(path, &comps)) return false;
    for (const Root& r : roots_) {
        Hit h = find_in_root(r, comps, "folder \"" + path + "\"");
        if (h.found && h.is_dir) return true;
    }
    return dump_ && dump_->is_dir(path);
}

bool GameFiles::exists(const std::string& path) { return is_file(path) || is_dir(path); }

bool GameFiles::list(const std::string& path, std::vector<RomfsEntry>* out) {
    out->clear();
    std::vector<std::string> comps;
    if (!split(path, &comps)) return false;
    bool any = false;
    std::map<std::string, size_t> at;
    if (dump_ && dump_->list(path, out)) {
        any = true;
        for (size_t i = 0; i < out->size(); i++) at[(*out)[i].name] = i;
    }
    std::vector<RomfsEntry> extra;
    for (const Root& r : roots_) {
        Hit h = find_in_root(r, comps, "folder \"" + path + "\"");
        if (!h.found || !h.is_dir) continue;
        any = true;
        std::vector<std::string> names;
        NameScan s{nullptr, false, &names};
        SDL_EnumerateDirectory(h.path.c_str(), scan_cb, &s);
        for (const std::string& n : names) {
            if (!safe_component(n)) continue;
            std::vector<std::string> sub = comps;
            sub.push_back(n);
            Hit e = find_in_root(r, sub, "entry \"" + path + "/" + n + "\"");
            if (!e.found) continue;
            RomfsEntry ent;
            ent.name = n;
            ent.is_dir = e.is_dir;
            ent.size = e.size;
            auto it = at.find(n);
            if (it != at.end()) {
                bool in_extra = it->second >= out->size();
                if (!in_extra) (*out)[it->second] = ent;   // the first mod to name it wins; the dump's entry is replaced
                continue;
            }
            at[n] = out->size() + extra.size();
            extra.push_back(ent);
        }
    }
    std::sort(extra.begin(), extra.end(), [](const RomfsEntry& a, const RomfsEntry& b) { return a.name < b.name; });
    for (const RomfsEntry& e : extra) out->push_back(e);
    return any;
}

// ---------------------------------------------------------------------------------------------------------- configuration

static bool is_absolute(const std::string& p) {
    if (p.empty()) return false;
    if (p[0] == '/' || p[0] == '\\') return true;
    return p.size() > 1 && p[1] == ':';
}

void add_configured_mods(GameFiles* gf, const Folders& folders, const ModsConfig& cfg) {
    if (!cfg.enabled) return;
    SDL_PathInfo info;
    std::string own = folders.mods_romfs.empty() ? folders.root + "/mods/romfs" : folders.mods_romfs;
    if (SDL_GetPathInfo(own.c_str(), &info) && info.type == SDL_PATHTYPE_DIRECTORY) {   // absent is normal here; resolve_folders makes it
        std::string why;
        if (!gf->add_mod_folder(own, &why)) gf->log_once("mods folder: " + why);
    }
    for (const std::string& f : cfg.folders) {
        std::string p = is_absolute(f) ? f : folders.root + "/" + f;
        std::string why;
        if (!gf->add_mod_folder(p, &why)) gf->log_once("[mods] folders: " + why + "; skipped");
    }
}

}  // namespace albw_fs
