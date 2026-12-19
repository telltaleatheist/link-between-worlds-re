// The RomFS on a PC: the seven nn::fs calls sead's "ctr" file device makes (src/game/sdk/rom_fs.h), answered over the
// player's dump (romfs.h) with nothing extracted (FIX (A), docs/fixes.md; docs/file-devices.md, "The RomFS on a PC").
//   * A path is "rom:/<path>", the archive's own path after the ':' (romfs.h's rules: exact case, '/' between parts,
//     empty parts skipped, "." and ".." never found). Another archive's name gives 0xC8804465, as the SDK's lookup of
//     an unmounted name does (0x003C8874 and the rest, through 0x006761A0).
//   * A folder opens where one is; a file where one is, for reading only: a write mode gives rom_result::kReadOnly,
//     the other kind rom_result::kWrongKind, nothing rom_result::kNotFound.
//   * A read gives what is left at the position, up to the size asked (0 at the end), and moves the position on; a
//     flush has nothing to do and succeeds. Handles are 0x100, 0x110, ... in the order opened, bit 0 always clear.
// Only C++14 here: the game's tests build against it (the kit's headers stay in rom_host.cpp).
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "../../game/sdk/rom_fs.h"

namespace albw_fs {

class RomHost final : public albw::RomFileSystem {
public:
    RomHost();
    ~RomHost();
    // The dump's RomFS opened; false with `why` when it cannot be.
    bool open(const std::string& dump, std::string* why);

    uint32_t openDirectory(uint32_t* handle, const char16_t* path) override;
    void closeDirectory(uint32_t handle) override;
    uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) override;
    uint32_t read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) override;
    uint32_t getSize(uint32_t handle, int64_t* size) override;
    uint32_t flush(albw::FsFile* file) override;
    void close(uint32_t handle) override;

    size_t openFiles() const;
    size_t openDirectories() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace albw_fs
