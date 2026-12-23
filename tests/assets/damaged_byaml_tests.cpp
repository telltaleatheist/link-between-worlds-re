// The game's BYAML reader on damaged files (docs/assets.md, "A damaged file"). Every file is made up here and lies in a
// block of its own size, so the address sanitizer ends the program at the first read past either end.
//
//   damaged_byaml_tests guards | cut | sweep
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "game/common/byaml_iter.h"
#include "tests/native/quiet_faults.h"

namespace {

using albw::ByamlData;
using albw::ByamlIter;
using Bytes = std::vector<uint8_t>;

int gChecks = 0;

void check(bool ok, const std::string& what) {
    ++gChecks;
    if (!ok)
        std::printf("FAILED %s\n", what.c_str());
}

// The bytes in a block of exactly their size.
struct Exact {
    explicit Exact(const Bytes& b) : size(uint32_t(b.size())), at(new uint8_t[b.size()]) {
        if (size)
            std::memcpy(at.get(), b.data(), size);
    }
    ByamlIter open() const { return ByamlIter(at.get(), size); }
    // An iterator over the node at `node`, the header not looked at.
    ByamlIter node(uint32_t node) const { return ByamlIter(at.get(), at.get() + node, size); }
    uint32_t size;
    std::unique_ptr<uint8_t[]> at;
};

void put(Bytes& b, uint32_t w) {
    for (int i = 0; i < 4; ++i)
        b.push_back(uint8_t(w >> (8 * i)));
}
void set(Bytes& b, size_t at, uint32_t w) {
    for (int i = 0; i < 4; ++i)
        b.at(at + i) = uint8_t(w >> (8 * i));
}
uint32_t get(const Bytes& b, size_t at) {
    uint32_t w = 0;
    for (int i = 0; i < 4; ++i)
        w |= uint32_t(b.at(at + i)) << (8 * i);
    return w;
}
uint32_t head(uint8_t type, uint32_t count) { return type | count << 8; }
uint32_t entry(uint32_t key, uint8_t type) { return key | uint32_t(type) << 24; }

// A name table, its names sorted already, padded to a word.
Bytes table(const std::vector<std::string>& names) {
    Bytes b;
    put(b, head(0xC2, uint32_t(names.size())));
    uint32_t at = 8 + 4 * uint32_t(names.size());
    for (const std::string& n : names) {
        put(b, at);
        at += uint32_t(n.size()) + 1;
    }
    put(b, at);
    for (const std::string& n : names)
        b.insert(b.end(), n.c_str(), n.c_str() + n.size() + 1);
    b.resize((b.size() + 3) & ~size_t(3));
    return b;
}

const std::vector<std::string> kKeys = {"a", "arr", "b", "h", "s"};
const std::vector<std::string> kTexts = {"one", "three", "two"};

struct Parts {
    uint32_t keys, texts, root, arr, inner, h;
};

// The two tables and nothing after them.
Bytes start(Parts* p) {
    const Bytes keys = table(kKeys), texts = table(kTexts);
    p->keys = 0x10;
    p->texts = 0x10 + uint32_t(keys.size());
    p->root = p->texts + uint32_t(texts.size());
    Bytes b;
    put(b, 0x00014259);
    put(b, p->keys);
    put(b, p->texts);
    put(b, p->root);
    b.insert(b.end(), keys.begin(), keys.end());
    b.insert(b.end(), texts.begin(), texts.end());
    return b;
}

// {a: 7, arr: [1, 2.5, true, null, "two", [9]], b: true, h: {a: 3, s: "one"}, s: "three"}
Bytes good(Parts* p) {
    Bytes b = start(p);
    p->arr = p->root + 4 + 5 * 8;
    p->inner = p->arr + 4 + 8 + 6 * 4;
    p->h = p->inner + 4 + 4 + 4;
    put(b, head(0xC1, 5));
    put(b, entry(0, 0xD1)), put(b, 7);
    put(b, entry(1, 0xC0)), put(b, p->arr);
    put(b, entry(2, 0xD0)), put(b, 1);
    put(b, entry(3, 0xC1)), put(b, p->h);
    put(b, entry(4, 0xA0)), put(b, 1);
    put(b, head(0xC0, 6));
    for (uint8_t t : {0xD1, 0xD2, 0xD0, 0xFF, 0xA0, 0xC0, 0, 0})
        b.push_back(t);
    for (uint32_t v : {1u, 0x40200000u, 1u, 0u, 2u, p->inner})
        put(b, v);
    put(b, head(0xC0, 1));
    put(b, 0xD1), put(b, 9);
    put(b, head(0xC1, 2));
    put(b, entry(0, 0xD1)), put(b, 3);
    put(b, entry(4, 0xA0)), put(b, 0);
    return b;
}

// Every question of the reader by the path it was asked at; "-" for not found.
using Answers = std::map<std::string, std::string>;

struct Asker {
    Answers* out;
    int nodes = 0;   // asked so far: a damaged file can name one node from many

