// The 3D engines' update of a sound's AmbientParam (sound_parts.h; docs/sound.md, "The 3D update"), decompiled by hand.
// The compares are the VFP's (crt/arm_arith.h), a multiply-add is a product rounded and then a sum, and the float
// library's functions are the game's own (crt/arm_mathf.h).
#include <cmath>
#include <cstddef>

#include "../../crt/arm_arith.h"
#include "../../crt/arm_mathf.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_cameras.h"
#include "game/sound/sound_parts.h"
#include "game/sound/sound_system.h"

namespace albw {
namespace sound {

namespace {

float bitsFloat(uint32_t b) { return albw_f32_from_bits(b); }

// A result of the VFP's arithmetic: its NaN is always the default one (arm_float.h).
float vfp(float x) { return albw_f32_canon(x); }

// A listener from its place in the manager's ring (its +0x64).
const Params10C5EC& listenerOf(const Ring* link) {
    return *reinterpret_cast<const Params10C5EC*>(reinterpret_cast<const char*>(link) - offsetof(Params10C5EC, link));
}

// `current` moved toward `target` by `step` when the difference's bits are above `up` (as signed words) or `down` (as
// unsigned words, a negative difference larger than the step); else `target`.
float chase(float current, float target, float step, uint32_t up, uint32_t down) {
    const float difference = vfp(target - current);
    if (albw_f32_bits_s(difference) > int32_t(up))
        return vfp(current + step);
    if (albw_f32_bits(difference) > down)
        return vfp(current - step);
    return target;
}

// A distance along one axis with `spread` taken off toward 0, and 0 inside it (0x00256C68 to 0x00256CD4).
float beyondSpread(float v, float spread) {
    if (albw_fcmp_hs(v, 0.0f))
        return albw_fcmp_lt(spread, v) ? v - spread : 0.0f;
    return albw_fcmp_lt(v, -spread) ? v + spread : 0.0f;
}

float length3(const float* v) {
    return std::sqrt(albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]));
}

}  // namespace

// 0x00409940
void distanceVolume(const Part10C51C& m, const Params10C5EC& l, const Sound3DParam& arg, float distance,
                    float* volume, int32_t* priority) {
    float v = 1.0f;
    if (!albw_fcmp_le(distance, l.m4C)) {
        if (arg.curve == 1) {
            v = albw_crt::powf(arg.ratio, (distance - l.m4C) / l.m50);
        } else if (arg.curve == 2) {
            v = vfp(albw_vfp_mls(1.0f, (distance - l.m4C) / l.m50, 1.0f - arg.ratio));
            if (albw_fcmp_lo(v, 0.0f))
                v = 0.0f;
        }
    }
    *volume = v;
    *priority = int32_t(0u - uint32_t(albw_f32_to_s32((1.0f - v) * float(int32_t(m.m1C)))));
}

// 0x0040C650
float lineAt(float x, float x0, float x1, float y0, float y1) {
    if (albw_fcmp_eq(x0, x1))
        return (y0 + y1) * 0.5f;
    const float across = albw_vfp_mls(x0 * y1, x1, y0);
    const float d = x0 - x1;
    return ((y0 - y1) * x) / d + across / d;
}

// 0x00409838
void placeAngle(const float* place, float* angle, float* reach, float distance, float near) {
    float x = 0.0f;
    float z = 0.0f;
    if (!albw_fcmp_eq(distance, 0.0f)) {
        float px = place[0];
        float pz = place[2];
        const float flat = std::sqrt(albw_vfp_mla(albw_vfp_mla(px * px, 0.0f, 0.0f), pz, pz));
        if (!albw_fcmp_le(flat, near)) {
            const float k = near / flat;
            px = k * px;
            pz = k * pz;
        }
        const float r = std::sqrt(albw_vfp_mla(albw_vfp_mla(px * px, 0.0f, 0.0f), pz, pz));
        x = (place[0] * r) / distance;
        z = (place[2] * r) / distance;
    }
    *angle = albw_crt::atan2f(x, -z);
    *reach = std::sqrt(albw_vfp_mla(albw_vfp_mla(x * x, 0.0f, 0.0f), z, z)) / near;
}

