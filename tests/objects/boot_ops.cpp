#include "boot_ops.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <map>
#include <sstream>

#include "boot_image.h"
#include "game/app/streetpass.h"
#include "save_fs_script.h"
#include "save_image.h"
#include "tasks_image.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/app/game_input.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/save_data.h"
#include "game/sdk/ctr_host.h"
#include "game/sead/framework.h"
#include "game/sead/task_mgr.h"
#include "game/sdk/game_coin_library.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/safe_string.h"
#include "game/sdk/system_settings.h"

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
albw::EngineSingleton* gOld = nullptr;            // the singleton there was before the latest 'bsing'

// nn::cfg's reads answered as 'bcfg' gives them, each logged with the tag startup_boot.py logs.
class ScriptedSettings final : public albw::SystemSettings {
public:
    uint32_t v[6] = {};
    std::vector<std::string>* calls = nullptr;
    uint8_t region() override { return log("cr", v[0]); }
    uint8_t language() override { return log("cl", v[1]); }
    uint8_t country() override { return log("cc", v[2]); }
    void simpleAddress(uint8_t* out) override {
        log("ca", 0);
        for (uint32_t i = 0; i < kSimpleAddressSize; ++i)
            out[i] = uint8_t(v[5] + i);
    }
    bool eulaAgreed() override { return log("ce", v[3]) != 0; }
    bool restrictionBit5() override { return log("cp", v[4]) != 0; }
    void userName(uint8_t* out) override {
        log("cu", 0);
        for (uint32_t i = 0; i < kUserNameSize; ++i)
            out[i] = uint8_t(3 * v[5] + i);
    }
    void stereoCamera(uint8_t* out) override {
        log("cs", 0);
        for (uint32_t i = 0; i < kStereoCameraSize; ++i)
            out[i] = uint8_t(5 * v[5] + i);
    }

private:
    uint8_t log(const char* tag, uint32_t answer) {
        calls->push_back(std::string(tag) + ":");
        return uint8_t(answer);
    }
};
ScriptedSettings gSettings;

// The Play Coin library answering as 'bcoin' sets: the read's result and count, the spend's result and count.
class ScriptedCoins final : public albw::GameCoinLibrary {
public:
    uint32_t v[4] = {};
    std::vector<std::string>* calls = nullptr;
    void open() override { calls->push_back("go:"); }
    uint32_t read(uint16_t* count) override {
        calls->push_back("gr:");
        *count = uint16_t(v[1]);
        return v[0];
    }
    uint32_t spend(uint16_t* count, uint16_t amount) override {
        calls->push_back("gs:" + hex(amount));
        if (v[2] != kResultNotEnough)
            *count = uint16_t(v[3]);
        return v[2];
    }
    void close() override { calls->push_back("gc:"); }
};
ScriptedCoins gCoins;
ScriptFs gFs;   // Save's file calls (save_fs_script.h)
ScriptCec gCec(&gFs);   // and the StreetPass service's, in the same log and queues

// 'bcec <what>' (startup_boot.py) on the StreetPass object's receiver.
std::string cecOp(std::stringstream& words) {
    albw::StreetPass* street = albw::StreetPass::sInstance;
    albw::StreetPassReceiver* r = street->receiver;
    std::string what;
    uint32_t n = 0, answer = 0;
    words >> what;
    words >> std::hex >> n;
    if (what == "f") {
        r->record.m00 = 0;
        for (uint32_t i = 0; i < 15; ++i)
            r->record.words[i] = 0x11110000 + i;
        r->mDEC = 0x77;
    } else if (what == "n") {
        street->receiver = nullptr;
    } else if (what == "e") {
        street->emptyBox();
    } else if (what == "d") {
        street->deleteSent(uint16_t(n));
    } else if (what == "s") {
        r->box.start();
    } else if (what == "o") {
        answer = uint32_t(r->box.open(0xEC3, 0x1B95A30C, n != 0));
    } else if (what == "x") {
        answer = r->box.deleteAll();
    } else if (what == "c") {
        r->box.close();
    } else if (what == "z") {
        r->box.finish();
    }
    std::string out = hex(answer) + "," + hex(r->mDEC) + "," + hex(r->record.m00);
    for (uint32_t word : r->record.words)
        out += "," + hex(word);
    return out + "," + hex(r->box.m004) + "," + hex(r->box.m3C0) + "," + hex(r->box.m8BC);
}
bool gSaveFilled = false;   // 'bsfill' has run: the save data from +0x9B8 and the random state are compared whole
constexpr uint32_t kSaveFrom = 0x9B8, kSaveSize = 0x4DEC;

