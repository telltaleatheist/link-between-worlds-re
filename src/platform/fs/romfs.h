// The game's own files, read straight from the player's decrypted dump: a RomFS reader with no extraction. It opens a
// decrypted cartridge image (.3ds / .cci), a decrypted .cia or a bare .cxi, finds the main NCCH's RomFS, reads its level-3
// directory and file tables into a path index, and serves the files by path. Reads go to the dump, which stays open; no
// game file is ever copied to disk. The setup kit has already checked the dump's hashes at install, so none are checked
// per read. Not called by the game yet. docs/romfs.md has the layout and the checks.
//
// Every number in the dump is treated as hostile: offsets and sizes are range-checked with wrap-safe 64-bit arithmetic,
// chains are followed once per entry (a loop is an error), names must be valid UTF-16 without NUL, '/' or control
// characters and may not be "." or "..". A bad dump gives a message in error(), never a crash. Paths are UTF-8.
#pragma once
#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace albw_fs {

class RomfsSource;   // the open dump, shared by the RomFs and every file handle

// One open file inside the RomFS: a size, a position, and reads that go straight to the dump.
class RomFile {
public:
    RomFile(std::shared_ptr<RomfsSource> src, uint64_t abs_offset, uint64_t size) : src_(std::move(src)), abs_(abs_offset), size_(size) {}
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
    uint64_t abs_, size_, pos_ = 0;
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

    uint64_t file_count() const { return files_; }
    uint64_t dir_count() const { return dirs_; }       // the root included
    uint64_t total_size() const { return total_; }     // the sum of the file sizes
    // Calls fn(path, size) for every file, with its full path ("/dir/name").
    template <class F> void for_each_file(F fn) const {
        for (const auto& kv : paths_) if (!kv.second.is_dir) fn(kv.first, kv.second.size);
    }

    // Bytes of the RomFS's level 3 (the data the console's SDK reads: its header, tables and file data), `offset` from the
    // start of level 3. Returns the count read (0 outside it).
    size_t read_level3(uint64_t offset, void* buf, size_t n) const;
    uint64_t level3_size() const { return l3_size_; }

private:
    struct Node {
        bool is_dir = false;
        uint64_t data_off = 0, size = 0;     // files: offset in the file-data area, size
        std::vector<uint32_t> children;      // dirs: indexes into nodes_
        std::string name;
    };
    std::shared_ptr<RomfsSource> src_;
    bool open_ = false;
    std::vector<Node> nodes_;
    struct PathInfo { bool is_dir; uint64_t size; uint32_t node; };
    std::unordered_map<std::string, PathInfo> paths_;
    uint64_t l3_abs_ = 0, l3_size_ = 0, data_off_ = 0, files_ = 0, dirs_ = 0, total_ = 0;
    std::string error_;
    bool fail(const std::string& why);
    const PathInfo* find(const std::string& path) const;
};

// A file of the main NCCH's ExeFS ("\.code"), read from the dump at `path` into memory, as stored (still compressed when `*compressed` comes back true:
// the exheader's flag). Nothing is decrypted: an image whose NCCH is not marked NoCrypto is refused with `*encrypted` set. `*program_id` is the NCCH's
// title id. False with *why in plain words otherwise. docs/code-bin.md.
bool read_exefs_file(const std::string& path, const std::string& name, std::vector<uint8_t>* out, bool* compressed, bool* encrypted, uint64_t* program_id,
                     std::string* why);

}  // namespace albw_fs
