// Tests of the renderer's base (src/platform/gfx/renderer; docs/renderer.md). The gpu_ ones draw on this computer's graphics card, with no
// window or a hidden one, and compare every pixel with the same drawing made here on the CPU: src/platform/gfx/cpu_render/raster.h's triangles.
// `renderer_tests picture <file.png>` saves the test drawing, `renderer_tests times [fresh]` says how long opening takes. No game bytes.
#include <SDL3/SDL.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../src/platform/gfx/cpu_render/raster.h"
#include "../../src/platform/gfx/renderer/renderer.h"
#include "../../src/platform/gfx/renderer/screen_buffers.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                       \
    do {                                                                        \
        g_checks++;                                                             \
        if (!(cond)) {                                                          \
            g_failed++;                                                         \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, std::string(what).c_str()); \
        }                                                                       \
    } while (0)

static const float kSame[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

// Pixels to the matrix's space: x from the left, y from the top, for a screen of w by h.
static Vertex at(float x, float y, float z, float r, float g, float b, float a, int w, int h, float u = 0, float v = 0) {
    return {{2 * x / float(w) - 1, 1 - 2 * y / float(h), z, 1}, {r, g, b, a}, {u, v}};
}

// The same drawing on the CPU.
struct Paper {
    int w, h;
    std::vector<float> color, depth;
    Paper(int w_, int h_) : w(w_), h(h_), color(size_t(w_ * h_) * 4), depth(size_t(w_ * h_), 1.0f) {}
    void fill(const float c[4]) {
        for (size_t i = 0; i < color.size(); ++i)
            color[i] = c[i % 4];
    }
    void draw(const std::vector<Vertex>& t, const float m[16], const Image* texture = nullptr, Blend blend = Blend::None, Depth test = Depth::None) {
        for (size_t i = 0; i + 2 < t.size(); i += 3) {
            cpu::ClipVertex v[3];
            for (int k = 0; k < 3; ++k) {
                const Vertex& f = t[i + size_t(k)];
                for (int row = 0; row < 4; ++row) {
                    v[k].pos[row] = 0;
                    for (int c = 0; c < 4; ++c)
                        v[k].pos[row] += m[4 * row + c] * f.position[c];
                }
                v[k].pos[2] = -v[k].pos[2];   // its depth runs from 0 to -w
                std::memcpy(v[k].attr + cpu::kVarColor, f.color, sizeof f.color);
                std::memcpy(v[k].attr + cpu::kVarTc0, f.uv, sizeof f.uv);
            }
            cpu::Viewport vp;
            vp.half_width = float(w) / 2;
            vp.half_height = float(h) / 2;
            vp.depth_scale = -1;
            cpu::rasterize_triangle(v, vp, cpu::Cull::KeepAll, w, h, [&](const cpu::Fragment& p) {
                const size_t n = size_t((h - 1 - p.y) * w + p.x);
                if (test == Depth::LessWrites) {
                    if (!(p.depth < depth[n]))
                        return;
                    depth[n] = p.depth;
                }
                float c[4];
                std::memcpy(c, p.attr + cpu::kVarColor, sizeof c);
                if (texture) {
                    const int x = SDL_clamp(int(p.attr[cpu::kVarTc0] * float(texture->width)), 0, texture->width - 1);
                    const int y = SDL_clamp(int(p.attr[cpu::kVarTc0 + 1] * float(texture->height)), 0, texture->height - 1);
                    for (int k = 0; k < 4; ++k)
                        c[k] *= float(texture->rgba[size_t(y * texture->width + x) * 4 + size_t(k)]) / 255;
                }
                float* const to = &color[4 * n];
                const float over = blend == Blend::Alpha ? 1 - c[3] : 0, by = blend == Blend::Alpha ? c[3] : 1;
                for (int k = 0; k < 3; ++k)
                    to[k] = c[k] * by + to[k] * over;
                to[3] = c[3] + to[3] * over;
            });
        }
    }
    Image image() const {
        Image i{w, h, {}};
        for (const float c : color)
            i.rgba.push_back(uint8_t(SDL_clamp(c, 0.0f, 1.0f) * 255 + 0.5f));
        return i;
    }
};

// Every pixel, each channel within `most` of 255.
static void same(const Image& got, const Image& want, int most, const std::string& what) {
    CHECK(got.width == want.width && got.height == want.height && got.rgba.size() == want.rgba.size(), what + ": its size");
    if (got.rgba.size() != want.rgba.size())
        return;
    int bad = 0, first = -1, worst = 0;
    for (size_t i = 0; i < got.rgba.size(); ++i) {
        const int d = std::abs(int(got.rgba[i]) - int(want.rgba[i]));
        worst = SDL_max(worst, d);
        if (d > most && bad++ == 0)
            first = int(i);
    }
    char s[200] = "";
    if (bad)
        snprintf(s, sizeof s, ": %d values differ, by up to %d; the first at x %d, y %d, channel %d: %d, not %d", bad, worst, first / 4 % got.width,
                 first / 4 / got.width, first % 4, got.rgba[size_t(first)], want.rgba[size_t(first)]);
    CHECK(bad == 0, what + s);
}

static std::unique_ptr<Renderer> opened(SDL_Window* window = nullptr) {
    NoRenderer no;
    auto r = Renderer::open(window, VideoConfig(), &no, true);
    CHECK(r != nullptr, "the renderer opens: " + no.why);
    return r;
}

static Image got(Renderer& r, Renderer::Screen s) {
    Image i;
    CHECK(r.read(s, &i), "a screen is read: " + r.problem());
    return i;
}

// 8 by 8, every texel another color.
static Image tiles() {
    Image i{8, 8, {}};
    for (int k = 0; k < 64; ++k)
        for (const int c : {k * 4, 255 - k * 3, (k * 37) & 255, 255 - (k & 7) * 20})
            i.rgba.push_back(uint8_t(c));
    return i;
}

constexpr int kW = 240, kH = 400;   // the 3DS's top screen, on its side

// Two color triangles that cut through each other, a textured one with depth that isn't flat to the eye, and a clear one over them.
struct Scene {
    std::vector<Vertex> solid, textured, over;
    float matrix[16];
};
static Scene scene() {
    Scene s;
    s.solid = {at(20.25f, 30.5f, 0.2f, 1, 0, 0, 1, kW, kH), at(210.75f, 90.25f, 0.8f, 0, 1, 0, 1, kW, kH), at(60.5f, 300.75f, 0.4f, 0, 0, 1, 1, kW, kH),
               at(220.5f, 40.25f, 0.3f, 1, 1, 0, 1, kW, kH), at(200.25f, 310.5f, 0.6f, 0, 1, 1, 0.5f, kW, kH), at(15.75f, 180.5f, 0.7f, 1, 0, 1, 1, kW, kH)};
    s.textured = {at(30.5f, 220.25f, 0.5f, 1, 1, 1, 1, kW, kH, 0.03f, 0.02f), at(190.25f, 250.75f, 0.5f, 1, 0.5f, 1, 1, kW, kH, 0.97f, 0.05f),
                  at(90.75f, 380.5f, 0.5f, 0.5f, 1, 1, 1, kW, kH, 0.4f, 0.98f)};
    s.textured[1].position[3] = 2;   // twice as far: the texture narrows
    for (int k = 0; k < 3; ++k)
        s.textured[1].position[k] *= 2;
    s.over = {at(100.5f, 20.75f, 0, 1, 1, 1, 0.25f, kW, kH), at(230.25f, 200.5f, 0, 0, 0, 0, 0.75f, kW, kH), at(40.75f, 350.25f, 0, 0.2f, 0.9f, 0.4f, 0.5f, kW, kH)};
    // It keeps every corner on a sixteenth of a pixel, the CPU drawing's grid; a graphics card's is finer.
    const float m[16] = {0.75f, 0, 0, 0.05f, 0, 0.75f, 0, -0.02f, 0, 0, 1, 0, 0, 0, 0, 1};
    std::memcpy(s.matrix, m, sizeof m);
    return s;
}
static const float kSky[4] = {0.2f, 0.4f, 0.6f, 1};

static bool draw_scene(Renderer& r, Renderer::Screen s, Paper& p) {
    const Scene c = scene();
    const Image t = tiles();
    Clear all;
    all.color = all.depth_stencil = true;
    std::memcpy(all.rgba, kSky, sizeof kSky);
    const Renderer::Texture texture = r.make_texture(t.width, t.height, t.rgba.data());
    p.fill(kSky);
    p.draw(c.solid, c.matrix, nullptr, Blend::None, Depth::LessWrites);
    p.draw(c.textured, c.matrix, &t, Blend::None, Depth::LessWrites);
    p.draw(c.over, kSame, nullptr, Blend::Alpha);
    return texture >= 0 && r.clear(s, all) && r.draw(s, c.solid, c.matrix, -1, Filter::Nearest, Blend::None, Depth::LessWrites) &&
           r.draw(s, c.textured, c.matrix, texture, Filter::Nearest, Blend::None, Depth::LessWrites) &&
           r.draw(s, c.over, kSame, -1, Filter::Nearest, Blend::Alpha);
}

static void gpu_scene() {
    auto r = opened();
    if (!r)
        return;
    const Renderer::Screen s = r->make_screen(kW, kH);
    Paper p(kW, kH);
    CHECK(s >= 0 && draw_scene(*r, s, p), "the scene is drawn: " + r->problem());
    same(got(*r, s), p.image(), 1, "the scene");
}

static void gpu_clear() {
    auto r = opened();
    if (!r)
        return;
    const Renderer::Screen s = r->make_screen(40, 30), other = r->make_screen(40, 30);
    Paper p(40, 30);
    same(got(*r, s), p.image(), 0, "a new screen is clear black");
    Clear c;
    c.color = true;
    c.rgba[0] = 1, c.rgba[1] = 0.6f, c.rgba[2] = 0, c.rgba[3] = 0.4f;
    CHECK(r->clear(s, c), "cleared");
    p.fill(c.rgba);
    same(got(*r, s), p.image(), 0, "its color");
    same(got(*r, other), Paper(40, 30).image(), 0, "the other screen is left alone");
    // only the depth: the color stays, and what is drawn next is held back by it
    Clear d;
    d.depth_stencil = true;
    d.depth = 0.5f;
    const std::vector<Vertex> far = {at(-1, -1, 0.75f, 0, 0, 1, 1, 40, 30), at(90, -1, 0.75f, 0, 0, 1, 1, 40, 30), at(-1, 90, 0.75f, 0, 0, 1, 1, 40, 30)};
    std::vector<Vertex> near = far;
    for (Vertex& v : near)
        v.position[2] = 0.25f;
    CHECK(r->clear(s, d) && r->draw(s, far, kSame, -1, Filter::Nearest, Blend::None, Depth::LessWrites), "the depth cleared, then drawn behind it");
    same(got(*r, s), p.image(), 0, "nothing shows behind the depth it was cleared to");
    CHECK(r->draw(s, near, kSame, -1, Filter::Nearest, Blend::None, Depth::LessWrites), "drawn before it");
    p.draw(near, kSame);
    same(got(*r, s), p.image(), 0, "what is nearer shows");
    CHECK(r->clear(s, c), "the color again, the depth left");
    CHECK(r->draw(s, far, kSame, -1, Filter::Nearest, Blend::None, Depth::LessWrites), "drawn behind the last");
    p.fill(c.rgba);
    same(got(*r, s), p.image(), 0, "the depth was kept");
}

static void gpu_copy() {
    auto r = opened();
    if (!r)
        return;
    const Renderer::Screen a = r->make_screen(kW, kH), b = r->make_screen(kW, kH), half = r->make_screen(kW / 2, kH / 2);
    Paper p(kW, kH);
    CHECK(draw_scene(*r, a, p), "the scene is drawn: " + r->problem());
    const Image whole = got(*r, a);
    CHECK(r->copy(a, {0, 0, kW, kH}, b, {0, 0, kW, kH}, false, Filter::Nearest), "copied");
    same(got(*r, b), whole, 0, "the whole screen");
    CHECK(r->copy(a, {0, 0, kW, kH}, b, {0, 0, kW, kH}, true, Filter::Nearest), "copied upside down");
    Image want = whole;
    for (int y = 0; y < kH; ++y)
        std::memcpy(&want.rgba[size_t(y * kW * 4)], &whole.rgba[size_t((kH - 1 - y) * kW * 4)], size_t(kW * 4));
    same(got(*r, b), want, 0, "upside down");
    CHECK(r->copy(a, {30, 50, 60, 70}, b, {100, 200, 60, 70}, false, Filter::Nearest), "a piece");
    for (int y = 0; y < 70; ++y)
        std::memcpy(&want.rgba[size_t(((200 + y) * kW + 100) * 4)], &whole.rgba[size_t(((50 + y) * kW + 30) * 4)], 60 * 4);
    same(got(*r, b), want, 0, "a piece, the rest left");
    CHECK(r->copy(a, {0, 0, kW, kH}, half, {0, 0, kW / 2, kH / 2}, false, Filter::Linear), "half as large");
    Image small{kW / 2, kH / 2, {}};
    for (int y = 0; y < kH / 2; ++y)
        for (int x = 0; x < kW / 2; ++x)
            for (int c = 0; c < 4; ++c) {
                int sum = 0;
                for (const int k : {0, 1, kW, kW + 1})
                    sum += whole.rgba[size_t((2 * y * kW + 2 * x + k) * 4 + c)];
                small.rgba.push_back(uint8_t((sum + 2) / 4));
            }
    same(got(*r, half), small, 1, "half as large: each pixel the middle of four");
    CHECK(!r->copy(a, {0, 0, 10, 10}, a, {20, 20, 10, 10}, false, Filter::Nearest) && !r->problem().empty(), "a screen onto itself is refused");
    CHECK(!r->copy(a, {200, 0, 41, 10}, b, {0, 0, 41, 10}, false, Filter::Nearest), "a piece that starts inside and ends outside is refused");
    CHECK(!r->copy(a, {0, 0, 10, 10}, b, {-1, 0, 10, 10}, false, Filter::Nearest), "a place outside is refused");
}

// What the window would show: the picture lying on its side stood up, and black beside it.
static void gpu_shown() {
    auto r = opened();
    if (!r)
        return;
    const Renderer::Screen a = r->make_screen(kW, kH), wide = r->make_screen(500, 240), tall = r->make_screen(kW, 420);
    Paper p(kW, kH);
    CHECK(draw_scene(*r, a, p), "the scene is drawn: " + r->problem());
    const Image whole = got(*r, a);
    const auto black = [](int w, int h) {
        Image i{w, h, {}};
        for (int k = 0; k < w * h; ++k)
            i.rgba.insert(i.rgba.end(), {0, 0, 0, 255});
        return i;
    };
    CHECK(r->show_in(a, wide, true), "shown turned: " + r->problem());
    Image want = black(500, 240);
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 400; ++x)   // its row x, from the bottom up: the column 239 - y
            std::memcpy(&want.rgba[size_t((y * 500 + x + 50) * 4)], &whole.rgba[size_t((x * kW + kW - 1 - y) * 4)], 4);
    same(got(*r, wide), want, 1, "turned, black at both sides");
    CHECK(r->show_in(a, tall, false), "shown as it is");
    want = black(kW, 420);
    std::memcpy(&want.rgba[size_t(10 * kW * 4)], whole.rgba.data(), whole.rgba.size());
    same(got(*r, tall), want, 1, "as it is, black above and below");
    CHECK(!r->show_in(a, a, false), "a screen in itself is refused");
    CHECK(!r->show(a, true), "with no window nothing is shown");
}

