// The audio manager (game/sound/audio_mgr.h), decompiled by hand.
#include "game/sound/audio_mgr.h"

#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"

namespace albw {
namespace sound {

AudioMgr* AudioMgr::sInstance = nullptr;
sead::SingletonDisposer<AudioMgr>* AudioMgr::sSingletonDisposer_ = nullptr;

namespace {

AudioMember* memberOf(sead::ListNode* node) {
    return static_cast<sead::TListNode<AudioMember>*>(node)->data;
}

}  // namespace

// 0x0049E74C
AudioMgr* AudioMgr::createInstance(sead::Heap* heap) {
    if (!sInstance) {
        void* block = sead::allocFromHeap(k3dsSize, heap, 4, sizeof(AudioMgr));
        if (!block)
            originalFaults(0x0010DA88, "no room for the audio manager: its disposer is built at address 4");
        AudioMgr* m = new (block) AudioMgr(heap, sead::Heap::address3ds(block));
        sSingletonDisposer_ = &m->singletonDisposer;
        sInstance = m;
    }
    return sInstance;
}

// 0x0049E800
void AudioMgr::deleteInstance() {
    if (!sSingletonDisposer_)
        return;
    sead::SingletonDisposer<AudioMgr>* d = sSingletonDisposer_;
    sSingletonDisposer_ = nullptr;
    d->~SingletonDisposer();
    if (sInstance) {
        AudioMgr* m = sInstance;
        m->~AudioMgr();
        sead::freeBlock(m);
    }
    sInstance = nullptr;
}

// 0x0049E84C, past its check
void AudioMgr::deleteSingleton_() {
    if (!sInstance)
        originalFaults(0x0049E878, "the audio manager's disposer with no instance");
    sInstance->~AudioMgr();
    sInstance = nullptr;
}

// 0x004A081C
void AudioMgr::prepareTask(const void* parameter) {
    sead::Heap* heap = sead::HeapMgr::getCurrentHeap();
    // The root prepare's only call of the preset (0x00588054, at 0x004ECB20) gives the task the sound system's
    // Links109758, the type the original's test takes; null stays null.
    Links109758* links = static_cast<Links109758*>(const_cast<void*>(parameter));
    createInstance(heap)->start(links, heap);
}

// The constructor inlined in 0x0049E74C: the disposer in `disposerHeap` (the current heap when null), the rest zero,
// the members' list empty (its offset 4).
AudioMgr::AudioMgr(sead::Heap* disposerHeap, uint32_t address3ds) : singletonDisposer(disposerHeap, address3ds + 4) {
    members.offset = 4;
}

// 0x0049EC8C
AudioMgr::~AudioMgr() {
    stop();
    if (ownsFramework && framework) {
        framework->destroy();
        framework = nullptr;
    }
    if (ownsPlayer && player) {
        player->destroy();
        player = nullptr;
    }
    if (ownsThird && third) {
        sead::freeBlock(third);   // 0x00493EDC
        third = nullptr;
    }
}

// 0x0049E9DC
void AudioMgr::start(Links109758* links, sead::Heap* heapArg) {
    heap = heapArg ? heapArg : sead::HeapMgr::getCurrentHeap();
    if (links) {
        framework = links->framework;
        third = links->third;
        player = links->player;
        holder = links->holder;
        while (links->list14.size() != 0) {   // 0x0049F688 takes each off the front
            sead::ListNode* node = links->list14.front();
            node->erase_();
            links->list14.count -= 1;
            members.pushBack(node);
        }
    }
    if (!framework) {
        void* block = sead::allocFromHeap(Part10B6E0::k3dsSize, heapArg, 4, sizeof(Part10B6E0));
        framework = block ? new (block) Part10B6E0(sead::Heap::address3ds(block)) : nullptr;
        ownsFramework = 1;
    }
    if (!player) {
        void* block = sead::allocFromHeap(Part10B64C::k3dsSize, heapArg, 4, sizeof(Part10B64C));
        player = block ? new (block) Part10B64C(sead::Heap::address3ds(block)) : nullptr;
        ownsPlayer = 1;
    }
    if (!third) {
        third = game_new_in<Part493EAC>(heapArg, 4);
        ownsThird = 1;
    }
    if (framework)
        framework->start();
    if (player)
        player->start();
    if (third)
        third->attach(this);
    if (holder)
        holder->open(this);
    for (sead::ListNode* n = members.front(); n != members.end();) {
        AudioMember* m = memberOf(n);
        m->start(this, heapArg);
        n = m->node.next;
    }
    if (holder)
        holder->setUp();
    started = 1;
}

// 0x0049E92C
void AudioMgr::stop() {
    if (!started)
        return;
    if (player)
        player->stop();
    if (holder)
        holder->stop();
    for (sead::ListNode* n = members.front(); n != members.end();) {
        AudioMember* m = memberOf(n);
        m->stop();
        n = m->node.next;
    }
    if (framework)
        framework->stop();
    started = 0;
}

// 0x004A07E0
void AudioMgr::calcTask() {
    if (sInstance)
        sInstance->calc();
}

// 0x0049E89C
void AudioMgr::calc() {
    if (!started)
        return;
    if (player)
        player->calc();    // slot +0x18
    if (third)
        third->update();   // slot +0x0C
    for (sead::ListNode* n = members.front(); n != members.end();) {
        AudioMember* m = memberOf(n);
        m->calc();   // slot +0x1C
        n = m->node.next;
    }
}

// 0x0057E050
bool AudioMgr::anyMemberSlot2C() const {
    for (const sead::ListNode* n = members.front(); n != members.end();) {
        AudioMember* m = memberOf(const_cast<sead::ListNode*>(n));
        if (m->slot2C())
            return true;
        n = m->node.next;
    }
    return false;
}

}  // namespace sound
}  // namespace albw
