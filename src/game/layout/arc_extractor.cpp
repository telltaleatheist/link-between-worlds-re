// The layout system's SARC reader (arc_extractor.h), decompiled by hand.
#include "game/layout/arc_extractor.h"

#include "game/common/not_ported.h"
#include "game/crt/c_string.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace nw {
namespace lyt {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;

constexpr uint32_t kFatAt = 0x14;   // the header's size, which prepare requires

}  // namespace

uint32_t copyName(char* out, const char* text, uint32_t room, const char* textEnd, uint32_t reader) {
    auto read = [&](uint32_t i) {
        if (textEnd ? text + i >= textEnd : (i > 0 && text[i - 1] == 0))
            albw::originalFaults(reader, "a name copied past the memory holding it");
        return text[i];
    };
    uint32_t n = 0;
    do {
        out[n] = read(n);
        ++n;
    } while (read(n) != 0 && room - 1 > n);
    out[n] = 0;
    return n;
}

uint32_t ArcExtractor::address3ds(uint32_t offset) const { return sead::Heap::address3ds(archive) + offset; }

const uint8_t* ArcExtractor::bytes(uint64_t offset, uint32_t n, uint32_t reader) const {
    if (offset + n > archiveSize)
        albw::originalFaults(reader, "a layout archive read past its end");
    return archive + offset;
}

const char* ArcExtractor::nameAt(uint32_t name, uint32_t reader) const {
    // The bound compares the names' start plus the word number, not its bytes, with the data's start (0 when unset).
    if (uint64_t(namesOffset) + name > (dataSet ? dataOffset : 0))
        return nullptr;
    if (!namesOffset)   // the table's address is 0: only word 0 passes, read through null
        albw::originalFaults(reader, "a layout archive's name read with no names' table");
    return reinterpret_cast<const char*>(bytes(uint64_t(namesOffset) + 4 * uint64_t(name), 1, reader));
}

const uint8_t* ArcExtractor::read(const DataRef& data, int64_t extra, uint32_t n, uint32_t reader) const {
    if (data.null || data.outside)
        albw::originalFaults(reader, "a layout file read where the archive's data start was never set");
    const int64_t at = int64_t(data.offset) + extra;
    if (at < 0)
        albw::originalFaults(reader, "a layout file read before its archive's start");
    return bytes(uint64_t(at), n, reader);
}

const uint8_t* ArcExtractor::entryOrFirst(uint32_t index, uint32_t reader) const {
    if (!entriesOffset)   // FIX (A): no table, read through null
        albw::originalFaults(reader, "a layout archive's entries read with no table");
    const uint32_t at = uint32_t(entryCount) > index ? index : 0;
    return bytes(uint64_t(entriesOffset) + 16u * at, 16, reader);
}

bool ArcExtractor::magicAt(uint64_t offset, const char* magic, uint32_t reader) const {
    for (uint32_t i = 0; i < 4; ++i)   // the bytes 0x0011629C reads: up to the first that differs
        if (*bytes(offset + i, 1, reader) != uint8_t(magic[i]))
            break;
    return albw::gameStrncmp(reinterpret_cast<const char*>(archive + offset), magic, 4) == 0;   // 0x0011629C
}

// 0x003FD9B4
bool ArcExtractor::prepare(const uint8_t* archive_, uint32_t size) {
    if (!archive_)
        return false;
    archive = archive_;
    archiveSize = size;
    if (!magicAt(0, "SARC", 0x003FD9D8))
        return false;
    const uint16_t bom = le16(bytes(6, 2, 0x003FD9EC));
    uint8_t little = 1;
    if ((bom & 0xFF) != 0xFF && (bom & 0xFF) == 0xFE && (bom >> 8 & 0xFF) == 0xFF)
        little = 0;
    endian = little;
    if (little != 1 || le16(bytes(0x10, 2, 0x003FDA1C)) != 0x100 || le16(bytes(4, 2, 0x003FDA24)) != kFatAt)
        return false;
    fatSet = true;
    if (!magicAt(kFatAt, "SFAT", 0x003FDA40))
        return false;
    if (le16(bytes(kFatAt + 4, 2, 0x003FDA54)) != 0xC)
        return false;
    const uint32_t count = le16(bytes(kFatAt + 6, 2, 0x003FDA60));
    if (count >= 0x4000)
        return false;
    if (count > 0) {   // the table's address is never 0
        entryCount = int32_t(count);
        entriesOffset = kFatAt + 0xC;
    }
    const uint32_t sfnt = kFatAt + 0xC + 16 * count;
    if (!magicAt(sfnt, "SFNT", 0x003FDAB4) || le16(bytes(sfnt + 4, 2, 0x003FDABC)) != 8)
        return false;
    namesOffset = sfnt + 8;
    const uint32_t data = le32(bytes(0xC, 4, 0x003FDAD4));
    if (int32_t(namesOffset) > int32_t(data))
        return false;
    dataSet = true;
    dataOffset = data;
    return true;
}

