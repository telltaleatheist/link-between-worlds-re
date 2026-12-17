// Tests of the message reader (src/platform/assets/message). Every file here is made from nothing by build() below (no game
// bytes); every expected number is worked out by hand from the format in docs/messages.md. `message_tests local_dump` is the
// local check against a real dump named by ALBW_DUMP (and, optionally, ALBW_LABELS, a file of label names one a line): it reads
// every message file in the dump, parses every message and tag, and prints counts only (it is not a registered test).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "../../src/platform/assets/message.h"
#include "../../src/platform/fs/romfs.h"
#include "../../src/platform/fs/sarc.h"
#include "../../src/platform/fs/yaz0.h"
#include "../native/quiet_faults.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

using namespace albw_assets;
typedef std::vector<uint8_t> Bytes;

static void p16(Bytes& b, size_t o, uint32_t v) { b[o] = (uint8_t)v; b[o + 1] = (uint8_t)(v >> 8); }
static void p32(Bytes& b, size_t o, uint32_t v) { p16(b, o, v & 0xFFFF); p16(b, o + 2, v >> 16); }
static void put16(Bytes& b, uint32_t v) { b.push_back((uint8_t)v); b.push_back((uint8_t)(v >> 8)); }
static void put32(Bytes& b, uint32_t v) { put16(b, v & 0xFFFF); put16(b, v >> 16); }

// ------------------------------------------------------------------------------------------------------ the made-up file
// A message is its label, its UTF-16 units (the text and the tags written out by the helpers below) and its attribute bytes.
struct M {
    std::string label;
    std::vector<uint16_t> u;
    Bytes attr;
};
static std::vector<uint16_t> text(const char16_t* s) { std::vector<uint16_t> v; while (*s) v.push_back((uint16_t)*s++); return v; }
static void cat(std::vector<uint16_t>& a, const std::vector<uint16_t>& b) { a.insert(a.end(), b.begin(), b.end()); }
// 0x000E, group, type, a byte count, the bytes (an odd count leaves the next unit off its place: the reader refuses those)
static std::vector<uint16_t> tag(uint16_t group, uint16_t type, const Bytes& params) {
    std::vector<uint16_t> v = {0x0E, group, type, (uint16_t)params.size()};
    for (size_t i = 0; i < params.size(); i += 2) v.push_back((uint16_t)(params[i] | (i + 1 < params.size() ? params[i + 1] << 8 : 0)));
    return v;
}
static std::vector<uint16_t> closing(uint16_t group, uint16_t type) { return {0x0F, group, type}; }

