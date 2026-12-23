// sead's FixedStrTreeMap (0x14 bytes): a left-leaning red-black tree of nodes from an array, keyed by a copy of a text
// of at most KeyBuffer - 1 characters; a free node's first word names the next free one. The message manager has two
// with keys of 0x31 bytes (nodes of 0x54, from a heap); each layout archive resource has one with keys of 0x41 bytes
// (nodes of 0x64, inside the resource); each course has one of its stages, whose value is three floats (nodes of 0x6C,
// from a heap; map_course.cpp). Each map's nodes have a vtable of their own on the 3DS, whose slot +0x08
// (0x00687508, 0x00687528, 0x00687568: the same code) gives a node back; here it is Node::giveBack.
#ifndef ALBW_GAME_SEAD_STR_TREE_MAP_H
#define ALBW_GAME_SEAD_STR_TREE_MAP_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <new>

#include "game/common/not_ported.h"
#include "game/sead/heap.h"
#include "game/sead/safe_string.h"

namespace sead {

// 0x0069190C: two keys compared as the trees order them: by signed characters up to `n` (at most 0x40000), a shorter
// text first; the same pointer, or `n` 0 or less, is equal.
int32_t compareKeys(const char* a, const char* b, int32_t n);

// A map's value's size on the 3DS: a word, unless its type says otherwise.
template <class V>
struct TreeValue3ds {
    static constexpr uint32_t kSize = 4;
};

template <class V, int32_t KeyBuffer>
class StrTreeMap {
public:
    static constexpr int32_t kKeyBuffer = KeyBuffer;

    class Node {
    public:
        static constexpr uint32_t kMapAt = 0x18 + TreeValue3ds<V>::kSize;   // the offset of `map` below
        static constexpr uint32_t k3dsSize = (kMapAt + 4 + uint32_t(KeyBuffer) + 3) & ~3u;
        virtual ~Node() = default;
        // Slot +0x08: back at the front of its map's free list, the map's count one less.
        virtual void giveBack() {
            StrTreeMap* m = map;
            nextFree = m->freeHead;
            live = false;
            m->freeHead = this;
            --m->count;
        }

        Node* nextFree = nullptr;     // +0x00 while free (the vtable while in use)
        Node* left = nullptr;         // +0x04
        Node* right = nullptr;        // +0x08
        uint8_t red = 0;              // +0x0C
        const char* key = nullptr;    // +0x14 (a SafeString at +0x10)
        V value{};                    // +0x18
        StrTreeMap* map = nullptr;    // +0x1C with a value of a word (kMapAt)
        char keyBuffer[KeyBuffer];    // after it
        int32_t keyLength = 0;        // ours: how many of keyBuffer the copy wrote (then its zero)
        bool live = false;            // ours: in the tree, its first word the vtable
        bool used = false;            // ours: ever in the tree, its other words written
    };

    // The array of `n` free nodes made from the current heap (new[], 0x0010CEE0), each naming the next; with none or no
    // room the map keeps no nodes.
    void makeNodes(int32_t n) {
        if (n <= 0)
            return;
        void* block = allocFromHeap(Node::k3dsSize * uint32_t(n), nullptr, 4, sizeof(Node) * std::size_t(n));
        if (!block)
            return;
        useNodes(static_cast<Node*>(block), n);
    }
    // The `n` nodes at `array` (held by the map's owner) made the free list, each naming the next.
    void useNodes(void* array, int32_t n) {
        Node* nodes_ = static_cast<Node*>(array);
        for (int32_t i = 0; i < n; ++i)
            new (&nodes_[i]) Node;
        most = n;
        freeHead = nodes_;
        for (int32_t i = 0; i + 1 < n; ++i)
            nodes_[i].nextFree = &nodes_[i + 1];
        nodes_[n - 1].nextFree = nullptr;
        nodes = nodes_;
    }
    // A key and value added: a free node taken while the count is below the most, put in place (0x00687F18; a node of
    // the same key is given back and its place taken), the root then made black. A full map instead finds the key
    // (0x0069149C) and gives its node the value.
    void put(const SafeString& key, const V& value);
    Node* find(const char* key) const;   // 0x0069149C, from the root
    // Inlined in 0x004ADDA8 and 0x001BAAF4: every node in the tree given back in the keys' order, then the array itself; the map
    // keeps no nodes. The values are not destroyed.
    void clear();

