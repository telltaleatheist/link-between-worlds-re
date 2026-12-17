// Runs native classes on objects given in the original's 3DS layout, for tests/objects/objects_run.py: each line of
// stdin is one case, each line of stdout its answer. docs/native-objects.md, "Testing across two layouts".
//
// A case: an entry name (insert: sead::PtrArrayImpl::insert; discard: Demo::discardQueuedCommands; queue34:
// Demo::queueCommandType34), then words as key=hex:
//   r0= r1= r2=          the arguments (3DS addresses, or numbers)
//   g=                   Demo::sInstance (0x0070A210)
//   thread=              the 3DS address of the thread running the call (sead::Thread)
//   testvt=              the vtable address of the tests' own command class
//   heap=addr:size:a,b   a sead::ExpHeap made at addr (sead::ExpHeap::create, no lock), then blocks of sizes a, b...
//                        taken from it, as the original's were before its call (tests/objects/objects_run.py)
//   mem=addr:bytes       a piece of the original's memory
// The answer: mem=addr:bytes for every piece after the call, the heaps' headers and lists stored into them.
#include <cstdio>
#include <iostream>
#include <sstream>
#include <string>

#include "../native/quiet_faults.h"
#include "convert_demo.h"

using namespace objtest;

static uint32_t hex32(const std::string& s) { return uint32_t(std::stoul(s, nullptr, 16)); }

static std::vector<uint8_t> unhex(const std::string& s) {
    std::vector<uint8_t> b(s.size() / 2);
    for (size_t i = 0; i < b.size(); ++i)
        b[i] = uint8_t(std::stoul(s.substr(2 * i, 2), nullptr, 16));
    return b;
}

static std::vector<std::string> split(const std::string& s, char c) {
    std::vector<std::string> out;
    std::stringstream ss(s);
    std::string part;
    while (std::getline(ss, part, c))
        out.push_back(part);
    return out;
}

static void run_case(const std::string& line) {
    std::istringstream in(line);
    std::string entry, word;
    in >> entry;
    Image img;
    PtrMap map;
    std::vector<std::pair<uint32_t, sead::ExpHeap*>> heaps;
    std::vector<void*> taken;   // the blocks taken before the call: not commands
    uint32_t r[3] = {0, 0, 0}, g = 0, thread = 0;
    while (in >> word) {
        const size_t eq = word.find('=');
        const std::string key = word.substr(0, eq), val = word.substr(eq + 1);
        if (key == "r0" || key == "r1" || key == "r2") {
            r[key[1] - '0'] = hex32(val);
        } else if (key == "g") {
            g = hex32(val);
        } else if (key == "thread") {
            thread = hex32(val);
        } else if (key == "testvt") {
            TestCommand::vtable3ds = hex32(val);
        } else if (key == "heap") {
            const auto p = split(val, ':');
            sead::ExpHeap* h = sead::ExpHeap::create(hex32(p[0]), hex32(p[1]), "TestHeap", false);
            if (!h)
                fail("a heap the original could not make", hex32(p[0]));
            if (p.size() > 2)
                for (const std::string& size : split(p[2], ','))
                    taken.push_back(h->tryAlloc(hex32(size), 4, 1));
            map.add(hex32(p[0]), h);
            heaps.push_back({hex32(p[0]), h});
        } else if (key == "mem") {
            const auto p = split(val, ':');
            img.regions[hex32(p[0])] = unhex(p.size() > 1 ? p[1] : "");
        } else {
            fail(("an unknown word: " + key).c_str(), 0);
        }
    }
    commands_loaded.clear();
    TestCommand::runs = 0;
    static sead::ThreadMgr thread_mgr;
    sead::ThreadMgr::setInstance(&thread_mgr);
    sead::Thread* t = thread ? load_thread(img, map, thread) : nullptr;
    thread_mgr.setCurrentThread(t);

    if (entry == "insert") {
        sead::PtrArrayImpl a;
        load_ptr_array_opaque(img, map, r[0], &a);
        a.insert(int32_t(r[1]), opaque(map, r[2]));
        store_ptr_array_opaque(img, map, r[0], &a);
    } else if (entry == "discard") {
        albw::Demo::sInstance = g ? load_demo(img, map, g) : nullptr;
        albw::Demo::discardQueuedCommands();
        if (albw::Demo::sInstance)
            store_demo(img, map, albw::Demo::sInstance);
    } else if (entry == "queue34") {
        albw::Demo* d = load_demo(img, map, r[0]);
        d->queueCommandType34(*load_time_source(img, map, r[1]));
        store_demo(img, map, d);
        // Every block the call took holds a command of type 0x34, queued or not (a full queue drops it, still built).
        struct Ctx {
            Image* img;
            PtrMap* map;
            std::vector<void*>* taken;
        } ctx{&img, &map, &taken};
        for (const auto& h : heaps)
            h.second->forEachBlock([](void* block, void* c) {
                Ctx* x = static_cast<Ctx*>(c);
                for (void* t : *x->taken)
                    if (t == block)
                        return;
                store_command(*x->img, *x->map, static_cast<albw::DemoCommandType34*>(block));
            }, &ctx);
    } else {
        fail(("an unknown entry: " + entry).c_str(), 0);
    }
    for (const albw::DemoCommand* c : commands_loaded)
        store_command(img, map, c);
    if (t)
        store_thread(img, map, t);
    for (const auto& h : heaps)
        store_exp_heap(img, h.first, h.second);

    std::string out;
    char buf[64];
    for (const auto& reg : img.regions) {
        std::snprintf(buf, sizeof buf, "mem=%08x:", reg.first);
        out += buf;
        for (uint8_t b : reg.second) {
            std::snprintf(buf, sizeof buf, "%02x", b);
            out += buf;
        }
        out += ' ';
    }
    std::cout << out << '\n';
    for (const auto& h : heaps)
        h.second->destroy();
}

int main() {
    albw_test::installQuietFaults();
    std::string line;
    while (std::getline(std::cin, line))
        if (!line.empty())
            run_case(line);
    return 0;
}