    template <class T, class Call>
    void value(const std::string& path, T kept, Call call) {
        T v = kept;
        const bool got = call(&v);
        if (!got)
            check(std::memcmp(&v, &kept, sizeof v) == 0, path + ": not found, but written");
        const std::string text = got ? print(v) : "-";
        if (out)
            (*out)[path] = text;
    }
    static std::string print(int32_t v) { return std::to_string(v); }
    static std::string print(bool v) { return v ? "true" : "false"; }
    static std::string print(float v) {
        uint32_t w;
        std::memcpy(&w, &v, 4);
        return std::to_string(w);
    }
    static std::string print(const char* v) { return "'" + std::string(v) + "'"; }   // read to its end

    template <class Data, class Int, class Bool, class Float, class Text, class Iter>
    void entryAt(const std::string& path, int depth, Data data, Int integer, Bool boolean, Float number, Text text, Iter iter) {
        ByamlData d{0x5A5A5A5A, 0x5A};
        const bool got = data(&d);
        if (!got)
            check(d.value == 0x5A5A5A5A && d.type == 0x5A, path + ": not found, but written");
        if (out)
            (*out)[path] = got ? std::to_string(d.type) + ":" + std::to_string(d.value) : "-";
        value<int32_t>(path + ".int", 0x5A5A5A5A, integer);
        value<bool>(path + ".bool", false, boolean);
        value<float>(path + ".float", 1.25f, number);
        value<const char*>(path + ".text", "kept", text);
        ByamlIter child(nullptr, nullptr, 1);
        const bool is = iter(&child);
        check(is == (child.data != nullptr), path + ": an iterator with no file is none");
        if (out)
            (*out)[path + ".iter"] = !is ? "-" : child.root ? std::to_string(child.root - child.data) : "null";
        if (is && child.root && depth > 0 && nodes < 400)
            ask(child, path, depth - 1);
    }

