// Tests of the BYAML reader (src/platform/assets/byaml) and the stage reader (src/platform/assets/stage) on files made up here: no game files.
// A small writer builds the bytes from a tree, in either byte order and in versions 1 to 3, so every node type is read from bytes laid out by hand.
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "../../src/platform/assets/byaml.h"
#include "../../src/platform/assets/stage.h"
#include "../native/quiet_faults.h"

using namespace albw_assets;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                     \
    do {                                                                      \
        g_checks++;                                                           \
        if (!(cond)) {                                                        \
            g_failed++;                                                       \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what);           \
        }                                                                     \
    } while (0)

typedef std::vector<uint8_t> Bytes;

// ---- the writer -------------------------------------------------------------------------------------------------------------------

struct W {
    bool big;
    int version;
    Bytes b;
    std::vector<std::string> names, strings;
    void put32(Bytes& o, uint32_t v) const {
        if (big) { o.push_back(v >> 24); o.push_back(v >> 16); o.push_back(v >> 8); o.push_back(v); }
        else { o.push_back(v); o.push_back(v >> 8); o.push_back(v >> 16); o.push_back(v >> 24); }
    }
    void set32(size_t at, uint32_t v) { Bytes t; put32(t, v); for (int k = 0; k < 4; k++) b[at + k] = t[k]; }
    void align() { while (b.size() % 4) b.push_back(0); }
    uint32_t idx(std::vector<std::string>& v, const std::string& s) {
        for (size_t k = 0; k < v.size(); k++) if (v[k] == s) return (uint32_t)k;
        v.push_back(s);
        return (uint32_t)v.size() - 1;
    }
    void collect(const ByamlNode& n) {
        if (n.kind == ByamlKind::String) idx(strings, n.s);
        for (const auto& i : n.items) collect(i);
        for (const auto& f : n.fields) { idx(names, f.first); collect(f.second); }
    }
    static uint8_t type_of(const ByamlNode& n) {
        switch (n.kind) {
            case ByamlKind::Null: return 0xFF; case ByamlKind::Bool: return 0xD0; case ByamlKind::Int: return 0xD1; case ByamlKind::Float: return 0xD2;
            case ByamlKind::UInt: return 0xD3; case ByamlKind::Int64: return 0xD4; case ByamlKind::UInt64: return 0xD5; case ByamlKind::Double: return 0xD6;
            case ByamlKind::String: return 0xA0; case ByamlKind::Binary: return 0xA1; case ByamlKind::Array: return 0xC0; case ByamlKind::Hash: return 0xC1;
        }
        return 0xFF;
    }
    // the 4-byte word a node is stored as in its parent (writing any out-of-line data first)
    uint32_t word(const ByamlNode& n) {
        switch (n.kind) {
            case ByamlKind::Null: return 0;
            case ByamlKind::Bool: return n.b ? 1 : 0;
            case ByamlKind::Int: return (uint32_t)(int32_t)n.i;
            case ByamlKind::UInt: return (uint32_t)n.u;
            case ByamlKind::Float: { float f = (float)n.f; uint32_t v; memcpy(&v, &f, 4); return v; }
            case ByamlKind::String: return idx(strings, n.s);
            case ByamlKind::Int64: case ByamlKind::UInt64: case ByamlKind::Double: {
                uint64_t v = n.kind == ByamlKind::Int64 ? (uint64_t)n.i : n.kind == ByamlKind::UInt64 ? n.u : 0;
                if (n.kind == ByamlKind::Double) memcpy(&v, &n.f, 8);
                align();
                uint32_t at = (uint32_t)b.size();
                if (big) { put32(b, (uint32_t)(v >> 32)); put32(b, (uint32_t)v); } else { put32(b, (uint32_t)v); put32(b, (uint32_t)(v >> 32)); }
                return at;
            }
            case ByamlKind::Binary: { align(); uint32_t at = (uint32_t)b.size(); put32(b, (uint32_t)n.s.size()); for (char c : n.s) b.push_back((uint8_t)c); return at; }
            default: return container(n);
        }
    }
    uint32_t container(const ByamlNode& n) {
        std::vector<uint32_t> words;
        if (n.kind == ByamlKind::Array) for (const auto& i : n.items) words.push_back(word(i));
        else for (const auto& f : n.fields) words.push_back(word(f.second));
        align();
        uint32_t at = (uint32_t)b.size();
        size_t cnt = n.kind == ByamlKind::Array ? n.items.size() : n.fields.size();
        Bytes c3; if (big) { c3 = {(uint8_t)(cnt >> 16), (uint8_t)(cnt >> 8), (uint8_t)cnt}; } else { c3 = {(uint8_t)cnt, (uint8_t)(cnt >> 8), (uint8_t)(cnt >> 16)}; }
        b.push_back(n.kind == ByamlKind::Array ? 0xC0 : 0xC1);
        for (uint8_t x : c3) b.push_back(x);
        if (n.kind == ByamlKind::Array) {
            for (const auto& i : n.items) b.push_back(type_of(i));
            align();
            for (uint32_t w : words) put32(b, w);
        } else {
            for (size_t k = 0; k < cnt; k++) {
                uint32_t ki = idx(names, n.fields[k].first), ty = type_of(n.fields[k].second);
                put32(b, big ? (ki << 8) | ty : ki | (ty << 24));
                put32(b, words[k]);
            }
        }
        return at;
    }
    Bytes table(const std::vector<std::string>& v) const {
        Bytes t;
        t.push_back(0xC2);
        size_t cnt = v.size();
        if (big) { t.push_back(cnt >> 16); t.push_back(cnt >> 8); t.push_back(cnt); } else { t.push_back(cnt); t.push_back(cnt >> 8); t.push_back(cnt >> 16); }
        uint32_t off = 4 + 4 * (uint32_t)(cnt + 1);
        std::vector<uint32_t> offs;
        for (const auto& s : v) { offs.push_back(off); off += (uint32_t)s.size() + 1; }
        offs.push_back(off);
        for (uint32_t o : offs) put32(t, o);
        for (const auto& s : v) { for (char c : s) t.push_back((uint8_t)c); t.push_back(0); }
        while (t.size() % 4) t.push_back(0);
        return t;
    }
};

