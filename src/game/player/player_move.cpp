// How Link stands and moves (PlayerPart604 in player.h), decompiled by hand: made, cleared, and as he comes in at a door.
// docs/link.md, "How he stands and moves".
#include <algorithm>
#include <cstring>
#include <iterator>
#include <new>

#include "crt/arm_arith.h"
#include "game/common/not_ported.h"
#include "game/engine/vec_math.h"
#include "game/graphics/holder_2c3034.h"
#include "game/player/flat_link.h"
#include "game/player/player.h"
#include "game/player/player_model.h"
#include "game/sead/heap.h"

namespace albw {
namespace player {

namespace {

// FIX (A), here and at each originalFaults below: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something of how Link stands and moves is not there: used through null");
    return *object;
}

template <class T, size_t N>
void clearAll(T (&values)[N]) {
    std::fill(std::begin(values), std::end(values), T());
}

void setUp(float v[3]) {
    v[0] = 0.0f;
    v[1] = 1.0f;
    v[2] = 0.0f;
}

void copy(float to[3], const float from[3]) { std::memcpy(to, from, 3 * sizeof(float)); }

// `place` twice, in no room yet.
void put(PlayerPart604::Place& p, const float place[3]) {
    copy(p.at, place);
    copy(p.m0C, place);
    p.m24 = 0;
}

}  // namespace

PlayerPart604::PlayerPart604() : IDisposer(nullptr, HeapNullOption::NoHeap, 0) {}

// 0x003441F0
PlayerPart604::PlayerPart604(Player* of, uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds), player(of) {
    void* const block = sead::allocFromCurrentHeap(FlatLink::k3dsSize, sizeof(FlatLink));   // 0x0010BAB4
    m28 = block ? new (block) FlatLink(of) : nullptr;                                        // 0x002D34B4
    model = of->model;
    picture = there(model, 0x0034427C).view;
    m34 = of->m5FC;
    place = of->m3D0;
    lastPlace = of->m368;
    speed = of->m3DC;
    angle = &of->m3E8;
    wall = &of->m5AC;
    contacts = of->m5F4;
    m60 = of->m59C;
    number = of->m2CC;
    ask3417D8 = Asked(this, &PlayerPart604::asked3417D8);
    ask3417D0 = Asked(this, &PlayerPart604::asked3417D0);
    ask3418B8 = Asked(this, &PlayerPart604::asked3418B8);
    ask3427A0 = Asked(this, &PlayerPart604::asked3427A0);
    ask342764 = Asked(this, &PlayerPart604::asked342764);
    put(good, place);
    put(spare, place);
    for (Place& p : older)
        put(p, good.at);
    there(picture, 0x0034468C).turn = 0x80000000;
    forget();
    still();
}

// 0x003402A8
void PlayerPart604::forget() {
    touchedActors.count = 0;
    groundBefore = ground;
    ground.clear();
    touchesBefore = touches;
    touches.count = 0;
    touches.actorCount = 0;
    touches.mB4 = 0;
    m4B8 = 0;
    clearAll(m4B9);
    clearAll(m4C0);
    m4CC = 0.0f;
    m16B = 0;
    setUp(m170);
    clearAll(m510);
    m528 = 0;
    m165 = 0;
    clearAll(m51C);
    m529 = 0;
    m534 = 0;
    there(model, 0x00340460).m104 = 1.0f;
}

// 0x00341328
void PlayerPart604::still() {
    m4D0 = 1.0f;
    m4D4 = 0;
    copy(m4E4, m4D8);
    clearAll(m4D8);
    m4F0 = 0;
    m4F4 = 0.0f;
    m4F8 = 0;
    clearAll(m510);
    m528 = 0;
    clearAll(m51C);
    m529 = 0;
    m52A = 0;
    m166 = 1;
    m4FC = 1.0f;
    m500 = 1.0f;
    m52C = 0;
    m52D = 0;
    m530 = 1.0f;
    m538 = 0;
}

// 0x0038AF14
void PlayerPart604::Ground::clear() { *this = Ground(); }

// 0x00340704
void PlayerPart604::enter() {
    if (!wall->flat()) {
        put(good, player->m3D0);
        good.room = there(Object00709DF8::sInstance, 0x00340764).room;
        put(spare, good.at);
        for (Place& p : older)
            p = good;
    }
    setUp(m158);
    m1E4 = 0;
    m52B = 0;
    m52C = 0;
    m52D = 0;
    forget();
    still();
    groundBefore.clear();
    ground.clear();
    const float up[3] = {0.0f, 0.5f, 0.0f};
    vec3_add(m504, player->m3D0, up);   // 0x00115C54
}

int32_t PlayerPart604::touched(const TouchContact*) { notPorted(0x003427F8); }
int32_t PlayerPart604::asked3417D8(const TouchContact*) { notPorted(0x003417D8); }
int32_t PlayerPart604::asked342764(const TouchContact*) { notPorted(0x00342764); }
int32_t PlayerPart604::asked3417D0(const TouchContact*) { return 1; }   // 0x003417D0

// 0x003418B8
int32_t PlayerPart604::asked3418B8(const TouchContact* contact) {
    const uint32_t kind = contact->what & 0x1F;
    return kind == 3 || kind == 4 || kind == 5;
}

// 0x003427A0
int32_t PlayerPart604::asked3427A0(const TouchContact* contact) {
    if (!m16D)
        return 1;
    const float* const n = contact->normal;
    const float dot = albw_vfp_mla(albw_vfp_mla(m1E8[0] * n[0], m1E8[1], n[1]), m1E8[2], n[2]);
    // -0.95, compared by its bits; the 3DS's NaN has no sign, a PC's may
    return dot == dot && albw_f32_bits(dot) >= 0xBF733333;
}

}  // namespace player
}  // namespace albw
