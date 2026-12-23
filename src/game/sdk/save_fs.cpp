// nn::fs's side as the Save thread reaches it (game/sdk/save_fs.h).
#include "game/sdk/save_fs.h"

#include "game/common/not_ported.h"

namespace albw {

namespace {

// The file system when none is set: each call stops the program (noLibrary) at the SDK function it stands for.
class NoFileSystem final : public SaveFileSystem {
public:
    uint32_t mount(const char*) override { noLibrary(0x003C7BAC, "save file system"); }
    uint32_t format(uint32_t, uint32_t, bool) override { noLibrary(0x003C7C84, "save file system"); }
    uint32_t describe(uint32_t*, uint32_t*, bool*) override { noLibrary(0x003C7DEC, "save file system"); }
    void unmount(const char*) override { noLibrary(0x00102130, "save file system"); }
    uint32_t commit(const char*) override { noLibrary(0x003C7C28, "save file system"); }
    uint32_t openStream(FsFile*, const char*, bool) override { noLibrary(0x003C7D28, "save file system"); }
    uint32_t openFile(uint32_t*, const char16_t*, uint32_t) override { noLibrary(0x003C8874, "save file system"); }
    uint32_t createFile(const char16_t*, int64_t) override { noLibrary(0x003C89CC, "save file system"); }
    uint32_t deleteFile(const char16_t*) override { noLibrary(0x003C8A48, "save file system"); }
    uint32_t read(FsFile*, int32_t*, void*, uint32_t) override { noLibrary(0x003C9C94, "save file system"); }
    uint32_t write(FsFile*, int32_t*, const void*, uint32_t, bool) override {
        noLibrary(0x003C9DCC, "save file system");
    }
    uint32_t seek(FsFile*, int64_t, uint32_t) override { noLibrary(0x003C9D1C, "save file system"); }
    uint32_t flush(FsFile*) override { noLibrary(0x003C8BA4, "save file system"); }
    void close(uint32_t) override { noLibrary(0x003C8BD8, "save file system"); }
    void checkReady() override { noLibrary(0x003C9BCC, "save file system"); }
};

NoFileSystem gNoFileSystem;
SaveFileSystem* gFileSystem = &gNoFileSystem;

}  // namespace

SaveFileSystem& saveFileSystem() { return *gFileSystem; }

void setSaveFileSystem(SaveFileSystem* fs) { gFileSystem = fs ? fs : &gNoFileSystem; }

std::u16string fsPath16(const char* path) {
    std::u16string out;
    for (const char* p = path; *p; ++p)
        out.push_back(static_cast<char16_t>(static_cast<uint8_t>(*p)));
    return out;
}

}  // namespace albw
