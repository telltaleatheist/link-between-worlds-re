// nn::fs as the game's saves reach it: the calls the Save thread's states make (src/game/app/save_thread.cpp)
// and the first scene's look at the archive (src/game/app/save_data.cpp), 0x003C7AB0 to 0x003C9DCC. Nintendo's file system is not ported: the platform layer answers these
// calls (src/platform/fs/game_save_fs.cpp over the save store; FIX (A), docs/fixes.md), giving back the same result
// codes the states branch on (docs/saves.md).
#ifndef ALBW_GAME_SDK_SAVE_FS_H
#define ALBW_GAME_SDK_SAVE_FS_H

#include <cstdint>
#include <string>

namespace albw {

// The SDK's file object, the part of a stream after its vtable (a stream's +0x04): the game reads its handle word,
// whose bit 0 says a write was not flushed yet. The handle's other bits are the file system's.
struct FsFile {
    uint32_t handle = 0;     // +0x00
    int64_t position = 0;    // +0x04
    int64_t size = 0;        // +0x0C: the size last asked for (0x003C8ACC), when the end was sought from
};

// Result codes (nn::Result) as the states read them: negative is a failure; module (bits 10 to 17) 0x11 is the file
// system's; the description (bits 0 to 9) is checked against these ranges.
namespace fs_result {
constexpr uint32_t kModuleFs = 0x11;
inline uint32_t module(uint32_t r) { return (r >> 10) & 0xFF; }
inline uint32_t description(uint32_t r) { return r & 0x3FF; }
inline bool failed(uint32_t r) { return static_cast<int32_t>(r) < 0; }
// Codes the platform gives back, each in the range the states check (docs/saves.md).
constexpr uint32_t kNotFound = 0xC8804478;          // description 120, in 0x64..0xB3
constexpr uint32_t kAlreadyExists = 0xC82044BE;     // 190, in 0xB4..0xC7
constexpr uint32_t kNotEnoughSpace = 0xC86044CD;    // 205, in 0xC8..0xDB (no state checks it)
constexpr uint32_t kMediaError = 0xC8A044F0;        // 240, in 0xE6..0x153: fatal at the mount
constexpr uint32_t kNotFormatted = 0xC8A04554;      // 340, in 0x154..0x167
constexpr uint32_t kBadFormat = 0xC8A0456E;         // 366, in 0x168..0x185
constexpr uint32_t kVerificationFailed = 0xC8A04587;   // 391, in 0x186..0x18F
}  // namespace fs_result

class SaveFileSystem {
public:
    // 0x003C7BAC: the game's save data mounted under `name` (the archive 4).
    virtual uint32_t mount(const char* name) = 0;
    // 0x003C7C84: the save data formatted: `files` files, `directories` directories, data duplicated or not.
    virtual uint32_t format(uint32_t files, uint32_t directories, bool duplicate) = 0;
    // 0x003C7DEC (through 0x003C97F4): what the save data was formatted with, into the three on success, else nothing. The
    // game formats the save data, wiping every save, after a failure or any answer but 4 files, 1 directory and
    // duplicate data (0x004C36DC).
    virtual uint32_t describe(uint32_t* files, uint32_t* directories, bool* duplicate) = 0;
    // 0x00102130: the save data mounted as `name` let go of, so that it can be formatted. Files still open are the caller's own.
    virtual void unmount(const char* name) = 0;
    // 0x003C7C28: what was written to the save data mounted as `name` made the save (the archive's commit).
    virtual uint32_t commit(const char* name) = 0;
    // 0x003C7D28: a file stream's file set to nothing, then the file at `path` (UTF-8) opened for writing, made when
    // missing if `create`.
    virtual uint32_t openStream(FsFile* file, const char* path, bool create) = 0;
    // 0x003C8874: the file at `path` (UTF-16, ended by 0) opened with `mode` (1 read, 2 write, 4 create); its handle
    // into `handle` on success, untouched otherwise.
    virtual uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) = 0;
    // 0x003C89CC: a file of `size` bytes made at `path` (UTF-16).
    virtual uint32_t createFile(const char16_t* path, int64_t size) = 0;
    // 0x003C8A48: the file at `path` (UTF-16) deleted.
    virtual uint32_t deleteFile(const char16_t* path) = 0;
    // 0x003C9C94: up to `size` bytes read at the file's position into `data`; the count into `done` on success.
    virtual uint32_t read(FsFile* file, int32_t* done, void* data, uint32_t size) = 0;
    // 0x003C9DCC: `size` bytes written at the file's position, flushed when `flush` (else bit 0 of the handle is
    // set); the count into `done` on success.
    virtual uint32_t write(FsFile* file, int32_t* done, const void* data, uint32_t size, bool flush) = 0;
    // 0x003C9D1C: the position set from `offset`: 0 from the start, 1 from the position, 2 from the end.
    virtual uint32_t seek(FsFile* file, int64_t offset, uint32_t whence) = 0;
    // 0x003C8BA4: bit 0 of the handle cleared, the file flushed.
    virtual uint32_t flush(FsFile* file) = 0;
    // 0x003C8BD8: the file closed (the handle without bit 0).
    virtual void close(uint32_t handle) = 0;
    // 0x003C9BCC: the SDK's check that the file system was started (a panic, 0x0010C1B8, when it was not). The platform's always is;
    // with none set the call stops the program.
    virtual void checkReady() = 0;

protected:
    ~SaveFileSystem() = default;
};

// The file system the game's code reaches, set by the platform layer (or a test). With none set, a call stops the
// program as not ported at the SDK function it stands for.
SaveFileSystem& saveFileSystem();
void setSaveFileSystem(SaveFileSystem* fs);

// The path as the states convert it inline before an open, create or delete (the C library's mbrtowc, 0x001007A2,
// over each byte): the paths they build are ASCII, so each byte becomes one unit.
std::u16string fsPath16(const char* path);

}  // namespace albw

#endif
