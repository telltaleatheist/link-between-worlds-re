// The game's own files, read straight from the player's decrypted dump, with no extraction. The setup kit's 3DS reader (rekit::ds::Dump, the
// extern/re-setup-kit submodule) opens the cartridge image (.3ds / .cci), the .cia or the bare .cxi, decides by the hashes whether it is decrypted, and
// lists the RomFS files; this class indexes those paths (exact and case-sensitive, as on the 3DS) and serves the files by path. Reads go to the dump,
// which stays open; no game file is ever copied to disk. A directory exists when a file lies under it: the kit lists files only, so an empty directory is
// not seen. The game reaches it through rom_host.h. docs/romfs.md has the layout and the checks.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "rekit/ds_dump.h"

namespace albw_fs {

class RomfsSource;   // the open dump, shared by the RomFs and every file handle

// One open file inside the RomFS: a size, a position, and reads that go straight to the dump.
class RomFile {
public:
    RomFile(std::shared_ptr<RomfsSource> src, size_t file, uint64_t size) : src_(std::move(src)), file_(file), size_(size) {}
    uint64_t size() const { return size_; }
    uint64_t tell() const { return pos_; }
    // Moves to `pos` (0 to size, the end included); returns false and stays put past the end.
    bool seek(uint64_t pos);
    // Reads up to n bytes at the position and advances; returns the count read (0 at the end or on a read error).
    size_t read(void* buf, size_t n);
    // Reads up to n bytes at `offset` without moving the position.
    size_t read_at(uint64_t offset, void* buf, size_t n) const;

private:
    std::shared_ptr<RomfsSource> src_;
    size_t file_;   // index into the dump's file list
    uint64_t size_, pos_ = 0;
};

struct RomfsEntry {
    std::string name;     // UTF-8
    bool is_dir = false;
    uint64_t size = 0;    // files only
};

class RomFs {
public:
    RomFs();
    ~RomFs();

    // Opens the dump at `path` (UTF-8). Returns false with error() set when it is not a readable decrypted 3DS game image or
    // its RomFS is damaged; the object is then closed.
    bool open(const std::string& path);
    void close();
    bool is_open() const { return open_; }
    const std::string& error() const { return error_; }

    // Paths are exact and case-sensitive, as on the 3DS (whether the game relies on that is not checked). Components are
    // separated by '/'; a leading '/' is optional, empty components are skipped, "." and ".." are never found.
    bool exists(const std::string& path) const;
    bool is_dir(const std::string& path) const;
    bool is_file(const std::string& path) const;
    // nullptr when the path is not a file.
    std::unique_ptr<RomFile> open_file(const std::string& path) const;
    // The children of a directory, in the image's order; false when the path is not a directory.
    bool list(const std::string& path, std::vector<RomfsEntry>* out) const;

    // What the kit read from the image's headers (product, region, version, title); empty when nothing is open.
    const rekit::ds::Info& info() const;

    uint64_t file_count() const { return files_; }
    uint64_t dir_count() const { return dirs_; }       // the root included
    uint64_t total_size() const { return total_; }     // the sum of the file sizes
    // Calls fn(path, size) for every file, with its full path ("/dir/name").
    template <class F> void for_each_file(F fn) const {
        for (const auto& kv : paths_) if (!kv.second.is_dir) fn(kv.first, kv.second.size);
    }

private:
    struct Node {
        bool is_dir = false;
        uint64_t size = 0;                   // files only
        size_t file = 0;                     // files: index into the dump's file list
        std::vector<uint32_t> children;      // dirs: indexes into nodes_, in the order first met
        std::string name;
    };
    std::shared_ptr<RomfsSource> src_;
    bool open_ = false;
    std::vector<Node> nodes_;
    struct PathInfo { bool is_dir; uint64_t size; uint32_t node; };
    std::unordered_map<std::string, PathInfo> paths_;
    uint64_t files_ = 0, dirs_ = 0, total_ = 0;
    std::string error_;
    bool fail(const std::string& why);
    const PathInfo* find(const std::string& path) const;
};

}  // namespace albw_fs
