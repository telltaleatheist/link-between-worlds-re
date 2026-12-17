// The two layouts side by side, for the differential tests of native classes (docs/native-objects.md, "Testing across
// two layouts"): an Image holds pieces of the original's memory as the 3DS laid it out, a PtrMap pairs each original
// object's 3DS address with our native object.
#ifndef ALBW_TESTS_OBJECTS_IMAGE_H
#define ALBW_TESTS_OBJECTS_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

[[noreturn]] inline void fail(const char* what, uint32_t addr) {
    std::fprintf(stderr, "objects_cli: %s at 0x%08X\n", what, addr);
    std::exit(2);
}

// Pieces of 3DS memory, each at its 3DS address. Words are little-endian, as the 3DS stores them; they are put
// together a byte at a time, so the host's byte order does not matter.
class Image {
public:
    std::map<uint32_t, std::vector<uint8_t>> regions;

    uint8_t* at(uint32_t addr, uint32_t n) {
        auto it = regions.upper_bound(addr);
        if (it != regions.begin()) {
            --it;
            if (addr >= it->first && addr - it->first + uint64_t(n) <= it->second.size())
                return &it->second[addr - it->first];
        }
        fail("an access outside the image", addr);
    }
    uint32_t u32(uint32_t a) {
        const uint8_t* p = at(a, 4);
        return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24;
    }
    uint8_t u8(uint32_t a) { return *at(a, 1); }
    float f32(uint32_t a) {
        const uint32_t w = u32(a);
        float f;
        std::memcpy(&f, &w, 4);
        return f;
    }
    void put_u32(uint32_t a, uint32_t v) {
        uint8_t* p = at(a, 4);
        p[0] = uint8_t(v);
        p[1] = uint8_t(v >> 8);
        p[2] = uint8_t(v >> 16);
        p[3] = uint8_t(v >> 24);
    }
    void put_u8(uint32_t a, uint8_t v) { *at(a, 1) = v; }
    void put_f32(uint32_t a, float f) {
        uint32_t w;
        std::memcpy(&w, &f, 4);
        put_u32(a, w);
    }
};

// The pairs (3DS address, native object). A native object made during the call (in a game heap) has the 3DS address
// its heap's original algorithm gave it.
class PtrMap {
public:
    void add(uint32_t addr, void* p) {
        to_host_[addr] = p;
        to_3ds_[p] = addr;
    }
    bool has(uint32_t addr) const { return to_host_.count(addr) != 0; }
    void* host(uint32_t addr) const {
        if (addr == 0)
            return nullptr;
        auto it = to_host_.find(addr);
        if (it == to_host_.end())
            fail("no native object for the address", addr);
        return it->second;
    }
    bool known(const void* p) const { return to_3ds_.count(p) != 0; }
    uint32_t addr(const void* p) const {
        if (!p)
            return 0;
        auto it = to_3ds_.find(p);
        if (it != to_3ds_.end())
            return it->second;
        return sead::Heap::address3ds(p);    // made in a game heap during the call
    }

private:
    std::map<uint32_t, void*> to_host_;
    std::map<const void*, uint32_t> to_3ds_;
};

}  // namespace objtest

#endif
