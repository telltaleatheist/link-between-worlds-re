// Our side of startup_byaml.py's operations (the game's BYAML reader and Mapdata's read), run from startup_cli.cpp.
#include "byaml_ops.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <vector>

#include "game/common/byaml_iter.h"
#include "game/common/world_objects.h"
#include "game/sead/heap.h"

namespace objtest {

namespace {

constexpr uint32_t kBufSize = 0x10000;
constexpr uint32_t kUnwritten = 0xAAAAAAAAu;
alignas(8) uint8_t gBuf[kBufSize];

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

// A text as startup_byaml.py prints it: bytes outside printable ASCII, a space, '|', ';' and ':' as \xNN.
std::string printable(const char* s) {
    std::string out;
    const unsigned char* b0 = reinterpret_cast<const unsigned char*>(s);
    for (const unsigned char* p = b0; *p && p - b0 < 0x200; ++p) {
        if (*p > 0x20 && *p < 0x7F && *p != '|' && *p != ';' && *p != ':') {
            out += char(*p);
        } else {
            char b[8];
            std::snprintf(b, sizeof b, "\\x%02x", unsigned(*p));
            out += b;
        }
    }
    return out;
}

const uint8_t* at(const std::string& word) {
    return word == "n" ? nullptr : gBuf + std::stoul(word, nullptr, 16);
}

// The bytes from there to the buffer's end.
uint32_t bytesFrom(const std::string& word) {
    return word == "n" ? 0 : kBufSize - uint32_t(std::stoul(word, nullptr, 16));
}

std::string pos(const void* p) {
    if (!p)
        return "n";
    const uint8_t* b = static_cast<const uint8_t*>(p);
    if (b >= gBuf && b < gBuf + kBufSize)
        return hex(uint64_t(b - gBuf));
    return "!";
}

}  // namespace

const uint8_t* byamlBytes(const std::string& word) { return at(word); }
uint32_t byamlBytesFrom(const std::string& word) { return bytesFrom(word); }

bool byamlOp(const std::string& text, std::string& answer, sead::Heap* root) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    if (op == "mbuf") {
        std::memset(gBuf, 0, kBufSize);
        const std::string& h = w.empty() ? std::string() : w[0];
        for (std::size_t i = 0; i + 1 < h.size() && i / 2 < kBufSize; i += 2)
            gBuf[i / 2] = uint8_t(std::stoul(h.substr(i, 2), nullptr, 16));
        answer = "-";
        return true;
    }
    if (op == "mhdr" || op == "mstab") {
        const uint32_t p = uint32_t(std::stoul(w[0], nullptr, 16));
        answer = (op == "mhdr" ? albw::ByamlIter::isValidHeader(gBuf + p, kBufSize - p)
                               : albw::ByamlIter::isValidStringTable(gBuf, kBufSize, p)) ? "1" : "0";
        return true;
    }
    if (op == "minit") {
        const albw::ByamlIter it(at(w[0]), bytesFrom(w[0]));
        answer = pos(it.data) + "," + pos(it.root);
        return true;
    }
    if (op == "mread") {
        auto obj = std::make_unique<albw::Object0070C8E0>();
        for (albw::MapKind& k : obj->kinds)   // the original's side reads into a cleared object
            k.m00 = 0;
        sead::Heap* prev = sead::HeapMgr::setCurrentHeap_(root);
        obj->readMapdata();
        sead::HeapMgr::setCurrentHeap_(prev);
        std::string out;
        for (uint32_t i = 0; i < 0x40; ++i) {
            const albw::MapKind& k = obj->kinds[i];
            if (!k.m00 && !k.count && !k.rows)
                continue;
            std::string line = hex(i) + ":" + hex(uint32_t(k.m00)) + ":" + hex(k.count) + ":";
            for (uint32_t j = 0; j < k.count; ++j) {
                const albw::MapRow& r = k.rows[j];
                line += (j ? ";" : "") + hex(r.group) + "|" + printable(r.name.cstr()) + "|" + printable(r.description.cstr()) + "|" +
                        printable(r.author.cstr()) + "|" + hex(r.m1C);
            }
            out += (out.empty() ? "" : " ") + line;
        }
        answer = out;
        return true;
    }
    if (op != "mit")
        return false;
    const albw::ByamlIter it(at(w[0]), at(w[1]), bytesFrom(w[0] == "n" ? w[1] : w[0]));
    const std::string& call = w[2];
    if (call == "size") {
        answer = hex(uint32_t(it.getSize()));
        return true;
    }
    if (call == "idx" || call == "key") {
        albw::ByamlData d;
        d.value = kUnwritten;
        d.type = 0xAA;
        const bool got = call == "idx" ? it.getByIndex(&d, int32_t(std::stoul(w[3], nullptr, 16)))
                                       : it.getByKey(&d, w[3] == "-" ? "" : w[3].c_str());
        answer = hex(got ? 1 : 0) + "," + hex(d.value) + "," + hex(d.type);
        return true;
    }
    if (call == "ikey" || call == "iidx") {
        albw::ByamlIter out(reinterpret_cast<const uint8_t*>(uintptr_t(1)), reinterpret_cast<const uint8_t*>(uintptr_t(1)), 0);
        const bool got = call == "ikey" ? it.tryGetIterByKey(&out, w[3] == "-" ? "" : w[3].c_str())
                                        : it.tryGetIterByIndex(&out, int32_t(std::stoul(w[3], nullptr, 16)));
        auto p = [](const uint8_t* q) { return q == reinterpret_cast<const uint8_t*>(uintptr_t(1)) ? std::string("u") : pos(q); };
        answer = hex(got ? 1 : 0) + "," + p(out.data) + "," + p(out.root);
        return true;
    }
    if (call == "int") {
        int32_t v = int32_t(kUnwritten);
        const bool got = it.tryGetIntByIndex(&v, int32_t(std::stoul(w[3], nullptr, 16)));
        answer = hex(got ? 1 : 0) + "," + (uint32_t(v) == kUnwritten ? std::string("u") : hex(uint32_t(v)));
        return true;
    }
    if (call == "str") {
        const char* sentinel = reinterpret_cast<const char*>(uintptr_t(1));
        const char* s = sentinel;
        const bool got = it.tryGetStringByIndex(&s, int32_t(std::stoul(w[3], nullptr, 16)));
        answer = hex(got ? 1 : 0) + "," + (s == sentinel ? std::string("u") : pos(s));
        return true;
    }
    return false;
}

}  // namespace objtest
