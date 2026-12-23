// The lights' step of the game's frame (object_0070bb18.h), decompiled by hand (docs/render-task.md, "The lights'
// step").
#include "crt/arm_arith.h"
#include "game/app/engine_singleton.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/calc_parts.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/light_block.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/render_singleton.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

using albw_ctr::putLe32;

// 0x00522E00. FIX (A): with no lights they are read through null (docs/fixes.md).
uint32_t Object70BB18::colorSetNumber(const Object70BB18* lights) {
    if (!lights)
        originalFaults(0x00522E00, "no lights: their number read through null");
    return lights->mF74 && lights->mF74->sets[0] ? lights->mF74->sets[0]->m04 : 0;
}

namespace {

constexpr int32_t kRows = 0x33;
constexpr uint32_t kLightBytes = 0x278;

// A color of four floats as the GPU takes it, red in the low byte.
uint32_t packed(const float c[4]) {
    uint32_t word = 0;
    for (int i = 0; i < 4; ++i)
        word |= uint32_t(albw_f32_to_u8(c[i] * 255.0f)) << (8 * i);
    return word;
}

}  // namespace

// 0x001B74C0
void Object70BB18Entry::step() {
    if (fading && frames <= count) {
        fading = 0;
    } else if (fading) {
        ++count;
        const float way = display::fadeShare(count, frames, share);
        for (LightColorSet* const set : sets) {
            if (!set || !set->m14 || !set->m00)
                continue;
            display::LightList& list = *set->m00;
            for (int32_t i = 0; i < list.items.ptrNum; ++i) {
                display::LightInstance* const light = list.at(i);
                if (!light)   // FIX (A): the original reads through null
                    originalFaults(0x001B75A0, "a color set's light that is null: its source read through null");
                light->moveToward(light->source, false, way);   // 0x002FEC08
            }
            display::mixColors(set->colors[0], set->colors[0], set->colors[1], way);   // 0x0049C154
            list.flags |= 2;
        }
    }
    if (m24)
        m24->step();
    if (!m20)
        return;
    m20->step();
    if (m35 && sets[3])
        sets[3]->m14 = m20->level != 0;
}

void Object70BB18::giveRow(int32_t row, const float left[12], const float right[12]) {
    const LightColorSet& c = colors284[row];
    uint8_t* const light = buffers.lights + kLightBytes * uint32_t(row);
    putLe32(light + 0x168, 0);
    putLe32(light + 0x16C, 0);
    uint32_t place = 0;
    if (c.m17)
        for (display::LightCtrl* const k : lights) {
            if (!k)
                originalFaults(0x0026FB7C, "a light never made: its +0x70 read through null");
            if (k->give(buffers, uint16_t(row), uint16_t(place), left, right))   // 0x0026FB60
                ++place;
        }
    const float center[3] = {c.m08, c.m0C, c.m10};
    c.m00->give(buffers, row, place, center, left, right, c.m14 != 0);   // 0x00270D04
}

// 0x0016B990. FIX (A): as step's.
void Object70BB18::giveLastRows(Object70BB18* self, const float left[12], const float right[12]) {
    if (!self)
        originalFaults(0x0016B9A4, "no light singleton: its +0xFA7 read through null");
    if (self->mFA7) {
        self->mFAB = 0;
        return;
    }
    if (!self->buffers.table)
        originalFaults(0x0016B9EC, "no light table: its rows read through null");
    for (int32_t i = 0x30; i < kRows; ++i) {
        LightColorSet& c = self->colors284[i];
        display::clearLightTableRow(self->buffers, uint32_t(i));
        if (c.m00)
            self->giveRow(i, left, right);
        c.m15 = 0;
        c.m16 = 0;
    }
    display::writeLightTableCommands(self->buffers);   // 0x003FA6B0
    self->mFAB = 1;
}

// 0x0016C058. FIX (A): as step's.
void Object70BB18::giveLastRowsFor(Object70BB18* self, const float view[12]) {
    if (!self)
        originalFaults(0x0016C068, "no light singleton: its +0xFA7 read through null");
    if (self->mFA7)
        return;
    for (int32_t i = 0x30; i < kRows; ++i) {
        LightColorSet& c = self->colors284[i];
        if (c.m00) {
            uint8_t* const light = self->buffers.lights + kLightBytes * uint32_t(i);
            putLe32(light + 0x168, 0);
            putLe32(light + 0x16C, 0);
            const float center[3] = {c.m08, c.m0C, c.m10};
            c.m00->giveFor(self->buffers, i, 0, center, view, c.m14 != 0);   // 0x00270A78
        }
        c.m15 = 0;
        c.m16 = 0;
    }
}

