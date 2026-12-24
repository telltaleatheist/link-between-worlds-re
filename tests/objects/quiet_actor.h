// An actor for the tests whose slots the object at 0x00706E20 calls do nothing.
#ifndef ALBW_TESTS_OBJECTS_QUIET_ACTOR_H
#define ALBW_TESTS_OBJECTS_QUIET_ACTOR_H

#include "game/common/actors.h"
#include "game/common/met_actors.h"

namespace objtest {

template <class Base = albw::Actor>
struct QuietActor : Base {
    void endSetUp() override {}
    void setUp() override {}
    bool mayCalc() override { return false; }
    void calc() override {}
    void afterCalc(int32_t) override {}
};

// One Link can carry, that nothing can be done with.
struct QuietCarried : QuietActor<albw::Actor007260D0> {
    uint32_t action(uint32_t*) override { return 0; }
    int32_t act(albw::ActorDeed&) override { return 0; }
    int32_t slot6C() override { return 0; }
};

// A door that swings.
struct QuietSwingDoor : QuietActor<albw::Actor00726954> {
    uint32_t action(uint32_t*) override { return 0; }
    int32_t act(albw::ActorDeed&) override { return 0; }
};

}  // namespace objtest

#endif
