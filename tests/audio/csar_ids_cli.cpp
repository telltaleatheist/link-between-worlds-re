// The sound archive of the player's dump (ALBW_DUMP, read only) for tests/differential/test_sound_ids.py: `strg` prints the
// string block's body in hex (what the original's name lookup reads), `ids` reads names from stdin, one a line, and prints the
// id src/platform/audio/csar.h's reader gives each. Nothing is written anywhere.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "../../src/platform/audio/csar.h"
#include "../../src/platform/fs/romfs.h"

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const char* path = std::getenv("ALBW_DUMP");
    if (!path || !*path || argc < 2) {
        std::fprintf(stderr, "usage: ALBW_DUMP=<dump> csar_ids_cli strg|ids\n");
        return 2;
    }
    albw_fs::RomFs fs;
    if (!fs.open(path)) {
        std::fprintf(stderr, "the dump did not open: %s\n", fs.error().c_str());
        return 1;
    }
    auto file = fs.open_file("/World/Sound/Jack.bcsar");
    if (!file) {
        std::fprintf(stderr, "no World/Sound/Jack.bcsar in the dump\n");
        return 1;
    }
    std::vector<uint8_t> data(size_t(file->size()));
    if (file->read_at(0, data.data(), data.size()) != data.size()) {
        std::fprintf(stderr, "the sound archive did not read\n");
        return 1;
    }
    auto u16 = [&](size_t at) { return uint32_t(data[at] | data[at + 1] << 8); };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };
    if (std::string(argv[1]) == "strg") {   // the header's block table: {type u16, pad, offset u32, size u32} from 0x14
        for (uint32_t i = 0, n = u16(0x10); i < n; ++i) {
            const size_t ref = 0x14 + 0xC * i;
            if (u16(ref) != 0x2000)
                continue;
            const size_t at = u32(ref + 4), size = u32(ref + 8);
            if (at + size > data.size() || size < 8) {
                std::fprintf(stderr, "the string block is out of the file\n");
                return 1;
            }
            for (size_t k = at + 8; k < at + size; ++k)
                std::printf("%02x", data[k]);
            std::printf("\n");
            return 0;
        }
        std::fprintf(stderr, "no string block\n");
        return 1;
    }
    albw_audio::Csar csar;
    if (csar.parse(data.data(), data.size()) != albw_audio::CsarStatus::Ok) {
        std::fprintf(stderr, "our reader refused the sound archive\n");
        return 1;
    }
    std::string name;
    while (std::getline(std::cin, name))
        std::printf("%x\n", csar.find(name));
    return 0;
}
