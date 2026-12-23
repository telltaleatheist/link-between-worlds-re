// A frame the game's code told, drawn three ways and compared: by our renderer (on the graphics card, only with ALBW_GPU_TESTS=1), by the CPU
// reference that runs the game's own shader (tests/gfx/frame_reference.h), and by the layout renderer that knows nothing of either
// (docs/layout-raster.md). In picture_tests alone (CMakeLists.txt); startup_cli has no renderer.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "../gfx/frame_reference.h"
#include "game/common/object_0070b898.h"
#include "game/layout/layout.h"
#include "game/layout/resource_accessor.h"
#include "game/layout/text_box.h"
#include "platform/assets/layout.h"
#include "platform/fs/game_files.h"
#include "platform/fs/romfs.h"
#include "platform/fs/sarc.h"
#include "platform/fs/yaz0.h"
#include "platform/gfx/renderer/frame_drawer.h"
#include "platform/gfx/renderer/renderer.h"
#include "platform/ui/layout_raster.h"
#include "told_ops.h"

namespace {

using albw_gfx::Rgba;
namespace shader = albw_gfx::shader;

// The name the record gives a program (docs/draw-record.md): FNV-1a over its code, its operands' patterns, and each entry's kind, start and outputs.
std::string nameOf(const uint8_t* dvlb) {
    const auto word = [](const uint8_t* p) { return uint32_t(p[0] | p[1] << 8 | p[2] << 16) | uint32_t(p[3]) << 24; };
    uint64_t hash = 0xCBF29CE484222325;
    const auto add = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i, v >>= 8)
            hash = (hash ^ (v & 0xFF)) * 0x100000001B3;
    };
    const uint32_t entries = word(dvlb + 4);
    const uint8_t* const p = dvlb + 8 + 4 * entries;
    for (uint32_t i = 0; i < word(p + 0xC); ++i)
        add(word(p + word(p + 8) + 4 * i));
    for (uint32_t i = 0; i < word(p + 0x14); ++i)
        add(word(p + word(p + 0x10) + 8 * i));
    for (uint32_t i = 0; i < entries; ++i) {
        const uint8_t* const e = dvlb + word(dvlb + 8 + 4 * i);
        add(e[6]);
        add(word(e + 8));
        for (uint32_t r = 0; r < 2 * word(e + 0x2C); ++r)
            add(word(e + word(e + 0x28) + 4 * r));
    }
    char text[20];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(hash));
    return text;
}

// The programs in the player's RegionBoot archive and the plain shapes', by those names.
const std::map<std::string, shader::Program>& programs() {
    static const std::map<std::string, shader::Program> all = [] {
        std::map<std::string, shader::Program> out;
        albw_fs::RomFs fs;
        const char* const dump = std::getenv("ALBW_DUMP");
        const auto file = dump && fs.open(dump) ? fs.open_file("/US/RegionBoot.szs") : nullptr;
        if (!file)
            return out;
        const auto packed = std::make_shared<std::vector<uint8_t>>(size_t(file->size())), plain = std::make_shared<std::vector<uint8_t>>();
        file->read_at(0, packed->data(), packed->size());
        albw_fs::yaz0_decompress(packed->data(), packed->size(), 128u << 20, plain.get());
        albw_fs::Sarc archive;
        archive.open(plain);
        for (const albw_fs::SarcEntry& e : archive.entries()) {
            shader::Program p;
            if (shader::read_dvlb(archive.data(e), size_t(e.size), &p) == shader::Status::Ok)
                out[nameOf(archive.data(e))] = p;
        }
        if (const auto shapes = fs.open_file("/World/Shader/primitive_renderer_ctr.bsm")) {
            std::vector<uint8_t> b(size_t(shapes->size()));
            shapes->read_at(0, b.data(), b.size());
            shader::Program p;
            if (shader::read_dvlb(b.data(), b.size(), &p) == shader::Status::Ok)
                out[nameOf(b.data())] = p;
        }
        return out;
    }();
    return all;
}

