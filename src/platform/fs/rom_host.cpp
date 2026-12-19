// The RomFS on a PC (rom_host.h).
#include "rom_host.h"

#include <map>
#include <set>

#include "romfs.h"

namespace albw_fs {

namespace {

constexpr uint32_t kNoArchive = 0xC8804465;   // the SDK's answer for a name no archive is mounted under
constexpr uint32_t kFirstHandle = 0x100, kHandleStep = 0x10;

// The archive's path from "rom:/<path>" (UTF-16 to UTF-8); false when the name before the ':' is not "rom".
bool romPath(const char16_t* path, std::string* out) {
    std::u16string text;
    for (const char16_t* p = path; *p; ++p)
        text.push_back(*p);
    const std::u16string::size_type colon = text.find(u':');
    if (colon == std::u16string::npos || text.compare(0, colon, u"rom") != 0)
        return false;
    out->clear();
    for (std::u16string::size_type i = colon + 1; i < text.size(); ++i) {
        uint32_t c = text[i];
        if (c >= 0xD800 && c < 0xDC00 && i + 1 < text.size() && text[i + 1] >= 0xDC00 && text[i + 1] < 0xE000)
            c = 0x10000 + ((c - 0xD800) << 10) + (text[++i] - 0xDC00);
        if (c < 0x80) {
            out->push_back(char(c));
        } else if (c < 0x800) {
            out->push_back(char(0xC0 | c >> 6));
            out->push_back(char(0x80 | (c & 0x3F)));
        } else if (c < 0x10000) {
            out->push_back(char(0xE0 | c >> 12));
            out->push_back(char(0x80 | (c >> 6 & 0x3F)));
            out->push_back(char(0x80 | (c & 0x3F)));
        } else {
            out->push_back(char(0xF0 | c >> 18));
            out->push_back(char(0x80 | (c >> 12 & 0x3F)));
            out->push_back(char(0x80 | (c >> 6 & 0x3F)));
            out->push_back(char(0x80 | (c & 0x3F)));
        }
    }
    return true;
}

}  // namespace

struct RomHost::Impl {
    RomFs fs;
    std::map<uint32_t, std::unique_ptr<RomFile>> files;
    std::set<uint32_t> directories;
    uint32_t next = kFirstHandle;

    uint32_t take() {
        const uint32_t h = next;
        next += kHandleStep;
        return h;
    }
};

RomHost::RomHost() : impl_(new Impl) {}
RomHost::~RomHost() {}

bool RomHost::open(const std::string& dump, std::string* why) {
    if (impl_->fs.open(dump))
        return true;
    if (why)
        *why = impl_->fs.error();
    return false;
}

uint32_t RomHost::openDirectory(uint32_t* handle, const char16_t* path) {
    std::string p;
    if (!romPath(path, &p))
        return kNoArchive;
    if (impl_->fs.is_dir(p)) {
        *handle = impl_->take();
        impl_->directories.insert(*handle);
        return 0;
    }
    return impl_->fs.is_file(p) ? albw::rom_result::kWrongKind : albw::rom_result::kNotFound;
}

void RomHost::closeDirectory(uint32_t handle) {
    if (handle)
        impl_->directories.erase(handle);
}

uint32_t RomHost::openFile(uint32_t* handle, const char16_t* path, uint32_t mode) {
    std::string p;
    if (!romPath(path, &p))
        return kNoArchive;
    if (mode & ~1u)
        return albw::rom_result::kReadOnly;
    std::unique_ptr<RomFile> file = impl_->fs.open_file(p);
    if (!file)
        return impl_->fs.is_dir(p) ? albw::rom_result::kWrongKind : albw::rom_result::kNotFound;
    *handle = impl_->take();
    impl_->files[*handle] = std::move(file);
    return 0;
}

uint32_t RomHost::read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) {
    if (size == 0) {
        *done = 0;
        return 0;
    }
    auto it = impl_->files.find(file->handle & ~1u);
    if (it == impl_->files.end() || !data)
        return albw::rom_result::kNoFile;
    const size_t got = file->position < 0 ? 0 : it->second->read_at(uint64_t(file->position), data, size);
    file->position += int64_t(got);
    *done = int32_t(got);
    return 0;
}

uint32_t RomHost::getSize(uint32_t handle, int64_t* size) {
    auto it = impl_->files.find(handle);
    if (it == impl_->files.end())
        return albw::rom_result::kNoFile;
    *size = int64_t(it->second->size());
    return 0;
}

uint32_t RomHost::flush(albw::FsFile* file) {
    file->handle &= ~1u;
    return impl_->files.count(file->handle) ? 0 : albw::rom_result::kNoFile;
}

void RomHost::close(uint32_t handle) { impl_->files.erase(handle); }

size_t RomHost::openFiles() const { return impl_->files.size(); }
size_t RomHost::openDirectories() const { return impl_->directories.size(); }

}  // namespace albw_fs