// 0x00409610. The angles' edges: -pi, -c, -pi/2, -b, b, pi/2, c, pi (as the code's own constants).
void panForPlace(const float* place, float* pan, float* span, float near, float distance, float width, float a,
                 float b, float c) {
    float angle;
    float reach;
    placeAngle(place, &angle, &reach, distance, near);
    const float one = 1.0f;
    const float halfPi = bitsFloat(0x3FC90FDBu);
    float side;    // s17: left to right
    float front;   // s16: front to back
    if (albw_fcmp_lo(angle, -b)) {
        side = lineAt(angle, bitsFloat(0xC0490FDBu), -b, 0.0f, -one);
        front = one;
    } else if (albw_f32_bits(angle) > 0xBFC90FDBu) {   // below -pi/2, compared as words
        side = -one;
        front = lineAt(angle, -b, -halfPi, one, 0.0f);
    } else if (albw_fcmp_lo(angle, -a)) {
        side = -one;
        front = lineAt(angle, -halfPi, -a, 0.0f, -one);
    } else if (albw_fcmp_lo(angle, a)) {
        front = -one;
        side = lineAt(angle, -a, a, -one, one);
    } else if (albw_f32_bits_s(angle) < int32_t(0x3FC90FDBu)) {
        side = one;
        front = lineAt(angle, a, halfPi, -one, 0.0f);
    } else if (albw_fcmp_lo(angle, b)) {
        side = one;
        front = lineAt(angle, halfPi, b, 0.0f, one);
    } else {
        side = lineAt(angle, b, bitsFloat(0x40490FDBu), one, 0.0f);
        front = one;
    }
    const float middle = (albw_crt::cosf(a) + albw_crt::cosf(b)) * 0.5f;
    const float spread = middle / (middle - albw_crt::cosf(b));
    *pan = vfp((side * width) * reach);
    *span = vfp(albw_vfp_mla((front * width) * reach, spread, one - reach) + one + c);
}

// 0x00409A00
void listenerPan(const Part10C51C& m, const Params10C5EC& l, const Sound3DParam& arg, const float* angles, float* pan,
                 float* span) {
    float place[3];
    mtx34_transform_point(place, l.m00, arg.position);
    panForPlace(place, pan, span, l.m48, length3(place), m.m20, angles[0], angles[1], angles[2]);
}

// 0x00409A64
float dopplerPitch(const Part10C51C& m, const Params10C5EC& l, const Sound3DParam& arg, const float* toSound,
                   float distance) {
    const float most = m.m24;
    if (albw_fcmp_eq(most, 0.0f))
        return 1.0f;
    float d[3] = {toSound[0], toSound[1], toSound[2]};
    const bool away = !albw_fcmp_le(distance, 0.0f);
    if (away) {
        const float k = 1.0f / distance;
        d[0] *= k;
        d[1] *= k;
        d[2] *= k;
    }
    const float scale = float(uint32_t(arg.m29)) * bitsFloat(0x3D000000u);   // a 32nd
    float source;
    float listener;
    if (away) {
        source = -albw_vfp_mla(albw_vfp_mla(d[0] * arg.step[0], d[1], arg.step[1]), d[2], arg.step[2]);
        listener = -albw_vfp_mla(albw_vfp_mla(d[0] * l.m00[15], d[1], l.m00[16]), d[2], l.m00[17]);
    } else {
        source = -length3(arg.step);
        listener = length3(&l.m00[15]);
    }
    listener = listener * scale;
    source = source * scale;
    if (albw_fcmp_gt(listener, most))
        return 0.0f;
    if (albw_fcmp_ge(source, most))
        return bitsFloat(0x477FFF00u);   // 65535
    return vfp((most - listener) / (most - source));
}

// 0x004098FC
float distanceFilter(const Params10C5EC& l, float distance) {
    if (albw_fcmp_le(distance, l.m4C))
        return 0.0f;
    float f = vfp(((distance - l.m4C) / l.m50) * l.m58);
    if (albw_fcmp_gt(f, l.m5C))
        f = l.m5C;
    return f;
}

// 0x0068B070 (a no-op, then 0x0068B074). The edges are 2^-23 and its negative (0x0068B12C).
int32_t linePlane(const float* ray, const float* plane, float* t) {
    const float tiny = bitsFloat(0x34000000u);
    const float facing = albw_vfp_mla(albw_vfp_mla(ray[3] * plane[0], ray[4], plane[1]), ray[5], plane[2]);
    if (!albw_fcmp_hi(bitsFloat(0xB4000000u), facing) && !albw_fcmp_hi(facing, tiny)) {
        const float off = albw_vfp_mla(albw_vfp_mla(plane[0] * ray[0], plane[1], ray[1]), plane[2], ray[2]) - plane[3];
        if (albw_fcmp_lt(off, -tiny))
            return 0;
        return albw_fcmp_ls(off, tiny) ? 3 : 0;
    }
    if (t) {
        const float off = albw_vfp_mla(albw_vfp_mla(plane[0] * ray[0], plane[1], ray[1]), plane[2], ray[2]) - plane[3];
        *t = -off / facing;
    }
    return 1;
}