// A window that is never seen: made for it, asked to show, let go.
static void gpu_window() {
    SDL_Window* const w = SDL_CreateWindow("renderer_tests", 400, 240, SDL_WINDOW_HIDDEN | SDL_WINDOW_NOT_FOCUSABLE);
    CHECK(w != nullptr, std::string("a hidden window: ") + SDL_GetError());
    if (!w)
        return;
    for (const bool vsync : {true, false}) {
        NoRenderer no;
        VideoConfig c;
        c.vsync = vsync;
        auto r = Renderer::open(w, c, &no, true);
        CHECK(r != nullptr, "the renderer opens on a window: " + no.why);
        if (!r)
            continue;
        const Renderer::Screen s = r->make_screen(kW, kH);
        Paper p(kW, kH);
        CHECK(draw_scene(*r, s, p), "the scene is drawn: " + r->problem());
        int shown = 0;
        for (int k = 0; k < 3; ++k)
            shown += r->show(s, true);
        CHECK(r->problem().empty(), "nothing went wrong: " + r->problem());
        printf("shown %d of 3\n", shown);
        same(got(*r, s), p.image(), 1, "the screen is as it was");
    }
    SDL_DestroyWindow(w);
}

// The 3DS's buffers by their addresses: each its own picture, and the one named last is shown at the next refresh.
static void gpu_buffers() {
    auto r = opened();
    if (!r)
        return;
    ScreenBuffers b(r.get());
    using S = ScreenBuffers;
    b.refresh();
    CHECK(b.shown(S::Top) == -1 && b.shown(S::Bottom) == -1, "nothing is shown before a buffer is named");
    const uint32_t kOne = 0x18000000, kTwo = kOne + 240 * 400 * 4, kLow = kTwo + 240 * 400 * 3;   // four bytes a pixel, then three
    CHECK(!b.has(kOne, 0, 240, 400), "nothing there at first");
    const Renderer::Screen one = b.at(kOne, 240, 400), two = b.at(kTwo, 240, 400), low = b.at(kLow, 240, 320);
    CHECK(one >= 0 && two >= 0 && low >= 0 && one != two && one != low && two != low, "each buffer has its own screen");
    CHECK(b.at(kOne, 240, 400) == one && b.at(kLow, 240, 320) == low && b.has(kOne, 0, 240, 400) && !b.has(kOne, 0, 240, 320), "and keeps it");
    const Image i = got(*r, one), j = got(*r, low);
    CHECK(i.width == 240 && i.height == 400 && j.width == 240 && j.height == 320, "as large as asked for");
    // A place inside a buffer is found by its row, and one before all of them or between two rows isn't.
    const S::Found start = b.find(kOne, 4), inside = b.find(kOne + 80 * 240 * 4, 4), last = b.find(kLow + 312 * 240 * 3, 3);
    CHECK(start.screen == one && start.row == 0 && start.width == 240 && start.height == 400, "a buffer by its start");
    CHECK(inside.screen == one && inside.row == 80 && last.screen == low && last.row == 312, "a buffer by a row in it");
    CHECK(b.find(kOne - 4, 4).screen == -1 && b.find(kOne + 4, 4).screen == -1 && b.find(kOne + 4 * 240 * 4, 4).screen == -1 && b.find(kLow + 320 * 240 * 3, 3).screen == -1,
          "not before it, not in a row, not in a row of blocks, not past its end");
    const Renderer::Depths deep = b.depths_at(0x18200000, 240, 400);
    CHECK(deep >= 0 && b.depths_at(0x18200000, 240, 400) == deep && b.has(kOne, 0x18200000, 240, 400) && !b.has(kOne, kOne, 240, 400), "depths by their own addresses");
    b.show_next(S::Top, kOne);
    CHECK(b.shown(S::Top) == -1, "not before the refresh");
    b.refresh();
    CHECK(b.shown(S::Top) == one && b.shown(S::Bottom) == -1, "the top one's at the refresh");
    b.show_next(S::Top, kTwo);
    b.show_next(S::Bottom, kLow);
    b.refresh();
    CHECK(b.shown(S::Top) == two && b.shown(S::Bottom) == low, "both");
    b.refresh();
    CHECK(b.shown(S::Top) == two, "it stays until another is named");
    CHECK(b.pictures() == 0, "with no window nothing is shown");
    // Made anew in another size, it is still the one shown.
    const Renderer::Screen small = b.at(kTwo, 240, 320);
    CHECK(b.shown(S::Top) == small && got(*r, small).height == 320 && b.at(kTwo, 240, 320) == small, "a buffer of another size");
    const Renderer::Depths shallow = b.depths_at(0x18200000, 240, 320);
    CHECK(shallow >= 0 && !b.has(kOne, 0x18200000, 240, 400) && b.has(kTwo, 0x18200000, 240, 320), "depths of another size");
    CHECK(r->problem().empty(), "nothing went wrong: " + r->problem());
}

