// The vertex shader interpreter. One instruction at a time on 32-bit floats that always hold 24-bit values (shader_float24.cpp);
// every rule is in docs/shader.md with its source. The instruction layouts are the SHBIN/nihstro ones: the opcode is the top six
// bits; "arithmetic" instructions carry a destination, two sources (the second of the "inverted" forms DPHI, DSTI, SGEI, SLTI
// takes the wide register) and an operand descriptor; flow control carries a target and a count; MAD and MADI carry three sources.
#include <cmath>
#include <cstring>

#include "shader.h"

namespace albw_gfx {
namespace shader {

void Uniforms::set_float(int index, const float x[4], Float24Mode mode) {
    if (index < 0 || index >= kFloatUniforms) return;
    for (int k = 0; k < 4; k++) f[index].v[k] = f24_round((double)x[k], mode == Float24Mode::Float32 ? Float24Mode::Round : mode);
}

void Uniforms::load_constants(const Entry& e) {
    for (const ConstantEntry& c : e.constants) {
        if (c.kind == kConstFloat && c.reg < kFloatUniforms) {
            for (int k = 0; k < 4; k++) f[c.reg].v[k] = f24_from_raw(c.value[k] & 0xFFFFFFu);
        } else if (c.kind == kConstInt && c.reg < kIntUniforms) {
            for (int k = 0; k < 4; k++) i[c.reg][k] = (uint8_t)(c.value[k] & 0xFF);
        } else if (c.kind == kConstBool && c.reg < kBoolUniforms) {
            b[c.reg] = (c.value[0] & 1u) != 0;
        }
    }
}

namespace {

constexpr int kIfDepth = 8, kCallDepth = 4, kLoopDepth = 4;

struct IfFrame { uint32_t else_at, end_at; };
struct CallFrame { uint32_t end_at, return_to; };
struct LoopFrame { uint32_t entry, end_at; uint8_t counter, step, saved_a; };

// A fixed-capacity stack that refuses a push past its depth (the machine's own stacks have the depths above).
template <class T, int N> struct Stack {
    T v[N];
    int n = 0;
    bool push(const T& x) { if (n == N) return false; v[n++] = x; return true; }
    bool empty() const { return n == 0; }
    T& top() { return v[n - 1]; }
    void pop() { n--; }
};

float negate(float x) { uint32_t b; memcpy(&b, &x, 4); b ^= 0x80000000u; memcpy(&x, &b, 4); return x; }

struct Machine {
    const Program& prog;
    const Uniforms& uni;
    Float24Mode mode;
    Vec4 in[kInputs];
    Vec4 temp[kTemporaries];
    Vec4 out[kOutputs];
    int32_t a[3] = {0, 0, 0};       // a0.x, a0.y, aL
    bool cc[2] = {false, false};

    Machine(const Program& p, const Uniforms& u, Float24Mode m) : prog(p), uni(u), mode(m) {}

    float rnd(double x) const { return f24_round(x, mode); }
    // 0 x infinity is 0 (not a NaN) unless a NaN is an operand
    float mul(float x, float y) const {
        if ((x == 0 && std::isinf(y)) || (std::isinf(x) && y == 0)) return 0.0f;
        return rnd((double)x * (double)y);
    }
    float add(float x, float y) const { return rnd((double)x + (double)y); }

    Vec4 ones() const { Vec4 r; for (int k = 0; k < 4; k++) r.v[k] = 1.0f; return r; }

    // The register `reg` of a 7-bit source field, indexed by the address register `sel` (0 none, 1 a0.x, 2 a0.y, 3 aL) when it is a uniform.
    Vec4 fetch(uint32_t reg, uint32_t sel) const {
        if (reg < 0x10) return in[reg];
        if (reg < 0x20) return temp[reg - 0x10];
        int idx = (int)reg - 0x20;
        if (sel != 0) {
            int off = a[sel - 1];
            if (off < -128 || off > 127) off = 0;
            idx = (idx + off) & 0x7F;
            if (idx >= kFloatUniforms) return ones();
        }
        return uni.f[idx];
    }

    uint32_t descriptor(uint32_t id) const { return id < prog.operand_descriptors.size() ? prog.operand_descriptors[id] : 0u; }

