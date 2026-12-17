// SHA-1, to check a file against the hash the program knows it by (not for security). Written for this program from FIPS 180-4.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

namespace albw_fs {

// The 40-character lowercase hex digest of `n` bytes.
std::string sha1_hex(const uint8_t* data, size_t n);

}  // namespace albw_fs
