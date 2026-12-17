// The disassembler: one instruction a line, written the way an assembler would take it. For docs and debugging; nothing calls it at run time.
#include <cstdarg>
#include <cstdio>
#include <map>
#include <set>

#include "shader.h"

namespace albw_gfx {
namespace shader {

namespace {

#if defined(__GNUC__) || defined(__clang__)
#define ALBW_PRINTF_CHECK __attribute__((format(printf, 1, 2)))
#else
#define ALBW_PRINTF_CHECK
#endif
std::string fmt(const char* f, ...) ALBW_PRINTF_CHECK;
std::string fmt(const char* f, ...) {
    char buf[256];
    va_list ap;
    va_start(ap, f);
    vsnprintf(buf, sizeof buf, f, ap);
    va_end(ap);
    return buf;
}

const char* kAddr[4] = {"", "[a0.x]", "[a0.y]", "[aL]"};
const char kComp[4] = {'x', 'y', 'z', 'w'};
const char* kCmp[8] = {"eq", "ne", "lt", "le", "gt", "ge", "op6", "op7"};

std::string src_name(uint32_t reg, uint32_t sel) {
    if (reg < 0x10) return fmt("v%u", reg);
    if (reg < 0x20) return fmt("r%u", reg - 0x10);
    return fmt("c%u%s", reg - 0x20, kAddr[sel & 3]);
}

std::string src_text(uint32_t reg, uint32_t sel, uint32_t sel8, bool neg) {
    std::string s = neg ? "-" : "";
    s += src_name(reg, sel);
    if (sel8 != 0x1B) {           // x y z w in order is the plain register
        s += '.';
        for (int k = 0; k < 4; k++) s += kComp[sel8 >> (6 - 2 * k) & 3];
    }
    return s;
}

std::string dest_text(uint32_t d, uint32_t mask) {
    std::string s = d < 0x10 ? fmt("o%u", d) : fmt("r%u", d - 0x10);
    if (mask != 0xF) {
        s += '.';
        for (int k = 0; k < 4; k++) if (mask & (8u >> k)) s += kComp[k];
        if (!mask) s += "(none)";
    }
    return s;
}

std::string cond_text(uint32_t w) {
    const char* x = (w >> 25 & 1u) ? "cc.x" : "!cc.x";
    const char* y = (w >> 24 & 1u) ? "cc.y" : "!cc.y";
    switch (w >> 22 & 3u) {
    case 0: return fmt("%s || %s", x, y);
    case 1: return fmt("%s && %s", x, y);
    case 2: return x;
    default: return y;
    }
}

}  // namespace

std::string disassemble_instruction(const Program& p, uint32_t pc) {
    if (pc >= p.code.size()) return "?";
    const uint32_t w = p.code[pc];
    const uint32_t op = w >> 26;
    auto desc_of = [&](uint32_t id) { return id < p.operand_descriptors.size() ? p.operand_descriptors[id] : 0u; };
    static const char* names[0x20] = {"add", "dp3", "dp4", "dph", "dst", "ex2", "lg2", "lit", "mul", "sge", "slt", "flr", "max", "min", "rcp", "rsq",
                                      nullptr, nullptr, "mova", "mov", nullptr, nullptr, nullptr, nullptr, "dphi", "dsti", "sgei", "slti", nullptr, nullptr, nullptr, nullptr};
    if (op < 0x20 && names[op]) {
        const bool inverted = op >= 0x18;
        const uint32_t d = desc_of(w & 0x7F), sel = w >> 19 & 3u;
        const uint32_t r1 = inverted ? (w >> 14 & 0x1F) : (w >> 12 & 0x7F), r2 = inverted ? (w >> 7 & 0x7F) : (w >> 7 & 0x1F);
        const std::string s1 = src_text(r1, inverted ? 0 : sel, d >> 5 & 0xFF, (d >> 4 & 1u) != 0);
        const std::string s2 = src_text(r2, inverted ? sel : 0, d >> 14 & 0xFF, (d >> 13 & 1u) != 0);
        const bool one = op == 5 || op == 6 || op == 7 || op == 0xB || op == 0xE || op == 0xF || op == 0x12 || op == 0x13;
        if (op == 0x12) {
            std::string a = "a0.";
            for (int k = 0; k < 2; k++) if (d & (8u >> k)) a += kComp[k];
            return fmt("mova %s, %s", a.c_str(), s1.c_str());
        }
        return fmt("%s %s, %s%s%s", names[op], dest_text(w >> 21 & 0x1F, d & 0xF).c_str(), s1.c_str(), one ? "" : ", ", one ? "" : s2.c_str());
    }
    if (op == 0x2E || op == 0x2F) {
        const uint32_t d = desc_of(w & 0x7F), sel = w >> 19 & 3u;
        return fmt("cmp %s, %s, %s, %s", src_text(w >> 12 & 0x7F, sel, d >> 5 & 0xFF, (d >> 4 & 1u) != 0).c_str(), src_text(w >> 7 & 0x1F, 0, d >> 14 & 0xFF, (d >> 13 & 1u) != 0).c_str(),
                   kCmp[w >> 24 & 7u], kCmp[w >> 21 & 7u]);
    }
    if (op >= 0x30) {
        const bool inverted = op < 0x38;
        const uint32_t d = desc_of(w & 0x1F), sel = w >> 22 & 3u;
        const std::string s1 = src_text(w >> 17 & 0x1F, 0, d >> 5 & 0xFF, (d >> 4 & 1u) != 0);
        const std::string s2 = inverted ? src_text(w >> 12 & 0x1F, 0, d >> 14 & 0xFF, (d >> 13 & 1u) != 0) : src_text(w >> 10 & 0x7F, sel, d >> 14 & 0xFF, (d >> 13 & 1u) != 0);
        const std::string s3 = inverted ? src_text(w >> 5 & 0x7F, sel, d >> 23 & 0xFF, (d >> 22 & 1u) != 0) : src_text(w >> 5 & 0x1F, 0, d >> 23 & 0xFF, (d >> 22 & 1u) != 0);
        return fmt("%s %s, %s, %s, %s", inverted ? "madi" : "mad", dest_text(w >> 24 & 0x1F, d & 0xF).c_str(), s1.c_str(), s2.c_str(), s3.c_str());
    }
    const uint32_t target = w >> 10 & 0xFFF, num = w & 0xFF;
    switch (op) {
    case 0x20: return "break";
    case 0x21: return "nop";
    case 0x22: return "end";
    case 0x23: return fmt("breakc %s", cond_text(w).c_str());
    case 0x24: return fmt("call 0x%03x, %u", target, num);
    case 0x25: return fmt("callc %s, 0x%03x, %u", cond_text(w).c_str(), target, num);
    case 0x26: return fmt("callu b%u, 0x%03x, %u", w >> 22 & 0xF, target, num);
    case 0x27: return fmt("ifu b%u, else 0x%03x, %u", w >> 22 & 0xF, target, num);
    case 0x28: return fmt("ifc %s, else 0x%03x, %u", cond_text(w).c_str(), target, num);
    case 0x29: return fmt("loop i%u, last 0x%03x", w >> 22 & 3u, target);
    case 0x2A: return "emit";
    case 0x2B: return fmt("setemit vertex %u%s%s", w >> 24 & 3u, (w >> 23 & 1u) ? ", prim" : "", (w >> 22 & 1u) ? ", winding" : "");
    case 0x2C: return fmt("jmpc %s, 0x%03x", cond_text(w).c_str(), target);
    case 0x2D: return fmt("jmpu %sb%u, 0x%03x", (num & 1u) ? "!" : "", w >> 22 & 0xF, target);
    }
    return fmt(".word 0x%08x", w);
}

std::string disassemble(const Program& p) {
    std::map<uint32_t, std::string> marks;
    std::set<std::pair<uint32_t, std::string>> seen;     // the entries of one file repeat their labels
    for (size_t e = 0; e < p.entries.size(); e++) {
        marks[p.entries[e].main_offset] += fmt("entry %zu main%s:\n", e, p.entries[e].geometry ? " (geometry)" : "");
        for (const LabelEntry& l : p.entries[e].labels) {
            const std::string name = l.name.empty() ? fmt("label%u", l.id) : l.name;
            if (seen.insert({l.offset, name}).second) marks[l.offset] += name + ":\n";
        }
    }
    std::string out;
    for (uint32_t pc = 0; pc < p.code.size(); pc++) {
        auto it = marks.find(pc);
        if (it != marks.end()) out += it->second;
        out += fmt("  %03x  %08x  %s\n", pc, p.code[pc], disassemble_instruction(p, pc).c_str());
    }
    return out;
}

}  // namespace shader
}  // namespace albw_gfx
