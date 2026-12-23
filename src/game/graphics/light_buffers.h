// The lights' GPU buffers: the object at +0x10 of the light singleton (0x0070BB18) and the one block it lays its
// parts out in (docs/render-task.md, "The light singleton"). The block is kept in the 3DS layout, its pointers 3DS
// addresses, as the model's blocks are (h3d_model.cpp). The binary has no type names; these names are ours.
#ifndef ALBW_GAME_GRAPHICS_LIGHT_BUFFERS_H
#define ALBW_GAME_GRAPHICS_LIGHT_BUFFERS_H

#include <cstdint>
#include <memory>
#include <vector>

#include "game/sdk/h3d_model.h"
#include "platform/gfx/record/draw_record.h"

namespace albw {
namespace display {

// The identity matrix 0x003E2134 gives (0x007AF2A4), made the first time behind its guard word (0x007270F4, set to 1
// by the C library's 0x00100174 and never set back).
extern uint32_t gIdentityGuard;
extern float gIdentity[12];
const float* identityMatrix();   // 0x003E2134

// What the block is sized and laid out from (0xC bytes; 0x0016C9B0 gives 2, 0x33, 4, 0, 0, 0, 1, 0).
struct LightBufferParams {
    uint16_t views = 0;      // +0x00: one less than the 0x6C-byte views
    uint16_t lights = 0;     // +0x02: the 0x278-byte lights, and the table's rows
    uint16_t envs = 0;       // +0x04: the 0x218-byte environments
    uint16_t extra = 0;      // +0x06: words added to each of the table's lists
    uint8_t commands = 0;    // +0x08: the 0x1D0 bytes of fixed commands at the end
    uint8_t blend = 0;       // +0x09: those commands' state block blends
    uint8_t table = 0;       // +0x0A: the table and its lists at the start
    uint8_t tableFlag = 0;   // +0x0B: kept at the table's +0x4C
};

// 0x003FA02C: the bytes the block needs for `p`.
uint32_t lightBufferSize(const LightBufferParams& p);

// The object (0x6C bytes on the 3DS) at the singleton's +0x10.
struct LightBuffers {
    static constexpr uint32_t k3dsSize = 0x6C;
    // 0x003F9B70: the block's parts laid out and set up from `p`, from its start: the table and its lists (with
    // `p.table`), the views, the lights, the environments, then the fixed commands (with `p.commands`). FIX (A): with no
    // block (no room for it) the original writes at small addresses; ours stops where the original faults.
    void setUp(uint8_t* block, const LightBufferParams& p);
    // The same with the block's 3DS address given (setUp's, and the tests' copies of a block).
    void setUpAt(uint8_t* block, uint32_t block3ds, const LightBufferParams& p);

    uint8_t* lights = nullptr;      // +0x00: `lightCount` of 0x278 bytes
    uint32_t lightCount = 0;        // +0x04
    uint8_t* envs = nullptr;        // +0x08: `envCount` of 0x218 bytes
    uint32_t envCount = 0;          // +0x0C
    float mtx[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // +0x10: the identity (0x001119F4 from 0x007AF2A4)
    uint8_t* views = nullptr;       // +0x40: `viewCount` of 0x6C bytes
    uint32_t viewCount = 0;         // +0x44
    float m48 = 240.0f;             // +0x48
    float m4C = 400.0f;             // +0x4C
    uint32_t m50 = 0x18000000;      // +0x50
    float m58 = 0.0f;               // +0x58 (+0x54 is not written)
    float m5C = 1.0f;               // +0x5C
    uint8_t* commands = nullptr;    // +0x60: the fixed commands' header (with `p.commands`)
    uint8_t* table = nullptr;       // +0x64: the 0x64-byte table (with `p.table`)
    uint32_t m68 = 0;               // +0x68
    // Ours: the block laid out last and its size (0x003FA02C's), which bound every address of the block read from it.
    uint8_t* block = nullptr;
    uint32_t blockSize = 0;
    // Ours: whose word each light's two tables are (+0x238 to +0x274 of its row, 16 a row): the number there names no place on
    // the PC.
    std::vector<BchWordFrom> tables;
    // Ours: the steps in each environment's fog table (+0x08 of it), for our renderer; null for one never made.
    std::vector<std::shared_ptr<const std::vector<albw_gfx::record::Step>>> fogs;
};

// 0x003FA6B0: the table's commands for its current list pair (+0x48): for each row, its eight entries' registers
// (those with +0x1C set) written to both lists, each row's place and size kept; then the pair marked written. The
// original is given the table (`buffers.table`); ours bounds its words by the block. FIX (A): a word pointing outside
// the block stops at the instruction that would read or write there.
void writeLightTableCommands(LightBuffers& buffers);

// 0x003CBCDC: a light's lighting state (0x1B0 bytes, a row's from its +0x04) as it starts out.
constexpr uint32_t kLightingStateBytes = 0x1B0;
void lightingState(uint8_t* x);

// Row `row` of the table's eight entries cleared (+0x1C), as the lights' step (0x0016AAAC) does it inline.
void clearLightTableRow(LightBuffers& buffers, uint32_t row);

// The first view (0x6C bytes) as the render singleton's calc (0x001312BC) writes it inline: marked in use, the light's
// projection at +0x04, the camera's view at +0x34, and the near and far distances at +0x64.
void writeFirstView(LightBuffers& buffers, const float projection[12], const float view[12], float nearZ, float farZ);

}  // namespace display
}  // namespace albw

#endif