// What is let go makes room for the next, and the others stay as they were.
static void gpu_forget() {
    auto r = opened();
    if (!r)
        return;
    Clear red;
    red.color = true;
    red.rgba[0] = red.rgba[3] = 1;
    const Renderer::Screen a = r->make_screen(8, 8), b = r->make_screen(8, 8, false);
    CHECK(r->clear(a, red) && r->clear(b, red), "two screens cleared");
    r->forget_screen(a);
    CHECK(got(*r, b).rgba[0] == 255, "the other keeps its picture");
    const Renderer::Screen c = r->make_screen(16, 8);
    CHECK(c == a && got(*r, c).width == 16 && got(*r, b).width == 8, "a new one takes the number let go");
    const Image t = tiles();
    const Renderer::Texture one = r->make_texture(8, 8, t.rgba.data()), two = r->make_texture(8, 8, t.rgba.data());
    r->forget_texture(one);
    CHECK(one != two && r->make_texture(8, 8, t.rgba.data()) == one, "a texture's too");
    const Renderer::Depths deep = r->make_depths(8, 8), other = r->make_depths(8, 8);
    CHECK(deep >= 0 && other >= 0 && deep != other && r->clear_depths(other, 0.5f, 3), "depths of their own");
    r->forget_depths(deep);
    CHECK(r->make_depths(8, 8) == deep && r->send() && r->problem().empty(), "and theirs: " + r->problem());
}

