// The 3DS SDK's shader object (nn::gr, 0xCC bytes of the 0x104 the game's loader makes, 0x003CB558): a shader
// binary (DVLB) read into what the GPU's commands are made from, its command words written into a work buffer the
// caller gives (docs/shader.md, "The SDK's shader set-up"). The binary has no type names: these names are ours.
#ifndef ALBW_GAME_SDK_GR_SHADER_H
#define ALBW_GAME_SDK_GR_SHADER_H

#include <cstddef>
#include <cstdint>

namespace nn {
namespace gr {

// A name looked up in a shader's symbols (8 bytes): which shader's table it is looked up in (1 the geometry shader's,
// else the vertex shader's), the kind of register it must be (1 an input, 2 a float uniform, 3 an int, 4 a bool), its
// first and last register, and its name in the binary.
struct BindSymbol {
    uint8_t table = 0;           // +0x00
    uint8_t kind = 2;            // +0x01
    uint8_t first = 0xFF;        // +0x02
    uint8_t last = 0xFF;         // +0x03
    const char* name = nullptr;  // +0x04: inside the binary
};

// The binary holds the next two functions twice each, once for each shader object (this file's and gr_shader_full.h's):
// the same machine code but for where the object keeps its DVLE pointers (and the jump tables' addresses). `at` is the
// copy run, for the address a stop names.

// 0x005616A0 (Shader) and 0x00562DFC (FullShader): `name` (up to its end or a '.') looked up in the symbol table of the
// shader `dvle`, in the binary ending at `binaryEnd`. When found, the symbol's name and registers are set, and the
// answer is whether they are of the symbol's kind.
bool searchSymbol(const uint8_t* dvle, const uint8_t* binaryEnd, BindSymbol& symbol, const char* name, uint32_t at);

// 0x003CA75C (Shader) and 0x003CC61C (FullShader): the output commands for the vertex shader `vertex` with the geometry
// shader `geometry`, read when `hasGeometry` (the object's own geometry shader is not -1).
void writeOutputCommands(uint32_t* out, const uint8_t* const* dvle, const uint8_t* binaryEnd, uint32_t vertex,
                         int32_t geometry, bool hasGeometry, uint32_t at);

// Ours: the number a 24-bit float's bits stand for.
float fromF24(uint32_t bits);
// Ours: our renderer's number for a binary's program (0 with no renderer). A program is named by what its code, descriptors and outputs are, since
// the same one is in many files.
uint32_t programOf(const uint8_t* const* dvle, uint32_t count, const uint8_t* binaryEnd, const uint8_t* code, uint32_t codeWords,
                   const uint32_t* descriptors, uint32_t descriptorCount);
// Ours: our renderer told of the shaders `vertex` and `geometry` (-1 for none) of a binary, and of the constants the binary gives them, as
// the words after the mode's set them.
void tellShader(const uint8_t* const* dvle, uint32_t count, const uint8_t* binaryEnd, const uint8_t* code, uint32_t codeWords,
                const uint32_t* descriptors, uint32_t descriptorCount, int32_t vertex, int32_t geometry, const uint32_t boolMask[2]);

struct Shader {
    static constexpr uint32_t kMaxShaders = 32;   // the DVLE pointers' room, +0x10 to +0x8C
    int32_t vertexIndex = 0;                  // +0x00
    int32_t geometryIndex = -1;               // +0x04: -1 for none
    uint32_t m8 = 0;                          // +0x08: the command offsets of the two shaders chosen, added
    uint8_t count = 0;                        // +0x0C: the binary's DVLEs
    const uint8_t* dvle[kMaxShaders] = {};    // +0x10
    const uint8_t* code = nullptr;            // +0x90: the DVLP's code (ours: null when it starts past the binary)
    uint32_t codeWords = 0;                   // +0x94
    uint32_t* descriptors = nullptr;          // +0x98: the operand descriptors' first words, in the work buffer
    uint32_t descriptorCount = 0;             // +0x9C
    uint8_t mA0 = 3;                          // +0xA0: 3 once a geometry shader is chosen
    uint32_t boolMask[2] = {};                // +0xA4, +0xA8: the vertex and geometry shaders' bool uniforms
    uint32_t* outputCommands = nullptr;       // +0xAC: each vertex/geometry pair's output commands
    uint32_t* pairWords = nullptr;            // +0xB0: their lengths in words
    uint32_t* constantCommands = nullptr;     // +0xB4: each shader's constants' commands
    uint32_t* constantWords = nullptr;        // +0xB8: their lengths
    uint32_t geometryCount = 0;               // +0xBC
    uint32_t* constantOffsets = nullptr;      // +0xC0
    uint32_t* pairIndex = nullptr;            // +0xC4
    uint32_t* pairOffsets = nullptr;          // +0xC8
    // Ours: the ends of the binary and the work buffer, so a table that runs past either stops instead of reading or
    // writing what follows (FIX (A)).
    const uint8_t* binaryEnd = nullptr;
    uint32_t* workEnd = nullptr;
    uint32_t codeOffset = 0;   // ours: +0x90 as an offset from the binary's start (the 3DS word less the binary's)
    uint32_t codeRoom = 0;     // ours: the binary's bytes from the code on

    // 0x003CB558: the members above given their first values (the pointers are left for setUp).
    Shader() = default;

    // 0x00561964 (which falls into 0x005619AC): the binary's number of shaders, their places and its number of
    // operand descriptors read into the object, and the work buffer's size in bytes that setUp lays out for them.
    uint32_t workBytes(const uint8_t* binary, size_t binarySize);
    // 0x005613D4: the commands that load the chosen shaders whole (their mode, code, descriptors, constants and
    // outputs) from `out` on; the end.
    uint32_t* writeFullCommands(uint32_t* out) const;
    // 0x00561808: the chosen shaders' constants and outputs from `out` on, after their mode when `withMode`; the end.
    uint32_t* writeShaderCommands(uint32_t* out, bool withMode) const;
    // Ours: how many words those two write, so the caller can check its room first.
    uint64_t fullCommandWords() const;
    uint64_t shaderCommandWords(bool withMode) const;

    // 0x003CA380: the binary read, the vertex shader and geometry shader (-1 for none) chosen, every command
    // written into `work` (`workWords` long: the caller's size, from 0x00561964).
    void setUp(const uint8_t* binary, size_t binarySize, int32_t vertex, int32_t geometry, uint32_t* work,
               size_t workWords);

    // 0x003CA554: the work buffer cut into the arrays.
    void layOut(uint32_t* work);
    // 0x003CA75C: the output commands for the vertex shader `vertex` with the geometry shader `geometry`.
    void writeOutputs(uint32_t* out, uint32_t vertex, int32_t geometry);
    // 0x003CB3DC: each shader's constants as commands, its bool uniforms as a mask.
    void writeConstants();
    // 0x003CB134: the offset tables.
    void writeOffsets();
};

}  // namespace gr
}  // namespace nn

#endif
