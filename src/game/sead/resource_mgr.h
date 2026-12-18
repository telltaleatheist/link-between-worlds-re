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

class Heap;

// sead::ResourceFactory (vtable 0x006F5CE4): makes resources for files with its extension.
class ResourceFactory : public IDisposer {
public:
    explicit ResourceFactory(uint32_t address3ds) : IDisposer(address3ds), listNode(this) {}

    TListMember<ResourceFactory> listNode;   // +0x10: its place in the manager's list of factories
    FixedSafeString<32> ext;                 // +0x20
};

// sead::DirectResourceFactory<DirectResource> (vtable 0x006F6F5C, 0x4C bytes): the manager's default factory.
class DirectResourceFactory : public ResourceFactory {
public:
    static constexpr uint32_t k3dsSize = 0x4C;
    explicit DirectResourceFactory(uint32_t address3ds) : ResourceFactory(address3ds) {}
    ~DirectResourceFactory() override;   // 0x00689574 (vtable slot 0): not ported, stops the program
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
