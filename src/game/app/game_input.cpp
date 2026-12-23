// The game's input singleton, decompiled by hand (game/app/game_input.h).
#include "game/app/game_input.h"

#include <cstring>
#include <new>

#include "game/common/mem_copy.h"
#include "game/app/engine_singleton.h"
#include "game/common/fader_set.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/common/object_0070b850.h"
#include "game/common/world_objects.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/heap.h"

namespace albw {

GameInput* GameInput::sInstance;
sead::SingletonDisposer<GameInput>* GameInput::sSingletonDisposer_;
const char16_t GameInput::kDefaultName[] = u"Link";
const char16_t* GameInput::sDefaultName = GameInput::kDefaultName;

// 0x0019AB64
GameInput* GameInput::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(GameInput));
        if (!block) {
            sSingletonDisposer_ = nullptr;
            sInstance = nullptr;
            return nullptr;
        }
        GameInput* input = new (block) GameInput(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = input;
        sInstance = input;
    }
    return sInstance;
}

// 0x0019ABC8: the wrappers go with the vector destructor 0x00100950 and the base's destructor (0x0049828C), last first.
void GameInput::deleteSingleton_() {
    for (int32_t i = kWrappers - 1; i >= 0; --i)
        sInstance->wrapper(i)->~GamePadWrapper();
    sInstance = nullptr;
}

// 0x0019AF4C
GameInput::GameInput(sead::Heap* disposerHeap, uint32_t address3ds)
    : sead::SingletonDisposer<GameInput>(disposerHeap, address3ds) {
    for (int32_t i = 0; i < kWrappers; ++i)
        new (wrapperStorage[i]) GamePadWrapper(address3ds + 0x10 + 0x190 * static_cast<uint32_t>(i));
    name = sDefaultName;
    sead::ControllerMgr* mgr = sead::ControllerMgr::sInstance;
    if (!mgr)
        originalFaults(0x0019AFA8, "no input task: its controllers' count is read at 0xD0");
    sead::Controller* first = mgr->controllers.ptrNum != 0 ? mgr->controllers.at(0) : nullptr;
    for (int32_t i = 0; i < kWrappers; ++i) {
        wrapper(i)->registerWith(first, true);
        wrapper(i)->base.setPadRepeat(0xFF0000, 0x14, 6);
    }
    nn::os::GetSystemTick();   // into a stack value nothing reads
    random.init(static_cast<uint32_t>(nn::os::GetSystemTick()));
}

// 0x0019ACC8
void GameInput::prepareBuffer(sead::Heap* heap) {
    if (buffer)
        return;
    settings.init();
    settings.m08 = 2;
    settings.m18 = 0x1F;
    settings.m24 = 5;
    settings.m20 = 0xA;
    settings.m112[2] = 1;
    settings.m112[4] = 1;
    settings.m112[3] = 0;
    bufferSize = settings.bufferSize(false, false);
    buffer = sead::allocFromHeap(bufferSize, heap, 0x1000, bufferSize);
}

// 0x003E40F4
void InputSettings::init() {
    m00 = 0;
    m04 = 1;
    m08 = 0;
    m0C = 0;
    m10 = 0;
    m14 = 0;
    m18 = 0;
    m1C = 0;
    m20 = 0xFDE8;
    m22 = 0;
    m24 = 0;
    std::memset(m26, 0, sizeof(m26));
    m8C = 0;
    mem_clear(m90, sizeof(m90));
    static const uint8_t k112[12] = {0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0};
    std::memcpy(m112, k112, sizeof(m112));
    m354 = 0;
    for (uint32_t& w : m120)
        w = 0xFFFFFFFF;
    m130 = 0;
    m134 = 0;
    for (uint32_t& w : m138)
        w = 0xFFFFFFFF;
    m148 = 0;
    m14C = 0;
    mem_clear(m150, sizeof(m150));
}

// 0x003E41D0. Unsigned arithmetic throughout, as the original's.
uint32_t InputSettings::bufferSize(bool a, bool b) const {
    if (m10 != 0)
        return m10 >= 3 ? 0xFFFFFFFFu : 0u;
    const uint32_t first = (5u + 2u * m20) & ~3u;
    uint32_t sum = ((3u + 2u * (0x53u * m22)) & ~3u) + first;
    if (a)
        sum += 0x44;
    if (b)
        sum += 0xA46C;
    uint32_t other = first;
    if (m1C & 1)
        other += 0x44;
    if (m1C & 2)
        other += 0xA46C;
    const uint32_t larger = sum >= other ? sum : other;
    return (larger + 0xFFF) & ~0xFFFu;
}