static Bytes build(const ByamlNode& root, bool big = false, int version = 2) {
    W w; w.big = big; w.version = version;
    w.collect(root);
    // layout: header, names table, strings table, then the nodes; the tables' sizes do not depend on the nodes, so they go first
    // (the string table is complete after collect, and word() never adds a string that collect did not see)
    Bytes nt = w.table(w.names), st = w.table(w.strings);
    w.b.assign(16, 0);
    w.b[0] = big ? 'B' : 'Y'; w.b[1] = big ? 'Y' : 'B';
    if (big) { w.b[2] = 0; w.b[3] = (uint8_t)version; } else { w.b[2] = (uint8_t)version; w.b[3] = 0; }
    uint32_t names_at = w.names.empty() ? 0 : 16;
    uint32_t strs_at = w.strings.empty() ? 0 : 16 + (uint32_t)(w.names.empty() ? 0 : nt.size());
    if (!w.names.empty()) w.b.insert(w.b.end(), nt.begin(), nt.end());
    if (!w.strings.empty()) w.b.insert(w.b.end(), st.begin(), st.end());
    uint32_t root_at = (root.kind == ByamlKind::Null) ? 0 : w.container(root);
    w.set32(4, names_at); w.set32(8, strs_at); w.set32(12, root_at);
    return w.b;
}

static ByamlNode I(int64_t v) { ByamlNode n; n.kind = ByamlKind::Int; n.i = v; return n; }
static ByamlNode U(uint64_t v) { ByamlNode n; n.kind = ByamlKind::UInt; n.u = v; return n; }
static ByamlNode F(double v) { ByamlNode n; n.kind = ByamlKind::Float; n.f = (float)v; return n; }
static ByamlNode S(const std::string& s) { ByamlNode n; n.kind = ByamlKind::String; n.s = s; return n; }
static ByamlNode B(bool v) { ByamlNode n; n.kind = ByamlKind::Bool; n.b = v; return n; }
static ByamlNode A(std::vector<ByamlNode> v) { ByamlNode n; n.kind = ByamlKind::Array; n.items = std::move(v); return n; }
static ByamlNode H(std::vector<ByamlField> v) { ByamlNode n; n.kind = ByamlKind::Hash; n.fields = std::move(v); return n; }

