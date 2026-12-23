// sead's resource manager as the start-up makes it: three empty lists and its default factory (docs/native-objects.md,
// "The start-up"). Class names follow sead's; the binary has no type names.
#ifndef ALBW_GAME_SEAD_RESOURCE_MGR_H
#define ALBW_GAME_SEAD_RESOURCE_MGR_H

#include <cstdint>
#include <memory>

#include "game/sead/disposer.h"
#include "game/sead/list.h"
#include "game/sead/safe_string.h"
#include "game/sead/singleton.h"

namespace sead {

class FileDevice;
class Heap;

class ResourceMgr;
class ResourceFactory;

// sead's resource base (0x0048FB4C, vtable 0x006F57F0, 0x24 bytes): what every factory makes, found again with
// dynamic_cast. The original's slot 0 of the object (given a static runtime-type record) says whether it is the wanted
// kind, as sead's DynamicCast does. The factory loader (0x0049A778) fills the four words from +0x14 from the file's
// read; their names are ours, from that use.
class LoadedResource {
public:
    static constexpr uint32_t k3dsSize = 0x24;

    LoadedResource() = default;   // 0x0048FB4C
    // 0x0048FBB4: the file's bytes go back to the heap holding them when the read said so (bit 0 of +0x20).
    virtual ~LoadedResource();
    // Slot +0x0C: destroyed, then its block given back (0x0058FA5C). The base's is 0x0048FB80; a named resource's
    // (0x0058FA4C) and a .ctpk resource's (0x00234A44) are the same code, a .bch resource's (0x002347C8) its own parts
    // first.
    void destroy();
    // Slot +0x14 (0x0057E700): the alignment the file is read with when the load gives none.
    virtual int32_t loadAlignment() const { return 4; }
    // Slot +0x18: the resource built from the file's bytes, in `heap`. The base's (0x0048FB48) does nothing.
    virtual void create_(uint8_t* bytes, uint32_t size, Heap* heap);

    // 0x0048FAF8: the file's bytes given to a resource that has none (`needUnload`: they go back to their heap with it) and
    // the resource built from them; nothing for one that has its bytes.
    void setBytes(uint8_t* bytes, uint32_t size, uint32_t roundup, bool needUnload, Heap* heap);

    // +0x04 to +0x10: an empty list node holding the resource (+0x0C points at it); nothing ported reads it.
    uint8_t* data = nullptr;    // +0x14: the file's bytes
    uint32_t dataSize = 0;      // +0x18: how many were read
    uint32_t roundupSize = 0;   // +0x1C: the read's word at +0x20
    uint32_t flags = 0;         // +0x20: bit 0, the bytes go back to their heap with the resource
    std::shared_ptr<void> beside;   // ours: what the game writes over the file's words, kept beside them (#847)
};

// The resource the resource root's load (0x001E1EDC) gives (vtable 0x006C7C18, 0xB4 bytes): sead's resource base
// (0x0048FB4C, vtable 0x006F57F0, 0x24 bytes), a name and the two bytes the load writes. The load's own factory
// (0x00689240, vtable 0x006F6E6C) makes one; the .bch resource (0x00234700) is built on one. The load keeps it only
// when it is one, as the original's type check (slot 0 against 0x00725B38, 0x00520B98) does: here dynamic_cast. The
// base's words (+0x04 to +0x20) are not here: nothing ported reads them.
class NamedResource : public LoadedResource {
public:
    static constexpr uint32_t k3dsSize = 0xB4;

    // Slot +0x1C (0x0014AFE4, nothing): what it has in VRAM put back in main memory, in `heap`, when the stage it belongs to is
    // walked out of.
    virtual void leaveVram(Heap*) {}
    // Slot +0x20 (0x0014AFE0, nothing): told just before all of its heap is dropped at once.
    virtual void letGo() {}

