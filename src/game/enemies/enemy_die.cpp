// An enemy (enemy.h): it dies and leaves something (docs/enemies.md, "Dying").
#include "game/enemies/enemy.h"

#include "game/actor/left_things.h"
#include "game/common/not_ported.h"
#include "game/enemies/reactions.h"
#include "game/engine/vec_math.h"
#include "game/graphics/bch_model.h"
#include "game/graphics/model_instance.h"

namespace albw {
namespace enemies {

namespace {

constexpr uint32_t kRows = 25;   // the rows 0x004F499C takes from the enemy's own byte

// 0x004D00E4 for each of the model's materials: its color `which` given `to`'s red, green and blue; how solid it was
// stays.
void colorMaterials(display::ModelInstance& model, int32_t which, const Color& to, uint32_t faultsAt) {
    if (!model.states)   // FIX (A): docs/fixes.md
        originalFaults(faultsAt, "a model with no states: its materials counted through null");
    const uint32_t rgb = uint32_t(to.r) | uint32_t(to.g) << 8 | uint32_t(to.b) << 16;
    for (int32_t i = 0; i < int32_t(model.states->count); ++i) {
        uint32_t* const word = model.stateWord(i, which);
        *word = (*word & 0xFF000000u) | rgb;
    }
}

bool colored(const EnemyParts::Model& part, int32_t always) {
    return (always == 0 && (part.how & EnemyParts::Model::kColored)) || (part.how & EnemyParts::Model::kColoredAlways);
}

void sound(Actor006F64F4& actor, const char* name) { gLeftThingParts.sound(actor, name); }

// The actor's effect of that name, from its first frame (its +0x320's slots).
void effect(Actor006F64F4& actor, const char* name) { gLeftThingParts.effect(actor, name); }

}  // namespace

// 0x004F499C
void Enemy::dyingFrame(int32_t drop) {
    if (drop != 0) {
        const float offset[3] = {0.0f, m854 + 0.5f, 0.0f};
        const int8_t row = int8_t(leaves);
        if (uint32_t(int32_t(row)) < kRows) {
            float place[3];
            vec3_add(place, m3D0, offset);
            leaveThing(*this, place, m3E8, row);
        } else {
            leaveByReaction(*this, offset, m3E8);
        }
    }
    if (record.arg0 == 1)
        markTaken(record);
    m2D7 = 1;
}

// 0x004F8638
void Enemy::dieLeaving(uint8_t what) {
    leaves = what;
    die(0, 0, 0);
}

// 0x004F864C, which runs on into 0x004F8660
void Enemy::dieAgainLeaving(uint8_t what) {
    leaves = what;
    die(0, 0, 1);
}

// 0x004F8660
uint32_t Enemy::die(int32_t leave, int32_t drop, int32_t again) {
    uint32_t first = 0;
    if (!(m5A0 & 0x10) || again != 0) {
        if (m858 != 0)
            deathEffect(m4DC, m894);
        first = 1;
    }
    m5A0 |= 0x10;
    if (again != 0) {
        if (m5A0 & 0x200000) {
            untint();
            m4DC = 8;
        }
    } else {
        m5A0 &= ~0x3000u;
    }
    if (leave != 0)
        dyingFrame(drop);
    return first;
}

// 0x004F9728. The effects are the actor's slots +0x30 (0x002C42D0), +0x34 (0x002C42E0), +0x40 (0x002C42F8) and +0x44
// (0x002C4368), which no kind replaces.
void Enemy::deathEffect(uint32_t how, uint32_t sub) {
    switch (how) {
    case 0:
        effect(*this, "ac_Valley");
        break;
    case 1:
    case 3:
    case 7:
        break;
    case 5:
        sound(*this, "SE_EN_ICE_BREAK");
        effect(*this, "ac_IceBreak");
        break;
    case 6:
        if (sub == 1 || sub == 4) {
            sound(*this, "SE_EN_BREAK_STONE");
            effect(*this, "ac_HammerBreak");
        } else if (sub == 2 || sub == 3) {
            sound(*this, "SE_EN_BREAK_BONE");
            if (sub != 3)
                effect(*this, "ac_HammerBreak");
        }
        break;
    default:
        sound(*this, "SE_EN_DEATH_FX");
        effect(*this, "ac_Break");
        break;
    }
}

// 0x004FD0B4, which runs on into 0x004FD130
void Enemy::untint() {
    m5A0 &= ~0x200000u;
    for (uint32_t i = 0; i < parts.modelCount; ++i) {
        if (display::ModelInstance* const model = parts.models[i].model)
            model->flags = (model->flags | 0x4000u) & ~0x80000u;
    }
    m5A0 &= ~0x200000u;
    parts.uncolor(0);
}

// 0x004FD130
void EnemyParts::uncolor(int32_t always) {
    for (uint32_t i = 0; i < modelCount; ++i) {
        display::ModelInstance* const model = models[i].model;
        if (colored(models[i], always) && model)
            model->flags = (model->flags | 0x4000u) & ~0x10000u;
    }
}

// 0x004FD268, which runs on into 0x004FD348
void Enemy::tint() {
    m5A0 |= 0x200000u;
    for (uint32_t i = 0; i < parts.modelCount; ++i) {
        if (display::ModelInstance* const model = parts.models[i].model) {
            model->flags |= 0x80000u;
            colorMaterials(*model, 0, Reactions::tintFirst(), 0x004FD2DC);
        }
    }
    m5A0 |= 0x200000u;
    parts.color(Reactions::tintSecond(), 0);
}

// 0x004FD348
void EnemyParts::color(const Color& to, int32_t always) {
    const Color copy = to;
    for (uint32_t i = 0; i < modelCount; ++i) {
        display::ModelInstance* const model = models[i].model;
        if (colored(models[i], always) && model) {
            model->flags |= 0x10000u;
            colorMaterials(*model, 1, copy, 0x004FD3CC);
        }
    }
}

}  // namespace enemies
}  // namespace albw
