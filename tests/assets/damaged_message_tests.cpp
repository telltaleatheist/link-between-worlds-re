// Damaged message files (src/game/message/lms.cpp): each number of a file that can lead out of it, changed so that it
// does, stops at the original's own read (FIX (A), docs/fixes.md), and no changed or cut file is read outside its bytes.
// Every file is made up here. Each lies in a block of exactly its size, so the address sanitizer sees any other read.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "game/common/not_ported.h"
#include "game/message/lms.h"
#include "tests/native/quiet_faults.h"

namespace {
struct Stop {
    uint32_t address;
};
}  // namespace

namespace albw {
void originalFaults(uint32_t address, const char*) { throw Stop{address}; }   // the program's own ends it
}  // namespace albw

namespace {

using namespace albw;
using Bytes = std::vector<uint8_t>;

int checks, failures;

void check(bool ok, const std::string& what) {
    ++checks;
    if (!ok) {
        ++failures;
        std::printf("FAILED %s\n", what.c_str());
    }
}

std::vector<void*> gBlocks;
void* take(uint32_t, std::size_t n) {
    gBlocks.push_back(std::malloc(n));
    return gBlocks.back();
}
void giveBack(void*) {}   // all at once, after a file's last use: a stop leaves them where they are

void put(Bytes& b, uint32_t v, int n = 4) {
    for (int i = 0; i < n; ++i)
        b.push_back(uint8_t(v >> 8 * i));
}

struct Part {
    const char* type;
    Bytes data;
};

// A file: its 0x20-byte header, then each section's 0x10-byte header and data, padded to 16 bytes but for the last.
Bytes file(int encoding, const std::vector<Part>& parts) {
    Bytes b(0x20);
    std::memcpy(b.data(), "MsgStdBn", 8);
    b[12] = uint8_t(encoding);
    b[14] = uint8_t(parts.size());
    for (const Part& p : parts) {
        b.resize((b.size() + 15) & ~std::size_t(15));
        for (int i = 0; i < 4; ++i)
            b.push_back(uint8_t(p.type[i]));
        put(b, uint32_t(p.data.size()));
        b.resize(b.size() + 8);
        b.insert(b.end(), p.data.begin(), p.data.end());
    }
    const uint32_t size = uint32_t(b.size());
    std::memcpy(&b[18], &size, 4);
    return b;
}

// One bucket of labels "ab" (text 0) and "abc" (text 1).
Bytes labels() {
    Bytes b;
    for (uint32_t v : {1u, 2u, 12u})
        put(b, v);
    for (const char* l : {"ab", "abc"}) {
        put(b, uint32_t(std::strlen(l)), 1);
        b.insert(b.end(), l, l + std::strlen(l));
        put(b, l[2] ? 1 : 0);
    }
    return b;
}

// Text 0 is a letter, a tag with a letter's parameters and an end tag; text 1 a letter. Each ends in a 0.
Bytes texts(int encoding) {
    const int unit = 1 << encoding;
    Bytes t;
    put(t, 'A', unit), put(t, 0xE, unit), put(t, 1, 2), put(t, 2, 2), put(t, uint32_t(unit), 2), put(t, 'x', unit);
    const std::size_t at = t.size();
    put(t, 0xF, unit), t.resize(at + 6), put(t, 0, unit);
    const uint32_t second = uint32_t(t.size());
    put(t, 'B', unit), put(t, 0, unit);
    Bytes b;
    for (uint32_t v : {2u, 12u, 12u + second})
        put(b, v);
    b.insert(b.end(), t.begin(), t.end());
    return b;
}

Bytes message(int encoding) { return file(encoding, {{"LBL1", labels()}, {"TXT2", texts(encoding)}}); }

Bytes words(std::initializer_list<uint32_t> v) {
    Bytes b;
    for (uint32_t w : v)
        put(b, w);
    return b;
}

// The file in a block of its own size, and what one use of it does: the address it stops at, 0 for none.
template <class Use>
uint32_t stopOf(const Bytes& b, Use use) {
    const std::unique_ptr<uint8_t[]> block(new uint8_t[b.size()]);
    std::copy(b.begin(), b.end(), block.get());
    lms::setAllocator(take, giveBack);
    uint32_t at = 0;
    try {
        use(block.get(), uint32_t(b.size()));
    } catch (const Stop& s) {
        at = s.address;
    }
    for (void* p : gBlocks)
        std::free(p);
    gBlocks.clear();
    return at;
}

uint32_t messageStop(const Bytes& b, const char* only = nullptr) {
    return stopOf(b, [only](const uint8_t* data, uint32_t size) {
        lms::Message* const m = lms::initMessage(data, size);
        for (const char* l : {"ab", "abc", "abd", "", "b"})
            if (!only || !std::strcmp(only, l))
                lms::labelIndex(*m, l);
        const int32_t n = lms::textCount(*m);
        for (int32_t i = 0; i < n; ++i)
            lms::textLength(*m, i);
        lms::close(m);
    });
}

uint32_t projectStop(const Bytes& b) {
    return stopOf(b, [](const uint8_t* data, uint32_t size) {
        lms::Project* const p = lms::initProject(data, size);
        uint8_t c[4];
        for (int32_t i = 0, n = int32_t(lms::colorCount(*p)); i < n; ++i)
            lms::color(*p, i, c);
        for (int32_t i = 0, n = int32_t(lms::styleCount(*p)); i < n; ++i)
            lms::styleWord00(*p, uint32_t(i)), lms::styleWord04(*p, uint32_t(i)), lms::styleWord08(*p, uint32_t(i)),
                lms::styleWord0C(*p, uint32_t(i));
        for (int32_t i = 0, n = int32_t(lms::attributeCount(*p)); i < n; ++i)
            lms::attributeType(*p, i), lms::attributeOffset(*p, i);
        lms::sourceCount(*p);
        lms::close(p);
    });
}

void is(uint32_t got, uint32_t want, const char* what) {
    char line[200];
    std::snprintf(line, sizeof line, "%s: stopped at %08X, not %08X", what, unsigned(got), unsigned(want));
    check(got == want, line);
}

Bytes with(Bytes b, std::size_t at, uint32_t v, int n = 4) {
    std::memcpy(&b[at], &v, std::size_t(n));
    return b;
}

Bytes cut(Bytes b, std::size_t n) {
    b.resize(n);
    return b;
}

constexpr std::size_t kLabels = 0x30, kTexts = 0x60;   // where message()'s two sections' data start

void stops() {
    const Bytes good = message(1);
    is(messageStop(good), 0, "a good file");
    is(messageStop(cut(good, 12)), 0x0011F084, "cut before its encoding");
    is(messageStop(cut(good, 15)), 0x0011F094, "cut in its section count");
    is(messageStop(cut(good, 21)), 0x0011F0B8, "cut in its size");
    for (uint32_t k = 0; k < 4; ++k)
        is(messageStop(cut(good, 0x20 + k)), 0x0011F0F4 + 0x10 * k, "cut in a section's type");
    is(messageStop(cut(good, 0x27)), 0x0011F134, "cut in a section's size");
    is(messageStop(cut(good, 0x29)), 0x0011F14C, "cut in a section's half-word");
    is(messageStop(with(good, 14, 3, 2)), 0x0011F0F4, "one section more than it has");
    is(messageStop(with(good, 0x24, 0x10000)), 0x0011F0F4, "a section's size past its end");
    is(messageStop(with(good, 18, 0xFFFFFFFF)), 0, "a header that says it is longer");

    is(messageStop(cut(file(1, {{"LBL1", labels()}}), kLabels + 3)), 0x0011EBEC, "cut in its bucket count");
    is(messageStop(with(good, kLabels, 0)), 0x0011EC0C, "no buckets");
    is(messageStop(cut(file(1, {{"LBL1", labels()}}), kLabels + 7)), 0x0011EC0C, "cut in a bucket's count");
    is(messageStop(cut(file(1, {{"LBL1", labels()}}), kLabels + 11)), 0x0011EC10, "cut in a bucket's place");
    is(messageStop(with(good, kLabels + 8, 0x10000)), 0x0011EC24, "a bucket's place past its end");
    is(messageStop(with(good, kLabels + 4, 0x10000), "b"), 0x0011EC24, "more labels than it has");
    const Bytes one = file(1, {{"LBL1", labels()}});
    is(messageStop(cut(one, kLabels + 13), "ab"), 0x0011F230, "cut in a label's first pair");
    is(messageStop(cut(one, kLabels + 14), "ab"), 0x0011F248, "cut in its second letter");
    is(messageStop(cut(one, kLabels + 18), "ab"), 0x0011EC5C, "cut in a label's number");
    is(messageStop(cut(one, kLabels + 20), "abc"), 0x0011F20C, "cut in an odd label's first letter");

    is(messageStop(cut(file(1, {{"TXT2", texts(1)}}), 0x33)), 0x0011EC94, "cut in its text count");
    is(messageStop(with(good, kTexts, 0x1000)), 0x0011ED34, "more texts than it has");
    is(messageStop(cut(file(1, {{"TXT2", texts(1)}}), 0x36)), 0x0011EB70, "cut in a text's place");
    is(messageStop(with(good, kTexts + 4, 0x10000)), 0x0011ED34, "a text's place past its end");
    is(messageStop(with(good, kTexts + 4, 0u - 0x10000)), 0x0011ED34, "a text's place before its start");
    is(messageStop(with(good, kTexts + 4, 0u - uint32_t(kTexts - 14))), 0, "a text's place back in its header");
    static constexpr uint32_t kRead[] = {0x0011ED00, 0x0011ED34, 0x0011ED68}, kSize[] = {0x0011ED24, 0x0011ED58, 0x0011ED8C};
    for (int e = 0; e < 3; ++e) {
        const std::size_t unit = std::size_t(1) << e, tag = kTexts + 12 + unit;
        const Bytes b = message(e);
        is(messageStop(b), 0, "a good file in each encoding");
        is(messageStop(cut(b, b.size() - 1)), kRead[e], "a text cut before its 0");
        is(messageStop(with(b, tag + unit + 4, 0xFFFF, 2)), kRead[e], "a tag longer than the file");
        is(messageStop(cut(file(e, {{"TXT2", texts(e)}}), 0x30 + 12 + unit + unit + 5)), kSize[e], "cut in a tag's size");
    }

    const Bytes color = file(1, {{"CLR1", words({2, 0x11223344, 0x55667788})}});
    is(projectStop(color), 0, "good colors");
    is(projectStop(cut(color, 0x33)), 0x0011E838, "cut in the color count");
    for (uint32_t k = 0; k < 4; ++k)
        is(projectStop(cut(color, 0x38 + k)), 0x0011E7FC + 8 * k, "cut in a color");
    is(projectStop(with(color, 0x30, 0x7FFFFFFF)), 0x0011E7FC, "more colors than it has");
    const Bytes style = file(1, {{"SYL3", words({1, 1, 2, 3, 4})}});
    is(projectStop(style), 0, "a good style");
    is(projectStop(cut(style, 0x33)), 0x0011EB38, "cut in the style count");
    static constexpr uint32_t kStyle[] = {0x0011EB14, 0x0011EA94, 0x0011E9D4, 0x0011E758};
    for (uint32_t k = 0; k < 4; ++k)
        is(projectStop(cut(style, 0x37 + 4 * k)), kStyle[k], "cut in a style's word");
    const Bytes attribute = file(1, {{"ATI2", words({1, 7, 8})}});
    is(projectStop(attribute), 0, "a good attribute");
    is(projectStop(cut(attribute, 0x33)), 0x0011E6A8, "cut in the attribute count");
    is(projectStop(cut(attribute, 0x34)), 0x0011E718, "cut before an attribute's type");
    is(projectStop(cut(attribute, 0x3B)), 0x0011E6DC, "cut in an attribute's word");
    const Bytes source = file(1, {{"CTI1", words({3})}});
    is(projectStop(source), 0, "a good source count");
    is(projectStop(cut(source, 0x33)), 0x0011E890, "cut in the source count");
}

// Every cut, and every byte set to each of six values: the sanitizer ends the program at a read outside the file.
void sweep() {
    const Bytes project = file(1, {{"CLR1", words({2, 1, 2})}, {"SYL3", words({1, 1, 2, 3, 4})}, {"ATI2", words({1, 7, 8})},
                                   {"CTI1", words({3})}});
    int used = 0, stopped = 0;
    const auto all = [&](const Bytes& b, uint32_t (*stop)(const Bytes&)) {
        const auto one = [&](const Bytes& changed) { ++used, stopped += stop(changed) != 0; };
        for (std::size_t n = 0; n < b.size(); ++n)
            one(cut(b, n));
        for (std::size_t i = 0; i < b.size(); ++i)
            for (uint32_t v : {0x00u, 0x01u, 0x0Eu, 0x7Fu, 0x80u, 0xFFu})
                one(with(b, i, v, 1));
    };
    for (int e = 0; e < 4; ++e)
        all(e < 3 ? message(e) : with(message(1), 12, 3, 1), [](const Bytes& b) { return messageStop(b); });
    all(project, [](const Bytes& b) { return projectStop(b); });
    check(used > 3000 && stopped > 500 && stopped < used, "the sweep used " + std::to_string(used) + " files, stopped " +
                                                              std::to_string(stopped));
    std::printf("swept %d files, %d stopped\n", used, stopped);
}

}  // namespace

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const std::string name = argc > 1 ? argv[1] : "";
    if (name == "stops")
        stops();
    else if (name == "sweep")
        sweep();
    else
        return 2;
    std::printf("damaged_message_tests: %d checks, %d failed\n", checks, failures);
    return failures != 0;
}
