// The renderer's shaders as tools/build_shaders.py built them, for each system's graphics API (docs/renderer.md, "The shaders").
#pragma once
#include <cstddef>

namespace albw_gfx {

struct ShaderBytes {
    const unsigned char* data;
    size_t size;
};

struct BuiltShader {
    const char* name;   // its entry point in the source
    bool vertex;        // else a pixel shader
    ShaderBytes spirv, dxil, msl;   // msl is text, its closing 0 counted
};

extern const BuiltShader kBuiltShaders[];
extern const unsigned kBuiltShaderCount;

}  // namespace albw_gfx
