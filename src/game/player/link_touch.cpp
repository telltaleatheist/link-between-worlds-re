// What each face or actor Link meets is to him (the listeners of his move part), decompiled by hand. docs/link.md, "What
// each thing he meets is to him".
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/common/actors.h"
#include "game/common/not_ported.h"
#include "game/common/way_math.h"
#include "game/engine/vec_math.h"
#include "game/player/link_touch.h"
#include "game/player/player.h"
#include "game/player/state_machine.h"

namespace albw {
namespace player {

namespace {

constexpr uint32_t kKindWater = 7;   // of a contact's kind: the water
constexpr int32_t kSteep = 0x3F733333;   // 0.95, the bits
constexpr int kFlippers = 0x1C;          // his items' +0x98
// The actor kinds at 0x006930A4 and 0x006930C4.
constexpr uint32_t kKind006930A4 = 0x11;
constexpr uint32_t kKind006930C4 = 0x19;

// FIX (A): docs/fixes.md
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something of what Link meets is not there: used through null");
    return *object;
}

// The bits of how far the way points up, as a signed number (the original adds x and z times 0). The 3DS's NaN has no
// sign, and so counts as above every number.
int32_t upness(const float n[3]) {
    const float dot = albw_vfp_mla(albw_vfp_mla(n[0] * 0.0f, n[1], 1.0f), n[2], 0.0f);
    return dot != dot ? 0x7FC00000 : int32_t(albw_f32_bits(dot));
}

// The game's answers: no actor of the sand's two types is ported, so where one would be asked about, it stops.
const SandPatch* gamePatch(uint32_t number) {
    StateMachineHost& host = gameHost();
    FoundActor* const actor = host.actorById(number);
    if (actor && host.isActorType725B28(actor))
        notPorted(0x00725B28);
    return nullptr;
}
const SandTile* gameTile(uint32_t) { notPorted(0x00726388); }

}  // namespace

SandParts gSandParts = {gamePatch, gameTile};

// 0x005373A0
bool sandTileHas(const SandTile& tile, const float at[3]) {
    if (!tile.m48E)
        return false;
    const SandBox* const box = tile.m492 ? tile.m464 : tile.m460;
    if (!box)
        return false;
    // Each test is false of no number.
    return box->min[0] <= at[0] && box->min[2] <= at[2] + 0.0f && box->max[0] >= at[0] - 0.0f &&
           box->max[2] >= at[2] - 0.0f && box->min[1] <= at[1] + 0.0f && box->max[1] >= at[1] - 0.0f;
}

// 0x00145B68
bool sandUnder(const float at[3], uint32_t number) {
    if (number == 0)
        return false;
    const SandPatch* const patch = gSandParts.patch(number);
    if (!patch)
        return false;
    for (int32_t i = 0; i < patch->count; ++i) {
        const uint32_t piece = patch->tiles[i < SandPatch::kRoom ? i : 0];
        const SandTile* const tile = gSandParts.tile(piece);
        if (tile && sandTileHas(*tile, at))
            return true;
    }
    return false;
}

// 0x0052EA80
bool Player::sandNear() const {
    for (const float length : {1.0f, -1.0f}) {
        float way[3];
        way_along(way, m3E8, length);   // 0x004D80A4
        way[1] = -1.5f;
        float at[3];
        vec3_add(at, way, m3D0);   // 0x00115C54
        if (sandUnder(at, m624))
            return true;
    }
    return false;
}

// 0x0038ADC0
void PlayerPart604::Ground::take(const TouchContact& contact, bool fromAbove) {
    const float* const n = contact.normal;
    if (fromAbove) {
        if (!(n[1] <= 0.0f))
            return;
        actor = contact.actor;
        m04 |= 1u << contact.kind();
        kind = uint8_t(contact.surface());
        m20 = 1;
        return;
    }
    if (contact.m1C < m1C)
        return;
    m1C = contact.m1C;
    const bool flat = !(n[0] < -0.001f) && n[0] <= 0.001f && !(n[2] < -0.001f) && n[2] <= 0.001f;
    if (flat) {
        flags |= 0xC;
    } else {
        flags |= 1;
        flags |= (1u << contact.kind()) & 0x78 ? 2 : 4;
        std::memcpy(normal, n, sizeof normal);
    }
    actor = contact.actor;
    m04 |= 1u << contact.kind();
    kind = uint8_t(contact.surface());
    const uint32_t two = (contact.what & 0xB000u) >> 12;
    m01 = uint8_t(two < 4 ? two : 0);
}

// 0x00340470
void PlayerPart604::Touches::add(const TouchContact& contact) {
    const float* const n = contact.normal;
    for (int32_t i = 0; i < count; ++i) {
        const float dot = albw_vfp_mla(albw_vfp_mla(n[0] * normals[i][0], n[1], normals[i][1]), n[2], normals[i][2]);
        // More than 0.95 by its bits, or no number: nothing is added, the actor neither.
        if (dot != dot || int32_t(albw_f32_bits(dot)) > kSteep)
            return;
    }
    const uint32_t kind = contact.kind();
    if (count < kMost) {
        std::memcpy(normals[count], n, sizeof normals[count]);
        walls[count] = contact.flags & 0x2000000 ? 0 : kind == 3 || kind == 4 || kind == 5;
        ++count;
    }
    if (actorCount < kMost) {
        bool known = false;
        for (int32_t i = 0; i < actorCount; ++i)
            known |= actors[i] == contact.actor;
        if (!known)
            actors[actorCount++] = contact.actor;
    }
    if ((contact.flags & 0x4000) || kind == 5)
        mB4 = 1;
}

// 0x003427F8
int32_t PlayerPart604::touched(const TouchContact* told) {
    const TouchContact& contact = *told;
    const float* const n = contact.normal;

    bool known = false;
    for (int32_t i = 0; i < touchedActors.count && !known; ++i)
        known = touchedActors.data[i] == contact.actor;
    if (!known && touchedActors.count < touchedActors.room)
        touchedActors.data[touchedActors.count++] = contact.actor;

    const uint32_t kind = contact.kind(), surface = contact.surface();
    if (kind == 10 || surface == 0x10) {
        m4B8 = 1;
        return 0;
    }
    if (m164 && ((contact.flags & 2) || surface == 0x11 || contact.actor == m538))
        return 0;

    if (kind == kKindWater && surface != 0xC && surface != 6 && surface != 0xB)
        return 0;
    if (kind == 6 && surface != 0x18)
        return 0;

    bool wallish = false;
    if (kind == kKindWater) {
        if (upness(n) < kSteep) {
            if (albw_f32_bits(there(wall, 0x00342968).m04) == 0x3F800000u)
                m534 = uint8_t(surface);
            return 0;
        }
    } else if (kind == 3 || kind == 4 || kind == 5) {
        wallish = upness(n) <= kSteep;
    }

    if (int32_t(albw_f32_bits(n[1])) > 0x3A83126F && !wallish && !m164) {   // above 0.001, by its bits
        ground.take(contact, false);
        m4B9[1] = 1;
        if (!(ground.flags & 2) || (ground.flags & 4)) {
            float& fall = (&there(speed, 0x003429FC))[1];
            fall = fall > 0.0f ? fall : 0.0f;
        }
        if (kind == kKindWater) {
            if (surface == 6)
                return 0;
            if (surface == 0xB)
                m1E0 = 1;
        } else if (kind == 1 && surface == 0x16) {
            m1E0 = 1;
        }
        return 1;
    }

    if (kind == 4) {
        if (surface == 0xB) {
            m16B = 1;
            std::memcpy(m170, n, sizeof m170);
        }
        if (albw_f32_bits(n[1]) > 0xBF733333u) {   // below -0.95
            m165 = 1;
            if (m164 && !(ground.flags & 1) && !(ground.flags & 8) && !m168)
                ground.take(contact, true);
        }
    }

    if (surface == 0x13 && kind != 2) {
        const Player& him = there(player, 0x00342AD4);
        const int16_t state = there(him.m614, 0x00342AD8).current;
        if (state == 0x4E || state == 2)   // HookShotHooked, Jump
            return 0;
        if (him.sandNear())
            return 0;
        m4CC = 1.0f;
        if (m4C0[0] == 0.0f && m4C0[1] == 0.0f && m4C0[2] == 0.0f) {
            std::memcpy(m4C0, n, sizeof m4C0);
        } else {
            const float* const v = &there(speed, 0x00342B4C);
            const float with = albw_vfp_mla(albw_vfp_mla(v[0] * n[0], v[1], n[1]), v[2], n[2]);
            const float kept = albw_vfp_mla(albw_vfp_mla(v[0] * m4C0[0], v[1], m4C0[1]), v[2], m4C0[2]);
            if (with < kept)
                std::memcpy(m4C0, n, sizeof m4C0);
        }
        if (there(him.m614, 0x00342BA4).current == 0x17) {   // DamageBoyoyon
            StateMachineHost& host = gameHost();
            const ActorListEnds* const ends = host.actorListEnds();
            if (host.call5841A8(kKind006930A4, ends->first) != ends->end)
                return 0;
        }
        return 1;
    }

    m4B9[0] = 1;
    touches.add(contact);
    return 1;
}

// 0x003417D8
int32_t PlayerPart604::asked3417D8(const TouchContact* told) {
    const TouchContact& contact = *told;
    const uint32_t kind = contact.kind(), surface = contact.surface();
    // Of water only its surface 0xC, and that with the flippers (0x0052EE94).
    if (kind == kKindWater && (surface != 0xC || there(player, 0x0052EE94).part40C.m28[kFlippers] == 0))
        return 0;
    if ((kind == 1 && surface == 0x16) || kind == 6 || kind == 3 || kind == 4)
        return 0;
    const Actor* const actor = Object00706E20::find(Object00706E20::sInstance, contact.actor);
    if (actor && actor->kind() == kKind006930C4)
        return 0;
    if (contact.at[1] > m1D4[1])
        std::memcpy(m1D4, contact.at, sizeof m1D4);
    return 1;
}

// 0x00342764
int32_t PlayerPart604::asked342764(const TouchContact* told) {
    const TouchContact& contact = *told;
    if (contact.kind() != kKindWater || contact.surface() != 0xC)
        return 0;
    std::memcpy(m1D4, contact.at, sizeof m1D4);
    return 1;
}

}  // namespace player
}  // namespace albw