struct Opt {
    uint32_t groups = 3;
    uint32_t attr_size = 4;
    bool attr = true, unknown_section = false;
    bool bad_labels_hash = false;     // put every label in bucket 0 whatever its hash
};
static void section(Bytes& f, const char* magic, const Bytes& body) {
    while (f.size() % 16) f.push_back(0xAB);
    f.insert(f.end(), magic, magic + 4);
    put32(f, (uint32_t)body.size());
    for (int i = 0; i < 8; i++) f.push_back(0);
    f.insert(f.end(), body.begin(), body.end());
}
static Bytes build(const std::vector<M>& msgs, const Opt& o = Opt()) {
    Bytes f = {'M', 's', 'g', 'S', 't', 'd', 'B', 'n', 0xFF, 0xFE, 0, 0, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    // LBL1
    std::vector<std::vector<size_t>> bucket(o.groups);
    for (size_t i = 0; i < msgs.size(); i++) bucket[o.bad_labels_hash ? 0 : MessageFile::hash(msgs[i].label, o.groups)].push_back(i);
    Bytes lbl;
    put32(lbl, o.groups);
    size_t at = 4 + 8 * o.groups;
    Bytes ents;
    for (uint32_t g = 0; g < o.groups; g++) {
        put32(lbl, (uint32_t)bucket[g].size());
        put32(lbl, (uint32_t)(at + ents.size()));
        for (size_t i : bucket[g]) {
            ents.push_back((uint8_t)msgs[i].label.size());
            ents.insert(ents.end(), msgs[i].label.begin(), msgs[i].label.end());
            put32(ents, (uint32_t)i);
        }
    }
    lbl.insert(lbl.end(), ents.begin(), ents.end());
    section(f, "LBL1", lbl);
    if (o.attr) {
        Bytes a;
        put32(a, (uint32_t)msgs.size());
        put32(a, o.attr_size);
        for (const M& m : msgs) { Bytes x = m.attr; x.resize(o.attr_size); a.insert(a.end(), x.begin(), x.end()); }
        section(f, "ATR1", a);
    }
    if (o.unknown_section) section(f, "TSY1", Bytes{1, 2, 3, 4, 5});
    Bytes t;
    put32(t, (uint32_t)msgs.size());
    size_t pos = 4 + 4 * msgs.size();
    Bytes strs;
    for (const M& m : msgs) {
        put32(t, (uint32_t)(pos + strs.size()));
        for (uint16_t u : m.u) put16(strs, u);
        put16(strs, 0);
    }
    t.insert(t.end(), strs.begin(), strs.end());
    section(f, "TXT2", t);
    p16(f, 14, o.unknown_section ? (o.attr ? 4 : 3) : (o.attr ? 3 : 2));
    p32(f, 18, (uint32_t)f.size());
    return f;
}

static MsgStatus rd(const Bytes& b, MessageFile* m) { return msg_read(b.data(), b.size(), m); }

static std::vector<M> sample() {
    std::vector<M> v;
    v.push_back({"Alpha", text(u"Hello"), {1, 2, 3, 4}});
    v.push_back({"Beta", {}, {5, 6, 7, 8}});
    M c = {"Gamma", {}, {9, 10, 11, 12}};
    cat(c.u, text(u"A "));
    cat(c.u, tag(1, 0, {0x34, 0x12, 0xAD, 0xDE}));      // group 1 type 0, four bytes
    cat(c.u, text(u"B"));
    cat(c.u, closing(1, 0));
    cat(c.u, tag(2, 7, {}));                            // no parameters
    cat(c.u, tag(0, 3, {0x55, 0x66}));                  // one unit
    cat(c.u, text(u"C"));
    v.push_back(c);
    M d = {"D\xC3\xA9", {}, {}};                         // a label with a byte over 0x7F
    d.u = {0xD83D, 0xDE00, 'x', 0x3042, 0x2026, 0x00E9};  // U+1F600, x, U+3042, U+2026, U+00E9
    v.push_back(d);
    return v;
}

// ------------------------------------------------------------------------------------------------------------------ tests
static void test_message_reads() {
    Bytes f = build(sample());
    MessageFile m;
    CHECK(rd(f, &m) == MsgStatus::Ok, "the sample reads");
    CHECK(m.group_count == 3 && m.message_count == 4 && m.labels.size() == 4 && m.attribute_size == 4, "counts");
    uint32_t i = 99;
    CHECK(m.find("Alpha", &i) && i == 0, "Alpha is message 0");
    CHECK(m.find("Gamma", &i) && i == 2, "Gamma is message 2");
    CHECK(m.find("D\xC3\xA9", &i) && i == 3, "a label with a byte over 0x7F is found");
    CHECK(!m.find("alpha", &i) && !m.find("", &i) && !m.find("Alph", &i) && !m.find("Alphaa", &i), "labels match exactly");
    CHECK(!m.find(std::string(300, 'a'), &i), "a label over 255 bytes is not found");

    Message x;
    CHECK(m.message("Alpha", &x) == MsgStatus::Ok && x.runs.size() == 1 && !x.runs[0].is_tag && x.plain() == "Hello" && x.tag_count() == 0, "plain text");
    CHECK(m.message(1, &x) == MsgStatus::Ok && x.runs.empty() && x.plain().empty(), "an empty message has no runs");
    CHECK(m.message("Gamma", &x) == MsgStatus::Ok, "Gamma parses");
    CHECK(x.runs.size() == 7 && x.tag_count() == 4 && x.plain() == "A BC", "Gamma: seven runs, four tags");
    CHECK(x.runs[0].text == "A " && x.runs[2].text == "B" && x.runs[6].text == "C", "Gamma's text runs");
    const MsgTag& t1 = x.runs[1].tag;
    CHECK(x.runs[1].is_tag && !t1.closing && t1.group == 1 && t1.type == 0 && t1.params.size() == 4, "tag 1 shape");
    uint16_t w; uint32_t d;
    CHECK(t1.u16_at(0, &w) && w == 0x1234 && t1.u16_at(2, &w) && w == 0xDEAD && t1.u32_at(0, &d) && d == 0xDEAD1234, "tag 1 numbers");
    CHECK(!t1.u16_at(3, &w) && !t1.u32_at(1, &d) && !t1.u16_at(100, &w), "reads past the parameters fail");
    CHECK(x.runs[3].is_tag && x.runs[3].tag.closing && x.runs[3].tag.group == 1 && x.runs[3].tag.type == 0 && x.runs[3].tag.params.empty(), "the closing tag");
    CHECK(x.runs[4].tag.group == 2 && x.runs[4].tag.type == 7 && x.runs[4].tag.params.empty() && !x.runs[4].tag.closing, "a tag with no parameters");
    CHECK(x.runs[5].tag.group == 0 && x.runs[5].tag.type == 3 && x.runs[5].tag.params.size() == 2 && x.runs[5].tag.params[0] == 0x55 && x.runs[5].tag.params[1] == 0x66, "a one-unit parameter");

    CHECK(m.message(3, &x) == MsgStatus::Ok && x.plain() == "\xF0\x9F\x98\x80x\xE3\x81\x82\xE2\x80\xA6\xC3\xA9", "a surrogate pair becomes one 4-byte character; U+3042 and U+2026 three bytes, U+00E9 two");
    const uint8_t* a;
    CHECK(m.attribute(2, &a) && a[0] == 9 && a[3] == 12, "attributes of message 2");
    CHECK(!m.attribute(4, &a), "no attributes past the last message");

    // a file without ATR1, one with an unknown section between, and buckets
    Opt o; o.attr = false;
    MessageFile n;
    CHECK(rd(build(sample(), o), &n) == MsgStatus::Ok && n.attribute_size == 0 && !n.attribute(0, &a), "no ATR1: no attributes");
    CHECK(n.find("Beta", &i) && i == 1, "still found");
    Opt u; u.unknown_section = true;
    CHECK(rd(build(sample(), u), &n) == MsgStatus::Ok && n.find("Gamma", &i) && i == 2, "an unknown section is skipped");
    Opt six; six.attr_size = 6;
    {
        std::vector<M> sv = sample();
        for (size_t k = 0; k < sv.size(); k++) sv[k].attr = Bytes{(uint8_t)(10 * k), 1, 2, 3, 4, (uint8_t)(10 * k + 5)};
        CHECK(rd(build(sv, six), &n) == MsgStatus::Ok && n.attribute_size == 6 && n.attribute(3, &a) && a[0] == 30 && a[5] == 35 && n.attribute(1, &a) && a[0] == 10 && a[5] == 15, "attributes of 6 bytes a message");
    }
    Opt zero; zero.attr_size = 0;
    CHECK(rd(build(sample(), zero), &n) == MsgStatus::Ok && n.attribute_size == 0, "ATR1 with a zero size has no attributes");
}

static void test_message_hash() {
    CHECK(MessageFile::hash("a", 101) == 97, "hash a");
    CHECK(MessageFile::hash("ab", 101) == 64, "hash ab: 97 * 0x492 + 98 = 113588; mod 101 = 64");
    CHECK(MessageFile::hash("\xC3", 101) == 7, "a byte over 0x7F counts as negative (0xC3 is -61), not 195");
    CHECK(MessageFile::hash("\xC3\xA9", 101) == 18, "two such bytes");
    CHECK(MessageFile::hash("T_A", 7) == 6, "T_A mod 7");
    CHECK(MessageFile::hash("abc", 1) == 0 && MessageFile::hash("", 5) == 0 && MessageFile::hash("abc", 0) == 0, "one bucket, empty, no buckets");
    // wraparound: a long label stays inside 32 bits as the game's register does
    std::string l(40, 'z');
    uint32_t h = 0;
    for (char c : l) h = h * 0x492u + (uint32_t)(int32_t)c;
    CHECK(MessageFile::hash(l, 1000) == h % 1000, "a long label wraps at 32 bits");

    // a collision: every label in one bucket, found by length and bytes
    std::vector<M> v = {{"AB", text(u"1"), {}}, {"BA", text(u"2"), {}}, {"A", text(u"3"), {}}, {"ABC", text(u"4"), {}}};
    Opt o; o.groups = 1; o.attr = false;
    MessageFile m;
    CHECK(rd(build(v, o), &m) == MsgStatus::Ok, "one bucket reads");
    Message x; uint32_t i;
    for (size_t k = 0; k < v.size(); k++)
        CHECK(m.find(v[k].label, &i) && i == k && m.message(i, &x) == MsgStatus::Ok && x.plain() == std::string(1, (char)('1' + k)), "each label in a shared bucket finds its own message");
    CHECK(!m.find("AC", &i), "a missing label in a shared bucket");
    // labels filed under the wrong bucket are not found through the hash (the game would not find them either)
    Opt w; w.groups = 5; w.attr = false; w.bad_labels_hash = true;
    CHECK(rd(build(v, w), &m) == MsgStatus::Ok, "a file with labels in the wrong bucket reads");
    int found = 0;
    for (const M& e : v) found += m.find(e.label, &i);
    CHECK(found < 4, "labels in the wrong bucket are not all found by hash");
}

static void test_message_language() {
    CHECK(language_of_folder("EU_x_French") == "French", "the last underscore");
    CHECK(language_of_folder("US_English") == "English" && language_of_folder("EU_French") == "French" && language_of_folder("Spanish") == "Spanish" && language_of_folder("") == "", "folder names");
    CHECK(canonical_language("english") == "English" && canonical_language("English") == "English" && canonical_language("en") == "English" && canonical_language("en_US.UTF-8") == "English" && canonical_language("en-GB") == "English", "English names");
    CHECK(canonical_language("fr.UTF-8") == "French" && canonical_language("es@euro") == "Spanish", "a locale's suffixes are dropped");
    CHECK(canonical_language("fr") == "French" && canonical_language("fr-CA") == "French" && canonical_language("French") == "French" && canonical_language("fran\xC3\xA7" "ais") == "French", "French names");
    CHECK(canonical_language("es") == "Spanish" && canonical_language("es_MX.UTF-8") == "Spanish" && canonical_language("espa\xC3\xB1" "ol") == "Spanish" && canonical_language(" Spanish ") == "Spanish", "Spanish names");
    CHECK(canonical_language("de") == "German" && canonical_language("de_DE.UTF-8") == "German" && canonical_language("Deutsch") == "German" && canonical_language("german") == "German", "German names");
    CHECK(canonical_language("it") == "Italian" && canonical_language("it_IT@euro") == "Italian" && canonical_language("italiano") == "Italian" && canonical_language(" ITALIAN ") == "Italian", "Italian names");
    CHECK(canonical_language("ja") == "ja" && canonical_language("Klingon") == "Klingon" && canonical_language("") == "", "others come back as given");

    std::vector<std::string> three = {"US_French", "US_English", "US_Spanish"};
    CHECK(choose_language(three, "French", "en_US") == "US_French", "the setting wins");
    CHECK(choose_language(three, "es", "en_US") == "US_Spanish", "the setting by code");
    CHECK(choose_language(three, "", "fr_CA.UTF-8") == "US_French", "no setting: the system's");
    CHECK(choose_language(three, "auto", "es-ES") == "US_Spanish", "auto: the system's");
    CHECK(choose_language(three, "German", "fr") == "US_French", "a language the copy lacks: the system's");
    CHECK(choose_language(three, "German", "ja_JP") == "US_English", "neither: English");
    CHECK(choose_language(three, "", "") == "US_English", "nothing set: English");
    CHECK(choose_language({"US_Dutch", "US_English"}, "", "") == "US_English" && choose_language({"US_Dutch", "US_English"}, "auto", "") == "US_English", "English is chosen over an earlier name");
    std::vector<std::string> noenglish = {"French", "Spanish"};
    CHECK(choose_language(noenglish, "", "ja") == "French", "no English either: the first by name (not the first listed, not the last)");
    CHECK(choose_language({}, "en", "en").empty(), "no sets: empty");
    CHECK(choose_language(three, "ENGLISH", "fr") == "US_English", "the setting's case does not matter");
    // the European release: five folders, none named US
    std::vector<std::string> eu = {"EU_Spanish", "EU_French", "EU_Italian", "EU_English", "EU_German"};
    CHECK(choose_language(eu, "German", "en_US") == "EU_German" && choose_language(eu, "Italian", "en_US") == "EU_Italian", "the setting picks a European language");
    CHECK(choose_language(eu, "", "de_DE.UTF-8") == "EU_German" && choose_language(eu, "auto", "it-IT") == "EU_Italian", "the system's German and Italian");
    CHECK(choose_language(eu, "Deutsch", "fr") == "EU_German" && choose_language(eu, "italiano", "") == "EU_Italian", "by the language's own name");
    CHECK(choose_language(eu, "", "ja_JP") == "EU_English" && choose_language(eu, "Klingon", "") == "EU_English", "a language neither has: English");
    CHECK(language_of_folder("EU_German") == "German" && language_of_folder("EU_Italian") == "Italian", "folder names of the European release");
    CHECK(choose_language(three, "German", "de_DE") == "US_English", "a US copy has no German: English, not a missing folder");
}

static void test_message_refused() {
    Bytes good = build(sample());
    MessageFile m;
    CHECK(rd(good, &m) == MsgStatus::Ok, "the good file reads");
    CHECK(msg_read(good.data(), 0x1F, &m) == MsgStatus::TooShort && msg_read(nullptr, 0, &m) == MsgStatus::TooShort, "too short");
    Bytes b = good; b[0] = 'X';
    CHECK(rd(b, &m) == MsgStatus::NotMessageFile, "wrong magic");
    b = good; b[8] = 0xFE; b[9] = 0xFF;
    CHECK(rd(b, &m) == MsgStatus::BadHeader, "big-endian byte-order mark");
    b = good; b[12] = 0;
    CHECK(rd(b, &m) == MsgStatus::Unsupported, "UTF-8 text");
    b = good; b[12] = 2;
    CHECK(rd(b, &m) == MsgStatus::Unsupported, "UTF-32 text");
    b = good; p16(b, 14, 17);
    CHECK(rd(b, &m) == MsgStatus::BadHeader, "too many sections");
    b = good; p32(b, 18, (uint32_t)good.size() + 16);
    CHECK(rd(b, &m) == MsgStatus::BadHeader, "the size field longer than the file");
    b = good; p32(b, 18, (uint32_t)good.size() - 1);
    CHECK(rd(b, &m) == MsgStatus::BadHeader, "the size field shorter than the file");
    b = good; p16(b, 14, 9);
    CHECK(rd(b, &m) == MsgStatus::BadSection, "more sections than the file holds");
    b = good; p32(b, 0x24, 0x7FFFFFFF);
    CHECK(rd(b, &m) == MsgStatus::BadSection, "a section larger than the file");
    b = good; p16(b, 14, 2);
    CHECK(rd(b, &m) == MsgStatus::BadSection, "a missing TXT2");
    b = good; b[0x20] = 'X';
    CHECK(rd(b, &m) == MsgStatus::BadSection, "a missing LBL1");

    // inside TXT2: the section starts after LBL1 and ATR1; find it by the magic
    auto at = [&](const Bytes& f, const char* mg) { for (size_t i = 0x20; i + 4 <= f.size(); i += 16) if (!memcmp(&f[i], mg, 4)) return i + 16; return (size_t)0; };
    size_t t = at(good, "TXT2"), l = at(good, "LBL1"), a = at(good, "ATR1");
    CHECK(t && l && a, "found the sections");
    {
        size_t tsz = 0;
        for (size_t i = 0x20; i + 16 <= good.size(); i += 16) if (!memcmp(&good[i], "TXT2", 4)) tsz = i + 4;
        b = good; p32(b, tsz, (uint32_t)good.size());
        CHECK(rd(b, &m) == MsgStatus::BadSection, "the last section's size past the end of the file");
        b = good; p32(b, t, (uint32_t)(good.size() - t) / 2);
        CHECK(rd(b, &m) == MsgStatus::BadText, "a message count that fits the section's bytes only as the count, not its offsets");
    }
    b = good; p32(b, a + 4, (uint32_t)((good.size() - a) / 4) + 8);
    CHECK(rd(b, &m) == MsgStatus::BadAttributes, "attributes whose size times count passes the section by a little");
    b = good; p32(b, t, 0x10000000);
    CHECK(rd(b, &m) == MsgStatus::BadText, "a message count past the section");
    b = good; p32(b, t + 4, 0x100000);
    CHECK(rd(b, &m) == MsgStatus::BadText, "a message offset past the section");
    b = good; p32(b, t + 4, 5);
    CHECK(rd(b, &m) == MsgStatus::BadText, "an odd message offset");
    b = good; p32(b, a, 3);
    CHECK(rd(b, &m) == MsgStatus::BadAttributes, "an attribute count that is not the message count");
    b = good; p32(b, a + 4, 0x1000000);
    CHECK(rd(b, &m) == MsgStatus::BadAttributes, "attributes that overrun their section");
    b = good; p32(b, l, 0x7FFFFFFF);
    CHECK(rd(b, &m) == MsgStatus::BadLabels, "a bucket count past the section");
    b = good; p32(b, l, 70000);
    CHECK(rd(b, &m) == MsgStatus::BadLabels, "a bucket count over the limit");
    b = good; for (size_t g = 0; g < 3; g++) if (good[l + 4 + 8 * g]) { p32(b, l + 8 + 8 * g, 0x7FFFFF); break; }
    CHECK(rd(b, &m) == MsgStatus::BadLabels, "a bucket offset past the section");
    b = good; for (size_t g = 0; g < 3; g++) if (good[l + 4 + 8 * g]) { p32(b, l + 8 + 8 * g, 4); break; }
    CHECK(rd(b, &m) == MsgStatus::BadLabels, "a bucket offset into the bucket table");
    b = good; for (size_t g = 0; g < 3; g++) if (good[l + 4 + 8 * g]) { p32(b, l + 4 + 8 * g, 1000); break; }
    CHECK(rd(b, &m) == MsgStatus::BadLabels, "a label count that runs past the section");
    // a label's index past the messages: change Alpha's index (its bytes follow its name)
    b = good;
    {
        size_t p = l + 4 + 8 * 3;
        bool done = false;
        for (size_t i = p; i + 9 <= l + 100 && !done; i++)
            if (!memcmp(&b[i], "\x05" "Alpha", 6)) { p32(b, i + 6, 99); done = true; }
        CHECK(done, "found Alpha's entry");
        CHECK(rd(b, &m) == MsgStatus::BadLabels, "a label's message index past the messages");
    }

    b = good;
    for (size_t i = l + 4 + 8 * 3; i + 6 < l + 100; i++)
        if (!memcmp(&b[i], "\x05" "Alpha", 6)) { b[i] = 255; break; }
    CHECK(rd(b, &m) == MsgStatus::BadLabels, "a label longer than the section");

    // inside the messages: a message with no terminating zero, a truncated tag, parameters past the end
    auto only = [&](const std::vector<uint16_t>& u) { Opt o; o.attr = false; return build({{"X", u, {}}}, o); };
    Bytes s = only({'a', 'b'});
    size_t st = at(s, "TXT2");
    b = s; p16(b, st + 4 + 4 + 4, 'c');       // overwrite the terminating zero (message at +8, two units, then the zero)
    b.resize(b.size() - 0);
    // TXT2's last bytes are the message: make the terminator a letter and cut nothing: the section ends with no zero
    CHECK(rd(b, &m) == MsgStatus::Ok, "a file whose zero was replaced still reads (the check is at message time)");
    Message x;
    CHECK(m.message(0, &x) == MsgStatus::BadText, "a message with no terminating zero is refused");
    CHECK(m.message(5, &x) == MsgStatus::BadText && m.message("Nope", &x) != MsgStatus::Ok, "an index past the messages; a missing label");
    b = only({'a', 0x0E, 1});                  // a tag with its header cut short by the end
    CHECK(rd(b, &m) == MsgStatus::Ok && m.message(0, &x) == MsgStatus::BadText, "a tag cut short");
    b = only({0x0E, 1, 2, 200});               // parameters longer than the section
    CHECK(rd(b, &m) == MsgStatus::Ok && m.message(0, &x) == MsgStatus::BadText, "parameters past the end");
    b = only({0x0E, 1, 2, 1, 0, 0});           // an odd parameter count that would otherwise end on the zero
    CHECK(rd(b, &m) == MsgStatus::Ok && m.message(0, &x) == MsgStatus::BadText, "an odd parameter count");
    b = only({0x0F, 1});                       // a closing tag cut short
    CHECK(rd(b, &m) == MsgStatus::Ok && m.message(0, &x) == MsgStatus::BadText, "a closing tag cut short");
    b = only({0xDC00, 'a', 0xD800});           // lone low surrogate, then a lone high one at the end
    CHECK(rd(b, &m) == MsgStatus::Ok && m.message(0, &x) == MsgStatus::Ok && x.plain() == "\xEF\xBF\xBD" "a\xEF\xBF\xBD", "lone surrogates become U+FFFD");
    b = only({0xD800, 'a'});                   // a high surrogate followed by something that is not a low one
    CHECK(rd(b, &m) == MsgStatus::Ok && m.message(0, &x) == MsgStatus::Ok && x.plain() == "\xEF\xBF\xBD" "a", "a high surrogate then a letter");
    CHECK(m.message(0, &x) == MsgStatus::Ok && x.runs.size() == 1, "one run");

    // every prefix of the good file, and every byte of it changed, reads or is refused, and every message that can be asked for is
    // parsed without a fault
    size_t refused = 0, ok = 0;
    auto drive = [&](const Bytes& f) {
        MessageFile q;
        if (msg_read(f.data(), f.size(), &q) != MsgStatus::Ok) { refused++; return; }
        ok++;
        Message y; uint32_t i;
        for (uint32_t k = 0; k < q.message_count + 2; k++) q.message(k, &y);
        for (const MessageFile::Label& lb : q.labels) q.find(lb.name, &i);
        q.find("Alpha", &i);
    };
    for (size_t n = 0; n < good.size(); n++) drive(Bytes(good.begin(), good.begin() + n));
    for (size_t i = 0; i < good.size(); i++) {
        for (uint8_t v : {(uint8_t)0, (uint8_t)0xFF, (uint8_t)(good[i] ^ 0x80), (uint8_t)(good[i] + 1)}) {
            Bytes c = good; c[i] = v; drive(c);
        }
    }
    CHECK(refused > 100 && ok > 50, "the sweep both refuses and reads");
}

int main(int argc, char** argv);
static int local_dump();

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    if (argc > 1 && !strcmp(argv[1], "local_dump")) return local_dump();
    struct T { const char* name; void (*fn)(); };
    static const T tests[] = {
        {"message_reads", test_message_reads},
        {"message_hash", test_message_hash},
        {"message_language", test_message_language},
        {"message_refused", test_message_refused},
    };
    for (const T& t : tests) {
        bool want = argc < 2;
        for (int i = 1; i < argc; i++) want = want || !strcmp(argv[i], t.name);
        if (!want) continue;
        printf("test %s\n", t.name);
        t.fn();
    }
    printf("message_tests: %d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}

// -------------------------------------------------------------------------------------------------------------- local check
static bool ends(const std::string& s, const char* suffix) { size_t n = strlen(suffix); return s.size() >= n && !s.compare(s.size() - n, n, suffix); }

static int local_dump() {
    const char* path = getenv("ALBW_DUMP");
    if (!path) { printf("ALBW_DUMP is not set\n"); return 2; }
    albw_fs::RomFs fs;
    if (!fs.open(path)) { printf("cannot open the dump: %s\n", fs.error().c_str()); return 1; }
    std::vector<std::string> wanted;
    if (const char* lp = getenv("ALBW_LABELS")) {
        FILE* lf = fopen(lp, "rb");
        char line[512];
        while (lf && fgets(line, sizeof line, lf)) {
            std::string s = line;
            while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
            if (!s.empty()) wanted.push_back(s);
        }
        if (lf) fclose(lf);
    }
    struct Lang { long files = 0, messages = 0, labels = 0, tagged = 0, runs = 0, fail = 0, attr_bytes = 0, bad_hash = 0; std::map<std::string, long> tags; std::set<std::string> labelset; long resolved = 0; };
    std::map<std::string, Lang> langs;
    long failures = 0;
    auto one = [&](const std::string& where, const Bytes& b) {
        if (b.size() < 8 || memcmp(b.data(), "MsgStdBn", 8)) return;
        const size_t s1 = where.find('/', 1);
        const std::string lang = where.size() > 1 && s1 != std::string::npos ? language_of_folder(where.substr(1, s1 - 1)) : "?";
        Lang& L = langs[lang];
        L.files++;
        MessageFile m;
        MsgStatus st = msg_read(b.data(), b.size(), &m);
        if (st != MsgStatus::Ok) { L.fail++; failures++; printf("FAILED %s: %s\n", where.c_str(), msg_status_text(st)); return; }
        L.labels += (long)m.labels.size();
        L.messages += m.message_count;
        L.attr_bytes += (long)m.attribute_size;
        for (const MessageFile::Label& lb : m.labels) {
            L.labelset.insert(lb.name);
            uint32_t i;
            if (!m.find(lb.name, &i) || i != lb.index || MessageFile::hash(lb.name, m.group_count) != lb.group) { L.bad_hash++; failures++; }
        }
        for (uint32_t k = 0; k < m.message_count; k++) {
            Message x;
            if (m.message(k, &x) != MsgStatus::Ok) { L.fail++; failures++; printf("FAILED %s message %u\n", where.c_str(), k); continue; }
            L.runs += (long)x.runs.size();
            bool any = false;
            for (const MsgRun& r : x.runs) if (r.is_tag) {
                char key[48];
                snprintf(key, sizeof key, "%s %u.%u", r.tag.closing ? "close" : "open", r.tag.group, r.tag.type);
                L.tags[key]++;
                any = true;
            }
            L.tagged += any;
        }
    };
    std::vector<std::string> list;
    fs.for_each_file([&](const std::string& p, uint64_t) { list.push_back(p); });
    for (const std::string& p : list) {
        auto f = fs.open_file(p);
        if (!f) continue;
        Bytes raw((size_t)f->size());
        f->read_at(0, raw.data(), raw.size());
        if (ends(p, ".msbt")) { one(p, raw); continue; }
        if (!ends(p, ".szs") && !ends(p, ".arc")) continue;
        Bytes plain = raw;
        if (albw_fs::yaz0_is(raw.data(), raw.size()) && albw_fs::yaz0_decompress(raw.data(), raw.size(), 1u << 29, &plain) != albw_fs::Yaz0Status::Ok) continue;
        albw_fs::Sarc s;
        if (!s.open(std::make_shared<const Bytes>(plain))) continue;
        for (const albw_fs::SarcEntry& e : s.entries()) {
            Bytes b(s.data(e), s.data(e) + e.size);
            char tag[64];
            snprintf(tag, sizeof tag, "#%08x", (unsigned)e.hash);
            one(p + (e.named ? "#" + e.name : std::string(tag)), b);
        }
    }
    std::map<std::string, long> all_tags;
    for (auto& kv : langs) {
        Lang& L = kv.second;
        printf("%s: %ld files, %ld messages, %ld labels, %ld runs, %ld messages with tags, %ld failures, %ld labels not found through the hash, %ld distinct labels\n",
               kv.first.c_str(), L.files, L.messages, L.labels, L.runs, L.tagged, L.fail, L.bad_hash, (long)L.labelset.size());
        if (kv.first == "English")
            for (auto& t : L.tags) all_tags[t.first] = t.second;
        if (!wanted.empty()) {
            for (const std::string& w : wanted) L.resolved += L.labelset.count(w);
            printf("  the layouts' %zu text labels found as message labels: %ld\n", wanted.size(), L.resolved);
        }
    }
    printf("tags in the English files (open or close group.type: count):");
    for (auto& t : all_tags) printf(" [%s: %ld]", t.first.c_str(), t.second);
    printf("\nfailures: %ld\n", failures);
    return failures || langs.empty() ? 1 : 0;
}
