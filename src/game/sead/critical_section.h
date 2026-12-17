// sead::CriticalSection over the host's mutex. It is recursive: the original takes a heap's lock again while
// holding it (0x0049CB68 holds it and calls 0x0010CBE8, which takes it).
#ifndef ALBW_GAME_SEAD_CRITICAL_SECTION_H
#define ALBW_GAME_SEAD_CRITICAL_SECTION_H

#include <mutex>

namespace sead {

class CriticalSection {
public:
    void lock() { mutex_.lock(); }      // 0x0010C0B8
    void unlock() { mutex_.unlock(); }  // 0x0010EEE0

private:
    std::recursive_mutex mutex_;
};

}  // namespace sead

#endif
