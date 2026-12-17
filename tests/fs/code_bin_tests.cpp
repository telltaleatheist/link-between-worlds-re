// Tests of src/platform/fs/code_bin and sha1: code.bin read from inside a made-up decrypted image's ExeFS, compressed or not, checked against a hash,
// and every refusal. Every image is built here from nothing (no game bytes): an NCCH holding an exheader and an ExeFS with one ".code" file. Headless;
// the only files made are in a scratch folder under the working folder.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <SDL3/SDL.h>

#include "../../src/platform/fs/code_bin.h"
#include "../../src/platform/fs/sha1.h"

using namespace albw_fs;
typedef std::vector<uint8_t> Bytes;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                          \
    do {                                                                           \
        g_checks++;                                                                \
        if (!(cond)) {                                                             \
            g_failed++;                                                            \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);                \
        }                                                                          \
    } while (0)

static void put32(Bytes& b, size_t off, uint32_t v) { for (int i = 0; i < 4; i++) b[off + i] = (uint8_t)(v >> (8 * i)); }

static const uint64_t kTitle = 0x00040000000EC300ull;

// A bare .cxi: header, 0x400 exheader, an ExeFS with `.code` = `code`. `compressed` sets the exheader's flag, `nocrypto` the header's.
static Bytes make_cxi(const Bytes& code, bool compressed, bool nocrypto = true, uint64_t title = kTitle) {
    const size_t efs_data = (code.size() + 0x1FF) / 0x200 * 0x200;
    Bytes b(0x200 + 0x400 + 0x200 + efs_data, 0);
    put32(b, 0x100, 0x4843434E);                       // "NCCH"
    put32(b, 0x104, (uint32_t)(b.size() / 0x200));
    put32(b, 0x118, (uint32_t)title); put32(b, 0x11C, (uint32_t)(title >> 32));
    if (nocrypto) b[0x18F] = 4;
    put32(b, 0x180, 0x400);
    put32(b, 0x1A0, 0x600 / 0x200); put32(b, 0x1A4, (uint32_t)((0x200 + efs_data) / 0x200));
    if (compressed) b[0x200 + 0xD] = 1;
    memcpy(&b[0x600], ".code", 5);
    put32(b, 0x600 + 8, 0); put32(b, 0x600 + 12, (uint32_t)code.size());
    memcpy(&b[0x800], code.data(), code.size());
    return b;
}

static std::string write_image(const char* name, const Bytes& b) {
    SDL_CreateDirectory("code_bin_scratch");
    const std::string path = std::string("code_bin_scratch/") + name;
    SDL_SaveFile(path.c_str(), b.data(), b.size());
    return path;
}

static Bytes made_up_code(size_t n) {
    Bytes c(n);
    uint32_t x = 12345;
    for (size_t i = 0; i < n; i++) { x = x * 1103515245u + 12345u; c[i] = (uint8_t)(x >> 16); }
    return c;
}

// A compressed file: `prefix` kept as it is, then the 14 bytes that unpack to "XYZ" seven times (three literals and a copy of 18 bytes from three back).
// The unpacked file is the prefix and those 21 bytes.
static Bytes make_packed(const Bytes& prefix, Bytes* unpacked) {
    const Bytes tail = {0x00, 0xF0, 'X', 'Y', 'Z', 0x10, 14, 0, 0, 8, 7, 0, 0, 0};
    Bytes r = prefix;
    r.insert(r.end(), tail.begin(), tail.end());
    *unpacked = prefix;
    for (int i = 0; i < 7; i++) { unpacked->push_back('X'); unpacked->push_back('Y'); unpacked->push_back('Z'); }
    return r;
}

static void test_sha1() {
    CHECK(sha1_hex(nullptr, 0) == "da39a3ee5e6b4b0d3255bfef95601890afd80709", "the digest of nothing");
    CHECK(sha1_hex((const uint8_t*)"abc", 3) == "a9993e364706816aba3e25717850c26c9cd0d89d", "the digest of abc");
    const char* two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(sha1_hex((const uint8_t*)two, strlen(two)) == "84983e441c3bd26ebaae4aa1f95129e5e54670f1", "the digest of a message that needs a second padding block");
    Bytes m(1000000, 'a');
    CHECK(sha1_hex(m.data(), m.size()) == "34aa973cd4c4daa4f61eeb2bdbad27316534016f", "the digest of a million letters");
}

