// sead's SARC archive and its file device, decompiled by hand (docs/file-devices.md, "The boot archives").
#include "game/sead/archive_res.h"

#include <cstring>

#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"

namespace sead {

namespace {

// The archive's fields, little-endian whatever the host's order.
uint16_t le16(const uint8_t* p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t le32(const uint8_t* p) {
    return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

// 0x00100858 (the C library's memcmp) against a four-letter magic, as 0x00493408 calls it.
bool isMagic(const uint8_t* p, const char* magic) { return std::memcmp(p, magic, 4) == 0; }

}  // namespace

// 0x00489A6C
void ArchiveRes::create_(uint8_t* bytes, uint32_t, Heap*) {
    enable = prepareArchive_(bytes) ? 1 : 0;
}

// 0x004933C4
const uint8_t* ArchiveRes::getFileImpl(const SafeString& path, FileInfo* info) {
    const int32_t entryId = convertPathToEntryID(path);
    if (entryId < 0)
        return nullptr;
    return getFileFastImpl(entryId, info);
}

// 0x00493408. The header: "SARC", its own size 0x14, the byte-order mark 0xFEFF, the start of the files' bytes (+0x0C)
// and the version 0x0100 (+0x10). Then "SFAT": its size 0xC, the file count (below 0x4000, +0x06) and the hash key
// (+0x08), then 16 bytes a file. Then "SFNT", its size 8, and the names. The fields found are kept as each check
// passes, so a failed archive keeps the ones before the check that failed.
bool SharcArchiveRes::prepareArchive_(const uint8_t* archive) {
    if (!archive)
        return false;
    header = archive;
    if (!isMagic(archive, "SARC"))
        return false;
    // The mark's bytes FF FE are little-endian (1); FE FF big (0). Any other pair counts as little.
    const uint16_t mark = le16(header + 6);
    const uint8_t order = ((mark & 0xFF) == 0xFE && (mark >> 8) == 0xFF) ? 0 : 1;
    endian = order;
    if (order != 1 || le16(header + 0x10) != 0x100 || le16(header + 4) != 0x14)
        return false;
    fatHeader = archive + 0x14;
    if (!isMagic(fatHeader, "SFAT") || le16(fatHeader + 4) != 0xC)
        return false;
    const uint32_t count = le16(fatHeader + 6);
    if (count >= 0x4000)
        return false;
    // The entries follow the two headers; the address is never 0, as the original's test of it assumes.
    const uint8_t* first = archive + le16(header + 4) + 0xC;
    if (int32_t(count) > 0 && first) {
        entryCount = int32_t(count);
        entries = first;
    }
    const uint8_t* nameHeader = archive + le16(header + 4) + le16(fatHeader + 4) + count * 16;
    if (!isMagic(nameHeader, "SFNT") || le16(nameHeader + 4) != 8)
        return false;
    names = nameHeader + 8;
    // The names must end before the files' bytes start (a 64-bit compare of the offsets).
    const uint32_t dataOffset = le32(header + 0xC);
    if (int64_t(dataOffset) - int64_t(uint64_t(names - archive)) < 0)
        return false;
    fileData = archive + dataOffset;
    return true;
}

// 0x00493584. Without `info` the entry's range is not checked.
const uint8_t* SharcArchiveRes::getFileFastImpl(int32_t entryId, FileInfo* info) {
    if (entryId < 0 || entryCount <= entryId)
        return nullptr;
    const uint8_t* entry = entries + 16 * entryId;
    const uint32_t start = le32(entry + 8);
    if (info) {
        const uint32_t end = le32(entry + 0xC);
        if (start > end)
            return nullptr;
        info->length = end - start;
        info->start = start;
    }
    return fileData + start;
}

// 0x004935EC. The path's hash (each character, signed, added to the hash times the key) is searched for in the
// entries, which are sorted by hash. An entry with no name is taken on its hash alone. One with a name (its top byte
// numbering the entries that share the hash, from 1) starts a run of names compared from the first of that hash; a
// name that lies past the files' bytes, or a different hash, ends the search with -1, and a run that goes past the
// last entry gives the count (no entry).
int32_t SharcArchiveRes::convertPathToEntryID(const SafeString& path) {
    if (!fatHeader)
        albw::originalFaults(0x00493600, "no SFAT: its hash key is read through null");
    const uint32_t key = le32(fatHeader + 8);
    path.assureTermination();
    uint32_t hash = 0;
    for (const char* c = path.cstr(); *c; ++c)
        hash = hash * key + uint32_t(int32_t(static_cast<signed char>(*c)));
    const int32_t count = entryCount;
    int32_t low = 0;
    int32_t high = count;
    int32_t found;
    for (;;) {
        found = (low + high) / 2;
        if (!entries)
            albw::originalFaults(0x00493660, "no entries: the first hash is read through null");
        const uint32_t entryHash = le32(entries + 16 * found);
        if (entryHash == hash)
            break;
        if (entryHash > hash) {
            if (high == found)
                return -1;
            high = found;
        } else {
            if (low == found)
                return -1;
            low = found;
        }
    }
    const uint32_t attributes = le32(entries + 16 * found + 4);
    if (attributes == 0)
        return found;
    int32_t at = found - int32_t(attributes >> 24) + 1;
    // FIX (A): a run said to start before the archive, or a name past the archive's bytes, would read outside them
    // (docs/fixes.md).
    if (int64_t(entries - header) + 16 * int64_t(at) < 0)
        albw::originalFaults(0x004936A0, "a run of names starting before the archive: read outside it");
    while (at < count) {
        const uint8_t* entry = entries + 16 * at;
        if (le32(entry) != hash)
            return -1;
        const uint32_t offset = le32(entry + 4) & 0xFFFFFF;
        if (uintptr_t(names) + offset > uintptr_t(fileData))
            return -1;
        if (!names)
            albw::originalFaults(0x00493758, "no names' table: the name is read through null");
        if (data && uintptr_t(names) + uint64_t(offset) * 4 >= uintptr_t(data) + dataSize)
            albw::originalFaults(0x00493758, "a name past the archive's bytes: read outside them");
        const SafeString name(reinterpret_cast<const char*>(names + offset * 4));
        if (path.isEqual(name))
            return at;
        ++at;
    }
    return at;
}

// The constructor's part 0x0025C060 inlines: the base device (0x0010CE7C, the empty node, the name, access), then the
// archive.
ArchiveFileDevice::ArchiveFileDevice(ArchiveRes* archive_, uint32_t address3ds)
    : FileDevice(SafeString("arc"), address3ds), archive(archive_) {}

ArchiveFileDevice::Handle& ArchiveFileDevice::handleData(FileHandle* handle) {
    static_assert(sizeof(Handle) <= sizeof(handle->handleBuffer), "the handle's buffer holds the file's place");
    return *reinterpret_cast<Handle*>(handle->handleBuffer);
}

// 0x00494374. Given no buffer and no heap, the file's bytes in the archive are given back as they are (nothing to
// give back to a heap); otherwise the base's read copies them.
uint8_t* ArchiveFileDevice::doLoad_(LoadArg& arg) {
    if (!archive)
        return nullptr;
    if (arg.buffer || arg.heap)
        return FileDevice::doLoad_(arg);
    ArchiveRes::FileInfo info;
    const uint8_t* bytes = archive->getFileImpl(arg.path, &info);
    if (!bytes)
        return nullptr;
    arg.readSize = info.length;
    arg.needUnload = 0;
    arg.roundupSize = info.length;
    return const_cast<uint8_t*>(bytes);
}

// 0x004943FC. Any mode reads.
FileDevice* ArchiveFileDevice::doOpen_(FileHandle* handle, const SafeString& path, int32_t) {
    if (!handle || !archive)
        return nullptr;
    path.assureTermination();
    if (!path.cstr())
        return nullptr;
    Handle& h = handleData(handle);
    const uint8_t* bytes = archive->getFileImpl(path, &h.info);
    if (!bytes)
        return nullptr;
    h.data = bytes;
    h.position = 0;
    return this;
}

// 0x0049448C. A read past the file's end is cut at it.
bool ArchiveFileDevice::doRead_(uint32_t* readSize, FileHandle* handle, uint8_t* buffer, uint32_t size) {
    Handle& h = handleData(handle);
    if (h.position + size > h.info.length)
        size = h.info.length - h.position;
    albw::mem_cpy(buffer, h.data + h.position, size);
    h.position += size;
    if (readSize)
        *readSize = size;
    return true;
}

// 0x004942DC
bool ArchiveFileDevice::doGetFileSize_(uint32_t* size, FileHandle* handle) {
    if (!handle || !archive)
        return false;
    *size = handleData(handle).info.length;
    return true;
}

// 0x00494310
uint32_t ArchiveFileDevice::doIsExistFile_(int8_t* isExist, const SafeString& path) {
    if (!archive)
        return 0;
    path.assureTermination();
    if (!path.cstr())
        return 0;
    *isExist = archive->getFileImpl(path, nullptr) ? 1 : 0;
    return 1;
}

}  // namespace sead