static void gpu_broken_shader() {
    static const unsigned char kBad[] = "this is no shader";
    for (unsigned broken = 0; broken < kBuiltShaderCount; ++broken) {
        std::vector<BuiltShader> all(kBuiltShaders, kBuiltShaders + kBuiltShaderCount);
        all[broken].spirv = all[broken].dxil = all[broken].msl = {kBad, sizeof kBad};
        NoRenderer no;
        CHECK(!Renderer::open(nullptr, VideoConfig(), &no, false, all.data(), unsigned(all.size())), "no renderer with a broken shader");
        CHECK(!no.no_graphics && no.why.find(all[broken].name) != std::string::npos, "it is named: " + no.why);
        all.erase(all.begin() + broken);
        CHECK(!Renderer::open(nullptr, VideoConfig(), &no, false, all.data(), unsigned(all.size())), "no renderer with a shader left out");
        CHECK(!no.no_graphics && no.why.find(kBuiltShaders[broken].name) != std::string::npos, "it is named: " + no.why);
    }
}

// SDL's dummy video driver, as every run without a screen uses: no graphics card is touched.
static void no_graphics() {
    CHECK(std::strcmp(SDL_GetCurrentVideoDriver(), "dummy") == 0, "the dummy driver");
    NoRenderer no;
    CHECK(!Renderer::open(nullptr, VideoConfig(), &no), "there is no renderer");
    CHECK(no.no_graphics && !no.why.empty(), "and it says so: " + no.why);
}

