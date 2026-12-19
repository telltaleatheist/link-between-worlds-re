// The test side of nn::gr::Shader::setUp (tests/differential/test_gr_shader.py). Each line of stdin is one case:
//   vertex geometry object work binary
// (the indices in hex, the 0x104-byte object, the work buffer and the shader binary in hex). Each answer is the object
// as the original leaves its 0x104 bytes and the work buffer: the fields setUp writes over the object's own bytes, its
// pointers as offsets (into the binary for the shaders and the code, into the work buffer for the rest), the form
// the test turns the original's addresses into.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "game/sdk/gr_shader.h"

namespace {

std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> v;
    for (size_t k = 0; k + 1 < s.size(); k += 2)
        v.push_back(uint8_t(std::strtoul(s.substr(k, 2).c_str(), nullptr, 16)));
    return v;
}

void put32(std::vector<uint8_t>& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b[at + i] = uint8_t(v >> (8 * i));
}

uint32_t from(const void* p, const void* base) {
    return uint32_t(static_cast<const uint8_t*>(p) - static_cast<const uint8_t*>(base));
}

void hex(const uint8_t* p, size_t n) {
    static const char d[] = "0123456789abcdef";
    std::string s(2 * n, '0');
    for (size_t i = 0; i < n; ++i) {
        s[2 * i] = d[p[i] >> 4];
        s[2 * i + 1] = d[p[i] & 15];
    }
    std::fputs(s.c_str(), stdout);
}

}  // namespace

int main() {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    std::string vs, gs, os, ws, bs;
    while (std::cin >> vs >> gs >> os >> ws >> bs) {
        std::vector<uint8_t> object = unhex(os), workBytes = unhex(ws), binary = unhex(bs);
        std::vector<uint32_t> work((workBytes.size() + 3) / 4);
        std::memcpy(work.data(), workBytes.data(), workBytes.size());
        nn::gr::Shader s;
        s.mA0 = object[0xA0];
        s.setUp(binary.data(), binary.size(), int32_t(std::strtoul(vs.c_str(), nullptr, 16)),
                int32_t(std::strtoul(gs.c_str(), nullptr, 16)), work.data(), work.size());

        put32(object, 0x00, uint32_t(s.vertexIndex));
        put32(object, 0x04, uint32_t(s.geometryIndex));
        put32(object, 0x08, s.m8);
        object[0x0C] = s.count;
        for (uint32_t i = 0; i < s.count; ++i)
            put32(object, 0x10 + 4 * i, from(s.dvle[i], binary.data()));
        put32(object, 0x90, from(s.code, binary.data()));
        put32(object, 0x94, s.codeWords);
        put32(object, 0x98, from(s.descriptors, work.data()));
        put32(object, 0x9C, s.descriptorCount);
        object[0xA0] = s.mA0;
        put32(object, 0xA4, s.boolMask[0]);
        put32(object, 0xA8, s.boolMask[1]);
        const uint32_t* const pointers[] = {s.outputCommands, s.pairWords,       s.constantCommands, s.constantWords,
                                            nullptr,          s.constantOffsets, s.pairIndex,        s.pairOffsets};
        for (uint32_t i = 0; i < 8; ++i)
            put32(object, 0xAC + 4 * i, pointers[i] ? from(pointers[i], work.data()) : s.geometryCount);

        std::memcpy(workBytes.data(), work.data(), workBytes.size());
        hex(object.data(), object.size());
        std::fputc(' ', stdout);
        hex(workBytes.data(), workBytes.size());
        std::fputc('\n', stdout);
    }
    return 0;
}