// 0x00408E40
void Angles10C4E4::updateForSound(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id, AmbientParam& out) {
    uint32_t flags = arg.flags & 0x1Fu;
    if (arg.m29 != 0)
        flags |= 0x20u;
    updateAmbientParam(manager, arg, id, flags, out);   // slot +0x10
}

// 0x00408FD0
void Part10C51C::updateAmbientParam(const Sound3DParam& arg, uint32_t id, AmbientParam& out) const {
    if (angles)
        angles->updateForSound(*this, arg, id, out);   // the engine's slot +0x08
}

// 0x0058F414
void Part10C484::updateArg(Sound3DParam& arg) const {
    for (int i = 0; i < 3; ++i) {
        arg.position[i] = m68[i];
        arg.step[i] = m68[3 + i];
    }
    arg.m1C = m64;
}

// 0x0040D818. The pool (0x00408EC4 makes it at the manager's +0x08) has a slot for every sound the archive player's
// pools hold (0x00408F50 sizes it from the same three counts as 0x0040C38C), so a sound always finds one: ours keeps the
// copy in the sound (docs/sound.md, "A 3D sound each frame").
void SoundAmbient3D::setInfo(const AmbientInfo& info) {
    if (!info.allocator)
        originalFaults(0x0040D82C, "a 3D sound's set-up with no manager: the allocator's slot read through null");
    if (info.argSize != Sound3DParam::k3dsSize)   // 0x0058E99C
        return;
    arg = *info.arg;   // 0x001163A0
    hasArg = true;
    argSize = info.argSize;
    manager = info.manager;
    actor = info.actor;
    allocator = info.allocator;
}

// 0x0040DD34
void SoundAmbient3D::update(uint32_t id, const Part10C428* soundActor) {
    if (actor)
        actor->updateArg(arg);   // its second part's slot +0x08
    if (manager)
        manager->updateAmbientParam(arg, id, param);   // slot +0x08, from and back to +0x30 to +0x54
    if (soundActor) {   // 0x0040DE5C
        actorVolume = soundActor->m48;
        actorPitch = soundActor->m4C;
        actorPan = soundActor->m50;
    }
}

// 0x00408C50
void Angles10C4E4::updateAmbientParam(const Part10C51C& manager, const Sound3DParam& arg, uint32_t, uint32_t flags,
                                      AmbientParam& out) {
    if (flags & 1)
        out.volume = 0.0f;
    if (flags & 2)
        out.priority = int32_t(0u - manager.m1C);
    if (flags & 0x10)
        out.filter = 0.0f;
    if (manager.listenerCount > 1)
        flags &= ~0x2Cu;
    for (const Ring* link = manager.listeners.prev; link != &manager.listeners; link = link->prev) {
        const Params10C5EC& l = listenerOf(link);
        float distance = 0.0f;
        float toSound[3] = {};
        if (flags & 0x33) {
            for (int i = 0; i < 3; ++i)
                toSound[i] = arg.position[i] - l.m00[12 + i];
            distance = length3(toSound);
        }
        if (flags & 3) {
            float volume;
            int32_t priority;
            distanceVolume(manager, l, arg, distance, &volume, &priority);
            if (flags & 1) {
                if (albw_fcmp_hs(volume, out.volume))
                    out.volume = volume;
            }
            if ((flags & 2) && priority >= out.priority)
                out.priority = priority;
        }
        if (flags & 0xC) {
            float pan;
            float span;
            listenerPan(manager, l, arg, &a08, &pan, &span);
            if (flags & 4)
                out.pan = pan;
            if (flags & 8)
                out.span = span;
        }
        if (flags & 0x20)
            out.pitch = dopplerPitch(manager, l, arg, toSound, distance);
        if (flags & 0x10) {
            const float filter = distanceFilter(l, distance);
            out.filterKind = manager.m28;
            out.filter = albw_fcmp_lo(filter, out.filter) ? out.filter : filter;
        }
    }
}

