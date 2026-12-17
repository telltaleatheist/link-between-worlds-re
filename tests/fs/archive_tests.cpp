// Tests of the archive readers (src/platform/fs/yaz0, sarc) and of paths into archives through GameFiles. Every archive and
// every compressed stream is made here from nothing (no game bytes), and every expected value is worked out by hand from the
// format: the streams are written item by item and the comments give the bytes and what they must decode to. The hash is
// computed in the test by its own loop, not by the code under test. `archive_tests local_dump` is the one local check against a
// real dump named by ALBW_DUMP: it opens every archive and prints counts only (not a registered test).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/fs/folders.h"
#include "../../src/platform/fs/game_files.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

#include "image_builder.h"
#include "../native/quiet_faults.h"

using namespace albw_fs;

// ---------------------------------------------------------------------------------------------------------- Yaz0 builder

struct Item { int kind; unsigned a, b; };   // kind 0 literal (a = byte), 1 two-byte match (a = distance, b = length), 2 three-byte match
static Item lit(unsigned c) { return {0, c, 0}; }
static Item ref2(unsigned dist, unsigned len) { return {1, dist, len}; }
static Item ref3(unsigned dist, unsigned len) { return {2, dist, len}; }

// header: "Yaz0", the size big-endian, eight zero bytes; then groups of a flag byte (bit 7 first, 1 = literal) and its items
static Bytes yaz0_stream(const std::vector<Item>& items, uint32_t declared) {
    Bytes out = {'Y', 'a', 'z', '0', (uint8_t)(declared >> 24), (uint8_t)(declared >> 16), (uint8_t)(declared >> 8), (uint8_t)declared, 0, 0, 0, 0, 0, 0, 0, 0};
    for (size_t i = 0; i < items.size(); i += 8) {
        uint8_t flags = 0;
        Bytes body;
        for (size_t k = 0; k < 8 && i + k < items.size(); k++) {
            const Item& it = items[i + k];
            if (it.kind == 0) {
                flags |= (uint8_t)(0x80 >> k);
                body.push_back((uint8_t)it.a);
            } else if (it.kind == 1) {
                body.push_back((uint8_t)(((it.b - 2) << 4) | ((it.a - 1) >> 8)));
                body.push_back((uint8_t)((it.a - 1) & 0xFF));
            } else {
                body.push_back((uint8_t)((it.a - 1) >> 8));
                body.push_back((uint8_t)((it.a - 1) & 0xFF));
                body.push_back((uint8_t)(it.b - 0x12));
            }
        }
        out.push_back(flags);
        out.insert(out.end(), body.begin(), body.end());
    }
    return out;
}
// every byte a literal
static Bytes yaz0_of(const Bytes& plain) {
    std::vector<Item> items;
    for (uint8_t c : plain) items.push_back(lit(c));
    return yaz0_stream(items, (uint32_t)plain.size());
}
static Yaz0Status unpack(const Bytes& s, Bytes* out, size_t max = 1u << 20) { return yaz0_decompress(s.data(), s.size(), max, out); }
static Bytes str(const char* s) { return Bytes(s, s + strlen(s)); }

// ---------------------------------------------------------------------------------------------------------- SARC builder

// The hash, by its own loop: h = h * key + the byte as a signed number.
static uint32_t th(const std::string& s, uint32_t key) {
    uint32_t h = 0;
    for (unsigned char c : s) h = h * key + (uint32_t)(int32_t)(int8_t)c;
    return h;
}
struct SE { std::string name; bool named = true; bool has_hash = false; uint32_t hash = 0; Bytes data; };
struct SOpt { bool be = false; uint32_t key = 0x65; uint32_t data_align = 0x10; uint32_t file_align = 4; };
struct SLay { size_t nodes = 0x20, sfnt = 0, names = 0, data = 0, total = 0; };
static void w16(Bytes& b, size_t o, uint32_t v, bool be) { if (be) { b[o] = (uint8_t)(v >> 8); b[o + 1] = (uint8_t)v; } else { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); } }
static void w32(Bytes& b, size_t o, uint32_t v, bool be) { w16(b, o, be ? v >> 16 : v & 0xFFFF, be); w16(b, o + 2, be ? v & 0xFFFF : v >> 16, be); }
static uint32_t rd32le(const Bytes& b, size_t o) { return get32(b, o); }
static uint32_t r32(const Bytes& b, size_t o, bool be) { return be ? (b[o] << 24) | (b[o + 1] << 16) | (b[o + 2] << 8) | b[o + 3] : rd32le(b, o); }

