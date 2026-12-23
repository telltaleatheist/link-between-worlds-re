// Our side of course_read.py's operations, run from startup_cli.cpp.
#include "course_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <sstream>

#include "block_image.h"
#include "byaml_ops.h"
#include "game/app/save_data.h"
#include "game/common/byaml_iter.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/message/msg_mgr.h"
#include "game/sdk/rom_fs.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "render_image.h"
#include "renew.h"

namespace objtest {

namespace {

constexpr uint32_t kArea = 0x202A0000;   // course_read.py's AT
constexpr uint32_t kKind = kArea, kRoom = kArea + 0x200;
constexpr uint32_t kKindSize = 0x16C, kRoomSize = 0x3C;
constexpr uint32_t kUnwritten = 0xAAAAAAAAu;
using Writer = BlockImage::Writer;
using Stages = decltype(albw::MapKind::stages);

albw::MapKind gKind;
albw::Object00709DF8 gRoom;
sead::Heap* gHeap = nullptr;
std::vector<std::pair<const Stages::Node*, int32_t>> gNodes;   // each array of stage nodes the kind's object has had

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::vector<uint8_t> unhex(const std::string& h) {
    std::vector<uint8_t> out;
    out.reserve(h.size() / 2);
    auto digit = [](char c) { return uint8_t(c <= '9' ? c - '0' : c - 'a' + 10); };
    for (size_t i = 0; i + 1 < h.size(); i += 2)
        out.push_back(uint8_t(digit(h[i]) << 4 | digit(h[i + 1])));
    return out;
}

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

// The test's file system with some files made up (course_read.py's Overlay), logging the calls on those as
// startup_romfs.py does; every other goes on to the one it stands over.
class Overlay final : public albw::RomFileSystem {
public:
    struct Made {
        bool none = false;
        std::vector<uint8_t> bytes;
    };
    albw::RomFileSystem* base = nullptr;
    std::vector<std::string>* calls = nullptr;
    std::map<std::string, Made> made;
    std::map<uint32_t, const Made*> open;
    uint32_t next = 0x60000000;

