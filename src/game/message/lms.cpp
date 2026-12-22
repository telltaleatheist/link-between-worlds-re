// LibMessageStudio's file headers and getters (lms.h), decompiled by hand.
#include "game/message/lms.h"

#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/common/record_leaves.h"

namespace albw {
namespace lms {

namespace {

AllocFn sAlloc;   // 0x007166D8
FreeFn sFree;     // 0x007166DC

uint32_t u32At(const uint8_t* p) {   // the header's +0x12 is read unaligned, as the ARM11 reads it
    uint32_t v;
    std::memcpy(&v, p, 4);
    return v;
}

uint16_t u16At(const uint8_t* p) {
    uint16_t v;
    std::memcpy(&v, p, 2);
    return v;
}

// The file's `n` bytes from `offset`, which the instruction at `address` reads. An offset wraps at 32 bits, as the
// original's addresses do, so one made of a file's own numbers may lead back into the file.
const uint8_t* bytesAt(const Binary& b, uint32_t offset, uint32_t n, uint32_t address) {
    if (offset > b.size || b.size - offset < n)   // FIX (A): docs/fixes.md
        originalFaults(address, "a message file is damaged: a number in it leads past its end");
    return b.data + offset;
}

uint32_t wordAt(const Binary& b, uint32_t offset, uint32_t address) { return u32At(bytesAt(b, offset, 4, address)); }

// Where a section's data starts in its file.
uint32_t sectionAt(const Binary& b, int32_t index) { return uint32_t(b.sections[index].data - b.data); }

// 0x0011F1E8: whether `n` characters agree, compared as signed bytes (its odd first character alone, then by pairs).
bool sameChars(const char* a, const char* b, int32_t n) {
    for (int32_t i = 0; i < n; ++i)
        if (static_cast<int8_t>(a[i]) != static_cast<int8_t>(b[i]))
            return false;
    return true;
}

// The same with the second text in a file, each character read only when those before it agree.
bool sameCharsIn(const Binary& b, const char* a, uint32_t offset, uint32_t n) {
    const uint32_t odd = n & 1;
    for (uint32_t i = 0; i < n; ++i) {
        const uint32_t reader = i < odd ? 0x0011F20C : (i - odd) & 1 ? 0x0011F248 : 0x0011F230;
        if (static_cast<uint8_t>(a[i]) != *bytesAt(b, offset + i, 1, reader))
            return false;
    }
    return true;
}

}  // namespace

// 0x0011F054
void setAllocator(AllocFn alloc_, FreeFn free_) {
    sAlloc = alloc_;
    sFree = free_;
}

// 0x0011F1D8
void* alloc(uint32_t size3ds, std::size_t hostSize) {
    if (!sAlloc)
        originalFaults(0, "LibMessageStudio's allocator called with none set: a call to address 0");
    return sAlloc(size3ds, hostSize);
}

// 0x0011F188
void free(void* block) {
    if (!sFree)
        originalFaults(0, "LibMessageStudio's free called with none set: a call to address 0");
    sFree(block);
}

// 0x0011F064
void readHeader(Binary& b) {
    b.encoding = *bytesAt(b, 12, 1, 0x0011F084);
    b.sectionCount = u16At(bytesAt(b, 14, 2, 0x0011F094));
    b.sections = nullptr;
    if (b.sectionCount) {
        b.sections = static_cast<Section*>(alloc(uint32_t(b.sectionCount) << 4, sizeof(Section) * b.sectionCount));
        if (!b.sections)   // FIX (A): docs/fixes.md
            originalFaults(0x0011F0E4, "no room for a message file's section table: written through null");
    }
    b.fileSize = wordAt(b, 18, 0x0011F0B8);
    uint32_t at = 0x20;
    for (uint32_t i = 0; i < b.sectionCount; ++i) {
        Section& s = b.sections[i];
        s.data = b.data + uint32_t(at + 0x10);
        for (uint32_t k = 0; k < 4; ++k)
            s.type[k] = static_cast<char>(*bytesAt(b, at + k, 1, 0x0011F0F4 + 0x10 * k));
        s.size = wordAt(b, at + 4, 0x0011F134);
        s.m0C = u16At(bytesAt(b, at + 8, 2, 0x0011F14C));
        at = (s.size + at + 0x10 + 0xF) & ~0xFu;
    }
}

// 0x0011F2BC
int32_t findSection(const Binary& b, const char* type) {
    for (uint16_t i = 0; i < b.sectionCount; ++i)
        if (sameChars(b.sections[i].type, type, 4))
            return i;
    return -1;
}

// 0x0011EED0
Project* initProject(const uint8_t* data, uint32_t size) {
    void* block = alloc(Project::k3dsSize, sizeof(Project));
    if (!block)   // FIX (A): docs/fixes.md
        originalFaults(0x0011EEE8, "no room for the message project's object: written through null");
    Project* p = new (block) Project;
    p->data = data;
    p->size = size;
    readHeader(*p);
    p->clr1 = findSection(*p, "CLR1");
    p->clb1 = findSection(*p, "CLB1");
    p->ati2 = findSection(*p, "ATI2");
    p->alb1 = findSection(*p, "ALB1");
    p->ali2 = findSection(*p, "ALI2");
    p->tgg2 = findSection(*p, "TGG2");
    p->tag2 = findSection(*p, "TAG2");
    p->tgp2 = findSection(*p, "TGP2");
    p->tgl2 = findSection(*p, "TGL2");
    p->syl3 = findSection(*p, "SYL3");
    p->slb1 = findSection(*p, "SLB1");
    p->cti1 = findSection(*p, "CTI1");
    return p;
}

// 0x0011EE2C
Message* initMessage(const uint8_t* data, uint32_t size) {
    void* block = alloc(Message::k3dsSize, sizeof(Message));
    if (!block)   // FIX (A): docs/fixes.md
        originalFaults(0x0011EE44, "no room for a message file's object: written through null");
    Message* m = new (block) Message;
    m->data = data;
    m->size = size;
    readHeader(*m);
    m->lbl1 = findSection(*m, "LBL1");
    m->txt2 = findSection(*m, "TXT2");
    m->atr1 = findSection(*m, "ATR1");
    m->tsy1 = findSection(*m, "TSY1");
    return m;
}

// 0x0011E674
void close(Binary* b) {
    if (b->sections)
        free(b->sections);
    free(b);
}

// 0x0011EC80
int32_t textCount(const Message& m) {
    if (m.txt2 == -1)
        return -1;
    return int32_t(wordAt(m, sectionAt(m, m.txt2), 0x0011EC94));
}

// 0x0011EBA8
int32_t labelIndex(const Message& m, const char* label) {
    if (m.lbl1 == -1)
        return -2;
    int32_t length = 0;
    while (label[length])
        ++length;
    const uint32_t s = sectionAt(m, m.lbl1);
    const uint32_t bucket =
        string_hash_mod(reinterpret_cast<const int8_t*>(label), wordAt(m, s, 0x0011EBEC));   // 0x0011F198
    const uint32_t n = wordAt(m, s + 4 + 8 * bucket, 0x0011EC0C);
    uint32_t at = s + wordAt(m, s + 8 + 8 * bucket, 0x0011EC10);
    for (uint32_t i = 0; i < n; ++i) {   // each a length, that many characters (no 0) and its number, unaligned
        const uint32_t size = *bytesAt(m, at, 1, 0x0011EC24);
        if (int32_t(size) == length && sameCharsIn(m, label, at + 1, size))   // 0x0011F1E8
            return int32_t(wordAt(m, at + 1 + size, 0x0011EC5C));
        at += size + 5;
    }
    return -1;
}

// 0x0011EB40
const uint8_t* text(const Message& m, int32_t i) {
    if (m.txt2 == -1)
        return nullptr;
    const uint32_t s = sectionAt(m, m.txt2);
    if (int32_t(wordAt(m, s, 0x0011EB54)) <= i)
        return nullptr;
    return m.data + uint32_t(s + wordAt(m, s + 4 + 4 * uint32_t(i), 0x0011EB70));   // read by whoever asked, inside the file
}

// 0x0011EC9C. An end tag takes 6 bytes in every encoding.
int32_t textLength(const Message& m, int32_t i) {
    const uint8_t* const start = text(m, i);
    if (!start || m.encoding > 2)
        return -1;
    static constexpr uint32_t kRead[] = {0x0011ED00, 0x0011ED34, 0x0011ED68}, kSizeRead[] = {0x0011ED24, 0x0011ED58, 0x0011ED8C};
    const uint32_t unit = 1u << m.encoding, first = uint32_t(start - m.data);
    for (uint32_t at = first;;) {
        const uint8_t* const p = bytesAt(m, at, unit, kRead[m.encoding]);
        const uint32_t c = unit == 1 ? *p : unit == 2 ? u16At(p) : u32At(p);
        if (c == 0)
            return int32_t(at - first);
        if (c == 0xE)   // its group and type, half-words, then its parameters' size
            at += unit + 4 + 2 + u16At(bytesAt(m, at + unit + 4, 2, kSizeRead[m.encoding]));
        else
            at += c == 0xF ? 6 : unit;
    }
}

// 0x0011E824
uint32_t colorCount(const Project& p) { return p.clr1 == -1 ? 0 : wordAt(p, sectionAt(p, p.clr1), 0x0011E838); }

// 0x0011E7CC
int32_t color(const Project& p, int32_t i, uint8_t out[4]) {
    if (p.clr1 == -1)
        return -5;
    const uint32_t s = sectionAt(p, p.clr1);
    if (int32_t(wordAt(p, s, 0x0011E7E4)) <= i)
        return -1;
    for (uint32_t k = 0; k < 4; ++k)
        out[k] = *bytesAt(p, s + 4 + 4 * uint32_t(i) + k, 1, 0x0011E7FC + 8 * k);
    return 0;
}

// 0x0011E694
uint32_t attributeCount(const Project& p) { return p.ati2 == -1 ? 0 : wordAt(p, sectionAt(p, p.ati2), 0x0011E6A8); }

// 0x0011E6EC
uint8_t attributeType(const Project& p, int32_t i) {
    if (p.ati2 == -1)
        return 0xFF;
    const uint32_t s = sectionAt(p, p.ati2);
    if (int32_t(wordAt(p, s, 0x0011E700)) <= i)
        return 0xFF;
    return *bytesAt(p, s + 4 + 8 * uint32_t(i), 1, 0x0011E718);
}

// 0x0011E6B0
int32_t attributeOffset(const Project& p, int32_t i) {
    if (p.ati2 == -1)
        return -1;
    const uint32_t s = sectionAt(p, p.ati2);
    if (int32_t(wordAt(p, s, 0x0011E6C4)) <= i)
        return -1;
    return int32_t(wordAt(p, s + 4 + 8 * uint32_t(i) + 4, 0x0011E6DC));
}

// 0x0011EB24
uint32_t styleCount(const Project& p) { return p.syl3 == -1 ? 0 : wordAt(p, sectionAt(p, p.syl3), 0x0011EB38); }

namespace {

// The four style getters' common part: the style's word at `off`, or -1 past the count (compared unsigned) or with no
// SYL3; a -1 in the file gives `none`. The getter reads the count at `countReader` and the word at `reader`.
int32_t styleWord(const Project& p, uint32_t i, uint32_t off, int32_t none, uint32_t countReader, uint32_t reader) {
    if (p.syl3 == -1)
        return -1;
    const uint32_t s = sectionAt(p, p.syl3);
    if (wordAt(p, s, countReader) <= i)
        return -1;
    const int32_t v = int32_t(wordAt(p, s + 4 + 16 * i + off, reader));
    return v == -1 ? none : v;
}

}  // namespace

// 0x0011EAE8
int32_t styleWord00(const Project& p, uint32_t i) { return styleWord(p, i, 0, -1, 0x0011EAFC, 0x0011EB14); }

// 0x0011EA68
int32_t styleWord04(const Project& p, uint32_t i) { return styleWord(p, i, 4, -1, 0x0011EA7C, 0x0011EA94); }

// 0x0011E9A4
int32_t styleWord08(const Project& p, uint32_t i) { return styleWord(p, i, 8, -11, 0x0011E9B8, 0x0011E9D4); }

// 0x0011E728
int32_t styleWord0C(const Project& p, uint32_t i) { return styleWord(p, i, 0xC, -11, 0x0011E73C, 0x0011E758); }

// 0x0011E87C
int32_t sourceCount(const Project& p) { return p.cti1 == -1 ? -1 : int32_t(wordAt(p, sectionAt(p, p.cti1), 0x0011E890)); }

}  // namespace lms
}  // namespace albw
