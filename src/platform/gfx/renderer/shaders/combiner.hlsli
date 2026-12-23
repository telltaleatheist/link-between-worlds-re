// The 3DS's texture combiner as our pixel shader has it: six stages of whole numbers from 0 to 255, by the settings the game chose. The rules are
// docs/combiner.md's and the arithmetic src/platform/gfx/combiner's. HLSL and C++ alike: the tests run it beside that reference without a
// graphics card (tests/gfx/layout_shader_tests.cpp).

// A stage's settings, by four numbers of four bits or fewer: x the color's three sources and its operation, y its three operands and its scale,
// z and w the same of the alpha.
int combiner_part(int packed, int n) { return packed >> (4 * n) & 15; }

struct CombinerIn {
    int4 primary, fragment_primary, fragment_secondary;
    int4 texture[3];
};

int4 combiner_source(int which, CombinerIn from, int4 constant, int4 previous, int4 kept) {
    if (which == 0)
        return from.primary;
    if (which == 1)
        return from.fragment_primary;
    if (which == 2)
        return from.fragment_secondary;
    if (which == 3)
        return from.texture[0];
    if (which == 4)
        return from.texture[1];
    if (which == 5)
        return from.texture[2];
    if (which == 13)
        return kept;
    if (which == 14)
        return constant;
    if (which == 15)
        return previous;
    return int4(0, 0, 0, 0);
}

int3 combiner_color(int operand, int4 v) {
    int3 c = int3(v.x, v.y, v.z);
    if (operand == 2 || operand == 3)
        c = int3(v.w, v.w, v.w);
    if (operand == 4 || operand == 5)
        c = int3(v.x, v.x, v.x);
    if (operand == 8 || operand == 9)
        c = int3(v.y, v.y, v.y);
    if (operand == 12 || operand == 13)
        c = int3(v.z, v.z, v.z);
    bool rest = operand == 1 || operand == 3 || operand == 5 || operand == 9 || operand == 13;
    return rest ? int3(255, 255, 255) - c : c;
}

int combiner_alpha(int operand, int4 v) {
    int from = operand >> 1 & 3;
    int a = from == 0 ? v.w : from == 1 ? v.x : from == 2 ? v.y : v.z;
    return (operand & 1) != 0 ? 255 - a : a;
}

int combiner_mix(int op, int a, int b, int c) {
    if (op == 1)
        return a * b / 255;
    if (op == 2)
        return min(a + b, 255);
    if (op == 3)
        return clamp(a + b - 128, 0, 255);
    if (op == 4)
        return (a * c + b * (255 - c)) / 255;
    if (op == 5)
        return max(a - b, 0);
    if (op == 8)
        return min((a * b + 255 * c) / 255, 255);
    if (op == 9)
        return min(a + b, 255) * c / 255;
    return a;
}

int combiner_dot(int3 a, int3 b) {
    int sum = ((a.x * 2 - 255) * (b.x * 2 - 255) + 128) / 256 + ((a.y * 2 - 255) * (b.y * 2 - 255) + 128) / 256 +
              ((a.z * 2 - 255) * (b.z * 2 - 255) + 128) / 256;
    return clamp(sum, 0, 255);
}

int combiner_times(int scale) { return scale == 1 ? 2 : scale == 2 ? 4 : 1; }

// All six. What combiner_stage(n), combiner_constant(n), combiner_keeps() and combiner_kept() answer is each side's own: a stage's settings and
// constant color, which stages keep their color (bits 0 to 3) and alpha (4 to 7) in the buffer, and what is in it at first.
int4 combine_pixel(CombinerIn from) {
    int4 previous = int4(0, 0, 0, 0);
    int4 read = combiner_kept();       // what the next stage finds in the buffer
    int4 written = combiner_kept();    // and the stage after it
    for (int n = 0; n < 6; ++n) {
        int4 s = combiner_stage(n), constant = combiner_constant(n);
        int4 from_color[3], from_alpha[3];
        for (int k = 0; k < 3; ++k) {
            from_color[k] = combiner_source(combiner_part(s.x, k), from, constant, previous, read);
            from_alpha[k] = combiner_source(combiner_part(s.z, k), from, constant, previous, read);
        }
        int3 a = combiner_color(combiner_part(s.y, 0), from_color[0]), b = combiner_color(combiner_part(s.y, 1), from_color[1]),
             c = combiner_color(combiner_part(s.y, 2), from_color[2]);
        int op = combiner_part(s.x, 3);
        int3 color;
        int alpha;
        if (op == 6 || op == 7) {
            int d = combiner_dot(a, b);
            color = int3(d, d, d);
        } else {
            color = int3(combiner_mix(op, a.x, b.x, c.x), combiner_mix(op, a.y, b.y, c.y), combiner_mix(op, a.z, b.z, c.z));
        }
        if (op == 7)
            alpha = color.x;
        else
            alpha = combiner_mix(combiner_part(s.z, 3), combiner_alpha(combiner_part(s.w, 0), from_alpha[0]),
                                 combiner_alpha(combiner_part(s.w, 1), from_alpha[1]), combiner_alpha(combiner_part(s.w, 2), from_alpha[2]));
        int times = combiner_times(combiner_part(s.y, 3));
        previous = int4(min(color.x * times, 255), min(color.y * times, 255), min(color.z * times, 255),
                        min(alpha * combiner_times(combiner_part(s.w, 3)), 255));
        read = written;
        if (n < 4 && (combiner_keeps() >> n & 1) != 0)
            written = int4(previous.x, previous.y, previous.z, written.w);
        if (n < 4 && (combiner_keeps() >> (4 + n) & 1) != 0)
            written = int4(written.x, written.y, written.z, previous.w);
    }
    return previous;
}

// Whether a pixel's alpha passes the test; `how` as the record numbers it (never, always, equal, not equal, less, less or equal, greater,
// greater or equal).
bool alpha_passes(int how, int alpha, int reference) {
    if (how == 0)
        return false;
    if (how == 2)
        return alpha == reference;
    if (how == 3)
        return alpha != reference;
    if (how == 4)
        return alpha < reference;
    if (how == 5)
        return alpha <= reference;
    if (how == 6)
        return alpha > reference;
    if (how == 7)
        return alpha >= reference;
    return true;
}