static void test_ok() {
    const Bytes code = made_up_code(5000);
    const std::string path = write_image("plain.cxi", make_cxi(code, false));
    Bytes out;
    std::string why;
    CHECK(load_code_bin_expecting(path, "", code.size(), sha1_hex(code.data(), code.size()), kTitle, &out, &why) == CodeBinStatus::Ok && out == code, "an uncompressed .code is read as it is and matches");
    CHECK(why.empty(), "and says nothing");
    // the program's own constants: the made-up code is not the release
    CHECK(load_code_bin(path, "", &out, &why) == CodeBinStatus::WrongRelease && out.empty(), "against the real release's size and hash the made-up code does not match");
    CHECK(kCodeBinSize == 6455296 && std::string(kCodeBinSha1) == "e6ab7d66ee62e879248b0660aaf38d22202e604b", "the release's size and hash are CLAUDE.md's");
    // the developer's override: the file as it is, not checked
    const std::string raw = write_image("override.bin", code);
    CHECK(load_code_bin("", raw, &out, &why) == CodeBinStatus::Ok && out == code, "an override file is read as it is, with no dump");
    CHECK(load_code_bin("", "code_bin_scratch/missing.bin", &out, &why) == CodeBinStatus::Unreadable && !why.empty(), "a missing override file is said so");
}

static void test_compressed() {
    Bytes out;
    std::string why;
    // X Y Z then a copy of 18 bytes three back: out = XYZ x 7 (21 bytes) from 14 bytes
    const Bytes tiny = {0x00, 0xF0, 'X', 'Y', 'Z', 0x10, 14, 0, 0, 8, 7, 0, 0, 0};
    CHECK(blz_decompress(tiny.data(), tiny.size(), &out, &why) && out.size() == 21 && memcmp(out.data(), "XYZXYZXYZXYZXYZXYZXYZ", 21) == 0, "a literal run and an overlapping copy unpack");
    Bytes plain;
    const Bytes lit = make_packed(made_up_code(4096), &plain);
    CHECK(blz_decompress(lit.data(), lit.size(), &out, &why) && out == plain && out.size() == 4096 + 21, "the part before the compressed run stays as it is");
    // an image whose exheader says compressed
    const std::string path = write_image("packed.cxi", make_cxi(lit, true));
    CHECK(load_code_bin_expecting(path, "", plain.size(), sha1_hex(plain.data(), plain.size()), kTitle, &out, &why) == CodeBinStatus::Ok && out == plain, "a compressed .code is unpacked before it is checked");
    // the same bytes with the flag off are the stored file: they do not match the hash of the unpacked one
    const std::string path2 = write_image("packed_unflagged.cxi", make_cxi(lit, false));
    CHECK(load_code_bin_expecting(path2, "", plain.size(), sha1_hex(plain.data(), plain.size()), kTitle, &out, &why) == CodeBinStatus::WrongRelease, "without the flag the stored bytes are taken as they are");
    // hostile compressed data
    Bytes bad = tiny;
    CHECK(!blz_decompress(bad.data(), 7, &out, &why) && out.empty(), "data shorter than the footer is refused");
    bad[9] = 0;
    CHECK(!blz_decompress(bad.data(), bad.size(), &out, &why), "a footer with no header length is refused");
    bad = tiny;
    bad[6] = 200;
    CHECK(!blz_decompress(bad.data(), bad.size(), &out, &why), "a compressed size larger than the data is refused");
    bad = tiny;
    bad[10] = 9;
    CHECK(!blz_decompress(bad.data(), bad.size(), &out, &why), "an extra size that leaves bytes unpacked is refused");
    bad = tiny;
    bad[1] = 0xF0; bad[0] = 0xFF;   // a copy from 4098 back
    CHECK(!blz_decompress(bad.data(), bad.size(), &out, &why), "a copy from beyond what is unpacked is refused");
    bad = tiny;
    bad[10] = 0xFF; bad[11] = 0xFF; bad[12] = 0xFF; bad[13] = 0x7F;
    CHECK(!blz_decompress(bad.data(), bad.size(), &out, &why), "a size that would unpack to gigabytes is refused");
    // a compressed .code that is damaged inside an image is a plain message, not a crash
    Bytes broken = lit;
    broken[broken.size() - 9] = 0;
    const std::string path3 = write_image("broken.cxi", make_cxi(broken, true));
    CHECK(load_code_bin_expecting(path3, "", plain.size(), "00", kTitle, &out, &why) != CodeBinStatus::Ok && out.empty() && !why.empty(), "a damaged compressed .code is refused in words");
}

