#include "game_save_fs.h"

#include <cstring>

namespace albw_fs {

using namespace albw::fs_result;

uint32_t fs_result_of(SaveStatus s) {
    switch (s) {
    case SaveStatus::Ok: return 0;
    case SaveStatus::NotFound: case SaveStatus::Corrupt: case SaveStatus::BadName: return kNotFound;
    case SaveStatus::Exists: return kAlreadyExists;
    case SaveStatus::NoSpace: return kNotEnoughSpace;
    default: return kMediaError;
    }
}

namespace {

std::string narrow(const char16_t* path) {
    std::string out;
    for (const char16_t* p = path; *p; ++p)
        out.push_back(*p < 0x80 ? char(*p) : '?');   // the game's paths are ASCII; anything else is not a plain name
    return out;
}

}  // namespace

std::string GameSaveFs::nameOf(const std::string& path) const {
    if (mounted_.empty() || path.compare(0, mounted_.size(), mounted_) != 0 || path.size() <= mounted_.size() + 1 ||
        path[mounted_.size()] != '/')
        return std::string();
    std::string name = path.substr(mounted_.size() + 1);
    return name.find('/') == std::string::npos && name.find('?') == std::string::npos ? name : std::string();
}

bool GameSaveFs::exists(const std::string& name) const {
    auto it = staged_.find(name);
    return it != staged_.end() ? it->second : store_.exists(name);
}

GameSaveFs::Open* GameSaveFs::find(uint32_t handle) {
    auto it = open_.find(handle & ~1u);
    return it == open_.end() ? nullptr : &it->second;
}

bool GameSaveFs::openStore() {
    if (store_.is_open())
        return true;
    if (store_.open(dir_) != SaveStatus::Ok)
        return false;
    store_.set_validator(game_save_file_ok);
    store_.set_same(game_save_files_same);
    return true;
}

uint32_t GameSaveFs::mount(const char* name) {
    if (!openStore())
        return kMediaError;
    mounted_ = name;
    return 0;
}

void GameSaveFs::unmount(const char*) { mounted_.clear(); }

uint32_t GameSaveFs::describe(uint32_t* files, uint32_t* directories, bool* duplicate) {
    *files = 4;
    *directories = 1;
    *duplicate = true;
    return 0;
}

// The files a format leaves the archive without; the store's commit keeps each one, and its backup, first (keep_old).
uint32_t GameSaveFs::format(uint32_t, uint32_t, bool) {
    if (!openStore())
        return kMediaError;
    store_.rollback();
    staged_.clear();
    for (const char* name : {"SaveCommon.bin", "Save_0.bin", "Save_1.bin", "Save_2.bin"}) {
        const SaveStatus st = store_.remove(name);
        if (st != SaveStatus::Ok && st != SaveStatus::NotFound) {
            store_.rollback();
            return kMediaError;
        }
    }
    return store_.commit() == SaveStatus::Ok ? 0 : kMediaError;
}

uint32_t GameSaveFs::commit(const char*) {
    const SaveStatus st = store_.commit();
    staged_.clear();   // made or rolled back: either way the store's own state is the truth now
    return st == SaveStatus::Ok ? 0 : kMediaError;
}

uint32_t GameSaveFs::openName(uint32_t* handle, const std::string& name, uint32_t mode) {
    if (name.empty())
        return kNotFound;
    Open o;
    o.name = name;
    if (mode & 1) {
        SaveReadResult r;
        const SaveStatus st = store_.read(name, &r);
        if (st != SaveStatus::Ok)
            return fs_result_of(st);
        o.reading = true;
        o.data = std::move(r.data);
        o.size = o.data.size();
    } else {
        if (!exists(name)) {
            if (!(mode & 4))
                return kNotFound;
            const SaveStatus st = store_.create(name, 0);
            if (st != SaveStatus::Ok)
                return fs_result_of(st);
            staged_[name] = true;
        } else if (!staged_.count(name)) {
            SaveReadResult r;   // the size only, for a seek from the end
            if (store_.read(name, &r) == SaveStatus::Ok)
                o.size = r.data.size();
        }
    }
    const uint32_t h = next_;
    next_ += 0x10;
    if (next_ == 0)
        next_ = 0x10;
    open_[h] = std::move(o);
    *handle = h;
    return 0;
}

uint32_t GameSaveFs::openStream(albw::FsFile* file, const char* path, bool create) {
    file->handle = 0;
    file->position = 0;
    file->size = 0;
    return openName(&file->handle, nameOf(path), 2 | (create ? 4 : 0));
}

uint32_t GameSaveFs::openFile(uint32_t* handle, const char16_t* path, uint32_t mode) {
    return openName(handle, nameOf(narrow(path)), mode);
}

uint32_t GameSaveFs::createFile(const char16_t* path, int64_t size) {
    const std::string name = nameOf(narrow(path));
    if (name.empty() || size < 0)
        return kNotFound;
    if (exists(name))
        return kAlreadyExists;
    const SaveStatus st = store_.create(name, uint64_t(size));
    if (st == SaveStatus::Ok)
        staged_[name] = true;
    return fs_result_of(st);
}

uint32_t GameSaveFs::deleteFile(const char16_t* path) {
    const std::string name = nameOf(narrow(path));
    if (name.empty() || !exists(name))
        return kNotFound;
    const SaveStatus st = store_.remove(name);
    if (st == SaveStatus::Ok)
        staged_[name] = false;
    return fs_result_of(st);
}

uint32_t GameSaveFs::read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) {
    Open* o = find(file->handle);
    if (!o || !o->reading)
        return kMediaError;
    const uint64_t at = file->position < 0 ? o->data.size() : uint64_t(file->position);
    const uint64_t left = at < o->data.size() ? o->data.size() - at : 0;
    const uint32_t n = left < size ? uint32_t(left) : size;
    if (n)
        std::memcpy(data, o->data.data() + at, n);
    file->position += n;
    *done = int32_t(n);
    return 0;
}

uint32_t GameSaveFs::write(albw::FsFile* file, int32_t* done, const void* data, uint32_t size, bool flush) {
    Open* o = find(file->handle);
    if (!o || o->reading || file->position < 0)
        return kMediaError;
    const SaveStatus st = store_.write(o->name, uint64_t(file->position), data, size);
    if (st != SaveStatus::Ok)
        return fs_result_of(st);
    file->position += size;
    if (uint64_t(file->position) > o->size)
        o->size = uint64_t(file->position);
    *done = int32_t(size);
    if (!flush)
        file->handle |= 1;
    return 0;
}

uint32_t GameSaveFs::seek(albw::FsFile* file, int64_t offset, uint32_t whence) {
    Open* o = find(file->handle);
    if (!o)
        return kMediaError;
    const int64_t base = whence == 0 ? 0 : whence == 1 ? file->position : int64_t(o->size);
    if (whence > 2 || base + offset < 0)
        return kMediaError;
    file->position = base + offset;
    return 0;
}

uint32_t GameSaveFs::flush(albw::FsFile* file) {
    file->handle &= ~1u;
    return find(file->handle) ? 0 : kMediaError;
}

void GameSaveFs::close(uint32_t handle) { open_.erase(handle & ~1u); }

}  // namespace albw_fs
