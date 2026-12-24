// Link's footsteps as ported (src/game/sound/link_steps.cpp) for tests/differential/test_link_steps.py, with the
// archive's lookups and the table of ground names given by the case. One line a command:
//     name KIND TEXT | item NAME ID | label ID TEXT
//     ground PLAYER KIND NAME                        0x004EBC10 on a record of NAME
//     speak PLAYER RECORD NAME S0 S1 S2 S3 M6C       0x004EAF8C; throw PLAYER BY SPEAKS S0 S1 S2 S3 M6C: 0x004EB418
//     away PLAYER M80                                0x004EBA34
//     step PLAYER KIND S0 S1 S2 S3 M70 RATE          0x004EB78C, the game's random state and the last step before
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <map>
#include <new>
#include <sstream>
#include <string>

#include "../native/quiet_faults.h"
#include "crt/arm_float.h"
#include "game/app/game_input.h"
#include "game/common/object_0070a500.h"
#include "game/common/world_objects.h"
#include "game/sead/disposer.h"
#include "game/sead/heap.h"
#include "game/sdk/ctr_host.h"
#include "game/player/player.h"
#include "game/sound/link_sounds.h"
#include "game/sound/link_steps.h"
#include "game/sound/sound_system.h"

namespace {
std::string names[25];
std::map<std::string, uint32_t> items;
std::map<uint32_t, std::string> labels;
albw::player::Player* him;

void played(const char* how, const albw::Actor006F64F4* who, const sead::SafeString& name, bool record) {
    std::printf("%s %s %s %d\n", how, who == him ? "link" : "other", name.cstr(), record);
}
}  // namespace

albw::GameInput* albw::GameInput::sInstance;
albw::Object0070FB60* albw::Object0070FB60::sInstance;

const char* albw::groundMaterialName(uint32_t index) { return names[index].empty() ? nullptr : names[index].c_str(); }

uint32_t albw::sound::SoundSystem::itemId(const sead::SafeString& name) {
    std::printf("id %s\n", name.cstr());
    const auto it = items.find(name.cstr());
    return it == items.end() ? 0xFFFFFFFFu : it->second;
}

const char* albw::sound::SoundSystem::itemLabel(uint32_t id) {
    std::printf("label %X\n", id);
    const auto it = labels.find(id);
    return it == labels.end() ? "" : it->second.c_str();
}

bool albw::sound::startStep(SoundSystem&, const sead::SafeString& name, Part10A464* record, bool shadow, float rate) {
    std::printf("start %s %d %d %X\n", name.cstr(), record != nullptr, shadow, albw_f32_bits(rate));
    return true;
}

bool albw::Actor006F64F4::playSound(const sead::SafeString& name, sound::Part10A464* record) {
    played("plays", this, name, record != nullptr);
    return true;
}

bool albw::Actor006F64F4::playFollowingSound(const sead::SafeString& name, sound::Part10A464* record) {
    played("follows", this, name, record != nullptr);
    return true;
}

// What the swing of his sword asks for, which is compared in link_sword.
void albw::Actor006F64F4::playNumberedSound(uint32_t, sound::Part10A464*) { std::abort(); }
albw::player::EffectSlotHost& albw::player::gameSlotHost() { std::abort(); }

// What random.cpp's makers call, which nothing here does.
uint64_t nn::os::GetSystemTick() { std::abort(); }
void* sead::allocFromHeap(uint32_t, sead::Heap*, int, size_t) { std::abort(); }
uint32_t sead::Heap::address3ds(const void*) { std::abort(); }
sead::IDisposer::IDisposer(sead::Heap*, HeapNullOption, uint32_t) : listNode(nullptr) { std::abort(); }
sead::IDisposer::~IDisposer() {}

int main() {
    using namespace albw;
    // Raw blocks: only the fields the two functions read are set.
    const auto block = [](size_t size) { return std::calloc(1, size); };
    auto* const sound = static_cast<sound::SoundSystem*>(block(sizeof(sound::SoundSystem)));
    GameInput::sInstance = static_cast<GameInput*>(block(sizeof(GameInput)));
    Object0070FB60::sInstance = static_cast<Object0070FB60*>(block(sizeof(Object0070FB60)));
    auto* const moves = static_cast<player::PlayerPart604*>(block(sizeof(player::PlayerPart604)));
    Object0070FB60::sInstance->m18 = moves;
    him = static_cast<player::Player*>(block(sizeof(player::Player)));
    auto* const other = static_cast<player::Player*>(block(sizeof(player::Player)));
    auto* const record = static_cast<sound::Part10A464*>(block(1));   // only whether there is one
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string command;
        if (!(in >> command)) continue;
        const auto word = [&in] { std::string s; in >> s; return uint32_t(std::stoul(s, nullptr, 16)); };
        if (command == "name") {
            const uint32_t kind = word();
            names[kind].clear();
            in >> names[kind];
        } else if (command == "item") {
            std::string name;
            in >> name;
            items[name] = word();
        } else if (command == "label") {
            const uint32_t id = word();
            labels[id].clear();
            in >> labels[id];
        } else if (command == "ground") {
            sound->player = word() ? him : nullptr;
            moves->ground.kind = uint8_t(word());
            std::string name;
            in >> name;
            sead::FixedSafeString<64> record;
            record.copy(sead::SafeString(name.c_str()));
            const bool found = sound::namedByGround(*sound, record);
            std::printf("R %X %s\n", found ? 1 : 0, record.cstr());
        } else if (command == "away") {
            sound->player = word() ? him : nullptr;
            sound->m78[8] = uint8_t(word());
            sound::swordPutAway(*sound);
        } else if (command == "speak" || command == "throw") {
            sound->player = word() ? him : nullptr;
            const bool second = word() != 0;
            std::string name;
            in >> name;
            for (uint32_t& s : GameInput::sInstance->random.state) s = word();
            sound->m6C = int32_t(word());
            if (command == "speak")
                sound::speak(*sound, sead::SafeString(name.c_str()), second ? record : nullptr);
            else
                sound::thrown(*sound, second ? other : nullptr, name != "0");
            const uint32_t* const s = GameInput::sInstance->random.state;
            std::printf("last %X random %X %X %X %X\n", uint32_t(sound->m6C), s[0], s[1], s[2], s[3]);
        } else if (command == "step") {
            sound->player = word() ? him : nullptr;
            moves->ground.kind = uint8_t(word());
            for (uint32_t& s : GameInput::sInstance->random.state) s = word();
            sound->m70 = int32_t(word());
            const float rate = albw_f32_from_bits(word());
            sound::footstep(*sound, rate);
            const uint32_t* const s = GameInput::sInstance->random.state;
            std::printf("last %X random %X %X %X %X\n", uint32_t(sound->m70), s[0], s[1], s[2], s[3]);
        }
    }
    return 0;
}