static void config() {
    std::vector<std::string> p;
    VideoConfig c = video_config_from_doc(albw_input::parse_toml(""), &p);
    CHECK(p.empty() && c.window_width == 800 && c.window_height == 480 && !c.fullscreen && c.vsync, "the defaults");
    c = video_config_from_doc(albw_input::parse_toml("[video]\nwindow_width = 1600\nwindow_height = 960\nfullscreen = true\nvsync = false\n[clock]\nvsync = 3\n"), &p);
    CHECK(p.empty() && c.window_width == 1600 && c.window_height == 960 && c.fullscreen && !c.vsync, "every key");
    c = video_config_from_doc(albw_input::parse_toml("[video]\nwindow_width = 399\nwindow_height = 16385\nfullscreen = 1\nvsync = \"no\"\nzoom = 2\n"), &p);
    CHECK(p.size() == 5 && c.window_width == 800 && c.window_height == 480 && !c.fullscreen && c.vsync, "bad values keep the defaults, each told");
    p.clear();
    c = video_config_from_doc(albw_input::parse_toml("[video]\nwindow_width = 400\nwindow_height = 240\n"), &p);
    CHECK(p.empty() && c.window_width == 400 && c.window_height == 240, "the smallest");
    const albw_input::TomlDoc d = albw_input::parse_toml(default_video_section());
    c = video_config_from_doc(d, &p);
    CHECK(d.errors.empty() && p.empty() && d.values.size() == 4 && c.window_width == 800 && c.window_height == 480 && !c.fullscreen && c.vsync,
          "the default file's section holds the defaults");
}

