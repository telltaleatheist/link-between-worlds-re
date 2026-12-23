// The shaders that draw what the game told (docs/renderer.md, "The game's shaders"). The spaces and slots are the ones SDL's GPU API asks
// for: the vertex stage's constants in space1, the pixel stage's textures in space2 and its constants in space3.

cbuffer Rows : register(b0, space1) {
    float4 rows[96];        // as the game's shader numbers them; the 3DS holds each with its last number first
    float4 depth_rule;      // x times z and y times w is the depth we draw with
    int4 vertex_switches;   // x: bit n for switch n
};
float4 row(int n) { return rows[n].wzyx; }
bool layout_switch(int n) { return (vertex_switches.x >> n & 1) != 0; }
#include "layout_vertex.hlsli"
float4 shape_row(int n) { return rows[n]; }
#include "shape_vertex.hlsli"

struct Between {
    float4 color : TEXCOORD0;
    float2 uv0 : TEXCOORD1;
    float2 uv1 : TEXCOORD2;
    float2 uv2 : TEXCOORD3;
    float4 position : SV_Position;
};

float4 depth_ruled(float4 p) { return float4(p.x, p.y, p.z * depth_rule.x + p.w * depth_rule.y, p.w); }

Between layout_place(float4 v : TEXCOORD0) {
    LayoutPlace p = layout_vertex(v);
    Between o;
    o.color = p.color;
    o.uv0 = p.uv[0];
    o.uv1 = p.uv[1];
    o.uv2 = p.uv[2];
    o.position = depth_ruled(p.position);
    return o;
}

Between shape_place(float4 at : TEXCOORD0, float4 uv : TEXCOORD1, float4 share : TEXCOORD2) {
    ShapePlace p = shape_vertex(at, uv, share);
    Between o;
    o.color = p.color;
    o.uv0 = p.uv;
    o.uv1 = float2(0, 0);   // the game's shader gives one
    o.uv2 = float2(0, 0);
    o.position = depth_ruled(p.position);
    return o;
}

cbuffer Combiner : register(b0, space3) {
    int4 stages[6];
    int4 constants[6];
    int4 kept;
    int4 rules;   // x: which stages keep; y: the alpha test's rule and z its reference; w: bit 0 when the third texture is looked up where the second is,
                  // bit 1 + n when texture n is a screen's picture in a format with no alpha, which counts as all there
};
int4 combiner_stage(int n) { return stages[n]; }
int4 combiner_constant(int n) { return constants[n]; }
int4 combiner_kept() { return kept; }
int combiner_keeps() { return rules.x; }
#include "combiner.hlsli"

[[vk::combinedImageSampler]] Texture2D<float4> texture0 : register(t0, space2);
[[vk::combinedImageSampler]] SamplerState sampler0 : register(s0, space2);
[[vk::combinedImageSampler]] Texture2D<float4> texture1 : register(t1, space2);
[[vk::combinedImageSampler]] SamplerState sampler1 : register(s1, space2);
[[vk::combinedImageSampler]] Texture2D<float4> texture2 : register(t2, space2);
[[vk::combinedImageSampler]] SamplerState sampler2 : register(s2, space2);

int4 bytes_of(float4 v) { return int4(saturate(v) * 255 + 0.5); }

float4 combined(Between b) : SV_Target0 {
    CombinerIn from;
    from.primary = bytes_of(b.color);
    from.fragment_primary = int4(0, 0, 0, 0);
    from.fragment_secondary = int4(0, 0, 0, 0);
    // our pictures have their top row first, and the 3DS counts from the bottom
    from.texture[0] = bytes_of(texture0.Sample(sampler0, float2(b.uv0.x, 1 - b.uv0.y)));
    from.texture[1] = bytes_of(texture1.Sample(sampler1, float2(b.uv1.x, 1 - b.uv1.y)));
    from.texture[2] = bytes_of(texture2.Sample(sampler2, (rules.w & 1) != 0 ? float2(b.uv1.x, 1 - b.uv1.y) : float2(b.uv2.x, 1 - b.uv2.y)));
    for (int n = 0; n < 3; ++n)
        if ((rules.w >> (1 + n) & 1) != 0)
            from.texture[n].w = 255;
    int4 color = combine_pixel(from);
    if (!alpha_passes(rules.y, color.w, rules.z))
        discard;
    return float4(color) / 255;
}
