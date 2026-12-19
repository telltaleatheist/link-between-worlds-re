// sead's resource manager as the start-up makes it: three empty lists and its default factory (docs/native-objects.md,
// "The start-up"). Class names follow sead's; the binary has no type names.
#ifndef ALBW_GAME_SEAD_RESOURCE_MGR_H
#define ALBW_GAME_SEAD_RESOURCE_MGR_H

#include <cstdint>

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

    // +0x04 to +0x10: an empty list node holding the resource (+0x0C points at it); nothing ported reads it.
    uint8_t* data = nullptr;    // +0x14: the file's bytes
    uint32_t dataSize = 0;      // +0x18: how many were read
    uint32_t roundupSize = 0;   // +0x1C: the read's word at +0x20
    uint32_t flags = 0;         // +0x20: bit 0, the bytes go back to their heap with the resource
};

// The resource the resource root's load (0x001E1EDC) gives (vtable 0x006C7C18, 0xB4 bytes): sead's resource base
// (0x0048FB4C, vtable 0x006F57F0, 0x24 bytes), a name and the two bytes the load writes. The load's own factory
// (0x00689240, vtable 0x006F6E6C) makes one; the .bch resource (0x00234700) is built on one. The load keeps it only
// when it is one, as the original's type check (slot 0 against 0x00725B38, 0x00520B98) does: here dynamic_cast. The
// base's words (+0x04 to +0x20) are not here: nothing ported reads them.
class NamedResource : public LoadedResource {
public:
    static constexpr uint32_t k3dsSize = 0xB4;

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

// A resource the manager keeps in its list at +0x28 (vtable 0x006F50C8, 0x4C bytes up to its last member): a node and
// a name of 31 characters at most, which the manager matches against a path's extension. The names Resource and
// DirectResource follow sead's; the binary has no type names.
class Resource : public IDisposer {
public:
    explicit Resource(uint32_t address3ds) : IDisposer(address3ds), listNode(this) {}
    // 0x0048BFBC: it leaves the manager's list when a manager exists.
    ~Resource() override;

    TListMember<Resource> listNode;   // +0x10: its place in the manager's list at +0x28
    FixedSafeString<32> ext;          // +0x20
};

// vtable 0x006F6704, 0x54 bytes: a resource holding the buffer a file is read into. The destructor (0x0049338C) is
// the base's.
class DirectResource : public Resource {
public:
    static constexpr uint32_t k3dsSize = 0x54;
    // 0x00493250: named "szs". With a buffer the size is as given; without one it is rounded up to 32 and the buffer
    // is empty.
    DirectResource(uint32_t address3ds, uint32_t size_, void* buffer_);

    uint32_t size;   // +0x4C
    void* buffer;    // +0x50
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
    // Slot +0x14 (0x0049A690): the same, with the resource that holds the buffer to read into.
    virtual LoadedResource* createInto_(const ResourceLoadArg& arg, Resource* buffer);

    // Slot +0x1C (none in the base's vtable): a new, empty resource of the factory's kind, in `heap` (the current heap
    // when null) at `alignment`; null when the heap has no room.
    virtual LoadedResource* newResource_(Heap* heap, int32_t alignment) = 0;

    TListMember<ResourceFactory> listNode;   // +0x10: its place in the manager's list of factories
    FixedSafeString<32> ext;                 // +0x20
};

// The factory 0x001E1228 builds on its stack for one load (vtable 0x006F6F0C; its destructor 0x0068950C is
// 0x004929B8's). Its slot +0x1C (0x006894D0) is not ported: it stops the program.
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
    // 0x0048B994 and 0x0048BAB8: the factory (or the resource) leaves its list, and the list's count at +0x18 (or
    // +0x30) goes down, when it is in a list.
    void unregisterFactory(ResourceFactory* factory);
    void unregisterResource(Resource* resource);
    // 0x0048BB48: what the factory for the file makes. With no resource given, the file's extension picks one from
    // the list at +0x28; the factory is the argument's, or the one registered for `ext`. `mgr` may be null only when
    // nothing reads it.
    static LoadedResource* load(ResourceMgr* mgr, const ResourceLoadArg& arg, const SafeString& ext, Resource* buffer);
    // 0x0048BA30: what the argument's factory makes from the file, or, with none given, the factory registered for
    // the path's extension (the default factory when the path has none). `mgr` may be null only with a factory given.
    static LoadedResource* loadNoBuffer(ResourceMgr* mgr, const ResourceLoadArg& arg);

    static ResourceMgr* sInstance;                                // 0x007153D0
    static SingletonDisposer<ResourceMgr>* sSingletonDisposer_;   // 0x007153D4
    static void deleteSingleton_();   // what 0x0048B9D0 does past its check: not ported, stops the program

    SingletonDisposer<ResourceMgr> singletonDisposer;   // +0x00
    ListImpl factories;                                 // +0x10
    ListImpl list1C;                                    // +0x1C: empty at start-up; not named (not checked)
    ListImpl list28;                                    // +0x28: empty at start-up; not named (not checked)
    DirectResourceFactory* defaultFactory = nullptr;    // +0x34

private:
    uint32_t address3ds_;
};

}  // namespace sead

#endif
