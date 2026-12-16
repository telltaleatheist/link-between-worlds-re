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

LayoutRgba rgba_at(const Blk& b, size_t o) {
    LayoutRgba c;
    c.r = b.p[o];
    c.g = b.p[o + 1];
    c.b = b.p[o + 2];
    c.a = b.p[o + 3];
    return c;
}

// A quad's four colors at `o` and `sets` texture coordinate sets after `set_at` (the caller has checked they fit).
void read_quad(const Blk& b, size_t o, size_t set_at, unsigned sets, LayoutQuad* q) {
    for (int i = 0; i < 4; i++) q->color[i] = rgba_at(b, o + 4 * (size_t)i);
    for (unsigned k = 0; k < sets; k++) {
        std::array<float, 8> t;
        for (int i = 0; i < 8; i++) t[(size_t)i] = f32(b, set_at + 32 * (size_t)k + 4 * (size_t)i);
        q->texcoords.push_back(t);
    }
}

void utf8_put(std::string* s, uint32_t cp) {
    if (cp < 0x80) { s->push_back((char)cp); }
    else if (cp < 0x800) { s->push_back((char)(0xC0 | cp >> 6)); s->push_back((char)(0x80 | (cp & 0x3F))); }
    else if (cp < 0x10000) { s->push_back((char)(0xE0 | cp >> 12)); s->push_back((char)(0x80 | (cp >> 6 & 0x3F))); s->push_back((char)(0x80 | (cp & 0x3F))); }
    else { s->push_back((char)(0xF0 | cp >> 18)); s->push_back((char)(0x80 | (cp >> 12 & 0x3F))); s->push_back((char)(0x80 | (cp >> 6 & 0x3F))); s->push_back((char)(0x80 | (cp & 0x3F))); }
}

