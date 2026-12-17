#include "code_bin.h"

#include <cstdio>
#include <cstring>

#include <SDL3/SDL.h>

#include "rekit/ds_dump.h"
#include "sha1.h"

namespace albw_fs {

const char* const kCodeBinSha1 = "e6ab7d66ee62e879248b0660aaf38d22202e604b";

namespace {

std::string hex_id(uint64_t v) {
    char b[24];
    snprintf(b, sizeof b, "%016llx", (unsigned long long)v);
    return b;
}

}  // namespace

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
    rekit::ds::Dump dump;
    std::string err;
    if (!dump.open(dump_path, &err)) {
        if (dump.encrypted()) {
            *why = rekit::ds::kEncryptedMessage;
            return CodeBinStatus::Encrypted;
        }
        *why = "The game's code could not be read from the dump: " + err + ".";
        return CodeBinStatus::Unreadable;
    }
    const rekit::ds::Dump::File* f = dump.find("exefs/code.bin");
    if (!f) { *why = "The game's code could not be read from the dump: its ExeFS has no usable .code (it is missing, or the ExeFS is damaged)."; return CodeBinStatus::Unreadable; }
    const rekit::ds::Info& info = dump.info();
    const uint64_t pid = info.program_id;
    std::vector<uint8_t> raw;
    if (f->size == size) {
        raw.resize((size_t)f->size);
        if (!dump.read(*f, 0, raw.size(), raw.data())) { *why = "The game's code could not be read from the dump: it is damaged or cut short."; return CodeBinStatus::Unreadable; }
    }
    if (raw.size() != size || sha1_hex(raw.data(), raw.size()) != sha1) {
        *why = pid == program_id ? "This is the US release's title, but its code is not the version this program supports (version 0, from a clean dump)."
                                           : "This dump is a different release (" + info.product + ", " + info.region + ", title " + hex_id(pid) +
                                             "). Only the US release (title " + hex_id(program_id) + ") is supported for now.";
        return CodeBinStatus::WrongRelease;
    }
    out->swap(raw);
    return CodeBinStatus::Ok;
}

}  // namespace albw_fs
