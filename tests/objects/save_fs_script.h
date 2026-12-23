// The tests' own save archive on our side: the twin of tests/objects/save_fs_script.py (which documents the log and
// the rules), answering the Save thread's file calls (src/game/sdk/save_fs.h) as the original's side is answered.
#ifndef ALBW_TESTS_OBJECTS_SAVE_FS_SCRIPT_H
#define ALBW_TESTS_OBJECTS_SAVE_FS_SCRIPT_H

#include <cstdint>
#include <cstdio>
#include <deque>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "game/sdk/cec.h"
#include "game/sdk/save_fs.h"

namespace objtest {

class ScriptFs final : public albw::SaveFileSystem {
public:
    static constexpr uint32_t kNotFound = 0xC8804478, kExists = 0xC82044BE, kMedia = 0xC8A044F0;

    std::vector<std::string>* calls = nullptr;
    std::map<std::string, std::vector<uint8_t>> files;
    std::map<char, std::deque<uint32_t>> queue;
    uint32_t info[3] = {4, 1, 1};   // what the archive says it was formatted with: files, directories, duplicate data

    // The 32-bit FNV-1a sum of the bytes (byte_sum in save_fs_script.py, which says why not a CRC-32).
    static uint32_t byteSum(const uint8_t* d, size_t n) {
        uint32_t h = 0x811C9DC5u;
        for (size_t i = 0; i < n; ++i)
            h = (h ^ d[i]) * 0x01000193u;
        return h;
    }

    // 'bfs', 'bfinfo', 'bfpoke', 'bfcrc', 'bftrunc' and 'bfdel' (save_fs_script.py)
    void op(const std::string& kind, std::stringstream& words) {
        std::string path;
        if (kind == "bfs") {
            std::string tag;
            words >> tag;
            uint32_t code;
            while (words >> std::hex >> code)
                queue[tag[0]].push_back(code);
            return;
        }
        if (kind == "bfinfo") {
            for (uint32_t& v : info)
                words >> std::hex >> v;
            return;
        }
        words >> path;
        if (kind == "bfdel") {
            files.erase(path);
            return;
        }
        std::vector<uint8_t>& f = files[path];
        uint32_t at = 0, n = 0;
        words >> std::hex >> at;
        if (kind == "bfpoke") {
            uint32_t v;
            for (uint32_t i = 0; words >> std::hex >> v; ++i) {
                if (at + i >= f.size())
                    f.resize(at + i + 1);
                f[at + i] = uint8_t(v);
            }
        } else if (kind == "bfcrc") {
            words >> std::hex >> n;
            if (at + n + 4 > f.size())
                f.resize(at + n + 4);
            const uint32_t c = crc(f.data() + at, n);
            for (int i = 0; i < 4; ++i)
                f[at + n + i] = uint8_t(c >> (8 * i));
        } else if (kind == "bftrunc") {
            if (at < f.size())
                f.resize(at);
        }
    }

    uint32_t mount(const char* name) override {
        log("fm:" + std::string(name));
        return take('m');
    }
    void unmount(const char* name) override { log("fu:" + std::string(name)); }
    uint32_t format(uint32_t files_, uint32_t directories, bool duplicate) override {
        log("ff:" + hex(files_) + "," + hex(directories) + "," + hex(duplicate));
        return take('f');
    }
    uint32_t describe(uint32_t* files_, uint32_t* directories, bool* duplicate) override {
        log("fi:");
        const uint32_t code = take('i');
        if (!(code >> 31)) {
            *files_ = info[0];
            *directories = info[1];
            *duplicate = info[2] != 0;
        }
        return code;
    }
    uint32_t commit(const char* name) override {
        log("fc:" + std::string(name));
        return take('c');
    }
    uint32_t openStream(albw::FsFile* file, const char* path, bool create) override {
        log("fo:" + std::string(path) + "," + hex(create));
        file->handle = 0;
        return open(&file->handle, path, create, 'o');
    }
    uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) override {
        const std::string p = narrow(path);
        log("fp:" + p + "," + hex(mode));
        return open(handle, p, (mode & 4) != 0, 'p');
    }
    uint32_t createFile(const char16_t* path, int64_t size) override {
        const std::string p = narrow(path);
        log("fn:" + p + "," + hex64(uint64_t(size)));
        const uint32_t code = take('n');
        if (code >> 31)
            return code;
        if (files.count(p))
            return kExists;
        files[p].assign(size_t(size), 0);
        return code;
    }
    uint32_t deleteFile(const char16_t* path) override {
        const std::string p = narrow(path);
        log("fd:" + p);
        const uint32_t code = take('d');
        if (code >> 31)
            return code;
        if (!files.erase(p))
            return kNotFound;
        return code;
    }
    uint32_t read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) override {
        log("fr:" + hex(file->handle & ~1u) + "," + hex(size));
        const uint32_t code = take('r');
        if (code >> 31)
            return code;
        auto o = open_.find(file->handle & ~1u);
        if (o == open_.end())
            return kMedia;
        std::vector<uint8_t>& f = files[o->second.path];
        uint32_t n = 0;
        while (n < size && o->second.at + n < f.size()) {
            static_cast<uint8_t*>(data)[n] = f[o->second.at + n];
            ++n;
        }
        o->second.at += n;
        *done = int32_t(n);
        return code;
    }
    uint32_t write(albw::FsFile* file, int32_t* done, const void* data, uint32_t size, bool flush_) override {
        const uint8_t* d = static_cast<const uint8_t*>(data);
        log("fw:" + hex(file->handle & ~1u) + "," + hex(size) + "," + hex(flush_) + "," + hex8(byteSum(d, size)));
        const uint32_t code = take('w');
        if (code >> 31)
            return code;
        auto o = open_.find(file->handle & ~1u);
        if (o == open_.end())
            return kMedia;
        std::vector<uint8_t>& f = files[o->second.path];
        if (o->second.at + size > f.size())
            f.resize(size_t(o->second.at + size));
        for (uint32_t i = 0; i < size; ++i)
            f[size_t(o->second.at + i)] = d[i];
        o->second.at += size;
        *done = int32_t(size);
        if (!flush_)
            file->handle |= 1;
        return code;
    }
    uint32_t seek(albw::FsFile* file, int64_t offset, uint32_t whence) override {
        log("fs:" + hex(file->handle & ~1u) + "," + hex64(uint64_t(offset)) + "," + hex(whence));
        const uint32_t code = take('s');
        if (code >> 31)
            return code;
        auto o = open_.find(file->handle & ~1u);
        if (o == open_.end())
            return kMedia;
        const uint64_t base = whence == 0 ? 0 : whence == 1 ? o->second.at : files[o->second.path].size();
        o->second.at = base + uint64_t(offset);
        return code;
    }
    uint32_t flush(albw::FsFile* file) override {
        log("fl:" + hex(file->handle & ~1u));
        file->handle &= ~1u;   // first, whatever the flush gives (0x003C8BA4)
        return take('l');
    }
    void close(uint32_t handle) override {
        log("fx:" + hex(handle));
        open_.erase(handle & ~1u);
    }
    void checkReady() override { log("fy:"); }

