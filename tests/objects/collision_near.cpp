// Our side of the verbs of collision_near.py, run from collision_ops.cpp.
#include "collision_near.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "game/collision/collision_file.h"
#include "game/collision/collision_mgr.h"
#include "game/collision/file_shape.h"
#include "game/collision/file_tree.h"
#include "game/collision/near_faces.h"
#include "game/collision/wall_shapes.h"

namespace objtest {

namespace {

using albw::CollisionMgr;
using albw::FileQuestion;

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}
uint32_t bitsOf(float v) {
    uint32_t b;
    std::memcpy(&b, &v, 4);
    return b;
}
float real(const std::string& s) {
    const uint32_t v = uint32_t(std::stoul(s, nullptr, 16));
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
uint32_t crc32(const std::string& text) {
    uint32_t crc = 0xFFFFFFFF;
    for (const char c : text) {
        crc ^= uint8_t(c);
        for (int k = 0; k < 8; ++k)
            crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0);
    }
    return ~crc;
}
std::string words(const float* v, size_t n) {
    std::string out;
    for (size_t i = 0; i < n; ++i)
        out += (i ? "." : "") + hex(bitsOf(v[i]));
    return out;
}

std::string triangle(const albw::FileShape& s, const albw::WallTriangle& t) {
    std::string out = hex(t.file == s.bytes) + "." + hex(uint32_t(t.face - s.bytes)) + "." + hex(t.number) + "." + words(t.fileCorner, 3) + "." + words(&t.fileDepth, 1) + "."
        + words(t.corner, 3) + "." + words(t.normal, 3);
    for (const auto& side : t.sides)
        out += "." + words(side, 3);
    return out + "." + words(&t.depth, 1) + "." + words(&t.depthSquared, 1) + "." + words(&t.height, 1) + "." + hex(t.kind);
}

std::string nameOf(const std::vector<albw::Collider*>& colliders, const albw::Collider* c) {
    const auto at = std::find(colliders.begin(), colliders.end(), c);
    return c && at != colliders.end() ? hex(uint32_t(at - colliders.begin())) : "-";
}

struct Visitor final : albw::FaceVisitor {
    Visitor(const std::vector<albw::Collider*>& colliders_, uint32_t how_) : colliders(colliders_), how(how_), left(how_ >> 8) {
        FileQuestion& q = FileQuestion::sNow;
        q.met = q.answered = how & 1;
        q.gathering = 0;
        q.enough = how >> 1 & 1;
        q.m60 = how & 1 ? 2.0f : 0.0f;
        albw::gPlaceCells.count = 0;
    }
    void visit(albw::FileShape& shape) override {
        albw::WallTriangle t;
        if (!albw::askedFace(t))
            std::abort();
        out += (out.empty() ? "" : " ") + nameOf(colliders, CollisionMgr::sAsked) + ":" + hex(uint32_t(shape.face - shape.bytes)) + ":" + hex(crc32(triangle(shape, t)));
        if (--left == 0) {
            if (how & 0x10)
                FileQuestion::sNow.enough = 1;
            if (how & 0x20)
                albw::gPlaceCells.count = 1;
            if (how & 0x40)
                FileQuestion::sNow.answered = 1;
            if (how & 0x80)
                CollisionMgr::sInstance->stop = 1;
        }
    }
    std::string after() const {
        const FileQuestion& q = FileQuestion::sNow;
        if (CollisionMgr::sInstance)
            CollisionMgr::sInstance->stop = 0;
        return out + ";" + hex(q.met) + hex(q.answered) + hex(q.gathering) + hex(q.enough) + "," + hex(q.mask) + "," + hex(bitsOf(q.m60)) + ";" + nameOf(colliders, CollisionMgr::sAsked) + ";"
            + hex(uint32_t(albw::gPlaceCells.count));
    }
    const std::vector<albw::Collider*>& colliders;
    uint32_t how, left;
    std::string out;
};

const uint8_t* faceAt(const albw::FileShape& s, uint32_t n) { return s.bytes + s.file->offsets[albw::CollisionFile::Faces] + 16 * n; }

}  // namespace

bool nearVerb(const std::string& verb, const std::vector<std::string>& w, const std::vector<albw::Collider*>& colliders, std::string& answer) {
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto place = [&](float out[3], size_t from) {
        for (size_t i = 0; i < 3; ++i)
            out[i] = real(w.at(from + i));
    };
    float at[3];
    if (verb == "nearby") {
        Visitor visitor(colliders, x(0));
        place(at, 4);
        albw::facesNear(CollisionMgr::sInstance, at, visitor, x(2), real(w.at(7)), real(w.at(8)), x(1), x(3) != 0);
        answer = visitor.after();
    } else if (verb == "of") {
        Visitor visitor(colliders, x(1));
        place(at, 4);
        albw::facesOfCollider(*colliders.at(x(0)), at, visitor, x(2), real(w.at(7)), real(w.at(8)), x(3) != 0);
        answer = visitor.after();
    } else if (verb == "took") {
        Visitor visitor(colliders, x(1));
        CollisionMgr::sAsked = colliders.at(x(0));
        const bool took = albw::facesGathered(*colliders.at(x(0))->fileShape, visitor, x(2));
        answer = hex(took) + ";" + visitor.after();
        CollisionMgr::sAsked = nullptr;
    } else if (verb == "take") {
        albw::MovedFileShape& s = static_cast<albw::MovedFileShape&>(*colliders.at(x(0))->fileShape);
        albw::WallTriangle t;
        const uint8_t* const was = s.face;
        s.face = faceAt(s, x(1));
        t.take(s, x(2) ? &s.transform : nullptr);
        answer = triangle(s, t);
        s.face = was;
    } else if (verb == "asks") {
        albw::Collider* const c = w.at(0) == "-" ? nullptr : colliders.at(x(0));
        if (c && c->fileShape)
            c->fileShape->face = w.at(1) == "-" ? nullptr : faceAt(*c->fileShape, x(1));
        CollisionMgr::sAsked = c;
        albw::WallTriangle t;
        answer = albw::askedFace(t) ? triangle(*c->fileShape, t) : "-";
        CollisionMgr::sAsked = nullptr;
    } else if (verb == "infile") {
        place(at, 1);
        float out[3];
        static_cast<albw::MovedFileShape&>(*colliders.at(x(0))->fileShape).intoFile(out, at);
        answer = words(out, 3);
    } else if (verb == "long") {
        const float out = static_cast<albw::MovedFileShape&>(*colliders.at(x(0))->fileShape).lengthIntoFile(real(w.at(1)));
        answer = words(&out, 1);
    } else if (verb == "most") {
        const float out = colliders.at(x(0))->fileShape->mostAtPlace();
        answer = words(&out, 1);
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
