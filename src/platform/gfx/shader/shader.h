// The PICA200's vertex shader as a CPU reference: a reader for the DVLB/SHBIN container (the .bsm file and the shader programs in a BCH),
// an interpreter that runs one entry on one vertex, and a disassembler. No GPU code and no game wiring: `run` is a pure function from a
// program, an entry, the uniforms and the input registers to the output registers. docs/shader.md has every rule, its source and the
// places the sources disagree.
//
// The arithmetic is the 24-bit float of the shader unit (1 sign, 7 exponent, 16 mantissa bits; zero, infinities and NaNs as in the
// 32-bit float, denormals flushed to zero), kept in 32-bit floats that always hold a value of that format. Where the console rounds is not
// known (docs/shader.md, hardware questions): `Float24Mode` chooses between rounding each result to that format (the default) and
// computing in 32-bit floats, as the emulators the rules were checked against do.
//
// Rules checked against albw-native's native/assets/dvlb.c (GPL-2.0-or-later, credit spacestate1; it lists the programs and never runs
// them) and written from the Azahar/Citra shader interpreter and nihstro's headers, read only.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace albw_gfx {
namespace shader {

// ---- the 24-bit float -----------------------------------------------------------------------------------------------------------

enum class Float24Mode : uint8_t {
    Round,      // every result is rounded to nearest even to 16 mantissa bits, flushed to zero below 2^-62 and made infinite from 2^64
    Truncate,   // the same with the mantissa cut instead of rounded
    Float32,    // no rounding: the 32-bit float's own result (the emulators' way); inputs and constants are still brought to 24 bits
};

// A 24-bit float word (sign bit 23, exponent bits 16-22 with bias 63, mantissa bits 0-15) as a 32-bit float. A zero exponent with a
// mantissa is a denormal and reads as a zero with the word's sign.
float f24_from_raw(uint32_t raw24);
// The 24-bit word of a value (rounded to nearest even); a 32-bit float that is too small is a zero, one that is too large an infinity.
uint32_t f24_to_raw(float x);
// A value as the shader unit holds it under `mode`: the nearest 24-bit float (Round, Float32) or the truncated one (Truncate).
float f24_round(double x, Float24Mode mode = Float24Mode::Round);

// ---- the container -----------------------------------------------------------------------------------------------------------------

enum class Status : uint8_t {
    Ok,
    TooShort,          // the data ends inside a header or a table
    BadMagic,          // not DVLB, DVLP or DVLE where one belongs
    BadOffset,         // a table or the code does not fit the data
    TooMany,           // more entries, code words or table rows than the limits below
    BadEntry,          // an entry point or end outside the code
    NotVertex,         // run(): the entry is a geometry shader
    UnknownOpcode,     // run(): an instruction this unit does not have (docs/shader.md)
    Unsupported,       // run(): LIT, EMIT or SETEMIT
    StackOverflow,     // run(): more nested IFs, CALLs or LOOPs than the hardware's stacks hold
    PcOutOfRange,      // run(): the program counter left the code
    BudgetExceeded,    // run(): more instructions than RunOptions::max_instructions
};
const char* status_text(Status s);

constexpr uint32_t kMaxEntries = 64;          // DVLE entries in one DVLB
constexpr uint32_t kMaxCodeWords = 4096;      // the instruction memory
constexpr uint32_t kMaxOperandDescriptors = 4096;
constexpr uint32_t kMaxTableRows = 4096;      // rows in one of an entry's tables
constexpr int kFloatUniforms = 96, kIntUniforms = 4, kBoolUniforms = 16, kInputs = 16, kOutputs = 16, kTemporaries = 16;

enum ConstantKind : uint8_t { kConstBool = 0, kConstInt = 1, kConstFloat = 2 };
struct ConstantEntry {          // a value the program sets for one register of its own (0x14 bytes in the file)
    uint8_t kind = 0;           // ConstantKind
    uint8_t reg = 0;            // c index, i index or b index, by kind
    uint32_t value[4] = {0, 0, 0, 0};   // bool: value[0] bit 0; int: four bytes in the low byte of each word; float: four 24-bit words
};
struct LabelEntry { uint32_t id = 0, offset = 0; std::string name; };    // a name for a code offset (words)
// What an output register holds (the type codes of the output table).
enum OutputType : uint16_t { kOutPosition = 0, kOutNormalQuat = 1, kOutColor = 2, kOutTexcoord0 = 3, kOutTexcoord0W = 4, kOutTexcoord1 = 5, kOutTexcoord2 = 6, kOutView = 8 };
struct OutputEntry { uint16_t type = 0, reg = 0; uint8_t mask = 0; uint32_t raw_high = 0; };   // mask: bit 0 x to bit 3 w
struct UniformSymbol { std::string name; uint16_t reg_start = 0, reg_end = 0; };   // 0x00-0x0F inputs, 0x10-0x6F c0-c95, 0x70-0x73 i0-i3, 0x78-0x87 b0-b15; end included

struct Entry {                  // one DVLE
    bool geometry = false;      // the type byte is 1 (a geometry shader); anything else reads as a vertex shader
    uint8_t type_byte = 0;
    uint32_t main_offset = 0, end_offset = 0;   // in words from the start of the code
    uint32_t header_word_10 = 0, header_word_14 = 0;   // not decoded (docs/shader.md)
    std::vector<ConstantEntry> constants;
    std::vector<LabelEntry> labels;
    std::vector<OutputEntry> outputs;
    std::vector<UniformSymbol> uniforms;
};

struct Program {                // one DVLP (the code and its operand descriptors) and its DVLEs
    uint32_t version = 0;
    std::vector<uint32_t> code;
    std::vector<uint32_t> operand_descriptors;   // the swizzle table: one 32-bit pattern a row (the second word of each 8-byte row is not kept)
    std::vector<Entry> entries;
    bool has_geometry_entry() const { for (const Entry& e : entries) if (e.geometry) return true; return false; }
};

// Reads a DVLB. Every offset and count is checked against the data (64-bit arithmetic); on any refusal `out` is cleared.
Status read_dvlb(const uint8_t* data, size_t n, Program* out);

// ---- running a program -------------------------------------------------------------------------------------------------------------

struct Vec4 {
    float v[4] = {0, 0, 0, 0};
};

struct Uniforms {
    Vec4 f[kFloatUniforms];           // c0 to c95: 24-bit values (use set_float for anything else)
    uint8_t i[kIntUniforms][4] = {};  // loop counts: x = iterations - 1, y = first aL, z = aL step, w unused
    bool b[kBoolUniforms] = {};
    // Writes c[index] from four 32-bit floats, as the shader unit would hold them under `mode`. Out of range: nothing.
    void set_float(int index, const float x[4], Float24Mode mode = Float24Mode::Round);
    // Writes the program's own constants (a program's constants win over whatever was there before, as at its load).
    void load_constants(const Entry& e);
};

struct RunOptions {
    Float24Mode mode = Float24Mode::Round;
    uint32_t max_instructions = 1u << 20;     // a program that runs longer is refused with BudgetExceeded
};

// Counts of what a run did, for the local checks (filled when `trace` is given).
struct RunTrace {
    uint32_t instructions = 0;
    uint32_t opcode_counts[64] = {};          // by the 6-bit opcode field
    uint32_t max_if_depth = 0, max_call_depth = 0, max_loop_depth = 0;
    bool cc[2] = {false, false};              // the condition code at the end
    int32_t a[3] = {0, 0, 0};                 // a0.x, a0.y, aL at the end
};

// Runs `entry` of `program` (a vertex entry) once. `inputs` are v0 to v15 as the unit holds them (24-bit values: use f24_round on raw
// floats); the temporaries and outputs start at zero, the condition code false and the address registers 0. `outputs` receives o0 to o15.
// On any status but Ok the outputs hold what the run had written so far.
Status run(const Program& program, const Entry& entry, const Uniforms& uniforms, const Vec4 inputs[kInputs], Vec4 outputs[kOutputs],
           const RunOptions& options = RunOptions(), RunTrace* trace = nullptr);

// ---- reading it ----------------------------------------------------------------------------------------------------------------------

// One instruction as text, the way the assembler would write it ("mad o0.xyz, r1, c4.xxyy, -c5"). An
// unknown opcode is written as ".word 0x...". `pc` is the instruction's offset in words.
std::string disassemble_instruction(const Program& program, uint32_t pc);
// The whole program, one instruction a line with its offset, each entry's main and the labels shown.
std::string disassemble(const Program& program);

}  // namespace shader
}  // namespace albw_gfx