    FixedSafeString<128> name;   // +0x24: the path the load was given
    uint8_t slotIndex = 7;       // +0xB0: the resource root's slot it was loaded for (7: none)
    int8_t recordIndex = -1;     // +0xB1: the boot record whose archive it came from (-1: the 'any' device)
};

// What the resource root builds on its stack for each load (0x001E06D0 fills it, 0x001E1228 copies it, the factory
// reads it): the names after sead's LoadArg are ours, from how the code uses each field.
struct ResourceLoadArg {
    SafeString path;                        // +0x00
    Heap* heap = nullptr;                   // +0x08: the heap the resource is made in (and the current heap while loading)
    Heap* heap2 = nullptr;                  // +0x0C: the heap the file is read into
    int32_t alignment = 0x20;               // +0x10: the resource's alignment; its sign is the read's
    int32_t loadAlignment = 0;              // +0x14: the read's alignment (0: the resource's own, slot +0x14)
    uint8_t* loadBuffer = nullptr;          // +0x18: the buffer to read into (null: one from the read's heap)
    uint32_t loadBufferSize = 0;            // +0x1C
    ResourceFactory* factory = nullptr;     // +0x20: the factory to use; when null the manager looks one up
    FileDevice* device = nullptr;           // +0x24: the device the resource root's load (0x001E1EDC) reads through
    uint32_t divSize = 0;                   // +0x28: the read's piece size (FileDevice::LoadArg's +0x18)
    SafeString archiveName;                 // +0x2C: "World" in 0x001E06D0's
    uint8_t b34 = 7;                        // +0x34
    uint8_t b35 = 4;                        // +0x35
    uint8_t b36 = 0;                        // +0x36
    uint8_t b37 = 0;                        // +0x37
    uint8_t b38 = 0;                        // +0x38
};

// sead::Decompressor (vtable 0x006F50C8, 0x4C bytes up to its last member): what a file the manager loads goes through
// when it is packed. The manager keeps one in its list at +0x28, by the extension it unpacks (a name of 31 characters
// at most, matched against a path's extension). The names Decompressor and SZSDecompressor follow sead's, after what
// they do (docs/file-devices.md, "The boot archives"); the binary has no type names.
class Decompressor : public IDisposer {
public:
    explicit Decompressor(uint32_t address3ds) : IDisposer(address3ds), listNode(this) {}
    // 0x0048BFBC: it leaves the manager's list when a manager exists.
    ~Decompressor() override;

    // Slot +0x08 (none in the base's vtable): the file at the argument's path, read through the argument's device
    // (the file-device manager's when none is given) and unpacked into a buffer, which is given back; null when the
    // file cannot be read or unpacked. `size` gets the unpacked size, `allocSize` the buffer's, `needDelete` whether
    // the buffer is the read's own (each only when given).
    virtual uint8_t* tryDecompFromDevice(const ResourceLoadArg& arg, LoadedResource* resource, uint32_t* size,
                                         uint32_t* allocSize, bool* needDelete) = 0;

    TListMember<Decompressor> listNode;   // +0x10: its place in the manager's list at +0x28
    FixedSafeString<32> ext;              // +0x20
};

// sead::SZSDecompressor (vtable 0x006F6704, 0x54 bytes): unpacks Yaz0 (".szs") files, reading them through a work
// buffer. The destructor (0x0049338C) is the base's.
class SZSDecompressor : public Decompressor {
public:
    static constexpr uint32_t k3dsSize = 0x54;
    // 0x00493250: named "szs". With a work buffer the size is as given; without one it is rounded up to 32 and a
    // buffer of that size is taken for each file.
    SZSDecompressor(uint32_t address3ds, uint32_t workSize_, void* workBuffer_);

    // 0x00492D98 (docs/file-devices.md, "The SZS decompressor").
    uint8_t* tryDecompFromDevice(const ResourceLoadArg& arg, LoadedResource* resource, uint32_t* size,
                                 uint32_t* allocSize, bool* needDelete) override;

    // The state of an unpacking that goes on as the file comes in pieces (0x14 bytes on the original's stack).
    struct StreamContext {
        uint8_t* dest = nullptr;      // +0x00: where the next byte goes
        int32_t destCount = 0;        // +0x04: the unpacked size (while the header is read), then what is left of it
        int32_t forceDestCount = 0;   // +0x08: at most this many bytes unpacked (0: as many as the header says)
        uint8_t flagMask = 0;         // +0x0C: the bit of `flags` the next item reads (0: read a new flag byte)
        uint8_t flags = 0;            // +0x0D: the current group's flag byte
        uint8_t packHigh = 0;         // +0x0E: a copy's first byte, kept while its second is still to come
        uint8_t step = 0;             // +0x0F: 0 an item, 1 a copy's second byte, 2 a long copy's length byte
        uint16_t distance = 0;        // +0x10: the current copy's distance back
        uint8_t headerSize = 0x10;    // +0x12: how many of the header's 16 bytes are still to come
        // FIX (A): where the unpacking began, so a copy from before it reads zeros (docs/fixes.md); not the original's.
        const uint8_t* destStart = nullptr;
    };
    // 0x004929F0: `size` more bytes of the packed file unpacked. What is left of the unpacked size (0 when done),
    // -1 when the header is not Yaz0's or the input goes on past the end, -2 when a copy runs past the end with no
    // forced size.
    static int32_t streamDecomp(StreamContext& context, const uint8_t* src, uint32_t size);
    // 0x00492D50 and 0x00492D74: the unpacked size and the alignment a packed file's header gives (big-endian).
    static uint32_t unpackedSize(const uint8_t* header);
    static uint32_t headerAlignment(const uint8_t* header);

    uint32_t workSize;   // +0x4C
    void* workBuffer;    // +0x50
};

// sead::ResourceFactory (vtable 0x006F5CE4): makes resources for files with its extension.
class ResourceFactory : public IDisposer {
public:
    explicit ResourceFactory(uint32_t address3ds) : IDisposer(address3ds), listNode(this) {}
    // 0x004929B8: it leaves the manager's list when a manager exists.
    ~ResourceFactory() override;