static bool parse(const Bytes& b, ByamlNode* r, std::string* err) { return byaml_parse(b.data(), b.size(), r, err); }

// ---- the reader -------------------------------------------------------------------------------------------------------------------

static ByamlNode all_types() {
    ByamlNode n64; n64.kind = ByamlKind::Int64; n64.i = -5000000000LL;
    ByamlNode u64; u64.kind = ByamlKind::UInt64; u64.u = 0xFFFFFFFFFFFFFFF0ull;
    ByamlNode d; d.kind = ByamlKind::Double; d.f = 0.1;
    ByamlNode bin; bin.kind = ByamlKind::Binary; bin.s = std::string("\x01\x00\xFF", 3);
    ByamlNode nul;
    return H({{"str", S("hello")}, {"bool", B(true)}, {"no", B(false)}, {"int", I(-7)}, {"uint", U(4000000000u)}, {"float", F(1.5)}, {"null", nul},
              {"i64", n64}, {"u64", u64}, {"f64", d}, {"bin", bin}, {"arr", A({I(1), S("two"), F(3), A({}), H({})})}, {"hash", H({{"inner", I(9)}})}});
}

static void check_all(const ByamlNode& r) {
    CHECK(r.kind == ByamlKind::Hash && r.fields.size() == 13, "the root is a hash of 13 fields");
    const ByamlNode* p;
    CHECK((p = r.find("str")) && p->kind == ByamlKind::String && p->s == "hello", "a string");
    CHECK((p = r.find("bool")) && p->kind == ByamlKind::Bool && p->b, "true");
    CHECK((p = r.find("no")) && p->kind == ByamlKind::Bool && !p->b, "false");
    CHECK((p = r.find("int")) && p->kind == ByamlKind::Int && p->i == -7 && p->as_int() == -7, "a signed 32-bit integer");
    CHECK((p = r.find("uint")) && p->kind == ByamlKind::UInt && p->u == 4000000000u, "an unsigned 32-bit integer above 2^31");
    CHECK((p = r.find("float")) && p->kind == ByamlKind::Float && p->f == 1.5 && p->as_double() == 1.5, "a float");
    CHECK((p = r.find("null")) && p->kind == ByamlKind::Null, "null");
    CHECK((p = r.find("i64")) && p->kind == ByamlKind::Int64 && p->i == -5000000000LL, "a signed 64-bit integer");
    CHECK((p = r.find("u64")) && p->kind == ByamlKind::UInt64 && p->u == 0xFFFFFFFFFFFFFFF0ull, "an unsigned 64-bit integer");
    CHECK((p = r.find("f64")) && p->kind == ByamlKind::Double && p->f == 0.1, "a double");
    CHECK((p = r.find("bin")) && p->kind == ByamlKind::Binary && p->s == std::string("\x01\x00\xFF", 3), "a binary blob with a zero byte");
    CHECK((p = r.find("arr")) && p->items.size() == 5 && p->items[1].s == "two" && p->items[3].kind == ByamlKind::Array && p->items[4].kind == ByamlKind::Hash,
          "an array of mixed kinds with an empty array and an empty hash");
    CHECK((p = r.find("hash")) && p->find("inner") && p->find("inner")->i == 9, "a nested hash");
    CHECK(r.find("missing") == nullptr, "a missing key is null");
}

static void test_by_all_types() {
    for (int big = 0; big < 2; big++) {
        ByamlNode r; std::string err;
        Bytes b = build(all_types(), big != 0, 2);
        CHECK(parse(b, &r, &err), big ? "big-endian version 2 parses" : "little-endian version 2 parses");
        check_all(r);
    }
    ByamlNode r; std::string err;
    CHECK(parse(build(all_types(), false, 3), &r, &err), "version 3 parses");
}

