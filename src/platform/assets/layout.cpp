#include "layout.h"

#include <cmath>
#include <cstring>

namespace albw_assets {

const char* layout_status_text(LayoutStatus s) {
    switch (s) {
        case LayoutStatus::Ok: return "ok";
        case LayoutStatus::TooShort: return "shorter than a header";
        case LayoutStatus::BadMagic: return "not a layout file";
        case LayoutStatus::BadByteOrder: return "byte-order mark is not little-endian";
        case LayoutStatus::BadHeader: return "bad header size";
        case LayoutStatus::BadSize: return "the file size field is not the file size";
        case LayoutStatus::TooManyBlocks: return "too many blocks";
        case LayoutStatus::BadBlock: return "a block's size does not fit";
        case LayoutStatus::BadPane: return "a pane block is short or runs past itself";
        case LayoutStatus::BadTree: return "the pane tree's start and end blocks do not match";
        case LayoutStatus::TooManyPanes: return "too many panes";
        case LayoutStatus::TooDeep: return "nested too deep";
        case LayoutStatus::BadString: return "a string runs past its block";
        case LayoutStatus::BadMaterial: return "a material index or table is wrong";
        case LayoutStatus::BadGroup: return "a group's pane list runs past its block";
        case LayoutStatus::PartsTooDeep: return "parts nest too deep";
        case LayoutStatus::TooManyPlaced: return "too many panes once parts are expanded";
    }
    return "?";
}

const char* pane_kind_text(PaneKind k) {
    switch (k) {
        case PaneKind::Pane: return "pan1";
        case PaneKind::Picture: return "pic1";
        case PaneKind::Text: return "txt1";
        case PaneKind::Window: return "wnd1";
        case PaneKind::Bounding: return "bnd1";
        case PaneKind::Part: return "prt1";
    }
    return "?";
}

int Layout::find_pane(const std::string& name) const {
    for (size_t i = 0; i < panes.size(); i++)
        if (panes[i].name == name) return (int)i;
    return -1;
}

namespace {

struct Blk {
    const uint8_t* p;
    size_t n;    // the whole block, magic and size included
};

bool has(const Blk& b, size_t off, size_t len) { return off <= b.n && len <= b.n - off; }
uint16_t u16(const Blk& b, size_t o) { return (uint16_t)(b.p[o] | (b.p[o + 1] << 8)); }
uint32_t u32(const Blk& b, size_t o) { return (uint32_t)u16(b, o) | ((uint32_t)u16(b, o + 2) << 16); }
float f32(const Blk& b, size_t o) {
    uint32_t v = u32(b, o);
    float f;
    memcpy(&f, &v, 4);
    return f;
}

// A name in a fixed field: cut at the first NUL inside the field.
std::string fixed_name(const uint8_t* p, size_t n) {
    size_t k = 0;
    while (k < n && p[k]) k++;
    return std::string((const char*)p, k);
}

bool cstr(const Blk& b, size_t off, std::string* out) {
    if (off < 8 || off >= b.n) return false;
    size_t e = off;
    while (e < b.n && b.p[e]) e++;
    if (e >= b.n) return false;
    *out = std::string((const char*)b.p + off, e - off);
    return true;
}

bool finite(float f) { return std::isfinite(f); }

LayoutStatus read_pane(Blk b, PaneKind kind, LayoutPane* p) {
    if (b.n < 0x54) return LayoutStatus::BadPane;
    p->kind = kind;
    uint8_t flags = b.p[8];
    p->origin = b.p[9];
    p->alpha = b.p[10];
    p->visible = (flags & 1) != 0;
    p->alpha_inherited = (flags & 2) != 0;
    p->name = fixed_name(b.p + 12, 24);
    for (int i = 0; i < 3; i++) p->translate[i] = f32(b, 44 + 4 * i);
    for (int i = 0; i < 3; i++) p->rotate[i] = f32(b, 56 + 4 * i);
    for (int i = 0; i < 2; i++) p->scale[i] = f32(b, 68 + 4 * i);
    for (int i = 0; i < 2; i++) p->size[i] = f32(b, 76 + 4 * i);
    for (float f : {p->translate[0], p->translate[1], p->translate[2], p->rotate[0], p->rotate[1], p->rotate[2], p->scale[0],
                    p->scale[1], p->size[0], p->size[1]})
        if (!finite(f)) return LayoutStatus::BadPane;
    return LayoutStatus::Ok;
}

LayoutStatus check_material(const Layout& l, uint32_t m, LayoutPane* p) {
    if (!l.materials.empty() && m >= l.materials.size()) return LayoutStatus::BadMaterial;
    p->materials.push_back((int)m);
    return LayoutStatus::Ok;
}

LayoutStatus pane_extra(const Layout& l, Blk b, LayoutPane* p) {
    switch (p->kind) {
        case PaneKind::Picture:
            if (!has(b, 0x54 + 16, 2)) return LayoutStatus::BadPane;
            return check_material(l, u16(b, 0x54 + 16), p);
        case PaneKind::Text: {
            if (!has(b, 0x54, 8) || !has(b, 0x64, 4) || !has(b, 0x80, 4)) return LayoutStatus::BadPane;
            uint16_t slen = u16(b, 0x56), mat = u16(b, 0x58), font = u16(b, 0x5A);
            uint32_t stroff = u32(b, 0x64), idoff = u32(b, 0x80);
            LayoutStatus s = check_material(l, mat, p);
            if (s != LayoutStatus::Ok) return s;
            if (!l.fonts.empty() && font >= l.fonts.size()) return LayoutStatus::BadMaterial;
            std::string id;
            if (idoff && !cstr(b, idoff, &id)) return LayoutStatus::BadString;
            if (stroff && (stroff >= b.n || (uint64_t)stroff + slen > b.n)) return LayoutStatus::BadString;
            return LayoutStatus::Ok;
        }
        case PaneKind::Window: {
            if (!has(b, 0x64, 1) || !has(b, 0x68, 8)) return LayoutStatus::BadPane;
            uint8_t nframes = b.p[0x64];
            uint32_t content = u32(b, 0x68), ftab = u32(b, 0x6C);
            if (!has(b, content, 18)) return LayoutStatus::BadPane;
            LayoutStatus s = check_material(l, u16(b, content + 16), p);
            if (s != LayoutStatus::Ok) return s;
            if (nframes) {
                if (!has(b, ftab, 4u * nframes)) return LayoutStatus::BadPane;
                for (int i = 0; i < nframes; i++) {
                    uint32_t fo = u32(b, ftab + 4 * i);
                    if (!has(b, fo, 2)) return LayoutStatus::BadPane;
                    s = check_material(l, u16(b, fo), p);
                    if (s != LayoutStatus::Ok) return s;
                }
            }
            return LayoutStatus::Ok;
        }
        case PaneKind::Part: {
            if (!has(b, 0x54, 12)) return LayoutStatus::BadPane;
            uint32_t count = u32(b, 0x54);
            p->magnify[0] = f32(b, 0x58);
            p->magnify[1] = f32(b, 0x5C);
            if (!finite(p->magnify[0]) || !finite(p->magnify[1])) return LayoutStatus::BadPane;
            if (count > (b.n - 0x60) / 40) return LayoutStatus::BadPane;
            for (uint32_t i = 0; i < count; i++) {
                size_t o = 0x60 + 40 * (size_t)i;
                PartProperty pr;
                pr.name = fixed_name(b.p + o, 24);
                pr.usage = b.p[o + 24];
                pr.basic_usage = b.p[o + 25];
                pr.material_usage = b.p[o + 26];
                pr.ext_usage = b.p[o + 27];
                uint32_t basic_off = u32(b, o + 36);
                if (basic_off) {
                    if (!has(b, basic_off, 52) || basic_off < 8) return LayoutStatus::BadPane;
                    pr.has_basic = true;
                    for (int k = 0; k < 13; k++) {
                        pr.basic[k] = f32(b, basic_off + 4 * k);
                        if (!finite(pr.basic[k])) return LayoutStatus::BadPane;
                    }
                }
                p->properties.push_back(pr);
            }
            size_t name_at = 0x60 + 40 * (size_t)count;
            size_t room = name_at <= b.n ? b.n - name_at : 0;
            p->part_layout = fixed_name(b.p + name_at, room < 64 ? room : 64);
            return LayoutStatus::Ok;
        }
        default:
            return LayoutStatus::Ok;
    }
}

}  // namespace

LayoutStatus layout_parse(const uint8_t* d, size_t n, Layout* out) {
    *out = Layout();
    LayoutStatus st = [&]() -> LayoutStatus {
        Layout& l = *out;
        if (!d || n < 0x14) return LayoutStatus::TooShort;
        if (memcmp(d, "FLYT", 4) != 0) return LayoutStatus::BadMagic;
        if (d[4] != 0xFF || d[5] != 0xFE) return LayoutStatus::BadByteOrder;
        Blk whole{d, n};
        uint32_t hsize = u16(whole, 6);
        l.version = u32(whole, 8);
        uint32_t size = u32(whole, 12);
        uint32_t count = u16(whole, 16);
        if (hsize < 0x14 || hsize > n) return LayoutStatus::BadHeader;
        if (size != n) return LayoutStatus::BadSize;
        if (count > kMaxLayoutBlocks) return LayoutStatus::TooManyBlocks;
        size_t pos = hsize;
        std::vector<int> stack;
        int last = -1, group_depth = 0;
        for (uint32_t i = 0; i < count; i++) {
            if (pos + 8 > n) return LayoutStatus::BadBlock;
            uint32_t bsize = u32(whole, pos + 4);
            if (bsize < 8 || bsize > n - pos) return LayoutStatus::BadBlock;
            Blk b{d + pos, bsize};
            const uint8_t* m = b.p;
            pos += bsize;
            auto is = [&](const char* s) { return memcmp(m, s, 4) == 0; };
            if (is("lyt1")) {
                if (!has(b, 8, 12)) return LayoutStatus::BadBlock;
                l.origin = b.p[8];
                l.width = f32(b, 12);
                l.height = f32(b, 16);
                if (!finite(l.width) || !finite(l.height)) return LayoutStatus::BadBlock;
                l.name = b.n > 0x1C ? fixed_name(b.p + 0x1C, b.n - 0x1C) : "";
            } else if (is("txl1") || is("fnl1")) {
                if (!has(b, 8, 4)) return LayoutStatus::BadBlock;
                uint32_t k = u32(b, 8);
                if (k > (b.n - 12) / 4) return LayoutStatus::BadBlock;
                std::vector<std::string>& v = is("txl1") ? l.textures : l.fonts;
                for (uint32_t j = 0; j < k; j++) {
                    std::string s;
                    if (!cstr(b, 12 + (size_t)u32(b, 12 + 4 * j), &s)) return LayoutStatus::BadString;
                    v.push_back(s);
                }
            } else if (is("mat1")) {
                if (!has(b, 8, 4)) return LayoutStatus::BadBlock;
                uint32_t k = u16(b, 8);
                if (12 + 4 * (size_t)k > b.n) return LayoutStatus::BadMaterial;
                std::vector<uint32_t> offs;
                for (uint32_t j = 0; j < k; j++) offs.push_back(u32(b, 12 + 4 * j));
                for (uint32_t j = 0; j < k; j++) {
                    size_t o = offs[j], e = j + 1 < k ? offs[j + 1] : b.n;
                    if (o < 12 + 4 * (size_t)k || o > e || e > b.n || e - o < 40) return LayoutStatus::BadMaterial;
                    LayoutMaterial mt;
                    mt.name = fixed_name(b.p + o, 28);
                    mt.flags = u32(b, o + 36);
                    uint32_t maps = mt.flags & 3;
                    size_t need = 40 + 4 * (size_t)maps + 20 * (size_t)((mt.flags >> 2) & 3) + 8 * (size_t)((mt.flags >> 4) & 3);
                    if (need > e - o) return LayoutStatus::BadMaterial;
                    for (uint32_t t = 0; t < maps; t++) {
                        uint32_t ti = u16(b, o + 40 + 4 * t);
                        if (ti >= l.textures.size()) return LayoutStatus::BadMaterial;
                        mt.textures.push_back(l.textures[ti]);
                    }
                    l.materials.push_back(mt);
                }
            } else if (is("pan1") || is("pic1") || is("txt1") || is("wnd1") || is("bnd1") || is("prt1")) {
                if (l.panes.size() >= kMaxLayoutPanes) return LayoutStatus::TooManyPanes;
                PaneKind kind = is("pan1") ? PaneKind::Pane : is("pic1") ? PaneKind::Picture : is("txt1") ? PaneKind::Text
                              : is("wnd1") ? PaneKind::Window : is("bnd1") ? PaneKind::Bounding : PaneKind::Part;
                LayoutPane p;
                LayoutStatus s = read_pane(b, kind, &p);
                if (s == LayoutStatus::Ok) s = pane_extra(l, b, &p);
                if (s != LayoutStatus::Ok) return s;
                int parent = !stack.empty() ? stack.back() : (l.panes.empty() ? -1 : 0);
                p.parent = parent;
                int idx = (int)l.panes.size();
                l.panes.push_back(p);
                if (parent >= 0) l.panes[(size_t)parent].children.push_back(idx);
                last = idx;
            } else if (is("pas1")) {
                if (last < 0) return LayoutStatus::BadTree;
                if (stack.size() >= kMaxLayoutDepth) return LayoutStatus::TooDeep;
                stack.push_back(last);
            } else if (is("pae1")) {
                if (stack.empty()) return LayoutStatus::BadTree;
                stack.pop_back();
            } else if (is("grp1")) {
                if (!has(b, 8, 28)) return LayoutStatus::BadGroup;
                LayoutGroup g;
                g.name = fixed_name(b.p + 8, 24);
                uint32_t k = u16(b, 32);
                if (36 + 24 * (size_t)k > b.n) return LayoutStatus::BadGroup;
                for (uint32_t j = 0; j < k; j++) g.panes.push_back(fixed_name(b.p + 36 + 24 * (size_t)j, 24));
                g.depth = group_depth;
                l.groups.push_back(g);
            } else if (is("grs1")) {
                if (++group_depth > (int)kMaxLayoutDepth) return LayoutStatus::TooDeep;
            } else if (is("gre1")) {
                if (group_depth == 0) return LayoutStatus::BadTree;
                group_depth--;
            }
        }
        if (!stack.empty()) return LayoutStatus::BadTree;
        return LayoutStatus::Ok;
    }();
    if (st != LayoutStatus::Ok) *out = Layout();
    return st;
}

// ---- geometry ----

namespace {

struct Frame {            // where a pane's children are measured from
    double x, y;          // the pane's anchor point, in layout pixels from the layout's center, y up
    double sx, sy;        // the product of the scales above it (its own included)
    bool visible, rotated;
    double alpha;         // the effective alpha, 0 to 1
};

struct PlaceCtx {
    const LayoutResolver* resolve;
    std::vector<PlacedPane>* out;
    PlaceReport* rep;
    LayoutStatus status = LayoutStatus::Ok;
};

bool any(const float* v, int n) {
    for (int i = 0; i < n; i++)
        if (v[i] != 0) return true;
    return false;
}

void place_pane(PlaceCtx& cx, const Layout& lay, int idx, const Frame& parent, const std::string& path, const std::string& chain,
                double half_w, double half_h, int part_depth, const std::vector<PartProperty>* props);

void place_children(PlaceCtx& cx, const Layout& lay, int idx, const Frame& f, const std::string& path, const std::string& chain,
                    double half_w, double half_h, int part_depth, const std::vector<PartProperty>* props) {
    for (int c : lay.panes[(size_t)idx].children) {
        if (cx.status != LayoutStatus::Ok) return;
        place_pane(cx, lay, c, f, path, chain, half_w, half_h, part_depth, props);
    }
}

// `chain` is the names of the parts around the pane, joined by '/'; `props` the properties of the part whose layout `lay` is (null at
// the top).
void place_pane(PlaceCtx& cx, const Layout& lay, int idx, const Frame& parent, const std::string& path, const std::string& chain,
                double half_w, double half_h, int part_depth, const std::vector<PartProperty>* props) {
    if (cx.status != LayoutStatus::Ok) return;
    const LayoutPane& p = lay.panes[(size_t)idx];
    float tr[3] = {p.translate[0], p.translate[1], p.translate[2]}, sc[2] = {p.scale[0], p.scale[1]}, sz[2] = {p.size[0], p.size[1]};
    if (props) {
        for (const PartProperty& pr : *props) {
            if (pr.name != p.name || !pr.has_basic) continue;
            bool used = false;
            if (pr.basic_usage & 0x08) { tr[0] = pr.basic[2]; tr[1] = pr.basic[3]; tr[2] = pr.basic[4]; used = true; }
            if (pr.basic_usage & 0x10) { sz[0] = pr.basic[10]; sz[1] = pr.basic[11]; used = true; }
            if (pr.basic_usage & 0x20) { sc[0] = pr.basic[8]; sc[1] = pr.basic[9]; used = true; }
            if (used && cx.rep) cx.rep->overrides_applied++;
            break;
        }
    }
    Frame f;
    f.x = parent.x + (double)tr[0] * parent.sx;
    f.y = parent.y + (double)tr[1] * parent.sy;
    f.sx = parent.sx * sc[0];
    f.sy = parent.sy * sc[1];
    f.visible = parent.visible && p.visible;
    f.alpha = (double)p.alpha / 255.0 * (p.alpha_inherited ? parent.alpha : 1.0);
    f.rotated = parent.rotated || any(p.rotate, 3);
    int ax = p.origin & 3, ay = (p.origin >> 2) & 3;
    if ((p.origin >> 4) != 0 && cx.rep) cx.rep->parent_anchor_used++;
    double w = (double)sz[0] * f.sx, h = (double)sz[1] * f.sy;
    double x0 = ax == 1 ? f.x : ax == 2 ? f.x - w : f.x - w / 2;      // 1 left, 2 right, else center
    double ytop = ay == 1 ? f.y : ay == 2 ? f.y + h : f.y + h / 2;    // 1 top, 2 bottom, else center (y up)
    if (cx.out->size() >= kMaxPlaced) { cx.status = LayoutStatus::TooManyPlaced; return; }
    PlacedPane pp;
    pp.path = path.empty() ? p.name : path + "/" + p.name;
    pp.target = chain.empty() ? p.name : chain + "/" + p.name;
    pp.kind = p.kind;
    pp.visible = f.visible;
    pp.alpha = (float)f.alpha;
    pp.rotated = f.rotated;
    pp.rect.x0 = (float)(half_w + x0);
    pp.rect.x1 = (float)(half_w + x0 + w);
    pp.rect.y0 = (float)(half_h - ytop);
    pp.rect.y1 = (float)(half_h - ytop + h);
    if (pp.rect.x1 < pp.rect.x0) std::swap(pp.rect.x0, pp.rect.x1);
    if (pp.rect.y1 < pp.rect.y0) std::swap(pp.rect.y0, pp.rect.y1);
    if (f.rotated && cx.rep) (p.kind == PaneKind::Bounding ? cx.rep->rotated_bounding : cx.rep->rotated_other)++;
    cx.out->push_back(pp);
    if (p.kind != PaneKind::Part) {
        place_children(cx, lay, idx, f, pp.path, chain, half_w, half_h, part_depth, props);
        return;
    }
    const Layout* sub = (*cx.resolve) ? (*cx.resolve)(p.part_layout) : nullptr;
    if (!sub || sub->panes.empty()) {
        if (cx.rep) cx.rep->parts_missing++;
        return;
    }
    if (part_depth + 1 > kMaxPartDepth) { cx.status = LayoutStatus::PartsTooDeep; return; }
    // The part's contents: the referenced layout's panes below its RootPane, from the part's anchor point, scaled by the part's
    // magnify as well. The part's own properties name panes inside it.
    const LayoutPane& root = sub->panes[0];
    Frame rf;
    rf.x = f.x + (double)root.translate[0] * f.sx * p.magnify[0];
    rf.y = f.y + (double)root.translate[1] * f.sy * p.magnify[1];
    rf.sx = f.sx * p.magnify[0] * root.scale[0];
    rf.sy = f.sy * p.magnify[1] * root.scale[1];
    rf.visible = f.visible && root.visible;
    rf.alpha = f.alpha * (double)root.alpha / 255.0;
    rf.rotated = f.rotated || any(root.rotate, 3);
    place_children(cx, *sub, 0, rf, pp.path, pp.target, half_w, half_h, part_depth + 1, &p.properties);
}

}  // namespace

LayoutStatus place_layout(const Layout& top, const LayoutResolver& resolve, std::vector<PlacedPane>* out, PlaceReport* report) {
    out->clear();
    if (report) *report = PlaceReport();
    if (top.panes.empty()) return LayoutStatus::Ok;
    PlaceCtx cx;
    cx.resolve = &resolve;
    cx.out = out;
    cx.rep = report;
    const LayoutPane& root = top.panes[0];
    Frame rf;
    rf.x = (double)root.translate[0];
    rf.y = (double)root.translate[1];
    rf.sx = root.scale[0];
    rf.sy = root.scale[1];
    rf.visible = root.visible;
    rf.alpha = (double)root.alpha / 255.0;
    rf.rotated = any(root.rotate, 3);
    double half_w = (double)top.width / 2, half_h = (double)top.height / 2;
    for (int c : root.children) {
        if (cx.status != LayoutStatus::Ok) break;
        place_pane(cx, top, c, rf, "", "", half_w, half_h, 0, nullptr);
    }
    if (cx.status != LayoutStatus::Ok) out->clear();
    return cx.status;
}

}  // namespace albw_assets
