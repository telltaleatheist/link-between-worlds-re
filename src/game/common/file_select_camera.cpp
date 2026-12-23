// The camera's tours of the room behind the title and the file select (file_select.h; docs/file-select.md, "The camera's
// tours"), decompiled by hand.
#include <cmath>
#include <cstring>

#include "crt/arm_arith.h"
#include "crt/arm_float.h"
#include "crt/arm_mathf.h"
#include "game/common/actors.h"
#include "game/common/file_select.h"
#include "game/common/game_tables.h"
#include "game/common/not_ported.h"
#include "game/common/numeric_leaves.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/crt/float_to_s64.h"
#include "game/crt/runtime_leaves.h"
#include "game/demo/demo.h"
#include "game/engine/camera_math.h"
#include "game/engine/mtx_math.h"
#include "game/engine/vec_math.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/mathf.h"
#include "platform/ctr/le_bytes.h"

namespace albw {

using display::BchRef;
using display::H3dAnimationRef;
using display::H3dResource;

namespace {

constexpr float kNothing[3] = {0.0f, 0.0f, 0.0f};   // 0x007A9260
constexpr uint32_t kUnset = 0x7F7FFFFF;             // a number no curve gave: FLT_MAX, told by its bits

// What is reached through a pointer. FIX (A): null where the original goes through null, `at` (docs/fixes.md).
template <class T>
T& there(T* p, uint32_t at) {
    if (!p)
        originalFaults(at, "something the camera's tour needs is not made: it is reached through null");
    return *p;
}

void copy3(float out[3], const float v[3]) {
    for (int i = 0; i < 3; ++i)
        out[i] = v[i];
}

float squares(float x, float y, float z) { return albw_vfp_mla(albw_vfp_mla(x * x, y, y), z, z); }

uint32_t angleOf(float turns) { return uint32_t(float_bits_to_s64(albw_f32_bits(turns))); }   // 0x00114608

const float* demoPlace() { return Demo::sInstance ? Demo::sInstance->m23C8 : kNothing; }

// --- the animation's record (docs/bch.md) ---

const uint8_t* bytesOf(const H3dAnimationRef& a, uint32_t offset, uint32_t bytes, uint32_t at) {
    return bchBytes(*a.file, {a.record.section, a.record.offset + offset}, bytes, at);
}

float framesOf(const H3dAnimationRef& a, uint32_t at) { return albw_ctr::f32(bytesOf(a, 8, 4, at)); }

// How the camera is told, and which of the animation's elements tells each part of it (0xFF: none).
enum AnimationByte : uint32_t { kMode = 0x18, kPlace = 0x1A, kAim = 0x1B, kRoll = 0x1C, kTurn = 0x1E, kFov = 0x21 };

// The element that tells `part`; false with none.
bool elementOf(const H3dAnimationRef& a, AnimationByte part, uint32_t byteAt, uint32_t listAt, display::BchTarget& element) {
    const uint8_t i = *bytesOf(a, part, 1, byteAt);
    if (i == 0xFF)
        return false;
    const display::BchTarget list = bchTarget(*a.file, {a.record.section, a.record.offset + 0xC}, listAt);
    element = bchTarget(*list.file, {list.ref.section, list.ref.offset + 4u * i}, listAt + 4);
    return true;
}

// Each of three numbers no curve gave is the camera's own.
void fillUnset(float v[3], const float own[3]) {
    for (int i = 0; i < 3; ++i)
        if (albw_f32_bits(v[i]) == kUnset)
            std::memcpy(&v[i], &own[i], 4);
}

// Three numbers at `frame`, by an element of three.
void readThree(float out[3], const H3dAnimationRef& a, AnimationByte part, float frame, const float own[3], uint32_t byteAt, uint32_t listAt) {
    for (int i = 0; i < 3; ++i)
        out[i] = albw_f32_from_bits(kUnset);
    display::BchTarget element;
    if (elementOf(a, part, byteAt, listAt, element))
        h3dReadThree(out, *element.file, element.ref, frame);   // 0x00691234
    fillUnset(out, own);
}

}  // namespace

// --- a view of the play camera's ---

// 0x002E1B70
bool ViewHandle::letGo() {
    PlayCamera* const play = PlayCamera::sInstance;
    return id && play && play->view && play->view->lookAway(id, frames, 0);
}

// --- the camera ---

// 0x0051D5CC
bool FileSelectCamera::ended() const { return animation && albw_fcmp_ls(framesOf(animation, 0x0051D5DC), m8C); }

// 0x00122670
void FileSelectCamera::restart() {
    if (animation)
        m8C = 0.0f;
}

// 0x001224C8
void FileSelectCamera::take(uint32_t index, const display::BchResource* file) {
    if (!file)
        return;
    const H3dResource& h = there(file->h3d, 0x001224E4);
    const auto entryWord = [&](uint32_t listAt, uint32_t pc) {
        const display::BchTarget list = bchTarget(h, {display::kBchContents, listAt}, pc);
        return BchRef{list.ref.section, list.ref.offset + 4 * index};
    };
    if (const BchRef word = entryWord(0x48, 0x001224EC); bchIsSet(h, word, 0x001224EC)) {
        const BchRef still = bchTarget(h, word, 0x001224FC).ref;
        const auto part = [&](uint32_t offset) { return BchRef{still.section, still.offset + offset}; };
        const auto copy = [&](float* out, uint32_t pointerAt, uint32_t n) {
            const display::BchTarget from = bchTarget(h, part(pointerAt), 0x0010E3C4);
            albw_ctr::floats(out, bchBytes(*from.file, from.ref, 4 * n, 0x0010E3C4), n);
        };
        albw_ctr::floats(ownPlace, bchBytes(h, part(0x1C), 12, 0x001224FC), 3);
        const uint8_t how = *bchBytes(h, part(0x28), 1, 0x00122508);
        if (how == 0)
            copy(ownTurn, 0x30, 4);
        else if (how == 2)
            copy(ownTurn, 0x30, 3);
        copy(lens, 0x34, 4);
    }
    const BchRef word = entryWord(0x90, 0x00122574);
    animation = bchIsSet(h, word, 0x00122574) ? H3dAnimationRef{&h, bchTarget(h, word, 0x00122574).ref} : H3dAnimationRef();
    m8C = 0.0f;
}

// 0x00122688
void FileSelectCamera::calc() {
    if (!animation)
        return;
    float time = m8C;
    if (*bytesOf(animation, 4, 1, 0x001226A4) & 1) {   // it goes round
        const float length = framesOf(animation, 0x001226E4);
        if (albw_fcmp_gt(0.0f, time))
            time = albw_vfp_mla(time, game_floorf(-time / length) + 1.0f, length);   // 0x00590D4C
        time = albw_crt::fmodf(time, length);                                        // 0x00590DEC
    } else if (const float length = framesOf(animation, 0x001227D4); albw_fcmp_lo(length, time)) {
        time = length;
    } else if (albw_fcmp_lo(time, 0.0f)) {
        time = 0.0f;
    }

    display::BchTarget element;
    float nine[9] = {};   // a scale and a turn, which are not used, and the place
    float* const place = nine + 6;
    for (int i = 0; i < 3; ++i)
        place[i] = albw_f32_from_bits(kUnset);
    if (elementOf(animation, kPlace, 0x0012270C, 0x00122720, element))
        h3dReadNine(nine, *element.file, element.ref, time);   // 0x00690C88
    fillUnset(place, ownPlace);
    float fov = lens[3];
    if (elementOf(animation, kFov, 0x00122768, 0x0012277C, element))
        h3dReadOne(&fov, *element.file, element.ref, time);   // 0x006911F4
    look.fov = fov * albw_f32_from_bits(0x42652EE0u);
    copy3(look.offset, kNothing);
    look.m28 = look.m2A = 0;

    switch (*bytesOf(animation, kMode, 1, 0x001227B4)) {
    case 0:
        lookFrom(place, time);
        break;
    case 1:
        look.fov = 20.0f;
        look.distance = 40.0f;
        look.pitch = look.yaw = 0;
        break;
    case 2:
        turnAt(place, time);
        break;
    default:
        break;
    }

    // How steeply it looks down, from 0 at 55 degrees to 1 at 85.
    const float from = albw_f32_from_bits(0x4E1C71C7u), to = albw_f32_from_bits(0x4E71C71Cu);
    const float pitch = static_cast<float>(int32_t(look.pitch));
    if (albw_fcmp_ls(pitch, from))
        m88 = 0.0f;
    else if (albw_fcmp_ge(pitch, to))
        m88 = 1.0f;
    else
        m88 = (pitch - from) / albw_f32_from_bits(0x4DAAAAAAu) + 0.0f;
}

// Its part from 0x00122814: a place and what is looked at from there.
void FileSelectCamera::lookFrom(const float place[3], float time) {
    float aim[3];
    readThree(aim, animation, kAim, time, ownTurn, 0x00122824, 0x00122838);
    copy3(target, aim);
    vec3_add(target, target, demoPlace());
    const float x = place[0] - aim[0], y = place[1] - aim[1], z = place[2] - aim[2];
    look.distance = std::sqrt(squares(x, y, z));
    look.pitch = sead::angleIdx(std::sqrt(albw_vfp_mla(x * x, z, z)), y);   // 0x004904CC
    look.yaw = sead::angleIdx(z, x);
    float roll = 0.0f;
    display::BchTarget element;
    if (elementOf(animation, kRoll, 0x00122924, 0x00122938, element))
        h3dReadOne(&roll, *element.file, element.ref, time);
    // The way it looks is not made one long first, so with a roll its up is stretched too.
    const float way[3] = {x, y, z}, straightUp[3] = {0.0f, 1.0f, 0.0f};
    float turn[4], m[12];
    quat_from_axis_radians(turn, way, roll);
    quat_to_mtx34(m, turn);
    mtx34_transform_vector(up, m, straightUp);
}

// Its part from 0x001229E0: a place and how the camera is turned there, about x, then y, then z.
void FileSelectCamera::turnAt(const float place[3], float time) {
    float turn[3];
    readThree(turn, animation, kTurn, time, ownTurn, 0x001229F0, 0x00122A04);
    const float sx = albw_crt::sinf(turn[0]), sy = albw_crt::sinf(turn[1]), sz = albw_crt::sinf(turn[2]);   // 0x0059163C
    const float cx = albw_crt::cosf(turn[0]), cy = albw_crt::cosf(turn[1]), cz = albw_crt::cosf(turn[2]);   // 0x005909A0
    const float sysz = sy * sz, cysz = cy * sz, cycz = cy * cz, sycz = sy * cz;
    const float m[12] = {albw_vfp_mla(cycz, sx, sysz),  albw_vfp_nmls(cysz, sx, sycz), cx * sy, 0.0f,   //
                         cx * sz,                       cx * cz,                       -sx,     0.0f,   //
                         albw_vfp_nmls(sycz, sx, cysz), albw_vfp_mla(sysz, sx, cycz),  cx * cy, 0.0f};
    const float ahead[3] = {0.0f, 0.0f, -2.0f}, straightUp[3] = {0.0f, 1.0f, 0.0f};
    look.distance = 2.0f;
    mtx34_transform_vector(target, m, ahead);
    for (int i = 0; i < 3; ++i)
        target[i] = place[i] + target[i];
    vec3_add(target, target, demoPlace());
    const float perRadian = albw_f32_from_bits(0x4E22F983u);
    look.pitch = angleOf(-(perRadian * turn[0]));
    look.yaw = angleOf(turn[1] * perRadian);
    mtx34_transform_vector(up, m, straightUp);
}

// 0x00122C78
void FileSelectCamera::step() {
    if (m94 || !animation)
        return;
    const PlayCamera* const play = PlayCamera::sInstance;
    float place[3];
    if (!m95) {
        constexpr float kLimits[3] = {-1.0f, 0.0f, -1.0f};   // the room's camera area is not asked
        CameraView* const view = play ? play->view : nullptr;
        if (view)
            vec3_add(place, target, base);
        m95 = view && view->lookTo(handle.id, place, look, 0, 0, kLimits);
        return;
    }
    m8C = m8C + m90;
    calc();
    CameraView* const view = there(play, 0x00122CC8).view;
    if (!view)
        return;
    vec3_add(place, target, base);
    view->lookOn(handle.id, place, look);
    copy3(view->lookAt.up, up);
    vec3_normalize(view->lookAt.up);
}

// 0x00122E08
void FileSelectCamera::leave() {
    if (CameraView* const view = there(PlayCamera::sInstance, 0x00122E18).view) {
        constexpr float kUp[3] = {0.0f, 1.0f, 0.0f};
        copy3(view->lookAt.up, kUp);
        vec3_normalize(view->lookAt.up);
    }
    handle.letGo();
    m95 = 0;
    animation = H3dAnimationRef();
}

// --- which tour ---

namespace {

// The table at 0x006A4A50: the animations of TitleCamera.bch, each with how deep its picture is.
struct Tour {
    const char* name;
    float depth;
};
enum TourNumber : uint8_t { kSmall, kLarge, kMountain, kIce, kTown, kDark, kDarkMountain, kTours };
constexpr Tour kTourRows[kTours] = {{"Small_Normal", 15.0f}, {"Large_Normal", 15.0f},  {"Large_Mountain", 15.0f},      {"Small_Ice", 15.0f},
                                    {"Large_Town", 15.0f},   {"Large_Yami", 15.0f}, {"Large_Mountain_death", 15.0f}};

// The part of the field's map around where Link comes in (0x004AC854). FIX (A): the table is of the map's 64 squares; for
// a place outside them the original reads what lies after it on its stack (docs/fixes.md).
uint8_t mapPart(const float entrance[3]) {
    const uint32_t square = grid_cell_index(entrance[0], entrance[2]);   // 0x004AD7A0
    if (square >= sizeof(GameTables::fieldParts))
        originalFaults(0x004AC874, "the title's room has its first entrance outside the field's map");
    return gameTables().fieldParts[square];
}

}  // namespace

bool isWidePart(uint8_t part) {
    switch (part) {
    case 0x00: case 0x02: case 0x03: case 0x0F: case 0x11: case 0x13: case 0x1E: case 0x22:
        return true;
    default:
        return false;
    }
}

namespace {

TourNumber tourOf(uint8_t part, bool dark) {
    switch (part) {
    case 0x02: case 0x03:
        return dark ? kDarkMountain : kMountain;
    case 0x04:
        return kIce;
    case 0x0F:
        return kTown;
    case 0x13:
        return dark ? kDark : kLarge;
    default:
        return isWidePart(part) ? kLarge : kSmall;
    }
}

constexpr uint32_t kMapField = 0x15B;   // the word at 0x006935CC

}  // namespace

// 0x0029B9CC
void TaskFileSelect::startTour() {
    const StageObject& stage = there(there(Object0070C8E0::sInstance, 0x0029B9E4).stage, 0x0029B9F0);
    m141 = tourOf(mapPart(stage.entrances[0].position), roomE0.kind == 1);
    const Tour& tour = kTourRows[m141];
    const auto* const file = static_cast<const display::BchResource*>(cameraFile);
    const H3dResource& h = there(there(file, 0x0029BA7C).h3d, 0x0029BA84);
    const uint32_t index = findName(h, 0x4C, tour.name, uint32_t(std::strlen(tour.name)));   // 0x00564ABC, 0x00103CBC

    FileSelectCamera& c = there(camera, 0x0029BAB0);
    c.animation = H3dAnimationRef();
    c.handle.letGo();
    c.look.stereo = {4.0f, 0.5f, 0};
    std::memset(c.ownTurn, 0, sizeof c.ownTurn);
    copy3(c.ownPlace, kNothing);
    copy3(c.target, kNothing);
    copy3(c.up, kNothing);
    std::memset(c.lens, 0, sizeof c.lens);
    c.m94 = 1;
    c.m88 = 1.0f;
    c.take(index, file);
    c.look.stereo = {tour.depth, 0.5f, 0};
    c.m90 = 1.0f;
    c.calc();
    there(display::RenderSingleton::sInstance, 0x0029BB8C).m2C18[3] = 0;

    // The tour is told from the middle of the field's map.
    copy3(c.base, kNothing);
    Object00706E20& actors = there(Object00706E20::sInstance, 0x0029BBBC);
    const ActorKindIs field(kMapField);
    for (Actor** at = actors.findIf(actors.begin, field); at != actors.end; at = actors.findIf(at + 1, field)) {
        if (!*at)
            continue;
        const auto& map = there(dynamic_cast<const ActorMapField*>(*at), 0x0029BC54);
        if (map.m564 == 0) {
            copy3(c.base, map.m3D0);
            break;
        }
    }
}

}  // namespace albw