static Bytes build_sarc(std::vector<SE> es, const SOpt& op = SOpt(), SLay* lay_out = nullptr) {
    const bool be = op.be;
    for (SE& e : es) if (!e.has_hash) e.hash = th(e.name, op.key);
    std::stable_sort(es.begin(), es.end(), [](const SE& a, const SE& b) { return a.hash < b.hash; });
    SLay lay;
    lay.sfnt = lay.nodes + es.size() * 16;
    lay.names = lay.sfnt + 8;
    Bytes names;
    std::vector<uint32_t> name_off(es.size(), 0);
    for (size_t i = 0; i < es.size(); i++) {
        if (!es[i].named) continue;
        name_off[i] = (uint32_t)(names.size() / 4);
        for (char c : es[i].name) names.push_back((uint8_t)c);
        names.push_back(0);
        while (names.size() % 4) names.push_back(0);
    }
    lay.data = (lay.names + names.size() + op.data_align - 1) / op.data_align * op.data_align;
    Bytes data;
    std::vector<uint32_t> beg(es.size()), end(es.size());
    for (size_t i = 0; i < es.size(); i++) {
        while (data.size() % op.file_align) data.push_back(0);
        beg[i] = (uint32_t)data.size();
        data.insert(data.end(), es[i].data.begin(), es[i].data.end());
        end[i] = (uint32_t)data.size();
    }
    lay.total = lay.data + data.size();
    Bytes b(lay.total, 0);
    memcpy(&b[0], "SARC", 4);
    w16(b, 4, 0x14, be);
    b[6] = be ? 0xFE : 0xFF; b[7] = be ? 0xFF : 0xFE;
    w32(b, 8, (uint32_t)lay.total, be);
    w32(b, 12, (uint32_t)lay.data, be);
    w16(b, 16, 0x100, be);
    memcpy(&b[0x14], "SFAT", 4);
    w16(b, 0x18, 0xC, be);
    w16(b, 0x1A, (uint32_t)es.size(), be);
    w32(b, 0x1C, op.key, be);
    for (size_t i = 0; i < es.size(); i++) {
        size_t o = lay.nodes + i * 16;
        w32(b, o, es[i].hash, be);
        w32(b, o + 4, es[i].named ? 0x01000000u | name_off[i] : 0, be);
        w32(b, o + 8, beg[i], be);
        w32(b, o + 12, end[i], be);
    }
    memcpy(&b[lay.sfnt], "SFNT", 4);
    w16(b, lay.sfnt + 4, 8, be);
    memcpy(&b[lay.names], names.data(), names.size());
    memcpy(&b[lay.data], data.data(), data.size());
    if (lay_out) *lay_out = lay;
    return b;
}
static std::shared_ptr<const Bytes> share(const Bytes& b) { return std::make_shared<const Bytes>(b); }
static bool opens(const Bytes& b, Sarc* s = nullptr) { Sarc local; Sarc& t = s ? *s : local; return t.open(share(b)); }
static bool same(const Sarc& s, const std::string& name, const Bytes& want) {
    const SarcEntry* e = s.find(name);
    return e && e->size == want.size() && (want.empty() || !memcmp(s.data(*e), want.data(), want.size()));
}

// ---------------------------------------------------------------------------------------------------------- Yaz0 tests

static void test_yaz0_streams() {
    Bytes o;
    // three literals: flags 1110 0000 = E0, then 41 42 43
    CHECK(unpack(yaz0_stream({lit('A'), lit('B'), lit('C')}, 3), &o) == Yaz0Status::Ok && o == str("ABC"), "three literals");
    // A B then a match, distance 2 (stored 1), length 6 (stored 4): flags 1100 0000 = C0, bytes 41 42 40 01; copies overlap: ABABABAB
    Bytes s = yaz0_stream({lit('A'), lit('B'), ref2(2, 6)}, 8);
    CHECK(s[16] == 0xC0 && s[17] == 0x41 && s[19] == 0x40 && s[20] == 0x01 && s.size() == 21, "the stream is the bytes C0 41 42 40 01");
    CHECK(unpack(s, &o) == Yaz0Status::Ok && o == str("ABABABAB"), "an overlapping match repeats the bytes just made");
    // A then the three-byte form: bytes 00 00 and 05: distance 1, length 5 + 0x12 = 23: 24 A's
    s = yaz0_stream({lit('A'), ref3(1, 23)}, 24);
    CHECK(s[16] == 0x80 && s[18] == 0x00 && s[19] == 0x00 && s[20] == 0x05, "flags 80, then 41, 00 00 05");
    CHECK(unpack(s, &o) == Yaz0Status::Ok && o == Bytes(24, 'A'), "the three-byte match: length is the third byte plus 0x12");
    // the longest two-byte match is 17 (nibble F + 2), the shortest three-byte one is 18 (third byte 0)
    CHECK(unpack(yaz0_stream({lit('x'), ref2(1, 17)}, 18), &o) == Yaz0Status::Ok && o == Bytes(18, 'x'), "two-byte match of length 17");
    CHECK(unpack(yaz0_stream({lit('x'), ref3(1, 18)}, 19), &o) == Yaz0Status::Ok && o == Bytes(19, 'x'), "three-byte match of length 18");
    // a distance past 255 uses the nibble: 300 bytes of i % 251, then distance 257 (stored 256 = 0x100: b0 low nibble 1, b1 0), length 4
    std::vector<Item> it;
    Bytes want;
    for (int i = 0; i < 300; i++) { it.push_back(lit((unsigned)(i % 251))); want.push_back((uint8_t)(i % 251)); }
    it.push_back(ref2(257, 4));
    for (int i = 0; i < 4; i++) want.push_back(want[300 + i - 257]);   // bytes 43 44 45 46
    s = yaz0_stream(it, 304);
    CHECK(unpack(s, &o) == Yaz0Status::Ok && o == want && o[300] == 43 && o[303] == 46, "a 12-bit distance: the copy comes from 257 back (bytes 43 to 46)");
    // the flag byte is read again after eight items: nine literals are FF 31..38 80 39
    s = yaz0_stream({lit('1'), lit('2'), lit('3'), lit('4'), lit('5'), lit('6'), lit('7'), lit('8'), lit('9')}, 9);
    CHECK(s[16] == 0xFF && s[25] == 0x80 && s[26] == '9' && unpack(s, &o) == Yaz0Status::Ok && o == str("123456789"), "a second flag byte after eight items");
    // the header's eight reserved bytes are not looked at, and bytes after the end of the output are ignored
    s = yaz0_stream({lit('A')}, 1);
    for (int i = 8; i < 16; i++) s[i] = 0x55;
    s.push_back(0xEE); s.push_back(0xEE);
    CHECK(unpack(s, &o) == Yaz0Status::Ok && o == str("A"), "reserved header bytes and trailing bytes are ignored");
    CHECK(unpack(yaz0_stream({}, 0), &o) == Yaz0Status::Ok && o.empty(), "a stream of size 0 is empty");
    CHECK(yaz0_declared_size(s.data(), s.size()) == 1 && yaz0_declared_size(str("Yaz1000000000000").data(), 16) == 0, "the declared size is big-endian at 4");
}

