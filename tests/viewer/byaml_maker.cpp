// Made-up BYAML files as the game's reader takes them (docs/assets.md, "The game's own reader": version 1, its tables and
// hashes sorted): a message map (Message.byaml: set name -> the layouts whose messages it holds) and stage files.
#include <algorithm>
#include <cstring>
#include <set>

#include "maker.h"

namespace {

struct Field;

// A value: its type byte, its word, or what it holds.
struct Node {
    uint8_t type = 0xFF;
    uint32_t word = 0;
    std::string text;
    std::vector<Node> items;
    std::vector<Field> fields;
};
struct Field {
    std::string key;
    Node value;
};

Node I(int32_t v) { Node n; n.type = 0xD1; n.word = uint32_t(v); return n; }
Node F(float v) { Node n; n.type = 0xD2; std::memcpy(&n.word, &v, 4); return n; }
Node S(const std::string& s) { Node n; n.type = 0xA0; n.text = s; return n; }
Node A(std::vector<Node> v) { Node n; n.type = 0xC0; n.items = std::move(v); return n; }
Node H(std::vector<Field> v) { Node n; n.type = 0xC1; n.fields = std::move(v); return n; }

void put32(Blob& b, uint32_t v) {
    for (int k = 0; k < 4; k++) b.push_back(uint8_t(v >> (8 * k)));
}
void align(Blob& b) {
    while (b.size() % 4) b.push_back(0);
}

struct Writer {
    std::set<std::string> keys, texts;
    Blob b;

    void collect(const Node& n) {
        if (n.type == 0xA0) texts.insert(n.text);
        for (const Node& i : n.items) collect(i);
        for (const Field& f : n.fields) {
            keys.insert(f.key);
            collect(f.value);
        }
    }
    static uint32_t place(const std::set<std::string>& t, const std::string& s) { return uint32_t(std::distance(t.begin(), t.find(s))); }
    void table(const std::set<std::string>& t) {
        put32(b, 0xC2u | uint32_t(t.size()) << 8);
        uint32_t at = 4 + 4 * (uint32_t(t.size()) + 1);
        for (const std::string& s : t) {
            put32(b, at);
            at += uint32_t(s.size()) + 1;
        }
        put32(b, at);
        for (const std::string& s : t) b.insert(b.end(), s.c_str(), s.c_str() + s.size() + 1);
        align(b);
    }
    // The word of a value in its parent, a list's or a hash's bytes written first.
    uint32_t value(const Node& n) {
        if (n.type == 0xA0) return place(texts, n.text);
        if (n.type != 0xC0 && n.type != 0xC1) return n.word;
        std::vector<uint32_t> words;
        std::vector<Field> fields = n.fields;
        std::sort(fields.begin(), fields.end(), [](const Field& x, const Field& y) { return x.key < y.key; });
        for (const Node& i : n.items) words.push_back(value(i));
        for (const Field& f : fields) words.push_back(value(f.value));
        const uint32_t at = uint32_t(b.size());
        put32(b, n.type | uint32_t(words.size()) << 8);
        for (const Node& i : n.items) b.push_back(i.type);
        align(b);
        for (size_t k = 0; k < words.size(); k++) {
            if (n.type == 0xC1) put32(b, place(keys, fields[k].key) | uint32_t(fields[k].value.type) << 24);
            put32(b, words[k]);
        }
        return at;
    }
};

Blob build(const Node& root) {
    Writer w;
    w.collect(root);
    w.b = {'Y', 'B', 1, 0};
    w.b.resize(16);
    const auto set = [&](size_t at, size_t v) {
        for (int k = 0; k < 4; k++) w.b[at + size_t(k)] = uint8_t(v >> (8 * k));
    };
    if (!w.keys.empty()) { set(4, w.b.size()); w.table(w.keys); }
    if (!w.texts.empty()) { set(8, w.b.size()); w.table(w.texts); }
    const uint32_t at = w.value(root);
    set(12, at);
    return w.b;
}

Node stage(std::vector<Node> objs, std::vector<Node> system = {}) {
    return H({{"Objs", A(std::move(objs))}, {"Rails", A({})}, {"System", A(std::move(system))}});
}

// An entry with the fourteen "ARG" and four "FLG" numbers the game reads; no name for null.
Node entry(int id, int arg0, const char* name, float scale, float turn, float x, float z) {
    std::vector<Node> arg(13, I(0));
    arg[0] = I(arg0);
    arg.push_back(F(0));
    std::vector<Field> f = {{"ID", I(id)}, {"ARG", A(arg)}, {"FLG", A({I(4), I(0), I(950), I(0)})}, {"UNQ", I(1)}, {"TYP", I(4)},
                            {"SRT", A({F(scale), F(scale), F(scale), F(0), F(turn), F(0), F(x), F(0), F(z)})}};
    if (name) f.push_back({"NME", S(name)});
    return H(f);
}

Node placed(const char* name, float scale, float turn, float x, float z) { return entry(7, 0, name, scale, turn, x, z); }
Node maiamai_at(int id, int number, float x, float z) { return entry(id, number, nullptr, 1, 0, x, z); }
Node numbered_at(int id, float x, float z) { return entry(id, 0, "heart", 1, 0, x, z); }

Node without(Node n, const char* key) {
    n.fields.erase(std::remove_if(n.fields.begin(), n.fields.end(), [&](const Field& f) { return f.key == key; }), n.fields.end());
    return n;
}

}  // namespace

