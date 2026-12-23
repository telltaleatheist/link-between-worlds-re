// Changes of state made up, for the tests of StateMgr::changeState's copies (first_ops.h, startup_cli.cpp).
#ifndef ALBW_TESTS_MADE_UP_CHANGE_H
#define ALBW_TESTS_MADE_UP_CHANGE_H

#include <cstdint>
#include <functional>
#include <string>

#include "game/common/state_mgr.h"

namespace objtest {
namespace first_ops {

// A change of state made up: from state a to state b, b with no enter handler (n) or one of the test's (e), a with an
// exit handler of the test's (x), a logger set (l). Each of the test's handlers notes whether it was called on the
// machine's owner, and the exit handler the state it was given. The change is changeState's unless `call` makes it.
inline std::string gNotes;
inline const void* gOwner = nullptr;
template <class Owner>
struct StandIns : Owner {
    void enter() { gNotes += static_cast<Owner*>(this) == gOwner ? ";e1" : ";e0"; }
    void exit(int32_t next) {
        gNotes += static_cast<Owner*>(this) == gOwner ? ";x1," : ";x0,";
        gNotes += std::to_string(next);
    }
};
template <class Owner>
void changeMadeUp(albw::StateMgr<Owner>& m, int8_t a, int8_t b, const std::string& how,
                  const std::function<void()>& call = {}) {
    static albw::StateTimeline logger;   // never read: ours stops at a logger's change
    const auto has = [&](char c) { return how.find(c) != std::string::npos; };
    gNotes.clear();
    gOwner = m.owner;
    m.current = a;
    m.timeline = has('l') ? &logger : nullptr;
    const auto enter = has('n') || has('e') ? m.enter[b] : nullptr;
    const auto exit = has('x') ? m.exit[a] : nullptr;
    if (has('n'))
        m.enter[b] = nullptr;
    if (has('e'))
        m.enter[b] = static_cast<typename albw::StateMgr<Owner>::Func>(&StandIns<Owner>::enter);
    if (has('x'))
        m.exit[a] = static_cast<typename albw::StateMgr<Owner>::ExitFunc>(&StandIns<Owner>::exit);
    if (call)
        call();
    else
        m.changeState(b);
    if (has('n') || has('e'))
        m.enter[b] = enter;
    if (has('x'))
        m.exit[a] = exit;
}

}  // namespace first_ops
}  // namespace objtest

#endif