    void ask(const ByamlIter& it, const std::string& path, int depth) {
        ++nodes;
        const int32_t n = it.getSize();
        if (out)
            (*out)[path + "#"] = std::to_string(n);
        for (int32_t i : {0, 1, 2, 3, 4, 5, 6, 0x40, 0xFFFFFE, 0xFFFFFF, 0x1FFFFFFE, 0x1FFFFFFF, 0x20000000, 0x3FFFFFFF, 0x7FFFFFFF, -1,
                          INT32_MIN, n - 1, n})
            entryAt(path + "/" + std::to_string(i), depth, [&](ByamlData* v) { return it.getByIndex(v, i); },
                    [&](int32_t* v) { return it.tryGetIntByIndex(v, i); }, [&](bool* v) { return it.tryGetBoolByIndex(v, i); },
                    [&](float* v) { return it.tryGetFloatByIndex(v, i); }, [&](const char** v) { return it.tryGetStringByIndex(v, i); },
                    [&](ByamlIter* v) { return it.tryGetIterByIndex(v, i); });
        for (const char* k : {"a", "arr", "b", "h", "s", "", "zz"})
            entryAt(path + "/" + k, depth, [&](ByamlData* v) { return it.getByKey(v, k); },
                    [&](int32_t* v) { return it.tryGetIntByKey(v, k); }, [&](bool* v) { return it.tryGetBoolByKey(v, k); },
                    [&](float* v) { return it.tryGetFloatByKey(v, k); }, [&](const char** v) { return it.tryGetStringByKey(v, k); },
                    [&](ByamlIter* v) { return it.tryGetIterByKey(v, k); });
    }
};

Answers askAll(const ByamlIter& it, int depth = 2) {
    Answers a;
    Asker asker{&a};
    asker.ask(it, "", depth);
    return a;
}

// Every question asked, the tables included, and no answer looked at.
void askQuietly(const Exact& f) {
    Asker asker{nullptr};
    asker.ask(f.open(), "", 2);
    for (uint32_t at : {0u, 4u, 0x10u, f.size - 5, f.size - 4, f.size - 1, f.size, 0xFFFFFFFCu})
        ByamlIter::isValidStringTable(f.at.get(), f.size, at);
}

bool none(const Answers& a) {
    for (const auto& [path, answer] : a)
        if (answer != "-" && !(path == "#" && answer == "0"))
            return false;
    return true;
}

// The tables, then `rest` as the root's node and what follows it.
Bytes rooted(Parts* p, const std::vector<uint32_t>& rest) {
    Bytes b = start(p);
    for (uint32_t w : rest)
        put(b, w);
    return b;
}

// --- each place the reader could leave the file by ---

void wholeFile() {
    Parts p;
    const Exact f(good(&p));
    Answers a = askAll(f.open());
    check(a["#"] == "5" && a["/a.int"] == "7" && a["/b.bool"] == "true" && a["/s.text"] == "'three'", "the root's own entries");
    check(a["/arr#"] == "6" && a["/arr/0.int"] == "1" && a["/arr/1.float"] == std::to_string(0x40200000) && a["/arr/2.bool"] == "true" &&
              a["/arr/3.iter"] == "null" && a["/arr/4.text"] == "'two'" && a["/arr/5/0.int"] == "9" && a["/arr/6"] == "-",
          "the list's");
    check(a["/h#"] == "2" && a["/h/a.int"] == "3" && a["/h/s.text"] == "'one'" && a["/h/b"] == "-", "the inner hash's");
    // An index of 2^29 more comes round to the same entry, as on the 3DS.
    check(a["/536870912.int"] == "7", "an index that wraps to entry 0");
}

void headers() {
    Parts p;
    const Bytes whole = good(&p);
    for (size_t n = 0; n < 0x10; ++n) {
        const Exact f(Bytes(whole.begin(), whole.begin() + n));
        check(!ByamlIter::isValidHeader(f.at.get(), f.size) && !f.open().data, "a header of " + std::to_string(n) + " bytes");
    }
    Bytes b = whole;
    set(b, 0xC, uint32_t(b.size()) - 3);
    check(Exact(b).open().data && !Exact(b).open().root && none(askAll(Exact(b).open())), "a root 3 bytes before the end is no node");
    set(b, 0xC, 0xFFFFFFF0);
    check(none(askAll(Exact(b).open())), "a root far past the end");
    b.resize(b.size() + 4);
    set(b, 0xC, uint32_t(b.size()) - 4);
    set(b, b.size() - 4, head(0xC0, 0));
    check(Exact(b).open().root && Exact(b).open().getSize() == 0, "an empty list in the last 4 bytes is the root");
}

void tables() {
    const auto valid = [](const Bytes& b, uint32_t at) {
        const Exact f(b);
        return ByamlIter::isValidStringTable(f.at.get(), f.size, at);
    };
    const Bytes t = table({"ab", "abc"});
    check(valid(t, 0), "a good table");
    check(!valid(t, uint32_t(t.size()) - 2) && !valid(t, uint32_t(t.size())) && !valid(t, 0xFFFFFFFE), "a table that starts past the end");
    Bytes b;
    put(b, head(0xC2, 1)), put(b, 12);
    check(!valid(b, 0), "a table that ends before its last offset");
    b = t;
    set(b, 0, head(0xC2, 0xFFFFFF));
    check(!valid(b, 0), "a table of 16 million texts");
    b = t;
    set(b, 8, uint32_t(b.size()) + 1);
    check(!valid(b, 0), "an offset one past the end");
    set(b, 8, 0x7FFFFFFF);
    check(!valid(b, 0), "an offset far past the end");
    // The offsets rise, but the second and third come round to the file's start, where the zeros are: the first text
    // has no end of its own. It is 0x10, as the byte at 4 is.
    b.clear();
    for (uint32_t w : {0u, 0x10u, 0u, 0u, head(0xC2, 2), 0x10u, 0xFFFFFFF4u, 0xFFFFFFF6u})
        put(b, w);
    b.push_back(0x10);
    check(!valid(b, 0x10), "a first text without an end");
    // The same with the second text: "ab" in the file's last bytes, and the first "abc".
    b.clear();
    for (uint32_t w : {0u, 0u, 0u, 0u, head(0xC2, 2), 0x10u, 0x14u, 0xFFFFFFF4u})
        put(b, w);
    for (char c : {'a', 'b', 'c', '\0', 'a', 'b'})
        b.push_back(uint8_t(c));
    check(!valid(b, 0x10), "a second text without an end");
}

void keys() {
    Parts p;
    // No key table: the file's own first word is read as one of 0x142 keys, the first looked at 0x288 bytes in.
    Bytes b;
    for (uint32_t w : {0x00014259u, 0u, 0u, 0x10u, head(0xC1, 1), entry(0, 0xD1), 5u})
        put(b, w);
    {
        const Exact f(b);
        Answers a = askAll(f.open());
        check(a["#"] == "1" && a["/0.int"] == "5" && a["/a"] == "-", "a small file with no key table: by index alone");
    }
    b.resize(0x28C);
    set(b, 0x288, 0x28C);
    b.push_back('a');   // the file's last byte
    check(askAll(Exact(b).open())["/a"] == "-", "a key's text without an end");
    set(b, 0x288, 0x1000);
    check(askAll(Exact(b).open())["/a"] == "-", "a key's text past the end");
    b.push_back(0);
    set(b, 0x288, 0x28C);
    set(b, 0x14, entry(0xA1, 0xD1));
    check(askAll(Exact(b).open())["/a.int"] == "5", "a key's text that ends with the file, found in its header read as a table");
    // The table's offset past the end, in a file whose header no one checked
    b = good(&p);
    set(b, 4, uint32_t(b.size()) - 2);
    check(askAll(Exact(b).node(p.root))["/a"] == "-" && !Exact(b).open().data, "a key table past the end");
    // A node of 4 bytes and no file: its header isn't there to name the tables.
    Bytes alone;
    put(alone, head(0xC1, 1));
    const Exact f(alone);
    check(none(askAll(ByamlIter(nullptr, f.at.get(), f.size))), "a hash of 4 bytes and no file");
}

void hashes() {
    Parts p;
    Bytes b = rooted(&p, {head(0xC1, 1)});
    const auto empty = [](const Bytes& bytes) {   // an index that wraps still finds what lies before the node
        Answers a = askAll(Exact(bytes).open());
        return a["#"] == "0" && a["/0"] == "-" && a["/1"] == "-" && a["/a"] == "-";
    };
    check(empty(b), "a hash that ends before its entry");
    b = rooted(&p, {head(0xC1, 1), entry(0, 0xD1)});
    check(empty(b), "a hash that ends inside its entry");
    b = rooted(&p, {head(0xC1, 1), entry(0, 0xD1), 8});
    check(askAll(Exact(b).open())["/a.int"] == "8" && Exact(b).open().getSize() == 1, "a hash whose entry ends with the file");
    b = rooted(&p, {head(0xC1, 0xFFFFFF), entry(0, 0xD1), 8});
    {
        Answers a = askAll(Exact(b).open());
        check(a["#"] == "0" && a["/0.int"] == "8" && a["/1"] == "-" && a["/a"] == "-", "a hash of 16 million entries");
    }
}

void lists() {
    Parts p;
    Bytes b = rooted(&p, {head(0xC0, 7)});
    check(none(askAll(Exact(b).open())), "a list that ends before its types");
    b = rooted(&p, {head(0xC0, 4), 0xD1D1D1D1});
    check(none(askAll(Exact(b).open())), "a list that ends before its words");
    b = rooted(&p, {head(0xC0, 4), 0xD1D1D1D1, 1, 2});
    {
        Answers a = askAll(Exact(b).open());
        check(a["#"] == "0" && a["/1.int"] == "2" && a["/2"] == "-", "a list that ends in the middle of its words");
    }
    b = rooted(&p, {head(0xC0, 0xFFFFFF), 0xD1D1D1D1, 1, 2, 3, 4});
    check(none(askAll(Exact(b).open())), "a list of 16 million entries");
}

void texts() {
    Parts p;
    const auto text = [&](uint32_t index, uint32_t offset) {   // the offset lies after the root, where `index` 0 finds it
        Bytes b = rooted(&p, {head(0xC0, 1), 0xA0, 0, offset});
        const uint32_t at = p.root + 12;
        set(b, p.root + 8, index ? index : (at - p.texts - 4) / 4);
        for (char c : {'e', 'n', 'd', '\0', 'x', 'y'})
            b.push_back(uint8_t(c));
        return askAll(Exact(b).open())["/0.text"];
    };
    Bytes b = rooted(&p, {head(0xC0, 1), 0xA0, 0, 0});
    const uint32_t after = p.root + 16 - p.texts;   // "end", then "xy" without an end
    check(text(0, after) == "'end'", "a text whose offset is anywhere in the file, as the original finds it");
    check(text(0, after + 4) == "-" && text(0, after + 5) == "-", "a text without an end");
    check(text(0, after + 6) == "-" && text(0, after + 100) == "-" && text(0, 0x7FFFFFFF) == "-", "a text past the end");
    check(text(0, 0u - p.texts) == "'YB\x01'", "an offset that wraps back to the file's first byte");
    check(text(0x1000, 0) == "-" && text(0x3FFFFF00, 0) == "-", "a text's number past the table");
    // A node and no file, its one entry a text: no header to name the table. The entry is the 8 bytes before the hash's
    // own end, found by an index that wraps.
    Bytes alone;
    put(alone, entry(0, 0xA0)), put(alone, head(0xC1, 1));
    const Exact f(alone);
    const char* got = nullptr;
    check(!f.node(4).tryGetStringByIndex(&got, 0x1FFFFFFF) && !got, "a text with no header to name its table");
}

void nodes() {
    Parts p;
    Bytes b = good(&p);
    const uint32_t size = uint32_t(b.size());
    for (uint32_t at : {size - 3, size - 1, size, size + 1, 0x7FFFFFFFu, 0x80000000u, 0xFFFFFFFFu}) {
        set(b, p.root + 4 + 8 + 4, at);
        ByamlIter child;
        const Exact f(b);
        const bool got = f.open().tryGetIterByKey(&child, "arr");
        askAll(child, 0);
        check(!got && !child.data && !child.root && f.open().getSize() == 5,
              "a list at " + std::to_string(at) + " of " + std::to_string(size));
    }
    // A hash that names itself, by key and by index: one step at a time, as far as the asker goes.
    b = good(&p);
    set(b, p.root + 4 + 3 * 8 + 4, p.root);
    const Exact f(b);
    ByamlIter it = f.open();
    for (int i = 0; i < 100; ++i) {
        ByamlIter next;
        const bool got = i % 2 ? it.tryGetIterByKey(&next, "h") : it.tryGetIterByIndex(&next, 3);
        check(got && next.root == it.root && next.getSize() == 5, "a hash that names itself");
        it = next;
    }
    askQuietly(f);
}

void guards() {
    wholeFile();
    headers();
    tables();
    keys();
    hashes();
    lists();
    texts();
    nodes();
}

// The good file cut at every length: each answer is the whole file's or not found, and a count the whole's or 0.
void cut() {
    Parts p;
    const Bytes whole = good(&p);
    const Exact all(whole);
    const Answers want = askAll(all.open());
    size_t kept = 0;
    for (size_t n = 0; n <= whole.size(); ++n) {
        const Exact f(Bytes(whole.begin(), whole.begin() + n));
        const Answers got = askAll(f.open());
        for (const auto& [path, answer] : got) {
            const auto w = want.find(path);
            const bool same = w != want.end() && w->second == answer;
            const bool missing = answer == "-" || (path.back() == '#' && answer == "0");
            // A count of 0 has its own last entries to ask for, -1 and 0, which the whole file is asked for too.
            check(same || missing, "cut at " + std::to_string(n) + ": " + path + " is " + answer);
            kept += same && !missing;
        }
        askQuietly(f);
        check(n >= p.root + 4 ? f.open().root != nullptr : !f.open().root, "cut at " + std::to_string(n) + ": its root");
    }
    check(askAll(all.open()) == want && kept > 1000, "the whole file, and what a cut one still answers");
    Bytes less = whole;
    less.pop_back();
    Answers a = askAll(Exact(less).open());
    check(a["#"] == "5" && a["/a.int"] == "7" && a["/h#"] == "0" && a["/h/a.int"] == "3" && a["/h/s"] == "-", "all but the last byte");
}

// Each word of the good file in turn made each of a list of bad ones, and every question asked.
void sweep() {
    Parts p;
    const Bytes whole = good(&p);
    const uint32_t size = uint32_t(whole.size());
    for (uint32_t at = 0; at + 4 <= size; at += 4) {
        const uint32_t was = get(whole, at);
        for (uint32_t w : {0u, 1u, 0xFFFFFFFFu, 0x7FFFFFFFu, 0x80000000u, 0x20000000u, size, size - 1, size - 3, size - 4, size - p.keys,
                           size - p.texts, size - p.texts + 1, 0u - p.keys, 0u - p.texts, was | 0xFFFFFF00u, was | 0x00FFFFFFu, was + 1, was - 1,
                           was + 0x100, (was & 0x00FFFFFFu) | 0xC0000000u, (was & 0x00FFFFFFu) | 0xC1000000u, (was & 0x00FFFFFFu) | 0xA0000000u,
                           (was & 0xFFFFFF00u) | 0xC1u, (was & 0xFFFFFF00u) | 0xC0u}) {
            Bytes b = whole;
            set(b, at, w);
            askQuietly(Exact(b));
            b.resize(b.size() - (at % 8 ? 1 : 6));   // and the same cut short
            askQuietly(Exact(b));
            ++gChecks;
        }
    }
}

}  // namespace

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const std::string name = argc > 1 ? argv[1] : "";
    if (name == "guards")
        guards();
    else if (name == "cut")
        cut();
    else if (name == "sweep")
        sweep();
    else
        return 2;
    std::printf("damaged_byaml_tests: %d checks\n", gChecks);
    return 0;
}