// The player's layouts, their pictures and the message font, for the drawing that doesn't know the game's code (layout_raster.h).
class Files {
public:
    Files() : files_(&rom_) {
        const char* const dump = std::getenv("ALBW_DUMP");
        if (dump)
            rom_.open(dump);
        std::vector<uint8_t> b;
        haveFont_ = read("US/RegionBoot.szs/US/Font/MessageFont.bffnt", &b) && albw_ui::raster_font_from_bffnt(b.data(), b.size(), &font_);
    }
    const albw_assets::Layout* layout(const std::string& name) {
        const auto [it, fresh] = layouts_.try_emplace(name);
        std::vector<uint8_t> b;
        if (fresh && find("blyt/" + name + ".bflyt", &b))
            albw_assets::layout_parse(b.data(), b.size(), &it->second);
        return it->second.panes.empty() ? nullptr : &it->second;
    }
    const albw_ui::RasterTexture* texture(const std::string& name) {
        const auto [it, fresh] = textures_.try_emplace(name);
        std::vector<uint8_t> b;
        if (fresh && find("timg/" + name, &b))
            albw_ui::raster_texture_from_bflim(b.data(), b.size(), &it->second);
        return it->second.rgba.empty() ? nullptr : &it->second;
    }
    const albw_ui::RasterFont* font() const { return haveFont_ ? &font_ : nullptr; }

private:
    bool read(const std::string& path, std::vector<uint8_t>* out) {
        const auto f = files_.open(path);
        if (!f)
            return false;
        out->resize(size_t(f->size()));
        return f->read_at(0, out->data(), out->size()) == out->size();
    }
    bool find(const std::string& name, std::vector<uint8_t>* out) {
        return read("Archive/Lyt_Common.arc/" + name, out) || read("Archive/Lyt_Game.arc/" + name, out);
    }
    albw_fs::RomFs rom_;
    albw_fs::GameFiles files_;
    std::map<std::string, albw_assets::Layout> layouts_;
    std::map<std::string, albw_ui::RasterTexture> textures_;
    albw_ui::RasterFont font_;
    bool haveFont_ = false;
};