static void png() {
    const Image i = tiles();
    std::string why;
    const std::string path = std::string(SDL_getenv("ALBW_WRITE_DIR") ? SDL_getenv("ALBW_WRITE_DIR") : ".") + "/renderer_tests.png";
    CHECK(i.save_png(path, &why), why);
    SDL_Surface* const s = SDL_LoadPNG(path.c_str());
    SDL_Surface* const t = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32) : nullptr;
    CHECK(t && t->w == 8 && t->h == 8, "it is read again");
    if (t) {
        Image back{8, 8, {}};
        for (int y = 0; y < 8; ++y)
            back.rgba.insert(back.rgba.end(), static_cast<uint8_t*>(t->pixels) + y * t->pitch, static_cast<uint8_t*>(t->pixels) + y * t->pitch + 32);
        same(back, i, 0, "the picture");
    }
    SDL_DestroySurface(t);
    SDL_DestroySurface(s);
    SDL_RemovePath(path.c_str());
    CHECK(!i.save_png(path + "/no/such/folder.png", &why) && !why.empty(), "a place that isn't there is told");
    CHECK(!(Image{8, 9, i.rgba}).save_png(path, &why), "a picture of another size than its bytes is refused");
}

static int picture(const char* path) {
    auto r = opened();
    if (!r)
        return 1;
    const Renderer::Screen s = r->make_screen(kW, kH), shown = r->make_screen(800, 480);
    Paper p(kW, kH);
    Image i;
    std::string why;
    if (!draw_scene(*r, s, p) || !r->show_in(s, shown, true) || !r->read(shown, &i) || !i.save_png(path, &why)) {
        printf("%s%s\n", r->problem().c_str(), why.c_str());
        return 1;
    }
    printf("saved with %s\n", r->api());
    return 0;
}