// The save data's bytes from +0x9B8 to its end, laid out as on the 3DS from m9B8 on (checked here).
uint8_t* saveBytes(albw::SaveData& s) {
    uint8_t* at = s.m9B8;
    if (reinterpret_cast<uint8_t*>(&s.currentIndex) != at + 4 || reinterpret_cast<uint8_t*>(&s.m9C8) != at + 0x10 ||
        reinterpret_cast<uint8_t*>(&s.files) != at + 0x14)
        albw::stopProgram(1, "boot_ops: the save data's fields from +0x9B8 are not laid out as on the 3DS");
    return at;
}
const albw::GameThread* gFreed = nullptr;
std::map<const albw::GameThread*, uint32_t> gDestroyed;   // a destroyed thread and its queue's kept address
sead::TaskBase* gRootTask = nullptr;
std::vector<std::string>* gCalls = nullptr;

}  // namespace

void setRootTask(sead::TaskBase* task) { gRootTask = task; }

namespace {

// The heap a test's own is made in: the task manager's first with `inTasks`, else the first root heap.
sead::Heap* parentOf(bool inTasks, sead::Heap* root) {
    sead::Framework1097FC* const fw = sead::Framework1097FC::instance();
    return inTasks && fw && fw->taskMgr ? fw->taskMgr->heaps[0] : root;
}

}  // namespace