private:
    struct Open {
        std::string path;
        uint64_t at = 0;
    };
    std::map<uint32_t, Open> open_;
    uint32_t next_ = 0x10;

    static std::string hex(uint32_t v) {
        char b[16];
        std::snprintf(b, sizeof b, "%x", static_cast<unsigned>(v));
        return b;
    }
    static std::string hex64(uint64_t v) {
        char b[24];
        std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
        return b;
    }
    static std::string hex8(uint32_t v) {
        char b[16];
        std::snprintf(b, sizeof b, "%08x", static_cast<unsigned>(v));
        return b;
    }
    static std::string narrow(const char16_t* p) {
        std::string out;
        for (; *p && out.size() < 0x200; ++p)
            out.push_back(*p < 0x80 ? char(*p) : '?');
        return out;
    }
    static uint32_t crc(const uint8_t* d, uint32_t n) {   // zlib's CRC-32, as binascii.crc32
        uint32_t c = 0xFFFFFFFFu;
        for (uint32_t i = 0; i < n; ++i) {
            c ^= d[i];
            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        }
        return ~c;
    }
    void log(const std::string& line) { calls->push_back(line); }
    uint32_t take(char tag) {
        auto q = queue.find(tag);
        if (q == queue.end() || q->second.empty())
            return 0;
        const uint32_t code = q->second.front();
        q->second.pop_front();
        return code;
    }
    uint32_t open(uint32_t* handle, const std::string& path, bool create, char tag) {
        const uint32_t code = take(tag);
        if (code >> 31)
            return code;
        if (!files.count(path)) {
            if (!create)
                return kNotFound;
            files[path];
        }
        const uint32_t h = next_;
        next_ += 0x10;
        open_[h] = Open{path, 0};
        *handle = h | take('b');
        return code;
    }
};

// The StreetPass service's calls (src/game/sdk/cec.h), answered as save_fs_script.py answers the original's. The results
// queued with 'bfs O' (the open) and 'bfs D' (the delete) are given back; 'bfs C' is how many messages an open box has
// waiting to be sent.
class ScriptCec final : public albw::CecService {
public:
    explicit ScriptCec(ScriptFs* fs) : fs_(fs) {}

    void start() override { log("cs:"); }
    void restart() override { log("cr:"); }
    uint32_t open(uint32_t box, uint32_t key, uint32_t* sent) override {
        char line[40];
        std::snprintf(line, sizeof line, "co:%x,%x", unsigned(box), unsigned(key));
        log(line);
        const uint32_t code = take('O');
        if (!(code >> 31))
            *sent = take('C');
        return code;
    }
    uint32_t deleteBox() override {
        log("cd:");
        return take('D');
    }
    void close() override { log("cc:"); }
    void finalize() override { log("ce:"); }

private:
    void log(const std::string& line) { fs_->calls->push_back(line); }
    uint32_t take(char tag) {
        auto q = fs_->queue.find(tag);
        if (q == fs_->queue.end() || q->second.empty())
            return 0;
        const uint32_t code = q->second.front();
        q->second.pop_front();
        return code;
    }
    ScriptFs* fs_;
};

}  // namespace objtest

#endif
