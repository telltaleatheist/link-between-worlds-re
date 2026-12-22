// nn::fs's side as the "ctr" file device reaches it (game/sdk/rom_fs.h).
#include "game/sdk/rom_fs.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The file system when none is set: each call stops the program (noLibrary) at the SDK function it stands for.
class NoRomFileSystem final : public RomFileSystem {
public:
    uint32_t openDirectory(uint32_t*, const char16_t*) override { noLibrary(0x003C8AF8, "ROM file system"); }
    void closeDirectory(uint32_t) override { noLibrary(0x003C8AB4, "ROM file system"); }
    uint32_t openFile(uint32_t*, const char16_t*, uint32_t) override { noLibrary(0x003C8874, "ROM file system"); }
    uint32_t read(FsFile*, int32_t*, void*, uint32_t) override { noLibrary(0x003C9C94, "ROM file system"); }
    uint32_t getSize(uint32_t, int64_t*) override { noLibrary(0x003C8ACC, "ROM file system"); }
    uint32_t flush(FsFile*) override { noLibrary(0x003C8BA4, "ROM file system"); }
    void close(uint32_t) override { noLibrary(0x003C8BD8, "ROM file system"); }
};

NoRomFileSystem gNoRomFileSystem;
RomFileSystem* gRomFileSystem = &gNoRomFileSystem;

}  // namespace

RomFileSystem& romFileSystem() { return *gRomFileSystem; }

void setRomFileSystem(RomFileSystem* fs) { gRomFileSystem = fs ? fs : &gNoRomFileSystem; }

// 0x0056137C
uint32_t romStreamSize(FsFile& file, int64_t* size) {
    int64_t got = 0;
    const uint32_t result = romFileSystem().getSize(file.handle & ~1u, &got);
    if (fs_result::failed(result)) {
        file.size = 0;
        return result;
    }
    file.size = got;
    *size = got;
    return result;
}

// 0x003C7AB0's work on the stream's file
void romStreamFinalize(FsFile& file, uint32_t at) {
    if ((file.handle & ~1u) == 0)
        return;
    if (file.handle & 1)
        originalFaults(at, "a file closed with a write not flushed: the original panics");
    romFileSystem().close(file.handle & ~1u);
    file.handle = 0;
}

}  // namespace albw
