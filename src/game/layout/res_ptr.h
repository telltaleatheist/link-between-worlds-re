// A place in a layout archive as the layout build reads it (docs/startup-world.md, "Start-up G-a"): the original keeps
// plain pointers into the file; ours keeps the archive's reader and an offset from the archive's start, so every read
// is bounded by the archive (FIX (A)) and the 3DS address the original stores can be given back.
#ifndef ALBW_GAME_LAYOUT_RES_PTR_H
#define ALBW_GAME_LAYOUT_RES_PTR_H

#include <cstdint>
#include <cstring>

#include "game/common/not_ported.h"
#include "game/layout/arc_extractor.h"

namespace nw {
namespace lyt {

struct ResPtr {
    const ArcExtractor* ex = nullptr;   // null: the original's null pointer
    uint64_t at = 0;                    // the offset from the archive's start

    ResPtr() = default;
    ResPtr(const ArcExtractor* ex_, uint64_t at_) : ex(ex_), at(at_) {}
    // A file the accessor found (null when it found none); `reader` is where the original first reads the file.
    static ResPtr of(const ArcExtractor& ex_, const DataRef& data, uint32_t reader = 0x00404738) {
        if (data.null)
            return {};
        if (data.outside)   // the data's start was never set: the file's start is no memory of ours
            albw::originalFaults(reader, "a layout file whose archive's data start was never set");
        return {&ex_, data.offset};
    }

    explicit operator bool() const { return ex != nullptr; }
    bool operator==(const ResPtr& o) const { return ex == o.ex && at == o.at; }
    // An offset read from the file is passed as an int32_t: the original's 32-bit pointer sum wraps, so a word past
    // 0x7FFFFFFF reaches back.
    ResPtr operator+(int64_t n) const { return ex ? ResPtr(ex, uint64_t(int64_t(at) + n)) : ResPtr(); }

    // `n` bytes at `off`; FIX (A): a read through null, or past the archive, stops at `reader`.
    const uint8_t* bytes(int64_t off, uint32_t n, uint32_t reader) const {
        if (!ex)
            albw::originalFaults(reader, "a layout file read through null");
        const int64_t a = int64_t(at) + off;
        if (a < 0)
            albw::originalFaults(reader, "a layout file read before its archive's start");
        return ex->bytes(uint64_t(a), n, reader);
    }
    uint8_t u8(int64_t off, uint32_t reader) const { return *bytes(off, 1, reader); }
    uint16_t u16(int64_t off, uint32_t reader) const {
        const uint8_t* b = bytes(off, 2, reader);
        return uint16_t(b[0] | b[1] << 8);
    }
    uint32_t u32(int64_t off, uint32_t reader) const {
        const uint8_t* b = bytes(off, 4, reader);
        return uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24;
    }
    float f32(int64_t off, uint32_t reader) const {
        const uint32_t w = u32(off, reader);
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    // The end of the archive's memory, for the copies that read a text up to its 0.
    const char* textEnd() const { return reinterpret_cast<const char*>(ex->archive) + ex->archiveSize; }
    const char* text(int64_t off, uint32_t reader) const { return reinterpret_cast<const char*>(bytes(off, 0, reader)); }
    // The 3DS address the original holds (0 for null).
    uint32_t address3ds() const { return ex ? ex->address3ds(uint32_t(at)) : 0; }
};

}  // namespace lyt
}  // namespace nw

#endif
