// The test side of sead::PrimitiveRendererUtil (tests/differential/test_primitive_util.py). Each line of stdin is one
// case, all numbers in hex:
//   vertexBytes vertexAt indexBytes indexAt steps (op a b vertices indices)...
// Two areas filled with 0xCD (the vertices' and the indices'); a table's vertices go `vertexAt` bytes into the first
// and its indices `indexAt` bytes into the second, or nowhere when the step's flag is 0. The tables made on the first
// calls and their guards start at 0. The ops: 0 the vertex constructor on the vertices, 1 the quad, 2 the cube, 3 a
// circle of a, 4 a sphere of a slices and b stacks, 5 a cylinder of a, 6 the quad's (a 0) or cube's (a 1) guard set
// to b. The answer is the two areas, then the two guards, the quad's table and the cube's, as the 3DS lays them out.
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#include "../native/quiet_faults.h"
#include "game/graphics/primitive_util.h"

namespace {

namespace U = sead::PrimitiveRendererUtil;

void hex(std::string& s, const void* data, size_t n) {
    static const char d[] = "0123456789abcdef";
    const uint8_t* p = static_cast<const uint8_t*>(data);
    for (size_t i = 0; i < n; ++i) {
        s += d[p[i] >> 4];
        s += d[p[i] & 15];
    }
}

void word(std::string& s, uint32_t v) {
    const uint8_t b[4] = {uint8_t(v), uint8_t(v >> 8), uint8_t(v >> 16), uint8_t(v >> 24)};
    hex(s, b, 4);
}

void table(std::string& s, const U::Vertex* v, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        const float* f[3] = {v[i].pos, v[i].uv, v[i].color};
        const size_t count[3] = {3, 2, 4};
        for (int k = 0; k < 3; ++k)
            for (size_t j = 0; j < count[k]; ++j) {
                uint32_t b;
                std::memcpy(&b, &f[k][j], 4);
                word(s, b);
            }
    }
}

}  // namespace

int main() {
    albw_test::installQuietFaults();   // a fault ends the program with its code, never by a signal
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        auto next = [&]() {
            std::string w;
            in >> w;
            return uint32_t(std::strtoul(w.c_str(), nullptr, 16));
        };
        const uint32_t vertexBytes = next(), vertexAt = next(), indexBytes = next(), indexAt = next(), steps = next();
        // Aligned for the vertices' floats; the table's layout is the 3DS's (0x24 bytes a vertex, all floats).
        std::vector<U::Vertex> vertexArea((vertexBytes + sizeof(U::Vertex) - 1) / sizeof(U::Vertex) + 1);
        std::vector<uint16_t> indexArea(indexBytes / 2 + 1);
        std::memset(vertexArea.data(), 0xCD, vertexBytes);
        std::memset(indexArea.data(), 0xCD, indexBytes);
        uint8_t* vbase = reinterpret_cast<uint8_t*>(vertexArea.data());
        U::sQuadGuard = 0;
        U::sCubeGuard = 0;
        std::memset(static_cast<void*>(U::sQuad), 0, sizeof U::sQuad);
        std::memset(static_cast<void*>(U::sCube), 0, sizeof U::sCube);
        for (uint32_t k = 0; k < steps; ++k) {
            const uint32_t op = next(), a = next(), b = next(), hasVertices = next(), hasIndices = next();
            U::Vertex* v = hasVertices ? reinterpret_cast<U::Vertex*>(vbase + vertexAt) : nullptr;
            uint16_t* ix = hasIndices ? indexArea.data() + indexAt / 2 : nullptr;
            switch (op) {
            case 0: new (v) U::Vertex; break;
            case 1: U::setQuadVertex(v, ix); break;
            case 2: U::setCubeVertex(v, ix); break;
            case 3: U::setCircleVertex(v, ix, int32_t(a)); break;
            case 4: U::setSphereVertex(v, ix, int32_t(a), int32_t(b)); break;
            case 5: U::setCylinderVertex(v, ix, int32_t(a)); break;
            case 6: (a ? U::sCubeGuard : U::sQuadGuard) = b; break;
            default: return 2;
            }
        }
        std::string out;
        hex(out, vbase, vertexBytes);
        out += ' ';
        hex(out, indexArea.data(), indexBytes);
        out += ' ';
        word(out, U::sQuadGuard);
        word(out, U::sCubeGuard);
        table(out, U::sQuad, 4);
        table(out, U::sCube, 8);
        std::cout << out << '\n';
    }
    return 0;
}
