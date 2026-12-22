// Tests of the StreetPass mailbox (src/platform/system/streetpass_box). Nothing of the game is read: the expected bytes are
// written by hand from the layout in docs/streetpass.md, and the checksum comes from an independent bitwise CRC-32 written here.
// The scratch folder comes from ALBW_WRITE_DIR (or --write-dir); without one the program refuses to run. `--check` reads hex
// bodies from stdin and prints our port's verdict for each (the differential test feeds the original the same bodies).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "../../src/platform/fs/save_store.h"
#include "../../src/platform/system/streetpass_box.h"
#include "../../src/platform/system/streetpass_service.h"
#include "../native/quiet_faults.h"
#include "../../src/platform/ctr/le_bytes.h"

namespace fs = std::filesystem;
using namespace albw_system;
using albw_fs::SaveStatus;
using albw_fs::SaveStore;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

static std::string g_root;
static std::string fresh(const char* name) {
    fs::path p = fs::u8path(g_root) / fs::u8path(name);
    std::error_code ec;
    fs::remove_all(p, ec);
    return p.u8string();
}

static uint32_t crc32_ref(const uint8_t* d, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; i++) {
        c ^= d[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

static ShadowLinkFields sample() {
    ShadowLinkFields f;
    f.hearts = 5; f.part_a = 1; f.part_b = 2; f.mode_a = 0; f.mode_b = 2; f.item_a = 3; f.item_b = 7; f.challenges = 10;
    f.name = u"Ab";
    return f;
}

// The 60 bytes of sample(), by hand: word 0x2871C485 (hearts 5; 1<<7; 2<<9; mode 0, 2<<13; items 3<<15 and 7<<20; 10<<26),
// "Ab" in UTF-16, version 3 at +0x34, the CRC-32 of the first 0x38 bytes at +0x38.
static std::vector<uint8_t> hand_body() {
    std::vector<uint8_t> b(kBodySize, 0);
    b[0] = 0x85; b[1] = 0xC4; b[2] = 0x71; b[3] = 0x28;
    b[4] = 'A'; b[6] = 'b';
    b[0x34] = 3;
    uint32_t c = crc32_ref(b.data(), 0x38);
    for (int i = 0; i < 4; i++) b[0x38 + i] = (uint8_t)(c >> (8 * i));
    return b;
}

static std::vector<uint8_t> body_of(const ShadowLinkFields& f, AddStatus* st = nullptr) {
    std::array<uint8_t, kBodySize> a;
    AddStatus s = build_body(f, &a);
    if (st) *st = s;
    return std::vector<uint8_t>(a.begin(), a.end());
}

static void resum(std::vector<uint8_t>& b) {
    uint32_t c = crc32_ref(b.data(), 0x38);
    for (int i = 0; i < 4; i++) b[0x38 + i] = (uint8_t)(c >> (8 * i));
}

static void test_sp_body() {
    AddStatus st;
    std::vector<uint8_t> got = body_of(sample(), &st);
    CHECK(st == AddStatus::Ok, "the sample fields build");
    CHECK(got == hand_body(), "the built body is the hand-written bytes");
    CHECK(check_body(got.data(), got.size(), true) == BodyCheck::Ok, "the built body passes the port of 0x00560A68");
    // each way the original refuses a body
    std::vector<uint8_t> b = hand_body();
    b[0x34] = 2; resum(b);
    CHECK(check_body(b.data(), b.size(), true) == BodyCheck::Invalid, "a version other than 3 is invalid");
    b = hand_body(); b[0x38] ^= 1;
    CHECK(check_body(b.data(), b.size(), true) == BodyCheck::Invalid, "a wrong checksum is invalid");
    b = hand_body(); b[8] = 'x';        // a data change without a new checksum
    CHECK(check_body(b.data(), b.size(), true) == BodyCheck::Invalid, "a changed byte under the old checksum is invalid");
    b = hand_body(); b[0x32] = 1; resum(b);
    CHECK(check_body(b.data(), b.size(), true) == BodyCheck::Rejected, "a set flag byte at +0x32 is refused (result 2)");
    b = hand_body(); b[0] = (b[0] & 0xE0) | 2; resum(b);
    CHECK(check_body(b.data(), b.size(), true) == BodyCheck::Invalid, "2 hearts is invalid");
    b = hand_body(); b[0] = (b[0] & 0xE0) | 21; resum(b);
    CHECK(check_body(b.data(), b.size(), true) == BodyCheck::Invalid, "21 hearts is invalid");
    CHECK(check_body(hand_body().data(), 59, true) == BodyCheck::Invalid, "59 bytes is not a body");
    // 0x00560AB8's other ranges, on the packed word
    struct W { uint32_t w; BodyCheck want; const char* what; } words[] = {
        {0x2871C485u, BodyCheck::Ok, "the sample word"},
        {0x2871C485u | (3u << 7), BodyCheck::Invalid, "a part of 3"},
        {0x2871C485u | (3u << 11), BodyCheck::Invalid, "a mode of 3"},
        {(0x2871C485u & ~(0x1Fu << 15)) | (29u << 15), BodyCheck::Invalid, "an item of 29"},
        {(0x2871C485u & ~(0x1Fu << 15)) | (12u << 15), BodyCheck::Invalid, "item 12 where the mode is checked"},
        {(0x2871C485u & ~(0x1Fu << 20)) | (28u << 20), BodyCheck::Invalid, "item 28 on the second where its mode is checked"},
        {(0x2871C485u & ~(0x3u << 11) & ~(0x1Fu << 15)) | (1u << 11) | (12u << 15), BodyCheck::Ok, "mode 1 skips the item check"},
        {(0x2871C485u & ~(0x3Fu << 26)) | (51u << 26), BodyCheck::Invalid, "51 challenges"},
        {(0x2871C485u & ~(0x3Fu << 26)) | (50u << 26), BodyCheck::Ok, "50 challenges"},
    };
    for (const W& w : words) {
        b = hand_body();
        for (int i = 0; i < 4; i++) b[i] = (uint8_t)(w.w >> (8 * i));
        resum(b);
        CHECK(check_body(b.data(), b.size(), true) == w.want, w.what);
    }
}

static void test_sp_refuse() {
    struct C { void (*mod)(ShadowLinkFields&); AddStatus want; const char* what; };
    static const C cases[] = {
        {[](ShadowLinkFields& f) { f.hearts = 2; }, AddStatus::BadHearts, "2 hearts"},
        {[](ShadowLinkFields& f) { f.hearts = 21; }, AddStatus::BadHearts, "21 hearts"},
        {[](ShadowLinkFields& f) { f.part_a = 3; }, AddStatus::BadPart, "part_a 3"},
        {[](ShadowLinkFields& f) { f.part_b = -1; }, AddStatus::BadPart, "part_b -1"},
        {[](ShadowLinkFields& f) { f.mode_a = 3; }, AddStatus::BadMode, "mode_a 3"},
        {[](ShadowLinkFields& f) { f.mode_b = 3; }, AddStatus::BadMode, "mode_b 3"},
        {[](ShadowLinkFields& f) { f.item_a = 29; }, AddStatus::BadItem, "item_a 29"},
        {[](ShadowLinkFields& f) { f.item_b = -1; }, AddStatus::BadItem, "item_b -1"},
        {[](ShadowLinkFields& f) { f.mode_a = 0; f.item_a = 12; }, AddStatus::BadItem, "item_a 12 with the mode checked"},
        {[](ShadowLinkFields& f) { f.mode_b = 2; f.item_b = 20; }, AddStatus::BadItem, "item_b 20 with the mode checked"},
        {[](ShadowLinkFields& f) { f.challenges = 51; }, AddStatus::BadChallenges, "51 challenges"},
        {[](ShadowLinkFields& f) { f.challenges = -1; }, AddStatus::BadChallenges, "-1 challenges"},
        {[](ShadowLinkFields& f) { f.name = u""; }, AddStatus::BadName, "an empty name"},
        {[](ShadowLinkFields& f) { f.name = u"ABCDEFGHIJK"; }, AddStatus::BadName, "an 11-character name"},
        {[](ShadowLinkFields& f) { f.name = u"a<b"; }, AddStatus::BadName, "a name with a mark we do not allow"},
    };
    for (const C& c : cases) {
        ShadowLinkFields f = sample();
        c.mod(f);
        AddStatus st;
        body_of(f, &st);
        CHECK(st == c.want, c.what);
    }
    // a refused add leaves the box as it was
    SaveStore store;
    store.open(fresh("refuse"));
    StreetPassBox box;
    box.load(&store);
    ShadowLinkFields f = sample();
    f.hearts = 99;
    CHECK(box.add_shadow_link(f) == AddStatus::BadHearts && box.count() == 0 && !store.exists(StreetPassBox::file_name()),
          "a refused add queues nothing and writes nothing");
    f = sample();
    f.mode_a = 1; f.item_a = 12;       // mode 1 skips the check: allowed
    AddStatus st;
    body_of(f, &st);
    CHECK(st == AddStatus::Ok, "item 12 is allowed where mode 1 skips the check");
    // the box is full at its limit
    StreetPassBox small(2);
    small.load(&store);
    CHECK(small.add_shadow_link(sample()) == AddStatus::Ok && small.add_shadow_link(sample()) == AddStatus::Ok &&
          small.add_shadow_link(sample()) == AddStatus::Full && small.count() == 2, "a full box refuses another");
}

using albw_ctr::le32;
static void wr64(uint8_t* p, uint64_t v) { for (int i = 0; i < 8; i++) p[i] = (uint8_t)(v >> (8 * i)); }

static void test_sp_order() {
    SaveStore store;
    store.open(fresh("order"));
    StreetPassBox box;
    box.load(&store);
    uint64_t ids[3];
    for (int i = 0; i < 3; i++) {
        ShadowLinkFields f = sample();
        f.hearts = 5 + i;
        CHECK(box.add_shadow_link(f, &ids[i]) == AddStatus::Ok, "add");
    }
    std::vector<uint64_t> l = box.list_ids();
    CHECK(l.size() == 3 && l[0] == ids[0] && l[1] == ids[1] && l[2] == ids[2], "listed oldest first, in arrival order");
    CHECK(ids[0] != ids[1] && ids[1] != ids[2], "ids are unique");
    // a message as the game reads it: magic, sizes, the body after the header
    std::vector<uint8_t> m;
    CHECK(box.read_message(ids[1], &m) && m.size() == kMessageSize, "read gives the whole message");
    size_t off = 0, sz = 0;
    CHECK(check_message(m.data(), m.size(), &off, &sz) && off == 0x70 && sz == 0x3C, "the game's parse takes it, body at +0x70, 0x3C bytes");
    CHECK(m[0] == 0x60 && m[1] == 0x60 && le32(&m[4]) == 0xCC && le32(&m[8]) == 0x70 && le32(&m[0xC]) == 0x3C, "magic 0x6060, total 0xCC, header 0x70, body 0x3C");
    CHECK((m[0x70] & 0x1F) == 6, "and it is the second one added (6 hearts)");
    CHECK(check_body(&m[off], sz, true) == BodyCheck::Ok, "its body passes");
    // the read command in the wrapper's layout
    uint8_t info[8] = {0};
    wr64(info, ids[1]);
    uint32_t req[9] = {kCommandRead, 0, 0, 8, kMessageSize, (8u << 4) | 0xA, 0, ((uint32_t)kMessageSize << 4) | 0xC, 0};
    std::vector<uint8_t> out(0x2800, 0xEE);
    IpcReply r = box.ipc_read(req, info, out.data());
    CHECK(r.result == kResultOk && r.bytes == kMessageSize && memcmp(out.data(), m.data(), m.size()) == 0, "the read command returns the message");
    CHECK(out[kMessageSize] == 0xEE, "and writes nothing past it");
    req[4] = kMessageSize - 1; req[7] = ((uint32_t)(kMessageSize - 1) << 4) | 0xC;
    CHECK(box.ipc_read(req, info, out.data()).result == kResultBadSize, "a buffer too small is refused");
    req[4] = kMessageSize; req[7] = ((uint32_t)kMessageSize << 4) | 0xC; req[0] = 0x00010000;
    CHECK(box.ipc_read(req, info, out.data()).result == kResultUnsupported, "a command we do not answer is said so");
    req[0] = kCommandRead;
    // delete in the game's order: the game reads each in turn and deletes it
    CHECK(box.remove(ids[0]) && box.count() == 2, "delete the first");
    l = box.list_ids();
    CHECK(l.size() == 2 && l[0] == ids[1] && l[1] == ids[2], "the rest keep their order");
    CHECK(!box.read_message(ids[0], &m), "a deleted message is gone");
    wr64(info, ids[0]);
    CHECK(box.ipc_read(req, info, out.data()).result == kResultNoMessage, "reading a deleted one gives the no-message code");
    CHECK(!box.remove(ids[0]), "deleting it again says so");
    CHECK(box.remove(ids[1]) && box.remove(ids[2]) && box.count() == 0 && box.list_ids().empty(), "deleting all empties the box");
    // a message with a bad header is refused by the parse port
    std::vector<uint8_t> bad(kMessageSize, 0);
    CHECK(!check_message(bad.data(), bad.size(), nullptr, nullptr), "no magic: refused");
}

static void test_sp_persist() {
    std::string dir = fresh("persist");
    uint64_t a, b, c;
    {
        SaveStore store;
        store.open(dir);
        StreetPassBox box;
        CHECK(box.load(&store) == SaveStatus::Ok && box.count() == 0, "a new box is empty");
        ShadowLinkFields f = sample();
        box.add_shadow_link(f, &a);
        f.hearts = 9; f.name = u"Zed";
        box.add_shadow_link(f, &b);
        box.add_shadow_link(f, &c);
        box.remove(b);
        CHECK(store.exists(StreetPassBox::file_name()), "the box is in the store");
    }
    SaveStore store;
    store.open(dir);
    StreetPassBox box;
    CHECK(box.load(&store) == SaveStatus::Ok && box.count() == 2, "a new session finds the two left");
    std::vector<uint64_t> l = box.list_ids();
    CHECK(l.size() == 2 && l[0] == a && l[1] == c, "in the same order, with the same ids");
    std::vector<uint8_t> m;
    CHECK(box.read_message(c, &m) && (m[0x70] & 0x1F) == 9 && m[0x74] == 'Z', "and the same bodies");
    uint64_t d;
    box.add_shadow_link(sample(), &d);
    CHECK(d != a && d != b && d != c, "ids are not reused, even one deleted earlier");
    // a damaged file: the store sets it aside, and the box starts empty
    std::string path = (fs::u8path(dir) / StreetPassBox::file_name()).u8string();
    {
        FILE* f = fopen(path.c_str(), "r+b");
        fseek(f, 30, SEEK_SET);
        fputc(0x55, f);
        fclose(f);
    }
    SaveStore s2;
    s2.open(dir);
    StreetPassBox b2;
    SaveStatus st = b2.load(&s2);
    CHECK(st == SaveStatus::Ok, "a damaged file is not an error");
    CHECK(b2.count() == 2, "the store offers the previous version: two messages");
    CHECK(StreetPassBox::saved_file_ok(StreetPassBox::file_name(), nullptr, 0) == false, "an empty file is not a box");
    CHECK(StreetPassBox::saved_file_ok("Other.bin", nullptr, 0), "other names are not ours to check");
}

static std::string bytes_of(const std::string& dir, const std::string& name) {
    std::string out;
    FILE* f = fopen((fs::u8path(dir) / name).u8string().c_str(), "rb");
    if (!f) return out;
    char buf[4096];
    size_t n;
    while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
    fclose(f);
    return out;
}

// Whether some "StreetPass.bin.old<N>" holds exactly these bytes.
static bool kept(const std::string& dir, const std::string& bytes) {
    for (int i = 1; i < 20; i++)
        if (bytes_of(dir, std::string(StreetPassBox::file_name()) + ".old" + std::to_string(i)) == bytes) return true;
    return false;
}

static void fill(StreetPassBox& box, size_t n) {
    for (size_t i = 0; i < n; i++) {
        ShadowLinkFields f = sample();
        f.hearts = 3 + (int)(i % 18);
        box.add_shadow_link(f);
    }
}

// The whole box emptied, as a save made anew empties it: missing, there and full; every old file kept.
static void test_sp_clear() {
    const std::string name = StreetPassBox::file_name();
    {
        std::string dir = fresh("clear_missing");
        SaveStore store;
        store.open(dir);
        StreetPassBox box;
        box.load(&store);
        CHECK(box.clear() == SaveStatus::Ok && box.count() == 0, "a box with no file clears");
        CHECK(!store.exists(name) && bytes_of(dir, name + ".old1").empty(), "and makes no file");
    }
    for (size_t n : {size_t(3), kBoxCapacity}) {
        std::string dir = fresh(n == 3 ? "clear_there" : "clear_full");
        std::string before;
        {
            SaveStore store;
            store.open(dir);
            StreetPassBox box;
            box.load(&store);
            fill(box, n);
            CHECK(box.count() == n, "the box is filled");
            before = bytes_of(dir, name);
            CHECK(before.size() == kSavedSize, "and saved");
            CHECK(box.clear() == SaveStatus::Ok && box.count() == 0 && box.list_ids().empty(), "it clears");
            CHECK(!store.exists(name), "its file is gone");
            CHECK(kept(dir, before), "the old file is kept beside it");
        }
        SaveStore store;
        store.open(dir);
        StreetPassBox box;
        CHECK(box.load(&store) == SaveStatus::Ok && box.count() == 0, "a new session finds it empty");
        uint64_t id = 0;
        box.add_shadow_link(sample(), &id);
        CHECK(id == 1 && box.count() == 1, "and it fills again from the start");
        const std::string again = bytes_of(dir, name);
        CHECK(box.clear() == SaveStatus::Ok, "cleared again");
        CHECK(kept(dir, before) && kept(dir, again), "both old files are kept");
    }
}

// A failure or a crash at each step of emptying: the box is whole, or its bytes are kept.
static void test_sp_clear_steps() {
    const std::string name = StreetPassBox::file_name();
    for (SaveStatus inject : {SaveStatus::NoSpace, SaveStatus::Crashed}) {
        int steps = 0;
        for (int at = 0; at < 100; at++) {
            std::string dir = fresh("clear_steps");
            std::string before;
            int seen = 0;
            bool hit = false;
            SaveStatus st;
            {
                SaveStore store;
                store.open(dir);
                StreetPassBox box;
                box.load(&store);
                fill(box, 3);
                fill(box, 1);
                before = bytes_of(dir, name);
                store.set_hook([&](const char*, int) {
                    if (seen++ != at) return SaveStatus::Ok;
                    hit = true;
                    return inject;
                });
                st = box.clear();
                if (hit) CHECK(st != SaveStatus::Ok && box.count() == 4, "a failed clear says so and keeps the messages");
            }
            SaveStore store;
            store.open(dir);
            const std::string now = bytes_of(dir, name);
            CHECK(now == before || (now.empty() && kept(dir, before)), "the box is whole, or gone with its bytes kept");
            if (!hit) { CHECK(st == SaveStatus::Ok && now.empty(), "with nothing injected it empties"); break; }
            steps++;
        }
        CHECK(steps >= 8, "every step of the commit was tried");
    }
}

// The service the game's calls reach, over the box.
static void test_sp_service() {
    std::string dir = fresh("service");
    SaveStore store;
    store.open(dir);
    StreetPassBox box;
    StreetPassService service(&box);
    uint32_t sent = 99;
    CHECK(service.open(kGameBox, kGameBoxKey, &sent) == albw::cec_result::kNotFound, "a box not loaded is not found");
    CHECK(service.deleteBox() == albw::cec_result::kWrongBox, "and nothing is deleted without an open");
    box.load(&store);
    fill(box, kBoxCapacity);
    CHECK(service.open(kGameBox + 0x100, kGameBoxKey, &sent) == albw::cec_result::kWrongBox, "another box's id is refused");
    CHECK(service.open(kGameBox, kGameBoxKey + 1, &sent) == albw::cec_result::kWrongBox, "and another key");
    CHECK(service.open(kGameBox, kGameBoxKey, &sent) == 0 && sent == 0, "the game's box opens, with nothing to send");
    service.close();
    CHECK(service.deleteBox() == albw::cec_result::kWrongBox && box.count() == kBoxCapacity, "a closed box keeps its messages");
    CHECK(service.open(kGameBox, kGameBoxKey, &sent) == 0, "opened again");
    store.set_hook([](const char*, int) { return SaveStatus::NoSpace; });
    CHECK((service.deleteBox() & 0x80000000u) != 0 && box.count() == kBoxCapacity, "a delete that fails says so and keeps them");
    store.set_hook(nullptr);
    const std::string before = bytes_of(dir, StreetPassBox::file_name());
    CHECK(service.open(kGameBox, kGameBoxKey, &sent) == 0 && service.deleteBox() == 0, "the delete");
    CHECK(box.count() == 0 && kept(dir, before), "empties the full box and keeps the old file");
}

static void test_sp_send() {
    SaveStore store;
    store.open(fresh("send"));
    StreetPassBox box;
    box.load(&store);
    uint8_t msg[0xCC] = {0};
    CHECK(box.send(msg, sizeof msg) == SaveStatus::Ok && box.dropped() == 1, "a send is accepted and counted");
    CHECK(box.count() == 0 && !store.exists(StreetPassBox::file_name()), "and goes nowhere: nothing queued or written");
}

static void run_check() {
    std::string line;
    while (std::getline(std::cin, line)) {
        std::vector<uint8_t> b;
        for (size_t i = 0; i + 1 < line.size(); i += 2) b.push_back((uint8_t)strtoul(line.substr(i, 2).c_str(), nullptr, 16));
        printf("%d\n", (int)check_body(b.data(), b.size(), false));
    }
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc == 2 && !strcmp(argv[1], "--check")) { run_check(); return 0; }
    const char* env = getenv("ALBW_WRITE_DIR");
    for (int i = 1; i + 1 < argc; i++) if (!strcmp(argv[i], "--write-dir")) env = argv[i + 1];
    if (!env || !*env) { printf("ALBW_WRITE_DIR is not set: these tests only run in a scratch folder\n"); return 2; }
    g_root = env;
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"sp_body", test_sp_body}, {"sp_refuse", test_sp_refuse}, {"sp_order", test_sp_order},
        {"sp_persist", test_sp_persist}, {"sp_send", test_sp_send}, {"sp_clear", test_sp_clear},
        {"sp_clear_steps", test_sp_clear_steps}, {"sp_service", test_sp_service},
    };
    for (const T& t : tests) {
        bool want = argc < 2 || (argc == 3 && !strcmp(argv[1], "--write-dir"));
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("streetpass_box_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
