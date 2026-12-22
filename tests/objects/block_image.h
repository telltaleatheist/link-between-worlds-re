// Native objects written out in the 3DS layout, block by block, for the differential tests that compare every byte
// of what a call allocates (tests/objects/block_compare.py reads the original's side; docs/native-objects.md,
// "Testing across two layouts").
//
// Each class under test has a writer, `void write3ds(BlockImage&, const T&)` in the test's own file, that puts every
// member at its 3DS offset: integers and floats by value (floats by their bits), pointers through `ptr` (resolved
// once every block is written, so the order of writing doesn't matter), vtables and code addresses as the original's
// numbers. Every byte written is marked; the original's side marks the bytes the original wrote during the call, and
// both values and marks are compared, so a member only one side writes shows, and bytes neither writes (padding, the
// heap's memory as it was) are left out.
#ifndef ALBW_TESTS_OBJECTS_BLOCK_IMAGE_H
#define ALBW_TESTS_OBJECTS_BLOCK_IMAGE_H

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

#include "game/sead/heap.h"

namespace objtest {

class BlockImage {
public:
    // A place to write at: a 3DS address inside the image.
    class Writer {
    public:
        Writer(BlockImage* image, uint32_t at) : image_(image), at_(at) {}
        uint32_t address() const { return at_; }
        Writer sub(uint32_t off) const { return Writer(image_, at_ + off); }
        void u8(uint32_t off, uint8_t v) const { image_->put(at_ + off, v); }
        void u16(uint32_t off, uint16_t v) const {
            image_->put(at_ + off, uint8_t(v));
            image_->put(at_ + off + 1, uint8_t(v >> 8));
        }
        void u32(uint32_t off, uint32_t v) const {
            for (uint32_t i = 0; i < 4; ++i)
                image_->put(at_ + off + i, uint8_t(v >> (8 * i)));
        }
        void f32(uint32_t off, float f) const {
            uint32_t w;
            std::memcpy(&w, &f, 4);
            u32(off, w);
        }
        // A pointer member: the 3DS address of what it points at (a block written or a name), found when the image
        // is printed; null is 0. `space` keeps apart names whose host addresses coincide: an object and a member
        // at its start that is elsewhere on the 3DS (a list node after a vtable) take different spaces.
        void ptr(uint32_t off, const void* p, int space = 0) const {
            u32(off, 0);
            if (p)
                image_->fixups_.push_back({at_ + off, p, space});
        }
        // Bytes as they are (a string's characters, a buffer).
        void bytes(uint32_t off, const void* p, uint32_t n) const {
            for (uint32_t i = 0; i < n; ++i)
                image_->put(at_ + off + i, static_cast<const uint8_t*>(p)[i]);
        }

    private:
        BlockImage* image_;
        uint32_t at_;
    };

    // The block a native object was allocated as (its heap's 3DS address for it). Its bytes are listed even when
    // nothing is written into it.
    Writer block(const void* obj) {
        const uint32_t a = sead::Heap::address3ds(obj);
        blocks_[a];
        name(obj, a);
        return Writer(this, a);
    }
    // A piece of memory that is no heap block (a global): listed from its address like a block, so the original's
    // side reads the same bytes. A member of an object already written is reached with `sub` instead.
    Writer at(uint32_t addr3ds) {
        blocks_[addr3ds];
        return Writer(this, addr3ds);
    }
    // A host address something may point at, with its 3DS address: a member, an element of an array. A host address
    // named twice in one space with two 3DS addresses stops the program.
    void name(const void* host, uint32_t addr3ds, int space = 0) {
        auto it = names_.find({host, space});
        if (it != names_.end() && it->second != addr3ds) {
            std::fprintf(stderr, "block_image: one object named 0x%08X and 0x%08X\n", it->second, addr3ds);
            std::exit(2);
        }
        names_[{host, space}] = addr3ds;
    }
    bool has(uint32_t addr3ds) const { return blocks_.count(addr3ds) != 0; }
    // A byte an earlier write left at `a`, in memory given back since that the block `block` of `size` bytes now
    // holds: marked written unless the block's own writes cover it (the original's side marks every byte written
    // during the call, whatever held it then).
    void under(uint32_t block, uint32_t size, uint32_t a, uint8_t v) {
        auto it = blocks_.find(block);
        if (it == blocks_.end() || a < block || a >= block + size)
            return;
        std::vector<Byte>& bytes = it->second;
        const uint32_t off = a - block;
        if (off >= bytes.size())
            bytes.resize(off + 1);
        if (bytes[off].written)
            return;
        bytes[off].value = v;
        bytes[off].written = true;
    }

    // One line, the blocks in address order: "B<addr>:<bytes>:<marks>", the bytes in hex and a mark (1 or 0) for
    // each, from the block's start to its last byte written; a byte not written prints as 00 with a mark of 0. A
    // pointer to anything not written as a block or named stops the program, naming it.
    void print(std::ostream& out) {
        for (const Fixup& f : fixups_) {
            auto it = names_.find({f.target, f.space});
            if (it == names_.end()) {
                auto in = blocks_.upper_bound(f.at);   // the block it is in
                const uint32_t block = in == blocks_.begin() ? 0 : std::prev(in)->first;
                std::fprintf(stderr, "block_image: the pointer at 0x%08X (+0x%X of 0x%08X) is to nothing written or named\n",
                             f.at, f.at - block, block);
                std::exit(2);
            }
            const uint32_t v = it->second;
            for (uint32_t i = 0; i < 4; ++i)
                put(f.at + i, uint8_t(v >> (8 * i)));
        }
        fixups_.clear();
        bool first = true;
        for (auto& b : blocks_) {
            out << (first ? "" : " ") << 'B' << hexw(b.first) << ':';
            first = false;
            std::string bytes, marks;
            for (const Byte& c : b.second) {
                bytes += hex2(c.value);
                marks += c.written ? '1' : '0';
            }
            out << bytes << ':' << marks;
        }
    }

private:
    struct Byte {
        uint8_t value = 0;
        bool written = false;
    };
    struct Fixup {
        uint32_t at;
        const void* target;
        int space;
    };

    // A byte at a 3DS address, in the nearest block or piece at or below it.
    void put(uint32_t a, uint8_t v) {
        auto it = blocks_.upper_bound(a);
        if (it == blocks_.begin()) {
            std::fprintf(stderr, "block_image: a write at 0x%08X below every block\n", a);
            std::exit(2);
        }
        --it;
        std::vector<Byte>& bytes = it->second;
        const uint32_t off = a - it->first;
        if (off >= bytes.size())
            bytes.resize(off + 1);
        bytes[off].value = v;
        bytes[off].written = true;
    }
    static std::string hexw(uint32_t v) {
        char b[12];
        std::snprintf(b, sizeof b, "%x", v);
        return b;
    }
    static std::string hex2(uint8_t v) {
        char b[4];
        std::snprintf(b, sizeof b, "%02x", v);
        return b;
    }

    std::map<uint32_t, std::vector<Byte>> blocks_;
    std::map<std::pair<const void*, int>, uint32_t> names_;
    std::vector<Fixup> fixups_;
};

}  // namespace objtest

#endif