    // The made file at `path`, or null; the path as text (the made-up paths are ASCII).
    const Made* find(const char16_t* path, std::string* text) const {
        text->clear();
        for (; *path; ++path)
            *text += char(*path);
        std::string file;   // the archive's path, its empty parts dropped (romfs_reader.py, normalize)
        std::stringstream parts(text->substr(text->find(':') + 1));
        for (std::string p; std::getline(parts, p, '/');)
            if (!p.empty())
                file += "/" + p;
        const auto it = made.find(file);
        return it == made.end() ? nullptr : &it->second;
    }
    uint32_t openDirectory(uint32_t* handle, const char16_t* path) override {
        std::string text;
        const Made* const m = find(path, &text);
        if (!m)
            return base->openDirectory(handle, path);
        const uint32_t got = m->none ? albw::rom_result::kNotFound : albw::rom_result::kWrongKind;
        calls->push_back("Rd:" + text + "=" + hex(got));
        return got;
    }
    void closeDirectory(uint32_t handle) override { base->closeDirectory(handle); }
    uint32_t openFile(uint32_t* handle, const char16_t* path, uint32_t mode) override {
        std::string text;
        const Made* const m = find(path, &text);
        if (!m)
            return base->openFile(handle, path, mode);
        const uint32_t got = m->none ? albw::rom_result::kNotFound : 0;
        if (!got) {
            *handle = next;
            open[next] = m;
            next += 0x10;
        }
        calls->push_back("Ro:" + text + "," + hex(mode) + "=" + hex(got));
        return got;
    }
    uint32_t read(albw::FsFile* file, int32_t* done, void* data, uint32_t size) override {
        const auto it = open.find(file->handle & ~1u);
        if (it == open.end())
            return base->read(file, done, data, size);
        const std::vector<uint8_t>& bytes = it->second->bytes;
        const uint64_t at = uint64_t(file->position);
        const uint64_t left = at < bytes.size() ? bytes.size() - at : 0;
        const uint32_t n = uint32_t(left < size ? left : size);
        if (n)
            std::memcpy(data, bytes.data() + at, n);
        file->position += n;
        *done = int32_t(n);
        calls->push_back("Rr:" + hex(size) + "@" + hex(at) + "=0," + hex(n));
        return 0;
    }
    uint32_t getSize(uint32_t handle, int64_t* size) override {
        const auto it = open.find(handle);
        if (it == open.end())
            return base->getSize(handle, size);
        *size = int64_t(it->second->bytes.size());
        calls->push_back("Rs:=0," + hex(uint64_t(*size)));
        return 0;
    }
    uint32_t flush(albw::FsFile* file) override { return base->flush(file); }
    void close(uint32_t handle) override {
        if (!open.count(handle)) {
            base->close(handle);
            return;
        }
        calls->push_back("Rx:");
        open.erase(handle);
    }
};
Overlay gOverlay;

// `size` bytes at `w`, all written: 0 until a member is.
void clear(const Writer& w, uint32_t size) {
    const std::vector<uint8_t> zeros(size);
    w.bytes(0, zeros.data(), size);
}

void icons(BlockImage& img, const Writer& list, const albw::MapIcons& l) {
    list.u32(0, l.count);
    list.u32(4, a3(l.icons));
    if (!l.icons)
        return;
    const Writer x = img.block(l.icons);
    clear(x, 0x38 * l.count);
    for (uint32_t i = 0; i < l.count; ++i) {
        const albw::MapIcon& c = l.icons[i];
        const Writer y = x.sub(0x38 * i);
        for (uint32_t k = 0; k < 3; ++k)
            y.f32(4 * k, c.pos[k]);
        for (uint32_t k = 0; k < 2; ++k)
            y.f32(0xC + 4 * k, c.scr[k]);
        y.u32(0x14, c.kind);
        y.u16(0x18, uint16_t(c.m18));
        y.u16(0x1A, uint16_t(c.m1A));
        y.u32(0x1C, uint32_t(c.index));
        y.u32(0x20, a3(c.msg));
        y.u8(0x24, c.m24);
        y.u32(0x28, uint32_t(c.m28));
        y.u16(0x2C, uint16_t(c.m2C));
        y.u8(0x2E, c.m2E);
        y.u8(0x30, c.m30);
        y.u8(0x31, c.m31);
        y.u16(0x32, uint16_t(c.m32));
        y.u16(0x34, uint16_t(c.m34));
        if (c.msg) {
            const Writer s = img.block(c.msg);
            s.u32(0, 0x006F6AD8);
            s.u32(4, a3(c.msg->buffer));
            s.u32(8, uint32_t(c.msg->size));
            img.block(c.msg->buffer).bytes(0, c.msg->buffer, uint32_t(c.msg->size));
        }
    }
}

// A node of the map at `map`; `at` gives a node's address.
template <class At>
void stage(const Writer& y, const Stages::Node& n, uint32_t map, At at) {
    y.u32(0, n.live ? 0x006F4F98 : at(n.nextFree));
    if (!n.used)
        return;
    y.u32(4, at(n.left));
    y.u32(8, at(n.right));
    y.u8(0xC, n.red);
    y.u32(0x10, 0x006F5988);
    y.u32(0x14, y.address() + 0x28);
    for (uint32_t k = 0; k < 3; ++k)
        y.f32(0x18 + 4 * k, n.value.v[k]);
    y.u32(0x24, map);
    y.bytes(0x28, n.keyBuffer, uint32_t(n.keyLength) + 1);
}

using NodeArrays = std::vector<std::pair<const Stages::Node*, int32_t>>;

void stages(BlockImage& img, const Writer& w, const Stages& m, const NodeArrays& arrays) {
    using Node = Stages::Node;
    auto at = [&](const Node* n) {
        for (const auto& a : arrays)
            if (n >= a.first && n < a.first + a.second)
                return a3(a.first) + Node::k3dsSize * uint32_t(n - a.first);
        return 0u;
    };
    w.u32(0, at(m.root));
    w.u32(4, at(m.freeHead));
    w.u32(8, at(m.nodes));
    w.u32(0xC, uint32_t(m.count));
    w.u32(0x10, uint32_t(m.most));
    for (const auto& a : arrays) {
        clear(img.block(a.first), Node::k3dsSize * uint32_t(a.second));
        for (int32_t i = 0; i < a.second; ++i)
            stage(Writer(&img, at(&a.first[i])), a.first[i], w.address(), at);
    }
}

std::string print(BlockImage& img) {
    std::ostringstream out;
    img.print(out);
    return out.str();
}

void courseParts(BlockImage& img, const Writer& w, const albw::MapKind& k, const NodeArrays& arrays) {
    w.u32(0x14, k.counterCount);
    w.u32(0x18, a3(k.counters));
    stages(img, w.sub(0xF0), k.stages, arrays);
    icons(img, w.sub(0x104), k.icons);
    icons(img, w.sub(0x10C), k.otherIcons);
    w.u32(0x114, k.clipCount);
    w.u32(0x118, a3(k.clips));
    if (k.counters) {
        const Writer x = img.block(k.counters);
        for (uint32_t i = 0; i < k.counterCount; ++i)
            x.u32(4 * i, uint32_t(k.counters[i]));
    }
    if (k.clips) {
        const Writer x = img.block(k.clips);
        for (uint32_t i = 0; i < k.clipCount; ++i) {
            x.u16(4 * i, uint16_t(k.clips[i].m00));
            x.u16(4 * i + 2, uint16_t(k.clips[i].m02));
        }
    }
}

std::string kindLine() {
    BlockImage img;
    const albw::MapKind& k = gKind;
    const Writer w = img.at(kKind);
    clear(w, kKindSize);
    w.u32(0, uint32_t(k.m00));
    for (uint32_t i = 0; i < 5; ++i)
        w.u16(4 + 2 * i, uint16_t(k.floors[i]));
    for (uint32_t i = 0; i < albw::MapKind::kMaiamaiNumbers; ++i)
        w.u16(0x1C + 2 * i, uint16_t(k.groups[i]));
    w.u32(0xE8, k.count);
    if (k.stages.nodes && (gNodes.empty() || gNodes.back().first != k.stages.nodes))
        gNodes.push_back({k.stages.nodes, k.stages.most});
    courseParts(img, w, k, gNodes);
    for (uint32_t i = 0; i < 20; ++i)
        w.u32(0x11C + 4 * i, k.bits11C[i]);
    if (albw::Object00709DF8::sInstance) {
        const Writer r = img.at(kRoom);
        clear(r, kRoomSize);
        r.u8(0x30, uint8_t(gRoom.room30.kind));
        r.u32(0x34, uint32_t(gRoom.room30.number));
        r.u16(0x38, uint16_t(gRoom.room30.m08));
        r.u8(0x3A, gRoom.room30.m0A);
    }
    return print(img);
}

// The tree's names and values from a node down, for a map that has lost its nodes.
std::string found(const albw::MessageTexts::Node* n) {
    return n ? found(n->left) + ";" + n->key + ":" + hex(a3(n->value)) + found(n->right) : std::string();
}

std::string setLine(const albw::MsgMgr& m, std::string& answer) {
    using Node = albw::MessageTexts::Node;
    const albw::MessageTexts& t = m.courseTexts;
    static const Node* sNodes = nullptr;   // the last nodes made, which a tree without its nodes is still in
    if (t.nodes)
        sNodes = t.nodes;
    auto at = [&](const Node* n) { return n ? a3(sNodes) + Node::k3dsSize * uint32_t(n - sNodes) : 0u; };
    answer = hex(at(t.root)) + "," + hex(at(t.freeHead)) + "," + hex(a3(t.nodes)) + "," + hex(uint32_t(t.count)) + "," +
             hex(uint32_t(t.most));
    if (!t.nodes) {
        answer += found(t.root);
        return "";
    }
    BlockImage img;
    render_image::strTreeMap(img, img.at(a3(&m) + 0x4C), 0, m.courseTexts, [](const albw::MsgText* t) { return a3(t); });
    std::vector<const albw::MessageTexts::Node*> todo{m.courseTexts.root};
    while (!todo.empty()) {
        const albw::MessageTexts::Node* n = todo.back();
        todo.pop_back();
        if (!n)
            continue;
        todo.push_back(n->left);
        todo.push_back(n->right);
        render_image::msgText(img, *n->value);
    }
    return print(img);
}

}  // namespace

sead::Heap* courseHeap() { return gHeap; }

void courseImage(BlockImage& img, const Writer& w, const albw::MapKind& kind) {
    NodeArrays arrays;
    if (kind.stages.nodes)
        arrays.push_back({kind.stages.nodes, kind.stages.most});
    courseParts(img, w, kind, arrays);
}

bool courseOp(const std::string& text, sead::Heap* parent, std::vector<std::string>& calls, std::string& answer,
              std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op != "jfile" && op != "jheap" && op != "jsave" && op != "jroom" && op != "jnew" && op != "jread" &&
        op != "jflags" && op != "jset" && op != "jkey" && op != "jmost" &&
        op != "jmap")
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    answer = "-";
    if (op == "jfile") {
        if (!gOverlay.base) {
            gOverlay.base = &albw::romFileSystem();
            gOverlay.calls = &calls;
            albw::setRomFileSystem(&gOverlay);
        }
        Overlay::Made& m = gOverlay.made["/" + w.at(0)];
        m.none = w.at(1) == "none";
        m.bytes = m.none || w[1] == "-" ? std::vector<uint8_t>() : unhex(w[1]);
    } else if (op == "jheap") {
        gHeap = sead::ExpHeap::create(x(0), "TestHeap", parent, 1, false);
        answer = hex(gHeap ? gHeap->start : 0);
        if (gHeap)
            heaps.push_back(gHeap);
    } else if (op == "jsave") {
        albw::SaveData* const s = albw::SaveData::sInstance;
        if (w.at(0) == "none")
            s->current = nullptr;
        else
            s->current->bytes()[0x1600] = uint8_t(x(0));
        if (w.size() > 1) {
            const std::vector<uint8_t> b = unhex(w.at(2));
            std::memcpy(reinterpret_cast<uint8_t*>(&s->entries[x(1)]), b.data(), b.size());
        }
    } else if (op == "jroom") {
        objtest::renew(gRoom);
        albw::Object00709DF8::sInstance = w.at(0) == "1" ? &gRoom : nullptr;
    } else if (op == "jnew") {
        gKind = albw::MapKind();
        gNodes.clear();
    } else if (op == "jmap") {
        albw::MsgMgr& m = *albw::MsgMgr::sInstance;
        if (w.at(0) == "x") {
            m.messageByaml = nullptr;
        } else {
            if (w[0] == "0") {
                m.courseTexts.root = nullptr;
                m.courseTexts.count = 0;
            }
            m.courseTexts.freeHead = m.courseTexts.nodes = nullptr;
            m.courseTexts.most = int32_t(x(1));
        }
    } else if (op == "jmost") {
        gKind.stages.most = int32_t(x(0));
    } else if (op == "jflags") {
        gKind.loadFlags(int32_t(x(0)));
        blocks = kindLine();
    } else if (op == "jread") {
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            gKind.readCourse(int32_t(x(0)), int32_t(x(1)));
        }
        blocks = kindLine();
        if (gHeap)
            heaps.push_back(gHeap);
    } else if (op == "jset") {
        albw::MsgMgr& m = *albw::MsgMgr::sInstance;
        const bool had = m.courseTexts.nodes != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            m.readSet(sead::SafeString(w.at(0).c_str()));
        }
        blocks = setLine(m, answer);
        if (had) {   // it had its nodes: nothing is read
            blocks = "";
            answer += ",0";
        }
        if (gHeap)
            heaps.push_back(gHeap);
    } else {   // jkey
        const albw::ByamlIter it(byamlBytes(w.at(0)), byamlBytes(w.at(1)), byamlBytesFrom(w[0]));
        uint32_t v = kUnwritten;
        bool got;
        if (w.at(2) == "bool") {
            bool out = false;
            got = it.tryGetBoolByKey(&out, w.at(3).c_str());
            if (got)
                v = out ? 1 : 0;
        } else {
            float f;
            std::memcpy(&f, &v, 4);
            got = it.tryGetFloatByKey(&f, w.at(3).c_str());
            std::memcpy(&v, &f, 4);
        }
        answer = hex(got ? 1 : 0) + "," + (v == kUnwritten ? std::string("u") : hex(v));
    }
    return true;
}

}  // namespace objtest
