// Our side of stage_made.py's operation, run from startup_cli.cpp.
#include "stage_made_ops.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <vector>

#include "game/app/resource_root.h"
#include "game/common/actors.h"
#include "game/common/byaml_iter.h"
#include "game/common/object_00709df8.h"
#include "game/common/stage_made.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/common/world_start.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/message/msg_mgr.h"
#include "game/sead/exp_heap.h"
#include "game/sead/heap.h"
#include "made_player.h"
#include "quiet_actor.h"
#include "stage_ops.h"

namespace objtest {

namespace {

using Map = albw::Object0070C8E0;
using World = albw::Object00709DF8;
using Slot = albw::display::PoolSlot;

constexpr int32_t kNamed = 7;   // the entrance that is given a name
constexpr uint32_t kMost = 8;   // actors of the test's

struct Given {
    int32_t number;
    uint32_t words[9];
};

std::string gEntrance = "-";
std::vector<Given> gGiven;
bool gReal;
std::string gLog;
uint32_t gStates;
albw::Object0070FB60 gLink;
MadeMachine gPart;
Bare<albw::display::ModelInstance> gModels[kMost];
Slot gSlots[kMost];
uint32_t gMaps;
albw::Actor** gWasBegin;
albw::Actor** gWasEnd;
sead::Heap* gHalf;
albw::HeapSafeString* gDoor;

uint32_t a3(const void* p) { return p ? sead::Heap::address3dsOf(p) : 0; }

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

uint32_t bits(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return v;
}

// The bytes of a run of the 3DS's memory, as hex.
struct Bytes {
    std::string out;
    Bytes& add(uint32_t v, int n) {
        for (int i = 0; i < n; ++i) {
            char b[3];
            std::snprintf(b, sizeof b, "%02x", unsigned(v >> 8 * i & 0xFF));
            out += b;
        }
        return *this;
    }
    Bytes& floats(const float* v, int n) {
        for (int i = 0; i < n; ++i)
            add(bits(v[i]), 4);
        return *this;
    }
};

std::string textHex(const sead::SafeString& s) {
    Bytes b;
    for (const char* p = s.cstr(); *p; ++p)
        b.add(uint8_t(*p), 1);
    return b.out;
}

uint32_t crc(const uint32_t* words, uint32_t n) {
    uint32_t c = ~0u;
    for (uint32_t i = 0; i < 4 * n; ++i) {
        c ^= words[i / 4] >> 8 * (i % 4) & 0xFF;
        for (int k = 0; k < 8; ++k)
            c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0);
    }
    return ~c;
}

// The file of the place, as 0x002761A0 loads it; of its things the rooms, entrances and blocks alone.
void readPlace(albw::StageObject& stage, int32_t& entrance) {
    const Map& map = *Map::sInstance;
    const std::string path = std::string("Byaml/") + map.names[0].cstr() + "_stage.byaml";
    sead::ResourceLoadArg arg;
    arg.path = sead::SafeString(path.c_str());
    arg.archiveName = sead::SafeString("World");
    arg.b35 = 0xFF;
    arg.b36 = 0xF;
    arg.b38 = 1;
    const sead::NamedResource& file = *albw::ResourceRoot::sInstance->load(arg);
    const albw::ByamlIter root(file.data, file.dataSize);
    albw::ByamlIter list;
    root.tryGetIterByKey(&list, "System");
    for (int32_t i = 0; i < list.getSize(); ++i) {
        albw::ByamlIter entry;
        list.tryGetIterByIndex(&entry, i);
        int32_t id = 0;
        if (entry.tryGetIntByKey(&id, "ID"))
            albw::StageObject::readSystem(uint16_t(id), entry, map.origin);
    }
    stage.joinRooms();
    if (entrance >= 0 && stage.entrances[entrance].unique < 0)
        for (int32_t i = 0; i < stage.kEntrances; ++i)
            if (stage.entrances[i].unique >= 0) {
                entrance = i;
                break;
            }
}

void answerLoad(albw::StageObject* stage, int32_t& entrance) {
    const Map& map = *Map::sInstance;
    gLog += (gLog.empty() ? "" : " ") + hex(a3(stage)) + "," + hex(uint32_t(entrance)) + "," + hex(a3(map.stage)) + "," + hex(a3(map.lastStage)) + "," +
            hex(sead::HeapMgr::getCurrentHeap()->objectAddress3ds) + "," + hex(bits(map.origin[0])) + "," + hex(bits(map.origin[1])) + "," + hex(bits(map.origin[2]));
    if (stage && gReal)
        readPlace(*stage, entrance);
    if (stage)
        for (const Given& g : gGiven) {
            albw::StageEntrance& e = stage->entrances[g.number];
            std::memcpy(e.position, g.words, sizeof e.position);
            std::memcpy(e.position2, g.words + 3, sizeof e.position2);
            e.angle = g.words[6];
            e.arg1 = uint16_t(g.words[7]);
            e.room = int16_t(g.words[7] >> 16);
            e.unique = int16_t(g.words[8]);
            e.link = int16_t(g.words[8] >> 16);
            e.name = g.number == kNamed ? gDoor : nullptr;
        }
    if (gEntrance != "-")
        entrance = int32_t(uint32_t(std::stoul(gEntrance, nullptr, 16)));
}

std::string ring(const Map& m) {
    return hex(uint32_t(m.visited.most)) + "," + hex(uint32_t(m.visited.first)) + "," + hex(uint32_t(m.visited.count)) + ":" + hex(uint32_t(m.visitedFloors[0])) + "," +
           hex(uint32_t(m.visitedFloors[1]));
}

std::string marks(const Map& m) {
    std::vector<std::string> all;
    for (uint32_t i = 0; m.states && i < gStates; ++i)
        all.push_back(hex(crc(m.states[i].bits, albw::StageState::kWords)));
    for (int32_t i = 0; i < m.placeFlags.size(); ++i) {
        const albw::PlaceFlagList& list = *m.placeFlags.at(i);
        Bytes b;
        for (uint32_t k = 0; k < list.count; ++k)
            for (uint32_t v : list.flags[k].bits)
                b.add(v, 4);
        all.push_back(b.out);
    }
    std::string out;
    for (const std::string& s : all)
        out += (&s == &all[0] ? "" : " ") + s;
    return out;
}

std::string mapText(const Map& m) {
    Bytes at, stages, origin, back;
    at.floats(m.m10, 6).add(m.m28, 4).add(uint16_t(m.m2C), 2);
    for (int16_t v : m.m2E)
        at.add(uint16_t(v), 2);
    at.add(a3(m.m34), 4);
    stages.add(a3(m.stage), 4).add(a3(m.lastStage), 4);
    origin.floats(m.origin, 3);
    const albw::Room room = World::sInstance ? World::sInstance->room24 : albw::Room();
    back.add(uint8_t(room.kind), 1).add(uint32_t(room.number), 4).add(uint16_t(room.m08), 2).add(room.m0A, 1);
    const auto* const actors = albw::Object00706E20::sInstance;
    const uint32_t flag = actors && actors->placeFlags ? actors->placeFlags->m30 : 0;
    return at.out + "|" + stages.out + "|" + hex(m.stageNumber) + "," + hex(m.m5B54) + "|" + origin.out + "|" + textHex(m.names[0]) + "/" + textHex(m.names[1]) + "/" + textHex(m.names[2]) +
           "|" + ring(m) + "|" + back.out + "," + hex(m.placeKept) + "|" + hex(flag);
}

std::string shown() {
    std::string out;
    for (uint32_t i = 0; i < gMaps; ++i)
        out += (i ? " " : "") + hex(gModels[i]->bits.filled) + "," + hex(gSlots[i].taken.leaving);
    if (gMaps) {
        albw::Object00706E20::sInstance->begin = gWasBegin;
        albw::Object00706E20::sInstance->end = gWasEnd;
    }
    gMaps = 0;
    return out;
}

void gone(const std::string& what) {
    if (what == "world")
        World::sInstance = nullptr;
    else if (what == "link")
        albw::Object0070FB60::sInstance = nullptr;
    else if (what == "actors")
        albw::Object00706E20::sInstance = nullptr;
    else if (what == "lists")
        albw::Object00706E20::sInstance->placeFlags = nullptr;
    else if (what == "kind")
        Map::sInstance->m40 = nullptr;
    else if (what == "states")
        Map::sInstance->states = nullptr;
    else if (what == "root")
        albw::ResourceRoot::sInstance = nullptr;
    else if (what == "map")
        Map::sInstance = nullptr;
}

}  // namespace