static void test_refusals() {
    const Bytes code = made_up_code(3000);
    const std::string hash = sha1_hex(code.data(), code.size());
    Bytes out;
    std::string why;
    const std::string wrong = write_image("wronghash.cxi", make_cxi(made_up_code(3000 + 8), false));
    CHECK(load_code_bin_expecting(wrong, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::WrongRelease && out.empty(), "the right title with the wrong code is a wrong release");
    CHECK(why.find("not the version") != std::string::npos, "and the message says it is the title but another version");
    Bytes same_size = code;
    same_size[100] ^= 1;
    const std::string flipped = write_image("flipped.cxi", make_cxi(same_size, false));
    CHECK(load_code_bin_expecting(flipped, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::WrongRelease, "one changed byte at the right size fails the hash");
    const std::string other = write_image("other.cxi", make_cxi(made_up_code(3001), false, true, 0x00040000000EC400ull));
    CHECK(load_code_bin_expecting(other, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::WrongRelease && why.find("00040000000ec400") != std::string::npos &&
              why.find("US release") != std::string::npos, "another title is named by its id, and only the US release is said to be supported");
    const std::string enc = write_image("encrypted.cxi", make_cxi(code, false, false));
    CHECK(load_code_bin_expecting(enc, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::Encrypted && out.empty(), "an image not marked NoCrypto is refused as encrypted");
    CHECK(why.find("GodMode9") != std::string::npos && why.find("decrypted") != std::string::npos, "the message says to dump it decrypted with GodMode9");
    Bytes cut = make_cxi(code, false);
    cut.resize(0x800 + 1000);
    // the NCCH's own size field no longer fits the file: refused as unreadable
    const std::string trunc = write_image("truncated.cxi", cut);
    CHECK(load_code_bin_expecting(trunc, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::Unreadable && out.empty() && !why.empty(), "a truncated image is refused");
    Bytes cut2 = make_cxi(code, false);
    put32(cut2, 0x600 + 12, 100000);   // the ExeFS says the file is larger than the ExeFS
    const std::string big = write_image("bigfile.cxi", cut2);
    CHECK(load_code_bin_expecting(big, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::Unreadable, "a .code larger than its ExeFS is refused");
    Bytes noname = make_cxi(code, false);
    noname[0x600] = 'x';
    const std::string nn = write_image("nocode.cxi", noname);
    CHECK(load_code_bin_expecting(nn, "", code.size(), hash, kTitle, &out, &why) == CodeBinStatus::Unreadable && why.find(".code") != std::string::npos, "an ExeFS with no .code is said so");
    CHECK(load_code_bin("", "", &out, &why) == CodeBinStatus::NoSource, "no dump and no override is a missing source");
    CHECK(load_code_bin("code_bin_scratch/not_there.3ds", "", &out, &why) == CodeBinStatus::Unreadable, "a dump that is not there is refused");
    const std::string junk = write_image("junk.3ds", Bytes(4096, 7));
    CHECK(load_code_bin(junk, "", &out, &why) == CodeBinStatus::Unreadable, "a file that is not a 3DS image is refused");
}

int main(int argc, char** argv) {
    struct T { const char* name; void (*fn)(); };
    const T tests[] = {{"sha1", test_sha1}, {"ok", test_ok}, {"compressed", test_compressed}, {"refusals", test_refusals}};
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    if (!ran) { printf("FAILED no test named %s\n", argc > 1 ? argv[1] : "?"); return 1; }
    printf("code_bin_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
