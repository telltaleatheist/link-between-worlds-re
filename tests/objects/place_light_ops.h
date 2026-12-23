// Our side of startup_place_light.py's ops: a place's light made ready and dropped (place_light.cpp, scene_env.cpp).
#ifndef ALBW_TESTS_OBJECTS_PLACE_LIGHT_OPS_H
#define ALBW_TESTS_OBJECTS_PLACE_LIGHT_OPS_H

#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "area_ops.h"
#include "game/app/engine_singleton.h"
#include "game/app/resource_root.h"
#include "game/common/object_00709df8.h"
#include "game/common/object_0070bb18.h"
#include "game/common/stage_object.h"
#include "game/common/world_objects.h"
#include "game/demo/demo.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/holder_50450c.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sead/heap.h"
#include "light_calc_ops.h"
#include "made_player.h"

namespace objtest {
namespace place_ops {

using namespace albw::display;
using albw::Object70BB18;
using albw::Object70BB18Entry;
using albw::Object70BB18Item;
using area_ops::a3;
using cull_ops::toFloat;
using cull_ops::words;
using h_ops::hx;

inline std::map<std::string, std::string> gSeen;
inline std::set<uint32_t> gUsed;
inline std::unique_ptr<albw::Object0070C8E0> gMap;
inline std::vector<uint8_t> gFile;

inline SceneEnv& env(uint32_t i) {
    AssetSingleton& a = *AssetSingleton::sInstance;
    return i < 0x10 ? *a.environments[i] : static_cast<SceneEnv&>(i < 0x20 ? a.pool[int(i & 0xF)] : a.switches[int(i & 0xF)]);
}
inline Object70BB18& lights() { return *Object70BB18::sInstance; }
inline Object70BB18Entry& entry(uint32_t i) { return i < 8 ? lights().slotsA4[i] : lights().pairs[i - 8]; }

inline std::string bytesText(std::initializer_list<uint8_t> v) {
    std::string out;
    static const char* const kDigits = "0123456789abcdef";
    for (uint8_t b : v)
        out += {kDigits[b >> 4], kDigits[b & 15]};
    return out;
}
inline std::string bytesText(const uint8_t* p, uint32_t n) {
    std::string out;
    for (uint32_t i = 0; i < n; ++i)
        out += bytesText({p[i]});
    return out;
}
inline void add(std::string& out, const std::string& s) { out += (out.empty() ? "" : ",") + s; }
inline std::string halves(uint16_t a, uint16_t b) {   // the word of two halfwords, eight digits
    return bytesText({uint8_t(b >> 8), uint8_t(b), uint8_t(a >> 8), uint8_t(a)});
}

inline std::string entryText(const Object70BB18Entry& e) {
    std::string out = halves(uint16_t(e.m04), uint16_t(e.m06)), sets;
    for (const albw::LightColorSet* s : e.sets)
        add(sets, s ? hx(uint32_t(s - lights().colors284)) : "n");
    return out + "," + sets + "," + hx(a3(e.m20)) + "," + hx(a3(e.m24)) + "," + hx(e.count) + "," + hx(e.frames) + "," + words(&e.share, 1) + "," +
           bytesText({e.fading, e.m35});
}

inline std::string lightWords(const LightInstance& l) {
    std::string out;
    for (uint32_t off = 0; off < 0x6C; off += 4)
        add(out, hx(l.word(off)));
    return out + "," + hx(light_image::sourceAddress(l.source));
}

inline std::string lightList(const LightList& l) {
    std::string out = hx(uint32_t(l.items.ptrNum)) + "," + hx(l.flags) + "," + hx(a3(l.resource));
    for (int32_t i = 0; i < l.items.ptrNum; ++i)
        out += "/" + lightWords(*l.at(i));
    return out;
}

inline std::string places(const albw::Object006E62DC& o) {
    std::string out = hx(o.flags) + "," + hx(uint8_t(o.follow)) + "," + words(o.places, 9) + "," + words(&o.distance, 3) + "," + hx(o.moveCount) + "," +
                      hx(o.moveFrames) + "," + words(&o.moveStep, 1) + "," + words(o.way, 3) + ";" + hx(uint32_t(o.count)) + ",";
    for (int32_t i = 0; i < o.count; ++i)
        out += (i ? "," : "") + hx(uint32_t(o.items[i].set) | uint32_t(o.items[i].m02) << 16 | uint32_t(uint8_t(o.items[i].place)) << 24);
    return out;
}

inline std::string envText(uint32_t i) {
    const SceneEnv& e = env(i);
    std::string out = e.name.cstr();
    for (const auto& s : e.characters)
        out += std::string("|") + s.cstr();
    for (const auto& s : e.backgrounds)
        out += std::string("|") + s.cstr();
    for (const auto& s : e.fogs)
        out += std::string("|") + s.cstr();
    out += std::string("|") + e.colorSet.cstr() + "|" + e.postEffect.cstr();
    out += ";" + words(e.postEffectColor, 4) + "," + words(e.ambient, 4) + "," + words(e.fixed, 6) + ";" + hx(uint32_t(e.colors.counts[0])) + "," +
           words(e.colors.words, 38) + ";" + words(e.effect, 3) + ";";
    const auto low = [](uint16_t v) { return uint8_t(v); };
    const auto high = [](uint16_t v) { return uint8_t(v >> 8); };
    out += bytesText({low(e.m574), high(e.m574), low(e.m576), high(e.m576), uint8_t(e.m578), e.m579, e.postEffectFlags, e.fixedFlags, e.m57C, e.changed,
                      e.m57E, e.m57F, e.follow, uint8_t(e.kind), low(e.m582), high(e.m582), e.m584});
    if (i >= 2)
        out += std::string(";") + static_cast<const NamedSceneEnv&>(e).envName.cstr();
    if (i >= 0x10) {
        const auto& s = static_cast<const SwitchSceneEnv&>(e);
        out += ";" + hx(uint32_t(s.count)) + ",";
        for (int32_t k = 0; k < s.count; ++k)
            out += bytesText({low(uint16_t(s.numbers[k])), high(uint16_t(s.numbers[k]))});
    }
    return out;
}

using Items = std::vector<std::pair<std::string, std::string>>;

inline void lightItems(Items& out) {
    const Object70BB18& g = lights();
    out.push_back({"gl", hx(g.mF94) + "," + hx(g.mFA7) + "," + hx(g.mFA8) + "," + hx(g.mFA9) + "," + hx(g.mFAA) + "," + hx(g.mF78)});
    for (uint32_t k = 0; k < 2; ++k)
        if (const LightList* const l = k ? g.mF70 : g.mF6C) {
            out.push_back({"gf" + hx(k), hx(a3(l)) + "," + hx(uint32_t(l->items.ptrNum)) + "," + hx(l->flags) + "," + hx(a3(l->resource))});
            for (int32_t i = 0; i < l->items.ptrNum; ++i)
                out.push_back({"gf" + hx(k) + "." + hx(uint32_t(i)), lightWords(*l->at(i))});
        }
    const auto* const block = static_cast<const Object70BB18Item*>(g.items7CBlock);
    std::string items, free;
    for (int32_t i = 0; i < g.items7CNum; ++i)
        add(items, g.items7C[i] ? hx(uint32_t(g.items7C[i] - block)) + "." + hx(g.items7C[i]->list.flags) : "n");
    for (const Object70BB18Item* p = g.items7CFree; p; p = p->m00)
        add(free, hx(uint32_t(p - block)));
    out.push_back({"gi", items + ";" + free});
    for (int32_t i = 0; i < g.items7CNum; ++i)
        if (g.items7C[i])
            out.push_back({"gj" + hx(uint32_t(g.items7C[i] - block)), lightList(g.items7C[i]->list)});
    std::string entries, freeEntries;
    for (int32_t i = 0; i < g.m90; ++i) {
        const uint32_t n = uint32_t(g.m98[i] - g.slotsA4);
        gUsed.insert(n);
        add(entries, hx(n));
    }
    for (const Object70BB18Entry* p = g.m9C; p; p = p->m00)
        add(freeEntries, hx(uint32_t(p - g.slotsA4)));
    out.push_back({"ge", entries + ";" + freeEntries});
    for (uint32_t i : gUsed)
        out.push_back({"ge" + hx(i), entryText(entry(i))});
    for (uint32_t i : {8u, 9u})
        out.push_back({"ge" + hx(i), entryText(entry(i))});
    for (uint32_t i : gUsed) {
        if (entry(i).m24)
            out.push_back({"gp" + hx(i), places(*entry(i).m24)});
        if (const albw::Object006E757C* const o = entry(i).m20) {
            const uint8_t* const at = reinterpret_cast<const uint8_t*>(o->levelLights);
            out.push_back({"gq" + hx(i), places(*o) + ";" + hx(uint32_t(o->level)) + "," + hx(o->fadeCount) + "," + hx(o->fadeFrames) + "," +
                                             words(&o->fadeStep, 1) + "," + hx(uint32_t(o->litCount)) + "," + bytesText(at, 5)});
            out.push_back({"gq" + hx(i) + ".0", lightList(o->all)});
            out.push_back({"gq" + hx(i) + ".1", lightList(o->shown)});
        }
    }
    const auto listAddress = [&](const LightList* l) -> uint32_t {   // an item's list is at the item's own start on the 3DS
        for (uint32_t i : gUsed)
            if (l && entry(i).m20 && l == &entry(i).m20->shown)
                return a3(entry(i).m20) + 0xF8;
        for (int32_t i = 0; l && block && i < 32; ++i)
            if (l == &block[i].list)
                return a3(block) + 0x54 * uint32_t(i);
        for (uint32_t j = 0; j < 4; ++j)
            if (l == &light_ops::gLists[j])
                return light_ops::kInstances + 0x1000 + 0x60 * j;
        return a3(l);
    };
    for (uint32_t i = 0; i < 51; ++i)
        out.push_back({"gs" + hx(i), hx(listAddress(g.colors284[i].m00)) + "," + hx(g.colors284[i].m04)});
    for (uint32_t i = 0; i < 6; ++i) {
        const albw::LightColorSet& s = g.colorsDAC[i];
        out.push_back({"gd" + hx(i), hx(listAddress(s.m00)) + "," + hx(s.m04) + "," + words(&s.m08, 1) + "," + words(&s.m0C, 1) + "," + words(&s.m10, 1) +
                                         "," + hx(uint32_t(s.m14) | uint32_t(s.m15) << 8 | uint32_t(s.m16) << 16 | uint32_t(s.m17) << 24) + "," +
                                         words(s.colors, 8)});
    }
    for (uint32_t k = 0; k < 2; ++k)
        if (g.heaps[k])
            out.push_back({"gh" + hx(k), hx(g.heaps[k]->getFreeSize())});
}

inline Items items() {
    Items out;
    if (Object70BB18::sInstance)
        lightItems(out);
    const AssetSingleton& a = *AssetSingleton::sInstance;
    std::string used;
    for (const SceneEnv* e : a.inUse)
        add(used, hx(e ? e->address3ds : 0));
    out.push_back({"sa", hx(uint32_t(a.poolCount)) + "," + hx(uint32_t(a.switchCount)) + "," + hx(uint32_t(a.m7CAC)) + "," +
                             hx(uint32_t(uint16_t(a.m7CB0)) | uint32_t(uint16_t(a.m7CB2)) << 16) + "," + hx(uint32_t(a.m7CB4)) + "," +
                             hx(uint32_t(a.m7CB8)) + "," + used + "," + hx(a.m7CD8 ? a.m7CD8->address3ds : 0)});
    for (uint32_t i = 0; i < 3; ++i)
        out.push_back({"sv" + hx(i), envText(i)});
    for (uint32_t b : {0x10u, 0x20u})
        for (uint32_t i = 0; i < 10; ++i)
            out.push_back({"sv" + hx(b + i), envText(b + i)});
    if (const Holder50450C* const n = Holder50450C::sInstance) {
        const auto place = [n](const void* p) { return p ? hx(uint32_t(n->entries.slotOf(p))) : std::string("n"); };
        std::string fogs, free;
        for (int32_t i = 0; i < n->entries.ptrNum; ++i)
            add(fogs, place(n->entries.ptrs[i]));
        for (const auto* p = n->entries.freeHead; p; p = p->next)
            add(free, place(p));
        out.push_back({"nf", fogs + ";" + free + ";" + place(n->m658)});
        for (int32_t i = 0; i < n->entries.ptrNum; ++i) {
            const auto* const e = static_cast<const Entry50450C*>(n->entries.ptrs[i]);
            if (!e || !e->resource)
                continue;
            out.push_back({"nf" + place(e),
                           hx(a3(dynamic_cast<const void*>(e->resource))) + "," + hx(sead::Heap::address3dsOf(e->source)) + "," + words(&e->m08, 1) + "," +
                               words(&e->m0C, 1) + "," + words(&e->m10, 1) + "," + words(&e->m14, 1) + "," + words(e->camera.view, 12) + "," +
                               words(e->camera.eye, 3) + "," + words(e->camera.target, 3) + "," + words(e->camera.up, 3) + "," + hx(e->m70) + "," +
                               words(&e->m74, 1) + "," + words(&e->m78, 1) + "," + hx(e->m7C) + "," + hx(e->m80) + "," + words(&e->m84, 1) + "," +
                               bytesText({e->m88, e->m89, e->m8A}) + ";" + bytesText(e->source->bytes + 0x28, 0x14)});
        }
    }
    if (const PostEffectHolder* const p = PostEffectHolder::sInstance)
        out.push_back({"ph", hx(p->m5C) + "," + hx(p->m5D) + (p->heap ? "," + hx(p->heap->getFreeSize()) : "")});
    return out;
}

inline std::string line() {
    std::string out = Object70BB18::sInstance ? area_ops::line() : light_ops::gLog;
    light_ops::gLog.clear();
    for (const auto& [name, text] : items()) {
        std::string& seen = gSeen[name];
        if (seen == text)
            continue;
        seen = text;
        out += " " + name + "=" + text;
    }
    return out;
}

template <class T>
void put(T& field, uint32_t v) {
    std::memcpy(&field, &v, sizeof field);
}

inline void pokePlaces(albw::Object006E62DC& o, uint32_t off, uint32_t v) {
    if (off >= 0x10 && off < 0x58) {
        albw::Object006E62DC::Item& item = o.items[(off - 0x10) / 4];
        item.set = uint16_t(v);
        item.m02 = uint8_t(v >> 16);
        item.place = int8_t(v >> 24);
        return;
    }
    switch (off) {
    case 0x04: return put(o.count, v);
    case 0x7C: return put(o.distance, v);
    case 0x80: return put(o.rate, v);
    case 0xA0: return put(o.flags, v);
    }
    auto& dark = static_cast<albw::Object006E757C&>(o);
    switch (off) {
    case 0xA4: return put(dark.all.items.ptrNum, v);
    case 0xF8: return put(dark.shown.items.ptrNum, v);
    case 0x148: return put(dark.shown.flags, v);
    case 0x14C: std::memcpy(dark.levelLights, &v, 4); return;
    case 0x150: dark.levelLights[4] = int8_t(v); return;
    case 0x154: return put(dark.level, v);
    case 0x158: return put(dark.fadeCount, v);
    case 0x15C: return put(dark.fadeFrames, v);
    case 0x164: return put(dark.litCount, v);
    }
    std::abort();
}

inline void poke(const std::string& name, uint32_t off, uint32_t v) {
    const uint32_t i = name.size() > 1 ? uint32_t(std::stoul(name.substr(1), nullptr, 16)) : 0;
    AssetSingleton& a = *AssetSingleton::sInstance;
    switch (name[0]) {
    case 'v':
        switch (off) {
        case 0x364: return put(env(i).ambient[3], v);
        case 0x576: return put(env(i).m576, v);
        case 0x57C: return put(env(i).m57C, v);
        case 0x578: return put(env(i).m578, v);
        case 0x581: return put(env(i).kind, v);
        case 0x584: return put(env(i).m584, v);
        case 0x5D8: return put(static_cast<SwitchSceneEnv&>(env(i)).capacity, v);
        }
        break;
    case 'l':
        switch (off) {
        case 0x7C: return put(lights().items7CNum, v);
        case 0x90: return put(lights().m90, v);
        case 0xF78: return put(lights().mF78, v);
        case 0xFA9: return put(lights().mFA9, v);
        case 0xFAA: return put(lights().mFAA, v);
        }
        break;
    case 'e':
        if (off == 4)
            return put(entry(i).m04, v);
        break;
    case 'i': return put(lights().items7C[i]->list.flags, v);
    case 'd': return pokePlaces(*entry(i).m20, off, v);
    case 'p': return pokePlaces(*entry(i).m24, off, v);
    case 'a':
        if (off >= 0x7B64 && off < 0x7B78)   // the levels' colors
            return put(a.colors.list(3)[(off - 0x7B64) / 4], v);
        switch (off) {
        case 0x1C: return put(a.poolCount, v);
        case 0x3D74: return put(a.switchCount, v);
        case 0x3D78: return put(a.switchCapacity, v);
        case 0x7AD8: return put(a.colors.counts[3], v);
        case 0x7CB4: return put(a.m7CB4, v);
        case 0x7CB8: return put(a.m7CB8, v);
        }
        break;
    case 'h':
        return put(off == 0x5C ? PostEffectHolder::sInstance->m5C : PostEffectHolder::sInstance->m5D, v);
    case 'n':
        if (off == 0x58)
            return put(Holder50450C::sInstance->entries.ptrNumMax, v);
        break;
    case 'g':
        switch (off) {
        case 0x08: return put(lights().lights[i]->m08, v);
        case 0x10: return put(lights().lights[i]->state.current, v);
        }
        break;
    }
    std::abort();
}

inline void gone(uint32_t what) {
    static LightCtrl* none = nullptr;
    Holder50450C* const n = Holder50450C::sInstance;
    switch (what) {
    case 0: Object70BB18::sInstance = nullptr; return;
    case 1: Holder50450C::sInstance = nullptr; return;
    case 2: PostEffectHolder::sInstance = nullptr; return;
    case 3: PostEffectHolder::sInstance->heap = nullptr; return;
    case 4: lights().heaps[1 - lights().mF94] = nullptr; return;
    case 5: AssetSingleton::sInstance->environments[1] = nullptr; return;
    case 6: lights().m9C = nullptr; return;
    case 7: albw::EngineSingleton::sInstance = nullptr; return;
    case 8: n->entries.freeHead = nullptr; return;
    case 9: albw::ResourceRoot::sInstance = nullptr; return;
    case 0xA: n->entries.ptrs[0] = nullptr; return;
    case 0xB: static_cast<Entry50450C*>(n->entries.ptrs[0])->resource = nullptr; return;
    case 0xC: lights().lights[0] = none; return;
    case 0xD: albw::ResourceRoot::sInstance->anyDevice->permission = 0; return;
    case 0xE: lights().m98[0] = nullptr; return;
    case 0xF: lights().items7CFree = nullptr; return;
    case 0x10: AssetSingleton::sInstance = nullptr; return;
    }
    std::abort();
}

// startup_place_light.py's _rooms().
inline std::string rooms() {
    const AssetSingleton& a = *AssetSingleton::sInstance;
    const albw::Object0070C8E0* const map = albw::Object0070C8E0::sInstance;
    std::string out;
    if (map && map->stage)
        for (int32_t i = 0; i < map->stage->roomCount; ++i)
            add(out, hx(uint8_t(map->stage->rooms[i].m3FC)));
    else
        out = "-";
    out += ";";
    for (int32_t i = 0; i < a.m7CB8; ++i)
        out += bytesText({uint8_t(a.m7CC4[i]), uint8_t(uint16_t(a.m7CC4[i]) >> 8)});
    const Object70BB18* const g = Object70BB18::sInstance;
    out += g ? ";" + hx(g->mF78) + "," + hx(g->mFA5) : std::string(";-");
    return out + (RenderSingleton::sInstance ? ";" + hx(RenderSingleton::sInstance->m2C18[7]) : std::string(";-"));
}

template <class X>
bool op(const std::string& op, const std::vector<std::string>& text, X x, std::string& answer) {
    if (op.compare(0, 2, "rj") != 0)
        return false;
    AssetSingleton& a = *AssetSingleton::sInstance;
    static std::string name;
    if (op == "rjmap") {
        gSeen.clear();
        gUsed.clear();
        gMap = std::make_unique<albw::Object0070C8E0>();
        albw::Object0070C8E0::sInstance = gMap.get();
        sead::ScopedCurrentHeapSetter current(renderHeap());
        gMap->readMapdata();
        for (uint32_t b : {0u, 0x10u, 0x20u})
            for (uint32_t i = b ? 0 : 1; i < (b ? 10u : 3u); ++i) {
                SceneEnv& e = env(b + i);
                e.SceneEnv::reset();
                e.kind = 0;
                e.kindSet = true;
            }
        line();
    } else if (op == "rjnomap") {
        if (x(0))
            gMap->kinds[0].rows = nullptr;
        else
            albw::Object0070C8E0::sInstance = nullptr;
    } else if (op == "rjon") {
        // nothing here: ours are 0 already
    } else if (op == "rjp") {
        poke(text[0], x(1), x(3));
    } else if (op == "rjitem") {
        Object70BB18& g = lights();
        Object70BB18Item* item = nullptr;
        if (text[0] != "null") {
            item = g.items7CFree;
            g.items7CFree = item->m00;
            item = new (item) Object70BB18Item;
            item->list.flags = 3;
            if (x(0) != 0xFF)
                g.colors284[x(0)].m00 = &item->list;
        }
        g.items7C[g.items7CNum++] = item;
    } else if (op == "rjnums") {
        auto& e = static_cast<SwitchSceneEnv&>(env(x(0)));
        e.count = int32_t(text.size() - 1);
        for (size_t i = 1; i < text.size(); ++i)
            e.numbers[i - 1] = int16_t(x(i));
    } else if (op == "rjtext") {
        SceneEnv& e = env(x(0));
        const uint32_t k = x(1);
        (k == 0   ? e.name
         : k < 4  ? e.characters[k - 1]
         : k < 7  ? e.backgrounds[k - 4]
         : k < 9  ? e.fogs[k - 7]
                  : static_cast<NamedSceneEnv&>(e).envName)
            .copy(sead::SafeString(text.size() > 2 ? text[2].c_str() : ""), -1);
    } else if (op == "rjfile") {
        gFile.clear();
        for (size_t i = 0; i < text[0].size(); i += 2)
            gFile.push_back(uint8_t(std::stoul(text[0].substr(i, 2), nullptr, 16)));
        a.sceneEnv->data = gFile.data();
        a.sceneEnv->dataSize = uint32_t(gFile.size());
    } else if (op == "rjuse") {
        a.inUse[x(0)] = x(1) == 0xFF ? nullptr : &env(x(1));
    } else if (op == "rjheld") {
        for (size_t i = 0; i < 3; ++i)
            area_ops::world().player.m694[i].m05 = int8_t(x(i));
    } else if (op == "rjroom") {
        area_ops::world().room.room.number = int32_t(x(0));
    } else if (op == "rjheap") {
        sead::Heap* const heap = lights().heaps[lights().mF94];
        const uint32_t room = heap->getMaxAllocatableSize(4);
        sead::allocFromHeap(room - x(0), heap, 4, room - x(0));
    } else if (op == "rjblocks") {
        Object70BB18Entry& e = entry(x(0));
        e.m20 = static_cast<albw::Object006E757C*>(sead::allocFromHeap(0x158, renderHeap(), 4, sizeof(albw::Object006E757C)));
        e.m24 = static_cast<albw::Object006E62DC*>(sead::allocFromHeap(0xA4, renderHeap(), 4, sizeof(albw::Object006E62DC)));
    } else if (op == "rjshown") {
        lights().mF74 = x(0) == 0xFF ? nullptr : &entry(x(0));
    } else if (op == "rjdemo") {
        alignas(albw::Demo) static unsigned char demo[sizeof(albw::Demo)];   // only whether there is one is asked
        albw::Demo::sInstance = x(0) ? reinterpret_cast<albw::Demo*>(demo) : nullptr;
    } else if (op == "rjlink") {
        static albw::Object0070FB60 link;
        static objtest::MadeMachine part;
        part.renew().mBC[4] = uint8_t(x(1));
        link.m14 = x(0) == 2 ? &part.get() : nullptr;
        albw::Object0070FB60::sInstance = x(0) ? &link : nullptr;
    } else if (op == "rjfull") {
        sead::Heap* const heap = albw::ResourceRoot::sInstance->currentHeap;
        const uint32_t room = heap->getMaxAllocatableSize(4);
        sead::allocFromHeap(room - x(0), heap, 4, room - x(0));
    } else if (op == "rjrow") {
        static std::deque<std::string> texts;   // the rows keep pointing at them
        texts.push_back(text.size() > 2 ? text[2] : "");
        const_cast<albw::MapRow*>(gMap->row(int32_t(x(0)), int32_t(x(1))))->name = sead::SafeString(texts.back().c_str());
    } else if (op == "rjrooms") {
        albw::StageObject& stage = *albw::Object0070C8E0::sInstance->stage;
        stage.roomCount = int32_t(text.size());
        for (size_t i = 0; i < text.size(); ++i) {
            stage.rooms[i].entry.unique = int16_t(uint16_t(x(i)));
            stage.rooms[i].m3FC = -1;
        }
    } else if (op == "rjfar") {
        RenderSingleton::sInstance->m2C18[7] = uint8_t(x(0));
    } else if (op == "rjgone") {
        gone(x(0));
    } else {
        sead::ScopedCurrentHeapSetter current(renderHeap());
        albw::Room room;
        if (op == "rjkind" || op == "rjstage") {
            room.kind = int8_t(x(0));
            room.number = int32_t(x(1));
        }
        std::string got;
        if (op == "rjset") {
            AssetSingleton::setUpLights();
        } else if (op == "rjkind") {
            a.prepareKind(room);
        } else if (op == "rjstage") {
            a.prepareStage(room);
        } else if (op == "rjleave") {
            if (x(0) == 2)
                a.dropKind();
            else
                a.dropStage(int32_t(x(0)));
        } else if (op == "rjarea") {
            got = hx(Object70BB18::addArea(Object70BB18::sInstance, int32_t(x(0))));
        } else if (op == "rjfog") {
            if (text[0] == "-") {
                Holder50450C::clear(Holder50450C::sInstance);
            } else {
                name = text[1];
                if (name == "=") {
                    const auto* const first = static_cast<const Entry50450C*>(Holder50450C::sInstance->entries.ptrs[0]);
                    got = hx(Holder50450C::useFog(Holder50450C::sInstance, x(0), sead::SafeString(first->resource->name.cstr())));
                    answer = got + line();
                    return true;
                }
                got = hx(Holder50450C::useFog(Holder50450C::sInstance, x(0), sead::SafeString(name.c_str())));
            }
        } else if (op == "rjgo") {
            AssetSingleton::enterRoom(AssetSingleton::sInstance, int16_t(uint16_t(x(0))), int32_t(x(1)));
            got = rooms();
        } else if (op == "rjplaces") {
            a.giveRoomAreas();
            got = rooms();
        } else if (op == "rjstart") {
            a.m7CB0 = int16_t(uint16_t(x(0)));
            a.startAreas();
            a.changeArea(0);
            got = rooms();
        } else if (op == "rjturn") {
            Object70BB18::enterRoom(Object70BB18::sInstance, int32_t(x(0)), int32_t(x(1)));
            got = rooms();
        } else if (op == "rjdull") {
            using namespace albw::display;
            BchResource* const file = Object70BB18::loadLightSet(sead::SafeString(text[1].c_str()));
            const H3dResource& h = *file->h3d;
            const uint8_t* const count = bchBytes(h, {kBchContents, 0x40}, 2, 0);
            for (uint32_t i = 0; i < uint32_t(count[0] | count[1] << 8); ++i) {
                BchRef light = bchTarget(h, bchEntryAt(h, 0x3C, i, 0), 0).ref;
                light.offset += 0x28;
                const_cast<uint8_t*>(bchBytes(h, light, 1, 0))[0] &= uint8_t(~8);
            }
            entry(x(0)).giveDarkness(file, lights().heaps[lights().mF94]);
        } else if (op == "rjload") {
            name = text[0];
            got = Object70BB18::loadLightSet(sead::SafeString(name.c_str())) ? "1" : "0";
        } else if (op == "rjdev") {
            albw::ResourceRoot& root = *albw::ResourceRoot::sInstance;
            const sead::FileDevice* const d = root.deviceWith(sead::SafeString(text[1].c_str()), int32_t(x(0)));
            got = !d ? "n" : d == root.anyDevice ? "a" : "";
            for (uint32_t i = 0; i < 7 && got.empty(); ++i)
                if (root.records[i] && root.records[i]->device == d)
                    got = "r" + hx(i);
        } else if (op == "rjgive") {
            const float color[4] = {toFloat(x(2)), toFloat(x(3)), toFloat(x(4)), toFloat(x(5))};
            entry(x(0)).giveSet(x(1), lights().mF6C, color);
        } else if (op == "rjenv") {
            const SwitchSceneEnv* const like = x(1) == 0xFF ? nullptr : static_cast<const SwitchSceneEnv*>(&env(x(1)));
            const SwitchSceneEnv* const e = a.areaEnvironment(sead::SafeString(env(x(0)).name.cstr()), like);
            for (uint32_t i = 0; i < 10; ++i)
                if (e == &a.pool[int(i)])
                    got = hx(i);
        } else if (op == "rjsets") {
            a.giveAreaSets(int32_t(x(0)));
        } else if (op == "rjnear" || op == "rjlight") {
            static const float color[4] = {0.25f, 0.5f, 0.75f, 1.0f};
            Object70BB18& g = lights();
            if (op == "rjlight") {
                LightList* const list = x(2) >= 0x10 ? &g.items7C[x(2) - 0x10]->list : x(2) ? g.mF70 : g.mF6C;
                entry(x(0)).giveLights(x(1), list, color, g.heaps[g.mF94]);
            } else {
                name = text[2];
                const char* const at = name == "=" ? g.items7C[0]->list.resource->name.cstr() : name.c_str();
                got = hx(Object70BB18::giveAreaLights(Object70BB18::sInstance, x(0), int32_t(x(1)), sead::SafeString(at), color));
            }
        } else if (op == "rjstep") {
            for (uint32_t i = 0; i < x(1); ++i)
                entry(x(0)).step();
        } else if (op == "rjdark") {
            albw::Object006E757C* const dark = entry(x(0)).m20;
            if (text.size() > 1)
                Object70BB18::sInstance = nullptr;
            dark->beforeStep();
        } else if (op == "rjread") {
            entry(x(0)).m20->readFollow();
        } else if (op == "rjhas") {
            got = hx(albw::Object0070FB60::hasItem(albw::Object0070FB60::sInstance, x(0)));
        } else if (op == "rjfade") {
            LightCtrl::fadeOut(lights().lights[x(0)]);
        } else {
            std::abort();
        }
        answer = got + line();
        return true;
    }
    return true;
}

}  // namespace place_ops
}  // namespace objtest

#endif