// `fresh`: Metal's shaders each changed by a number of this run's own, so macOS has none of them kept from before.
static int times(bool fresh) {
    std::vector<BuiltShader> all(kBuiltShaders, kBuiltShaders + kBuiltShaderCount);
    std::vector<std::string> text;
    for (const BuiltShader& b : all)
        text.emplace_back(reinterpret_cast<const char*>(b.msl.data), b.msl.size - 1);
    for (size_t i = 0; fresh && i < all.size(); ++i) {
        const size_t end = text[i].rfind("return out;");
        if (end == std::string::npos)
            return 2;
        text[i].insert(end, std::string(all[i].vertex ? "out.gl_Position.x" : "out.out_var_SV_Target0.x") + " += " + std::to_string(SDL_GetTicksNS() % 1000000 + 1) + "e-12;\n    ");
        all[i].msl = {reinterpret_cast<const unsigned char*>(text[i].c_str()), text[i].size() + 1};
    }
    const uint64_t t0 = SDL_GetTicksNS();
    NoRenderer no;
    auto r = Renderer::open(nullptr, VideoConfig(), &no, false, all.data(), unsigned(all.size()));
    const uint64_t t1 = SDL_GetTicksNS();
    if (!r) {
        printf("%s\n", no.why.c_str());
        return 1;
    }
    const Renderer::Screen s = r->make_screen(kW, kH);
    const Scene c = scene();
    Image i;
    const auto draw = [&] {
        r->draw(s, c.solid, c.matrix, -1, Filter::Nearest, Blend::None, Depth::LessWrites);
        r->draw(s, c.over, kSame, -1, Filter::Nearest, Blend::Alpha);
        r->read(s, &i);
        return SDL_GetTicksNS();
    };
    const uint64_t t2 = draw(), t3 = draw();
    printf("%s: opened, every shader made, in %.1f ms; the first picture %.1f ms, the next %.1f ms\n", r->api(), double(t1 - t0) / 1e6,
           double(t2 - t1) / 1e6, double(t3 - t2) / 1e6);
    return 0;
}

int main(int argc, char** argv) {
    static const struct {
        const char* name;
        void (*run)();
    } kTests[] = {{"config", config}, {"png", png}, {"no_graphics", no_graphics}, {"gpu_scene", gpu_scene}, {"gpu_clear", gpu_clear}, {"gpu_copy", gpu_copy},
                  {"gpu_shown", gpu_shown}, {"gpu_window", gpu_window}, {"gpu_buffers", gpu_buffers}, {"gpu_forget", gpu_forget}, {"gpu_broken_shader", gpu_broken_shader}};
    const std::string name = argc > 1 ? argv[1] : "";
    const bool gpu = name.compare(0, 4, "gpu_") == 0 || name == "picture" || name == "times";
    // The graphics card is for the gpu_ tests alone, and nothing of theirs comes to the front.
    SDL_SetHint(SDL_HINT_MAC_BACKGROUND_APP, "1");
    if (!gpu)
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("SDL_Init: %s\n", SDL_GetError());
        return 2;
    }
    if (name == "picture" || name == "times") {
        const int code = name == "times" ? times(argc > 2 && std::string(argv[2]) == "fresh") : argc > 2 ? picture(argv[2]) : 2;
        SDL_Quit();
        return code;
    }
    for (const auto& t : kTests)
        if (name == t.name)
            t.run();
    SDL_Quit();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !g_checks ? 1 : 0;
}