// The live layout as a file's would be, a part's panes among the others: what each pane shows is its file's, but where it is, how large, whether it
// shows, what it says and which pictures an animation gave it are the live one's.
class Posed {
public:
    Posed(Files* files, const nw::lyt::GameLayout& live, const std::string& name) : files_(files) {
        if (const auto* const ring = dynamic_cast<const albw::Ring0070B898*>(live.accessor))
            for (int32_t i = 0; i < ring->ringCount; ++i)
                if (const auto* const archive = dynamic_cast<const nw::lyt::LayoutResourceAccessor*>(ring->entryAccessor(i, 0)))
                    for (const auto& n : archive->nodes)
                        if (n.live && n.value)
                            loaded_[n.value->physical] = n.key;
        const albw_assets::Layout* const from = files->layout(name);
        if (!from) {
            problem = "no layout " + name;
            return;
        }
        out.name = name;
        out.width = 400;
        out.height = 240;
        out.origin = from->origin;
        add(*live.rootPane, *from, -1);
    }
    albw_assets::Layout out;
    std::string problem;
    int texts = 0;

private:
    void add(const nw::lyt::Pane& live, const albw_assets::Layout& from, int parent) {
        const int at = from.find_pane(live.name);
        if (at < 0) {
            problem = std::string("no pane ") + live.name + " in " + from.name;
            return;
        }
        albw_assets::LayoutPane p = from.panes[size_t(at)];
        p.children.clear();
        p.parent = parent;
        std::copy(live.translate, live.translate + 3, p.translate);
        std::copy(live.rotate, live.rotate + 3, p.rotate);
        std::copy(live.scale, live.scale + 2, p.scale);
        std::copy(live.size, live.size + 2, p.size);
        p.visible = live.flags & 1;
        p.alpha = live.alpha;
        const albw_assets::Layout* inside = &from;
        if (p.kind == albw_assets::PaneKind::Part) {
            inside = files_->layout(p.part_layout);
            p.kind = albw_assets::PaneKind::Pane;
            if (!inside) {
                problem = "no layout " + p.part_layout;
                return;
            }
        }
        const auto material = [&](int& which) {
            if (which < 0)
                return;
            out.materials.push_back(from.materials[size_t(which)]);
            albw_assets::LayoutMaterial& to = out.materials.back();
            for (uint32_t i = 0; i < live.getMaterialNum(); ++i) {   // what animations change: its colors, its textures and their moves, its alpha test
                const nw::lyt::Material* const m = live.getMaterial(i);
                if (!m || to.name != m->name)
                    continue;
                std::memcpy(&to.black, &m->colors[0], 4);
                std::memcpy(&to.white, &m->colors[1], 4);
                for (size_t k = 0; k < to.textures.size() && k < m->used.texMap(); ++k) {
                    uint32_t at;
                    std::memcpy(&at, m->mem + 0x20 * k + 0xC, 4);   // where its image is for the GPU
                    if (const auto name = loaded_.find(at); name != loaded_.end())
                        to.textures[k] = name->second;
                }
                if (to.has_alpha_compare)
                    std::memcpy(&to.alpha_ref, m->mem + m->cap.alphaCompareAt() + 4, 4);
                for (size_t k = 0; k < to.srts.size() && k < m->used.texSRT(); ++k)
                    std::memcpy(&to.srts[k], m->mem + m->cap.texSRTAt() + 0x14 * k, 0x14);
            }
            which = int(out.materials.size()) - 1;
        };
        for (int& m : p.materials)
            material(m);
        material(p.window.content_material);
        for (auto& f : p.window.frames)
            material(f.material);
        if (const auto* const picture = dynamic_cast<const nw::lyt::Picture*>(&live))
            std::memcpy(p.quad.color, picture->vtxColors, sizeof picture->vtxColors);
        if (const auto* const box = dynamic_cast<const nw::lyt::TextBox*>(&live)) {
            p.text.text.clear();
            p.text.label.clear();
            std::memcpy(&p.text.top, &box->colors[0], 4);
            std::memcpy(&p.text.bottom, &box->colors[1], 4);
            for (uint32_t i = 0; box->text && i < box->textLength; ++i)
                p.text.text += char(box->text[i]);   // the tests' own words: plain letters
            texts += !p.text.text.empty();
        }
        const int here = int(out.panes.size());
        out.panes.push_back(p);
        if (parent >= 0)
            out.panes[size_t(parent)].children.push_back(here);
        for (const nw::lyt::ListLink* l = live.children.prev; l != &live.children; l = l->prev)
            add(*static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner, *inside, here);
    }
    Files* files_;
    std::map<uint32_t, std::string> loaded_;   // the textures' names, by where they are for the GPU
};

// How far two pictures are apart: their largest difference in one part of a pixel, and how many pixels are further apart than each of three marks.
struct Apart {
    int most = 0;
    long over1 = 0, over2 = 0, over8 = 0;
    void add(const Rgba& a, const Rgba& b) {
        const int d = std::max({std::abs(a.r - b.r), std::abs(a.g - b.g), std::abs(a.b - b.b)});
        most = std::max(most, d);
        over1 += d > 1;
        over2 += d > 2;
        over8 += d > 8;
    }
    std::string text() const { return std::to_string(most) + "/" + std::to_string(over1) + "/" + std::to_string(over2) + "/" + std::to_string(over8); }
};

