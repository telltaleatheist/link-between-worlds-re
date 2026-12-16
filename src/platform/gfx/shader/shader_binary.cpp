// The DVLB/SHBIN reader. Every number is hostile: offsets and counts are checked against the data with 64-bit arithmetic, and a bad file
// gives a status, never a crash. Layout (docs/shader.md): "DVLB", the number of DVLEs, their offsets; then the DVLP, which holds the code
// and the operand descriptors; each DVLE holds an entry's header and tables, all offsets relative to the DVLE.
#include <cstring>

#include "shader.h"

namespace albw_gfx {
namespace shader {

const char* status_text(Status s) {
    switch (s) {
    case Status::Ok: return "ok";
    case Status::TooShort: return "the data ends inside a header or a table";
    case Status::BadMagic: return "not a DVLB, DVLP or DVLE where one belongs";
    case Status::BadOffset: return "a table or the code does not fit the data";
    case Status::TooMany: return "more entries, words or rows than the limits";
    case Status::BadEntry: return "an entry's main or end lies outside the code";
    case Status::NotVertex: return "the entry is a geometry shader";
    case Status::UnknownOpcode: return "an instruction this unit does not have";
    case Status::Unsupported: return "LIT, EMIT and SETEMIT are not run";
    case Status::StackOverflow: return "more nested IFs, CALLs or LOOPs than the stacks hold";
    case Status::PcOutOfRange: return "the program counter left the code";
    case Status::BudgetExceeded: return "more instructions than the budget";
    }
    return "?";
}

namespace {

uint32_t rd32(const uint8_t* p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | p[1] << 8); }

bool fits(size_t n, uint64_t off, uint64_t len) { return off <= n && len <= n - off; }

// The NUL-terminated string at `off` in the symbol table (empty when the offset or the end lies outside it).
std::string symbol(const uint8_t* table, uint64_t size, uint64_t off) {
    if (off >= size) return std::string();
    const uint8_t* end = (const uint8_t*)memchr(table + off, 0, (size_t)(size - off));
    if (!end) return std::string();
    return std::string((const char*)table + off, (size_t)(end - (table + off)));
}

Status read_entry(const uint8_t* d, size_t n, uint32_t at, uint32_t code_words, Entry* e) {
    if (!fits(n, at, 0x40)) return Status::TooShort;
    const uint8_t* h = d + at;
    if (memcmp(h, "DVLE", 4)) return Status::BadMagic;
    e->type_byte = h[6];
    e->geometry = h[6] == 1;
    e->main_offset = rd32(h + 8);
    e->end_offset = rd32(h + 0xC);
    e->header_word_10 = rd32(h + 0x10);
    e->header_word_14 = rd32(h + 0x14);
    if (e->main_offset >= code_words || e->end_offset > code_words) return Status::BadEntry;
    const uint32_t k_off = rd32(h + 0x18), k_n = rd32(h + 0x1C), l_off = rd32(h + 0x20), l_n = rd32(h + 0x24);
    const uint32_t o_off = rd32(h + 0x28), o_n = rd32(h + 0x2C), u_off = rd32(h + 0x30), u_n = rd32(h + 0x34), s_off = rd32(h + 0x38), s_n = rd32(h + 0x3C);
    if (k_n > kMaxTableRows || l_n > kMaxTableRows || o_n > kMaxTableRows || u_n > kMaxTableRows) return Status::TooMany;
    if (!fits(n - at, k_off, (uint64_t)k_n * 0x14) || !fits(n - at, l_off, (uint64_t)l_n * 0x10) || !fits(n - at, o_off, (uint64_t)o_n * 8) ||
        !fits(n - at, u_off, (uint64_t)u_n * 8) || !fits(n - at, s_off, s_n))
        return Status::BadOffset;
    const uint8_t* sym = h + s_off;
    for (uint32_t i = 0; i < k_n; i++) {
        const uint8_t* q = h + k_off + (uint64_t)i * 0x14;
        ConstantEntry c;
        const uint32_t first = rd32(q);
        c.kind = (uint8_t)(first & 3);
        c.reg = (uint8_t)(first >> 16 & 0xFF);
        for (int k = 0; k < 4; k++) c.value[k] = rd32(q + 4 + 4 * k);
        e->constants.push_back(c);
    }
    for (uint32_t i = 0; i < l_n; i++) {
        const uint8_t* q = h + l_off + (uint64_t)i * 0x10;
        LabelEntry l;
        l.id = rd32(q) & 0xFF;
        l.offset = rd32(q + 4);
        l.name = symbol(sym, s_n, rd32(q + 12));
        e->labels.push_back(l);
    }
    for (uint32_t i = 0; i < o_n; i++) {
        const uint8_t* q = h + o_off + (uint64_t)i * 8;
        OutputEntry o;
        o.type = rd16(q);
        o.reg = rd16(q + 2);
        o.mask = (uint8_t)(rd32(q + 4) & 0xF);
        o.raw_high = rd32(q + 4) >> 4;
        e->outputs.push_back(o);
    }
    for (uint32_t i = 0; i < u_n; i++) {
        const uint8_t* q = h + u_off + (uint64_t)i * 8;
        UniformSymbol u;
        u.name = symbol(sym, s_n, rd32(q));
        u.reg_start = rd16(q + 4);
        u.reg_end = rd16(q + 6);
        e->uniforms.push_back(u);
    }
    return Status::Ok;
}

}  // namespace

Status read_dvlb(const uint8_t* d, size_t n, Program* out) {
    *out = Program();
    Program p;
    if (n < 8) return Status::TooShort;
    if (memcmp(d, "DVLB", 4)) return Status::BadMagic;
    const uint32_t count = rd32(d + 4);
    if (count > kMaxEntries) return Status::TooMany;
    const uint64_t table_end = 8 + (uint64_t)count * 4;
    if (!fits(n, 8, (uint64_t)count * 4)) return Status::TooShort;
    const uint64_t dvlp = table_end;                       // the DVLP follows the table of entry offsets
    if (!fits(n, dvlp, 0x28)) return Status::TooShort;
    if (memcmp(d + dvlp, "DVLP", 4)) return Status::BadMagic;
    const uint8_t* ph = d + dvlp;
    p.version = rd32(ph + 4);
    const uint32_t code_off = rd32(ph + 8), code_words = rd32(ph + 12);
    const uint32_t swz_off = rd32(ph + 16), swz_n = rd32(ph + 20);
    if (code_words > kMaxCodeWords || swz_n > kMaxOperandDescriptors) return Status::TooMany;
    if (!fits(n - dvlp, code_off, (uint64_t)code_words * 4) || !fits(n - dvlp, swz_off, (uint64_t)swz_n * 8)) return Status::BadOffset;
    for (uint32_t i = 0; i < code_words; i++) p.code.push_back(rd32(ph + code_off + (uint64_t)i * 4));
    for (uint32_t i = 0; i < swz_n; i++) p.operand_descriptors.push_back(rd32(ph + swz_off + (uint64_t)i * 8));
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t at = rd32(d + 8 + (uint64_t)i * 4);
        Entry e;
        const Status st = read_entry(d, n, at, code_words, &e);
        if (st != Status::Ok) return st;
        p.entries.push_back(std::move(e));
    }
    *out = std::move(p);
    return Status::Ok;
}

}  // namespace shader
}  // namespace albw_gfx
