// Our side of read_ahead.py's operations, run from startup_cli.cpp.
#include "read_ahead_ops.h"

#include <cstdio>
#include <set>
#include <sstream>

#include "block_image.h"
#include "boot_ops.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_threads.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/sdk/kernel.h"
#include "resload_ops.h"
#include "stage_ops.h"

namespace objtest {

namespace {

std::string hex(uint64_t v) {
    char b[20];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

std::string bytes(const albw::Room& r) {
    const uint32_t n = uint32_t(r.number);
    const uint16_t e = uint16_t(r.m08);
    const uint8_t all[12] = {uint8_t(r.kind), 0, 0, 0, uint8_t(n), uint8_t(n >> 8), uint8_t(n >> 16), uint8_t(n >> 24),
                             uint8_t(e), uint8_t(e >> 8), r.m0A, 0};
    std::string out;
    for (const uint8_t b : all) {
        char two[3];
        std::snprintf(two, sizeof two, "%02x", b);
        out += two;
    }
    return out;
}

}  // namespace

bool loadThreadReads() {
    const albw::EngineSingleton* const engine = albw::EngineSingleton::sInstance;
    return engine && engine->backgroundLoad && engine->backgroundLoad->requestState == 2;
}

bool readAheadOp(const std::string& text, sead::Heap* root, std::string& answer, std::string& blocks,
                 std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    static const std::set<std::string> kOps = {"ahsteps", "ahask", "ahwake", "ahresume", "ahwait", "ahsleep", "ahslow", "ahnone", "ahproc", "ahmap", "ahshow"};
    if (kOps.count(op) == 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    auto x = [&](size_t i) { return std::stoull(w.at(i), nullptr, 16); };
    using World = albw::Object00709DF8;
    using Parked = albw::Singleton007125B0;
    albw::EngineSingleton*& engine = albw::EngineSingleton::sInstance;
    albw::BackgroundLoadThread* const thread = engine ? engine->backgroundLoad : nullptr;
    answer = "-";
    if (op == "ahsteps") {
        World::sInstance->m74[3] = uint32_t(x(0));
        return true;
    } else if (op == "ahask") {
        albw::Room to;
        to.kind = int8_t(uint8_t(x(0)));
        to.number = int32_t(uint32_t(x(1)));
        to.m08 = int16_t(uint16_t(x(2)));
        to.m0A = uint8_t(x(3));
        answer = World::sInstance->readAhead(to) ? "1" : "0";
    } else if (op == "ahwake") {
        Parked::sInstance->wakeAll();
    } else if (op == "ahresume") {
        thread->resume();
    } else if (op == "ahwait") {
        thread->waitIdle();
    } else if (op == "ahsleep") {
        Parked::sleepFor(int32_t(uint32_t(x(0))), x(1) != 0);
    } else if (op == "ahslow") {
        slowRead(int32_t(x(0)), int64_t(x(1)));
    } else if (op == "ahnone") {
        const std::string& n = w.at(0);
        if (n == "engine")
            engine = nullptr;
        else if (n == "thread")
            engine->backgroundLoad = nullptr;
        else if (n == "root")
            albw::ResourceRoot::sInstance = nullptr;
        else if (n == "map")
            albw::Object0070C8E0::sInstance = nullptr;
        else if (n == "busy")
            albw::Singleton00712588::sInstance = nullptr;
        else if (n == "parked")
            Parked::sInstance = nullptr;
        else if (n == "world")
            World::sInstance = nullptr;
        else
            thread->asked.loader = nullptr;
        return true;
    } else if (op == "ahproc") {
        thread->m88 = int32_t(uint32_t(x(0)));
    } else if (op == "ahmap") {
        albw::Object0070C8E0& map = *albw::Object0070C8E0::sInstance;
        map.stage = stageMap().stage;
        map.stageNumber = stageMap().stageNumber;
        map.stateCount = stageMap().stateCount;
        map.states = stageMap().states;
    }
    if (const World* const world = World::sInstance)
        answer += ";" + archiveRecordWords(world->mD4) + ";" + bytes(world->roomD8) + ";" + world->nameE4.cstr();
    else
        answer += ";-";
    const albw::ResourceRoot* const files = albw::ResourceRoot::sInstance;
    answer += ";" + (files ? std::to_string(files->stopReading) : "-") + ";" + hex(albw::sdk::kernel::virtualTimeNs());
    BlockImage image;
    gameThreadsImage(image);
    std::ostringstream out;
    image.print(out);
    blocks = out.str();
    if (!loadThreadReads())
        heaps.push_back(root);
    return true;
}

}  // namespace objtest
