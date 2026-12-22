// An actor for the tests whose slots the object at 0x00706E20 calls do nothing.
#ifndef ALBW_TESTS_OBJECTS_QUIET_ACTOR_H
#define ALBW_TESTS_OBJECTS_QUIET_ACTOR_H

#include "game/common/actors.h"

namespace objtest {

template <class Base = albw::Actor>
struct QuietActor : Base {
    void endSetUp() override {}
    void setUp() override {}
    bool mayCalc() override { return false; }
    void calc() override {}
    void afterCalc(int32_t) override {}
};

}  // namespace objtest

#endif