static void test_by_v1() {
    ByamlNode r; std::string err;
    ByamlNode doc = H({{"a", I(1)}, {"b", S("x")}, {"c", A({F(0.25), B(true)})}});
    CHECK(parse(build(doc, false, 1), &r, &err) && r.find("a")->i == 1 && r.find("c")->items[0].f == 0.25, "a version 1 file of the types it has");
    ByamlNode n64; n64.kind = ByamlKind::Int64; n64.i = 1;
    CHECK(!parse(build(H({{"x", n64}}), false, 1), &r, &err) && r.kind == ByamlKind::Null, "a 64-bit value in a version 1 file is refused and leaves nothing");
    ByamlNode bin; bin.kind = ByamlKind::Binary; bin.s = "ab";
    CHECK(!parse(build(H({{"x", bin}}), false, 1), &r, &err), "a binary value in a version 1 file is refused");
}

static void test_by_roots() {
    ByamlNode r; std::string err;
    CHECK(parse(build(ByamlNode(), false, 2), &r, &err) && r.kind == ByamlKind::Null, "a file with root offset 0 is an empty (null) tree");
    CHECK(parse(build(A({I(1), I(2)}), false, 2), &r, &err) && r.items.size() == 2, "an array root");
    CHECK(parse(build(H({}), false, 2), &r, &err) && r.kind == ByamlKind::Hash && r.fields.empty(), "an empty hash root");
    CHECK(parse(build(A({}), false, 2), &r, &err) && r.kind == ByamlKind::Array && r.items.empty(), "an empty array root");
}

