// The one file interface the game's file layer will call: a path is looked up first in the mod folders, in order, and then in
// the player's dump (RomFs). A mod file replaces the dump's file of the same path, matched exactly (letter case included, as
// the RomFS does). Listing a folder merges every source. Nothing is ever written: files are opened for reading only, and
// nothing is created in a mod folder or next to the dump. A mod path never leaves its folder: no "..", no characters that
// change a path's meaning on some system, and the file's resolved real path (links followed) must lie inside the folder's
// resolved real path. A mod file that cannot be used falls back to the dump's copy and is logged once. Paths are UTF-8.
// A path may also run into an archive: when `dir/x.szs` is a file (a mod's first, then the dump's) holding a SARC archive, plain
// or Yaz0-compressed, then `dir/x.szs/inner/name` is that archive's file `inner/name`. An archive a mod holds replaces the dump's
// whole. One level only (no archive inside an archive is read), and a file the archive keeps no name for is found by the hash of
// the name asked for but is never listed. docs/assets.md.
// docs/mods.md is the player's page; docs/romfs.md has the dump side. Not called by the game yet.
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "folders.h"
#include "mods_config.h"
#include "romfs.h"
#include "sarc.h"

struct SDL_IOStream;

namespace albw_fs {

// An open game file: from a mod (read through SDL) or from the dump. Same reads as RomFile.
class GameFile {
public:
    ~GameFile();
    uint64_t size() const;
    uint64_t tell() const;
    bool seek(uint64_t pos);                              // 0 to size; false and stays put past the end
    size_t read(void* buf, size_t n);                     // advances; the count read
    size_t read_at(uint64_t offset, void* buf, size_t n); // does not move the position
    bool from_mod() const { return io_ != nullptr; }
    bool from_archive() const { return mem_ != nullptr; }

private:
    friend class GameFiles;
    explicit GameFile(std::unique_ptr<RomFile> r) : rom_(std::move(r)) {}
    GameFile(SDL_IOStream* io, uint64_t size) : io_(io), size_(size) {}
    GameFile(std::shared_ptr<const std::vector<uint8_t>> mem, uint64_t off, uint64_t size) : mem_(std::move(mem)), mem_off_(off), size_(size) {}
    std::shared_ptr<const std::vector<uint8_t>> mem_;
    uint64_t mem_off_ = 0;
    std::unique_ptr<RomFile> rom_;
    SDL_IOStream* io_ = nullptr;
    uint64_t size_ = 0, pos_ = 0;
};

class GameFiles {
public:
    // `dump` is not owned and may be null (mods only); it must outlive this object.
    explicit GameFiles(const RomFs* dump) : dump_(dump) {}

    // Where messages go (each distinct message once). Without one they are only kept in messages().
    void set_log(std::function<void(const std::string&)> fn) { log_ = std::move(fn); }
    const std::vector<std::string>& messages() const { return messages_; }
    // Records a message once (a second identical one is dropped), and passes it to the log function.
    void log_once(const std::string& m);
    // How many archives are kept open at once (the most recently used).
    static constexpr size_t kArchiveCache = 8;

    // Adds a mod folder after the ones already added: earlier folders win. `folder` is UTF-8. Returns false and sets *why
    // when it is not a folder that can be resolved (nothing is added).
    bool add_mod_folder(const std::string& folder, std::string* why);
    size_t mod_folder_count() const { return roots_.size(); }

    // Mods first, then the dump. Paths: components split on '/', a leading '/' optional, empty components skipped.
    std::unique_ptr<GameFile> open(const std::string& path);
    bool exists(const std::string& path);
    bool is_file(const std::string& path);
    bool is_dir(const std::string& path);
    // The merged children of a folder: the dump's, in its order, then names only the mods have, sorted. A name in a mod
    // takes the mod's kind and size. False when no source has the folder.
    bool list(const std::string& path, std::vector<RomfsEntry>* out);

private:
    struct Root { std::string path, real; };
    struct Hit { bool found = false, is_dir = false; uint64_t size = 0; std::string path; };
    bool split(const std::string& path, std::vector<std::string>* comps);
    struct ArchPath { std::shared_ptr<Sarc> sarc; std::string inner; };
    bool plain_is_file(const std::vector<std::string>& comps);
    std::shared_ptr<Sarc> load_archive(const std::vector<std::string>& prefix);
    bool resolve_archive(const std::vector<std::string>& comps, ArchPath* out);
    std::vector<std::pair<std::string, std::shared_ptr<Sarc>>> archives_;   // key -> archive (null: it did not load), newest last
    Hit find_in_root(const Root& r, const std::vector<std::string>& comps, const std::string& what);
    Hit find_mod(const std::vector<std::string>& comps, const std::string& what);

    const RomFs* dump_;
    std::vector<Root> roots_;
    std::function<void(const std::string&)> log_;
    std::vector<std::string> messages_;
    std::set<std::string> logged_;
};

// Builds the mod folders for a run: the per-user mods/romfs folder first (when mods are enabled), then each folder of the
// [mods] key in order, a relative one taken from the write folder. A folder that is missing or not usable is logged and
// skipped; the per-user folder being absent is normal and silent.
void add_configured_mods(GameFiles* gf, const Folders& folders, const ModsConfig& cfg);

// The resolved real path of an existing file or folder (links followed), UTF-8. False when it cannot be resolved.
bool real_path(const std::string& path_utf8, std::string* out);

}  // namespace albw_fs
