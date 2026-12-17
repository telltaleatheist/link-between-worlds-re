// The parts the sound system's start makes (game/sound/sound_parts.h).
#include "game/sound/sound_parts.h"

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

namespace albw {
namespace sound {

// 0x0010C7F8
void Ramp::set(float to, uint32_t frameCount) {
    if (value == to) {
        frames = 0;
        return;
    }
    target = to;
    frames = frameCount;
    if (frameCount != 0) {
        step = (value - to) / static_cast<float>(frameCount);
        return;
    }
    value = to;
    step = 0.0f;
    if (onDone)
        onDone->invoke();
}

// 0x0010C4E4
Angles10C4E4::Angles10C4E4() : a04(0.785398185f), a08(0.523598790f), a0C(2.09439516f), a10(0.0f) {}

Angles10C4E4 gAngles0079D15C;

const uint32_t kFilterSizes00716150[3] = {0xBE0, 0xE60, 0x820};

const float kIdentity007A96F0[12] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f};

// 0x00109994
Entry109994::Entry109994(uint32_t address3ds)
    : disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds + 4) {
    part = game_new<Part109994>();
}

Entry109994::~Entry109994() {
    notPorted(0x00109A5C);   // its destructor, by its vtable's slot 0 (0x006CE070): not read
}

void Pool1078C0Hook::call002974F0() {
    notPorted(0x002974F0);
}

void Pool1078C0Hook::call002975CC() {
    notPorted(0x002975CC);
}

// 0x001078C0
Pool1078C0::Pool1078C0()
    : hook34(this),
      delegate38(&hook34, &Pool1078C0Hook::call002974F0),
      hook48(this),
      delegate4C(&hook48, &Pool1078C0Hook::call002975CC),
      ramp5C(1.0f),
      ramp74(1.0f) {
    entries.allocBuffer(0x60);
    entries.constructAllAt(0x60);
    list14.offset = 0x18;
    list24.offset = 0x18;
    for (int32_t i = 0; i < entries.size(); ++i)
        list14.pushBack(&entries.at(i)->node);
    ramp74.onDone = &delegate4C;
}

// 0x00109A64
Entry109A64::Entry109A64()
    : delegates{{this, &Entry109A64::handle0048BCD8},
                {this, &Entry109A64::handle001DFEB4},
                {this, &Entry109A64::handle001DF678},
                {this, &Entry109A64::handle001DF968},
                {this, &Entry109A64::handle001DF7F0}} {
    node20.next = &node20;
    ramps.allocBuffer(5);
    ramps.constructAll(5, 1.0f);
    for (int32_t i = 0; i < 5; ++i) {
        Ramp* r = i < ramps.size() ? ramps.at(i) : nullptr;
        if (!r)
            originalFaults(0x0010C7F8, "a ramp the entry had no slot for");   // its value read through null
        r->set(0.0f, 0);
    }
    for (int32_t i = 0; i < 5; ++i)   // all five are there: the loop above faults without them
        ramps.at(i)->onDone = &delegates[i];
}

void Entry109A64::handle0048BCD8() {
    notPorted(0x0048BCD8);
}
void Entry109A64::handle001DFEB4() {
    notPorted(0x001DFEB4);
}
void Entry109A64::handle001DF678() {
    notPorted(0x001DF678);
}
void Entry109A64::handle001DF968() {
    notPorted(0x001DF968);
}
void Entry109A64::handle001DF7F0() {
    notPorted(0x001DF7F0);
}

// 0x00107AF8
Pool107AF8::Pool107AF8() {
    entries.allocBuffer(0x80);
    entries.constructAll(0x80);
    list14.offset = 8;
    list24.offset = 8;
    for (int32_t i = 0; i < entries.size(); ++i)
        list14.pushBack(&entries.at(i)->node);
}

// 0x0010A4CC
Entry10A4CC::Entry10A4CC() : ramps{Ramp(1.0f), Ramp(0.0f), Ramp(0.0f), Ramp(0.0f), Ramp(0.0f)} {
    list08.offset = 0x10;
}

// 0x00107E6C
Pool107E6C::Pool107E6C() {
    list34 = game_new<List10B368>();
    entries.allocBuffer(0x20);
    entries.constructAll(0x20);
    list14.offset = 0;
    list24.offset = 0;
    for (int32_t i = 0; i < entries.size(); ++i)
        list14.pushBack(&entries.at(i)->node);
}

// 0x00107CFC over 0x0010B6E0
Part107CFC::Part107CFC(uint32_t address3ds) : cs(address3ds + 0x70) {
    list60.offset = 4;
}

// 0x00107C90 over 0x0010B64C (and 0x0010C67C for its +0x04)
Part107C90::Part107C90(uint32_t address3ds) : self10(this), cs(address3ds + 0x14C) {
    void* block = sead::allocFromCurrentHeap(Part10CAAC::k3dsSize, sizeof(Part10CAAC));
    part140 = block ? new (block) Part10CAAC() : nullptr;
}