void gameThreadsImage(BlockImage& image) {
    const albw::EngineSingleton* const e = albw::EngineSingleton::sInstance;
    for (const albw::GameThread* t : {static_cast<const albw::GameThread*>(e->backgroundLoad), static_cast<const albw::GameThread*>(e->save),
                                      static_cast<const albw::GameThread*>(e->gameCoin)}) {
        if (t == gFreed)
            continue;   // given back: only the heap's tree shows it
        auto d = gDestroyed.find(t);
        if (d == gDestroyed.end())
            writeGameThread(image, *t);
        else
            writeDestroyedGameThread(image, *t, d->second);
    }
    writeBusyThreads(image);
    const albw::Singleton007125B0* b0 = albw::Singleton007125B0::sInstance;
    const uint32_t b0At = sead::Heap::address3ds(b0);
    BlockImage::Writer l = image.at(b0At + 0x10);
    auto node = [&](const sead::ListNode* n) {
        return n == &b0->list10.startEnd
                   ? b0At + 0x10
                   : static_cast<const sead::TListNode<albw::GameThread>*>(n)->data->objectAddress3ds + 0x90;
    };
    l.u32(0, node(b0->list10.startEnd.prev));
    l.u32(4, node(b0->list10.startEnd.next));
    l.u32(8, uint32_t(b0->list10.count));
    BlockImage::Writer c = image.at(b0At + 0x40);
    c.u32(0, 1);
    c.u32(4, 0);
    c.u32(8, 0);
}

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
        unsigned long n = 0, inTasks = 0;
        words >> std::hex >> n >> inTasks;
        gHeap = sead::ExpHeap::create(uint32_t(n), "TestHeap", parentOf(inTasks != 0, root), 1, false);
        answer = hex(gHeap ? gHeap->start : 0);
        if (gHeap) {
            gOld = albw::EngineSingleton::sInstance;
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
        unsigned long n = 0, inTasks = 0;
        words >> std::hex >> n >> inTasks;
        sead::Heap* heap = sead::ExpHeap::create(uint32_t(n), "TestHeap", parentOf(inTasks != 0, root), 1, false);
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
    } else if (op == "bcoinset") {   // the coin library's answers from now on
        words >> std::hex >> gCoins.v[0] >> gCoins.v[1] >> gCoins.v[2] >> gCoins.v[3];
        gCoins.calls = &calls;
        albw::setGameCoinLibrary(&gCoins);
        return true;   // no heaps listed
    } else if (op == "bcfgset") {   // nn::cfg answering as 'bcfg' from now on, for what runs later
        for (uint32_t& x : gSettings.v)
            words >> std::hex >> x;
        gSettings.calls = &calls;
        albw::setSystemSettings(&gSettings);
        return true;   // no heaps listed
    } else if (op == "bcfg") {   // 0x00297AD8 on the singleton's settings, nn::cfg answering as given
        for (uint32_t& x : gSettings.v)
            words >> std::hex >> x;
        gSettings.calls = &calls;
        if (albw::EngineSingleton* e = albw::EngineSingleton::sInstance) {
            albw::setSystemSettings(&gSettings);
            e->locale.readSystemSettings();
            albw::setSystemSettings(nullptr);
            boot_image::systemSettings(image, *e);
            image_used = true;
        }
    } else if (op == "bprep") {   // 0x0014A6A4 on the singleton with the last task made, the task manager (a not 0)
        // and the framework (b not 0) or null, nn::cfg as 'bcfg'
        uint32_t ab[2] = {};
        words >> std::hex >> ab[0] >> ab[1];
        for (uint32_t& x : gSettings.v)
            words >> std::hex >> x;
        gSettings.calls = &calls;
        albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
        if (e && gRootTask) {
            const sead::ListNode* oldLast = sead::ThreadMgr::sInstance->threads.startEnd.prev;
            albw::setSystemSettings(&gSettings);
            {
                sead::ScopedCurrentHeapSetter current(gRootTask->made.heaps[0]);   // as for the task's prepare
                sead::Framework1097FC* fw = sead::Framework1097FC::instance();
                e->prepare(gRootTask, ab[0] && fw ? fw->taskMgr : nullptr, ab[1] ? fw : nullptr);
            }
            albw::setSystemSettings(nullptr);
            const uint32_t at = e->objectAddress3ds;
            BlockImage::Writer w = image.at(at + 0x14);
            w.u32(0, sead::Heap::address3ds(e->rootTask));
            w.u32(4, e->m18 ? sead::Heap::address3ds(e->m18) : 0);
            w.u32(8, e->m1C ? sead::Heap::address3ds(e->m1C) : 0);
            boot_image::systemSettings(image, *e);
            BlockImage::Writer t = image.at(at + 0x1128);
            t.u32(0, e->backgroundLoad->objectAddress3ds);
            t.u32(4, e->save->objectAddress3ds);
            t.u32(8, e->gameCoin->objectAddress3ds);
            BlockImage::Writer g = image.at(0x007124F0);   // the input singleton's two words
            g.u32(0, sead::Heap::address3ds(albw::GameInput::sInstance));
            g.u32(4, sead::Heap::address3ds(albw::GameInput::sInstance));
            save_image::instanceWords(image);
            image.name(albw::SaveData::sInstance, sead::Heap::address3ds(albw::SaveData::sInstance));
            save_image::crcTable(image);
            save_image::random(image);
            writeGameThread(image, *e->backgroundLoad);
            writeGameThread(image, *e->save);
            writeGameThread(image, *e->gameCoin);
            writeThreadList(image, oldLast);
            const albw::Singleton007125B0* b0 = albw::Singleton007125B0::sInstance;
            const uint32_t b0At = sead::Heap::address3ds(b0);
            BlockImage::Writer l = image.at(b0At + 0x10);   // the parked threads' list
            auto node = [&](const sead::ListNode* n) {
                return n == &b0->list10.startEnd ? b0At + 0x10 : e->backgroundLoad->objectAddress3ds + 0x90;
            };
            l.u32(0, node(b0->list10.startEnd.prev));
            l.u32(4, node(b0->list10.startEnd.next));
            l.u32(8, uint32_t(b0->list10.count));
            BlockImage::Writer c = image.at(b0At + 0x40);   // its lock, taken and given back
            c.u32(0, 1);
            c.u32(4, 0);
            c.u32(8, 0);
            image_used = true;
        }
    } else if (op == "bsfill" || op == "bsput" || op == "bfs" || op == "bfinfo" || op == "bfpoke" || op == "bfcrc" || op == "bftrunc" || op == "bfdel" || op == "bfsum") {
        albw::SaveData* s = albw::SaveData::sInstance;
        if (op == "bsfill" && s) {
            uint8_t* b = saveBytes(*s);
            for (uint32_t i = 0; i < kSaveSize - kSaveFrom; ++i)
                b[i] = uint8_t(i * 0x3B + 0x11);
            gSaveFilled = true;
        } else if (op == "bsput" && s) {
            uint32_t at = 0, v = 0;
            words >> std::hex >> at;
            for (uint32_t i = 0; words >> std::hex >> v; ++i)
                saveBytes(*s)[at - kSaveFrom + i] = uint8_t(v);
        } else if (op == "bfsum") {
            std::string path;
            uint32_t at = 0, n = 0;
            words >> path >> std::hex >> at >> n;
            const std::vector<uint8_t>& f = gFs.files[path];
            const uint32_t from = std::min<uint32_t>(at, uint32_t(f.size()));
            const uint32_t count = std::min<uint32_t>(n, uint32_t(f.size()) - from);
            uint32_t crc = 0xFFFFFFFFu;   // zlib's CRC-32, as binascii.crc32
            for (uint32_t i = 0; i < count; ++i) {
                crc ^= f[from + i];
                for (int k = 0; k < 8; ++k)
                    crc = (crc & 1) ? 0xEDB88320u ^ (crc >> 1) : crc >> 1;
            }
            calls.push_back("fz:" + path + ":" + hex(at) + "," + hex(n) + "," + hex(uint32_t(~crc)));
        } else if (op != "bsfill" && op != "bsput") {
            gFs.op(op, words);
        }
    } else if (op == "bcec") {
        gFs.calls = &calls;
        albw::setCecService(&gCec);
        answer = cecOp(words);
    } else if (op == "bwake" || op == "bresume" || op == "bquit" || op == "bsend" || op == "bsleep" || op == "bask" ||
               op == "bspend" || op == "btdel" || op == "btfree" || op == "bunpark" || op == "bbusy" || op == "bcoin" ||
               op == "bsv" || op == "bsopen" || op == "bsstep" || op == "bdelfile" || op == "bcopyfile") {
        // the game threads after the prepare: woken, resumed, told to quit, sent a message, run while main sleeps,
        // asked for coins, destroyed, unparked, put in or out of the busy array; or the coin library's answers set
        albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
        if (e && e->backgroundLoad) {
            albw::GameThread* threads[3] = {e->backgroundLoad, e->save, e->gameCoin};
            unsigned long i = 0;
            words >> std::hex >> i;
            gCoins.calls = &calls;
            albw::setGameCoinLibrary(&gCoins);
            gFs.calls = &calls;
            albw::setSaveFileSystem(&gFs);
            albw::setCecService(&gCec);
            if (op == "bwake") {
                albw::Singleton007125B0::sInstance->wakeAll();
            } else if (op == "bresume") {
                threads[i]->resume();
            } else if (op == "bsend") {
                uint32_t message = 0;
                words >> std::hex >> message;
                threads[i]->sendMessage(message, sead::MessageQueue::BlockType::NoBlocking);
            } else if (op == "bquit") {
                threads[i]->quitAsked = 1;
            } else if (op == "bsleep") {
                nn::os::SleepThread(int64_t(i));
            } else if (op == "bask") {
                e->gameCoin->askCount();
            } else if (op == "bspend") {
                e->gameCoin->askSpend(uint16_t(i));
            } else if (op == "bunpark") {
                albw::Singleton007125B0::sInstance->unpark(threads[i]);
            } else if (op == "bbusy") {   // i: the thread; a second word, 1 adds and 0 removes
                unsigned long add = 0;
                words >> std::hex >> add;
                if (add)
                    albw::Singleton00712588::sInstance->addBusy(threads[i]);
                else
                    albw::Singleton00712588::sInstance->removeBusy(threads[i]);
            } else if (op == "bcoin") {   // i is the read's result; then its count, the spend's result and count
                gCoins.v[0] = uint32_t(i);
                words >> std::hex >> gCoins.v[1] >> gCoins.v[2] >> gCoins.v[3];
            } else if (op == "bsopen") {   // i not 0: with no thread
                albw::SaveData* s = albw::SaveData::sInstance;
                s->open(i ? nullptr : e->save);
                answer = hex(s->thread == e->save);
            } else if (op == "bsstep") {
                albw::SaveData::sInstance->step();
            } else if (op == "bdelfile") {
                answer = hex(albw::SaveData::sInstance->deleteFile(uint32_t(i)));
            } else if (op == "bcopyfile") {
                unsigned long to = 0;
                words >> std::hex >> to;
                answer = hex(albw::SaveData::sInstance->copyFile(uint32_t(to), uint32_t(i)));
            } else if (op == "bsv") {   // Save asked for state i through its request
                albw::SaveThread* s = e->save;
                bool got = false;
                switch (i) {
                case 1: got = s->askFormat(); break;
                case 2: got = s->askMount(); break;
                case 3: got = s->askLoad(); break;
                case 5: got = s->askWriteSlot(); break;
                case 6: got = s->askWriteCommon(); break;
                default: albw::stopProgram(1, "boot_ops: Save has no request for that state");
                }
                answer = hex(got);
            } else if (op == "btfree") {   // BackgroundLoad through its deleting destructor
                albw::BackgroundLoadThread::destroyAndFree(e->backgroundLoad);
                gFreed = e->backgroundLoad;
            } else if (op == "btdel") {
                gDestroyed[threads[i]] = destroyGameThread(threads[i]);
            }
            gameThreadsImage(image);
            if (gSaveFilled && albw::SaveData::sInstance) {
                albw::SaveData& s = *albw::SaveData::sInstance;
                image.at(sead::Heap::address3ds(&s) + kSaveFrom).bytes(0, saveBytes(s), kSaveSize - kSaveFrom);
                save_image::random(image);
            }
            image_used = true;
        }
    } else if (op == "bev") {   // nn::os's light event put through each step given
        static nn::os::LightEvent event;
        std::string step;
        answer.clear();
        while (words >> step) {
            uint32_t got = 0;
            switch (step[0]) {
            case 'm': event.Initialize(true); break;
            case 'a': event.Initialize(false); break;
            case 's': event.Signal(); break;
            case 't': got = event.TryWait() ? 1 : 0; break;
            case 'c': event.Clear(); break;
            case 'w': event.Wait(); break;
            }
            answer += (answer.empty() ? "" : " ") + step + hex(got) + ":" + std::to_string(event.state) + "," +
                      std::to_string(event.lock);
        }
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
    } else if (op == "bincl") {   // 0x006916F0: as 'brfind' takes its texts
        std::string both;
        words.get();
        std::getline(words, both);
        const std::size_t bar = both.find('|');
        const std::string hay = both.substr(0, bar), needle = both.substr(bar + 1);
        const sead::SafeString h(hay.c_str());
        answer = sead::include(h, hay == "same" ? h : sead::SafeString(needle.c_str())) ? "1" : "0";
    } else if (op == "bfind2") {   // 0x0048B814 with a second factory of the test's own registered for the text `ext`
                                   // (0x0048B8B8) and taken out again: for each of the texts between bars, '@' the second
                                   // one's own buffer, whether the first listed or the second is found
        std::string ext, texts;
        words >> ext >> texts;
        sead::ResourceMgr* mgr = sead::ResourceMgr::sInstance;
        const sead::ResourceFactory* first =
            static_cast<sead::TListNode<sead::ResourceFactory>*>(mgr->factories.front())->data;
        sead::ArchiveResourceFactory second(0);   // on the stack: in no heap
        mgr->registerFactory(&second, sead::SafeString(ext.c_str()));
        answer.clear();
        for (std::size_t at = 0;;) {
            const std::size_t bar = texts.find('|', at);
            const std::string key = texts.substr(at, bar == std::string::npos ? bar : bar - at);
            const sead::ResourceFactory* got =
                mgr->findFactory(sead::SafeString(key == "@" ? second.ext.cstr() : key.c_str()));
            answer += got == first ? '1' : got == &second ? '2' : '?';
            if (bar == std::string::npos)
                break;
            at = bar + 1;
        }
        mgr->unregisterFactory(&second);
    } else if (op == "bfind") {   // 0x0048B814: the factory registered for the text
        std::string text2;
        words.get();
        std::getline(words, text2);
        answer = hex(sead::Heap::address3ds(sead::ResourceMgr::sInstance->findFactory(sead::SafeString(text2.c_str()))));
    } else if (op == "bdelold") {   // the singleton made before the latest destroyed: how many are listed, and whether
                                    // its second listener still says it is
        gOld->~EngineSingleton();
        answer = hex(uint32_t(albw::EngineSingleton::sListeners.count)) + "," +
                 (gOld->listenerB.registered ? "1" : "0");
    } else if (op == "bunreg") {   // 0x0048B994 on the manager's first factory ('bunreg 1': none given); 0x0048BAB8 with none
        unsigned long z = 0;
        words >> std::hex >> z;
        sead::ResourceMgr* mgr = sead::ResourceMgr::sInstance;
        if (z == 2)
            mgr->unregisterDecompressor(nullptr);
        else
            mgr->unregisterFactory(
                z ? nullptr : static_cast<sead::TListNode<sead::ResourceFactory>*>(mgr->factories.front())->data);
    } else if (op == "blis") {   // a listener's destructor (0x0068893C, 0x00688A00) called on its own
        unsigned long k = 0;
        words >> std::hex >> k;
        albw::EngineSingleton* e = albw::EngineSingleton::sInstance;
        if (k) {
            const bool listed = e->listenerB.registered;   // the list is written only when it is still in it
            e->listenerB.~EngineListener();
            if (listed)
                boot_image::listeners(image);
            else
                image.at(boot_image::kListeners);
        } else {
            e->listenerA.~TaskSlot();
            image.at(boot_image::kListeners);   // never in the list: nothing written
        }
        image_used = true;
    } else if (op == "bjoin" || op == "bjoined") {   // the first listener connected to a list of the test's own; the list
        static sead::ListImpl list;
        static sead::TListMember<sead::TaskEvent::Slot> other(nullptr);
        if (op == "bjoined") {
            answer = std::to_string(list.count) + "," +
                     std::to_string(list.startEnd.next == &other && list.startEnd.prev == &other &&
                                    other.next == &list.startEnd && other.prev == &list.startEnd);
        } else {
            unsigned long none = 0;
            words >> std::hex >> none;
            sead::TaskEvent::Slot& listener = albw::EngineSingleton::sInstance->listenerA;
            list.pushBackMember(&listener.node);
            list.pushBackMember(&other);
            if (none) {   // in no list: its own links null, the list's as they were
                listener.node.list = nullptr;
                listener.node.prev = listener.node.next = nullptr;
            }
            listener.connected = true;
        }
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
            e->listenerA.delegate.invoke(reinterpret_cast<sead::TaskBase*>(uintptr_t(v)));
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
