// The frame of the view that follows Link (0x0034F96C; follow_view.h), decompiled by hand, in its own order: how high and how far down
// it looks, how fast it follows, where the target goes, and the eye. docs/stages.md, "The view that follows Link: its frame".
#include "game/common/follow_step.h"

#include <cfloat>
#include <cmath>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_int.h"
#include "game/common/actors.h"
#include "game/common/angle_leaves.h"
#include "game/common/float_leaves.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/engine/euler_angles.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/player/player.h"
#include "game/sead/mathf.h"

namespace albw {

FollowParts gFollowParts = {
    [](FollowView&, CameraPose&, const CameraSubject&) { notPorted(0x0034D780); },
    [](const PlayCamera&, const float*, uint32_t, const uint32_t*, int32_t, float) -> int32_t { notPorted(0x00589170); },
    [](FollowView&) -> uint32_t { notPorted(0x0034EFB0); },
    [](FollowView::Lead&, const float*, const float*, float) -> bool { notPorted(0x0036F874); },
    [](FollowView&, CameraPose&, const CameraSubject&, int32_t, int32_t, float, float, float, float) { notPorted(0x0034E038); },
    [](FollowView::Lead&, float*, const float*) { notPorted(0x0036F6C8); },
    [](FollowView& view, const CameraSubject& subject, const float* target) { view.turn(subject, target); },
    [](FollowView::Lead& lead, const CameraSubject& subject, const float* from, bool alone) { lead.step(subject, from, alone); },
    [](FollowView::Lead& lead, uint8_t m15) { lead.reset(m15); },
    [](const FollowView::Lead& lead, float* out, bool held) { lead.offset(out, held, nullptr); },
    [](FollowView::Zoom& zoom) { zoom.step(); },
    [](const float* at, float both) { return PlayCamera::sidesPast(at, both); },
    [](FollowView::Bounds& box, float* target, float& distance, bool ease, bool forget, bool whole) {
        box.draw(target, distance, ease, forget, whole);
    },
    [](FollowView::Bounds& box, const float* at) { return FollowView::lookAbout(box, at); },
    [](float* out, const float* target, const float* eye, float up, const FollowView::Lead& lead) {
        return FollowView::keepLinkSeen(out, target, eye, up, lead);
    },
    [](FollowView& view, float* at, const float* followed, const float* last, float distance) { view.hold(at, followed, last, distance); },
    [](FollowView& view, CameraPose& pose, bool first, float distance) { view.putEye(pose, first, distance); },
    [](float* push, const float* place, const float* followed) { return Object0070C8E0::sInstance->holdCamera(push, place, followed); },
};

namespace {

constexpr uint32_t kQuarter = 0x40000000u, kHalf = 0x80000000u;
constexpr uint32_t k20Degrees = 0x0E38E38Eu, k2_5Degrees = 0x01C71C72u;   // 0x00708A00, 0x007089FC
constexpr int32_t kSteepest = 0x3FEDCBC0;                               // 89.9 degrees

// FIX (A), here and at each originalFaults below: a read through null stops (docs/fixes.md).
template <class T>
const T& there(const T* p, uint32_t reader, const char* what) {
    if (!p)
        originalFaults(reader, what);
    return *p;
}

const Object0070FB60& linkAt(uint32_t reader) { return there(Object0070FB60::sInstance, reader, "no Link"); }
const float* placeOf(const Object0070FB60& link, uint32_t reader) { return &there(link.m1C, reader, "Link with no place"); }
const TowerCameraRow& rowOf(const TowerCameraTag& tower, uint32_t reader) { return there(tower.row(), reader, "a tower with no row"); }

void copy3(float out[3], const float v[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = v[i];
}

float positive(float f) { return albw_fcmp_le(f, 0.0f) ? -f : f; }
float squares(const float v[3]) { return albw_vfp_mla(albw_vfp_mla(v[0] * v[0], v[1], v[1]), v[2], v[2]); }
float across(const float v[3]) { return albw_vfp_mla(v[0] * v[0], v[2], v[2]); }
bool nothing(const float v[3]) { return v[0] == 0.0f && v[1] == 0.0f && v[2] == 0.0f; }
bool below1(float f) { return albw_f32_bits_s(f) < 0x3F800000; }

// How high over the tower's actor it looks, with Link at the height `y`.
float aboveAt(const TowerCameraRow& row, float y) {
    if (albw_fcmp_ls(y, row.foot))
        return row.above[1];
    if (albw_fcmp_lt(row.foot + row.height, y))
        return row.above[0];
    return albw_vfp_mla(row.above[1], row.above[0] - row.above[1], (y - row.foot) / row.height);
}

// How the target goes where it is to be, by the kind of moving (CameraSubject::m00; 7 for a flat Link with +0x164): 0x00710CD0, whose
// `most` is set at start-up (0x005EA7DC).
struct Follow {
    float share, least, most;
};
constexpr Follow kFollow[9] = {{0.8f, 0.0f, FLT_MAX}, {0.4f, 0.0f, FLT_MAX},  {0.0f, 0.0f, FLT_MAX},  {1.0f, 0.0f, FLT_MAX}, {0.4f, 0.0f, FLT_MAX},
                               {0.4f, 0.0f, FLT_MAX}, {0.12f, 0.0f, FLT_MAX}, {0.15f, 0.0f, FLT_MAX}, {0.2f, 0.0f, FLT_MAX}};

}  // namespace

bool FollowView::Bounds::empty() const {
    return albw_fcmp_gt(min[0], max[0]) || albw_fcmp_gt(min[1], max[1]) || albw_fcmp_gt(min[2], max[2]);
}

int32_t FollowView::pitchMore(bool moving) const {
    const int32_t more = cameraToo ? there(PlayCamera::sInstance, 0x00553E64, "no play camera").m8C : 0;
    if (moving && more != m124[0] && heightStep >= 0) {
        const float t = float(heightStep) / heightSteps;
        if (below1(t))
            return albw_s32_add(albw_f32_to_s32(float(albw_s32_sub(more, m124[0])) * t), m124[0]);
    }
    return more;
}

// The view's height is told from the room's floor, and nothing says otherwise in this frame.
bool FollowView::steadyNow() const { return row->steady && !(cameraToo && PlayCamera::sInstance->free95); }

void FollowView::step(CameraPose& pose, const CameraSubject& subject) {
    if (!PlayCamera::sInstance)
        originalFaults(0x0034F990, "no play camera: read through null");
    PlayCamera& camera = *PlayCamera::sInstance;
    const uint8_t back = camera.m98;
    camera.m98 = 0;
    if (back)
        zoom.reset();
    stepHeight();
    if (m2A1 && m29E >= 0 && m29E < 1 && !m2A0)
        turnFlat();
    if (m22C && !m22D)
        copy3(pose.target, m230);
    stepFlatWay(pose, subject);

    Frame frame;
    frame.from14C = m148 != 0;
    if (!flat || !m164)
        m148 = 0;
    frame.first = int8_t(m21);
    frame.fov = pose.fov;
    if (frame.first) {
        gFollowParts.call34D780(*this, pose, subject);
        m164 = flat;
        if (m164) {
            m165 = 1;
            m166 = 0;
            m178[0] = 1;
            m178[2] = m178[3] = m178[4] = 0;
        }
        m108 = 1.0f;
    }
    if (!flat)
        stepFloor(subject);
    if (albw_fcmp_lo(0.0f, fromShare)) {
        for (int i = 0; i < 3; ++i)
            pose.target[i] = albw_vfp_mla(pose.target[i], from[i] - pose.target[i], fromShare);
    }
    stepPitch(pose);
    gFollowParts.turn(*this, subject, pose.target);
    stepLead(pose, subject);
    gFollowParts.zoomStep(zoom);
    height = albw_vfp_mla(height, (there(subject.m20, 0x00542334, "a subject with no way").flat() ? 0.8f : 1.5f) - height,
                          albw_f32_from_bits(0x3CCF6D20u));
    if (below1(m108))
        stepRatio(subject);
    findTarget(frame, subject);
    stepTarget(pose, frame, subject);
    stepEye(pose, frame, subject);
    stepOver(pose, frame, subject);
}

// 0x0034F9A4 to 0x0034FAE8: what is laid on the height and the pitch; when it changes it goes there in 30 frames.
void FollowView::stepHeight() {
    const float height0 = m118;
    m118 = heightMore(false);
    m11C = heightMore(true);
    const float pitch0 = float(m124[1]);
    m124[1] = pitchMore(false);
    m124[2] = pitchMore(true);
    const float steady0 = float(int8_t(m132));
    there(row, 0x0034FA00, "a view with no numbers of a stage");
    m132 = steadyNow() ? 1 : 0;
    if (heightStep == -1) {
        heightStep = -2;
        return;
    }
    if (m118 == height0 && float(m124[1]) == pitch0 && float(int32_t(m132)) == steady0) {
        if (heightStep < 0) {
            heightSteps = 1.0f;
            heightStep = 0;
        } else {
            heightStep = albw_s32_add(heightStep, 1);
        }
        return;
    }
    heightSteps = heightStep >= 0 ? 30.0f : 1.0f;
    heightFrom = height0;
    heightStep = 0;
    m11C = heightMore(true);
    m124[0] = albw_f32_to_s32(pitch0);
    m124[2] = pitchMore(true);
}

// 0x0034FB4C to 0x0034FD10: which way a flat Link is looked at (+0x29C); or the target over the middle of the tower.
void FollowView::stepFlatWay(CameraPose& pose, const CameraSubject& subject) {
    const uint8_t before = m29C;
    m29C = 0;
    if (flat) {
        const int8_t how = int8_t(m22A);
        if (how == 0 && m228 >= 10)
            return;
        const Object0070FB60& link = linkAt(0x0034FB8C);
        const float* const place = link.m1C;
        const uint32_t way = there(link.m24, 0x0034FB94, "Link with no angle");
        const PlayCamera& camera = *PlayCamera::sInstance;
        if (how == 1) {
            int32_t is = gFollowParts.call589170(camera, place, way, nullptr, 1, 6.7599993f);
            if (is == 0 || is == 1)
                is = gFollowParts.call589170(camera, place, way + kHalf, nullptr, 0, 13.25f);
            if (is == 2 || is == 3) {
                m22A = 2;
                m29C = uint8_t(is);
                m22B = 0;
            }
        } else if (how == 2) {
            m29C = before;
            if (m22B < 0xFF)
                ++m22B;
        } else {
            const player::WallWay& wall = there(subject.m20, 0x0034FBA8, "a subject with no way");
            const uint32_t out = sead::angleIdx(wall.m08[2], wall.m08[0]);
            const int32_t is = gFollowParts.call589170(camera, place, way, &out, 0, 13.25f);
            m29C = uint8_t(is);
            if (is == 0 && (before == 2 || before == 3))
                m29D = before;
        }
    } else if (tower) {
        const float base = subject.place[1], x = tower->m3D0[0], z = tower->m3D0[2];
        const TowerCameraRow& by = rowOf(*tower, 0x0034FCB0);
        const float above = aboveAt(by, placeOf(linkAt(0x0034FCC0), 0x0034FCC4)[1]);
        pose.target[0] = x;
        pose.target[1] = base + above;
        pose.target[2] = z;
    }
}

// 0x0034FD94 to 0x0034FE70: the floor goes to the room's by a tenth of the way.
void FollowView::stepFloor(const CameraSubject& subject) {
    const float goal = subject.floor;
    float step = positive((goal - m104) * (m22 ? 1.0f : 0.1f));
    if (albw_fcmp_lo(step, 0.01f))
        step = 0.01f;
    else if (albw_fcmp_gt(step, FLT_MAX))
        step = FLT_MAX;
    step_toward(m104, goal, step);
}

// 0x0034FEBC to 0x00350250: how far down it looks.
void FollowView::stepPitch(const CameraPose& pose) {
    const uint32_t before = m30;
    bool eased = false;
    if (flat) {
        if (m228 >= 30 || m22A == 1 || (m22A == 2 && m22B < 5)) {
            m30 = k20Degrees;
        } else if (m137) {
            float v[3];
            vec3_sub(v, m158, pose.target);
            m30 = sead::angleIdx(std::sqrt(across(v)), v[1]);
        } else if (m139) {
            m30 = uint32_t(m13C);
        } else {
            if (m164) {
                m30 = entryAngle(flatRow->pitch);
            } else {
                eased = true;
                m30 = uint32_t(m174);
            }
            if (m29E >= 0 && m29E < 1)
                m30 += kHeldViews[m29E].pitch;
        }
    } else if (tower) {
        if (m248)
            m30 = rowOf(*tower, 0x0034FFE8).pitch;
    } else {
        m30 = entryAngle(row->pitch);
        if (const int32_t more = pitchMore(true)) {
            const int32_t steep = albw_s32_add(int32_t(m30), more);
            m30 = uint32_t(steep > kSteepest ? kSteepest : steep < -kSteepest ? -kSteepest : steep);
        }
    }

    if (m22A == 2 && m22B >= 5) {
        step_angle(m2C, m30, int32_t(entryAngle(1.0f)));
    } else if (eased) {
        const uint32_t start = m2C;
        bool there_ = false;
        if (before == m30) {
            if (albw_fcmp_le(m188, 0.0f)) {
                pitch = m2C;
                return;
            }
            m194 = m194 + 1.0f;
            there_ = !albw_fcmp_lt(m194, m188);
        } else {   // on from here, in as many frames more as it takes at 2.5 degrees each, 5 to 30 of them
            const uint32_t gap = angle_size(before - m30);
            const float frames = float(gap / k2_5Degrees) + float(gap % k2_5Degrees) / float(int32_t(k2_5Degrees));
            m188 = m188 + frames;
            if (albw_f32_bits_s(5.0f) > albw_f32_bits_s(m188 - m194))
                m188 = m194 + 5.0f;
            if (albw_f32_bits_s(m188 - m194) > albw_f32_bits_s(30.0f))
                m188 = m194 + 30.0f;
            m184 = m194;
            m180 = int32_t(m2C);
            m194 = m194 + 1.0f;
            m18C = m190;
        }
        if (there_) {
            m190 = m18C = 0;
            m188 = m184 = m194 = 0.0f;
            m2C = m30;
        } else {
            const uint32_t next = gFollowParts.easedPitch(*this);
            m2C = next;
            m190 = int32_t(next - start);
        }
    } else {
        step_angle(m2C, m30, int32_t(entryAngle(m228 >= 0 ? 0.5f : 2.5f)));
    }
    pitch = m2C;
}

// 0x0035025C to 0x00350340
void FollowView::stepLead(const CameraPose& pose, const CameraSubject& subject) {
    const uint8_t kind = subject.m00;
    if (kind != 0 && kind != 4 && kind != 5 && kind != 6 && kind != 8) {
        gFollowParts.leadReset(lead, 0);
        return;
    }
    const bool alone = kind == 8 && boundsB8.empty();
    float before[3] = {pose.target[0], pose.target[1] - height, pose.target[2]};
    if (m22)
        vec3_sub(before, before, moved);
    gFollowParts.leadStep(lead, subject, before, alone);
}

// 0x0035037C to 0x00350620: +0x108, how much of its way the target goes: more with each step Link makes, and less
// while he goes back from the picture's edge.
void FollowView::stepRatio(const CameraSubject& subject) {
    if ((subject.m00 == 4 || subject.m00 == 5) && (m22C || !m22D)) {
        m108 = 1.0f;
        return;
    }
    const Object0070FB60& link = linkAt(0x005569AC);
    float step[3];   // 0x005569A4: how far he came in the last frame
    const player::Player& player = there(link.m10, 0x00115C70, "no Player");
    vec3_sub(step, player.m3D0, player.m368);
    float far = squares(step);
    bool more = false;
    if (albw_f32_bits_s(far) > 0x39D1B717) {
        more = true;
        m22E = 0xFF;
    } else if (m22C || (!m22D && m22E >= 5)) {
        m22E = 0xFF;
        const uint32_t on = there(link.m18, 0x00556A94, "Link with no part at +0x18").ground.actor;   // 0x00556A90
        const Actor* const actor = on ? Object00706E20::find(Object00706E20::sInstance, on) : nullptr;
        if (actor) {   // what he stands on moves: the words at 0x00693060 to 0x00693068 and 0x00693074
            const uint32_t kind = actor->kind();
            more = kind == 0 || kind == 1 || kind == 2 || kind == 5;
        }
    } else {
        more = true;
        if (albw_f32_bits_s(far) < 0x3AC49BA6)
            far = 0.0015f;
        ++m22E;
    }
    if (!more && !albw_fcmp_le(across(step), 0.0f)) {
        const uint32_t sides = gFollowParts.sidesPast(placeOf(link, 0x00115CAC), albw_f32_from_bits(0x3F2AC083u));
        if (sides) {
            const uint32_t way = sead::angleIdx(step[2], step[0]);
            const auto near = [&](uint32_t side) { return angle_size(yaw + side - way) < kQuarter; };
            if (sides & 4)
                more = near(0u - kQuarter);
            else if (sides & 8)
                more = near(kQuarter);
            if (!more) {
                if (sides & 2)
                    more = near(0);
                else if (sides & 1)
                    more = near(kHalf);
            }
        }
    }
    if (!more) {
        m108 = m108 * 0.98f;
        return;
    }
    float part = std::sqrt(far) * 0.3f;
    if (albw_fcmp_gt(part, 0.2f))
        part = 0.2f;
    part = m108 + part;
    if (albw_fcmp_gt(part, 1.0f))
        part = 1.0f;
    m108 = part;
}

// 0x00350620 to 0x00350E24: where the target goes, and how far from there the eye is.
void FollowView::findTarget(Frame& frame, const CameraSubject& subject) {
    float(&at)[3] = frame.at;
    float& distance = frame.distance;
    bool ease = true;
    for (;;) {
        copy3(at, subject.place);
        if (flat && m137)
            gFollowParts.leadReset(lead, 0);
        float ahead[3];
        gFollowParts.leadOffset(lead, ahead, !flat);
        vec3_add(at, at, ahead);
        at[1] = at[1] + (flat ? flatHeight : height);
        if (!flat && tower)
            roundTower(at, subject);
        else
            turnShare = 0.0f;
        findDistance(frame);
        if (!m134)
            break;
        if (boundsB8.empty()) {
            gFollowParts.draw(boundsB8, at, distance, true, true, false);
            break;
        }
        gFollowParts.draw(boundsB8, at, distance, ease, false, false);
        if (!flat && ease) {
            float eye[3];
            placeAround(eye, at, m30, m38, distance);
            if (!gFollowParts.leadToLink(lead, at, eye, 1.5f)) {   // once more with the lead moved
                ease = false;
                continue;
            }
        }
        boundsB8.rank = 0;
        boundsB8.most = 0.0f;
        break;
    }
    if (flat)
        moved[0] = moved[1] = moved[2] = 0.0f;
    else
        lookAround(frame, subject);
    m134 = 1;
}

// 0x003506E0 to 0x00350928: round a tower the target is over its middle, and +0x23C out from there on Link's side.
void FollowView::roundTower(float at[3], const CameraSubject& subject) {
    const TowerCameraRow* const row_ = tower->row();
    const Object0070FB60& link = linkAt(0x003506F4);
    const float x = tower->m3D0[0], z = tower->m3D0[2];
    const float* const place = placeOf(link, 0x00350700);
    const float out[3] = {place[0] - x, 0.0f, place[2] - z};
    const TowerCameraRow& by = there(row_, 0x00350710, "a tower with no row");
    const float far = std::sqrt(across(out));
    m250 = !albw_fcmp_ls(place[1], by.foot) && albw_fcmp_ls(by.inner, far) ? 1 : 0;
    if (m250) {
        if (albw_fcmp_le(by.outer, by.inner)) {
            m254 = 1.0f;
        } else {
            const float part = (far - by.inner) / (by.outer - by.inner);
            m254 = albw_fcmp_gt(part, 1.0f) ? 1.0f : part;
        }
    }
    const float ahead = at[1];
    at[0] = tower->m3D0[0];
    at[2] = tower->m3D0[2];
    at[1] = aboveAt(by, place[1]) + ahead;
    float way[3];
    vec3_sub(way, tower->m3D0, subject.place);
    if (m250)
        m258 = int32_t(sead::angleIdx(way[2], way[0]));
    float turned[12], tipped[12];
    mtx34_from_euler_pitch_y(gameTables().sinCos, turned, 0, uint32_t(m258), 0);
    const float back[12] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, by.distance};
    mtx34_from_euler_pitch_y(gameTables().sinCos, tipped, 0u - by.pitch, 0, 0);
    mtx34_multiply(tipped, tipped, back);
    mtx34_multiply(turned, turned, tipped);
    const float eye[3] = {turned[3], turned[7], turned[11]};
    vec3_add(m23C, at, eye);
    m248 = 1;
    m249 = 0;
    aboveTarget = 0;
}

// 0x00350930 to 0x00350B7C
void FollowView::findDistance(Frame& frame) {
    float& distance = frame.distance;
    const auto toFloor = [&] {   // so far that the eye is at the row's distance over the floor
        const float more = heightMore(true);
        return positive(more + (row->distance + m104) - frame.at[1]);
    };
    if (!flat && steadyNow()) {
        distance = toFloor();
        const PlayCamera& camera = *PlayCamera::sInstance;
        if (camera.m88 || camera.m94 || camera.free95) {   // 0x0012159C
            if (!camera.view)
                originalFaults(0x0012159C, "the play camera with no view: read through null");
            CameraView& view = *camera.view;
            if (view.m10C < 0) {
                view.m10C = 15;
                view.m108 = 0;
                view.m110 = 15;
            }
        }
    } else {
        distance = zoom.distance;
        if (!flat && row->steady && heightStep >= 0) {
            const float t = float(heightStep) / heightSteps;
            if (below1(t)) {
                const float floor = toFloor();
                distance = albw_vfp_mla(floor, distance - floor, t);
            }
        }
    }
    if (!flat)
        m1BC = distance;
    if (!tower) {
        m24C = 0.0f;
        return;
    }
    const TowerCameraRow& by = rowOf(*tower, 0x00350A90);
    if (m24C == 0.0f) {
        step_toward(distance, by.distance, 0.08f);
        m24C = distance;
    } else {
        step_toward(m24C, by.distance, by.distanceStep);
        distance = m24C;
    }
}

// 0x00350C70 to 0x00350E1C: the target held in the room's area, moved by the control pad and held once more.
void FollowView::lookAround(Frame& frame, const CameraSubject& subject) {
    float(&at)[3] = frame.at;
    const bool held = !(subject.m1C & 4);
    if (held)
        gFollowParts.hold(*this, at, subject.place, nullptr, frame.distance);
    float before[3], looked[3] = {0.0f, 0.0f, 0.0f};
    copy3(before, at);
    if (!tower)
        gFollowParts.lookAbout(boundsDC, at);
    if (m134) {
        if (boundsDC.empty()) {
            gFollowParts.draw(boundsDC, at, frame.distance, true, true, false);
        } else {
            gFollowParts.draw(boundsDC, at, frame.distance, false, false, true);
            vec3_sub(looked, at, before);
            float eye[3], back[3];
            placeAround(eye, at, m30, m38, frame.distance);
            gFollowParts.keepLinkSeen(back, at, eye, 1.5f, lead);
            vec3_add(at, at, back);
            boundsDC.rank = 0;
            boundsDC.most = 0.0f;
        }
    }
    if (boundsDC.empty() || !held) {
        moved[0] = moved[1] = moved[2] = 0.0f;
        return;
    }
    gFollowParts.hold(*this, at, subject.place, before, frame.distance);
    const float far = std::sqrt(squares(looked));
    if (!m22 || far != 0.0f)
        m2CC = far;
    else if (albw_f32_bits_s(std::sqrt(squares(moved))) > albw_f32_bits_s(0.05f))
        m108 = m10C;
    if (!below1(m108) || !albw_fcmp_lo(0.0f, m2CC))
        return;
    float way[3];
    vec3_sub(way, at, before);
    const float part = std::sqrt(squares(way)) / m2CC;
    if (albw_fcmp_lo(m108, part))
        m108 = albw_f32_bits_s(part) > 0x3F800000 ? 1.0f : part;
}

// 0x00350E24 to 0x00351098: the pose's target goes there.
void FollowView::stepTarget(CameraPose& pose, Frame& frame, const CameraSubject& subject) {
    if (!m164 && subject.m00 >= 9)   // FIX (A): docs/fixes.md
        originalFaults(0x00350E48, "a kind of moving past the table's nine");
    const Follow& follow = kFollow[m164 ? 7 : subject.m00];
    float ratio = (1.0f - std::sqrt(1.0f - follow.share)) * m108;
    if (ratio != ratio) {
        ratio = 1.0f;
    } else if (albw_f32_bits_s(ratio) < albw_f32_bits_s(0.2f) && cameraToo && heightStep >= 0 && PlayCamera::sInstance->m8C != m124[0] &&
               albw_fcmp_hi(heightSteps, float(heightStep))) {
        ratio = 0.2f;
    }
    frame.ratio = ratio;
    frame.least = follow.least;
    frame.most = follow.most;
    float before[3];
    copy3(before, pose.target);
    const bool stays = (m22C && !m22D) || (flat && !m164 && m29E >= 0 && m29E < 1 && m2B8);
    if (!stays)
        approach(pose.target, frame.from14C ? m14C : frame.at, ratio, follow.least, follow.most);
    if (!albw_fcmp_le(fromShare, 0.0f)) {
        for (int i = 0; i < 3; ++i)
            pose.target[i] = albw_vfp_mla(pose.target[i], before[i] - pose.target[i], fromShare);
    }
}

// 0x00351098 to 0x00351524
void FollowView::stepEye(CameraPose& pose, const Frame& frame, const CameraSubject& subject) {
    if (m164) {
        gFollowParts.call34E038(*this, pose, subject, frame.first, (subject.m1C & 2 ? 1 : 0) | frame.first, frame.distance, frame.ratio,
                                frame.least, frame.most);
    } else {
        gFollowParts.putEye(*this, pose, frame.first != 0, frame.distance);
        const uint8_t kind = subject.m00;
        if (flat) {
            if (m22A == 0)
                gFollowParts.leadBeforeWalls(lead, pose.target, subject.place);
        } else if (!boundsDC.empty() && !nothing(moved) && (kind == 0 || kind == 4 || kind == 5 || kind == 6)) {
            float push[3] = {0.0f, 0.0f, 0.0f};
            if (gFollowParts.holdCamera(push, pose.eye, subject.place) && !nothing(push)) {
                vec3_add(pose.eye, pose.eye, push);
                vec3_add(pose.target, pose.target, push);
            }
        }
    }
    if (!flat) {
        if (tower)
            eyeOfTower(pose);
        pose.fov = zoom.fov;
        return;
    }
    if (!m164 && m29E >= 0 && m29E < 1)
        eyeHeld(pose);
    pose.fov = flatFov;
}

// 0x003511D8 to 0x003512D8: the target of a tower so far from the eye that it is at the height it is to look at.
void FollowView::eyeOfTower(CameraPose& pose) const {
    const TowerCameraRow* const row_ = tower->row();
    float v[3], sine, cosine;
    vec3_sub(v, pose.target, pose.eye);
    angle_table_pair(gameTables().sinCos, &sine, &cosine, pitch);
    const TowerCameraRow& by = there(row_, 0x00351208, "a tower with no row");
    float far = by.distance;
    if (sine != 0.0f)
        far = aboveAt(by, placeOf(linkAt(0x00351240), 0x00351244)[1]) / sine + far;
    const float length = std::sqrt(squares(v));
    if (!albw_fcmp_le(length, 0.0f)) {
        const float by_ = far / length;
        for (float& e : v)
            e = e * by_;
    }
    vec3_add(pose.target, pose.eye, v);
}

// 0x00351394 to 0x003514E0: a view held from +0x2A4 looks as far out as he is, and goes half as far to the side as he does.
void FollowView::eyeHeld(CameraPose& pose) {
    if (!m2B8) {
        m2B0 = m2B4 = 0;
    } else {
        float his[3], its[3];
        vec3_sub(his, placeOf(linkAt(0x003513B8), 0x00115C70), m2A4);
        vec3_sub(its, m2BC, m2A4);
        const uint32_t way = sead::angleIdx(his[2], his[0]);
        const uint32_t aside = way - sead::angleIdx(its[2], its[0]);
        const uint32_t size = angle_size(aside), wide = kHeldViews[m29E].wide;
        uint32_t back;
        if (wide > size)
            back = size >> 1;
        else   // past that it comes back to the middle behind it
            back = uint32_t(albw_f32_to_s32(float(int32_t(wide)) * (float(kHalf - size) / float(kHalf - wide)) * 0.5f));
        if (int32_t(aside) > 0)
            back = 0u - back;
        m2B0 = int32_t(back + way + kHalf);
        float turned[12];
        mtx34_from_euler_pitch_y(gameTables().sinCos, turned, 0, uint32_t(m2B4), 0);
        float v[3] = {0.0f, 0.0f, -std::sqrt(across(his))};
        mtx34_transform_point_copy(v, turned, v);
        const float y = pose.target[1];
        vec3_add(pose.target, m2A4, v);
        pose.target[1] = y;
    }
    gFollowParts.leadReset(lead, 0);
}

// 0x00351528 to the end
void FollowView::stepOver(CameraPose& pose, const Frame& frame, const CameraSubject& subject) {
    if (m164) {
        pose.fov = albw_vfp_mla(frame.fov, pose.fov - frame.fov, frame.ratio);
        if (!frame.first && !subject.m2C) {
            const Object0070FB60& link = linkAt(0x00351560);
            if (there(link.m28, 0x00351564, "Link with no part at +0x28").m04 != 0.0f) {
                copy3(m1A4, placeOf(link, 0x00351600));
            } else {
                float v[3];
                const float* const place = placeOf(link, 0x00351588);
                for (int i = 0; i < 3; ++i)
                    v[i] = m1A4[i] - place[i];
                if (!(0x3716FEB5 > albw_f32_bits_s(squares(v))) && !(m137 && m148)) {   // he moved: it is over
                    m164 = m135 = 0;
                    m2C = pitch;
                    m174 = m180 = int32_t(pitch);
                    m34 = yaw;
                    m184 = m194 = m188 = 0.0f;
                    m190 = m18C = 0;
                }
            }
        }
    }
    m22 = 0;
    if (m22C && m22D)
        copy3(m230, pose.target);
    m22D = 0;
    const Object0070B728Part44* const event = there(Object0070B728::sInstance, 0x00351654, "no object at 0x0070B728").m44;
    if (!dynamic_cast<const Object006F650C*>(event)) {
        m22A = 0;
        if (!event)
            tower = nullptr;
    }
    fromShare = 0.0f;   // 0x00261564
}

}  // namespace albw
