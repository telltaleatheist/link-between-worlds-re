// The game's state machines, the parts shared by every owner (game/common/state_mgr.h).
#include "game/common/state_mgr.h"

#include "crt/arm_float.h"

namespace albw {

// 0x0010BEC4 (inlined in 0x00107018, so the caller names the instruction that reads the name).
void StateMgrBase::setStateName(int32_t i, const sead::SafeString& text, uint32_t faultAt) {
    Name* name = static_cast<uint32_t>(nameNum) > static_cast<uint32_t>(i) ? &names[i] : names;
    if (!name)
        originalFaults(faultAt, "a state name with no names");   // its text pointer read through null
    name->copy(text);
}

void StateMgrBase::allocNames(uint8_t count_) {
    if (count_ == 0)
        return;
    void* block = sead::allocFromHeap(8u + kName3dsSize * count_, nullptr, 4, count_ * sizeof(Name));
    if (!block)
        return;
    Name* made = static_cast<Name*>(block);
    for (uint32_t i = 0; i < count_; ++i)
        new (&made[i]) Name();   // 0x0010BDF0
    names = made;
    nameNum = count_;
}

// 0x00352210
void StateTimeline::logFrame(int32_t line, float frame) {
    if (m20 && m3B)
        m20->setFrame(albw_f32_to_s32(frame), line);
    if (m24 && m3C)
        m24->setFrame(albw_f32_to_s32(frame), line);
}

}  // namespace albw