static void test_yaz0_refused() {
    Bytes o = {1, 2, 3};
    Bytes s = yaz0_stream({lit('A'), lit('B'), lit('C')}, 3);
    Bytes b = s; b[3] = '1';
    CHECK(unpack(b, &o) == Yaz0Status::NotYaz0 && o.empty(), "another magic");
    Bytes shortb(s.begin(), s.begin() + 15);
    CHECK(unpack(shortb, &o) == Yaz0Status::NotYaz0, "fewer than 16 bytes");
    CHECK(unpack(s, &o, 2) == Yaz0Status::TooBig && o.empty(), "a stated size over the caller's limit");
    CHECK(unpack(s, &o, 3) == Yaz0Status::Ok, "and exactly the limit is fine");
    // 16 + 1 body bytes can make at most (1 / 25 + 1) * 2184 = 2184 bytes: a stated 2185 (or 2 GiB) is refused before allocating
    Bytes huge = yaz0_stream({}, 0x7FFFFFFF); huge.push_back(0);
    CHECK(unpack(huge, &o, ~(size_t)0) == Yaz0Status::SizeUnreachable && o.empty(), "a size no input this small can make is refused (no allocation)");
    Bytes just = yaz0_stream({}, 2185); just.push_back(0);
    CHECK(unpack(just, &o) == Yaz0Status::SizeUnreachable, "2185 bytes from one body byte");
    Bytes ok = yaz0_stream({}, 2184); ok.push_back(0);
    CHECK(unpack(ok, &o) == Yaz0Status::Truncated, "2184 passes the size check (then the stream is found too short)");
    // truncated: a literal missing, a flag byte missing, half a match, a third byte missing
    Bytes t = yaz0_stream({lit('A'), lit('B')}, 3);
    CHECK(unpack(t, &o) == Yaz0Status::Truncated && o.empty(), "the stream ends in the middle of the literals");
    Bytes lits = yaz0_stream({}, 3);
    lits.push_back(0xE0); lits.push_back('A'); lits.push_back('B');   // flags say three literals, only two follow
    CHECK(unpack(lits, &o) == Yaz0Status::Truncated && o.empty(), "a literal the flags promise is missing");
    CHECK(unpack(yaz0_stream({}, 3), &o) == Yaz0Status::Truncated, "no flag byte at all");
    Bytes half = yaz0_stream({}, 3);
    half.push_back(0x00); half.push_back(0x41);   // flags 0, then only the first byte of a match
    CHECK(unpack(half, &o) == Yaz0Status::Truncated, "half a two-byte match");
    Bytes third = yaz0_stream({lit('A')}, 30);
    third.push_back(0x00); third.push_back(0x00);   // the 3-byte form without its third byte
    CHECK(unpack(third, &o) == Yaz0Status::Truncated, "a three-byte match without its third byte");
    // a back-reference before the start: nothing made yet, or distance 2 after one byte
    CHECK(unpack(yaz0_stream({ref2(1, 3)}, 3), &o) == Yaz0Status::BadReference, "a match with nothing before it");
    CHECK(unpack(yaz0_stream({lit('A'), ref2(2, 3)}, 4), &o) == Yaz0Status::BadReference && o.empty(), "distance 2 after one byte reaches before the start");
    CHECK(unpack(yaz0_stream({lit('A'), ref2(1, 3)}, 4), &o) == Yaz0Status::Ok, "distance 1 after one byte is the last byte");
    // a match that runs past the stated size: stated 4, the match makes 6 (the game's own loop would run on; this one refuses)
    CHECK(unpack(yaz0_stream({lit('A'), lit('B'), ref2(2, 6)}, 4), &o) == Yaz0Status::Overrun && o.empty(), "a match past the stated size");
    CHECK(unpack(yaz0_stream({lit('A'), lit('B'), ref2(2, 6)}, 8), &o) == Yaz0Status::Ok, "and exactly to it is fine");
}

// ---------------------------------------------------------------------------------------------------------- SARC tests

