// The 0x170-byte singleton the render task's prepare makes at 0x0070B898 (0x00503BE4, constructor 0x00503E54) and sets
// up next (0x00503A8C; docs/startup-world.md, "Start-up E" and "Start-up F1"): the layout system's archives. What its
// parts are for is read from their code: the 17 layout archives' resources (Lyt_Boot.arc to Lyt_Stadium.arc), a ring
// of up to 17 entries naming them (each asked in turn by three slots, 0x00359344, 0x003593D4 and 0x003592C4), the font
// rectangle drawer, the factory the archives are made by and the allocator the font code takes its blocks from. The
// binary has no type names; these names are ours.
#ifndef ALBW_GAME_COMMON_OBJECT_0070B898_H
#define ALBW_GAME_COMMON_OBJECT_0070B898_H

#include <cstdint>

#include "game/graphics/font_rect_drawer.h"
#include "game/layout/resource_accessor.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/singleton.h"

namespace sead {
class Heap;
}

namespace albw {

// The part at +0x54 (vtable 0x006E36D4 over its base's 0x006EFE98, 0x003FE194): a ring of indices into the 17 entries
// after it (sead's RingBuffer layout: the buffer, its size, the head and the count).
struct Ring0070B898 : nw::lyt::ResourceAccessor {
    static constexpr int32_t kEntries = 0x11;
    // 0x003FE194, then the rest of 0x00503E54 from 0x00503E60.
    Ring0070B898();

    // Slot +0x0C (0x00359344): the first of the ring's archives, oldest first, that has the file.
    nw::lyt::ResPtr getResourcePtr(uint32_t type, const char* name, uint32_t* size, uint32_t reader) override;
    // Slot +0x10 (0x003593D4): the first font the ring's archives, oldest first, give.
    const nw::font::Font* getFont(const char* name, const char* nameEnd) override;
    // Slot +0x14 (0x003592C4): the first of the ring's archives, oldest first, that has the texture.
    const nw::lyt::TexInfo* getTexture(const char* name, const char* nameEnd) override;
    // The accessor of the archive the ring's `i`th index names (FIX (A): a null archive's, the word 0xB4, is called
    // through at `reader`).
    nw::lyt::ResourceAccessor* entryAccessor(int32_t i, uint32_t reader) const;

    int32_t* ringBuffer;      // +0x04: the indices at +0x14
    int32_t ringSize;         // +0x08: 17
    int32_t ringHead = 0;     // +0x0C
    int32_t ringCount = 0;    // +0x10
    int32_t ring[kEntries];   // +0x14: left as the heap's memory was
    // +0x58: what the ring's indices name, all null when made: each the part at +0xB4 of an archive's resource, kept
    // here as the resource (a null resource's is the word 0xB4).
    sead::NamedResource* entries[kEntries];
};

// The resource factory at +0x120 (vtable 0x006F6E94): not in the resource manager's list when made. Its slot +0x1C
// (0x006892D0) makes a layout archive resource (layout_resource.h).
class Factory0070B898 : public sead::ResourceFactory {
public:
    explicit Factory0070B898(uint32_t address3ds) : ResourceFactory(address3ds) {}
    sead::LoadedResource* newResource_(sead::Heap* heap, int32_t alignment) override;
};

// The allocator at +0x16C (vtable 0x006F8128) the set-up gives the font code.
struct Allocator0070B898 : font::Allocator {
    // 0x0058FAA0: a block from the current heap (0x0058FAAC); null with no room.
    void* alloc(uint32_t size, uint32_t alignment, std::size_t hostSize) override;
    // 0x00503BDC: given back (0x0058FA5C).
    void free(void* block) override;
};

// The 17 layout archives' names (sead::SafeStrings at 0x0074F5C0, 8 bytes apart, made by the static initializer
// 0x005A123C): "Lyt_Boot" to "Lyt_Stadium", the last empty.
extern const char* const kLayoutArchives[17];

class Object70B898 {
public:
    static constexpr uint32_t k3dsSize = 0x170;

    static Object70B898* sInstance;                                    // 0x0070B898
    static sead::SingletonDisposer<Object70B898>* sSingletonDisposer_;   // 0x0070B89C
    // 0x00503BE4: made once in `heap` (the current heap when null); with no room, null.
    static Object70B898* createInstance(sead::Heap* heap);
    // What the disposer's destructor (vtable 0x006F8144, 0x00503C48) does past its check: the parts at +0x120 and +0xF0
    // destroyed, the instance let go. Not ported, stops the program.
    static void deleteSingleton_();

    // 0x00503E54, after the disposer.
    Object70B898(sead::Heap* disposerHeap, uint32_t address3ds);

    // 0x00503A8C: the factory registered for ".arc" files, the allocator given to the font code, the font drawer built
    // from World/Shader/nwfont2_RectDrawerShader.shbin, the archives' slots cleared, then Lyt_Common asked for.
    void setUp();
    // 0x00503CA4: archive `index` (Lyt_<name>.arc under "/Archive") loaded with the factory, in `heap` when given, and
    // put in the ring; an empty name takes Lyt_Common's resource.
    void loadArchive(int32_t index, sead::Heap* heap);
    // 0x00503970: archive `index` let go: out of the ring, its slot emptied; the resource itself stays with its heap. Nothing
    // for 2, Lyt_Common's, or an empty slot; 0x11 or more reads and empties the first slot. FIX (A): for those the original
    // also writes a zero past the ring's entries, which ours leaves out; and with no object it reads through null.
    static void dropArchive(Object70B898* self, uint32_t index);
    // What setUp calls for Lyt_Common (loadArchive): the tests cut it.
    static void (*sLoadArchive)(Object70B898&, int32_t, sead::Heap*);

    // Set by 0x005A123C next to the singleton's words (0x0070B8A0: -1 twice; 0x0070B8A8: 0 twice); their readers are
    // not traced.
    static int32_t sWords8A0[2];
    static uint32_t sWords8A8[2];

    sead::SingletonDisposer<Object70B898> singletonDisposer;   // +0x000
    sead::NamedResource* archives[Ring0070B898::kEntries] = {};   // +0x010: left by the constructor, cleared by setUp
    Ring0070B898 ring;                                         // +0x054
    font::RectDrawer rectDrawer;                               // +0x0F0
    Factory0070B898 factory;                                   // +0x120
    Allocator0070B898 allocator;                               // +0x16C
};

}  // namespace albw

#endif
