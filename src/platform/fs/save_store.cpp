#include "save_store.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#else
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include "../ctr/le_bytes.h"
#endif

namespace albw_fs {

const char* save_status_text(SaveStatus s) {
    switch (s) {
    case SaveStatus::Ok: return "ok";
    case SaveStatus::NotFound: return "not found";
    case SaveStatus::Exists: return "already exists";
    case SaveStatus::BadName: return "not a plain file name";
    case SaveStatus::ReadOnly: return "the folder or file refuses writes";
    case SaveStatus::NoSpace: return "the disk is full";
    case SaveStatus::IoError: return "a file system error";
    case SaveStatus::Corrupt: return "the file failed its check and was set aside";
    case SaveStatus::Crashed: return "stopped";
    case SaveStatus::NotOpen: return "the store is not open";
    }
    return "?";
}

uint32_t save_crc32(const uint8_t* d, size_t n) {
    static uint32_t table[256];
    static bool made = false;
    if (!made) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        made = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) c = table[(c ^ d[i]) & 0xFF] ^ (c >> 8);
    return ~c;
}

using albw_ctr::le32;

bool game_save_file_ok(const std::string& name, const uint8_t* d, size_t n) {
    if (name == "SaveCommon.bin") return n == 0x200 && save_crc32(d, 0x1FC) == le32(d + 0x1FC) && le32(d) == 4;
    if (name.size() == 10 && !name.compare(0, 5, "Save_") && !name.compare(6, 4, ".bin") && name[5] >= '0' && name[5] <= '2')
        return n == 0x1604 && save_crc32(d, 0xDFC) == le32(d + 0xDFC);
    return true;
}

bool game_save_files_same(const std::string& name, const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a == b) return true;
    if (a.size() != 0x1604 || b.size() != 0x1604 || !game_save_file_ok(name, a.data(), a.size()) || !game_save_file_ok(name, b.data(), b.size())) return false;
    auto alike = [&](size_t from, size_t to) { return !memcmp(a.data() + from, b.data() + from, to - from); };
    return alike(0, 0x260) && alike(0x262, 0xDFC) && alike(0xE00, 0x1600);
}

