// The 3DS SDK's larger shader object (0x128E8 bytes, made by 0x003CD294): a shader binary (DVLB) read into it, with
// every command the GPU needs for the chosen vertex shader (and geometry shader) kept inside the object itself, unlike
// the work-buffer shader of gr_shader.h. The primitive renderer makes one for a moment while it prepares
// (src/game/graphics/primitive_renderer.cpp). docs/shader.md, "The SDK's larger shader object", has the layout. The
// binary has no type names: these names are ours.
#ifndef ALBW_GAME_SDK_GR_SHADER_FULL_H
#define ALBW_GAME_SDK_GR_SHADER_FULL_H

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nn {
namespace gr {

// A name the shader binds (8 bytes): which shader's table it is looked up in (1 the geometry shader's, else the
// vertex shader's), the kind of register it must be (1 an input, 2 a float uniform, 3 an int, 4 a bool), its first and
// last register, and its name in the binary.
struct BindSymbol {
    uint8_t table = 0;           // +0x00
    uint8_t kind = 2;            // +0x01
    uint8_t first = 0xFF;        // +0x02
    uint8_t last = 0xFF;         // +0x03
    const char* name = nullptr;  // +0x04: inside the binary
};

struct FullShader {
    static constexpr uint32_t k3dsSize = 0x128E8;
    static constexpr uint32_t kMaxShaders = 32;       // the DVLE pointers' room, +0x0C to +0x8B
    static constexpr uint32_t kMaxDescriptors = 128;  // +0x94 to +0x293
    static constexpr uint32_t kOutputWords = 0x30;    // +0x2A4 to +0x363
    static constexpr uint32_t kConstantWords = 0x24A; // each shader's constant commands, 0x928 bytes from +0x368

    // 0x003CD294: the members below that have a first value given it; the pointers and tables are left for setUp.
    FullShader() = default;
    FullShader(const FullShader&) = delete;
    FullShader& operator=(const FullShader&) = delete;

    // 0x003CC530: the binary read (`size` bytes, ours: for the checks), the vertex shader and the geometry shader (-1 for
    // none) chosen, each shader's constants written as commands, and the chosen pair's output commands.
    void setUp(const uint8_t* binary, uint32_t size, int32_t vertex, int32_t geometry);
    // 0x003CD0F0: each shader's constants: a bool sets its register's bit in the stage's mask, ints and floats become
    // commands in the shader's own block, their number of words kept.
    void writeConstants();
    // 0x00562DFC: `name` looked up in the symbol table of the shader `symbol.table` picks; when found, the symbol's name
    // and registers set, and true when it is a register of the symbol's kind.
    bool searchBindSymbol(BindSymbol& symbol, const char* name) const;
    // 0x00562B24: every command that loads the chosen shaders (the fixed part, then the geometry shader's code,
    // descriptors, constants and mask when there is one, then the vertex shader's, the stage switches and the outputs),
    // appended to `out`.
    void makeFullCommand(std::vector<uint32_t>& out) const;
    // 0x00562F64: the commands that switch to the chosen shaders when their code is loaded already: with `fixed`, the
    // fixed part first; the geometry shader's constants and mask when there is one, the vertex shader's, the stage
    // switches and the outputs, as makeFullCommand writes them, appended to `out`.
    void makeShaderCommand(std::vector<uint32_t>& out, bool fixed) const;

    int32_t vertexIndex = 0;                    // +0x00
    int32_t geometryIndex = -1;                 // +0x04
    uint8_t count = 0;                          // +0x08: the binary's shaders (DVLEs)
    const uint8_t* dvle[kMaxShaders];           // +0x0C
    const uint8_t* code;                        // +0x8C: the DVLP's code
    uint32_t codeWords = 0;                     // +0x90
    uint32_t descriptors[kMaxDescriptors];      // +0x94: the operand descriptors' first words
    uint32_t descriptorCount = 0;               // +0x294
    uint8_t mode = 3;                           // +0x298: 3 once a geometry shader is chosen, else as it was
    uint32_t boolMask[2] = {0, 0};              // +0x29C, +0x2A0: the vertex and geometry stages' bool uniforms
    // +0x2A4: the chosen pair's output commands; their number (+0x364) follows. A pair of 0x32 words runs two words past
    // the 0x30, over the number and the first shader's first constant word (setUp keeps that).
    uint32_t outputs[kOutputWords];
    uint32_t outputWords = 0;                   // +0x364
    uint32_t constants[kMaxShaders][kConstantWords];   // +0x368
    uint32_t constantWords[kMaxShaders] = {};   // +0x12868 (cleared by 0x00110490)

    // Ours: the binary's end, so a table read past it stops instead (FIX (A), docs/fixes.md).
    const uint8_t* binaryEnd = nullptr;
};

}  // namespace gr
}  // namespace nn

#endif