static void test_by_hostile() {
    ByamlNode r; std::string err;
    Bytes good = build(all_types(), false, 2);
    // every truncation of a good file is refused (none may read past the end)
    int refused = 0, kept = 0;
    for (size_t cut = 0; cut < good.size(); cut++) {
        Bytes t(good.begin(), good.begin() + cut);
        if (parse(t, &r, &err)) kept++; else refused++;
    }
    CHECK(refused > 0 && kept == 0, "every truncated prefix of a good file is refused");
    Bytes b = good; b[0] = 'X';
    CHECK(!parse(b, &r, &err) && err.find("not BYAML") != std::string::npos, "a wrong magic is refused");
    b = good; b[2] = 0; CHECK(!parse(b, &r, &err), "version 0 is refused");
    b = good; b[2] = 9; CHECK(!parse(b, &r, &err), "version 9 is refused");
    b = good; b[2] = 4; CHECK(!parse(b, &r, &err), "version 4 is refused");
    b = good; for (int k = 0; k < 4; k++) b[12 + k] = 0xFF; CHECK(!parse(b, &r, &err), "a root offset past the file is refused");
    b = good; b[16] = 0xC0; CHECK(!parse(b, &r, &err), "a key table of the wrong type is refused");
    b = good; for (int k = 0; k < 4; k++) b[4 + k] = 0xFF; CHECK(!parse(b, &r, &err), "a table offset past the file is refused");
    CHECK(!parse(Bytes(), &r, &err) && !parse(Bytes(15, 0), &r, &err), "an empty or short buffer is refused");

    // a container that holds itself: an array whose one element is the array
    {
        Bytes s = {'Y', 'B', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0,
                   0xC0, 1, 0, 0, 0xC0, 0, 0, 0, 16, 0, 0, 0};
        CHECK(!parse(s, &r, &err) && err.find("holds itself") != std::string::npos, "an array that contains itself is refused");
    }
    // nesting deeper than the cap
    {
        ByamlNode deep = A({});
        for (int k = 0; k < kByamlMaxDepth + 3; k++) deep = A({deep});
        CHECK(!parse(build(deep, false, 2), &r, &err) && err.find("deeper") != std::string::npos, "nesting beyond the cap is refused");
        ByamlNode ok = A({});
        for (int k = 0; k < kByamlMaxDepth - 2; k++) ok = A({ok});
        CHECK(parse(build(ok, false, 2), &r, &err), "nesting inside the cap is read");
    }
    // an array that claims a huge count
    {
        Bytes s = {'Y', 'B', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0xC0, 0xFF, 0xFF, 0xFF};
        CHECK(!parse(s, &r, &err), "an array that claims 16 million elements in 4 bytes is refused");
        Bytes h = {'Y', 'B', 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0xC1, 0xFF, 0xFF, 0xFF};
        CHECK(!parse(h, &r, &err), "a hash that claims 16 million entries is refused");
    }
    // a key index and a string index beyond their tables
    {
        ByamlNode doc = H({{"k", S("v")}});
        Bytes d = build(doc, false, 2);
        // the hash entry is the last 8 bytes before nothing else: find it by its type byte 0xA0
        size_t at = 0;
        for (size_t k = 16; k + 8 <= d.size(); k++) if (d[k + 3] == 0xA0 && d[k] == 0 && d[k + 1] == 0 && d[k + 2] == 0) at = k;
        CHECK(at != 0, "(setup) the hash entry was found");
        Bytes bad = d; bad[at] = 7;            // key index 7 of 1
        CHECK(!parse(bad, &r, &err) && err.find("key index") != std::string::npos, "a key index past the key table is refused");
        bad = d; bad[at + 4] = 9;               // string index 9 of 1
        CHECK(!parse(bad, &r, &err) && err.find("string index") != std::string::npos, "a string index past the string table is refused");
        bad = d; bad[at + 3] = 0x77;            // an unknown value type
        CHECK(!parse(bad, &r, &err) && err.find("unknown value type") != std::string::npos, "an unknown value type is refused");
        bad = d; bad[at + 3] = 0xC0; bad[at + 4] = 0; bad[at + 5] = 0; bad[at + 6] = 0; bad[at + 7] = 0;   // an array value pointing at offset 0 (the header)
        CHECK(!parse(bad, &r, &err), "a container value pointing at something that is not a container is refused");
    }
    // a string table entry with no end
    {
        Bytes d = build(H({{"k", S("value")}}), false, 2);
        size_t last = 0;
        for (size_t k = 0; k + 5 <= d.size(); k++) if (memcmp(&d[k], "value", 5) == 0) last = k;
        Bytes bad = d;
        for (int k = 0; k < 6; k++) bad[last + k] = 'z';       // overwrites the NUL
        CHECK(!parse(bad, &r, &err), "a string with no terminating zero inside its table entry is refused");
    }
    // a table whose offsets go backwards
    {
        Bytes d = build(H({{"k1", I(1)}, {"k2", I(2)}}), false, 2);
        Bytes bad = d;
        // key table at 16: type, count(3), offsets: swap first two offsets
        for (int k = 0; k < 4; k++) std::swap(bad[20 + k], bad[24 + k]);
        CHECK(!parse(bad, &r, &err), "table offsets out of order are refused");
    }
    // non-UTF-8 text is kept byte for byte
    {
        std::string odd = "a\x83L\xFF";
        CHECK(parse(build(H({{"s", S(odd)}}), false, 2), &r, &err) && r.find("s") && r.find("s")->s == odd, "a string that is not UTF-8 is kept as its bytes");
    }
}

static void test_by_limits() {
    // many nodes in one array stay fast and exact
    std::vector<ByamlNode> v;
    for (int k = 0; k < 20000; k++) v.push_back(I(k));
    ByamlNode r; std::string err;
    CHECK(parse(build(A(v), false, 2), &r, &err) && r.items.size() == 20000 && r.items[19999].i == 19999, "an array of 20,000 integers");
}

// ---- the stage reader --------------------------------------------------------------------------------------------------------------

static ByamlNode actor(int id, int type, int unique, std::vector<ByamlNode> arg, std::vector<ByamlNode> flg, const char* name, int serial) {
    std::vector<ByamlField> f = {{"ARG", A(arg)}, {"CLP", I(-1)}, {"FLG", A(flg)}, {"ID", I(id)}, {"LNK", A({})},
        {"RIL", A({})}, {"SRT", A({F(1), F(1), F(1), F(0), F(0.5), F(0), F(10), F(20), F(30)})}, {"TYP", I(type)}, {"UNQ", I(unique)}};
    if (name) f.push_back({"NME", S(name)});
    if (serial >= 0) f.push_back({"SER", I(serial)});
    return H(f);
}

