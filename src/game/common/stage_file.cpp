// A stage file's rails, and the parts of its entries (stage_file.h), decompiled by hand. docs/stages.md,
// "The game's stage loader".
#include "game/common/stage_file.h"

#include <cstring>

#include "crt/arm_int.h"
#include "game/common/byaml_iter.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/sead/heap.h"

namespace albw {

namespace {

// A rail's or a point's "ARG": four ints, then two floats; what comes before the first of another type is kept.
bool readArgs(int32_t ints[4], float floats[2], const ByamlIter& entry) {
    ByamlIter arg;
    if (!entry.tryGetIterByKey(&arg, "ARG"))   // 0x0069E244
        return false;
    for (int32_t i = 0; i < 4; ++i)
        if (!arg.tryGetIntByIndex(&ints[i], i))
            return false;
    for (int32_t i = 0; i < 2; ++i)
        if (!arg.tryGetFloatByIndex(&floats[i], 4 + i))
            return false;
    return true;
}

RailLink* makeLink(int32_t rail, int32_t point) {
    RailLink* const link = game_new<RailLink>();
    if (link) {
        link->rail = rail;
        link->point = point;
    }
    return link;
}

}  // namespace

// 0x0027BA50
bool readPlace(float scale[3], float rotation[3], float position[3], const ByamlIter& entry) {
    ByamlIter srt;
    if (!entry.tryGetIterByKey(&srt, "SRT"))   // 0x0027BAF4
        return false;
    float v[9] = {};   // FIX (A): the original's is not cleared (docs/fixes.md)
    for (int32_t i = 0; i < 9; ++i)
        srt.tryGetFloatByIndex(&v[i], i);
    std::memcpy(scale, &v[0], 3 * sizeof(float));
    std::memcpy(rotation, &v[3], 3 * sizeof(float));
    std::memcpy(position, &v[6], 3 * sizeof(float));
    return true;
}

// 0x0027ACA4
bool Placement::readNumbers(const ByamlIter& entry) {
    ByamlIter list;
    if (!entry.tryGetIterByKey(&list, "ARG"))   // 0x0027AE14
        return false;
    int32_t v[13];
    for (int32_t i = 0; i < 13; ++i)
        if (!list.tryGetIntByIndex(&v[i], i))
            return false;
    if (!list.tryGetFloatByIndex(&arg13, 13))
        return false;
    arg0 = uint16_t(v[0]);
    arg1 = uint16_t(v[1]);
    arg2 = uint16_t(v[2]);
    arg3 = uint16_t(v[3]);
    arg4 = uint8_t(v[4]);
    arg5 = uint8_t(v[5]);
    arg6 = uint16_t(v[6]);
    arg7 = uint16_t(v[7]);
    arg8 = uint8_t(v[8]);
    arg9 = uint8_t(v[9]);
    arg10 = uint16_t(v[10]);
    arg11 = uint16_t(v[11]);
    arg12 = uint16_t(v[12]);
    if (!entry.tryGetIterByKey(&list, "FLG"))   // 0x0069E224
        return false;
    for (int32_t i = 0; i < 4; ++i)
        if (!list.tryGetIntByIndex(&v[i], i))
            return false;
    onBank = uint8_t(v[0]);
    offBank = uint8_t(v[1]);
    onFlag = uint16_t(v[2]);
    offFlag = uint16_t(v[3]);
    return true;
}

// 0x0027B58C
bool Placement::readLinks(const ByamlIter& entry) {
    ByamlIter list;
    if (!entry.tryGetIterByKey(&list, "LNK"))   // 0x0027B67C
        return false;
    int32_t n = list.getSize();
    if (n > kMostLinks)
        n = kMostLinks;
    if (n == 0)
        return true;
    linkCount = uint8_t(n);
    for (int32_t i = 0; i < n; ++i) {
        ByamlIter part;
        if (!list.tryGetIterByIndex(&part, i))
            return false;
        int32_t v = 0;   // not cleared between the three
        for (int32_t k = 0; k < 3; ++k) {
            part.tryGetIntByIndex(&v, k);
            links[i].v[k] = int16_t(v);
        }
    }
    return true;
}

// 0x0027B680
bool Placement::readRails(const ByamlIter& entry) {
    ByamlIter list;
    if (!entry.tryGetIterByKey(&list, "RIL"))   // 0x0069E220
        return false;
    int32_t n = list.getSize();
    if (n > kMostRails)
        n = kMostRails;
    if (n == 0) {
        rails[0] = {-1, -1};
        return true;
    }
    railCount = uint8_t(n);
    for (int32_t i = 0; i < n; ++i) {
        ByamlIter part;
        if (!list.tryGetIterByIndex(&part, i)) {
            rails[i] = {-1, -1};
            return false;
        }
        int32_t rail = 0, value = 0;
        if (!part.tryGetIntByIndex(&rail, 0))
            continue;
        if (!part.tryGetIntByIndex(&value, 1))
            return false;
        rails[i] = {rail, value};
    }
    if (n < kMostRails)
        rails[n] = {-1, -1};
    return true;
}

// 0x00279BDC
bool StageRails::readFile(const uint8_t* file, uint32_t size, const float origin[3]) {
    return read(ByamlIter(file, size), origin);
}

// 0x0027A604
bool StageRails::read(const ByamlIter& stage, const float origin[3]) {
    ByamlIter list;
    if (!stage.tryGetIterByKey(&list, "Rails"))   // 0x0027A9B8
        return true;
    const int32_t n = list.getSize();
    if (n <= 0)
        return true;
    int32_t greatest = 0;
    for (int32_t i = 0; i < n; ++i) {
        ByamlIter entry;
        int32_t number = 0;
        if (!list.tryGetIterByIndex(&entry, i) || !entry.tryGetIntByKey(&number, "UNQ"))   // 0x0027A9C0
            return false;
        if (number > greatest)
            greatest = number;
    }
    if (greatest >= 0x3FFFFFFF)   // FIX (A): docs/fixes.md. The list's size in bytes wraps, and no heap has room for the rails.
        originalFaults(0x0027A768, "a rail's number past every heap: the last there is room for written through null");
    allocBuffer(greatest + 1, nullptr, 4);

    int32_t made = 0;
    for (int32_t i = 0; i < n; ++i) {
        ByamlIter entry;
        list.tryGetIterByIndex(&entry, i);
        int32_t number = 0;
        entry.tryGetIntByKey(&number, "UNQ");
        // Up to its own number, and past every other when that one is taken: the numbers must rise in the file.
        Rail* rail;
        do {
            rail = game_new<Rail>();
            pushBack(rail);
            if (!rail)   // FIX (A): docs/fixes.md
                originalFaults(0x0027A768, "no room for a rail: its number written through null");
            rail->index = made;
            made = albw_s32_add(made, 1);
        } while (rail->index != number);

        bool ring = false;
        if (entry.tryGetBoolByKey(&ring, "RNG"))   // 0x0027A9C4
            rail->ring = ring;
        readArgs(rail->args, rail->floatArgs, entry);
        ByamlIter points;
        if (!entry.tryGetIterByKey(&points, "PNT"))   // 0x0027A9CC
            return false;
        const int32_t count = points.getSize();
        rail->points.allocBuffer(count, nullptr, 4);
        for (int32_t j = 0; j < count; ++j) {
            ByamlIter part;
            if (!points.tryGetIterByIndex(&part, j)) {
                rail->points.freeBuffer();   // the points made stay in the heap, in no list
                break;
            }
            RailPoint* const p = game_new<RailPoint>(i, j);
            rail->points.pushBack(p);
            float scale[3], rotation[3], position[3];
            if (!readPlace(scale, rotation, position, part))
                return false;
            if (!p)   // FIX (A): docs/fixes.md
                originalFaults(0x0027A98C, "no room for a rail's point: its scale written through null");
            std::memcpy(p->scale, scale, sizeof scale);
            std::memcpy(p->rotation, rotation, sizeof rotation);
            vec3_add(p->position, position, origin);
            p->self = {rail->index, j};
            p->rail = rail;
            if (!readArgs(p->args, p->floatArgs, part))
                return false;

            float handles[6] = {};
            ByamlIter ctl;
            if (part.tryGetIterByKey(&ctl, "CTL"))   // 0x0069E240
                for (int32_t k = 0; k < 6; ++k)
                    if (!ctl.tryGetFloatByIndex(&handles[k], k))
                        return false;
            vec3_add(p->handles[0], &handles[0], origin);
            vec3_add(p->handles[1], &handles[3], origin);

            ByamlIter links;
            if (!part.tryGetIterByKey(&links, "LNK"))   // 0x0069E23C
                return false;
            int32_t linkCount = links.getSize();
            if (linkCount > p->links.ptrNumMax)
                linkCount = p->links.ptrNumMax;
            for (int32_t k = 0; k < linkCount; ++k) {
                ByamlIter to;
                int32_t toRail = 0, toPoint = 0;
                if (!links.tryGetIterByIndex(&to, k) || !to.tryGetIntByIndex(&toRail, 0) || !to.tryGetIntByIndex(&toPoint, 1))
                    return false;
                RailLink* const link = makeLink(toRail, toPoint);
                // The original steps on by a whole list (0x1C bytes) for each link, where each should go to `links`:
                // the second goes to `back`, the third to `next`, which has no room yet.
                if (k == 0)
                    p->links.pushBack(link);
                else if (k == 1)
                    p->back.pushBack(link);
                else if (k == 3)   // FIX (A): docs/fixes.md
                    originalFaults(0x0027AC0C, "a point's fourth link: the original takes the bytes past the point for a list");
            }
        }
    }
    join();
    return true;
}

RailPoint* StageRails::pointOf(const RailLink& link, uint32_t at) const {
    const Rail* const rail = uint32_t(link.rail) < uint32_t(ptrNum) ? this->at(link.rail) : nullptr;
    if (!rail)   // FIX (A): docs/fixes.md
        originalFaults(at, "a link to a rail the stage has not: its points read through null");
    return uint32_t(link.point) < uint32_t(rail->points.ptrNum) ? rail->points.at(link.point) : nullptr;
}

void StageRails::findPoints(sead::PtrArray<RailPoint>& out, const RailLinks& links, uint32_t atLink, uint32_t atRail) const {
    const int32_t n = links.ptrNum;
    out.allocBuffer(n, nullptr, 4);
    for (int32_t i = 0; i < n; ++i) {
        const RailLink* const link = links.at(i);
        if (!link)   // FIX (A): docs/fixes.md
            originalFaults(atLink, "no room for a link between points: read through null");
        out.pushBack(pointOf(*link, atRail));
    }
}

// 0x0027B0F0
void StageRails::join() {
    // The file's links: a link back at each point one goes to. It names that point itself, not the one it comes from.
    for (int32_t i = 0; i < ptrNum; ++i) {
        const Rail& rail = *at(i);
        if (!rail.points.ptrs)
            continue;
        for (int32_t j = 0; j < rail.points.ptrNum; ++j) {
            const RailLinks& links = rail.points.at(j)->links;
            for (int32_t k = 0; k < links.ptrNum; ++k) {
                if (!links.at(k))   // FIX (A): docs/fixes.md
                    originalFaults(0x0027B16C, "no room for a point's link: read through null");
                RailPoint* const to = pointOf(*links.at(k), 0x0027B184);
                RailLink* const link = game_new<RailLink>();
                if (!to)   // FIX (A): docs/fixes.md
                    originalFaults(link ? 0x0027B1B0 : 0x0027B1BC, "a link to a point its rail has not: read through null");
                if (link)
                    *link = to->self;
                to->back.pushBack(link);
            }
        }
    }
    // The points of each rail, one after the other.
    for (int32_t i = 0; i < ptrNum; ++i) {
        const Rail& rail = *at(i);
        if (!rail.points.ptrs)
            continue;
        const int32_t n = rail.points.ptrNum;
        for (int32_t j = 1; j < n; ++j) {
            RailPoint* const before = rail.points.at(j - 1);
            RailPoint* const after = rail.points.at(j);
            after->back.pushBack(makeLink(before->self.rail, before->self.point));
            before->links.pushBack(makeLink(after->self.rail, after->self.point));
        }
        if (n == 0)   // FIX (A): docs/fixes.md
            originalFaults(0x0027B334, "a rail with room for points and none: its first marked through null");
        RailPoint* const first = rail.points.at(0);
        RailPoint* const last = rail.points.at(n - 1);
        first->first = 1;
        last->last = 1;
        if (rail.ring) {
            last->links.pushBack(makeLink(rail.index, first->self.point));
            first->back.pushBack(makeLink(rail.index, last->self.point));
        }
    }
    for (int32_t i = 0; i < ptrNum; ++i) {
        const Rail& rail = *at(i);
        if (!rail.points.ptrs)
            continue;
        for (int32_t j = 0; j < rail.points.ptrNum; ++j) {
            RailPoint& p = *rail.points.at(j);
            findPoints(p.next, p.links, 0x0027B478, 0x0027B490);
            findPoints(p.prev, p.back, 0x0027B514, 0x0027B52C);
        }
    }
}

}  // namespace albw