    static void swizzle(const Vec4& src, uint32_t sel8, bool neg, float out[4]) {
        for (int k = 0; k < 4; k++) {
            const float x = src.v[sel8 >> (6 - 2 * k) & 3];
            out[k] = neg ? negate(x) : x;
        }
    }

    Vec4* dest_of(uint32_t d) { return d < 0x10 ? &out[d] : &temp[d - 0x10]; }

    bool condition(uint32_t w) const {
        const bool rx = ((w >> 25 & 1u) != 0) == cc[0], ry = ((w >> 24 & 1u) != 0) == cc[1];
        switch (w >> 22 & 3u) {
        case 0: return rx || ry;
        case 1: return rx && ry;
        case 2: return rx;
        default: return ry;
        }
    }
};

int32_t to_int32(float x) {
    if (x != x) return 0;
    if (x >= 2147483648.0f) return INT32_MAX;
    if (x <= -2147483648.0f) return INT32_MIN;
    return (int32_t)x;
}

}  // namespace

Status run(const Program& program, const Entry& entry, const Uniforms& uniforms, const Vec4 inputs[kInputs], Vec4 outputs[kOutputs], const RunOptions& options,
           RunTrace* trace) {
    for (int k = 0; k < kOutputs; k++) outputs[k] = Vec4();
    if (entry.geometry) return Status::NotVertex;
    Machine m(program, uniforms, options.mode);
    for (int k = 0; k < kInputs; k++) m.in[k] = inputs[k];
    Stack<IfFrame, kIfDepth> ifs;
    Stack<CallFrame, kCallDepth> calls;
    Stack<LoopFrame, kLoopDepth> loops;
    uint32_t pc = entry.main_offset;
    uint32_t count = 0;
    Status status = Status::Ok;
    bool stop = false;
    while (!stop) {
        if (pc >= program.code.size()) { status = Status::PcOutOfRange; break; }
        if (count >= options.max_instructions) { status = Status::BudgetExceeded; break; }
        const uint32_t w = program.code[pc];
        const uint32_t op = w >> 26;
        const uint32_t old_pc = pc;
        count++;
        if (trace) {
            trace->instructions = count;
            trace->opcode_counts[op]++;
        }
        bool is_break = false;
        const uint32_t dest_offset = w >> 10 & 0xFFFu, num = w & 0xFFu;

        if ((op <= 0x1B && op != 0x10 && op != 0x11 && !(op >= 0x14 && op <= 0x17)) || op == 0x2E || op == 0x2F) {
            // arithmetic
            const bool inverted = op >= 0x18 && op <= 0x1B;
            const uint32_t desc = m.descriptor(w & 0x7F);
            const uint32_t sel = w >> 19 & 3u;
            const Vec4 s1v = inverted ? m.fetch(w >> 14 & 0x1F, 0) : m.fetch(w >> 12 & 0x7F, sel);
            const Vec4 s2v = inverted ? m.fetch(w >> 7 & 0x7F, sel) : m.fetch(w >> 7 & 0x1F, 0);
            float s1[4], s2[4];
            Machine::swizzle(s1v, desc >> 5 & 0xFF, (desc >> 4 & 1u) != 0, s1);
            Machine::swizzle(s2v, desc >> 14 & 0xFF, (desc >> 13 & 1u) != 0, s2);
            Vec4* d = m.dest_of(w >> 21 & 0x1F);
            const uint32_t mask = desc & 0xF;
            auto enabled = [&](int i) { return (mask & (8u >> i)) != 0; };
            auto put = [&](int i, float x) { if (enabled(i)) d->v[i] = x; };
            float r[4] = {0, 0, 0, 0};
            bool scalar = false;          // the result is one value in every enabled component
            bool write = true;
            float scalar_value = 0;
            switch (op) {
            case 0x00: for (int i = 0; i < 4; i++) r[i] = m.add(s1[i], s2[i]); break;                                         // ADD
            case 0x08: for (int i = 0; i < 4; i++) r[i] = m.mul(s1[i], s2[i]); break;                                         // MUL
            case 0x01: case 0x02: case 0x03: case 0x18: {                                                                      // DP3 DP4 DPH DPHI
                if (op == 0x03 || op == 0x18) s1[3] = 1.0f;
                float dot = 0.0f;
                for (int i = 0; i < (op == 0x01 ? 3 : 4); i++) dot = m.add(dot, m.mul(s1[i], s2[i]));
                scalar = true;
                scalar_value = dot;
                break;
            }
            case 0x04: case 0x19:                                                                                              // DST DSTI
                r[0] = 1.0f; r[1] = m.mul(s1[1], s2[1]); r[2] = s1[2]; r[3] = s2[3];
                break;
            case 0x05: scalar = true; scalar_value = m.rnd(std::exp2((double)s1[0])); break;                                  // EX2
            case 0x06: scalar = true; scalar_value = m.rnd(std::log2((double)s1[0])); break;                                  // LG2
            case 0x07: status = Status::Unsupported; stop = true; write = false; break;                                       // LIT
            case 0x09: case 0x1A: for (int i = 0; i < 4; i++) r[i] = s1[i] >= s2[i] ? 1.0f : 0.0f; break;                    // SGE SGEI
            case 0x0A: case 0x1B: for (int i = 0; i < 4; i++) r[i] = s1[i] < s2[i] ? 1.0f : 0.0f; break;                     // SLT SLTI
            case 0x0B: for (int i = 0; i < 4; i++) r[i] = m.rnd(std::floor((double)s1[i])); break;                           // FLR
            case 0x0C: for (int i = 0; i < 4; i++) r[i] = s1[i] > s2[i] ? s1[i] : s2[i]; break;                              // MAX
            case 0x0D: for (int i = 0; i < 4; i++) r[i] = s1[i] < s2[i] ? s1[i] : s2[i]; break;                              // MIN
            case 0x0E: scalar = true; scalar_value = m.rnd(1.0 / (double)s1[0]); break;                                       // RCP
            case 0x0F: scalar = true; scalar_value = m.rnd(1.0 / std::sqrt((double)s1[0])); break;                            // RSQ
            case 0x12:                                                                                                         // MOVA
                for (int i = 0; i < 2; i++) if (enabled(i)) m.a[i] = to_int32(s1[i]);
                write = false;
                break;
            case 0x13: for (int i = 0; i < 4; i++) r[i] = s1[i]; break;                                                       // MOV
            default: {                                                                                                         // CMP
                const uint32_t ops[2] = {w >> 24 & 7u, w >> 21 & 7u};
                for (int i = 0; i < 2; i++) {
                    switch (ops[i]) {
                    case 0: m.cc[i] = s1[i] == s2[i]; break;
                    case 1: m.cc[i] = s1[i] != s2[i]; break;
                    case 2: m.cc[i] = s1[i] < s2[i]; break;
                    case 3: m.cc[i] = s1[i] <= s2[i]; break;
                    case 4: m.cc[i] = s1[i] > s2[i]; break;
                    case 5: m.cc[i] = s1[i] >= s2[i]; break;
                    default: break;       // 6 and 7: the code is left as it was (docs/shader.md, hardware question)
                    }
                }
                write = false;
                break;
            }
            }
            if (write) {
                if (scalar) for (int i = 0; i < 4; i++) put(i, scalar_value);
                else for (int i = 0; i < 4; i++) put(i, r[i]);
            }
        } else if (op >= 0x30) {
            // MAD and MADI
            const bool inverted = op < 0x38;
            const uint32_t desc = m.descriptor(w & 0x1F);
            const uint32_t sel = w >> 22 & 3u;
            const Vec4 s1v = m.fetch(w >> 17 & 0x1F, 0);
            const Vec4 s2v = inverted ? m.fetch(w >> 12 & 0x1F, 0) : m.fetch(w >> 10 & 0x7F, sel);
            const Vec4 s3v = inverted ? m.fetch(w >> 5 & 0x7F, sel) : m.fetch(w >> 5 & 0x1F, 0);
            float s1[4], s2[4], s3[4];
            Machine::swizzle(s1v, desc >> 5 & 0xFF, (desc >> 4 & 1u) != 0, s1);
            Machine::swizzle(s2v, desc >> 14 & 0xFF, (desc >> 13 & 1u) != 0, s2);
            Machine::swizzle(s3v, desc >> 23 & 0xFF, (desc >> 22 & 1u) != 0, s3);
            Vec4* d = m.dest_of(w >> 24 & 0x1F);
            float r[4];
            for (int i = 0; i < 4; i++) r[i] = m.add(m.mul(s1[i], s2[i]), s3[i]);
            for (int i = 0; i < 4; i++) if ((desc & 0xF) & (8u >> i)) d->v[i] = r[i];
        } else {
            switch (op) {
            case 0x20: is_break = true; break;                                                                                 // BREAK
            case 0x21: break;                                                                                                  // NOP
            case 0x22: stop = true; break;                                                                                     // END
            case 0x23: if (m.condition(w)) is_break = true; break;                                                             // BREAKC
            case 0x24: case 0x25: case 0x26: {                                                                                 // CALL CALLC CALLU
                const bool take = op == 0x24 || (op == 0x25 ? m.condition(w) : uniforms.b[w >> 22 & 0xF]);
                if (take) {
                    if (!calls.push({dest_offset + num, pc + 1})) { status = Status::StackOverflow; stop = true; break; }
                    pc = dest_offset - 1;
                }
                break;
            }
            case 0x27: case 0x28: {                                                                                            // IFU IFC
                const bool take = op == 0x27 ? uniforms.b[w >> 22 & 0xF] : m.condition(w);
                if (take) {
                    if (!ifs.push({dest_offset, dest_offset + num})) { status = Status::StackOverflow; stop = true; break; }
                } else {
                    pc = dest_offset - 1;
                }
                break;
            }
            case 0x29: {                                                                                                       // LOOP
                const uint8_t* ip = uniforms.i[w >> 22 & 3u];
                const uint8_t previous_a = (uint8_t)m.a[2];
                m.a[2] = ip[1];
                if (!loops.push({pc + 1, dest_offset + 1, ip[0], ip[2], previous_a})) { status = Status::StackOverflow; stop = true; }
                break;
            }
            case 0x2A: case 0x2B: status = Status::Unsupported; stop = true; break;                                            // EMIT SETEMIT
            case 0x2C: if (m.condition(w)) pc = dest_offset - 1; break;                                                        // JMPC
            case 0x2D: if (uniforms.b[w >> 22 & 0xF] == !(num & 1u)) pc = dest_offset - 1; break;                             // JMPU
            default: status = Status::UnknownOpcode; stop = true; break;
            }
        }
        if (stop) break;
        if (trace) {
            if ((uint32_t)ifs.n > trace->max_if_depth) trace->max_if_depth = (uint32_t)ifs.n;
            if ((uint32_t)calls.n > trace->max_call_depth) trace->max_call_depth = (uint32_t)calls.n;
            if ((uint32_t)loops.n > trace->max_loop_depth) trace->max_loop_depth = (uint32_t)loops.n;
        }
        pc++;
        // The ends of scopes, in the order calls, ifs, loops. A jump that lands on a scope's end is never taken (the comparison is with the
        // instruction after the one that ran). Up to four calls end together; the fourth does not move the counter (a hardware quirk).
        uint32_t next = old_pc + 1;
        for (int i = 0; i < 4; i++) {
            if (calls.empty() || calls.top().end_at != next) break;
            if (i < 3) { pc = calls.top().return_to; next = pc; }
            calls.pop();
        }
        if (!ifs.empty() && ifs.top().else_at == old_pc + 1) {
            pc = ifs.top().end_at;
            ifs.pop();
        }
        if (!loops.empty() && (loops.top().end_at == old_pc + 1 || is_break)) {
            LoopFrame& l = loops.top();
            m.a[2] += l.step;
            if (!is_break && l.counter--) {
                pc = l.entry;
            } else {
                pc = l.end_at;
                if (loops.n > 1) m.a[2] = l.saved_a;
                loops.pop();
            }
        }
    }
    for (int k = 0; k < kOutputs; k++) outputs[k] = m.out[k];
    if (trace) {
        trace->cc[0] = m.cc[0];
        trace->cc[1] = m.cc[1];
        for (int k = 0; k < 3; k++) trace->a[k] = m.a[k];
    }
    return status;
}

}  // namespace shader
}  // namespace albw_gfx