// The frame with everything drawn twice over and each time by other rules than the game's: which triangles are left out, the depth and stencil
// tests, mixing, the alpha test, how the pictures are looked up, and where in the screen it goes.
albw_gfx::record::Frame varied(const albw_gfx::record::Frame& frame, uint32_t seed) {
    using namespace albw_gfx::record;
    std::mt19937 r(seed);
    const auto pick = [&](int n) { return int(r() % uint32_t(n)); };
    const auto byte = [&] { return uint8_t(r()); };
    Frame out;
    for (const Event& e : frame.events) {
        if (!std::holds_alternative<Drawn>(e)) {
            out.events.push_back(e);
            continue;
        }
        for (int times = 0; times < 2; ++times) {
            Drawn d = std::get<Drawn>(e);
            State& s = d.state;
            s.cull = Cull(pick(3));
            s.viewport.x += float(pick(41) - 20);
            s.viewport.y += float(pick(41) - 20);
            s.viewport.width -= float(pick(60));
            if (pick(2)) {
                s.scissor.mode = ScissorMode::Inside;
                s.scissor.left = uint16_t(pick(60));
                s.scissor.right = uint16_t(100 + pick(140));
                s.scissor.bottom = uint16_t(pick(100));
                s.scissor.top = uint16_t(200 + pick(200));
            }
            s.depth = {pick(3) != 0, Compare(pick(8)), pick(2) == 0, {pick(4) != 0, pick(4) != 0, pick(4) != 0, pick(4) != 0}};
            s.depth_scale.scale = -0.25f * float(1 + pick(3));
            s.depth_offset.offset = 0.0625f * float(pick(4));
            s.stencil = {pick(2) == 0, Compare(pick(8))};
            s.stencil_values = {uint8_t(pick(4)), uint8_t(pick(4) ? 0xFF : 1), uint8_t(pick(4) ? 0xFF : 2)};
            s.stencil_ops = {StencilOp(pick(8)), StencilOp(pick(8)), StencilOp(pick(8))};
            s.write_depth = {pick(8) != 0, pick(8) != 0};
            s.write_color.on = pick(10) != 0;
            s.alpha = {pick(4) == 0, Compare(pick(8))};
            s.alpha_reference.value = byte();
            // The factors that can be told apart from one another; a constant's color and its alpha are two ways to say the same slot.
            static const Factor kFrom[] = {Factor::Zero, Factor::One, Factor::Source, Factor::OneMinusSource, Factor::Target, Factor::OneMinusTarget, Factor::SourceAlpha,
                                           Factor::OneMinusSourceAlpha, Factor::TargetAlpha, Factor::OneMinusTargetAlpha, Factor::Constant, Factor::OneMinusConstant};
            const bool alpha = pick(2);
            const auto factor = [&](bool color) {
                const Factor f = kFrom[pick(12)];
                return color && alpha && f == Factor::Constant ? Factor::ConstantAlpha : color && alpha && f == Factor::OneMinusConstant ? Factor::OneMinusConstantAlpha : f;
            };
            s.mixing = pick(6) ? Mixing::Blend : Mixing::Logic;
            s.logic = pick(4) ? LogicOp::Copy : LogicOp::Keep;
            s.blend = {BlendOp(pick(5)), BlendOp(pick(5)), pick(8) ? factor(true) : Factor::SourceAlphaSaturated, factor(true), factor(false), factor(false)};
            s.blend_color.value = {byte(), byte(), byte(), byte()};
            for (TextureSampling& how : s.sampling) {
                static const TextureSampling::Wrap kWraps[] = {TextureSampling::ClampToEdge, TextureSampling::Repeat, TextureSampling::MirroredRepeat};
                how.s = kWraps[pick(3)];
                how.t = kWraps[pick(3)];
                how.linear_up = how.linear_down = pick(4) != 0;
            }
            out.events.push_back(d);
        }
    }
    return out;
}

void save(const std::string& path, const albw_gfx::Image& image) {
    std::string problem;
    if (!image.save_png(path, &problem))
        std::fprintf(stderr, "%s\n", problem.c_str());
}