// 0x002569FC
void Part109D78::updateAmbientParam(const Part10C51C& manager, const Sound3DParam& arg, uint32_t id, uint32_t flags,
                                    AmbientParam& out) {
    if (!PlayCamera::sInstance) {
        out.volume = 0.0f;
        return;
    }
    if (!owner)
        originalFaults(0x00256A38, "the game's 3D engine with no owner");
    if (!owner->mA2) {
        out.volume = 0.0f;
        return;
    }
    bool first = false;
    bool start = false;
    if (flags & 0x1000000u) {
        first = start = true;
    } else if (out.updated == 0) {
        first = true;
        out.updated = 1;
    }
    if (!SoundSystem::sInstance)
        originalFaults(0x00588174, "the 3D update's user parameter with no sound system");
    const uint32_t user = SoundSystem::sInstance->soundUserParam(id);
    const Ring* link = manager.listeners.prev;
    if (link == &manager.listeners)   // FIX (A): the original takes the manager's own words for a listener
        originalFaults(0x00256A90, "the game's 3D update with no listener");
    const Params10C5EC& l = listenerOf(link);
    const bool sends = !start && !(user & 0x40000000u);

    float distance = 0.0f;   // s19
    float toSound[3] = {};   // [sp+0x30]
    if (sends || (flags & 0x3F)) {
        for (int i = 0; i < 3; ++i)
            toSound[i] = arg.position[i] - l.m00[12 + i];
        distance = length3(toSound);
    }
    const bool own = int8_t(m48) != 0;
    float spreadX = 0.0f;   // s16
    float spreadZ = 0.0f;   // s18
    if (own && (flags & 7)) {
        float height = m1C - arg.position[1];
        if (albw_fcmp_le(height, 0.0f))
            height = -height;
        spreadX = m20 * height;
        spreadZ = m24 * height;
    }
    float heard = distance;   // s17
    if (own) {
        static const float kUp[3] = {0.0f, 1.0f, 0.0f};   // 0x00796650, set once under its guard 0x00711E18
        float from[3] = {l.m00[12], l.m00[13], l.m00[14]};
        const float level = albw_vfp_mla(albw_vfp_mla(kUp[0] * arg.position[0], kUp[1], arg.position[1]), kUp[2],
                                         arg.position[2]);
        const float plane[4] = {kUp[0], kUp[1], kUp[2], level};
        const float ray[6] = {from[0], from[1], from[2], at80[0], at80[1], at80[2]};
        float t = 1.0f;
        if (linePlane(ray, plane, &t) == 1) {
            float along[3];
            vec3_scale(along, at80, t);
            vec3_add(from, from, along);
        }
        float x = arg.position[0] - from[0];
        float z = arg.position[2] - from[2];
        if (!(user & 0x20000000u)) {
            x = beyondSpread(x, spreadX);
            z = beyondSpread(z, spreadZ);
        }
        float y = 0.0f;
        if (!albw_fcmp_hs(toSound[1], 0.0f)) {   // the sound below the listener
            float k = 0.75f;
            const uint32_t row = (user & 0x3C0000u) >> 18;
            if (row != 0)
                k = gameTables().heightScales[row - 1] * k;
            y = toSound[1] * k;
        }
        heard = std::sqrt(albw_vfp_mla(albw_vfp_mla(x * x, y, y), z, z));
    }
    const float fifth = bitsFloat(0x3E4CCCCDu);   // s18 from here
    if (flags & 3) {
        float volume;
        int32_t priority;
        distanceVolume(manager, l, arg, heard, &volume, &priority);
        if (flags & 1) {
            out.volume = first ? volume : chase(out.volume, volume, fifth, 0x3E4CCCCDu, 0xBE4CCCCDu);
            if (albw_f32_bits_s(out.volume) < int32_t(0x3C23D70Au)) {   // under 0.01: silent, and nothing more
                out.volume = 0.0f;
                return;
            }
        }
        if (flags & 2)
            out.priority = priority;
    }
    if (flags & 0xC) {
        float pan;
        float span;
        if (!own) {
            listenerPan(manager, l, arg, &a08, &pan, &span);
        } else {
            const float x = toSound[0];
            const float wide = spreadX * bitsFloat(0x3FC00000u);   // 1.5
            const float least = bitsFloat(0x3F19999Au);           // 0.6
            const float most = manager.m20;
            if (!albw_fcmp_lt(x, 0.0f) && !albw_fcmp_lo(x, spreadX)) {
                if (albw_fcmp_le(wide, x) || albw_f32_bits_s(most) <= int32_t(0x3F19999Au))
                    pan = most;
                else
                    pan = vfp(((most - least) * (x - spreadX)) / (wide - spreadX) + least);
            } else if (albw_fcmp_lt(x, 0.0f) && albw_fcmp_hs(-spreadX, x)) {
                if (albw_fcmp_le(x, -wide) || albw_f32_bits_s(most) <= int32_t(0x3F19999Au))
                    pan = -most;
                else
                    pan = vfp(((most - least) * (x + spreadX)) / (wide - spreadX) - least);
            } else {
                pan = vfp((x * least) / spreadX);
            }
            span = 0.0f;
        }
        const float twoFifths = bitsFloat(0x3ECCCCCDu);
        if (flags & 4)
            out.pan = first ? pan : chase(out.pan, pan, twoFifths, 0x3ECCCCCDu, 0xBECCCCCDu);
        if (flags & 8) {
            span = vfp(span * twoFifths);
            out.span = first ? span : chase(out.span, span, bitsFloat(0x3DCCCCCDu), 0x3DCCCCCDu, 0xBDCCCCCDu);
        }
    }
    if (flags & 0x20)
        out.pitch = dopplerPitch(manager, l, arg, toSound, distance);
    if (!sends)
        return;
    // The send: 0 to +0.2 over 0 to 5 (with +0x48) or 10 to 20, from +0x44, at most 1.
    float send = m44;
    const float near = own ? 0.0f : 10.0f;
    const float far = own ? 5.0f : 20.0f;
    if (!albw_fcmp_ls(heard, near)) {
        if (albw_fcmp_ge(heard, far))
            send = vfp(send + fifth);
        else
            send = vfp(((heard - near) * fifth) / (far - near) + send);
    }
    if (albw_f32_bits_s(send) > int32_t(0x3F800000u))
        send = 1.0f;
    if (!first)
        send = chase(out.send, send, bitsFloat(0x3D4CCCCDu), 0x3D4CCCCDu, 0xBD4CCCCDu);
    out.send = send;
}