static ByamlNode made_up_stage() {
    ByamlNode maiamai = actor(kMaiamaiActorId, 4, 35, {I(47), I(4), I(0)}, {I(4), I(0), I(950), I(0)}, nullptr, 8);
    ByamlNode other = actor(7, 6, 36, {I(1)}, {I(0), I(0), I(0), I(0)}, "somewhere", -1);
    ByamlNode maiamai2 = actor(kMaiamaiActorId, 4, 37, {I(3), I(8)}, {I(4), I(0), I(950), I(0)}, nullptr, 9);
    ByamlNode sys = actor(27, 6, 1, {}, {I(0), I(0), I(0), I(0)}, "Invalid", -1);
    return H({{"Objs", A({maiamai, other, maiamai2})}, {"Rails", A({H({{"UNQ", I(0)}})})}, {"System", A({sys})}});
}

static void test_st_reads() {
    ByamlNode root; std::string err;
    CHECK(parse(build(made_up_stage(), false, 1), &root, &err), "(setup) the made-up stage parses");
    Stage s;
    CHECK(stage_from_byaml(root, &s, &err), "the made-up stage reads");
    CHECK(s.actors.size() == 4 && s.object_count == 3 && s.rail_count == 1, "three objects, one system part, one rail");
    const StageActor& a = s.actors[0];
    CHECK(a.id == kMaiamaiActorId && a.type == 4 && a.unique == 35 && a.serial == 8 && a.clip == -1 && a.name.empty() && !a.system, "an actor's ID, TYP, UNQ, SER, CLP and no name");
    CHECK(a.scale[0] == 1 && a.rotation[1] == 0.5f && a.position[0] == 10 && a.position[1] == 20 && a.position[2] == 30, "SRT is scale, rotation, translation");
    CHECK(a.args.size() == 3 && a.args[0] == 47 && a.args[1] == 4 && a.flags[2] == 950 && a.flags[0] == 4, "ARG and FLG");
    CHECK(s.actors[1].name == "somewhere" && s.actors[1].serial == -1, "a named actor with no SER");
    CHECK(s.actors[3].system && s.actors[3].name == "Invalid", "the System list's entry is marked");
    std::vector<MaiamaiPlace> m = maiamai_in_stage(s);
    CHECK(m.size() == 2 && m[0].number == 47 && m[0].hiding == 4 && m[0].appear_flag == 950 && m[0].position[2] == 30 && m[1].number == 3 && m[1].hiding == 8,
          "the Maiamai actors are found by their kind, with number, hiding, position and flag");
}

static void test_st_refuses() {
    std::string err;
    Stage s;
    ByamlNode r;
    CHECK(!stage_from_byaml(A({}), &s, &err), "a stage whose root is not a hash is refused");
    CHECK(!stage_from_byaml(H({{"Objs", A({})}}), &s, &err), "a stage with no System list is refused");
    CHECK(!stage_from_byaml(H({{"Objs", I(1)}, {"System", A({})}}), &s, &err), "a stage whose Objs is not a list is refused");
    CHECK(!stage_from_byaml(H({{"Objs", A({I(3)})}, {"System", A({})}}), &s, &err) && s.actors.empty(), "an entry that is not a hash is refused and leaves nothing");
    ByamlNode no_id = H({{"ARG", A({})}, {"SRT", A({F(0), F(0), F(0), F(0), F(0), F(0), F(0), F(0), F(0)})}, {"TYP", I(1)}, {"UNQ", I(1)}});
    CHECK(!stage_from_byaml(H({{"Objs", A({no_id})}, {"System", A({})}}), &s, &err), "an entry with no ID is refused");
    ByamlNode short_srt = actor(1, 1, 1, {}, {I(0), I(0), I(0), I(0)}, nullptr, -1);
    for (auto& f : short_srt.fields) if (f.first == "SRT") f.second = A({F(1)});
    CHECK(!stage_from_byaml(H({{"Objs", A({short_srt})}, {"System", A({})}}), &s, &err), "an SRT of one number is refused");
    ByamlNode text_arg = actor(1, 1, 1, {S("x")}, {I(0), I(0), I(0), I(0)}, nullptr, -1);
    CHECK(!stage_from_byaml(H({{"Objs", A({text_arg})}, {"System", A({})}}), &s, &err), "a text ARG is refused");
    ByamlNode three_flg = actor(1, 1, 1, {}, {I(0), I(0), I(0)}, nullptr, -1);
    CHECK(!stage_from_byaml(H({{"Objs", A({three_flg})}, {"System", A({})}}), &s, &err), "an FLG of three numbers is refused");
    ByamlNode num_name = actor(1, 1, 1, {}, {I(0), I(0), I(0), I(0)}, nullptr, -1);
    num_name.fields.push_back({"NME", I(4)});
    CHECK(!stage_from_byaml(H({{"Objs", A({num_name})}, {"System", A({})}}), &s, &err), "a numeric NME is refused");
}

