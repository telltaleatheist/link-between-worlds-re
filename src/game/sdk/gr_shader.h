// The 3DS SDK's shader object (nn::gr, 0xCC bytes of the 0x104 the game's loader makes, 0x003CB558): a shader
// binary (DVLB) read into what the GPU's commands are made from, its command words written into a work buffer the
// caller gives (docs/shader.md, "The SDK's shader set-up"). The binary has no type names: these names are ours.
#ifndef ALBW_GAME_SDK_GR_SHADER_H
#define ALBW_GAME_SDK_GR_SHADER_H

#include <cstddef>
#include <cstdint>

namespace nn {
namespace gr {

struct Shader {
    static constexpr uint32_t kMaxShaders = 32;   // the DVLE pointers' room, +0x10 to +0x8C
    int32_t vertexIndex = 0;                  // +0x00
    int32_t geometryIndex = 0;                // +0x04: -1 for none
    uint32_t m8 = 0;                          // +0x08: the command offsets of the two shaders chosen, added
    uint8_t count = 0;                        // +0x0C: the binary's DVLEs
    const uint8_t* dvle[kMaxShaders] = {};    // +0x10
    const uint8_t* code = nullptr;            // +0x90: the DVLP's code
    uint32_t codeWords = 0;                   // +0x94
    uint32_t* descriptors = nullptr;          // +0x98: the operand descriptors' first words, in the work buffer
    uint32_t descriptorCount = 0;             // +0x9C
    uint8_t mA0 = 0;                          // +0xA0: 3 once a geometry shader is chosen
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