// 0x00409258
void Params10C5EC::moveTo(const float view[12]) {
    float* const at = m00 + 12;
    const float before[3] = {at[0], at[1], at[2]};
    for (int i = 0; i < 3; ++i) {
        const float last = view[8 + i] * view[11];
        at[i] = -albw_vfp_mla(view[i] * view[3], view[4 + i], view[7]) - last;   // vnmla
    }
    for (int i = 0; i < 12; ++i)
        m00[i] = view[i];
    if (m60) {
        m60 = 0;
        return;
    }
    for (int i = 0; i < 3; ++i)
        m00[15 + i] = at[i] - before[i];
}

// 0x00149D98
void Part1064F8::hearFrom(const float eye[3], const float target[3], float fov) {
    float* const way = &m5C[9];
    vec3_sub(way, target, eye);
    if (vec3_normalize(way) == 0.0f || way[0] != way[0] || way[1] != way[1] || way[2] != way[2])
        return;
    mA2 = 1;
    float* const up = &m5C[6];
    display::LookAtCamera ear;
    if (mA0) {
        vec3_sub(ear.eye, target, eye);   // 0x004997A0
        vec3_scale(ear.eye, ear.eye, bitsFloat(0x3F8CCCCD));   // 1.1
        vec3_add(ear.eye, eye, ear.eye);
        float d[3];
        vec3_sub(d, eye, ear.eye);
        m5C[16] = length3(d);
        up[0] = up[1] = 0.0f;
        up[2] = 1.0f;
        m5C[14] = d[1];
        if (m5C[13] != fov) {
            m5C[13] = fov;
            const float turn = fov * 0.5f * 2147483648.0f * bitsFloat(0x3BB60B61);   // over 180
            const float side = m5C[16] * angle_table_tangent(gameTables().sinCos, albw_f32_to_u32(turn));
            if (!part18)
                originalFaults(0x002568A8, "the 3D part with no engine of its own: written through null");
            // the top screen's 400 by 240
            part18->m20 = part18->m24 = vfp(side / m5C[14] * 400.0f * bitsFloat(0x3B888889));
        }
    } else {
        for (int i = 0; i < 3; ++i)
            ear.eye[i] = target[i];
        up[0] = up[2] = 0.0f;
        up[1] = 1.0f;
        m5C[14] = 0.0f;
    }
    vec3_normalize(up);
    vec3_add(ear.target, ear.eye, way);
    for (int i = 0; i < 3; ++i) {
        m5C[i] = ear.eye[i];
        m5C[3 + i] = ear.target[i];
        ear.up[i] = up[i];
    }
    ear.updateMatrix(matrix);
    if (!params)
        originalFaults(0x00409278, "the 3D part with no listener: read through null");
    params->moveTo(matrix);
}

}  // namespace sound
}  // namespace albw
