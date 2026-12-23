// The layouts' and text's vertex shader: ours in place of the game's nwfont2_RectDrawerShader (docs/renderer.md, "The game's shaders").
// The game draws every pane, window piece and letter as a rectangle of the same made-up vertices, and says in the shader's rows where it is and
// what is on it. This source is HLSL and C++ alike, so the tests run it beside the game's own shader without a graphics card
// (tests/gfx/layout_shader_tests.cpp): no swizzles, and what each side has to bring is row() and layout_switch().

struct LayoutPlace {
    float4 position;   // before the division by w, as the 3DS has it: z from -w (far) to 0
    float4 color;
    float2 uv[3];      // from the texture's bottom left corner
};

float2 layout_xy(float4 v) { return float2(v.x, v.y); }
float2 layout_zw(float4 v) { return float2(v.z, v.w); }

// Whether a row's fraction has this one of its flags: 0.5 is the first, 0.25 the second and so on.
bool layout_flag(float value, float times) { return frac(value * times) >= 0.5; }

// A point moved by the matrix at row `m`, then sideways by how far it is behind the screen (row 4: the most it is moved, the distance that
// takes away from it, and where the screen is), which is what tells the two eyes apart.
float4 layout_moved(int m, float4 p) {
    float4 at = float4(dot(row(m), p), dot(row(m + 1), p), dot(row(m + 2), p), 1);
    float4 eyes = row(4);
    float behind = eyes.z - row(m + 2).w;
    if (eyes.x != 0 && behind > 0)
        at.x += eyes.x - eyes.y / behind;
    return float4(dot(row(0), at), dot(row(1), at), dot(row(2), at), dot(row(3), at));
}

// Where in its texture a corner of a window's piece is: the texture at its own size or stretched over the piece, from either side, turned over
// or a quarter around, by the piece's flags (the fraction of its record's first number). From the top left.
float2 layout_piece_uv(float flags, float2 corner, float2 size) {
    float2 at = float2(corner.x, 1 + corner.y);
    float4 texture_size = row(6);   // one over it
    bool quarter = layout_flag(flags, 2);
    float2 times = quarter ? float2(texture_size.y * size.x, texture_size.x * size.y) : float2(texture_size.x * size.x, texture_size.y * size.y);
    if (layout_flag(flags, 4))
        at.x *= times.x;
    if (layout_flag(flags, 8))
        at.y = at.y * times.y + 1 - times.y;
    if (layout_flag(flags, 16))
        at.x += 1 - times.x;
    if (layout_flag(flags, 32))
        at.y -= 1 - times.y;
    if (layout_flag(flags, 64))
        at.x = 1 - at.x;
    if (layout_flag(flags, 128))
        at.y = 1 - at.y;
    return quarter ? float2(1 - at.y, at.x) : float2(at.x, 1 - at.y);
}

// One texture's coordinates at a corner. Its rows start at `first`: one with two opposite corners, two with all four, or two of a matrix that
// is given the point itself (`from_point`). A window's piece puts its own coordinates through them instead. `next`: the row after them.
struct LayoutUv {
    float2 uv;
    int next;
};
LayoutUv layout_uv(int first, bool four, bool from_point, bool piece, float4 rcp, float2 piece_uv, float2 corner, float4 at) {
    LayoutUv o;
    float4 a = row(first);
    bool right = corner.x != 0, low = corner.y != 0;
    o.next = first + (four ? 2 : 1);
    if (!four) {
        if (piece)
            o.uv = float2((piece_uv.x * a.x + a.z) * rcp.z, 1 - (piece_uv.y * a.y + a.w) * rcp.w);
        else
            o.uv = float2(right ? a.z : a.x, low ? a.w : a.y);
        return o;
    }
    float4 b = row(first + 1);
    if (from_point)
        o.uv = float2(dot(a, at), dot(b, at));
    else if (piece)
        o.uv = float2(dot(a, float4(piece_uv.x, piece_uv.y, 0, 1)) * rcp.z, 1 - dot(b, float4(piece_uv.x, piece_uv.y, 0, 1)) * rcp.w);
    else if (low)
        o.uv = right ? layout_zw(a) : layout_xy(b);
    else
        o.uv = right ? layout_zw(b) : layout_xy(a);
    return o;
}

// A texture that is a screen's picture or lies turned in memory: switches `s` and `s` + 1.
float2 layout_turned(int s, float2 uv) {
    if (layout_switch(s))
        uv = float2(uv.y, 1 - uv.x);
    if (layout_switch(s + 1))
        uv = float2(1 - uv.y, 1 - uv.x);
    return uv;
}

// `v`: the rectangle's number, the corner's (not read), then 1 for a right corner and -1 for a low one.
LayoutPlace layout_vertex(float4 v) {
    LayoutPlace o;
    float2 corner = layout_zw(v);
    // The rectangle: its matrix's row, its size's, its textures' and its colors', the last two with flags in the fractions.
    float4 record = row(9 + int(v.x));
    int matrix_row = 32 + int(record.x);
    float4 size = row(32 + int(record.y));

    if (layout_switch(0)) {   // a letter
        float4 slant = row(matrix_row + 3), scale = row(matrix_row + 4);
        float2 at = float2(corner.x * scale.x * size.x + size.z, corner.y * scale.y * size.y + size.w);
        at.x += scale.z + slant.x * (corner.y + 1);
        at.y += scale.w + size.y * scale.y - size.y;
        o.position = layout_moved(matrix_row, float4(at.x, at.y, 0, 1));
        float4 sheet = row(32 + int(record.z));
        o.uv[0] = float2(corner.x != 0 ? sheet.z : sheet.x, 1 - (corner.y != 0 ? sheet.w : sheet.y));
        o.uv[1] = o.uv[0];
        o.uv[2] = o.uv[0];
        int colors = layout_switch(2) ? 37 + int(record.x) : 32 + int(record.w);
        o.color = corner.y != 0 ? row(colors + 1) : row(colors);
        return o;
    }

    float4 at = float4(corner.x * size.x + size.z, corner.y * size.y + size.w, 0, 1);
    o.position = layout_moved(matrix_row, at);

    if (record.w <= 1) {   // white, and this is its alpha
        o.color = float4(1, 1, 1, record.w);
    } else {   // the pane's four corners' colors, and how far along it this one is: a window's piece is only a part of the pane
        int colors = 32 + int(record.w);
        float2 along = float2(abs(corner.x), abs(corner.y));
        if (layout_flag(record.y, 1)) {
            float4 pane = row(matrix_row - 1);
            along = float2(abs((at.x - pane.z) / pane.x), abs((at.y - pane.w) / pane.y));
        }
        float4 high = lerp(row(colors), row(colors + 1), along.x);
        float4 low = lerp(row(colors + 2), row(colors + 3), along.x);
        o.color = lerp(high, low, along.y);
    }

    bool piece = layout_flag(record.x, 1);
    float2 piece_uv = float2(0, 0);
    if (piece)
        piece_uv = layout_piece_uv(record.x, corner, layout_xy(size));
    int next = 32 + int(record.z);
    float times = 1;
    for (int i = 0; i < 3; ++i) {
        LayoutUv t = layout_uv(next, layout_flag(record.z, times), layout_flag(record.z, times * 2), piece, row(6 + i), piece_uv, corner, at);
        o.uv[i] = layout_turned(1 + 2 * i, t.uv);
        next = t.next;
        times *= 4;
    }
    return o;
}