bool stageMadeOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op, verb;
    in >> op;
    if (op != "sm")
        return false;
    in >> verb;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto toFloat = [&](size_t i) {
        const uint32_t v = x(i);
        float f;
        std::memcpy(&f, &v, 4);
        return f;
    };
    answer = "-";
    Map* const map = Map::sInstance;
    static Map* kept;   // once the pointer is null, still there
    if (map)
        kept = map;
    Map& m = *kept;
    if (verb == "on") {
        if (!w.empty())
            albw::gStageParts.load = answerLoad;
        gPart.renew().current = 0;
        gLink.m14 = &gPart.get();
        albw::Object0070FB60::sInstance = &gLink;
        gStates = m.stateCount;
    } else if (verb == "room") {
        albw::Room r;
        r.kind = int8_t(x(0));
        r.number = int32_t(x(1));
        r.m08 = int16_t(x(2));
        World::sInstance->room = r;
    } else if (verb == "make") {
        gStates = m.stateCount;
        {
            sead::ScopedCurrentHeapSetter current(gHalf);
            m.makeStage();
        }
        blocks = stageImage(*m.stage);
        heaps = {gHalf};
        answer = gLog + ";" + mapText(m);
        gLog.clear();
    } else if (verb == "give") {
        gReal = false;
        gEntrance = w.at(0);
        gGiven.clear();
        for (size_t i = 1; i < w.size(); i += 10) {
            Given g;
            g.number = int32_t(x(i));
            for (size_t k = 0; k < 9; ++k)
                g.words[k] = x(i + 1 + k);
            gGiven.push_back(g);
        }
    } else if (verb == "real") {
        gReal = true;
        gEntrance = "-";
        gGiven.clear();
    } else if (verb == "empty") {
        gHalf->freeAll();
    } else if (verb == "heap") {
        const auto* const course = static_cast<const albw::TaskCourse*>(World::sInstance->course);
        sead::Heap* const stage = course->stage->made.heaps[0];
        {
            sead::ScopedCurrentHeapSetter current(stage);
            void* const block = sead::allocFromCurrentHeap(albw::HeapSafeString::k3dsSize, sizeof(albw::HeapSafeString));
            gDoor = albw::makeHeapText(block, nullptr, sead::SafeString("Half"));
        }
        gHalf = sead::ExpHeap::create(x(0), "Half", stage, 1, false);
        answer = hex(gHalf ? gHalf->objectAddress3ds : 0);
    } else if (verb == "forget") {
        m.m34 = nullptr;
        m.stage = nullptr;
        m.bch7728 = m.bch772C = nullptr;
    } else if (verb == "ring") {
        m.visited.most = int32_t(x(0));
        m.visited.first = int32_t(x(1));
        m.visited.count = int32_t(x(2));
        m.visitedFloors[0] = int32_t(x(3));
        m.visitedFloors[1] = int32_t(x(4));
    } else if (verb == "mark") {
        gStates = m.stateCount;
        for (uint32_t i = 0; i < gStates; ++i)
            for (uint32_t k = 0; k < 14; ++k)
                m.states[i].bits[k] = 14 * i + k + 1;
        for (int32_t i = 0; i < m.placeFlags.size(); ++i)
            for (uint32_t k = 0; k < 3 * m.placeFlags.at(i)->count; ++k)
                m.placeFlags.at(i)->flags[k / 3].bits[k % 3] = 0x100 * uint32_t(i) + k + 1;
    } else if (verb == "rows") {
        m.stateCount = x(0);
    } else if (verb == "visit") {
        albw::Room r;
        r.kind = int8_t(x(0));
        r.number = int32_t(x(1));
        m.visitPlace(r);
        answer = ring(m) + ";" + marks(m);
    } else if (verb == "origin") {
        uint32_t out[4] = {0xAAAAAAAA, 0xAAAAAAAA, 0xAAAAAAAA, 0xAAAAAAAA};
        float place[3];
        std::memcpy(place, out, sizeof place);
        m.m40->stageOrigin(w[0] == "out" ? nullptr : place, sead::SafeString(w[0] == "same" ? m.m40->stages.root->key : w[0] == "none" || w[0] == "out" ? "" : w[0].c_str()));
        answer = Bytes().floats(place, 3).add(out[3], 4).out;
    } else if (verb == "row") {
        m.m40->setRow(x(0));
        answer = hex(uint32_t(m.m40->m10 - m.m40->rows));
    } else if (verb == "far") {
        m.mapHere = x(1);
        m.mapLeft = x(2);
        answer = hex(Map::isOtherMap(map, x(0)));
    } else if (verb == "near") {
        m.mapHere = x(0);
        m.mapLeft = x(1);
    } else if (verb == "maps") {
        if (w.empty()) {
            answer = shown();
            return true;
        }
        static QuietActor<albw::ActorMapField> actors[kMost];
        static albw::ActorProfile field, other;
        static albw::Actor* table[kMost];
        field.id = 0x15B;
        other.id = 0x15C;
        gMaps = uint32_t(w.size() / 4);
        for (uint32_t i = 0; i < gMaps; ++i) {
            const uint32_t how = x(4 * i);
            albw::display::ModelInstance& model = gModels[i].clear();
            gSlots[i] = Slot();
            gSlots[i].taken.leaving = 0;
            model.bits.filled = uint8_t(x(4 * i + 3));
            model.poolSlot = &gSlots[i];
            model.flags = 0x3E;
            actors[i].profile = how == 2 ? &other : &field;
            actors[i].m530 = how == 3 ? nullptr : &model;
            actors[i].m560 = x(4 * i + 2);
            actors[i].m564 = uint8_t(x(4 * i + 1));
            table[i] = how ? &actors[i] : nullptr;
        }
        albw::Object00706E20& all = *albw::Object00706E20::sInstance;
        gWasBegin = all.begin;
        gWasEnd = all.end;
        all.begin = table;
        all.end = table + gMaps;
    } else if (verb == "link") {
        gPart->current = int16_t(x(0));
        albw::Object00706E20::sInstance->placeFlags->m30 = 7;
    } else if (verb == "kept") {
        for (size_t i = 0; i < 3; ++i)
            m.keptPlace[i] = toFloat(i);
        m.keptAngle = x(3);
        m.keptRoom = x(4);
        m.placeKept = uint8_t(x(5));
    } else if (verb == "bare") {
        m.kinds[x(0)].count = 0;
        m.kinds[x(0)].rows = nullptr;
    } else if (verb == "gone") {
        gone(w.at(0));
    }
    return true;
}

}  // namespace objtest