// The layout's own picture, drawn from the file by code that knows none of the game's drawing, beside `upright`. False: there is none.
template <typename F>
bool layoutApart(const albw_gfx::record::Frame& frame, const nw::lyt::GameLayout& layout, const albw_gfx::Image& upright, F keep, std::string& answer) {
    static Files files;
    const Posed posed(&files, layout, layout.name.text(0, 0));
    albw_ui::RasterResources from;
    from.texture = [](const std::string& name) { return files.texture(name); };
    from.font = [](const std::string&) { return files.font(); };
    albw_ui::RasterOptions options;
    options.clear_rgba = 0xFF000000;
    for (const auto& e : frame.events)
        if (const auto* const d = std::get_if<albw_gfx::record::Drawn>(&e))
            options.distance = d->state.rows[0][3].v[0];   // the interface's own eye
    albw_ui::RasterImage plain;
    albw_ui::RasterReport report;
    if (!posed.problem.empty() || !albw_ui::render_layout(posed.out, [](const std::string& n) { return files.layout(n); }, from, options, &plain, &report)) {
        answer += "; no layout picture: " + posed.problem;
        return false;
    }
    albw_gfx::Image layoutPicture{int(plain.width), int(plain.height), plain.rgba};
    keep("layout", layoutPicture);
    answer += "; the layout's panes " + std::to_string(report.panes_drawn) + " letters " + std::to_string(report.text_glyphs) + " skipped " +
              std::to_string(report.skipped_missing_texture + report.skipped_missing_font + report.skipped_unsupported + report.text_missing_glyphs);
    Apart plainly;
    for (size_t i = 0; i < upright.rgba.size() && upright.rgba.size() == plain.rgba.size(); i += 4) {
        const uint8_t *const a = &upright.rgba[i], *const b = &plain.rgba[i];
        plainly.add({a[0], a[1], a[2], 255}, {b[0], b[1], b[2], 255});
    }
    answer += "; the reference and the layout apart " + plainly.text();
    return true;
}

