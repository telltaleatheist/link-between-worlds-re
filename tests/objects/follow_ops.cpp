#include "follow_ops.h"

#include <cstdio>
#include <sstream>

#include "block_image.h"
#include "course_ops.h"
#include "crt/arm_float.h"
#include "game/app/engine_singleton.h"
#include "game/app/game_input.h"
#include "game/common/angle_leaves.h"
#include "game/common/play_camera.h"
#include "game/common/world_objects.h"
#include "game/graphics/render_cameras.h"
#include "game/graphics/render_singleton.h"
#include "made_player.h"
#include "play_camera_ops.h"

namespace objtest {

namespace {

using albw::FollowView;
using Link = albw::Object0070FB60;

float gPlace[3], gMoved[3];
MadeMachine gState;
uint32_t gWay;
albw::player::WallWay gWall;
albw::CameraSubject gSubject;
// Room for the two singletons, never constructed: what the camera reads of them is set, the rest is 0.
alignas(albw::EngineSingleton) unsigned char gEngine[sizeof(albw::EngineSingleton)];
alignas(albw::GameInput) unsigned char gInput[sizeof(albw::GameInput)];

std::string hex(uint32_t v) {
    char b[12];
    std::snprintf(b, sizeof b, "%x", unsigned(v));
    return b;
}

std::string joined(const float* v, int n) {
    std::string out;
    for (int i = 0; i < n; ++i)
        out += (i ? "," : "") + hex(albw_f32_bits(v[i]));
    return out;
}

std::string boxWords(const FollowView::Bounds& b) {
    return joined(b.min, 3) + "," + joined(b.max, 3) + "," + joined(&b.share, 1) + "," + hex(b.rank) + "," + joined(&b.most, 1);
}

}  // namespace

albw::TowerCameraTag& followTower() {
    static albw::TowerCameraTag tower;
    return tower;
}

bool followOp(const std::string& text, std::string& answer, std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    if (text.compare(0, 2, "pf") != 0)
        return false;
    std::istringstream in(text);
    std::string op;
    in >> op;
    std::vector<std::string> w;
    for (std::string s; in >> s;)
        w.push_back(s);
    const auto x = [&](size_t i) { return uint32_t(std::stoul(w.at(i), nullptr, 16)); };
    const auto f = [&](size_t i) { return albw_f32_from_bits(x(i)); };
    const auto three = [&](float* to, size_t i) {
        for (size_t k = 0; k < 3; ++k)
            to[k] = f(i + k);
    };
    const auto view = [] -> FollowView& {
        return *static_cast<FollowView*>(albw::PlayCamera::sInstance->view->states->slots[0].view());
    };
    const auto box = [&](size_t i) -> FollowView::Bounds& { return x(i) ? view().boundsDC : view().boundsB8; };
    answer = "-";
    if (op == "pfengine") {
        if (w.at(0) == "none")
            albw::EngineSingleton::sInstance = nullptr;
        else {
            albw::EngineSingleton::sInstance = reinterpret_cast<albw::EngineSingleton*>(gEngine);
            albw::EngineSingleton::sInstance->m25 = uint8_t(x(0));
        }
    } else if (op == "pfscreen") {
        albw::display::RenderSingleton::sInstance->stereoSets[0]->perspective = albw::display::PerspectiveProjection(f(0), f(1), f(2), f(3));
    } else if (op == "pfpad") {
        if (w.at(0) == "none")
            albw::GameInput::sInstance = nullptr;
        else {
            albw::GameInput::sInstance = reinterpret_cast<albw::GameInput*>(gInput);
            albw::GameInput::sInstance->wrapper(2)->base.padHold = x(0);
        }
    } else if (op == "pfflags") {
        if (w.at(0) == "none")
            albw::Object0070C8E0::sInstance = nullptr;
        else
            albw::Object0070C8E0::sInstance->m76A4[0] = x(0);
    } else if (op == "pflink") {
        Link& l = *Link::sInstance;
        if (w.at(0) == "no") {
            if (w.at(1) == "place")
                l.m1C = nullptr;
            else if (w[1] == "moved")
                l.m20 = nullptr;
            else if (w[1] == "way")
                l.m24 = nullptr;
            else
                l.m14 = nullptr;
            return true;
        }
        for (uint32_t i = 0; i < 3; ++i) {
            gPlace[i] = f(i);
            gMoved[i] = f(3 + i);
        }
        gWay = x(6);
        gState.renew().current = int16_t(uint16_t(x(7)));
        l.m1C = gPlace;
        l.m20 = gMoved;
        l.m24 = &gWay;
        l.m14 = &gState.get();
    } else if (op == "pftower") {
        albw::TowerCameraTag& t = followTower();
        t.m40C = int16_t(uint16_t(x(0)));
        t.record.arg4 = uint8_t(x(1));
        t.record.arg5 = uint8_t(x(2));
        t.record.arg6 = uint16_t(x(3));
        t.record.arg7 = uint16_t(x(4));
    } else if (op == "pfrow") {
        const albw::TowerCameraRow* const r = followTower().row();
        if (!r) {
            answer = "0";
            return true;
        }
        answer = hex(r->pitch) + "," + joined(&r->distance, 1) + "," + joined(r->above, 2) + "," + joined(&r->distanceStep, 1) + "," +
                 hex(uint32_t(r->mostTurn)) + "," + joined(&r->fastest, 1) + "," + joined(&r->inner, 1) + "," + joined(&r->outer, 1) + "," +
                 joined(&r->ease, 1) + "," + hex(uint32_t(r->slowNear)) + "," + hex(uint32_t(r->slowFar)) + "," + hex(r->aside) + "," +
                 joined(&r->foot, 1) + "," + joined(&r->height, 1) + "," + hex(r->yaw);
    } else if (op == "pfnumbers") {
        albw::TowerCameraRow& r = albw::TowerCameraTag::rows()[x(0)];
        r.fastest = f(1);
        r.slowFar = int32_t(x(2));
    } else if (op == "pfwall") {
        gSubject = {};
        gWall = {};
        gSubject.m20 = w.at(0) == "none" ? nullptr : &gWall;
        if (w[0] == "none")
            return true;
        gSubject.m08 = f(0);
        gSubject.m24 = x(1);
        gSubject.m2C = uint8_t(x(2));
        float* const to[] = {&gWall.m04, &gWall.m08[0], &gWall.m08[2], &gWall.m24[0], &gWall.m24[2], &gWall.m3C[0], &gWall.m3C[2]};
        for (size_t i = 0; i < 7; ++i)
            *to[i] = f(3 + i);
    } else if (op == "pfturn") {
        float target[3];
        three(target, 0);
        view().turn(gSubject, target);
        if (courseHeap())
            heaps.push_back(courseHeap());
        BlockImage img;
        playCameraImage(img);
        std::ostringstream out;
        img.print(out);
        blocks = out.str();
    } else if (op == "pfgoal") {
        answer = hex(view().flatWay(gSubject));
    } else if (op == "pfbox") {
        FollowView::Bounds& b = box(0);
        three(b.min, 1);
        three(b.max, 4);
        b.share = f(7);
        b.rank = x(8);
        b.most = f(9);
    } else if (op == "pfadd") {
        float at[3];
        three(at, 1);
        box(0).add(at, f(4), x(5));
        answer = boxWords(box(0));
    } else if (op == "pfdraw") {
        float v[4];
        three(v, 1);
        v[3] = f(4);
        box(0).draw(v, v[3], x(5) != 0, x(6) != 0, x(7) != 0);
        answer = joined(v, 4) + "," + boxWords(box(0));
    } else if (op == "pflook") {
        float at[3];
        three(at, 1);
        answer = FollowView::lookAbout(box(0), at) ? "1," : "0,";
        answer += boxWords(box(0));
    } else if (op == "pfkeep") {
        float target[3], eye[3], out[3] = {};
        three(target, 0);
        three(eye, 3);
        answer = FollowView::keepLinkSeen(out, target, eye, f(6), view().lead) ? "1," : "0,";
        answer += joined(out, 3);
    } else if (op == "pfwithin") {
        float eye[3], target[3], at[3], share[2] = {};
        three(eye, 0);
        three(target, 3);
        three(at, 6);
        float moved[3] = {};
        if (w.size() > 12)
            three(moved, 12);
        answer = FollowView::withinPicture(share, eye, target, f(9), f(10), f(11), at, w.size() > 12 ? moved : nullptr) ? "1," : "0,";
        answer += joined(share, 2);
    } else if (op == "pflimits") {
        float v[3] = {};
        view().lead.pictureLimits(v, x(0) ? v + 2 : nullptr);
        answer = joined(v, 3);
    } else if (op == "pfcamera") {
        float eye[3], target[3], up[3];
        three(eye, 0);
        three(target, 3);
        three(up, 6);
        const albw::display::LookAtCamera c(eye, target, up);
        answer = joined(c.view, 12) + "," + joined(c.eye, 3) + "," + joined(c.target, 3) + "," + joined(c.up, 3);
    } else if (op == "pfsize") {
        answer = hex(albw::angle_size(x(0)));
    } else if (op == "pfbetween") {
        answer = hex(albw::angle_between(x(0), x(1), f(2)));
    } else if (op == "pfstep" || op == "pfease") {
        uint32_t a = x(0);
        const bool there = op == "pfstep" ? albw::step_angle(a, x(1), int32_t(x(2))) : albw::ease_angle(a, x(1), int32_t(x(2)), int32_t(x(3)), f(4));
        answer = (there ? "1," : "0,") + hex(a);
    } else {
        return false;
    }
    return true;
}

}  // namespace objtest
