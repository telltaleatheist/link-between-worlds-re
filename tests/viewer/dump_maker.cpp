#include "maker.h"

#include <cstring>
#include <map>

#include "../fs/image_builder.h"
#include "../../src/platform/fs/sarc.h"

static void put_le(Blob& b, uint32_t v, int n) { for (int i = 0; i < n; i++) b.push_back((uint8_t)(v >> (8 * i))); }
static void put_f(Blob& b, float f) { uint32_t v; memcpy(&v, &f, 4); put_le(b, v, 4); }
static void put_n(Blob& b, const std::string& s, size_t n) { for (size_t i = 0; i < n; i++) b.push_back(i < s.size() ? (uint8_t)s[i] : 0); }
static Blob block(const char* magic, const Blob& body) {
    Blob b(magic, magic + 4);
    put_le(b, (uint32_t)(8 + body.size()), 4);
    b.insert(b.end(), body.begin(), body.end());
    return b;
}
static Blob pane(const std::string& name, float tx, float ty, float w, float h) {
    Blob b = {1, 0, 255, 0};
    put_n(b, name, 24);
    put_n(b, "", 8);
    const float v[] = {tx, ty, 0, 0, 0, 0, 1, 1, w, h};
    for (float f : v) put_f(b, f);
    return b;
}

Blob make_page(const std::string& name) {
    Blob lyt = {1, 0, 0, 0};
    put_f(lyt, 320); put_f(lyt, 240); put_f(lyt, 0); put_f(lyt, 0);
    put_n(lyt, name, 20);
    std::vector<Blob> blocks = {block("lyt1", lyt), block("pan1", pane("RootPane", 0, 0, 320, 240)), block("pas1", Blob()),
                                block("bnd1", pane("B_A_00", -100, 40, 60, 40)), block("bnd1", pane("B_B_00", 100, 40, 60, 40)),
                                block("bnd1", pane("B_C_00", 0, -60, 60, 40)), block("pae1", Blob())};
    Blob body;
    for (const Blob& b : blocks) body.insert(body.end(), b.begin(), b.end());
    Blob f = {'F', 'L', 'Y', 'T', 0xFF, 0xFE};
    put_le(f, 0x14, 2); put_le(f, 0x03000000, 4); put_le(f, (uint32_t)(0x14 + body.size()), 4); put_le(f, (uint32_t)blocks.size(), 2); put_le(f, 0, 2);
    f.insert(f.end(), body.begin(), body.end());
    return f;
}

Blob make_sarc(const std::vector<std::pair<std::string, Blob>>& files) {
    struct N { uint32_t hash; size_t i; };
    std::vector<N> nodes;
    for (size_t i = 0; i < files.size(); i++) nodes.push_back({albw_fs::sarc_hash(files[i].first, 0x65), i});
    std::sort(nodes.begin(), nodes.end(), [](const N& a, const N& b) { return a.hash < b.hash; });
    Blob names, data;
    std::vector<uint32_t> name_off(files.size()), start(files.size());
    for (size_t i = 0; i < files.size(); i++) {
        name_off[i] = (uint32_t)names.size();
        names.insert(names.end(), files[i].first.begin(), files[i].first.end());
        names.push_back(0);
        while (names.size() % 4) names.push_back(0);
        while (data.size() % 16) data.push_back(0);
        start[i] = (uint32_t)data.size();
        data.insert(data.end(), files[i].second.begin(), files[i].second.end());
    }
    Blob fat = {'S', 'F', 'A', 'T'};
    put_le(fat, 0xC, 2); put_le(fat, (uint32_t)files.size(), 2); put_le(fat, 0x65, 4);
    for (const N& n : nodes) {
        put_le(fat, n.hash, 4); put_le(fat, 0x01000000u | (name_off[n.i] / 4), 4);
        put_le(fat, start[n.i], 4); put_le(fat, start[n.i] + (uint32_t)files[n.i].second.size(), 4);
    }
    Blob fnt = {'S', 'F', 'N', 'T'};
    put_le(fnt, 8, 2); put_le(fnt, 0, 2);
    fnt.insert(fnt.end(), names.begin(), names.end());
    size_t data_off = 0x14 + fat.size() + fnt.size();
    data_off = (data_off + 0x7F) / 0x80 * 0x80;
    Blob out = {'S', 'A', 'R', 'C'};
    put_le(out, 0x14, 2); put_le(out, 0xFEFF, 2); put_le(out, (uint32_t)(data_off + data.size()), 4); put_le(out, (uint32_t)data_off, 4); put_le(out, 0x100, 2); put_le(out, 0, 2);
    out.insert(out.end(), fat.begin(), fat.end());
    out.insert(out.end(), fnt.begin(), fnt.end());
    out.resize(data_off, 0);
    out.insert(out.end(), data.begin(), data.end());
    return out;
}

bool write_dump(const std::string& path, const std::vector<std::pair<std::string, Blob>>& files) {
    DirSpec root;
    for (const auto& f : files) {
        DirSpec* d = &root;
        size_t pos = 0;
        std::string rest = f.first;
        for (size_t slash; (slash = rest.find('/', pos)) != std::string::npos; pos = slash + 1) {
            const std::string part = rest.substr(pos, slash - pos);
            DirSpec* next = nullptr;
            for (DirSpec& c : d->dirs) if (c.name == part) next = &c;
            if (!next) { DirSpec c; c.name = part; d->dirs.push_back(c); next = &d->dirs.back(); }
            d = next;
        }
        d->files.push_back({rest.substr(pos), f.second});
    }
    Builder b;
    Level3 l3 = b.build(root);
    ensure_scratch();
    return write_file(path, wrap_ncch(wrap_romfs(l3.bytes)));
}
