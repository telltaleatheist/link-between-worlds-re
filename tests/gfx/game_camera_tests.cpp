// The game's camera in the CPU renderer's terms (src/platform/gfx/cpu_render/game_camera): every expected value is worked out here from
// the rules (a point's place on the 240 x 400 window, the quarter turn undone), not by calling the code under test.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "../../src/platform/gfx/cpu_render/game_camera.h"

using namespace albw_gfx::cpu;
static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what) do { g_checks++; if (!(cond)) { g_failed++; printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, what); } } while (0)
static bool near_f(float a, float b, float e = 1e-4f) { return std::fabs(a - b) <= e * (1 + std::fabs(b)); }

// clip position of a world point through the camera: view (3x4) then proj (4x4)
static void clip(const Camera& c, const float p[3], float o[4]) {
    float v[4];
    for (int i = 0; i < 3; i++) v[i] = c.view[i * 4] * p[0] + c.view[i * 4 + 1] * p[1] + c.view[i * 4 + 2] * p[2] + c.view[i * 4 + 3];
    v[3] = 1;
    for (int i = 0; i < 4; i++) o[i] = c.proj[i * 4] * v[0] + c.proj[i * 4 + 1] * v[1] + c.proj[i * 4 + 2] * v[2] + c.proj[i * 4 + 3] * v[3];
}

static void t_camera() {
    GameCameraParams p;
    const float eye[3] = {0, 0, 10}, target[3] = {0, 0, 0};
    memcpy(p.eye, eye, 12); memcpy(p.target, target, 12);
    const Camera c = make_game_camera(p);
    // the field of view: a point at distance d ahead and d * tan(12.5 deg) above the axis is at the top edge of the picture: y/w = 1 before the pivot
    const float th = std::tan(0.436332f / 2);
    float q[4];
    const float mid[3] = {0, 0, 0};
    clip(c, mid, q);
    CHECK(near_f(q[0], 0, 1e-3f) && near_f(q[1], 0, 1e-3f), "the target is at the middle of the window");
    CHECK(near_f(q[3], 10, 1e-4f), "w is the distance ahead");
    // depth: near plane z/w 0 (clip z 0), far plane z/w -1; a point at distance n and f ahead
    const float pn[3] = {0, 0, 10 - 0.2f}, pf[3] = {0, 0, 10 - 40.0f};
    clip(c, pn, q);
    CHECK(near_f(q[2], 0, 1e-3f), "the near plane gives clip z 0");
    clip(c, pf, q);
    CHECK(near_f(q[2] / q[3], -1.0f, 1e-3f), "the far plane gives z/w -1");
    // the quarter turn: world up (y) shows on the window's x axis (x' = y), world right (x) on its y axis negated (y' = -x)
    const float up[3] = {0, 10 * th, 0}, rt[3] = {10 * th * (400.0f / 240.0f), 0, 0};
    clip(c, up, q);
    CHECK(near_f(q[0] / q[3], 1.0f, 1e-3f) && near_f(q[1] / q[3], 0, 1e-3f), "up: the window's right edge");
    clip(c, rt, q);
    CHECK(near_f(q[1] / q[3], -1.0f, 1e-3f) && near_f(q[0] / q[3], 0, 1e-3f), "right: the window's bottom edge");
    // a game camera with pivot 0 needs no turn: up is y' = 1
    p.pivot = 0;
    const Camera c0 = make_game_camera(p);
    clip(c0, up, q);
    CHECK(near_f(q[1] / q[3], 1.0f, 1e-3f) && near_f(q[0] / q[3], 0, 1e-3f), "pivot 0: up is the top edge");
    clip(c0, rt, q);
    CHECK(near_f(q[0] / q[3], 1.0f, 1e-3f), "pivot 0: right is the right edge");
}

static void t_rotate() {
    // a 240 x 400 picture with one marked pixel: row r, column c (top down). The landscape picture has it at x = r, y = 239 - c.
    std::vector<uint8_t> a(240 * 400 * 4, 0);
    const int cases[4][2] = {{0, 0}, {399, 239}, {10, 200}, {123, 7}};
    {   // a different size: 3 wide, 2 tall, one byte a pixel: [[1 2 3][4 5 6]] turns into 2 wide, 3 tall [[3 6][2 5][1 4]]
        const std::vector<uint8_t> s = {1, 2, 3, 4, 5, 6};
        const auto o = rotate_pivot_to_landscape(s, 3, 2, 1);
        const uint8_t want[6] = {3, 6, 2, 5, 1, 4};
        CHECK(o.size() == 6 && !memcmp(o.data(), want, 6), "a small picture turns as worked by hand");
    }
    for (int k = 0; k < 4; k++) {
        std::fill(a.begin(), a.end(), 0);
        const int r = cases[k][0], col = cases[k][1];
        a[((size_t)r * 240 + col) * 4 + 1] = 77;
        const auto o = rotate_pivot_to_landscape(a, 240, 400, 4);
        CHECK(o.size() == (size_t)400 * 240 * 4, "landscape size");
        const int x = r, y = 239 - col;
        CHECK(o[((size_t)y * 400 + x) * 4 + 1] == 77, "the marked pixel is where the turn puts it");
        int count = 0;
        for (uint8_t v : o) count += v != 0;
        CHECK(count == 1, "only that pixel");
    }
}

int main(int argc, char** argv) {
    const char* which = argc > 1 ? argv[1] : "";
    if (!strcmp(which, "camera")) t_camera();
    else if (!strcmp(which, "rotate")) t_rotate();
    else { printf("unknown test\n"); return 2; }
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
