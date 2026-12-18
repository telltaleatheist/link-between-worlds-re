#include "boot_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <sstream>

#include "boot_image.h"
#include "save_image.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/app/save_data.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"

namespace objtest {

namespace {

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}
uint32_t heapAddr(const sead::Heap* h) { return h ? h->objectAddress3ds : 0; }

bool gScribble = false;   // while set, new host memory is filled with 0xA5 (so a member left unset shows)

}  // namespace
}  // namespace objtest

// The test program's own nothrow allocation (the one sead::Heap::tryAlloc uses): host memory comes back as the host
// left it, often zero, which would hide a member the original sets to 0 and ours leaves unset.
void* operator new(std::size_t size, const std::nothrow_t&) noexcept {
    void* p = std::malloc(size ? size : 1);
    if (p && objtest::gScribble)
        std::memset(p, 0xA5, size);
    return p;
}
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }

namespace objtest {
namespace {

sead::Heap* gHeap = nullptr;                      // the heap 'bsing' made
std::vector<std::string>* gCalls = nullptr;

}  // namespace

bool bootOp(const std::string& text, sead::Heap* root, std::vector<std::string>& calls, std::string& answer,
            std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::stringstream words(text);
    std::string op;
    words >> op;
    if (op.size() < 2 || op[0] != 'b')
        return false;
    gCalls = &calls;
    BlockImage image;
    bool image_used = false;
    if (op == "bsing") {   // a heap of n bytes, current meanwhile, and the singleton made in it (0x0014A834 given 0)
        unsigned long n = 0;
        words >> std::hex >> n;
        gHeap = sead::ExpHeap::create(uint32_t(n), "TestHeap", root, 1, false);
        answer = hex(gHeap ? gHeap->start : 0);
        if (gHeap) {
            albw::EngineSingleton::sInstance = nullptr;
            albw::EngineSingleton::sSingletonDisposer_ = nullptr;
            const sead::ListNode* oldLast = albw::EngineSingleton::sListeners.count > 0
                                                ? albw::EngineSingleton::sListeners.back()
                                                : nullptr;
            {
                sead::ScopedCurrentHeapSetter current(gHeap);
                answer += "," + hex(albw::EngineSingleton::createInstance(nullptr)
                                        ? sead::Heap::address3ds(albw::EngineSingleton::sInstance)
                                        : 0);
            }
            boot_image::instanceWords(image);
            if (albw::EngineSingleton::sInstance) {
                boot_image::listeners(image, false, oldLast);
                boot_image::engine(image, *albw::EngineSingleton::sInstance);
            } else {
                image.at(boot_image::kListeners);   // nothing written
            }
            image_used = true;
        }
    } else if (op == "bdel" || op == "bheap") {   // the singleton destroyed, directly or through its heap
        const bool had = albw::EngineSingleton::sInstance != nullptr;
        // The list is written only when the second listener is still in it.
        const bool listed = had && albw::EngineSingleton::sInstance->listenerB.registered;
        if (op == "bdel") {
            if (albw::EngineSingleton* e = albw::EngineSingleton::sInstance)
                e->~EngineSingleton();
        } else if (gHeap) {
            gHeap->destroy();
            gHeap = nullptr;
        }
        if (had) {
            boot_image::instanceWords(image);
            if (listed)
                boot_image::listeners(image);
            else
                image.at(boot_image::kListeners);   // nothing written
        } else {
            image.at(boot_image::kInstance);   // nothing written
            image.at(boot_image::kListeners);
        }
        image_used = true;
    } else if (op == "bsave") {   // a heap of n bytes, current meanwhile, and the save data made in it (0x004C3914 given 0)
        unsigned long n = 0;
        words >> std::hex >> n;
        sead::Heap* heap = sead::ExpHeap::create(uint32_t(n), "TestHeap", root, 1, false);
        answer = hex(heap ? heap->start : 0);
        if (heap) {
            const bool had = albw::SaveData::sInstance != nullptr;
            {
                sead::ScopedCurrentHeapSetter current(heap);
                gScribble = true;
                albw::SaveData* made = albw::SaveData::createInstance(nullptr);
                gScribble = false;
                answer += "," + hex(made
                                        ? sead::Heap::address3ds(albw::SaveData::sInstance)
                                        : 0);
            }
            if (had)
                image.at(save_image::kInstance);   // made before: nothing written
            else
                save_image::instanceWords(image);
            if (albw::SaveData::sInstance && !had) {
                save_image::save(image, *albw::SaveData::sInstance);
                save_image::crcTable(image);
                save_image::random(image);
            }
            image_used = true;
        }
    } else if (op == "bsagain") {   // 0x004C3914 again, the instance already made
        answer = hex(albw::SaveData::createInstance(nullptr) ? sead::Heap::address3ds(albw::SaveData::sInstance) : 0);
    } else if (op == "bsdel") {   // the save data's disposer destroyed (0x004C3DC0)
        if (albw::SaveData::sSingletonDisposer_) {
            albw::SaveData::sSingletonDisposer_->~SingletonDisposer();
            save_image::instanceWords(image);
        } else {
            image.at(save_image::kInstance);   // nothing written
        }
        image_used = true;
    } else if (op == "brand") {   // 0x0049BB88 on the global random generator with four words
        uint32_t x[4] = {};
        words >> std::hex >> x[0] >> x[1] >> x[2] >> x[3];
        if (sead::GlobalRandom::sInstance) {
            sead::GlobalRandom::sInstance->init(x[0], x[1], x[2], x[3]);
            save_image::random(image);
            image_used = true;
        }
    } else if (op == "bagain") {   // 0x0014A834 again, the instance already made
        answer = hex(albw::EngineSingleton::createInstance(nullptr)
                         ? sead::Heap::address3ds(albw::EngineSingleton::sInstance)
                         : 0);
    } else if (op == "bcur") {   // the heap the root records in (+0x1FA8): a heap of n bytes, or none (n 0)
        unsigned long n = 0;
        words >> std::hex >> n;
        sead::Heap* heap = n ? sead::ExpHeap::create(uint32_t(n), "TestHeap", root, 1, false) : nullptr;
        answer = hex(heap ? heap->start : 0);
        albw::ResourceRoot::sInstance->currentHeap = heap;
    } else if (op == "bslot") {   // the root's slot in use (+0x1FA4), 0..6 or past the end
        long v = 0;
        words >> std::hex >> v;
        albw::ResourceRoot::sInstance->current = int32_t(uint32_t(v));
    } else if (op == "bperm0") {   // the root's 'any' file device may not be asked about files
        albw::ResourceRoot::sInstance->anyDevice->permission = 0;
    } else if (op == "bsplit") {   // 0x0049B570: the text's extension split off (the argument as 0x0048BB48 gives it)
        std::string text2;
        words.get();
        std::getline(words, text2);
        sead::FixedSafeString<32> out;
        const bool got = sead::splitExtension(out, sead::SafeString(text2.c_str()));
        answer = hex(got ? 1 : 0) + "," + out.cstr();
    } else if (op == "brfind") {   // 0x00691568: 'brfind hay|needle'; 'brfind same|text' gives the same string twice
        std::string both;
        words.get();
        std::getline(words, both);
        const std::size_t bar = both.find('|');
        const std::string hay = both.substr(0, bar), needle = both.substr(bar + 1);
        const sead::SafeString h(hay.c_str());
        answer = hex(uint32_t(sead::rfind(h, hay == "same" ? h : sead::SafeString(needle.c_str()))));
    } else if (op == "bfind") {   // 0x0048B814: the factory registered for the text
        std::string text2;
        words.get();
        std::getline(words, text2);
        answer = hex(sead::Heap::address3ds(sead::ResourceMgr::sInstance->findFactory(sead::SafeString(text2.c_str()))));
    } else if (op == "bunreg") {   // 0x0048B994 on the manager's first factory ('bunreg 1': none given); 0x0048BAB8 with none
        unsigned long z = 0;
        words >> std::hex >> z;
        sead::ResourceMgr* mgr = sead::ResourceMgr::sInstance;
        if (z == 2)
            mgr->unregisterResource(nullptr);
        else
            mgr->unregisterFactory(
                z ? nullptr : static_cast<sead::TListNode<sead::ResourceFactory>*>(mgr->factories.front())->data);
    } else if (op == "blis") {   // a listener's destructor (0x0068893C, 0x00688A00) called on its own
        unsigned long k = 0;
        words >> std::hex >> k;
        albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
        if (k) {
            e->listenerB.~EngineListener();
            boot_image::listeners(image);
        } else {
            e->listenerA.~EngineListener();
            image.at(boot_image::kListeners);   // never in the list: nothing written
        }
        image_used = true;
    } else if (op == "brecf") {   // boot record i (3 or 4) with the name formatted as its caller formats it
        unsigned long i = 0;
        words >> std::hex >> i;
        std::string base;
        words.get();
        std::getline(words, base);
        sead::FormatFixedSafeString<256> formatted;
        formatted.format("%s.szs", base.c_str());
        albw::ResourceRoot::sInstance->makeBootRecord(int32_t(uint32_t(i)), formatted);
    } else if (op == "bnomgr") {   // the resource manager gone (0x007153D0)
        sead::ResourceMgr::sInstance = nullptr;
    } else if (op == "bany0") {   // the root's 'any' file device (+0x1FD0) gone
        albw::ResourceRoot::sInstance->anyDevice = nullptr;
    } else if (op == "bmake") {   // 0x001E1228 as its caller 0x001E1C00 calls it: the root's heap (+0x1FA8) given
        std::string name;
        words.get();
        std::getline(words, name);
        albw::ResourceRoot* r = albw::ResourceRoot::sInstance;
        sead::ResourceLoadArg arg;
        arg.path = sead::SafeString(name.c_str());
        arg.heap = arg.heap2 = r->currentHeap;
        arg.archiveName = sead::SafeString("World");
        albw::ArchiveRecord* made = r->makeRecord(arg, r->currentHeap);
        answer = hex(made ? sead::Heap::address3ds(made) : 0);
    } else if (op == "binv") {   // the first listener's delegate called with a value
        unsigned long v = 0;
        words >> std::hex >> v;
        if (albw::EngineSingleton* e = albw::EngineSingleton::sInstance)
            e->listenerA.delegate.invoke(uint32_t(v));
    } else if (op == "brec") {   // the boot record i made (0x001E06D0) with the name that follows
        unsigned long i = 0;
        words >> std::hex >> i;
        std::string name;
        words.get();
        std::getline(words, name);
        albw::ResourceRoot::sInstance->makeBootRecord(int32_t(uint32_t(i)), sead::SafeString(name.c_str()));
    } else {
        return false;
    }
    if (image_used) {
        std::ostringstream printed;
        image.print(printed);
        blocks = printed.str();
    }
    heaps.push_back(root);
    return true;
}

}  // namespace objtest
