// Round a corner: when only one side of him is stopped he is moved past it, decompiled by hand. docs/link.md, "Round a
// corner".
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "game/collision/line.h"
#include "game/common/game_tables.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/player/player.h"

namespace albw {
namespace player {

namespace {

// What the line meets is asked of his move part, as what he touches is (0x003427A0).
struct Asks final : LineListener {
    explicit Asks(PlayerPart604& p) : part(p) {}
    bool met(const LineAnswer& answer) override {
        TouchContact contact;
        std::memcpy(contact.normal, answer.normal, sizeof contact.normal);
        std::memcpy(contact.at, answer.place, sizeof contact.at);
        contact.m1C = answer.m1C;
        contact.what = answer.kind;
        contact.flags = answer.m24;
        contact.actor = answer.number;
        return part.ask3427A0.invoke(&contact) != 0;
    }
    PlayerPart604& part;
};

float within(float v, float limit) {
    if (v < -limit)
        return -limit;
    if (v > limit)
        return limit;
    return albw_f32_canon(v);
}

}  // namespace

// 0x003405D8
bool PlayerPart604::wayBlocked(const float from[3], const float to[3], int32_t facing) {
    Asks asks(*this);
    LineQuery query;
    query.listener = &asks;
    query.number = player->m2CC;
    query.mask = 0x18;
    query.to = to;
    query.from = from;
    query.gathered = m16C;
    query.m2C = 0.1f;
    query.m30[1] = 0.1f;
    vec3_sub(m1E8, to, from);   // 0x00115C70
    vec3_normalize(m1E8);       // 0x00115DC8
    m16D = uint8_t(facing);
    return gPlayerParts.line(query, 0xFF) != 0;
}

// 0x00341458
void PlayerPart604::roundCorner() {
    if (!touches.count)
        return;
    if (m60[0] == 0.0f && m60[1] == 0.0f && m60[2] == 0.0f)
        return;
    if (ground.flags & 1)
        return;
    float way[3] = {m60[0], m60[1], m60[2]};
    vec3_normalize(way);

    // Only with a wall among what he touches that faces against the way he goes, within 18 degrees or so.
    bool against = false;
    for (int32_t i = 0; i < touches.count && !against; ++i) {
        if (!touches.walls[i])
            continue;
        const float* const n = touches.normals[i];
        const float dot = albw_vfp_mla(albw_vfp_mla(n[0] * way[0], n[1], way[1]), n[2], way[2]);
        against = albw_f32_bits(albw_f32_canon(dot)) > 0xBF733333u;   // under -0.95, by its bits
    }
    if (!against)
        return;

    float sine = 0.0f, cosine = 0.0f;
    angle_table_pair(gameTables().sinCos, &sine, &cosine, *angle);   // 0x00115154
    float limit = 0.08f;
    if ((ground.m04 & 0x80) && ground.kind == 0xC)   // deep water
        limit = 0.02f;
    if ((ground.m04 & 2) && ground.kind == 9)   // ice
        limit = 0.02f;

    // Two lines a unit ahead of him, a unit apart: first from half a unit to one side of him.
    float from[3] = {albw_vfp_mls(place[0], cosine, 0.5f), place[1] + 0.1f, albw_vfp_mla(place[2], sine, 0.5f)};
    float ahead[3], to[3];
    vec3_scale(ahead, way, 1.0f);   // 0x00115D70
    vec3_add(to, from, ahead);      // 0x00115C54
    float past = -1.0f;             // toward the first side: its line met nothing
    if (wayBlocked(from, to, 0)) {
        from[0] = albw_vfp_mla(place[0], cosine, 0.5f);
        from[1] = place[1] + 0.1f;
        from[2] = albw_vfp_mls(place[2], sine, 0.5f);
        vec3_scale(ahead, way, 1.0f);
        vec3_add(to, from, ahead);
        if (wayBlocked(from, to, 0))
            return;
        past = 1.0f;
    }
    const float length = __builtin_sqrtf(albw_vfp_mla(speed[0] * speed[0], speed[2], speed[2]));
    if (past > 0.0f) {
        speed[0] = within(albw_vfp_mla(speed[0], cosine, length), limit);
        speed[2] = within(albw_vfp_mls(speed[2], sine, length), limit);
    } else {
        speed[0] = within(albw_vfp_mls(speed[0], cosine, length), limit);
        speed[2] = within(albw_vfp_mla(speed[2], sine, length), limit);
    }
}

}  // namespace player
}  // namespace albw