static void test_sarc_reads_both_byte_orders() {
    for (int be = 0; be < 2; be++) {
        SOpt op; op.be = be; op.file_align = 8;
        std::vector<SE> es = {{"a.bin", true, false, 0, {1, 2, 3}}, {"dir/b.bin", true, false, 0, {4, 5, 6, 7, 8}},
                              {"dir/sub/c.txt", true, false, 0, {'c'}}, {"empty", true, false, 0, {}},
                              {"hidden/x.bin", false, false, 0, {9, 9}}};
        SLay lay;
        Bytes b = build_sarc(es, op, &lay);
        Sarc s;
        CHECK(opens(b, &s) && s.is_open() && s.entries().size() == 5, "an archive of five opens");
        CHECK(s.big_endian() == (be != 0) && s.hash_key() == 0x65, "the byte order comes from the BOM, the key from the SFAT");
        CHECK(same(s, "a.bin", {1, 2, 3}) && same(s, "dir/b.bin", {4, 5, 6, 7, 8}) && same(s, "dir/sub/c.txt", {'c'}) && same(s, "empty", {}), "each named file's bytes");
        CHECK(same(s, "/dir/b.bin", {4, 5, 6, 7, 8}), "a leading slash is optional");
        CHECK(s.find("A.BIN") == nullptr && s.find("dir") == nullptr && s.find("dir/") == nullptr && s.find("nothing") == nullptr && s.find("") == nullptr, "names are exact; a folder is not a file");
        CHECK(same(s, "hidden/x.bin", {9, 9}) && s.find("hidden/y.bin") == nullptr, "a file with no name is found by the hash of the name asked for");
        CHECK(s.unnamed_count() == 1 && s.hash_mismatches() == 0, "one unnamed file; every stored hash is the name's hash");
        bool aligned = true, in_data = true;
        for (const SarcEntry& e : s.entries()) { aligned = aligned && (e.offset - lay.data) % 8 == 0; in_data = in_data && e.offset >= lay.data && e.offset + e.size <= b.size(); }
        CHECK(aligned && in_data, "data offsets are relative to the data section, on the archive's alignment");
        // the stored order is by hash
        bool sorted = true;
        for (size_t i = 1; i < s.entries().size(); i++) sorted = sorted && s.entries()[i - 1].hash <= s.entries()[i].hash;
        CHECK(sorted, "the nodes are in hash order, as built");
    }
    // an archive of no files
    Bytes none = build_sarc({});
    Sarc s;
    CHECK(opens(none, &s) && s.entries().empty() && s.find("a") == nullptr, "an archive with no files opens");
    // the hash, worked out by hand: key 0x65 = 101: "ab" = 97 * 101 + 98 = 9895; "abc" = 9895 * 101 + 99 = 999494
    CHECK(sarc_hash("ab", 0x65) == 9895 && sarc_hash("abc", 0x65) == 999494 && sarc_hash("", 0x65) == 0, "the hash of ab and abc");
    CHECK(sarc_hash("ab", 1) == 195 && sarc_hash("ab", 0) == 98, "key 1 sums the bytes; key 0 leaves the last");
    // a byte over 0x7F is signed: C3 AB is -61 then -85: -61 * 101 - 85 = -6246 = 4294961050 (as unsigned it would be 195 * 101 + 171 = 19866)
    CHECK(sarc_hash(std::string("\xC3\xAB"), 0x65) == 4294961050u, "a byte over 0x7F is a signed number in the hash");
}

static void test_sarc_hash_collision() {
    // key 1 sums the bytes, so "ab" and "ba" (195) collide, "abc" is 294
    SOpt op; op.key = 1;
    Bytes b = build_sarc({{"ab", true, false, 0, {1}}, {"ba", true, false, 0, {2}}, {"abc", true, false, 0, {3}}}, op);
    Sarc s;
    CHECK(opens(b, &s) && s.hash_key() == 1 && s.entries().size() == 3, "an archive with a hash collision opens");
    CHECK(s.entries()[0].hash == 195 && s.entries()[1].hash == 195 && s.entries()[2].hash == 294, "two names with hash 195");
    CHECK(same(s, "ab", {1}) && same(s, "ba", {2}) && same(s, "abc", {3}), "each colliding name finds its own file");
    CHECK(s.find("bb") == nullptr && s.hash_mismatches() == 0, "a name with the same hash that is not there is not found");
    // two unnamed files with one hash: the first is returned, and a named one with the same hash is found by its name
    Bytes u = build_sarc({{"ab", false, false, 0, {7}}, {"ba", false, false, 0, {8}}, {"cc", true, true, 195, {9}}}, op);
    Sarc t;
    CHECK(opens(u, &t) && t.unnamed_count() == 2 && same(t, "ab", {7}) && same(t, "ba", {7}) && same(t, "cc", {9}), "unnamed files with one hash: the first; a named file by its name");
    // a stored hash that is not the name's: counted, and the name still finds the file
    Bytes m = build_sarc({{"ab", true, true, 5, {1}}});
    Sarc v;
    CHECK(opens(m, &v) && v.hash_mismatches() == 1 && same(v, "ab", {1}), "a wrong stored hash is counted, the name still works");
}

static void test_sarc_non_ascii_names() {
    const std::string n1 = "Zo\xC3\xAB/\xE6\x97\xA5\xE6\x9C\xAC\xE8\xAA\x9E.bin", n2 = "\xF0\x9D\x84\x9E";
    Bytes b = build_sarc({{n1, true, false, 0, {1, 2}}, {n2, true, false, 0, {3}}, {"plain", true, false, 0, {4}}});
    Sarc s;
    CHECK(opens(b, &s) && s.hash_mismatches() == 0, "non-ASCII names hash as signed bytes (no mismatch)");
    CHECK(same(s, n1, {1, 2}) && same(s, n2, {3}) && same(s, "/" + n1, {1, 2}), "UTF-8 names are found");
    CHECK(s.find("Zoe/x") == nullptr && s.find("Zo\xC3") == nullptr, "a part of a name is not the name");
    // the same archive built with unsigned bytes in the hash is not the archive the game would look up: its hashes all mismatch
    Bytes u = build_sarc({{n2, true, true, (uint32_t)(((0xF0 * 101u + 0x9D) * 101u + 0x84) * 101u + 0x9E), {3}}});
    Sarc t;
    CHECK(opens(u, &t) && t.hash_mismatches() == 1, "an unsigned-byte hash is not the hash");
}

