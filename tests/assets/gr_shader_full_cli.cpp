// The test side of nn::gr::FullShader (tests/differential/test_gr_shader_full.py). Each line of stdin is one case:
//   binary steps (vertex geometry commands symbols (table kind name)...)...
// (the shader binary in hex, then the number of set-ups, each with its vertex and geometry shader, whether the commands
// are made after it (a binary with no operand descriptors has none the original can make) and the symbols looked up
// after it, all in hex but the names). The object is made in memory filled with 0xCD, as the test fills the
// original's. Each answer has, for each set-up, the commands makeFullCommand gives and the symbols' answers (found,
// first, last, the name's offset in the binary or ffffffff), then the object's bytes as the original lays them out: its
// first 0x368 bytes, each shader's constant commands (at least one word) and the counts at +0x12868, the pointers as
// offsets into the binary.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <new>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "game/sdk/gr_shader_full.h"

namespace {

std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> v;
    for (size_t k = 0; k + 1 < s.size(); k += 2)
        v.push_back(uint8_t(std::strtoul(s.substr(k, 2).c_str(), nullptr, 16)));
    return v;
}

uint32_t number(const std::string& s) { return uint32_t(std::strtoul(s.c_str(), nullptr, 16)); }

void put32(std::vector<uint8_t>& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i)
        b[at + i] = uint8_t(v >> (8 * i));
}

std::string hex(const void* data, size_t n) {
    static const char d[] = "0123456789abcdef";
    const uint8_t* p = static_cast<const uint8_t*>(data);
    std::string s(2 * n, '0');
    for (size_t i = 0; i < n; ++i) {
        s[2 * i] = d[p[i] >> 4];
        s[2 * i + 1] = d[p[i] & 15];
    }
    return s;
}

}  // namespace

int main() {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    std::string line;
    std::unique_ptr<unsigned char[]> memory(new unsigned char[sizeof(nn::gr::FullShader)]);
    while (std::getline(std::cin, line)) {
        std::vector<std::string> w;
        for (size_t at = 0; at < line.size();) {
            const size_t end = line.find(' ', at);
            w.push_back(line.substr(at, end == std::string::npos ? std::string::npos : end - at));
            at = end == std::string::npos ? line.size() : end + 1;
        }
        if (w.size() < 2)
            continue;
        const std::vector<uint8_t> binary = unhex(w[0]);
        const uint8_t* base = binary.data();
        std::memset(memory.get(), 0xCD, sizeof(nn::gr::FullShader));
        nn::gr::FullShader* s = new (memory.get()) nn::gr::FullShader;
        std::string out;
        uint32_t outputsWritten = 0;   // the most output words a set-up wrote: the rest of +0x2A4 keeps them
        size_t k = 1;
        const uint32_t steps = number(w[k++]);
        for (uint32_t step = 0; step < steps; ++step) {
            const int32_t vertex = int32_t(number(w[k++]));
            const int32_t geometry = int32_t(number(w[k++]));
            const bool commands = number(w[k++]) != 0;
            s->setUp(base, uint32_t(binary.size()), vertex, geometry);
            if (s->outputWords > outputsWritten)
                outputsWritten = s->outputWords;
            std::vector<uint32_t> words;
            if (commands)
                s->makeFullCommand(words);
            out += (words.empty() ? std::string("-") : hex(words.data(), 4 * words.size())) + " ";
            const uint32_t symbols = number(w[k++]);
            std::string answers;
            for (uint32_t i = 0; i < symbols; ++i) {
                nn::gr::BindSymbol sym;
                sym.table = uint8_t(number(w[k++]));
                sym.kind = uint8_t(number(w[k++]));
                const std::string& name = w[k++];
                const bool found = s->searchBindSymbol(sym, name.c_str());
                char b[64];
                std::snprintf(b, sizeof b, "%s%x,%x,%x,%x", i ? "/" : "", found ? 1 : 0, sym.first, sym.last,
                              sym.name ? uint32_t(reinterpret_cast<const uint8_t*>(sym.name) - base) : 0xFFFFFFFFu);
                answers += b;
            }
            out += (answers.empty() ? "-" : answers) + " ";
        }
        // The object as the original lays it out; what it leaves unwritten is the 0xCD it was filled with.
        std::vector<uint8_t> image(0x368, 0xCD);
        put32(image, 0x00, uint32_t(s->vertexIndex));
        put32(image, 0x04, uint32_t(s->geometryIndex));
        image[0x08] = s->count;
        for (uint32_t i = 0; i < s->count; ++i)
            put32(image, 0x0C + 4 * i, uint32_t(s->dvle[i] - base));
        if (s->count || steps)
            put32(image, 0x8C, s->code ? uint32_t(s->code - base) : 0xCDCDCDCDu);
        put32(image, 0x90, s->codeWords);
        for (uint32_t i = 0; i < s->descriptorCount && i < nn::gr::FullShader::kMaxDescriptors; ++i)
            put32(image, 0x94 + 4 * i, s->descriptors[i]);
        put32(image, 0x294, s->descriptorCount);
        image[0x298] = s->mode;
        put32(image, 0x29C, s->boolMask[0]);
        put32(image, 0x2A0, s->boolMask[1]);
        for (uint32_t i = 0; i < outputsWritten && i < nn::gr::FullShader::kOutputWords; ++i)
            put32(image, 0x2A4 + 4 * i, s->outputs[i]);
        put32(image, 0x364, s->outputWords);
        out += hex(image.data(), image.size()) + " ";
        for (uint32_t v = 0; v < s->count; ++v) {
            const uint32_t n = s->constantWords[v] ? s->constantWords[v] : 1;
            out += hex(s->constants[v], 4 * n) + " ";
        }
        out += hex(s->constantWords, sizeof s->constantWords);
        s->~FullShader();
        std::fputs(out.c_str(), stdout);
        std::fputc('\n', stdout);
    }
    return 0;
}
