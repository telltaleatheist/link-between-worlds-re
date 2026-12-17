// The game's code.bin, from the player's dump, in memory (docs/code-bin.md). The one place the program gets it: the music tables, and later the
// 64-bit window's data, call load_code_bin and nothing else. The file is the main NCCH's ExeFS ".code" of the player's decrypted image, with its
// compression undone when the exheader says it is compressed, checked against the size and SHA-1 of the one release the program supports. It is never
// written to disk, and nothing is ever decrypted: an encrypted dump is refused.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace albw_fs {

// The US release, version 0 (CTR-P-BZLE, title 00040000000EC300), as CLAUDE.md records it.
constexpr uint64_t kCodeBinSize = 6455296;
extern const char* const kCodeBinSha1;           // lowercase hex
constexpr uint64_t kSupportedProgramId = 0x00040000000EC300ull;

enum class CodeBinStatus {
    Ok,
    NoSource,        // no dump and no override file were given
    Unreadable,      // the dump or the override file cannot be read, or the image is damaged or cut short
    Encrypted,       // the dump is still encrypted
    WrongRelease,    // a readable dump of another release or version (or a changed one)
};

// Undoes the 3DS code compression (reverse LZ77, 3dbrew "LZ77": the footer holds the compressed size and the extra size). False with *why when the
// data is not well formed.
bool blz_decompress(const uint8_t* in, size_t n, std::vector<uint8_t>* out, std::string* why);

// `override_path`, when not empty, names a code.bin file to read as it is (the developer's --code-bin; no check). Otherwise the dump at `dump_path` is read.
// On Ok, *out holds the file. Otherwise *why says in plain words what is wrong and what to do about it, and *out is empty.
CodeBinStatus load_code_bin(const std::string& dump_path, const std::string& override_path, std::vector<uint8_t>* out, std::string* why);
// The same with the release's size, SHA-1 and title id given (the tests' made-up images have their own).
CodeBinStatus load_code_bin_expecting(const std::string& dump_path, const std::string& override_path, uint64_t size, const std::string& sha1,
                                      uint64_t program_id, std::vector<uint8_t>* out, std::string* why);

}  // namespace albw_fs