    Node* root = nullptr;        // +0x00
    Node* freeHead = nullptr;    // +0x04
    Node* nodes = nullptr;       // +0x08
    int32_t count = 0;           // +0x0C
    int32_t most = 0;            // +0x10

private:
    Node* insert(Node* h, Node* x);   // 0x00687F18
    static void giveBackAll(Node* n);   // 0x006880E4 and 0x00688160, the same code
};

// 0x00687F18
template <class V, int32_t KeyBuffer>
typename StrTreeMap<V, KeyBuffer>::Node* StrTreeMap<V, KeyBuffer>::insert(Node* h, Node* x) {
    if (!h) {
        x->red = 1;
        x->left = nullptr;
        x->right = nullptr;
        return x;
    }
    const int32_t c = compareKeys(x->key, h->key, SafeString::kMaximumLength);
    if (c < 0) {
        h->left = insert(h->left, x);
    } else if (c > 0) {
        h->right = insert(h->right, x);
    } else {
        if (h != x) {
            x->right = h->right;
            x->left = h->left;
            x->red = h->red;
            h->giveBack();   // slot +0x08
        }
        h = x;
    }
    if (h->right && h->right->red == 1 && !(h->left && h->left->red == 1)) {   // rotated left
        Node* r = h->right;
        h->right = r->left;
        r->left = h;
        r->red = h->red;
        h->red = 1;
        h = r;
    }
    if (h->left && h->left->red == 1 && h->left->left && h->left->left->red == 1) {   // rotated right
        Node* l = h->left;
        h->left = l->right;
        l->right = h;
        l->red = h->red;
        h->red = 1;
        h = l;
    }
    if (h->left && h->left->red == 1 && h->right && h->right->red == 1) {   // the colors flipped
        h->red = h->red == 0 ? 1 : 0;
        h->left->red = h->left->red == 0 ? 1 : 0;
        h->right->red = h->right->red == 0 ? 1 : 0;
    }
    return h;
}

// 0x006880E4, 0x00688160
template <class V, int32_t KeyBuffer>
void StrTreeMap<V, KeyBuffer>::giveBackAll(Node* n) {
    if (n->left)
        giveBackAll(n->left);
    n->giveBack();
    if (n->right)
        giveBackAll(n->right);
}

template <class V, int32_t KeyBuffer>
void StrTreeMap<V, KeyBuffer>::clear() {
    if (!nodes)
        return;
    if (root)
        giveBackAll(root);
    count = 0;
    root = nullptr;
    freeBlock(nodes);   // 0x0058FA08, once each node names the next again
    most = 0;
    freeHead = nullptr;
    nodes = nullptr;
}

// 0x0069149C
template <class V, int32_t KeyBuffer>
typename StrTreeMap<V, KeyBuffer>::Node* StrTreeMap<V, KeyBuffer>::find(const char* key) const {
    Node* n = root;
    while (n) {
        const int32_t c = compareKeys(key, n->key, SafeString::kMaximumLength);
        if (c == 0)
            return n;
        n = c < 0 ? n->left : n->right;
    }
    return nullptr;
}

// Inlined where a map is put in: 0x004AE144 (0x004AE338 to 0x004AE490), 0x004AE4E0 (0x004AE678 to 0x004AE7BC),
// 0x004AE81C (0x004AECAC to 0x004AEDFC), 0x0026E810 (0x0026E888 to 0x0026EA54), and 0x001BAD4C (0x001BB3B8 to
// 0x001BB5AC, the find inlined too).
template <class V, int32_t KeyBuffer>
void StrTreeMap<V, KeyBuffer>::put(const SafeString& key, const V& value) {
    if (count >= most) {
        if (Node* n = find(key.cstr()))
            n->value = value;
        return;
    }
    Node* x = freeHead;
    if (!x && root)   // FIX (A): docs/fixes.md
        albw::originalFaults(0x00691918, "a tree map below its most with no free node: a null node's key read");
    if (!x)   // FIX (A): docs/fixes.md
        albw::originalFaults(0x00687F64, "a tree map below its most with no free node: a null node coloured");
    freeHead = x->nextFree;
    x->left = nullptr;
    x->right = nullptr;
    x->red = 1;
    x->value = value;
    x->map = this;
    x->keyBuffer[KeyBuffer - 1] = '\0';
    int32_t length = key.calcLength();
    if (KeyBuffer <= length)
        length = KeyBuffer - 1;
    std::memcpy(x->keyBuffer, key.cstr(), std::size_t(length));   // 0x0010E3C4
    x->keyBuffer[length] = '\0';
    x->keyLength = length;
    x->key = x->keyBuffer;
    x->live = true;
    x->used = true;
    ++count;
    root = insert(root, x);
    root->red = 0;
}

}  // namespace sead

#endif