static void test_st_course() {
    std::vector<CourseMaiamai> k; std::string err;
    ByamlNode course = H({{"KST", A({A({I(38), I(6)}), A({I(27), I(4)}), A({I(1), I(0)})})}, {"FLR", A({I(1)})}});
    CHECK(course_maiamai_from_byaml(course, &k, &err) && k.size() == 3 && k[0].number == 38 && k[0].group == 6 && k[2].group == 0, "a course's Maiamai table");
    CHECK(course_maiamai_from_byaml(H({{"FLR", A({})}}), &k, &err) && k.empty(), "a course with no table has no Maiamai");
    CHECK(!course_maiamai_from_byaml(H({{"KST", A({A({I(1)})})}}), &k, &err) && k.empty(), "an entry of one number is refused");
    CHECK(!course_maiamai_from_byaml(H({{"KST", I(3)}}), &k, &err), "a KST that is not a list is refused");
    CHECK(!course_maiamai_from_byaml(A({}), &k, &err), "a course whose root is a list is refused");
    std::vector<CourseStage> cs;
    ByamlNode set = H({{"SET", A({H({{"NME", S("FieldLight18")}, {"POS", A({F(0), F(0), F(0)})}}), H({{"NME", S("FieldLight27")}, {"POS", A({F(16), F(0), F(48)})}})})}});
    CHECK(course_stages_from_byaml(set, &cs, &err) && cs.size() == 2 && cs[1].name == "FieldLight27" && cs[1].origin[0] == 16 && cs[1].origin[1] == 0 && cs[1].origin[2] == 48, "a course's stage list: name and origin");
    CHECK(course_stages_from_byaml(H({{"FLR", A({})}}), &cs, &err) && cs.empty(), "a course with no stage list has no stages");
    CHECK(!course_stages_from_byaml(H({{"SET", A({H({{"NME", S("a")}, {"POS", A({F(1), F(2)})}})})}}), &cs, &err) && cs.empty(), "an origin of two numbers is refused");
    CHECK(!course_stages_from_byaml(H({{"SET", A({H({{"POS", A({F(1), F(2), F(3)})}})})}}), &cs, &err), "a stage with no name is refused");
    CHECK(!course_stages_from_byaml(H({{"SET", I(1)}}), &cs, &err) && !course_stages_from_byaml(A({}), &cs, &err), "a stage list that is not a list, and a root that is not a hash, are refused");
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    struct T { const char* name; void (*fn)(); } tests[] = {
        {"by_all_types", test_by_all_types}, {"by_v1", test_by_v1}, {"by_roots", test_by_roots}, {"by_hostile", test_by_hostile},
        {"by_limits", test_by_limits}, {"st_reads", test_st_reads}, {"st_refuses", test_st_refuses}, {"st_course", test_st_course}};
    int ran = 0;
    for (const T& t : tests)
        if (argc < 2 || strcmp(argv[1], t.name) == 0) { t.fn(); ran++; }
    printf("byaml_tests: %d tests, %d checks, %d failed\n", ran, g_checks, g_failed);
    return g_failed ? 1 : 0;
}
