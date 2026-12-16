#include "byaml.h"

#include <cmath>
#include <cstring>
#include <set>

namespace albw_assets {

double ByamlNode::as_double() const {
    switch (kind) {
        case ByamlKind::Int: case ByamlKind::Int64: return (double)i;
        case ByamlKind::UInt: case ByamlKind::UInt64: return (double)u;
        case ByamlKind::Float: case ByamlKind::Double: return f;
        default: return 0;
    }
}

int64_t ByamlNode::as_int() const {
    switch (kind) {
        case ByamlKind::Int: case ByamlKind::Int64: return i;
        case ByamlKind::UInt: case ByamlKind::UInt64: return (int64_t)u;
        case ByamlKind::Float: case ByamlKind::Double: return std::isfinite(f) && std::fabs(f) < 9.2e18 ? (int64_t)f : 0;
        default: return 0;
    }
}

const ByamlNode* ByamlNode::find(const std::string& key) const {
    if (kind != ByamlKind::Hash) return nullptr;
    for (const auto& p : fields) if (p.first == key) return &p.second;
    return nullptr;
}

namespace {

enum : uint8_t { T_STRING = 0xA0, T_BINARY = 0xA1, T_ARRAY = 0xC0, T_HASH = 0xC1, T_TABLE = 0xC2,
                 T_BOOL = 0xD0, T_S32 = 0xD1, T_F32 = 0xD2, T_U32 = 0xD3, T_S64 = 0xD4, T_U64 = 0xD5, T_F64 = 0xD6, T_NULL = 0xFF };

struct Fail { std::string why; };

struct Reader {
    const uint8_t* d;
    size_t n;
    bool big = false;
    int version = 0;
    size_t nodes = 0;
    std::vector<std::string> names, strings;

    [[noreturn]] void fail(const std::string& why) { throw Fail{why}; }
    void need(uint64_t off, uint64_t size) {
        if (off > n || size > n || off + size > n) fail("a read of " + std::to_string(size) + " bytes at " + std::to_string(off) + " runs past the end (" + std::to_string(n) + ")");
    }
    uint16_t u16(uint64_t off) { need(off, 2); return big ? (uint16_t)((d[off] << 8) | d[off + 1]) : (uint16_t)(d[off] | (d[off + 1] << 8)); }
    uint32_t u32(uint64_t off) {
        need(off, 4);
        return big ? ((uint32_t)d[off] << 24) | ((uint32_t)d[off + 1] << 16) | ((uint32_t)d[off + 2] << 8) | d[off + 3]
                   : ((uint32_t)d[off + 3] << 24) | ((uint32_t)d[off + 2] << 16) | ((uint32_t)d[off + 1] << 8) | d[off];
    }
    uint64_t u64(uint64_t off) {
        need(off, 8);
        uint64_t a = u32(off), b = u32(off + 4);
        return big ? (a << 32) | b : (b << 32) | a;
    }
    uint32_t count(uint64_t off) {
        need(off, 4);
        return big ? ((uint32_t)d[off + 1] << 16) | ((uint32_t)d[off + 2] << 8) | d[off + 3]
                   : ((uint32_t)d[off + 3] << 16) | ((uint32_t)d[off + 2] << 8) | d[off + 1];
    }

    std::vector<std::string> table(uint32_t off) {
        need(off, 4);
        if (d[off] != T_TABLE) fail("the table at " + std::to_string(off) + " is not type 0xC2");
        uint32_t cnt = count(off);
        need((uint64_t)off + 4, ((uint64_t)cnt + 1) * 4);
        std::vector<uint32_t> offs(cnt + 1);
        for (uint32_t i = 0; i <= cnt; i++) offs[i] = u32((uint64_t)off + 4 + 4ull * i);
        std::vector<std::string> out;
        for (uint32_t i = 0; i < cnt; i++) {
            if (offs[i] > offs[i + 1]) fail("table entry " + std::to_string(i) + " out of order");
            uint64_t a = (uint64_t)off + offs[i], b = (uint64_t)off + offs[i + 1];
            if (a > n || b > n) fail("table entry " + std::to_string(i) + " runs past the end");
            const uint8_t* z = (const uint8_t*)memchr(d + a, 0, (size_t)(b - a));
            if (!z) fail("table entry " + std::to_string(i) + " has no end");
            out.emplace_back((const char*)d + a, (size_t)(z - (d + a)));
        }
        return out;
    }

    void bump() { if (++nodes > kByamlMaxNodes) fail("more than " + std::to_string(kByamlMaxNodes) + " nodes"); }