// 0x001064F8 over 0x0010B418
Part1064F8::Part1064F8() : matrix{}, m5C{} {
    part0C = game_new<Part10C51C>();
    params = game_new<Params10C5EC>();
    part18 = game_new<Part109D78>(this, &m5C[9]);
    if (void* b = sead::allocFromCurrentHeap(Floats6::k3dsSize, sizeof(Floats6)))
        floats1C = new (b) Floats6{6.0f, 0.0f, 3.0f, 0, 0.25f, 0.5f};
    if (void* b = sead::allocFromCurrentHeap(Floats6::k3dsSize, sizeof(Floats6)))
        floats20 = new (b) Floats6{6.0f, 4.0f, 3.0f, 0, 0.25f, 0.5f};
    if (void* b = sead::allocFromCurrentHeap(Floats6::k3dsSize, sizeof(Floats6)))
        floats24 = new (b) Floats6{50.0f, 25.0f, 25.0f, 0, 0.25f, 0.5f};
    for (int i = 0; i < 12; ++i)
        matrix[i] = kIdentity007A96F0[i];   // 0x001119F4
    const float fill[17] = {0.0f, 0.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                            0.0f, 1.0f, 0.0f, 0.0f, 20.0f, 0.0f, 25.0f, 25.0f};
    for (int i = 0; i < 17; ++i)
        m5C[i] = fill[i];
    // 0x00109D6C
    if (!part18)
        originalFaults(0x00109D70, "no Part109D78");
    part18->m48 = 1;
    // 0x0010C58C: the first Floats6 into the parameters
    if (!floats1C)
        originalFaults(0x0010C59C, "no first Floats6");
    if (!params)
        originalFaults(0x0010C5A0, "no Params10C5EC");
    params->m48 = floats1C->m00;
    params->m4C = floats1C->m04;
    params->m50 = floats1C->m08;
    params->m54 = floats1C->m0C;
    params->m58 = floats1C->m10;
    params->m5C = floats1C->m14;
    mA0 = 1;
}

// 0x00109D78
Part109D78::Part109D78(Part1064F8* owner_, float* at80_) : owner(owner_), at80(at80_), ramp(1.0f) {}

// 0x0010A464
Part10A464::Part10A464(uint32_t address3ds) : IDisposer(nullptr, HeapNullOption::CurrentHeap, address3ds) {}

Part10A464::~Part10A464() {
    notPorted(0x0010A4C8);   // its destructor, by its vtable's slot 0 (0x006D68BC): not read
}

// 0x00107D38
const Commands107D38::Command Commands107D38::kCommands[17] = {
    &Commands107D38::command003217B0, &Commands107D38::command00321738, &Commands107D38::command0032181C,
    &Commands107D38::command00321800, &Commands107D38::command0032140C, &Commands107D38::command00321610,
    &Commands107D38::command0032153C, &Commands107D38::command00321690, &Commands107D38::command00321634,
    &Commands107D38::command00321560, &Commands107D38::command00321570, &Commands107D38::command00321650,
    &Commands107D38::command003213FC, &Commands107D38::command003214AC, &Commands107D38::command003214F4,
    &Commands107D38::command00321678, &Commands107D38::command00321660};

Commands107D38::Commands107D38() {
    for (int i = 0; i < 17; ++i) {
        commands[i].object = this;
        commands[i].method = kCommands[i];
    }
}

void Commands107D38::command003217B0() { notPorted(0x003217B0); }
void Commands107D38::command00321738() { notPorted(0x00321738); }
void Commands107D38::command0032181C() { notPorted(0x0032181C); }
void Commands107D38::command00321800() { notPorted(0x00321800); }
void Commands107D38::command0032140C() { notPorted(0x0032140C); }
void Commands107D38::command00321610() { notPorted(0x00321610); }
void Commands107D38::command0032153C() { notPorted(0x0032153C); }
void Commands107D38::command00321690() { notPorted(0x00321690); }
void Commands107D38::command00321634() { notPorted(0x00321634); }
void Commands107D38::command00321560() { notPorted(0x00321560); }
void Commands107D38::command00321570() { notPorted(0x00321570); }
void Commands107D38::command00321650() { notPorted(0x00321650); }
void Commands107D38::command003213FC() { notPorted(0x003213FC); }
void Commands107D38::command003214AC() { notPorted(0x003214AC); }
void Commands107D38::command003214F4() { notPorted(0x003214F4); }
void Commands107D38::command00321678() { notPorted(0x00321678); }
void Commands107D38::command00321660() { notPorted(0x00321660); }

}  // namespace sound
}  // namespace albw