typedef std::function<void(Bytes&, const SLay&, bool)> Patch;
static void expect_refused(const char* what, const Patch& patch, const char* want) {
    for (int be = 0; be < 2; be++) {
        SOpt op; op.be = be;
        SLay lay;
        Bytes b = build_sarc({{"ab", true, false, 0, {1, 2, 3, 4}}, {"cd", true, false, 0, {5, 6, 7, 8}}}, op, &lay);
        patch(b, lay, be != 0);
        Sarc s;
        bool ok = opens(b, &s);
        char msg[200];
        snprintf(msg, sizeof msg, "%s (%s): refused", what, be ? "big" : "little");
        CHECK(!ok && !s.is_open() && s.entries().empty(), msg);
        snprintf(msg, sizeof msg, "%s (%s): the message says why (\"%s\"; got \"%s\")", what, be ? "big" : "little", want, s.error().c_str());
        CHECK(s.error().find(want) != std::string::npos, msg);
        CHECK(s.find("ab") == nullptr, "and nothing is found in a refused archive");
    }
}

static void test_sarc_hostile() {
    // base: names ab and cd; sorted by hash, 'ab' = 9895 comes first? (cd = 99 * 101 + 100 = 10099), so node 0 is ab, node 1 is cd
    expect_refused("wrong magic", [](Bytes& b, const SLay&, bool) { b[3] = 'X'; }, "not a SARC");
    expect_refused("bad byte-order mark", [](Bytes& b, const SLay&, bool) { b[6] = 0; b[7] = 0; }, "byte-order mark");
    expect_refused("header size", [](Bytes& b, const SLay&, bool be) { w16(b, 4, 0x15, be); }, "header size is not 0x14");
    expect_refused("file size past the data", [](Bytes& b, const SLay&, bool be) { w32(b, 8, (uint32_t)b.size() + 1, be); }, "file size is more");
    expect_refused("file size under a header", [](Bytes& b, const SLay&, bool be) { w32(b, 8, 0x10, be); }, "under a header");
    expect_refused("no SFAT", [](Bytes& b, const SLay&, bool) { b[0x14] = 'X'; }, "no SFAT");
    expect_refused("SFAT header size", [](Bytes& b, const SLay&, bool be) { w16(b, 0x18, 0xD, be); }, "SFAT header size");
    expect_refused("count over 0x3FFF", [](Bytes& b, const SLay&, bool be) { w16(b, 0x1A, 0x4000, be); }, "more than 0x3FFF");
    expect_refused("count past the end", [](Bytes& b, const SLay&, bool be) { w16(b, 0x1A, 0x3FFF, be); }, "runs past the end");
    expect_refused("no SFNT", [](Bytes& b, const SLay& l, bool) { b[l.sfnt] = 'X'; }, "no SFNT");
    expect_refused("SFNT header size", [](Bytes& b, const SLay& l, bool be) { w16(b, l.sfnt + 4, 9, be); }, "SFNT header size");
    expect_refused("data offset inside the tables", [](Bytes& b, const SLay&, bool be) { w32(b, 12, 0x20, be); }, "data offset");
    expect_refused("data offset past the file", [](Bytes& b, const SLay&, bool be) { w32(b, 12, (uint32_t)b.size() + 4, be); }, "data offset");
    expect_refused("a file ends before it begins", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 8, 8, be); w32(b, l.nodes + 12, 4, be); }, "ends before it begins");
    expect_refused("a file past the end", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 12, (uint32_t)b.size(), be); }, "runs past the end");
    expect_refused("offsets that wrap", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 8, 0xFFFFFFF0u, be); w32(b, l.nodes + 12, 0xFFFFFFFFu, be); }, "runs past the end");
    expect_refused("attributes with no flag", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 4, 5, be); }, "no flag");
    expect_refused("name offset past the table", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 4, 0x01FFFFFFu, be); }, "outside the name table");
    expect_refused("name with no end", [](Bytes& b, const SLay& l, bool) { for (size_t i = l.names; i < l.data; i++) b[i] = 'x'; }, "no end");
    expect_refused("name is ..", [](Bytes& b, const SLay& l, bool) { b[l.names] = '.'; b[l.names + 1] = '.'; }, "a name is empty");
    expect_refused("name with a backslash", [](Bytes& b, const SLay& l, bool) { b[l.names] = 'a'; b[l.names + 1] = '\\'; }, "a name is empty");
    expect_refused("name with an empty part", [](Bytes& b, const SLay& l, bool) { b[l.names] = 'a'; b[l.names + 1] = '/'; }, "a name is empty");
    expect_refused("name with a control character", [](Bytes& b, const SLay& l, bool) { b[l.names] = 1; }, "a name is empty");
    expect_refused("name with a dot part", [](Bytes& b, const SLay& l, bool) { b[l.names] = '.'; b[l.names + 1] = 0; }, "a name is empty");
    expect_refused("two files with one name", [](Bytes& b, const SLay& l, bool) { b[l.names + 4] = 'a'; b[l.names + 5] = 'b'; }, "two files have the name");
    expect_refused("two files share bytes", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 16 + 8, r32(b, l.nodes + 8, be), be); w32(b, l.nodes + 16 + 12, r32(b, l.nodes + 12, be), be); }, "share bytes");
    expect_refused("half overlapping", [](Bytes& b, const SLay& l, bool be) { w32(b, l.nodes + 16 + 8, r32(b, l.nodes + 8, be) + 2, be); w32(b, l.nodes + 16 + 12, r32(b, l.nodes + 12, be) + 2, be); }, "share bytes");
    // other things are fine: touching files, empty files at one place, trailing bytes after the file size
    SOpt op;
    Bytes ok = build_sarc({{"ab", true, false, 0, {1, 2, 3, 4}}, {"cd", true, false, 0, {5, 6, 7, 8}}, {"e", true, false, 0, {}}, {"f", true, false, 0, {}}}, op);
    Sarc s;
    CHECK(opens(ok, &s), "touching files and empty files are not overlaps");
    Bytes trailing = ok; trailing.push_back(0xEE); trailing.push_back(0xEE);
    CHECK(opens(trailing, &s) && s.entries().size() == 4, "bytes after the stated file size are ignored");
    CHECK(!opens(Bytes(), &s) && !opens(Bytes(8, 0), &s) && !opens(Bytes(0x1F, 'S'), &s), "an empty or tiny buffer");
    Sarc nul;
    CHECK(!nul.open(nullptr) && !nul.is_open(), "no buffer");
    // a refused archive can be reused: open another one into the same object
    Sarc re;
    CHECK(!opens(Bytes(8, 0), &re) && opens(ok, &re) && re.entries().size() == 4 && re.error().empty(), "an object that refused one archive opens the next");
}

