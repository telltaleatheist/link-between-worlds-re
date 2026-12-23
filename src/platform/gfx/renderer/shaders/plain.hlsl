// The renderer's own plain shaders: a triangle's place by one matrix, its color interpolated, with or without a texture. Built ahead
// of time for every system by tools/build_shaders.py (docs/renderer.md). The spaces and slots are the ones SDL's GPU API asks for:
// the vertex stage's constants in space1, the pixel stage's textures and samplers in space2.

cbuffer Place : register(b0, space1) {
    row_major float4x4 place;
};

struct VertexIn {
    float4 position : TEXCOORD0;
    float4 color : TEXCOORD1;
    float2 uv : TEXCOORD2;
};

struct Between {
    float4 color : TEXCOORD0;
    float2 uv : TEXCOORD1;
    float4 position : SV_Position;
};

Between plain_vertex(VertexIn v) {
    Between o;
    o.position = mul(place, v.position);
    o.color = v.color;
    o.uv = v.uv;
    return o;
}

float4 plain_color(Between b) : SV_Target0 {
    return b.color;
}

[[vk::combinedImageSampler]] Texture2D<float4> picture : register(t0, space2);
[[vk::combinedImageSampler]] SamplerState picture_sampler : register(s0, space2);

float4 plain_textured(Between b) : SV_Target0 {
    return picture.Sample(picture_sampler, b.uv) * b.color;
}
