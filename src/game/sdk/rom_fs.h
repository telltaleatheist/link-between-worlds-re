// nn::fs as sead's "ctr" file device reaches it (src/game/sead/file_device.h): the seven calls it makes into the SDK's
// file system for the RomFS, the archive mounted as "rom" (the device's drive, 0x0057E1C0, is that constant, so every
// path it builds starts "rom:/"). Nintendo's file system is not ported: the platform layer answers these calls over
// the player's dump (src/platform/fs/rom_host.h over romfs.h; FIX (A), docs/fixes.md), giving back result codes in the
// ranges the device branches on. The stream's file word (FsFile) is the save code's (save_fs.h): the same SDK class.
#ifndef ALBW_GAME_SDK_ROM_FS_H
#define ALBW_GAME_SDK_ROM_FS_H

#include <cstdint>

#include "save_fs.h"   // relative: the platform layer includes this header too

namespace albw {

// The codes the platform gives back for the RomFS, in the SDK's form (save_fs.h, fs_result). The device reads only
// whether a code failed and, after a folder's open, whether it is the file system's (module 0x11) with a description
// from 100 to 179 ("not found": the path is not there). The console's own codes for these cases are not checked; these
// are chosen inside and outside that range as the device needs them (docs/file-devices.md, "The RomFS on a PC").
namespace rom_result {
constexpr uint32_t kNotFound = fs_result::kNotFound;   // 0xC8804478, description 120: nothing at the path
constexpr uint32_t kWrongKind = 0xC92044FA;            // description 250: a file opened as a folder, or the reverse
constexpr uint32_t kReadOnly = 0xE0C046F0;             // description 752: a write mode asked of the RomFS
constexpr uint32_t kNoFile = 0xE0E046BC;               // what the SDK gives for a null file (0x003C8ACC and others)
}  // namespace rom_result

class RomFileSystem {
public:
    // 0x003C8AF8: the folder at `path` (UTF-16, "rom:/...", ended by 0) opened; its handle into `handle` on success,
    // untouched otherwise.
    virtual uint32_t openDirectory(uint32_t* handle, const char16_t* path) = 0;
    // 0x003C8AB4: an open folder closed; given 0, nothing.
    virtual void closeDirectory(uint32_t handle) = 0;
    // 0x003C8874: the file at `path` (UTF-16, "rom:/...", ended by 0) opened with `mode` (1 read, 2 write, 4 create);
    // its handle into `handle` on success, untouched otherwise.
    virtual uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) = 0;
    // 0x003C9C94: up to `size` bytes read at the file's position into `data`, the position moved on; the count into
    // `done` on success.
    virtual uint32_t read(FsFile* file, int32_t* done, void* data, uint32_t size) = 0;
    // 0x003C8ACC: the file's size into `size` on success.
    virtual uint32_t getSize(uint32_t handle, int64_t* size) = 0;
    // 0x003C8BA4: bit 0 of the handle cleared, the file flushed.
    virtual uint32_t flush(FsFile* file) = 0;
    // 0x003C8BD8: the file closed (the handle without bit 0).
    virtual void close(uint32_t handle) = 0;

protected:
    ~RomFileSystem() = default;
};

// The file system the "ctr" device reaches, set by the platform layer (or a test). With none set, a call stops the
// program as not ported at the SDK function it stands for.
RomFileSystem& romFileSystem();
void setRomFileSystem(RomFileSystem* fs);

// 0x0056137C, the stream's size: asked of the file system (0x003C8ACC) and kept in the stream (+0x0C), or 0 kept when
// that fails; the size into `size` on success only.
uint32_t romStreamSize(FsFile& file, int64_t* size);
// What 0x003C7AB0 does to the stream's file: one with a write not flushed panics (0x0010C1B8, called at `at`; FIX (A): ours
// stops with the address), then the file is closed (0x003C8BD8) and its word cleared. The RomFS takes no writes.
void romStreamFinalize(FsFile& file, uint32_t at);

}  // namespace albw

#endif