// ---------------------------------------------------------------------------------------------------------- through GameFiles

static const char* kDumpImage = "ar_dump.bin";

struct ArchWorld {
    RomFs dump;
    GameFiles gf;
    ArchWorld() : gf(nullptr) {}
    bool build(const DirSpec& tree) {
        Builder b;
        Level3 l = b.build(tree);
        bool ok = open_image(dump, wrap_ncsd(wrap_ncch(wrap_romfs(l.bytes))), kDumpImage);
        gf = GameFiles(ok ? &dump : nullptr);
        return ok;
    }
};
static std::string content(GameFiles& gf, const std::string& path, bool* from_archive = nullptr) {
    std::unique_ptr<GameFile> f = gf.open(path);
    if (!f) return "<none>";
    if (from_archive) *from_archive = f->from_archive();
    std::string s;
    char buf[64];
    size_t n;
    while ((n = f->read(buf, sizeof buf)) > 0) s.append(buf, n);
    return s;
}
static std::string bs(const Bytes& b) { return std::string(b.begin(), b.end()); }
static std::vector<std::string> names_of(const std::vector<RomfsEntry>& e) { std::vector<std::string> n; for (const RomfsEntry& x : e) n.push_back(x.name); return n; }

static DirSpec sample_archives(Bytes* sarc_out = nullptr) {
    Bytes sarc1 = build_sarc({{"dir/file.bin", true, false, 0, {10, 11, 12}}, {"top.txt", true, false, 0, {'h', 'i'}}, {"dir/sub/deep.bin", true, false, 0, {7}},
                              {"hidden.bin", false, true, th("hidden.bin", 0x65), {99}}});
    if (sarc_out) *sarc_out = sarc1;
    DirSpec root;
    root.files.push_back({"x.bin", {1}});
    DirSpec actor;
    actor.name = "Actor";
    actor.files.push_back({"pack.szs", yaz0_of(sarc1)});
    actor.files.push_back({"plain.arc", sarc1});
    actor.files.push_back({"notarchive.bin", {1, 2, 3, 4, 5, 6, 7, 8}});
    Bytes lie = yaz0_stream({lit('S'), lit('A')}, 0x01000000);   // says 16 MiB, has two literals
    actor.files.push_back({"lie.szs", lie});
    Bytes junk(64, 0); memcpy(&junk[0], "SARC", 4);
    actor.files.push_back({"junk.arc", junk});
    for (int i = 0; i < 10; i++) actor.files.push_back({"p" + std::to_string(i) + ".szs", yaz0_of(build_sarc({{"n", true, false, 0, {(uint8_t)(50 + i)}}}))});
    root.dirs.push_back(actor);
    DirSpec text;
    text.name = "Text";
    text.files.push_back({"\xE6\x97\xA5\xE6\x9C\xAC.szs", yaz0_of(build_sarc({{"Zo\xC3\xAB/\xE6\x97\xA5.bin", true, false, 0, {42}}}))});
    root.dirs.push_back(text);
    return root;
}

