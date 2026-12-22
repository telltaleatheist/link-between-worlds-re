// LibMessageStudio as the game links it (the C library at 0x0011E674 to 0x0011F274): the message project (.msbp)
// and message (.msbt) files' headers and section tables, and the getters the message manager reads them through
// (docs/messages.md, "The message manager at start-up"). The library's names follow its own section names; it keeps
// no type names in the binary.
#ifndef ALBW_GAME_MESSAGE_LMS_H
#define ALBW_GAME_MESSAGE_LMS_H

#include <cstddef>
#include <cstdint>

namespace albw {
namespace lms {

// The library's allocator (two words at 0x007166D8): what it allocates with and frees with. `size3ds` is the
// original's size; `hostSize` ours.
using AllocFn = void* (*)(uint32_t size3ds, std::size_t hostSize);
using FreeFn = void (*)(void* block);
// 0x0011F054
void setAllocator(AllocFn alloc, FreeFn free);
void* alloc(uint32_t size3ds, std::size_t hostSize);   // 0x0011F1D8
void free(void* block);                                  // 0x0011F188

// A section's entry in a file's table (0x10 bytes): its data (past its 16-byte header), its four-letter type, its size
// and the half-word at its header's +8.
struct Section {
    const uint8_t* data;   // +0x00
    char type[4];          // +0x04
    uint32_t size;         // +0x08
    uint16_t m0C;          // +0x0C
};

// What the project's and the message's objects start with (0x0011F064 fills it).
struct Binary {
    const uint8_t* data = nullptr;   // +0x00: the file
    uint32_t fileSize = 0;           // +0x04: the header's +0x12 (no reader here uses it)
    uint8_t encoding = 0;            // +0x08: the header's +0x0C
    uint16_t sectionCount = 0;       // +0x0A: the header's +0x0E
    Section* sections = nullptr;     // +0x0C: sectionCount entries from the library's allocator, null for none
    uint32_t size = 0;               // ours: the bytes the file really has, which every read of it stays inside
};

// A message project (0x40 bytes): each section's place in the table, -1 when the file has none.
struct Project : Binary {
    static constexpr uint32_t k3dsSize = 0x40;
    int32_t clb1 = 0;   // +0x10
    int32_t clr1 = 0;   // +0x14: the colors
    int32_t alb1 = 0;   // +0x18
    int32_t ati2 = 0;   // +0x1C: the attributes
    int32_t ali2 = 0;   // +0x20
    int32_t tgg2 = 0;   // +0x24
    int32_t tag2 = 0;   // +0x28
    int32_t tgp2 = 0;   // +0x2C
    int32_t tgl2 = 0;   // +0x30
    int32_t syl3 = 0;   // +0x34: the styles
    int32_t slb1 = 0;   // +0x38
    int32_t cti1 = 0;   // +0x3C: the source files
};

// A message file (0x20 bytes).
struct Message : Binary {
    static constexpr uint32_t k3dsSize = 0x20;
    int32_t lbl1 = 0;   // +0x10
    int32_t txt2 = 0;   // +0x14: the texts
    int32_t atr1 = 0;   // +0x18
    int32_t tsy1 = 0;   // +0x1C
};

// 0x0011F064: the header read into `b` (whose data and size are set) and its section table made: entries from the file's
// +0x20, each section's next at its end rounded up to 16 bytes.
void readHeader(Binary& b);
// 0x0011F2BC: the place of the first section of `type` (four letters), -1 for none.
int32_t findSection(const Binary& b, const char* type);

// A file of `size` bytes. FIX (A): a read that would leave the file, here or in the getters below, stops at the
// original's instruction (docs/fixes.md).
Project* initProject(const uint8_t* data, uint32_t size);   // 0x0011EED0
Message* initMessage(const uint8_t* data, uint32_t size);   // 0x0011EE2C
// 0x0011E674: the section table freed, then the object (a message's or a project's, the same code).
void close(Binary* b);

// A message's text count: the TXT2 section's first word, -1 when it has none (0x0011EC80).
int32_t textCount(const Message& m);
// 0x0011EBA8: the text number of the message labelled `label` (LBL1's hash table: 0x0011F198 picks the bucket, then
// length and characters), -1 when no label is it, -2 when the file has no LBL1.
int32_t labelIndex(const Message& m, const char* label);
// 0x0011EB40: text `i` of TXT2 (in the file's encoding), null past the count (compared signed) or with no TXT2.
const uint8_t* text(const Message& m, int32_t i);
// 0x0011EC9C: the bytes text `i` takes before its 0, its tags (0x0E, stepped over by their parameters' size, and 0x0F)
// counted whole; -1 with no such text, or in an encoding that is none of 0 (bytes), 1 (UTF-16) and 2 (UTF-32).
int32_t textLength(const Message& m, int32_t i);

// The project's getters, each -1 or the like for a place past the section's count or a missing section.
uint32_t colorCount(const Project& p);                                // 0x0011E824: 0 with no CLR1
int32_t color(const Project& p, int32_t i, uint8_t out[4]);           // 0x0011E7CC: 0, -1 past the count, -5 no CLR1
uint32_t attributeCount(const Project& p);                            // 0x0011E694: 0 with no ATI2
uint8_t attributeType(const Project& p, int32_t i);                   // 0x0011E6EC: 0xFF for none
int32_t attributeOffset(const Project& p, int32_t i);                 // 0x0011E6B0
uint32_t styleCount(const Project& p);                                // 0x0011EB24: 0 with no SYL3
// A style's four words (SYL3, 16 bytes each), -1 past the count or with no SYL3; +0x08 and +0x0C give -11 for a -1.
int32_t styleWord00(const Project& p, uint32_t i);                    // 0x0011EAE8
int32_t styleWord04(const Project& p, uint32_t i);                    // 0x0011EA68
int32_t styleWord08(const Project& p, uint32_t i);                    // 0x0011E9A4
int32_t styleWord0C(const Project& p, uint32_t i);                    // 0x0011E728
int32_t sourceCount(const Project& p);                                // 0x0011E87C: CTI1's first word, -1 with none

}  // namespace lms
}  // namespace albw

#endif
