#include "code_bin.h"

#include <cstdio>
#include <cstring>

#include <SDL3/SDL.h>

#include "romfs.h"
#include "sha1.h"

namespace albw_fs {

const char* const kCodeBinSha1 = "e6ab7d66ee62e879248b0660aaf38d22202e604b";

namespace {

const uint64_t kMaxCode = 256ull << 20;

uint32_t le32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

std::string hex_id(uint64_t v) {
    char b[24];
    snprintf(b, sizeof b, "%016llx", (unsigned long long)v);
    return b;
}

}  // namespace

bool blz_decompress(const uint8_t* in, size_t n, std::vector<uint8_t>* out, std::string* why) {
    out->clear();
    if (n < 8) { *why = "the compressed code is too short to hold its footer"; return false; }
    const uint32_t word = le32(in + n - 8), extra = le32(in + n - 4);
    const size_t comp = word & 0xFFFFFF, hdr = word >> 24;
    if (hdr < 8 || hdr > n || comp > n || comp < hdr) { *why = "the compressed code's footer does not fit its size"; return false; }
    const uint64_t total = (uint64_t)n + extra;
    if (total > kMaxCode) { *why = "the compressed code would unpack to an unreasonable size"; return false; }
    std::vector<uint8_t> o((size_t)total, 0);
    memcpy(o.data(), in, n);   // the part before the compressed run stays as it is
    size_t ip = n - hdr, op = (size_t)total;
    const size_t stop = n - comp;
    while (ip > stop) {
        uint8_t flags = in[--ip];
        for (int k = 0; k < 8; k++, flags = (uint8_t)(flags << 1)) {
            if (ip <= stop) break;
            if (!(flags & 0x80)) {
                if (op == 0) { *why = "the compressed code unpacks past its stated size"; return false; }
                o[--op] = in[--ip];
                continue;
            }
            if (ip - stop < 2) { *why = "the compressed code ends inside a copy"; return false; }
            const unsigned b0 = in[--ip], b1 = in[--ip];
            const size_t len = (b0 >> 4) + 3, disp = (((b0 & 0xF) << 8) | b1) + 3;
            if (op < len || op - 1 + disp >= o.size()) { *why = "the compressed code holds a copy from outside what is unpacked"; return false; }
            for (size_t c = 0; c < len; c++) { o[op - 1] = o[op - 1 + disp]; op--; }
        }
    }
    if (op != stop) { *why = "the compressed code does not unpack to its stated size"; return false; }
    out->swap(o);
    return true;
}

CodeBinStatus load_code_bin(const std::string& dump_path, const std::string& override_path, std::vector<uint8_t>* out, std::string* why) {
    return load_code_bin_expecting(dump_path, override_path, kCodeBinSize, kCodeBinSha1, kSupportedProgramId, out, why);
}

CodeBinStatus load_code_bin_expecting(const std::string& dump_path, const std::string& override_path, uint64_t size, const std::string& sha1,
                                      uint64_t program_id, std::vector<uint8_t>* out, std::string* why) {
    out->clear();
    if (!override_path.empty()) {
        size_t n = 0;
        void* d = SDL_LoadFile(override_path.c_str(), &n);
        if (!d) { *why = "The code.bin file " + override_path + " cannot be read."; return CodeBinStatus::Unreadable; }
        out->assign((const uint8_t*)d, (const uint8_t*)d + n);
        SDL_free(d);
        return CodeBinStatus::Ok;
    }
    if (dump_path.empty()) { *why = "No game dump was given."; return CodeBinStatus::NoSource; }
    std::vector<uint8_t> raw;
    bool compressed = false, encrypted = false;
    uint64_t pid = 0;
    std::string err;
    if (!read_exefs_file(dump_path, ".code", &raw, &compressed, &encrypted, &pid, &err)) {
        if (encrypted) {
            *why = "This dump is still encrypted. Dump your cartridge decrypted with GodMode9 and use that file.";
            return CodeBinStatus::Encrypted;
        }
        *why = "The game's code could not be read from the dump: " + err + ".";
        return CodeBinStatus::Unreadable;
    }
    if (compressed) {
        std::vector<uint8_t> un;
        if (!blz_decompress(raw.data(), raw.size(), &un, &err)) { *why = "The game's code in the dump could not be unpacked: " + err + "."; return CodeBinStatus::Unreadable; }
        raw.swap(un);
    }
    if (raw.size() != size || sha1_hex(raw.data(), raw.size()) != sha1) {
        *why = pid == program_id ? "This is the US release's title, but its code is not the version this program supports (version 0, from a clean dump)."
                                           : "This dump is a different release (title " + hex_id(pid) + "). Only the US release (title " + hex_id(program_id) + ") is supported for now.";
        return CodeBinStatus::WrongRelease;
    }
    out->swap(raw);
    return CodeBinStatus::Ok;
}

}  // namespace albw_fs