Blob make_message_map() {
    return build(H({{"Boot", A({S("Gm_AppleB")})}, {"FieldLight", A({S("Gm_ZooB")})}}));
}

Blob make_scene_stage() {
    return build(stage({placed("room_floor", 2, 0, 100, 0), placed("Invalid", 1, 0, 0, 0), placed(nullptr, 1, 0, 0, 0), placed("gone_model", 1, 0, 0, 0),
                        placed("room_floor", 1, 0.5f, 0, -30)},
                       {placed("room_floor", 1, 0, 5, 0)}));
}

Blob make_map_stage_a(int maiamai_id, int heart_id) {
    return build(stage({maiamai_at(maiamai_id, 2, 1, 2), placed("somewhere", 1, 0, 50, 50), numbered_at(heart_id, -20, -30), maiamai_at(maiamai_id, 3, 3, -4),
                        numbered_at(-1, 0, 0)},
                       {numbered_at(heart_id, 7, 7)}));
}
Blob make_map_stage_b(int maiamai_id, int heart_id) { return build(stage({numbered_at(heart_id, 8, 40), maiamai_at(maiamai_id, 1, 4, 6)})); }

Blob make_map_stage(const std::vector<MapEntry>& objs, const std::vector<MapEntry>& system) {
    const auto nodes = [](const std::vector<MapEntry>& entries) {
        std::vector<Node> out;
        for (const MapEntry& e : entries) {
            Node n = entry(e.id, e.arg0, nullptr, 1, 0, e.x, e.z);
            for (Field& f : n.fields) {
                if (f.key == "ARG") { f.value.items[10] = I(e.kind); f.value.items[11] = I(e.number); }
                if (f.key == "SRT") f.value.items[7] = F(e.y);
            }
            out.push_back(n);
        }
        return out;
    };
    return build(stage(nodes(objs), nodes(system)));
}

std::vector<Blob> make_bad_stages() {
    const Node good = placed(nullptr, 1, 0, 4, 6);
    std::vector<Blob> out = {Blob(), Blob(15, 0), Blob(64, 0), build(A({})), build(without(stage({good}), "Objs")), build(without(stage({good}), "System")),
                             build(H({{"Objs", I(1)}, {"System", A({})}})), build(stage({good, I(3)}))};
    for (const char* key : {"ID", "SRT", "ARG", "FLG"}) out.push_back(build(stage({good}, {without(good, key)})));
    return out;
}
