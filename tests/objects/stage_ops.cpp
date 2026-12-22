// Our side of stage_read.py's operations, run from startup_cli.cpp.
#include "stage_ops.h"

#include <cstdio>
#include <cstring>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "game/common/byaml_iter.h"
#include "game/common/stage_file.h"
#include "game/sdk/rom_fs.h"

namespace objtest {

namespace {

constexpr uint32_t kList = 0x202F0000;   // stage_read.py's LIST
constexpr uint8_t kUnwritten = 0xAA;
using Writer = BlockImage::Writer;

std::vector<uint8_t> gFile;
bool gHasFile = false;
albw::StageRails gRails;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

template <class T>
void addBytes(std::string& out, const T& v) {
    uint8_t b[sizeof(T)];
    std::memcpy(b, &v, sizeof(T));
    for (uint8_t c : b) {
        char h[4];
        std::snprintf(h, sizeof h, "%02x", unsigned(c));
        out += h;
    }
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

// The file of the player's at `path`, through the test's file system, its calls taken off the log again.
std::vector<uint8_t> readRom(const std::string& path, std::vector<std::string>& calls) {
    const size_t logged = calls.size();
    std::u16string wide = u"rom:/";
    for (char c : path)
        wide += char16_t(c);
    std::vector<uint8_t> out;
    albw::RomFileSystem& fs = albw::romFileSystem();
    albw::FsFile file;
    if (fs.openFile(&file.handle, wide.c_str(), 1) == 0) {
        int64_t size = 0;
        int32_t done = 0;
        fs.getSize(file.handle, &size);
        out.resize(size_t(size));
        fs.read(&file, &done, out.data(), uint32_t(size));
        fs.close(file.handle);
    }
    calls.resize(logged);
    return out;
}

// A list's three words, and its pointers in the block they are in.
template <class T>
void array(BlockImage& img, const Writer& w, const sead::PtrArray<T>& a) {
    w.u32(0, uint32_t(a.ptrNum));
    w.u32(4, uint32_t(a.ptrNumMax));
    w.u32(8, a3(a.ptrs));
    if (!a.ptrs || !a.ptrNum)
        return;
    const Writer to = img.block(a.ptrs);
    for (int32_t i = 0; i < a.ptrNum; ++i)
        to.u32(4 * uint32_t(i), a3(a.at(i)));
}

void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

void links(BlockImage& img, const Writer& w, const albw::RailLinks& l) {
    w.u32(0, uint32_t(l.ptrNum));
    w.u32(4, uint32_t(l.ptrNumMax));
    w.u32(8, w.address() + 0xC);
    for (int32_t i = 0; i < l.kMost; ++i)
        w.u32(0xC + 4 * uint32_t(i), a3(l.buffer[i]));
    for (int32_t i = 0; i < l.ptrNum; ++i)
        if (const albw::RailLink* k = l.at(i)) {
            const Writer x = img.block(k);
            x.u32(0, uint32_t(k->rail));
            x.u32(4, uint32_t(k->point));
        }
}

void point(BlockImage& img, const albw::RailPoint& p) {
    const Writer w = img.block(&p);
    clear(w, p.k3dsSize);
    for (uint32_t i = 0; i < 3; ++i) {
        w.f32(4 * i, p.scale[i]);
        w.f32(0xC + 4 * i, p.rotation[i]);
        w.f32(0x18 + 4 * i, p.position[i]);
        w.f32(0x24 + 4 * i, p.handles[0][i]);
        w.f32(0x30 + 4 * i, p.handles[1][i]);
    }
    w.u32(0x3C, uint32_t(p.self.rail));
    w.u32(0x40, uint32_t(p.self.point));
    for (uint32_t i = 0; i < 4; ++i)
        w.u32(0x44 + 4 * i, uint32_t(p.args[i]));
    for (uint32_t i = 0; i < 2; ++i)
        w.f32(0x54 + 4 * i, p.floatArgs[i]);
    links(img, w.sub(0x5C), p.links);
    links(img, w.sub(0x78), p.back);
    array(img, w.sub(0x94), p.next);
    array(img, w.sub(0xA0), p.prev);
    w.u32(0xAC, a3(p.rail));
    w.u8(0xB0, p.first);
    w.u8(0xB1, p.last);
}

std::string rails() {
    BlockImage img;
    array(img, img.at(kList), gRails);
    for (int32_t i = 0; i < gRails.ptrNum; ++i) {
        const albw::Rail* r = gRails.at(i);
        if (!r)
            continue;
        const Writer w = img.block(r);
        clear(w, r->k3dsSize);
        w.u32(0, uint32_t(r->index));
        w.u8(4, r->ring);
        for (uint32_t k = 0; k < 4; ++k)
            w.u32(8 + 4 * k, uint32_t(r->args[k]));
        for (uint32_t k = 0; k < 2; ++k)
            w.f32(0x18 + 4 * k, r->floatArgs[k]);
        array(img, w.sub(0x20), r->points);
        for (int32_t k = 0; r->points.ptrs && k < r->points.ptrNum; ++k)
            if (r->points.at(k))
                point(img, *r->points.at(k));
    }
    std::ostringstream out;
    img.print(out);
    return out.str();
}

std::string numbers(const std::string& name) {
    const albw::ByamlIter root(gHasFile ? gFile.data() : nullptr);
    albw::ByamlIter list;
    if (!root.tryGetIterByKey(&list, name.c_str()))
        return "none";
    const int32_t n = list.getSize();
    std::string out = hex(uint32_t(n)) + ";";
    for (int32_t i = 0; i < n; ++i) {
        albw::ByamlIter entry;
        list.tryGetIterByIndex(&entry, i);
        float v[9];
        albw::Placement p;
        std::memset(v, kUnwritten, sizeof v);
        std::memset(static_cast<void*>(&p), kUnwritten, sizeof p);
        const bool place = albw::readPlace(&v[0], &v[3], &v[6], entry);
        out += std::string(i ? ";" : "") + (place ? "1" : "0");
        addBytes(out, v);
        out += p.readNumbers(entry) ? ",1" : ",0";
        for (uint16_t h : {p.arg0, p.arg1, p.arg2, p.arg3})
            addBytes(out, h);
        addBytes(out, p.arg4);
        addBytes(out, p.arg5);
        addBytes(out, p.arg6);
        addBytes(out, p.arg7);
        addBytes(out, p.onBank);
        addBytes(out, p.offBank);
        addBytes(out, p.onFlag);
        addBytes(out, p.offFlag);
        addBytes(out, p.arg8);
        addBytes(out, p.arg9);
        for (uint16_t h : {p.arg10, p.arg11, p.arg12})
            addBytes(out, h);
        addBytes(out, p.arg13);
    }
    return out;
}

}  // namespace

bool stageOp(const std::string& text, std::vector<std::string>& calls, std::string& answer, std::string& blocks,
             std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op != "tfile" && op != "tnew" && op != "trails" && op != "tjoin" && op != "tself" && op != "tlink" &&
        op != "tcount" && op != "tdrop" && op != "tnums")
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (op == "tfile") {
        gHasFile = w.at(0) != "none";
        gFile.clear();
        if (w[0].compare(0, 6, "World/") == 0)
            gFile = readRom(w[0], calls);
        else if (gHasFile)
            for (size_t i = 0; i + 1 < w[0].size(); i += 2)
                gFile.push_back(uint8_t(std::stoul(w[0].substr(i, 2), nullptr, 16)));
        answer = hex(uint32_t(gFile.size()));
        gFile.resize(gFile.size() + 0x40);   // zeros past a file cut short, as on the original's side
        return true;
    }
    if (op == "tnums") {
        answer = numbers(w.at(0));
        return true;
    }
    if (op == "tnew") {
        gRails = albw::StageRails();
        return true;
    }
    if (op == "tself") {
        gRails.at(int32_t(x(0)))->points.at(int32_t(x(1)))->self = {int32_t(x(2)), int32_t(x(3))};
        return true;
    }
    if (op == "tlink") {
        albw::RailPoint& p = *gRails.at(int32_t(x(1)))->points.at(int32_t(x(2)));
        *(w[0] == "l" ? p.links : p.back).at(int32_t(x(3))) = {int32_t(x(4)), int32_t(x(5))};
        return true;
    }
    if (op == "tcount") {
        gRails.at(int32_t(x(0)))->points.ptrNum = int32_t(x(1));
        return true;
    }
    if (op == "tdrop") {
        for (int i = 0; i < 2; ++i)
            gRails.at(int32_t(x(0)))->points.freeBuffer();
    } else {
        sead::ScopedCurrentHeapSetter current(courseHeap());
        if (op == "trails") {
            const uint32_t bits[3] = {x(0), x(1), x(2)};
            float origin[3];
            std::memcpy(origin, bits, sizeof origin);
            answer = hex(gRails.readFile(gHasFile ? gFile.data() : nullptr, origin) ? 1 : 0);
        } else {
            gRails.join();
        }
    }
    blocks = rails();
    if (courseHeap())
        heaps.push_back(courseHeap());
    return true;
}

}  // namespace objtest
