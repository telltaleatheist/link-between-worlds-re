// The game's save archive on a PC: the fourteen nn::fs calls the game's saves make (src/game/sdk/save_fs.h), answered
// over the save store (save_store.h), whose atomic commit keeps the previous save whole when a write fails
// (FIX (A), docs/fixes.md; docs/saves.md, "The game's file calls on a PC").
//   * The archive is the store's folder; a path is "data:/<name>" and only the archive's root is used.
//   * The mount opens the store; a folder that cannot be opened gives a media error, which the game treats as fatal.
//   * The format deletes the game's four files in a commit of its own, so the store keeps each one, and its backup, first
//     (save_store.h). It is the player's "delete all save data": no answer of ours, the description's and the mount's
//     included, is one the game formats for. A format that fails loses no file, and the game asks again.
//   * Creates, writes and deletes are staged by the store and seen by readers after the commit; a commit that fails
//     leaves every file as the last commit had it and gives a media error, which the game treats as fatal.
//   * A file deleted and made again (the game's new save) is kept first, under a name the game never sees (save_store.h);
//     when it can't be, the commit fails as above.
//   * Reads see the last committed state, through the game's own checks (game_save_file_ok): a file that fails them is
//     set aside, never deleted, and its backup is read instead when it passes; otherwise the file is not found, and the
//     game makes a new save as it would have.
// The result codes are the SDK's form with the descriptions the game's states test (save_fs.h, fs_result).
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "../../game/sdk/save_fs.h"
#include "save_store.h"

namespace albw_fs {

class GameSaveFs final : public albw::SaveFileSystem {
public:
    // `dir`: the archive's folder (Folders::saves plus a subfolder); made on the mount.
    explicit GameSaveFs(const std::string& dir) : dir_(dir) {}

    uint32_t mount(const char* name) override;
    void unmount(const char* name) override;
    uint32_t format(uint32_t files, uint32_t directories, bool duplicate) override;
    uint32_t commit(const char* name) override;
    uint32_t openStream(albw::FsFile* file, const char* path, bool create) override;
    uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) override;
    uint32_t createFile(const char16_t* path, int64_t size) override;
    uint32_t deleteFile(const char16_t* path) override;
    uint32_t read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) override;
    uint32_t write(albw::FsFile* file, int32_t* done, const void* data, uint32_t size, bool flush) override;
    uint32_t seek(albw::FsFile* file, int64_t offset, uint32_t whence) override;
    uint32_t flush(albw::FsFile* file) override;
    void close(uint32_t handle) override;
    void checkReady() override {}
    // 0x003C7DEC: the archive as its format made it. The first scene (0x004C36DC) formats, asking nobody, on a failure or
    // any other values, so this never fails, whatever the folder's state: the mount after it reports that.
    uint32_t describe(uint32_t* files, uint32_t* directories, bool* duplicate) override;

    SaveStore& store() { return store_; }
    size_t openFiles() const { return open_.size(); }

private:
    struct Open {
        std::string name;
        bool reading = false;
        std::vector<uint8_t> data;   // a read's content
        uint64_t size = 0;           // a write's file size as far as this handle knows
    };
    // The file's name in the archive, or empty when the path is not "<mount>/<plain name>".
    std::string nameOf(const std::string& path) const;
    bool exists(const std::string& name) const;
    bool openStore();
    Open* find(uint32_t handle);
    uint32_t openName(uint32_t* handle, const std::string& name, uint32_t mode);

    std::string dir_;
    std::string mounted_;               // the mount's name ("data:"), empty before it
    SaveStore store_;
    std::map<std::string, bool> staged_;   // made (true) or deleted (false) since the last commit
    std::map<uint32_t, Open> open_;
    uint32_t next_ = 0x10;
};

// The SDK's result for a store's status.
uint32_t fs_result_of(SaveStatus s);

}  // namespace albw_fs
