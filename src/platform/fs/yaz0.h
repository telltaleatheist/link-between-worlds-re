// Yaz0 decompression, read-only and hostile-input safe. The stream is untrusted: the size in the header is enforced (the
// output is exactly that many bytes), a size the stream could never reach is refused before anything is allocated, a
// back-reference before the start, a match that runs past the end, and a stream that ends early are errors. Rules follow
// albw-native's native/assets/yaz0.c (GPL-2.0-or-later) and the game's own decompressor (USA 00115E38); docs/assets.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

namespace albw_fs {

enum class Yaz0Status {
    Ok,
    NotYaz0,          // no "Yaz0" header (or fewer than 16 bytes)
    TooBig,           // the header's size is over the caller's limit
    SizeUnreachable,  // more output than this much input can ever make
    Truncated,        // the stream ended before the stated size was made
    BadReference,     // a back-reference reaching before the start of the output
    Overrun,          // a match that would run past the stated size
};
const char* yaz0_status_text(Yaz0Status s);

bool yaz0_is(const uint8_t* data, size_t n);
// The size the header states (big-endian at offset 4), or 0 when it is not a Yaz0 header.
uint32_t yaz0_declared_size(const uint8_t* data, size_t n);
// Decompresses into *out (exactly the stated size). `max_out` is the most the caller will accept.
Yaz0Status yaz0_decompress(const uint8_t* data, size_t n, size_t max_out, std::vector<uint8_t>* out);

}  // namespace albw_fs
