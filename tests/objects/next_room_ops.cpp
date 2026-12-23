// Our side of the operations of tests/objects/next_room.py.
#include "next_room_ops.h"

#include <algorithm>
#include <cstring>
#include <memory>
#include <sstream>

#include "render_ops.h"   // frame_draw_ops.h needs it before
#include "eye_views_ops.h"
#include "game/actor/actor_profile.h"
#include "game/collision/collision_mgr.h"
#include "game/common/camera_area.h"
#include "game/common/place_request.h"
#include "game/common/stage_object.h"
#include "game/common/way_in_event.h"
#include "game/common/world_objects.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/model_instance.h"
#include "game/graphics/render_singleton.h"
#include "game/player/player.h"
#include "way_in_ops.h"

namespace objtest {

namespace {

using albw::StageEntrance;
using albw::StageObject;
using albw::StageRoom;
using albw::WayInEvent;
using albw::display::AssetSingleton;
using albw::display::RenderSingleton;
using h_ops::hx;
using Link = albw::Object0070FB60;
using Map = albw::Object0070C8E0;

constexpr uint32_t kPoolMost = 0x200;

bool gScene = false;
bool gMoves = false;
int16_t gMovesTo = 0;
uint32_t gMeshes[8][2][0x40];   // stand for meshes: only where they are is used
albw::ActorProfile gProfiles[8];

StageObject* stage() { return Map::sInstance ? Map::sInstance->stage : nullptr; }
StageRoom& room(uint32_t i) { return stage()->rooms[i]; }
albw::Placement& record(uint32_t i) { return cull_ops::world().actors[i].record; }
albw::display::ModelInstance& instance(uint32_t i) { return eye_views_ops::gInstances[i].it(); }

std::string where() {
    const StageObject* const s = stage();
    if (!s)
        return "-";
    if (gScene)
        return hx(uint16_t(s->room));
    std::string out = hx(uint16_t(s->room)) + "," + hx(uint16_t(s->lastRoom));
    if (const albw::CollisionMgr* const mgr = albw::CollisionMgr::sInstance) {
        std::string near;
        int n = 0;
        for (const sead::ListNode* node = mgr->mBF3C.front(); node != mgr->mBF3C.end() && n < 0x50; node = node->next, ++n) {
            std::string which = "-";
            for (uint32_t i = 0; i < 0x40; ++i)
                if (node == &s->rooms[i].node504)
                    which = hx(i);
            near += (n ? "." : "") + which;
        }
        out += "," + hx(uint32_t(mgr->mBF3C.count)) + "[" + near + "]";
    }
    return out;
}

std::string meshName(const void* at) {
    const auto* const first = reinterpret_cast<const uint8_t*>(gMeshes);
    const auto* const p = static_cast<const uint8_t*>(at);
    return !p ? "0" : p >= first && p < first + sizeof gMeshes ? hx(uint32_t(p - first)) : "?";
}

std::string state() {
    std::string out = where();
    out += ";" + (WayInEvent::pace ? hx(uint32_t(WayInEvent::pace - albw::kWayInPace)) : std::string("-"));
    if (const StageObject* const s = stage())
        for (int32_t i = 0; i < std::min(s->roomCount, 0x40); ++i) {
            const StageRoom& r = s->rooms[i];
            out += ";" + hx(r.state.count) + "," + hx(uint8_t(r.state.current)) + "," + hx(uint8_t(r.state.previous)) + "," + hx(albw_f32_bits(r.m3F8));
            if (gScene)
                continue;
            if (const auto* const ring = dynamic_cast<const albw::CameraRing*>(r.cameraArea))
                out += "," + hx(albw_f32_bits(ring->last[0])) + "," + hx(ring->fresh);
            else if (const auto* const path = dynamic_cast<const albw::CameraPath*>(r.cameraArea))
                out += "," + hx(path->current != nullptr) + "," + hx(albw_f32_bits(path->m24)) + "," + hx(albw_f32_bits(path->m34));
        }
    const auto* const kind = Map::sInstance ? Map::sInstance->m40 : nullptr;
    out += ";";
    for (int i = 0; i < 4; ++i)
        out += (i ? "," : "") + (kind ? hx(kind->bits11C[16 + i]) : std::string(i ? "" : "-"));
    if (!kind)
        out.resize(out.size() - 3);
    const RenderSingleton* const rs = RenderSingleton::sInstance;
    if (gScene && rs) {
        const sead::PtrArrayImpl& pool = rs->poolC.array;
        out += ";" + hx(uint32_t(pool.ptrNum)) + ":";
        for (uint32_t i = 0; i < std::min(uint32_t(pool.ptrNum), kPoolMost); ++i)
            out += (i ? "." : "") + meshName(pool.ptrs[i]);
        out += ";";
        for (uint32_t i = 0; i < 8; ++i)
            out += (i ? "," : "") + hx(instance(i).flags);
    }
    return out;
}

}  // namespace

bool nextRoomOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    std::istringstream in(text);
    std::string op;
    in >> op;
    if (op.compare(0, 2, "nr") != 0)
        return false;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto run = [&](const std::function<std::string()>& call) {
        std::string told;
        wayInRun(call, told, blocks, heaps);
        answer = told + "#" + state();
    };
    const auto entrance = [&] {
        StageEntrance e;
        std::memset(static_cast<void*>(&e), 0x11, sizeof e);
        e.room = int16_t(uint16_t(x(0)));
        return e;
    };
    answer = "-";
    if (op == "nrready") {
        gMoves = !w.empty();
        gMovesTo = gMoves ? int16_t(uint16_t(x(0))) : int16_t(0);
        albw::gPlaceParts.roomLight = [](AssetSingleton*, int16_t unique, int32_t number) {
            wayInSaid("light," + hx(uint32_t(int32_t(unique))) + "," + hx(uint32_t(number)) + "," + where());
            if (gMoves)
                stage()->room = gMovesTo;
        };
    } else if (op == "nrviews") {
        // ours are made for real as it is
    } else if (op == "nrask") {
        run([&] { return std::string(wayInEvent().askRoom(entrance(), x(1) != 0) ? "1" : "0"); });
    } else if (op == "nrflat") {
        run([&] { return std::string(wayInEvent().askFlatRoom(entrance()) ? "1" : "0"); });
    } else if (op == "nrenter") {
        run([&] {
            StageObject::enterRoom(stage(), int32_t(x(0)), int32_t(x(1)));
            return std::string("-");
        });
    } else if (op == "nrwithdraw") {
        run([] { return std::string(albw::Object0070B728::sInstance->withdraw(&wayInEvent()) ? "1" : "0"); });
    } else if (op == "nrevents") {
        albw::Object0070B728::sInstance->m10 = uint8_t(x(0));
    } else if (op == "nrarg") {
        room(x(0)).entry.arg10 = uint16_t(x(1));
    } else if (op == "nrassets") {
        AssetSingleton::sInstance = nullptr;
    } else if (op == "nrui") {
        if (w.at(0) == "none") {
            albw::Object70B800::sInstance = nullptr;
        } else {
            albw::UiNode& node = *albw::Object70B800::sInstance->capture;
            node.state = int8_t(uint8_t(x(0)));
            node.next = int8_t(uint8_t(x(1)));
        }
    } else if (op == "nrwas") {
        if (auto* const ring = dynamic_cast<albw::CameraRing*>(room(x(0)).cameraArea)) {
            ring->last[0] = albw_f32_from_bits(x(1));
            ring->fresh = uint8_t(x(2));
        }
    } else if (op == "nrroom") {
        StageRoom& r = room(x(0));
        r.state.count = 0;
        r.state.current = int8_t(uint8_t(x(1)));
        r.state.previous = -1;
        r.m3F8 = 0.0f;
        r.number = int32_t(x(2));
        r.entry.unique = int16_t(uint16_t(x(3)));
        r.namedBy.setBuffer(albw::StageRoomList::kMost, r.namedBy.buffer);
        r.namedBy.ptrNum = 0;
        for (size_t i = 4; i < w.size(); ++i)
            r.namedBy.pushBack(&room(x(i)));
        gScene = true;
        Map::sInstance->m40 = nullptr;
    } else if (op == "nractor") {
        albw::Placement& r = record(x(0));
        r.room = int16_t(uint16_t(x(1)));
        r.serial = int16_t(uint16_t(x(2)));
        r.m2C0 = x(3);
        r.profile = w.at(4) == "none" ? nullptr : &gProfiles[x(0)];
        if (r.profile)
            gProfiles[x(0)].m21 = uint8_t(x(4));
    } else if (op == "nrmesh") {
        static void* lists[8][2][0x40];
        const uint32_t i = x(0);
        for (uint32_t k = 0; k < 2; ++k) {
            for (uint32_t j = 0; j < x(1 + k); ++j)
                lists[i][k][j] = &gMeshes[i][k][j];
            (k ? instance(i).meshes68 : instance(i).meshes) = {int32_t(x(1 + k)), int32_t(x(1 + k)), lists[i][k]};
        }
        gScene = true;
    } else if (op == "nrlink") {
        static Link link;
        static albw::player::Player& player = *::new albw::player::Player;   // never taken out: his end tells the sound system
        link.m10 = &player;
        player.m2CC = x(0);
        Link::sInstance = &link;
    } else if (op == "nrfull") {
        RenderSingleton::sInstance->poolC.array.ptrNum = int32_t(x(0));
        RenderSingleton::sInstance->poolC.array.ptrNumMax = int32_t(x(1));
    } else if (op == "nrnone") {
        if (w.at(0) == "rs")
            RenderSingleton::sInstance = nullptr;
        else if (w[0] == "actors")
            albw::Object00706E20::sInstance = nullptr;
        else
            Link::sInstance = nullptr;
    } else if (op == "nrothers") {
        const bool all = StageObject::takeOtherRooms(stage(), int32_t(x(0)));
        answer = std::string(all ? "1#" : "0#") + state();
    } else if (op == "nrone") {
        RenderSingleton::takeRoom(RenderSingleton::sInstance, int32_t(x(0)));
        answer = "-#" + state();
    } else if (op == "nrput") {
        instance(x(0)).putInPictures(int32_t(x(1)));
        answer = "-#" + state();
    } else if (op == "nrin") {
        answer = record(x(0)).isIn(int32_t(x(1))) ? "1" : "0";
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
