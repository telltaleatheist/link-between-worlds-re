// Parts that hold the same layout, drawn by the first of them (docs/startup-world.md, "Parts drawn together"): which panes of each show, how far
// each is from the first, and every picture of the first drawn once for each.
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/heart_row.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/engine/vec_math.h"
#include "game/graphics/drawer_told.h"
#include "game/layout/draw.h"
#include "game/layout/pane_walk.h"

namespace nw {
namespace lyt {

int8_t& ShownWalk::at(int32_t i) {
    i += start;
    return ring[i >= room ? i - room : i];
}

// 0x0067F578
void ShownWalk::run(Pane& root) {
    walkTree(root,
             [this](Pane& p) {
                 int8_t shows = (p.flags & 1) && p.globalAlpha != 0;
                 if (shows && num != 0)
                     shows = num < 0 ? ring[0] : at(num - 1);
                 if (num < room)
                     at(num++) = shows;
                 if (int32_t(out->num) < int32_t(out->max))
                     out->bytes[out->num++] = uint8_t(shows);
                 return true;
             },
             [this](Pane&) {
                 if (num > 0)
                     --num;
             });
}

namespace {

// What the walk over the first part calls for each pane that shows (0x18 bytes on 0x005036A0's stack, vtable 0x0069C614): text and windows are
// drawn for the first alone.
struct BatchVisitor final : DrawVisitor {
    BatchVisitor(uint32_t* commands_, albw::Object70B800Matrices* info_, albw::FontDrawer* drawer_, const albw::PartsBatch* batch_)
        : DrawVisitor(commands_, info_, drawer_), batch(batch_) {}
    // Slot +0x08 (0x004373AC)
    bool picture(Picture& p) override {
        if (p.globalAlpha != 0)
            commands = drawer->pictureOfEach(commands, p, *batch, index, *info);
        return !(p.flags & 2) || p.alpha != 0;
    }
    // Slot +0x14 (0x0043738C)
    bool parts(Parts& p) override { return !(p.flags & 2) || p.alpha != 0; }

    uint32_t index = 0;              // +0x10: the panes come to before this one
    const albw::PartsBatch* batch;   // +0x14
};

}  // namespace
}  // namespace lyt
}  // namespace nw

namespace albw {

// 0x002325F8. FIX (A): a part more than there was room for goes to address 0 in the original.
void PartsBatch::measure() {
    drawnNum = 0;
    if (!first || others.ptrNum == 0)
        return;
    const float from[3] = {first->mtx[3], first->mtx[7], first->mtx[11]};
    for (int32_t i = 0; i < others.ptrNum; ++i) {
        if (drawnNum >= drawnMax)
            originalFaults(0x00232688, "no room for how far a part is from the first");
        const float* const m = static_cast<const nw::lyt::GameParts*>(others.ptrs[i])->mtx;
        const float place[3] = {m[3], m[7], m[11]};
        vec3_sub(drawn[drawnNum++].away, place, from);   // 0x00115C70
    }
}

// 0x0023256C. FIX (A): with no such part, or no room for what shows or for how far it is, the original reads through null.
bool PartsBatch::placeOther(float mtx[12], uint32_t i, uint32_t pane) const {
    if (i >= uint32_t(others.ptrNum))
        originalFaults(0x00232584, "a part drawn with others past the last");
    const nw::lyt::GameParts::Shown& shown = static_cast<const nw::lyt::GameParts*>(others.ptrs[i])->shown;
    if (!shown.bytes)
        originalFaults(0x00232598, "a part drawn with others that had no room for which panes show");
    if (shown.bytes[pane < shown.num ? pane : 0] == 0)
        return false;
    if (!drawn)
        originalFaults(0x002325C0, "how far a part is from the first read through null");
    const float* const away = drawn[i < uint32_t(drawnNum) ? i : 0].away;
    mtx[3] = mtx[3] + away[0];
    mtx[7] = mtx[7] + away[1];
    mtx[11] = mtx[11] + away[2];
    return true;
}

// 0x005036A0. A pane that is left out counts, but those under it don't, though each part's `shown` has a byte for them. FIX (A): with no batch
// or no first the original reads through null.
uint32_t* FontDrawer::batch(uint32_t* commands, PartsBatch* parts, Object70B800Matrices& info) {
    if (!parts)
        originalFaults(0x00232600, "a part that draws for others with no list of them");
    parts->measure();
    if (!parts->first)
        originalFaults(0x005036E4, "parts drawn together with none to draw for them");
    nw::lyt::BatchVisitor visitor(commands, &info, this, parts);
    nw::lyt::walkTree(*parts->first,
                      [&](nw::lyt::Pane& p) {
                          const bool under = (p.flags & 1) && p.accept(visitor);   // slot +0x44
                          ++visitor.index;
                          return under;
                      },
                      [](nw::lyt::Pane&) {});
    return visitor.commands;
}

// 0x00503388: a picture of the first part, then the same moved to where each other part is. All of it but the place is the first's: its
// size, turn, material, colors and alpha.
uint32_t* FontDrawer::pictureOfEach(uint32_t* commands, nw::lyt::Picture& p, const PartsBatch& parts, uint32_t pane, Object70B800Matrices& info) {
    using namespace drawer_told;
    // Every part's picture is told by its part and the pane's number in it, the first's too: which of them is first changes.
    const auto fromPart = [&](const nw::lyt::Pane* part) {
        if (told)
            from = {Source::Pane, told->object(part), pane};
    };
    fromPart(parts.first);
    commands = addPicture(commands, p, info);
    const float colors = m5FC[3];
    const bool fourColors = albw_f32_bits_s(colors) > 0x3F800000;   // the row its corners' colors start in, else one alpha for all
    float corners[4][4];
    if (fourColors)
        std::memcpy(corners, uniforms[albw_f32_to_s32(colors)], sizeof corners);
    const int32_t others = parts.others.ptrNum;
    for (int32_t i = 0; i < others; ++i) {
        float mtx[12];
        std::memcpy(mtx, info.m74, sizeof mtx);
        if (!parts.placeOther(mtx, uint32_t(i), pane))
            continue;
        fromPart(static_cast<const nw::lyt::GameParts*>(parts.others.ptrs[i]));
        commands = reserve(commands, 1, 7, 0, true);
        addMatrix(mtx);
        m5FC[3] = colors;
        if (fourColors) {
            m5FC[3] = float(colorRow);
            std::memcpy(uniforms[colorRow], corners, sizeof corners);
            colorRow = uint8_t(colorRow + 4);
        }
        appendVertex();   // 0x0041F5E4
    }
    return commands;
}

}  // namespace albw