    // Slot +0x10 (0x0049A778, the factory loader): a resource made by slot +0x1C, the file read into it through the
    // argument's device (the file-device manager's when none is given), and the resource built from the bytes; null,
    // and the resource destroyed, when the read gives nothing.
    virtual LoadedResource* create_(const ResourceLoadArg& arg);
    // Slot +0x14 (0x0049A690): the same, with the file read and unpacked by `decompressor`.
    virtual LoadedResource* createInto_(const ResourceLoadArg& arg, Decompressor* decompressor);

    // Slot +0x1C (none in the base's vtable): a new, empty resource of the factory's kind, in `heap` (the current heap
    // when null) at `alignment`; null when the heap has no room.
    virtual LoadedResource* newResource_(Heap* heap, int32_t alignment) = 0;

    TListMember<ResourceFactory> listNode;   // +0x10: its place in the manager's list of factories
    FixedSafeString<32> ext;                 // +0x20
};

// The factory 0x001E1228 builds on its stack for one load (vtable 0x006F6F0C; its destructor 0x0068950C is
// 0x004929B8's): its slot +0x1C (0x006894D0) makes a boot archive's record (game/app/resource_root.h). The record's
// class is the game's, so the slot is defined there.
class ArchiveResourceFactory : public ResourceFactory {
public:
    explicit ArchiveResourceFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    LoadedResource* newResource_(Heap* heap, int32_t alignment) override;
};

// The factory the resource root's load (0x001E1EDC) builds on its stack and uses when its argument names none (vtable
// 0x006F6E6C, its destructor 0x004929B4 the base's): its slot +0x1C (0x00689240) makes a NamedResource.
class NamedResourceFactory : public ResourceFactory {
public:
    explicit NamedResourceFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    LoadedResource* newResource_(Heap* heap, int32_t alignment) override;   // 0x00689240
};

// sead::DirectResourceFactory<DirectResource> (vtable 0x006F6F5C, 0x4C bytes): the manager's default factory.
class DirectResourceFactory : public ResourceFactory {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    explicit DirectResourceFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    ~DirectResourceFactory() override;   // 0x00689574 (vtable slot 0): not ported, stops the program
    // 0x00689544: a bare resource (the base, 0x24 bytes).
    LoadedResource* newResource_(Heap* heap, int32_t alignment) override;
};

// sead::ResourceMgr (0x38 bytes; its instance at 0x007153D0, its singleton disposer at +0x00 and 0x007153D4).
class ResourceMgr {
public:
    static constexpr uint32_t k3dsSize = 0x38;

    static ResourceMgr* instance();
    static ResourceMgr* createInstance(Heap* heap);   // 0x0010C894

    ResourceMgr(Heap* disposerHeap, uint32_t address3ds);   // 0x0010D3F0, after the disposer
    // 0x0010D5C4's registration of a factory, inlined in the constructor: its extension copied, then the factory
    // put at the end of the list.
    void registerFactory(ResourceFactory* factory, const SafeString& ext);
    // 0x0048B7E4: each entry of +0x1C handed to 0x0049F6F4 (its slot +0x10, then 0x0048BAF4), which takes it out;
    // nothing when the list is empty. 0x0049F6F4 is not ported: an entry stops the program.
    void processList1C();
    // 0x0048B814: the factory registered for `ext`, or the default factory when none is.
    ResourceFactory* findFactory(const SafeString& ext);
    // 0x0048B994 and 0x0048BAB8: the factory (or the decompressor) leaves its list, and the list's count at +0x18 (or
    // +0x30) goes down, when it is in a list.
    void unregisterFactory(ResourceFactory* factory);
    void unregisterDecompressor(Decompressor* decompressor);
    // 0x0048BB48: what the factory for the file makes. With no decompressor given, the file's extension picks one from
    // the list at +0x28; the factory is the argument's, or the one registered for `ext`. `mgr` may be null only when
    // nothing reads it.
    static LoadedResource* load(ResourceMgr* mgr, const ResourceLoadArg& arg, const SafeString& ext,
                                Decompressor* decompressor);
    // 0x0048BA30: what the argument's factory makes from the file, or, with none given, the factory registered for
    // the path's extension (the default factory when the path has none). `mgr` may be null only with a factory given.
    static LoadedResource* loadNoBuffer(ResourceMgr* mgr, const ResourceLoadArg& arg);

    static ResourceMgr* sInstance;                                // 0x007153D0
    static SingletonDisposer<ResourceMgr>* sSingletonDisposer_;   // 0x007153D4
    static void deleteSingleton_();   // what 0x0048B9D0 does past its check: not ported, stops the program

    SingletonDisposer<ResourceMgr> singletonDisposer;   // +0x00
    ListImpl factories;                                 // +0x10
    ListImpl list1C;                                    // +0x1C: empty at start-up; not named (not checked)
    ListImpl decompressors;                             // +0x28: the decompressors, by extension (empty at start-up)
    DirectResourceFactory* defaultFactory = nullptr;    // +0x34

private:
    uint32_t address3ds_;
};

}  // namespace sead

#endif
