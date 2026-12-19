// sead's archives as the boot records hold them: a SARC archive unpacked into memory (SharcArchiveRes) and the file
// device that reads its files ("arc", ArchiveFileDevice). docs/file-devices.md, "The boot archives", has the layout
// and the lookups. Class names follow sead's (its run-time type records, 0x00727588 to 0x00727654, chain them as
// sead's do); the binary has no type names.
#ifndef ALBW_GAME_SEAD_ARCHIVE_RES_H
#define ALBW_GAME_SEAD_ARCHIVE_RES_H

#include <cstdint>

#include "game/sead/file_device.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"

namespace sead {

// sead::ArchiveRes: an archive made from the bytes of a file (sead's DirectResource, LoadedResource here, then +0x24).
class ArchiveRes : public LoadedResource {
public:
    // Where a file lies in the archive's data: its start and its length.
    struct FileInfo {
        uint32_t start = 0;
        uint32_t length = 0;
    };

    // Slot +0x18 (0x00489A6C): the archive read from the bytes (slot +0x38); whether that worked is kept at +0x24.
    void create_(uint8_t* bytes, uint32_t size, Heap* heap) override;

    // Slot +0x1C (0x004933C4): the file at `path` (its entry, slot +0x24, then its bytes, slot +0x20), its place into
    // `info` when given; null when the archive has no such file.
    const uint8_t* getFileImpl(const SafeString& path, FileInfo* info);
    // Slot +0x20: the bytes of entry `entryId`, its place into `info` when given; null when there is no such entry.
    virtual const uint8_t* getFileFastImpl(int32_t entryId, FileInfo* info) = 0;
    // Slot +0x24: the entry of the file at `path`, or a number that is no entry's.
    virtual int32_t convertPathToEntryID(const SafeString& path) = 0;
    // Slot +0x38: the archive's tables found in `archive`; false when they are not an archive's.
    virtual bool prepareArchive_(const uint8_t* archive) = 0;

    uint8_t enable = 0;   // +0x24: whether the archive was read (nothing ported reads it)
};

// sead::SharcArchiveRes (constructor 0x004937B0, vtable 0x006F6718, 0x44 bytes): a SARC archive. Its tables are read
// in the archive's own bytes, little-endian (the only order it takes: the host's, sead::Endian at 0x007166E0, which
// the start-up sets to little).
class SharcArchiveRes : public ArchiveRes {
public:
    static constexpr uint32_t k3dsSize = 0x44;

    // Slot +0x14 (0x0057D20C): an archive is read 128-aligned.
    int32_t loadAlignment() const override { return 0x80; }
    const uint8_t* getFileFastImpl(int32_t entryId, FileInfo* info) override;   // 0x00493584
    int32_t convertPathToEntryID(const SafeString& path) override;              // 0x004935EC
    bool prepareArchive_(const uint8_t* archive) override;                       // 0x00493408

    const uint8_t* header = nullptr;      // +0x28: the archive ("SARC")
    const uint8_t* fatHeader = nullptr;   // +0x2C: its table of files ("SFAT")
    const uint8_t* names = nullptr;       // +0x30: the names' table, past its header ("SFNT")
    int32_t entryCount = 0;               // +0x34: the files in the table (set only when there are some)
    const uint8_t* entries = nullptr;     // +0x38: their entries, 16 bytes each (set with the count)
    const uint8_t* fileData = nullptr;    // +0x3C: where the files' bytes start
    uint8_t endian = 1;                   // +0x40: the archive's byte order (0 big, 1 little)
};

// sead::ArchiveFileDevice (vtable 0x006F68D8, 0x54 bytes), named "arc": the files of an archive. A file is read in
// place: its bytes are the archive's, never copied unless the read is given a buffer or a heap.
class ArchiveFileDevice : public FileDevice {
public:
    static constexpr uint32_t k3dsSize = 0x54;

    // What it keeps in a handle's buffer (+0x18): the file's bytes, its place, and the position of the next read.
    struct Handle {
        const uint8_t* data = nullptr;    // handle +0x18
        ArchiveRes::FileInfo info;        // handle +0x1C
        uint32_t position = 0;            // handle +0x24
    };
    static Handle& handleData(FileHandle* handle);

    // The constructor inlined in the boot record's (0x0025C060): a device named "arc" over `archive_`.
    ArchiveFileDevice(ArchiveRes* archive_, uint32_t address3ds);

    bool isAvailable_() override { return true; }                                              // 0x0057EF6C
    uint8_t* doLoad_(LoadArg& arg) override;                                                   // 0x00494374
    FileDevice* doOpen_(FileHandle* handle, const SafeString& path, int32_t mode) override;    // 0x004943FC
    bool doClose_(FileHandle*) override { return true; }                                       // 0x004944E8
    bool doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) override;   // 0x0049448C
    bool doGetFileSize_(uint32_t* size, FileHandle* handle) override;                          // 0x004942DC
    uint32_t doIsExistFile_(int8_t* isExist, const SafeString& path) override;                 // 0x00494310

    ArchiveRes* archive = nullptr;   // +0x50
};

}  // namespace sead

#endif