// ------------------------------------------------------------------------------------------------------- the system layer
namespace {

#ifdef _WIN32
typedef HANDLE Handle;
static const Handle kBad = INVALID_HANDLE_VALUE;
const char kSep = '\\';

std::wstring wide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
std::string narrow(const std::wstring& w) {
    if (w.empty()) return std::string();
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}
std::wstring long_path(const std::string& p) {
    std::wstring w = wide(p);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    if (w.size() >= 240 && w.compare(0, 4, L"\\\\?\\") != 0 && w.size() > 2 && w[1] == L':') w = L"\\\\?\\" + w;
    return w;
}
SaveStatus map_error(DWORD e) {
    switch (e) {
    case ERROR_ACCESS_DENIED: case ERROR_WRITE_PROTECT: case ERROR_SHARING_VIOLATION: case ERROR_LOCK_VIOLATION: return SaveStatus::ReadOnly;
    case ERROR_DISK_FULL: case ERROR_HANDLE_DISK_FULL: case ERROR_NOT_ENOUGH_QUOTA: return SaveStatus::NoSpace;
    case ERROR_FILE_NOT_FOUND: case ERROR_PATH_NOT_FOUND: return SaveStatus::NotFound;
    case ERROR_FILE_EXISTS: case ERROR_ALREADY_EXISTS: return SaveStatus::Exists;
    }
    return SaveStatus::IoError;
}
SaveStatus last_error() { return map_error(GetLastError()); }

SaveStatus create_exclusive(const std::string& path, Handle* h) {
    *h = CreateFileW(long_path(path).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    return *h == kBad ? last_error() : SaveStatus::Ok;
}
SaveStatus open_read(const std::string& path, Handle* h) {
    *h = CreateFileW(long_path(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    return *h == kBad ? last_error() : SaveStatus::Ok;
}
SaveStatus write_at(Handle h, uint64_t off, const uint8_t* p, size_t n) {
    LARGE_INTEGER li;
    li.QuadPart = (LONGLONG)off;
    if (!SetFilePointerEx(h, li, nullptr, FILE_BEGIN)) return last_error();
    while (n) {
        DWORD w = 0, chunk = n > (1u << 20) ? (1u << 20) : (DWORD)n;
        if (!WriteFile(h, p, chunk, &w, nullptr) || !w) return last_error();
        p += w;
        n -= w;
    }
    return SaveStatus::Ok;
}
SaveStatus sync_handle(Handle h) { return FlushFileBuffers(h) ? SaveStatus::Ok : last_error(); }
void close_handle(Handle h) { if (h != kBad) CloseHandle(h); }
SaveStatus read_all(const std::string& path, std::vector<uint8_t>* out) {
    Handle h;
    SaveStatus st = open_read(path, &h);
    if (st != SaveStatus::Ok) return st;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart > (1LL << 30)) { close_handle(h); return SaveStatus::IoError; }
    out->assign((size_t)sz.QuadPart, 0);
    size_t got = 0;
    while (got < out->size()) {
        DWORD r = 0;
        if (!ReadFile(h, out->data() + got, (DWORD)std::min<size_t>(out->size() - got, 1u << 20), &r, nullptr) || !r) { close_handle(h); return SaveStatus::IoError; }
        got += r;
    }
    close_handle(h);
    return SaveStatus::Ok;
}
SaveStatus rename_replace(const std::string& from, const std::string& to) {
    DWORD err = 0;
    for (int tries = 0; tries < 10; tries++) {      // a scanner or indexer may hold the target for a moment
        if (MoveFileExW(long_path(from).c_str(), long_path(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return SaveStatus::Ok;
        err = GetLastError();
        if (err != ERROR_ACCESS_DENIED && err != ERROR_SHARING_VIOLATION && err != ERROR_LOCK_VIOLATION) break;
        Sleep(20);
    }
    return map_error(err);
}
SaveStatus remove_file(const std::string& path) {
    for (int tries = 0; tries < 10; tries++) {
        if (DeleteFileW(long_path(path).c_str())) return SaveStatus::Ok;
        DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) return SaveStatus::NotFound;
        if (err != ERROR_ACCESS_DENIED && err != ERROR_SHARING_VIOLATION) return map_error(err);
        Sleep(20);
    }
    return SaveStatus::ReadOnly;
}
bool file_exists(const std::string& path) {
    DWORD a = GetFileAttributesW(long_path(path).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
SaveStatus make_dirs(const std::string& path) {
    SaveStatus refused = SaveStatus::IoError;
    std::wstring w = long_path(path);
    for (size_t i = 1; i <= w.size(); i++) {
        if (i != w.size() && w[i] != L'\\') continue;
        std::wstring part = w.substr(0, i);
        if (part.size() <= 3 && part.size() >= 2 && part[1] == L':') continue;
        if (part == L"\\\\?\\" || (part.size() < 4 && part[0] == L'\\')) continue;
        if (!CreateDirectoryW(part.c_str(), nullptr)) {
            DWORD e = GetLastError();
            if (e == ERROR_ALREADY_EXISTS) continue;
            if (e == ERROR_ACCESS_DENIED) { DWORD a = GetFileAttributesW(part.c_str()); if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY)) continue; }
            refused = map_error(e);
            if (e != ERROR_ACCESS_DENIED) return refused;
        }
    }
    DWORD a = GetFileAttributesW(w.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY) ? SaveStatus::Ok : refused;
}
SaveStatus sync_dir(const std::string&) { return SaveStatus::Ok; }      // MOVEFILE_WRITE_THROUGH did it
std::vector<std::string> list_dir(const std::string& path) {
    std::vector<std::string> out;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((long_path(path) + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) out.push_back(narrow(fd.cFileName));
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return out;
}
unsigned long process_id() { return (unsigned long)GetCurrentProcessId(); }
#else
typedef int Handle;
static const Handle kBad = -1;
const char kSep = '/';

SaveStatus map_errno(int e) {
    switch (e) {
    case EACCES: case EPERM: case EROFS: return SaveStatus::ReadOnly;
    case ENOSPC: case EDQUOT: case EFBIG: return SaveStatus::NoSpace;
    case ENOENT: case ENOTDIR: return SaveStatus::NotFound;
    case EEXIST: return SaveStatus::Exists;
    }
    return SaveStatus::IoError;
}
SaveStatus last_error() { return map_errno(errno); }

SaveStatus create_exclusive(const std::string& path, Handle* h) {
    int fd;
    do fd = open(path.c_str(), O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0644); while (fd < 0 && errno == EINTR);
    *h = fd;
    return fd < 0 ? last_error() : SaveStatus::Ok;
}
SaveStatus open_read(const std::string& path, Handle* h) {
    int fd;
    do fd = open(path.c_str(), O_RDONLY | O_CLOEXEC); while (fd < 0 && errno == EINTR);
    *h = fd;
    return fd < 0 ? last_error() : SaveStatus::Ok;
}
SaveStatus write_at(Handle h, uint64_t off, const uint8_t* p, size_t n) {
    while (n) {
        ssize_t w = pwrite(h, p, n, (off_t)off);
        if (w < 0) { if (errno == EINTR) continue; return last_error(); }
        if (!w) return SaveStatus::IoError;
        p += w;
        off += (uint64_t)w;
        n -= (size_t)w;
    }
    return SaveStatus::Ok;
}
SaveStatus sync_handle(Handle h) {
#if defined(__APPLE__)
    if (fcntl(h, F_FULLFSYNC) == 0) return SaveStatus::Ok;      // the drive's cache too
#endif
    return fsync(h) == 0 ? SaveStatus::Ok : last_error();
}
void close_handle(Handle h) { if (h != kBad) close(h); }
SaveStatus read_all(const std::string& path, std::vector<uint8_t>* out) {
    Handle h;
    SaveStatus st = open_read(path, &h);
    if (st != SaveStatus::Ok) return st;
    struct stat sb;
    if (fstat(h, &sb) != 0 || !S_ISREG(sb.st_mode) || sb.st_size > (1LL << 30)) { close_handle(h); return SaveStatus::IoError; }
    out->assign((size_t)sb.st_size, 0);
    size_t got = 0;
    while (got < out->size()) {
        ssize_t r = pread(h, out->data() + got, out->size() - got, (off_t)got);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) { close_handle(h); return SaveStatus::IoError; }
        got += (size_t)r;
    }
    close_handle(h);
    return SaveStatus::Ok;
}
SaveStatus rename_replace(const std::string& from, const std::string& to) { return rename(from.c_str(), to.c_str()) == 0 ? SaveStatus::Ok : last_error(); }
SaveStatus remove_file(const std::string& path) { return unlink(path.c_str()) == 0 ? SaveStatus::Ok : last_error(); }
bool file_exists(const std::string& path) {
    struct stat sb;
    return stat(path.c_str(), &sb) == 0 && S_ISREG(sb.st_mode);
}
SaveStatus make_dirs(const std::string& path) {
    SaveStatus refused = SaveStatus::IoError;
    for (size_t i = 1; i <= path.size(); i++) {
        if (i != path.size() && path[i] != '/') continue;
        std::string part = path.substr(0, i);
        if (mkdir(part.c_str(), 0755) != 0 && errno != EEXIST) {
            const int e = errno;
            if (e != EACCES && e != EROFS && e != EPERM) return refused == SaveStatus::ReadOnly ? refused : last_error();
            refused = map_errno(e);    // an upper folder we may not make but may use is fine
        }
    }
    struct stat sb;
    return stat(path.c_str(), &sb) == 0 && S_ISDIR(sb.st_mode) ? SaveStatus::Ok : refused;
}
SaveStatus sync_dir(const std::string& path) {
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return last_error();
    int r = fsync(fd);
    int e = errno;
    close(fd);
    if (r != 0 && (e == EINVAL || e == ENOTSUP)) return SaveStatus::Ok;     // a file system that cannot sync a folder
    return r == 0 ? SaveStatus::Ok : map_errno(e);
}
std::vector<std::string> list_dir(const std::string& path) {
    std::vector<std::string> out;
    DIR* d = opendir(path.c_str());
    if (!d) return out;
    while (dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n != "." && n != "..") out.push_back(n);
    }
    closedir(d);
    return out;
}
unsigned long process_id() { return (unsigned long)getpid(); }
#endif

std::atomic<unsigned> g_counter(0);

std::string trim_sep(std::string s) {
    while (s.size() > 1 && (s.back() == '/' || s.back() == '\\') && !(s.size() == 3 && s[1] == ':')) s.pop_back();
    return s;
}

bool plain_name(const std::string& n) {
    if (n.empty() || n.size() > 100 || n[0] == '.') return false;
    for (unsigned char c : n) {
        if (c < 0x20 || c == 0x7F) return false;
        if (c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') return false;
    }
    if (n.back() == ' ') return false;
    auto ends = [&](const char* s) { size_t l = strlen(s); return n.size() >= l && !n.compare(n.size() - l, l, s); };
    if (ends(".bak")) return false;
    for (const char* kept : {".bad", ".old"}) {
        size_t p = n.rfind(kept);
        if (p != std::string::npos && p + 4 < n.size() && n.find_first_not_of("0123456789", p + 4) == std::string::npos) return false;
    }
    return true;
}

std::string hex8(uint32_t v) { char b[16]; snprintf(b, sizeof b, "%08x", v); return b; }

const char* const kJournal = ".commit-journal";

}  // namespace

// ------------------------------------------------------------------------------------------------------------ the store
unsigned SaveStore::temp_serial() { return g_counter.load(); }

SaveStore::~SaveStore() {
    for (auto& kv : staged_) close_handle((Handle)kv.second.handle);
}

void SaveStore::note(const std::string& line) {
    log_.push_back(line);
    if (logger_) logger_(line);
}

std::string SaveStore::path_of(const std::string& name) const { return dir_ + kSep + name; }

SaveStatus SaveStore::step(const char* name, int index) {
    if (crashed_) return SaveStatus::Crashed;
    if (!hook_) return SaveStatus::Ok;
    SaveStatus s = hook_(name, index);
    if (s == SaveStatus::Crashed) crashed_ = true;
    return s;
}

SaveStatus SaveStore::open(const std::string& dir) {
    if (dir.empty()) return SaveStatus::NotOpen;
    dir_ = trim_sep(dir);
    SaveStatus st = make_dirs(dir_);
    if (st != SaveStatus::Ok) return st;
    open_ = true;
    st = recover();
    if (st != SaveStatus::Ok) open_ = false;
    return st;
}

bool SaveStore::exists(const std::string& name) const { return open_ && plain_name(name) && file_exists(path_of(name)); }

// What a crash can leave: a journal (the commit was decided: finish it) and temporary files (staged, never decided: drop them).
SaveStatus SaveStore::recover() {
    if (!open_) return SaveStatus::NotOpen;
    if (crashed_) return SaveStatus::Crashed;
    const std::string journal = path_of(kJournal);
    if (file_exists(journal)) {
        SaveStatus st = roll_forward(journal);
        if (st != SaveStatus::Ok) { pending_ = true; return st; }
    }
    pending_ = false;
    // temporaries left by a crash (or by a commit that was never decided)
    for (const std::string& n : list_dir(dir_)) {
        if (n.size() > 1 && n[0] == '.' && (n.find(".tmp") != std::string::npos || n.find(".baktmp") != std::string::npos)) {
            if (remove_file(path_of(n)) == SaveStatus::Ok) note("removed an unfinished temporary file: " + n);
        }
    }
    return SaveStatus::Ok;
}

// The journal is lines: "ALBWSAVE1", then "put<TAB>name<TAB>temp<TAB>size<TAB>crc" or "del<TAB>name", then "end<TAB>crc of everything before".
SaveStatus SaveStore::roll_forward(const std::string& journal_path) {
    std::vector<uint8_t> raw;
    SaveStatus st = read_all(journal_path, &raw);
    if (st != SaveStatus::Ok) return st;
    struct E { bool put; std::string name, temp; uint64_t size; uint32_t crc; };
    std::vector<E> entries;
    bool ok = false;
    {
        std::string text(raw.begin(), raw.end());
        size_t pos = 0;
        bool first = true;
        while (pos < text.size()) {
            size_t e = text.find('\n', pos);
            if (e == std::string::npos) break;
            std::string line = text.substr(pos, e - pos);
            if (first) { if (line != "ALBWSAVE1") break; first = false; pos = e + 1; continue; }
            std::vector<std::string> f;
            size_t a = 0;
            while (true) { size_t t = line.find('\t', a); f.push_back(line.substr(a, t == std::string::npos ? t : t - a)); if (t == std::string::npos) break; a = t + 1; }
            if (f[0] == "end" && f.size() == 2) {
                ok = e + 1 == text.size() && f[1] == hex8(save_crc32((const uint8_t*)text.data(), pos));
                break;
            }
            if (f[0] == "put" && f.size() == 5 && plain_name(f[1]) && f[2].size() > 1 && f[2][0] == '.' && f[2].find_first_of("/\\") == std::string::npos) {
                E x = {true, f[1], f[2], strtoull(f[3].c_str(), nullptr, 10), (uint32_t)strtoul(f[4].c_str(), nullptr, 16)};
                entries.push_back(x);
            } else if (f[0] == "del" && f.size() == 2 && plain_name(f[1])) {
                E x = {false, f[1], std::string(), 0, 0};
                entries.push_back(x);
            } else break;
            pos = e + 1;
        }
    }
    if (!ok) {
        // never written whole (the rename that makes a journal is atomic, so this is damage): keep it aside and do nothing
        std::string aside = std::string(journal_path) + ".bad";
        remove_file(aside);
        rename_replace(journal_path, aside);
        note("a commit journal failed its check and was set aside: .commit-journal.bad");
        return SaveStatus::Ok;
    }
    // every temporary still there must be the one the journal describes
    for (const E& e : entries) {
        if (!e.put || !file_exists(path_of(e.temp))) continue;
        std::vector<uint8_t> t;
        if (read_all(path_of(e.temp), &t) != SaveStatus::Ok || t.size() != e.size || save_crc32(t.data(), t.size()) != e.crc) {
            std::string aside = std::string(journal_path) + ".bad";
            remove_file(aside);
            rename_replace(journal_path, aside);
            note("a commit journal named a file that does not match it; the commit was left undone: " + e.name);
            return SaveStatus::Ok;
        }
    }
    int index = 0;
    for (const E& e : entries) {
        const std::string target = path_of(e.name), bak = path_of(e.name + ".bak");
        if (e.put) {
            if (!file_exists(path_of(e.temp))) { index++; continue; }       // already replaced
            if (file_exists(target)) {
                if ((st = step("commit.backup", index)) != SaveStatus::Ok) return st;
                std::vector<uint8_t> old;
                if ((st = read_all(target, &old)) != SaveStatus::Ok) return st;
                std::string tmp = dir_ + kSep + "." + e.name + ".baktmp" + std::to_string(process_id()) + "_" + std::to_string(g_counter++);
                Handle h = kBad;
                if ((st = create_exclusive(tmp, &h)) != SaveStatus::Ok) return st;
                st = write_at(h, 0, old.data(), old.size());
                if (st == SaveStatus::Ok) st = sync_handle(h);
                close_handle(h);
                if (st == SaveStatus::Ok) { SaveStatus s2 = step("commit.backup_rename", index); st = s2; }
                if (st == SaveStatus::Ok) st = rename_replace(tmp, bak);
                if (st != SaveStatus::Ok) { if (!crashed_) remove_file(tmp); return st; }
            }
            if ((st = step("commit.replace", index)) != SaveStatus::Ok) return st;
            if ((st = rename_replace(path_of(e.temp), target)) != SaveStatus::Ok) return st;
        } else if (file_exists(target)) {
            if ((st = step("commit.remove", index)) != SaveStatus::Ok) return st;
            if ((st = rename_replace(target, bak)) != SaveStatus::Ok) return st;
        }
        index++;
    }
    if ((st = step("commit.sync_dir_final", 0)) != SaveStatus::Ok) return st;
    if ((st = sync_dir(dir_)) != SaveStatus::Ok) return st;
    if ((st = step("commit.remove_journal", 0)) != SaveStatus::Ok) return st;
    if ((st = remove_file(journal_path)) != SaveStatus::Ok && st != SaveStatus::NotFound) return st;
    if ((st = step("commit.sync_dir_end", 0)) != SaveStatus::Ok) return st;
    sync_dir(dir_);
    return SaveStatus::Ok;
}

SaveStatus SaveStore::read(const std::string& name, SaveReadResult* out) {
    *out = SaveReadResult();
    if (!open_) return out->status = SaveStatus::NotOpen;
    if (crashed_) return out->status = SaveStatus::Crashed;
    if (!plain_name(name)) return out->status = SaveStatus::BadName;
    if (pending_ || file_exists(path_of(kJournal))) {
        SaveStatus st = recover();
        if (st != SaveStatus::Ok) return out->status = st;
    }
    std::vector<uint8_t> data;
    SaveStatus st = read_all(path_of(name), &data);
    if (st == SaveStatus::NotFound) {
        return out->status = SaveStatus::NotFound;      // a fresh game, or a file removed on purpose: the backup is not offered
    } else if (st != SaveStatus::Ok) {
        return out->status = st;
    } else if (!validator_ || validator_(name, data.data(), data.size())) {
        out->data = std::move(data);
        return out->status = SaveStatus::Ok;
    } else {
        // FIX (B): the game would delete and recreate every save file here (0x0025CF08); a file that fails its check is set aside
        // and the backup offered instead (docs/saves.md, docs/fixes.md)
        std::string aside;
        for (int i = 1; i < 1000; i++) {
            aside = name + ".bad" + std::to_string(i);
            if (!file_exists(path_of(aside))) break;
        }
        if (file_exists(path_of(aside))) return out->status = SaveStatus::IoError;
        SaveStatus mv = step("read.set_aside", 0);
        if (mv == SaveStatus::Ok) mv = rename_replace(path_of(name), path_of(aside));
        if (mv != SaveStatus::Ok) return out->status = mv;
        out->set_aside = aside;
        note("a save file failed its check and was set aside: " + name + " -> " + aside);
    }
    // the backup, when it passes
    std::vector<uint8_t> bak;
    if (read_all(path_of(name + ".bak"), &bak) == SaveStatus::Ok && (!validator_ || validator_(name, bak.data(), bak.size()))) {
        out->data = std::move(bak);
        out->from_backup = true;
        note("the backup of " + name + " is in use");
        // FIX (B): restoring the backup; the original has none (docs/fixes.md)
        std::string tmp = dir_ + kSep + "." + name + ".tmp" + std::to_string(process_id()) + "_" + std::to_string(g_counter++);
        Handle h = kBad;
        if (create_exclusive(tmp, &h) == SaveStatus::Ok) {
            SaveStatus w = write_at(h, 0, out->data.data(), out->data.size());
            if (w == SaveStatus::Ok) w = sync_handle(h);
            close_handle(h);
            if (w == SaveStatus::Ok && !file_exists(path_of(name))) w = rename_replace(tmp, path_of(name));
            else w = SaveStatus::IoError;
            if (w != SaveStatus::Ok) remove_file(tmp);
        }
        return out->status = SaveStatus::Ok;
    }
    if (!out->set_aside.empty()) return out->status = SaveStatus::Corrupt;
    return out->status = SaveStatus::NotFound;
}

SaveStatus SaveStore::stage(const std::string& name, Staged** out) {
    auto it = staged_.find(name);
    if (it != staged_.end() && !it->second.removed) { *out = &it->second; return SaveStatus::Ok; }
    return SaveStatus::NotFound;
}

static SaveStatus make_temp(const std::string& dir, const std::string& name, std::string* path, intptr_t* handle) {
    for (int tries = 0; tries < 50; tries++) {
        std::string p = dir + kSep + "." + name + ".tmp" + std::to_string(process_id()) + "_" + std::to_string(g_counter++);
        Handle h = kBad;
        SaveStatus st = create_exclusive(p, &h);
        if (st == SaveStatus::Ok) { *path = p; *handle = (intptr_t)h; return st; }
        if (st != SaveStatus::Exists) return st;
    }
    return SaveStatus::IoError;
}

SaveStatus SaveStore::create(const std::string& name, uint64_t size) {
    if (!open_) return SaveStatus::NotOpen;
    if (crashed_) return SaveStatus::Crashed;
    if (!plain_name(name)) return SaveStatus::BadName;
    if (pending_ && recover() != SaveStatus::Ok) return SaveStatus::IoError;
    auto it = staged_.find(name);
    if ((it != staged_.end() && !it->second.removed) || (it == staged_.end() && file_exists(path_of(name)))) return SaveStatus::Exists;
    SaveStatus st = step("stage.create_temp", 0);
    if (st != SaveStatus::Ok) return st;
    Staged s;
    std::string temp;
    intptr_t h;
    if ((st = make_temp(dir_, name, &temp, &h)) != SaveStatus::Ok) return st;
    s.temp = temp;
    s.handle = h;
    s.size = size;
    s.created = true;
    std::vector<uint8_t> zeros(size > 65536 ? 65536 : (size_t)size, 0);
    for (uint64_t off = 0; off < size && st == SaveStatus::Ok; off += zeros.size()) {
        if ((st = step("stage.write", 0)) != SaveStatus::Ok) break;
        st = write_at((Handle)h, off, zeros.data(), (size_t)std::min<uint64_t>(zeros.size(), size - off));
    }
    if (st != SaveStatus::Ok) {
        if (!crashed_) { close_handle((Handle)h); remove_file(temp); }
        else staged_[name] = s;
        return st;
    }
    if (it != staged_.end()) {          // a file removed earlier in this session and made again
        close_handle((Handle)it->second.handle);
        if (!it->second.temp.empty()) remove_file(it->second.temp);
    }
    staged_[name] = s;
    return SaveStatus::Ok;
}

SaveStatus SaveStore::write(const std::string& name, uint64_t offset, const void* data, size_t n) {
    if (!open_) return SaveStatus::NotOpen;
    if (crashed_) return SaveStatus::Crashed;
    if (!plain_name(name)) return SaveStatus::BadName;
    if (pending_ && recover() != SaveStatus::Ok) return SaveStatus::IoError;
    Staged* s = nullptr;
    if (stage(name, &s) != SaveStatus::Ok) {
        auto it = staged_.find(name);
        if (it != staged_.end() && it->second.removed) return SaveStatus::NotFound;
        // first write to a committed file: a temporary copy of it
        std::vector<uint8_t> cur;
        SaveStatus st = read_all(path_of(name), &cur);
        if (st != SaveStatus::Ok) return st;
        if ((st = step("stage.create_temp", 0)) != SaveStatus::Ok) return st;
        Staged t;
        std::string temp;
        intptr_t h;
        if ((st = make_temp(dir_, name, &temp, &h)) != SaveStatus::Ok) return st;
        if ((st = step("stage.copy", 0)) == SaveStatus::Ok) st = write_at((Handle)h, 0, cur.data(), cur.size());
        if (st != SaveStatus::Ok) {
            if (!crashed_) { close_handle((Handle)h); remove_file(temp); }
            else { t.temp = temp; t.handle = h; staged_[name] = t; }
            return st;
        }
        t.temp = temp;
        t.handle = h;
        t.size = cur.size();
        staged_[name] = t;
        s = &staged_[name];
    }
    SaveStatus st = step("stage.write", 0);
    if (st != SaveStatus::Ok) return st;
    if (n) st = write_at((Handle)s->handle, offset, (const uint8_t*)data, n);
    if (st != SaveStatus::Ok) return st;
    s->size = std::max<uint64_t>(s->size, offset + n);
    return SaveStatus::Ok;
}

SaveStatus SaveStore::remove(const std::string& name) {
    if (!open_) return SaveStatus::NotOpen;
    if (crashed_) return SaveStatus::Crashed;
    if (!plain_name(name)) return SaveStatus::BadName;
    auto it = staged_.find(name);
    const bool committed = file_exists(path_of(name));
    if (it != staged_.end() && !it->second.removed) {
        close_handle((Handle)it->second.handle);
        remove_file(it->second.temp);
        if (committed) { it->second.removed = true; it->second.handle = -1; it->second.temp.clear(); }
        else staged_.erase(it);
        return SaveStatus::Ok;
    }
    if (it != staged_.end()) return SaveStatus::NotFound;     // already removed
    if (!committed) return SaveStatus::NotFound;
    Staged s;
    s.removed = true;
    staged_[name] = s;
    return SaveStatus::Ok;
}

void SaveStore::rollback() {
    if (crashed_) return;
    for (auto& kv : staged_) {
        close_handle((Handle)kv.second.handle);
        if (!kv.second.temp.empty()) remove_file(kv.second.temp);
    }
    staged_.clear();
}

// FIX (B): the game makes a new save by deleting every file and making it again (0x0025CF08), and the one backup lasts only
// until the next save; the file and its backup are both kept first (docs/saves.md, docs/fixes.md). Nothing here is judged: a
// file that fails its check is kept as well.
SaveStatus SaveStore::keep_old(const std::string& name, int index) {
    for (const std::string& from : {name + ".bak", name}) {      // the older one first
        std::vector<uint8_t> old, have;
        SaveStatus st = read_all(path_of(from), &old);
        if (st == SaveStatus::NotFound) continue;
        if (st != SaveStatus::Ok) return st;
        std::string kept;
        bool there = false;
        for (unsigned n = 1; !there; n++) {
            kept = name + ".old" + std::to_string(n);
            if (!file_exists(path_of(kept))) break;
            there = read_all(path_of(kept), &have) == SaveStatus::Ok && (have == old || (same_ && same_(name, have, old)));
        }
        if (there) continue;
        if ((st = step("commit.keep", index)) != SaveStatus::Ok) return st;
        std::string tmp;
        intptr_t h = -1;
        if ((st = make_temp(dir_, name, &tmp, &h)) != SaveStatus::Ok) return st;
        st = write_at((Handle)h, 0, old.data(), old.size());
        if (st == SaveStatus::Ok) st = sync_handle((Handle)h);
        close_handle((Handle)h);
        if (st == SaveStatus::Ok) st = step("commit.keep_rename", index);
        if (st == SaveStatus::Ok) st = rename_replace(tmp, path_of(kept));
        if (st != SaveStatus::Ok) { if (!crashed_) remove_file(tmp); return st; }
        note("a save file is about to be deleted or made anew; kept first: " + from + " -> " + kept);
    }
    return SaveStatus::Ok;
}

SaveStatus SaveStore::commit() {
    if (!open_) return SaveStatus::NotOpen;
    if (crashed_) return SaveStatus::Crashed;
    if (pending_) { SaveStatus r = recover(); if (r != SaveStatus::Ok) return r; }
    if (staged_.empty()) return SaveStatus::Ok;
    // 1. every temporary file is on disk before anything is decided
    int index = 0;
    SaveStatus st = SaveStatus::Ok;
    std::string journal_text = "ALBWSAVE1\n";
    for (auto& kv : staged_) {
        Staged& s = kv.second;
        if (s.removed) { journal_text += "del\t" + kv.first + "\n"; index++; continue; }
        if ((st = step("commit.sync_temp", index)) != SaveStatus::Ok) break;
        if ((st = sync_handle((Handle)s.handle)) != SaveStatus::Ok) break;
        close_handle((Handle)s.handle);
        s.handle = -1;
        std::vector<uint8_t> t;
        if ((st = read_all(s.temp, &t)) != SaveStatus::Ok) break;
        journal_text += "put\t" + kv.first + "\t" + s.temp.substr(dir_.size() + 1) + "\t" + std::to_string(t.size()) + "\t" + hex8(save_crc32(t.data(), t.size())) + "\n";
        index++;
    }
    // what this commit deletes or makes anew is kept, on disk before the commit is decided
    index = 0;
    for (auto& kv : staged_) {
        if (st == SaveStatus::Ok && (kv.second.removed || kv.second.created)) st = keep_old(kv.first, index);
        index++;
    }
    std::string jtmp;
    if (st == SaveStatus::Ok && (st = step("commit.sync_dir_temps", 0)) == SaveStatus::Ok) st = sync_dir(dir_);
    // 2. the journal: the commit is decided when it is renamed into place
    if (st == SaveStatus::Ok) {
        journal_text += "end\t" + hex8(save_crc32((const uint8_t*)journal_text.data(), journal_text.size())) + "\n";
        intptr_t h = -1;
        if ((st = step("commit.journal_create", 0)) == SaveStatus::Ok) st = make_temp(dir_, "commit", &jtmp, &h);
        if (st == SaveStatus::Ok) {
            if ((st = step("commit.journal_write", 0)) == SaveStatus::Ok) st = write_at((Handle)h, 0, (const uint8_t*)journal_text.data(), journal_text.size());
            if (st == SaveStatus::Ok && (st = step("commit.journal_sync", 0)) == SaveStatus::Ok) st = sync_handle((Handle)h);
            close_handle((Handle)h);
        }
        if (st == SaveStatus::Ok && (st = step("commit.journal_rename", 0)) == SaveStatus::Ok) st = rename_replace(jtmp, path_of(kJournal));
        if (st == SaveStatus::Ok && (st = step("commit.sync_dir_journal", 0)) == SaveStatus::Ok) st = sync_dir(dir_);
    }
    if (st != SaveStatus::Ok) {
        // not decided yet (or the journal could not be made durable): the old state stands
        if (!crashed_) {
            if (!jtmp.empty()) remove_file(jtmp);
            remove_file(path_of(kJournal));      // one that did get in place would roll the commit forward later: keep faith with the status returned
            rollback();
        }
        return st;
    }
    // 3. decided: replace the files
    staged_.clear();
    st = roll_forward(path_of(kJournal));
    if (st != SaveStatus::Ok) { pending_ = !crashed_; return st; }
    return SaveStatus::Ok;
}

}  // namespace albw_fs