static void test_game_files_open_inside_archives() {
    ensure_scratch();
    ArchWorld w;
    CHECK(w.build(sample_archives()), "the dump with archives opens");
    bool fa = false;
    CHECK(content(w.gf, "/Actor/pack.szs/dir/file.bin", &fa) == bs({10, 11, 12}) && fa, "a file inside a Yaz0 archive opens");
    CHECK(content(w.gf, "/Actor/plain.arc/top.txt", &fa) == "hi" && fa, "and inside a plain SARC");
    CHECK(content(w.gf, "Actor/pack.szs//dir///sub/deep.bin") == bs({7}), "empty components and no leading slash");
    CHECK(content(w.gf, "/Actor/pack.szs/hidden.bin") == bs({99}), "a file with no name opens by the hash of its name");
    {
        std::unique_ptr<GameFile> f = w.gf.open("/Actor/pack.szs/dir/file.bin");
        char b[8] = {0};
        CHECK(f && f->size() == 3 && f->read_at(1, b, 8) == 2 && b[0] == 11 && b[1] == 12 && f->tell() == 0, "read_at is clamped to the file and does not move the position");
        CHECK(f->seek(3) && f->read(b, 4) == 0 && !f->seek(4), "seek and read at the end");
        CHECK(f->seek(1) && f->read(b, 1) == 1 && b[0] == 11 && f->tell() == 2, "read advances");
    }
    bool fm = true;
    std::string plain = content(w.gf, "/Actor/pack.szs", &fm);
    CHECK(plain.size() > 16 && plain.compare(0, 4, "Yaz0") == 0 && !fm, "the archive file itself still opens as a plain file");
    CHECK(w.gf.open("/Actor/pack.szs/nothing") == nullptr && w.gf.open("/Actor/pack.szs/dir") == nullptr && w.gf.open("/Actor/pack.szs/dir/file.bin/x") == nullptr, "a name that is not a file in the archive");
    CHECK(w.gf.open("/Actor/pack.szs/../x.bin") == nullptr && w.gf.open("/Actor/pack.szs/dir/../top.txt") == nullptr, ".. never reaches into an archive");
    CHECK(w.gf.open("/Actor/notarchive.bin/x") == nullptr && w.gf.open("/x.bin/y") == nullptr && w.gf.open("/Nothing/x.szs/y") == nullptr, "a file that is not an archive has nothing below it");
    CHECK(w.gf.messages().empty(), "none of that logged anything");
    CHECK(content(w.gf, "/Text/\xE6\x97\xA5\xE6\x9C\xAC.szs/Zo\xC3\xAB/\xE6\x97\xA5.bin") == bs({42}), "non-ASCII archive and file names");
    // more archives than the cache holds, asked twice over
    bool all = true;
    for (int round = 0; round < 2; round++)
        for (int i = 0; i < 10; i++) all = all && content(w.gf, "/Actor/p" + std::to_string(i) + ".szs/n") == bs({(uint8_t)(50 + i)});
    CHECK(all, "ten archives, more than are kept open, each opens correctly twice");
    // the existence calls and listings
    CHECK(w.gf.is_file("/Actor/pack.szs/dir/file.bin") && !w.gf.is_file("/Actor/pack.szs/dir") && !w.gf.is_file("/Actor/pack.szs/nothing") && w.gf.exists("/Actor/pack.szs/top.txt"), "is_file and exists inside an archive");
    CHECK(w.gf.is_dir("/Actor/pack.szs/dir") && w.gf.is_dir("/Actor/pack.szs/dir/sub") && !w.gf.is_dir("/Actor/pack.szs/dir/file.bin") && !w.gf.is_dir("/Actor/pack.szs") && !w.gf.is_dir("/Actor/pack.szs/zzz"), "is_dir inside an archive (the archive file itself is a file)");
    std::vector<RomfsEntry> e;
    CHECK(w.gf.list("/Actor/pack.szs", &e) && names_of(e) == std::vector<std::string>({"dir", "top.txt"}) && e[0].is_dir && !e[1].is_dir && e[1].size == 2, "the archive's root: a folder dir and the file top.txt (the unnamed file is not listed)");
    CHECK(w.gf.list("/Actor/pack.szs/dir", &e) && names_of(e) == std::vector<std::string>({"file.bin", "sub"}) && e[0].size == 3 && e[1].is_dir && e[1].size == 0, "a folder inside it (a folder has size 0)");
    CHECK(w.gf.list("/Actor/pack.szs/dir/sub", &e) && e.size() == 1 && e[0].name == "deep.bin" && e[0].size == 1, "and a folder below that");
    CHECK(!w.gf.list("/Actor/pack.szs/nothing", &e) && !w.gf.list("/Actor/notarchive.bin", &e) && !w.gf.list("/Actor/pack.szs/dir/file.bin", &e), "a path that is not a folder is not listed");
    bool listed_actor = w.gf.list("/Actor", &e);
    std::vector<std::string> nm = names_of(e);
    CHECK(listed_actor && std::count(nm.begin(), nm.end(), std::string("pack.szs")) == 1, "the folder holding the archive lists the archive as a file");
    CHECK(w.gf.messages().empty(), "and still nothing logged");
    // archives that are bad: logged once, nothing found
    CHECK(w.gf.open("/Actor/lie.szs/x") == nullptr && w.gf.messages().size() == 1 && w.gf.messages()[0].find("cannot be decompressed") != std::string::npos, "a Yaz0 archive whose stated size lies is refused and logged");
    w.gf.open("/Actor/lie.szs/y");
    CHECK(w.gf.messages().size() == 1, "once");
    CHECK(w.gf.open("/Actor/junk.arc/x") == nullptr && w.gf.messages().size() == 2 && w.gf.messages()[1].find("cannot be read") != std::string::npos, "a SARC that does not parse is refused and logged");
    CHECK(!w.gf.is_file("/Actor/junk.arc/x") && !w.gf.list("/Actor/junk.arc", &e) && w.gf.messages().size() == 2, "and stays refused, quietly");
    SDL_RemovePath((kScratch + "/" + kDumpImage).c_str());
}

static std::string g_root;
static void mkd(const std::string& rel) { SDL_CreateDirectory((g_root + "/" + rel).c_str()); }
static void put(const std::string& rel, const Bytes& b) { write_file(g_root + "/" + rel, b); }
static void rmf(const std::string& rel) { SDL_RemovePath((g_root + "/" + rel).c_str()); }

