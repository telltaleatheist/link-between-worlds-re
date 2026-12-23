// The plain shapes' vertex shader: ours in place of the first of the game's primitive_renderer_ctr (docs/renderer.md, "The game's shaders"). The
// covers of fades and the captured pictures are such shapes. HLSL and C++ alike, as layout_vertex.hlsli is; what each side has to bring is
// shape_row(), a row as the game's code wrote it.

struct ShapePlace {
    float4 position;   // before the division by w, as the 3DS has it: z from -w (far) to 0
    float4 color;
    float2 uv;         // from the texture's bottom left corner
};

float4 shape_moved(int m, float4 p) { return float4(dot(shape_row(m), p), dot(shape_row(m + 1), p), dot(shape_row(m + 2), p), dot(shape_row(m + 3), p)); }

// A corner's place in the shape, where it is in the picture put on it, and how much of the second color it has (in x).
ShapePlace shape_vertex(float4 at, float4 uv, float4 share) {
    ShapePlace o;
    o.position = shape_moved(4, shape_moved(0, float4(at.x, at.y, at.z, 1)));   // the shape's own matrix, then the camera's
    o.color = lerp(shape_row(8), shape_row(9), share.x);
    float4 corner = shape_row(10), size = shape_row(11);   // of the part of the picture that is shown
    o.uv = float2(corner.x + size.x * uv.x, corner.y + size.y * uv.y);
    return o;
}