// 0x0019AA9C. FIX (A): the original takes any index and works past the four wrappers.
void GameInput::release(int32_t i, int32_t frames) {
    if (uint32_t(i) >= uint32_t(kWrappers))
        originalFaults(0x0019AAAC, "a wrapper past the four");
    released[i] = released[i] <= frames ? frames : released[i];
    wrapper(i)->unregister();
    if (m670 != 0 && i == 2)
        wrapper(2)->setIdle();   // slot +0x14
}

// 0x0019ADE8. FIX (A): the original takes any index, and reads its singletons through null when there are none.
void GameInput::follow(int32_t i) {
    if (uint32_t(i) >= uint32_t(kWrappers))
        originalFaults(0x0019AE54, "a wrapper past the four");
    bool letGo = false;
    if (i != 3) {
        if (FaderSet::busy(FaderSet::sInstance)) {   // 0x00520B48
            letGo = true;
        } else if (i != 1 && Object0070B728::sInstance && Object0070B728::sInstance->m44) {
            letGo = true;
        } else {
            if (!EngineSingleton::sInstance)
                originalFaults(0x0019AE3C, "no engine singleton: its +0x22 read through null");
            letGo = EngineSingleton::sInstance->m22 != 0 && i <= 1;
        }
    }
    GamePadWrapper& w = *wrapper(i);
    if (!letGo) {
        if (released[i] <= 1) {
            sead::ControllerMgr* const mgr = sead::ControllerMgr::sInstance;
            if (!mgr)
                originalFaults(0x0019AE70, "no input task: its controllers' count read through null");
            w.registerWith(mgr->controllers.ptrNum != 0 ? mgr->controllers.at(0) : nullptr, true);
        }
    } else {
        w.unregister();
        const Object0070FB60* const link = Object0070FB60::sInstance;
        if (link && link->stateFlag4000())
            w.base.leftStick[0] = w.base.leftStick[1] = 0.0f;
        else
            w.setIdle();   // slot +0x14
        if (!Object70B850::sInstance)
            originalFaults(0x00166488, "no menus' stack: its count read through null");
        Object70B850::sInstance->restartFor(i);
    }
    if (released[i] > 0)
        --released[i];
}

// 0x0019AD50. FIX (A): the original takes any index, and reads its singletons through null when there are none.
void GameInput::followAgain(int32_t i) {
    if (!sInstance)
        originalFaults(0x0019AD68, "no input singleton: a wrapper read off null");
    if (uint32_t(i) >= uint32_t(kWrappers))
        originalFaults(0x0019AD68, "a wrapper past the four");
    GamePadWrapper& w = *sInstance->wrapper(i);
    if (w.isEnable || i == 3)
        return;
    const sead::ControllerMgr* const mgr = sead::ControllerMgr::sInstance;
    if (!mgr)
        originalFaults(0x0019AD8C, "no input task: its controllers' count read through null");
    w.registerWith(mgr->controllers.ptrNum != 0 ? mgr->controllers.at(0) : nullptr, true);
    w.setIdle();   // slot +0x14
    const sead::ControllerBase& last = sInstance->wrapper(3)->base;
    w.calc(last.padHold, (last.pointerFlag & 1) != 0);   // slot +0x10
}

// 0x004AB57C
void GameInput::step() {
    if (!sInstance)
        originalFaults(0x004AB594, "no input singleton: +0x670 written through null");
    sInstance->m670 = 1;
    sInstance->follow(0);
    sInstance->follow(1);
    if (!Object70B850::sInstance)
        originalFaults(0x0016672C, "no menus' stack: +0xA4 read through null");
    Object70B850::sInstance->step();
    if (!Object70B800::sInstance)
        originalFaults(0x0012E878, "no interface: its nodes read through null");
    Object70B800::sInstance->stepNodes();   // 0x0012E878
    sInstance->m670 = 0;
    sInstance->follow(2);
}

}  // namespace albw