static void test_game_files_mods_replace_archives() {
    ensure_scratch();
    g_root = "archive_tests_mods";
    SDL_CreateDirectory(g_root.c_str());
    ArchWorld w;
    CHECK(w.build(sample_archives()), "the dump opens");
    mkd("m"); mkd("m/Actor");
    std::string why;
    CHECK(w.gf.add_mod_folder(g_root + "/m", &why), "a mod folder");
    // a mod holds a whole replacement archive: only its own files exist
    put("m/Actor/pack.szs", build_sarc({{"dir/file.bin", true, false, 0, {77}}}));
    bool fa = false;
    CHECK(content(w.gf, "/Actor/pack.szs/dir/file.bin", &fa) == bs({77}) && fa, "a mod archive replaces the dump's: its file is read");
    CHECK(w.gf.open("/Actor/pack.szs/top.txt") == nullptr, "and the dump's other files in that archive are gone (the archive is replaced whole)");
    std::vector<RomfsEntry> e;
    CHECK(w.gf.list("/Actor/pack.szs", &e) && names_of(e) == std::vector<std::string>({"dir"}), "the listing is the mod's archive");
    CHECK(w.gf.messages().empty(), "nothing logged");
    CHECK(content(w.gf, "/Actor/plain.arc/top.txt") == "hi", "an archive the mod does not have still comes from the dump");
    // a mod archive that does not parse: logged once, the dump's archive is used
    Bytes junk(64, 0); memcpy(&junk[0], "SARC", 4);
    put("m/Actor/plain.arc", junk);
    CHECK(content(w.gf, "/Actor/plain.arc/top.txt") == "hi" && w.gf.messages().size() == 1 && w.gf.messages()[0].find("cannot be read") != std::string::npos, "a mod archive that does not parse falls back to the dump's, logged");
    content(w.gf, "/Actor/plain.arc/top.txt");
    CHECK(w.gf.messages().size() == 1, "once");
    // a mod archive that is Yaz0 and bad
    put("m/Actor/p0.szs", yaz0_stream({lit('S')}, 0x01000000));
    CHECK(content(w.gf, "/Actor/p0.szs/n") == bs({50}) && w.gf.messages().size() == 2, "a Yaz0 mod archive that lies falls back too");
    // a Yaz0 mod archive that works
    put("m/Actor/p1.szs", yaz0_of(build_sarc({{"n", true, false, 0, {200}}})));
    CHECK(content(w.gf, "/Actor/p1.szs/n") == bs({200}), "a Yaz0 mod archive");
    // a mod file that is not an archive replaces the plain file but the archive contents still come from the dump
    put("m/Actor/p2.szs", str("not an archive at all"));
    CHECK(content(w.gf, "/Actor/p2.szs") == "not an archive at all" && content(w.gf, "/Actor/p2.szs/n") == bs({52}), "a mod file that is not an archive does not hide the dump's archive's contents");
    rmf("m/Actor/pack.szs"); rmf("m/Actor/plain.arc"); rmf("m/Actor/p0.szs"); rmf("m/Actor/p1.szs"); rmf("m/Actor/p2.szs");
    rmf("m/Actor"); rmf("m"); SDL_RemovePath(g_root.c_str());
    SDL_RemovePath((kScratch + "/" + kDumpImage).c_str());
}

// ---------------------------------------------------------------------------------------------------------- the local check

static int local_dump() {
    const char* path = getenv("ALBW_DUMP");
    if (!path) { printf("ALBW_DUMP is not set\n"); return 2; }
    RomFs fs;
    if (!fs.open(path)) { printf("cannot open the dump: %s\n", fs.error().c_str()); return 1; }
    GameFiles gf(&fs);
    long archives = 0, yaz = 0, failures = 0, inner = 0, unnamed = 0, listed = 0, opened_ok = 0, bch = 0, ctpk = 0, bflim = 0;
    unsigned long long total = 0;
    std::vector<std::string> arch;
    fs.for_each_file([&](const std::string& p, uint64_t) { if (p.size() > 4 && (p.compare(p.size() - 4, 4, ".szs") == 0 || p.compare(p.size() - 4, 4, ".arc") == 0)) arch.push_back(p); });
    for (const std::string& p : arch) {
        auto f = fs.open_file(p);
        uint8_t m[4] = {0};
        f->read_at(0, m, 4);
        bool y = !memcmp(m, "Yaz0", 4);
        Bytes all((size_t)f->size());
        f->read_at(0, all.data(), all.size());
        Bytes plain = all;
        if (y) {
            yaz++;
            if (yaz0_decompress(all.data(), all.size(), 1u << 29, &plain) != Yaz0Status::Ok) { failures++; continue; }
        }
        Sarc s;
        if (!s.open(share(plain))) { failures++; continue; }
        archives++;
        total += plain.size();
        for (const SarcEntry& e : s.entries()) {
            inner++;
            if (!e.named) unnamed++;
            const uint8_t* d = s.data(e);
            if (e.size >= 4 && !memcmp(d, "BCH", 3)) bch++;
            if (e.size >= 4 && !memcmp(d, "CTPK", 4)) ctpk++;
            if (e.size >= 0x28 && !memcmp(d + e.size - 0x28, "FLIM", 4)) bflim++;
        }
        std::vector<RomfsEntry> top;
        if (gf.list(p, &top)) listed += (long)top.size();
        for (const SarcEntry& e : s.entries()) {
            std::string name = e.named ? e.name : std::string();
            if (!e.named) continue;
            std::unique_ptr<GameFile> g = gf.open(p + "/" + name);
            if (g && g->size() == e.size) opened_ok++;
            else failures++;
        }
    }
    printf("archives %ld (Yaz0 %ld), failures %ld, files inside %ld (unnamed %ld), top-level entries listed %ld, named files opened through GameFiles %ld\n", archives, yaz, failures, inner, unnamed, listed, opened_ok);
    printf("total decompressed %llu bytes; reachable: BCH %ld, CTPK %ld, BFLIM (footer found) %ld\n", total, bch, ctpk, bflim);
    return 0;
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    SDL_Init(0);
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"yaz0_streams", test_yaz0_streams},
        {"yaz0_refused", test_yaz0_refused},
        {"sarc_reads_both_byte_orders", test_sarc_reads_both_byte_orders},
        {"sarc_hash_collision", test_sarc_hash_collision},
        {"sarc_non_ascii_names", test_sarc_non_ascii_names},
        {"sarc_hostile", test_sarc_hostile},
        {"game_files_open_inside_archives", test_game_files_open_inside_archives},
        {"game_files_mods_replace_archives", test_game_files_mods_replace_archives},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    SDL_RemovePath(kScratch.c_str());
    printf("archive_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