    void value(uint8_t t, uint32_t w, std::set<uint32_t>& path, int depth, ByamlNode* out) {
        switch (t) {
            case T_STRING:
                if (w >= strings.size()) fail("string index " + std::to_string(w) + " of " + std::to_string(strings.size()));
                out->kind = ByamlKind::String; out->s = strings[w]; return;
            case T_BOOL: out->kind = ByamlKind::Bool; out->b = w != 0; return;
            case T_S32: out->kind = ByamlKind::Int; out->i = (int32_t)w; return;
            case T_U32: out->kind = ByamlKind::UInt; out->u = w; return;
            case T_F32: { float f; memcpy(&f, &w, 4); out->kind = ByamlKind::Float; out->f = f; return; }
            case T_NULL: out->kind = ByamlKind::Null; return;
            case T_S64: case T_U64: case T_F64: {
                if (version < 2) fail("64-bit type in a version 1 file");
                uint64_t v = u64(w);
                if (t == T_S64) { out->kind = ByamlKind::Int64; out->i = (int64_t)v; }
                else if (t == T_U64) { out->kind = ByamlKind::UInt64; out->u = v; }
                else { double f; memcpy(&f, &v, 8); out->kind = ByamlKind::Double; out->f = f; }
                return;
            }
            case T_BINARY: {
                if (version < 2) fail("binary type in a version 1 file");
                uint32_t size = u32(w);
                need((uint64_t)w + 4, size);
                out->kind = ByamlKind::Binary; out->s.assign((const char*)d + w + 4, size); return;
            }
            case T_ARRAY: case T_HASH:
                need(w, 4);
                if (d[w] != t) fail("a container value points at a node of another type");
                node(w, t, path, depth + 1, out);
                return;
            default: fail("unknown value type " + std::to_string(t));
        }
    }

    void node(uint32_t off, uint8_t t, std::set<uint32_t>& path, int depth, ByamlNode* out) {
        if (depth > kByamlMaxDepth) fail("nested deeper than " + std::to_string(kByamlMaxDepth));
        if (t != T_ARRAY && t != T_HASH) fail("not a container");
        if (path.count(off)) fail("a container that holds itself");
        path.insert(off);
        uint32_t cnt = count(off);
        if (t == T_ARRAY) {
            uint64_t types_at = (uint64_t)off + 4, vals_at = (uint64_t)off + 4 + ((cnt + 3ull) & ~3ull);
            need(types_at, cnt);
            need(vals_at, (uint64_t)cnt * 4);
            out->kind = ByamlKind::Array;
            out->items.resize(cnt);
            for (uint32_t i = 0; i < cnt; i++) { bump(); value(d[types_at + i], u32(vals_at + 4ull * i), path, depth, &out->items[i]); }
        } else {
            need((uint64_t)off + 4, (uint64_t)cnt * 8);
            out->kind = ByamlKind::Hash;
            out->fields.resize(cnt);
            for (uint32_t i = 0; i < cnt; i++) {
                uint64_t e = (uint64_t)off + 4 + 8ull * i;
                bump();
                uint32_t kw = u32(e), ki, ty;
                if (big) { ki = kw >> 8; ty = kw & 0xFF; } else { ki = kw & 0xFFFFFF; ty = kw >> 24; }
                if (ki >= names.size()) fail("key index " + std::to_string(ki) + " of " + std::to_string(names.size()));
                out->fields[i].first = names[ki];
                value((uint8_t)ty, u32(e + 4), path, depth, &out->fields[i].second);
            }
        }
        path.erase(off);
    }
};

}  // namespace

bool byaml_parse(const uint8_t* data, size_t size, ByamlNode* root, std::string* error) {
    Reader r;
    r.d = data; r.n = size;
    *root = ByamlNode();
    try {
        if (size < 16) r.fail("shorter than the 16-byte header");
        if (data[0] == 'Y' && data[1] == 'B') r.big = false;
        else if (data[0] == 'B' && data[1] == 'Y') r.big = true;
        else r.fail("not BYAML (no YB or BY)");
        r.version = r.u16(2);
        if (r.version < 1 || r.version > 4) r.fail("version " + std::to_string(r.version) + " is not one we read");
        uint32_t names = r.u32(4), strings = r.u32(8), rootoff = r.u32(12);
        if (r.version == 4) r.fail("version 4 (the data-offset word) is not in the dump and is not read");
        if (names) r.names = r.table(names);
        if (strings) r.strings = r.table(strings);
        if (rootoff) {
            if (rootoff >= size) r.fail("root offset past the file");
            uint8_t t = data[rootoff];
            if (t != T_ARRAY && t != T_HASH) r.fail("the root is not an array or a hash");
            std::set<uint32_t> path;
            r.node(rootoff, t, path, 0, root);
        }
        return true;
    } catch (const Fail& f) {
        *root = ByamlNode();
        if (error) *error = f.why;
        return false;
    }
}

}  // namespace albw_assets