void draw(const albw_gfx::record::Frame& frame, const nw::lyt::GameLayout* layout, uint32_t to, const std::string& what, const float* cover, std::string& answer) {
    albw_tests::FrameReference reference;
    reference.program = [](const std::string& name) {
        const auto it = programs().find(name);
        return it == programs().end() ? nullptr : &it->second;
    };
    reference.draw(frame, objtest::recorder());
    const albw_tests::ReferencePicture* const want = reference.picture(to);
    answer = "draws " + std::to_string(reference.draws) + " pixels " + std::to_string(reference.pixels);
    for (const std::string& m : reference.missing())
        answer += "; the reference has no: " + m;
    if (!want) {
        answer += "; no picture";
        return;
    }
    // Pictures are kept only when asked for: they have the player's own game in them.
    const char* const folder = std::getenv("ALBW_PICTURES");
    const auto keep = [&](const std::string& name, const albw_gfx::Image& image) {
        if (folder)
            save(std::string(folder) + "/" + what + "-" + name + ".png", image);
    };
    // Upright: the 3DS's picture is on its side, its last column the screen's top row.
    albw_gfx::Image upright;
    upright.width = want->height;
    upright.height = want->width;
    for (int y = 0; y < upright.height; ++y)
        for (int x = 0; x < upright.width; ++x) {
            const Rgba& c = want->at(want->width - 1 - y, want->height - 1 - x);
            upright.rgba.insert(upright.rgba.end(), {c.r, c.g, c.b, 255});
        }
    keep("reference", upright);
    // Under a cover: the picture before with its color over it, worked out from that picture alone.
    static albw_gfx::Image before;
    if (cover) {
        Apart covered;
        for (size_t i = 0; i < upright.rgba.size() && upright.rgba.size() == before.rgba.size(); i += 4) {
            const auto over = [&](size_t k) { return uint8_t(before.rgba[i + k] * (1 - cover[3]) + 255 * cover[k] * cover[3] + 0.5f); };
            const uint8_t* const a = &upright.rgba[i];
            covered.add({a[0], a[1], a[2], 255}, {over(0), over(1), over(2), 255});
        }
        answer += "; the cover and the one before apart " + covered.text();
    } else if (layout) {
        before = upright;
        if (!layoutApart(frame, *layout, upright, keep, answer))
            return;
    }

    const char* const gpu = std::getenv("ALBW_GPU_TESTS");
    if (!gpu || std::strcmp(gpu, "1") != 0)
        return;
    albw_gfx::NoRenderer no;
    static std::unique_ptr<albw_gfx::Renderer> renderer;
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");   // nothing comes to the front
    if (!renderer && !SDL_Init(SDL_INIT_VIDEO)) {
        answer += std::string("; no SDL: ") + SDL_GetError();
        return;
    }
    if (!renderer)
        renderer = albw_gfx::Renderer::open(nullptr, albw_gfx::VideoConfig(), &no, true);
    if (!renderer) {
        answer += "; no renderer: " + no.why;
        return;
    }
    albw_gfx::ScreenBuffers screens(renderer.get());
    albw_gfx::FrameDrawer drawer(renderer.get(), &screens, &objtest::recorder());
    drawer.draw(frame);
    const auto& r = drawer.report();
    answer += "; ours draws " + std::to_string(r.draws) + " left out " + std::to_string(r.left_out);
    for (const auto& [why, times] : r.why)
        answer += "; " + why;
    albw_gfx::Image got;
    const auto found = screens.find(to, 3);
    if (found.screen < 0 || !renderer->read(found.screen, &got) || got.width != want->width || got.height != want->height) {
        answer += "; no picture of ours: " + renderer->problem();
        return;
    }
    Apart apart;
    albw_gfx::Image turned = upright;
    for (int y = 0; y < got.height; ++y)
        for (int x = 0; x < got.width; ++x) {
            const uint8_t* const p = &got.rgba[(size_t(got.height - 1 - y) * size_t(got.width) + size_t(x)) * 4];   // ours has the top row first
            apart.add({p[0], p[1], p[2], p[3]}, want->at(x, y));
            std::memcpy(&turned.rgba[(size_t(got.width - 1 - x) * size_t(got.height) + size_t(got.height - 1 - y)) * 4], p, 3);
        }
    keep("ours", turned);
    answer += "; ours and the reference apart " + apart.text();
    for (uint32_t seed = 1; seed <= 20; ++seed) {
        const albw_gfx::record::Frame other = varied(frame, seed);
        albw_tests::FrameReference by;
        by.program = reference.program;
        by.draw(other, objtest::recorder());
        albw_gfx::ScreenBuffers ones(renderer.get());
        albw_gfx::FrameDrawer drawing(renderer.get(), &ones, &objtest::recorder());
        drawing.draw(other);
        answer += "; varied left out " + std::to_string(drawing.report().left_out + by.missing().size());
        const albw_tests::ReferencePicture* const as = by.picture(to);
        const auto at = ones.find(to, 3);
        if (!as || at.screen < 0 || !renderer->read(at.screen, &got) || got.width != as->width || got.height != as->height) {
            answer += " no picture";
            continue;
        }
        Apart far;
        for (int y = 0; y < got.height; ++y)
            for (int x = 0; x < got.width; ++x) {
                const uint8_t* const p = &got.rgba[(size_t(got.height - 1 - y) * size_t(got.width) + size_t(x)) * 4];
                far.add({p[0], p[1], p[2], p[3]}, as->at(x, y));
            }
        answer += " pixels " + std::to_string(by.pixels) + " apart " + far.text();
    }
}

struct Set {
    Set() { objtest::gPicture = draw; }
} set;

}  // namespace