// UTF-16LE at `off`, at most `bytes` long, to UTF-8; stops at a NUL. A lone surrogate becomes U+FFFD.
std::string utf16_text(const Blk& b, size_t off, size_t bytes) {
    std::string out;
    for (size_t i = 0; i + 2 <= bytes && off + i + 2 <= b.n; i += 2) {
        uint32_t u = u16(b, off + i);
        if (!u) break;
        if (u >= 0xD800 && u < 0xDC00 && i + 4 <= bytes && off + i + 4 <= b.n) {
            uint32_t lo = u16(b, off + i + 2);
            if (lo >= 0xDC00 && lo < 0xE000) { u = 0x10000 + ((u - 0xD800) << 10) + (lo - 0xDC00); i += 2; }
            else u = 0xFFFD;
        } else if (u >= 0xD800 && u < 0xE000) u = 0xFFFD;
        utf8_put(&out, u);
    }
    return out;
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
            {
                unsigned sets = has(b, 0x66, 1) ? b.p[0x66] : 0;
                if (sets <= 4 && has(b, 0x68, 32 * (size_t)sets)) read_quad(b, 0x54, 0x68, sets, &p->quad);
                else read_quad(b, 0x54, 0x68, 0, &p->quad);
            }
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
            LayoutText& t = p->text;
            t.buffer_bytes = u16(b, 0x54);
            t.font = font;
            t.position = b.p[0x5C];
            t.line_align = b.p[0x5D];
            t.flags = b.p[0x5E];
            t.top = rgba_at(b, 0x68);
            t.bottom = rgba_at(b, 0x6C);
            t.font_size[0] = f32(b, 0x70);
            t.font_size[1] = f32(b, 0x74);
            t.char_space = f32(b, 0x78);
            t.line_space = f32(b, 0x7C);
            for (float f : {t.font_size[0], t.font_size[1], t.char_space, t.line_space})
                if (!finite(f)) return LayoutStatus::BadPane;
            t.label = id;
            if (stroff) t.text = utf16_text(b, stroff, slen);
            if (has(b, 0x84, 0x1C)) {
                t.has_shadow = true;
                t.shadow_offset[0] = f32(b, 0x84);
                t.shadow_offset[1] = f32(b, 0x88);
                t.shadow_scale[0] = f32(b, 0x8C);
                t.shadow_scale[1] = f32(b, 0x90);
                t.shadow_top = rgba_at(b, 0x94);
                t.shadow_bottom = rgba_at(b, 0x98);
                for (float f : {t.shadow_offset[0], t.shadow_offset[1], t.shadow_scale[0], t.shadow_scale[1]})
                    if (!finite(f)) return LayoutStatus::BadPane;
            }
            return LayoutStatus::Ok;
        }
        case PaneKind::Window: {
            if (!has(b, 0x64, 1) || !has(b, 0x68, 8)) return LayoutStatus::BadPane;
            uint8_t nframes = b.p[0x64];
            uint32_t content = u32(b, 0x68), ftab = u32(b, 0x6C);
            if (!has(b, content, 18)) return LayoutStatus::BadPane;
            LayoutStatus s = check_material(l, u16(b, content + 16), p);
            if (s != LayoutStatus::Ok) return s;
            LayoutWindow& w = p->window;
            for (int i = 0; i < 4; i++) {
                w.inflate[i] = (int16_t)u16(b, 0x54 + 2 * (size_t)i);
                w.frame_size[i] = u16(b, 0x5C + 2 * (size_t)i);
            }
            w.frame_count = nframes;
            w.flags = b.p[0x65];
            w.content_material = (int)u16(b, content + 16);
            {
                unsigned sets = has(b, content + 18, 1) ? b.p[content + 18] : 0;
                if (sets > 4 || !has(b, content + 20, 32 * (size_t)sets)) sets = 0;
                if (has(b, content, 16)) read_quad(b, content, content + 20, sets, &w.content);
            }
            if (nframes) {
                if (!has(b, ftab, 4u * nframes)) return LayoutStatus::BadPane;
                for (int i = 0; i < nframes; i++) {
                    uint32_t fo = u32(b, ftab + 4 * i);
                    if (!has(b, fo, 2)) return LayoutStatus::BadPane;
                    s = check_material(l, u16(b, fo), p);
                    if (s != LayoutStatus::Ok) return s;
                    LayoutWindow::Frame fr;
                    fr.material = (int)u16(b, fo);
                    fr.flip = has(b, fo + 2, 1) ? b.p[fo + 2] : 0;
                    w.frames.push_back(fr);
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
                    {
                        // The whole material, when its slot holds every record its flags name.
                        uint32_t f = mt.flags;
                        size_t nsrt = (f >> 2) & 3, ngen = (f >> 4) & 3, ntev = (f >> 6) & 7, nproj = (f >> 15) & 3;
                        size_t full = 40 + 4 * (size_t)maps + 20 * nsrt + 8 * ngen + 4 * ntev + ((f >> 9) & 1) * 8 + ((f >> 10) & 1) * 4 +
                                      ((f >> 12) & 1) * 4 + ((f >> 14) & 1) * 12 + 20 * nproj + ((f >> 17) & 1) * 8;
                        if (full <= e - o) {
                            mt.detail = true;
                            mt.black = rgba_at(b, o + 28);
                            mt.white = rgba_at(b, o + 32);
                            size_t q = o + 40;
                            for (uint32_t t = 0; t < maps; t++, q += 4) {
                                LayoutTexMap m;
                                m.texture = u16(b, q);
                                m.wrap_s = b.p[q + 2] & 3;
                                m.min_filter = (uint8_t)(b.p[q + 2] >> 2);
                                m.wrap_t = b.p[q + 3] & 3;
                                m.mag_filter = (uint8_t)(b.p[q + 3] >> 2);
                                mt.maps.push_back(m);
                            }
                            for (size_t t = 0; t < nsrt; t++, q += 20) {
                                LayoutTexSrt r;
                                r.translate[0] = f32(b, q);
                                r.translate[1] = f32(b, q + 4);
                                r.rotate = f32(b, q + 8);
                                r.scale[0] = f32(b, q + 12);
                                r.scale[1] = f32(b, q + 16);
                                for (float v : {r.translate[0], r.translate[1], r.rotate, r.scale[0], r.scale[1]})
                                    if (!finite(v)) return LayoutStatus::BadMaterial;
                                mt.srts.push_back(r);
                            }
                            for (size_t t = 0; t < ngen; t++, q += 8) mt.gens.push_back({b.p[q], b.p[q + 1]});
                            for (size_t t = 0; t < ntev; t++, q += 4) mt.tev.push_back({b.p[q], b.p[q + 1]});
                            if ((f >> 9) & 1) {
                                mt.has_alpha_compare = true;
                                mt.alpha_func = b.p[q];
                                mt.alpha_ref = f32(b, q + 4);
                                if (!finite(mt.alpha_ref)) return LayoutStatus::BadMaterial;
                                q += 8;
                            }
                            if ((f >> 10) & 1) { mt.has_blend = true; mt.blend = {b.p[q], b.p[q + 1], b.p[q + 2], b.p[q + 3]}; q += 4; }
                            if ((f >> 12) & 1) { mt.has_blend_alpha = true; mt.blend_alpha = {b.p[q], b.p[q + 1], b.p[q + 2], b.p[q + 3]}; q += 4; }
                            mt.texture_only = ((f >> 11) & 1) != 0;
                            if ((f >> 14) & 1) { mt.has_indirect = true; q += 12; }
                            for (size_t t = 0; t < nproj; t++, q += 20) {
                                LayoutProjGen g;
                                g.translate[0] = f32(b, q);
                                g.translate[1] = f32(b, q + 4);
                                g.scale[0] = f32(b, q + 8);
                                g.scale[1] = f32(b, q + 12);
                                g.flags = b.p[q + 16];
                                for (float v : {g.translate[0], g.translate[1], g.scale[0], g.scale[1]})
                                    if (!finite(v)) return LayoutStatus::BadMaterial;
                                mt.proj.push_back(g);
                            }
                            if ((f >> 17) & 1) { mt.has_shadow = true; memcpy(mt.shadow, b.p + q, 8); q += 8; }
                        }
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
