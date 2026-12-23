// What both kinds of links share: how their files are read, and how a link leaves its user (effect_links.cpp,
// sound_links.cpp).
#ifndef ALBW_GAME_EFFECT_LINK_READ_H
#define ALBW_GAME_EFFECT_LINK_READ_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/effect/effect_links.h"
#include "game/sead/heap.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace links {

inline constexpr float kIdentity[12] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0};   // 0x007A96F0

// FIX (A), here and at each originalFaults of the links: a read or a write through null stops (docs/fixes.md).
template <class T>
T& there(T* object, uint32_t at) {
    if (!object)
        originalFaults(at, "something a link needs is not there: used through null");
    return *object;
}

// A place in a link file. FIX (A): a read past the file's end, which the original makes in whatever follows it, stops.
inline const uint8_t* at(const LinkFile& file, uint32_t offset, uint64_t bytes, uint32_t pc) {
    if (offset > file.size || file.size - offset < bytes)
        originalFaults(pc, "a link file read past its end");
    return file.data + offset;
}
inline uint32_t word(const LinkFile& file, uint32_t offset, uint32_t pc) { return albw_ctr::le32(at(file, offset, 4, pc)); }
inline const char* text(const LinkFile& file, uint32_t offset, uint32_t pc) {
    const uint8_t* const p = at(file, offset, 1, pc);
    if (!std::memchr(p, 0, file.size - offset))
        originalFaults(pc, "a link file's text read past the file's end");
    return static_cast<const char*>(static_cast<const void*>(p));
}

inline bool same(const char* a, const char* b) { return std::strcmp(a, b) == 0; }   // 0x0010FBAC

// `count` objects of `size` bytes from `heap` (the current one when null), each made; null with no room.
template <class T>
T* makeArray(int32_t count, uint32_t size, sead::Heap* heap) {
    const uint32_t n = static_cast<uint32_t>(count);
    void* const block = sead::allocFromHeap(n * size, heap, 4, sizeof(T) * std::size_t(n));   // 0x0010CEE0
    if (!block)
        return nullptr;
    T* const made = static_cast<T*>(block);
    for (uint32_t i = 0; i < n; ++i)
        new (&made[i]) T;
    return made;
}

// The user of `name` in `heap`, among `users`; null for none.
template <class User>
User* findUser(const sead::ListImpl& users, const char* name, const sead::Heap* heap) {
    for (const sead::ListNode* n = users.front(); n != users.end(); n = n->next) {
        User* const one = static_cast<const sead::TListNode<User>*>(n)->data;
        if (one->heap == heap && same(one->name, name))
            return one;
    }
    return nullptr;
}

// 0x004A3AC4 (effects), 0x004A74D8 (sounds): the link taken out of its user's, and a user with none left out of its pool's
// and its block given back. The user's part of the file and the link's own blocks stay in the heap, as in the original.
template <class User, class Link>
void leaveUser(sead::ListImpl& users, Link& link) {
    User* const user = link.user;
    user->links.erase(&link.node);
    if (user->links.count != 0)
        return;
    users.erase(&user->node);
    sead::freeBlock(user);   // 0x0058FA5C
}

}  // namespace links
}  // namespace albw

#endif