// 0x003FDB08
int32_t ArcExtractor::findEntry(const char* path) const {
    if (!fatSet)   // FIX (A): the multiplier read through null
        albw::originalFaults(0x003FDB20, "a layout archive searched with no SFAT");
    const uint32_t multiplier = le32(bytes(kFatAt + 8, 4, 0x003FDB20));
    uint32_t hash = 0;
    for (const char* c = path; *c != 0; ++c)
        hash = hash * multiplier + uint32_t(int32_t(int8_t(*c)));
    const int32_t count = entryCount;
    if (!entriesOffset)   // FIX (A): the table read through null
        albw::originalFaults(0x003FDB64, "a layout archive searched with no entries");
    auto entryHash = [&](int32_t i) {
        return le32(bytes(uint64_t(entriesOffset) + 16 * uint64_t(uint32_t(i)), 4, 0x003FDB64));
    };
    int32_t lo = 0, hi = count, mid;
    for (;;) {
        const int32_t sum = lo + hi;
        mid = (sum + int32_t(uint32_t(sum) >> 31)) >> 1;
        const uint32_t h = entryHash(mid);
        if (h == hash)
            break;
        if (h > hash) {
            if (hi == mid)
                return -1;
            hi = mid;
        } else {
            if (lo == mid)
                return -1;
            lo = mid;
        }
    }
    const uint32_t attr = le32(entryOrFirst(uint32_t(mid), 0x003FDB80) + 4);
    if (attr == 0)
        return mid;
    mid = mid - int32_t(attr >> 24) + 1;   // the first entry of this hash: the attribute's high byte counts from 1
    while (count > mid) {
        const uint8_t* e = bytes(uint64_t(entriesOffset) + 16 * uint64_t(uint32_t(mid)), 8, 0x003FDBB0);
        if (le32(e) != hash)
            return -1;
        const char* text = nameAt(le32(e + 4) & 0xFFFFFF, 0x003FDC10);
        if (!text)
            return -1;
        // 0x0010FBAC compares up to the first 0; FIX (A): a name with no 0 before the archive's end stops.
        const char* end = reinterpret_cast<const char*>(archive) + archiveSize;
        const char* z = text;
        while (z < end && *z != 0)
            ++z;
        if (z == end)
            albw::originalFaults(0x003FDC10, "a layout archive's name runs past its end");
        if (albw::gameStrcmp(path, text) == 0)
            return mid;
        ++mid;
    }
    return mid;
}

// 0x003FD944
DataRef ArcExtractor::fileData(int32_t entry, FileRange* range) const {
    if (entry < 0 || entryCount <= entry)
        return {};
    const uint32_t start = le32(entryOrFirst(uint32_t(entry), 0x003FD968) + 8);
    if (range) {
        const uint32_t end = le32(entryOrFirst(uint32_t(entry), 0x003FD980) + 0xC);
        if (start > end)
            return {};
        range->size = end - start;
        range->start = start;
    }
    if (dataSet)
        return {false, false, uint64_t(dataOffset) + start};
    if (start == 0)
        return {};
    return {false, true, start};
}

// 0x003FDC34
int32_t ArcExtractor::readEntries(int32_t* handle, EntryName* names, int32_t max) const {
    if (!fatSet)   // FIX (A): the count read through null
        albw::originalFaults(0x003FDCD8, "a layout archive walked with no SFAT");
    const uint32_t files = le16(bytes(kFatAt + 6, 2, 0x003FDCD8));
    uint32_t i = 0;
    while (uint32_t(*handle) + i < files && i < uint32_t(max)) {
        const uint32_t index = uint32_t(*handle) + i;
        const uint8_t* e = entryOrFirst(index, 0x003FDC6C);
        const uint32_t attr = le32(e + 4);
        char* out = names[i];
        if (attr == 0) {
            albw::boundedFormat(out, 0x100, 0xFF, "%08x", le32(e));   // 0x003E6AA8
        } else {
            const char* text = nameAt(attr & 0xFFFFFF, 0x003FDCB0);
            if (!text)
                out[0] = 0;
            else
                copyName(out, text, 0x100, reinterpret_cast<const char*>(archive) + archiveSize, 0x003FDCBC);
        }
        ++i;
    }
    *handle += int32_t(i);
    return int32_t(i);
}

}  // namespace lyt
}  // namespace nw
