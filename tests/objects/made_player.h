// Link's parts for the tests: objects of the game's own classes that no heap holds and nothing destroys, and a state machine whose
// answers to who asks whether he may go are the test's.
#ifndef ALBW_TESTS_OBJECTS_MADE_PLAYER_H
#define ALBW_TESTS_OBJECTS_MADE_PLAYER_H

#include <cstring>
#include <functional>
#include <new>

#include "game/player/hit_receiver.h"
#include "game/player/player.h"
#include "game/player/player_host.h"
#include "game/player/player_model.h"
#include "game/player/player_parts.h"
#include "game/player/state_machine.h"

namespace objtest {

// Made anew each time it is asked for.
template <class T>
struct Kept {
    alignas(T) unsigned char bytes[sizeof(T)] = {};
    template <class... Args>
    T& renew(Args&&... args) {
        std::memset(bytes, 0, sizeof bytes);
        return *new (bytes) T(static_cast<Args&&>(args)...);
    }
    T& get() { return *reinterpret_cast<T*>(bytes); }
    const T& get() const { return *reinterpret_cast<const T*>(bytes); }
    T* operator->() { return &get(); }
    const T* operator->() const { return &get(); }
};

// All zero and never constructed: what is read of it is set.
template <class T>
struct Bare : Kept<T> {
    T& clear() {
        std::memset(this->bytes, 0, sizeof this->bytes);
        return this->get();
    }
};

// What answers 0x0053FD30 once the state itself lets him go: someone in the class 0x007261E8 has him, and the event of a way in is
// asked for by `may`.
struct MayHost : albw::player::GameHost {
    std::function<bool()> may = [] { return false; };
    albw::Object0070B728 game;
    Bare<albw::Object0070B728Part44> talk;
    MayHost() { game.m44 = &talk.get(); }
    albw::Object0070B728* object70B728() override { return &game; }
    bool isActorType7261E8(albw::Object0070B728Part44*) override { return true; }
    int32_t call584A38(albw::Object0070B728*, albw::Object0070B728Part44*) override { return may() ? 1 : 0; }
};

// The kinds of action that are not ported, made and left without a word.
struct QuietActions : albw::player::StandInLog {
    void built(uint32_t) override {}
    void left(uint32_t) override {}
    void entered(uint32_t handler, const albw::player::StateChange&) override { albw::notPorted(handler); }
    void framed(uint32_t handler, int16_t, uint32_t) override { albw::notPorted(handler); }
    void hit(uint32_t handler) override { albw::notPorted(handler); }
    static void use() {
        static QuietActions quiet;
        albw::player::g_standInLog = &quiet;
    }
};

// His machine, waiting (its action is one that does nothing).
struct MadeMachine {
    MayHost host;
    Kept<albw::player::Player> of;
    Kept<albw::player::ActionSlot> room;
    Kept<albw::player::StateMachine> kept;
    albw::player::StateMachine& renew() {
        QuietActions::use();
        albw::player::StateMachine& m = kept.renew(host, room.renew());
        m.m4C = &of.renew();
        m.buildAction(1);
        return m;
    }
    albw::player::StateMachine& get() { return kept.get(); }
    albw::player::StateMachine* operator->() { return &get(); }
};

}  // namespace objtest

#endif