// 0x0016AA24. FIX (A): as step's.
void Object70BB18::endLayers(Object70BB18* self) {
    if (!self)
        originalFaults(0x0016AA30, "no light singleton: its lights read through null");
    for (int32_t i = 0; i < kRows; ++i) {
        self->buffers.lights[kLightBytes * uint32_t(i)] &= 0xFE;
        if (display::LightList* const list = self->colors284[i].m00) {
            list->flags &= 0xFD;
            list->m51 = 0;
        }
    }
    self->mFA4 = 0;
}

void Object70BB18::waitForTable(Object70BB18* self) {
    uint32_t record = 0;
    gpu::query(0x203, &record);
    if (!self || !self->buffers.table)   // FIX (A)
        originalFaults(self ? 0x00132830 : 0x00132828, "no light table: its list in use read through null");
    const display::LightBlock b = display::LightBlock::of(self->buffers);
    const uint32_t lists = b.base3ds + uint32_t(self->buffers.table - self->buffers.block) + 8;
    b.put32(lists + 0x20 * albw_ctr::le32(self->buffers.table + 0x48) + 0x18, record, 0x00132838);
    gpu::setRecordFlag(int32_t(record));   // 0x005FFBDC
}

// 0x0016B6A4
void Object70BB18::turnTable() {
    uint8_t* const t = buffers.table;
    if (!t)   // FIX (A)
        originalFaults(0x0016B6A8, "no light table: its list in use read through null");
    uint32_t next = albw_ctr::le32(t + 0x48) + 1;
    if (next >= 2)
        next = 0;
    putLe32(t + 0x48, next);
    t[8 + 0x20 * next + 0x1C] = 0;
    putLe32(t + 8 + 0x20 * next + 0x10, 0);
    putLe32(t + 8 + 0x20 * next + 0x14, 0);
}

// 0x0016AAAC. FIX (A): with no singleton, engine singleton, light or color set's list the original reads or writes
// through null (docs/fixes.md).
void Object70BB18::calc(Object70BB18* self, const float left[12], const float right[12]) {
    if (!self)
        originalFaults(0x0016AAD0, "no light singleton: its +0xFA6 written through null");
    self->step(left, right);
}

void Object70BB18::step(const float left[12], const float right[12]) {
    mFA6 = 0;
    EngineSingleton* const engine = EngineSingleton::sInstance;
    if (mFA8 || mFA7 || !mF74) {
        mFAB = 0;
        return;
    }
    if (!engine)
        originalFaults(0x0016AB04, "no engine singleton: its +0x28 read through null");
    if (!engine->m28) {
        mFAB = 0;
        return;
    }
    display::AssetSingleton* const assets = display::AssetSingleton::sInstance;
    if (!assets)
        originalFaults(0x0027324C, "no asset singleton: its environments' count read through null");
    assets->changeArea(1);   // 0x00273210
    for (LightColorSet& c : colors284)
        c.m15 = 1;
    if (!engine->m22) {
        for (display::LightCtrl* const light : lights) {
            if (!light)
                originalFaults(0x0026F920, "a light never made: its +0x70 read through null");
            light->step();   // 0x0026F910
            if (light->m71)
                mFA6 = 1;
        }
        for (int32_t i = 0; i < m90; ++i)
            m98[i]->step();   // 0x001B74C0
    }
    for (int32_t i = 0; i < kRows; ++i) {
        LightColorSet& c = colors284[i];
        display::clearLightTableRow(buffers, uint32_t(i));
        if (!c.m00 || !c.m15)
            continue;
        uint8_t* const light = buffers.lights + kLightBytes * uint32_t(i);
        putLe32(light + 0x234, c.m14 ? packed(c.colors[0]) : 0xFF000000u);
        if ((c.m00->flags & 2) || c.m16 || mFA4)
            light[0] |= 1;
        giveRow(i, left, right);
        c.m15 = 0;
        c.m16 = 0;
    }
    display::writeLightTableCommands(buffers);   // 0x003FA6B0
    mFA9 = 0;
    mFAA = 0;
    mFAB = 1;
    mF78 = 0;
    // How much the first light of the set in use looks along the camera, but for three of Link's states.
    const Object0070FB60* const link = Object0070FB60::sInstance;
    if (!link || link->part28Not1() || link->part14Is67() || link->part14Is68To6A())
        return;
    const float* const view = display::RenderSingleton::sInstance->stereoSets[0]->usedCamera().view;   // 0x0051E6AC
    const uint32_t number = colorSetNumber(this);
    const display::LightList* const list = colors284[number < uint32_t(kRows) ? number : 0].m00;
    if (!list)
        originalFaults(0x0016AEC8, "a color set with no lights: their count read through null");
    const display::LightInstance* const first = list->at(0);
    if (!first)
        originalFaults(0x0016AEDC, "a color set's list with no light: its direction read through null");
    float along = view[2] * first->floatAt(0x40);
    along = albw_vfp_mla(along, view[6], first->floatAt(0x44));
    along = albw_vfp_mla(along, view[10], first->floatAt(0x48));
    mF88 = along;
}

}  // namespace albw
