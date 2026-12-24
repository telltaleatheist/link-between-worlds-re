// Our side of startup_render.py's operations (the render task's prepare and what it makes), run from startup_cli.cpp.
#include "render_ops.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <memory>
#include <sstream>
#include <vector>

#include "game/sead/str_tree_map.h"
#include "game/sdk/gx_command_call.h"
#include "game/app/app_framework.h"
#include "game/app/engine_singleton.h"
#include "game/common/byaml_iter.h"
#include "game/actor/actor_profile.h"
#include "game/common/game_tables.h"
#include "asset_image.h"
#include "game/graphics/asset_singleton.h"
#include "game/graphics/display.h"
#include "game/graphics/gx_allocator.h"
#include "game/graphics/holder_2330f8.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/system_settings.h"
#include "game/graphics/viewport.h"
#include "game/input/pause_menu.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/light_buffers.h"
#include "light_image.h"
#include "layout_image.h"
#include "game_ui_image.h"
#include "game/common/object_0070b800.h"
#include "layout_build_image.h"
#include "game/layout/app_text_searcher.h"
#include "game/layout/layout.h"
#include "game/common/object_0070b898.h"
#include "game/graphics/font_holder.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/sead/exp_heap.h"
#include "game/sead/frame_heap.h"
#include "game/sead/framework.h"
#include "game/sead/method_tree.h"
#include "game/sead/task_mgr.h"
#include "game/sead/task_scene.h"
#include "e_ops.h"
#include "title_ops.h"
#include "touch_button_ops.h"
#include "calc_draw_ops.h"
#include "place_light_ops.h"
#include "calc_input_ops.h"
#include "effect_draw_ops.h"
#include "effect_entry_ops.h"
#include "effect_lit_ops.h"
#include "effect_start_ops.h"
#include "root_step_ops.h"
#include "calc_ops.h"
#include "fade_ops.h"
#include "layout_anim_ops.h"
#include "first_ops.h"
#include "window_ops.h"
#include "play_screen_ops.h"
#include "play_ui_ops.h"
#include "item_cell_ops.h"
#include "item_slot_ops.h"
#include "h_ops.h"
#include "render_image.h"
#include "tasks_image.h"
#include "told_ops.h"

namespace objtest {

namespace {

using namespace albw::display;

constexpr uint32_t kAt = 0x2006E000;   // arm_original.HEAP + 0x6E000: the made-up shader (startup_render.py's AT)
constexpr uint32_t kUniform3ds = kAt + 0x80;
constexpr uint32_t kTables3ds[2] = {kAt + 0x100, kAt + 0x800};
constexpr uint32_t kNamesAt = 0x200;

std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}
uint32_t addr(const void* p) { return p ? sead::Heap::address3ds(p) : 0; }

sead::Heap* gHeap = nullptr;                 // the heap 'rtask' made
sead::TaskRender* gTask = nullptr;
void* gMadeUp = nullptr;                     // the object 'rpset' or 'rtset' made
uint8_t* gMadeUpData = nullptr;              // and its file
uint32_t gMadeUpSize = 0;                    // its bytes
albw::FlowEntries* gFlowTree = nullptr;      // the tree 'rtree' made (kind 0)
albw::MessageTexts* gTextTree = nullptr;     // (kind 1)

// A tree's state as 'rtree' and 'rput' answer it: its count, most, free head and root (node numbers, -1 for none),
// then each node in use: its number, key, value, colour and children.
template <class Map, class Value>
std::string treeText(const Map& m, Value value) {
    auto at = [&](const typename Map::Node* n) { return n ? std::to_string(n - m.nodes) : std::string("-1"); };
    std::string out = std::to_string(m.count) + "," + std::to_string(m.most) + "," + at(m.freeHead) + "," + at(m.root);
    for (int32_t i = 0; i < m.most; ++i) {
        const typename Map::Node& n = m.nodes[i];
        out += ";" + std::to_string(i) + ":";
        if (!n.live) {
            out += "free>" + at(n.nextFree);
            continue;
        }
        out += std::string(n.keyBuffer) + ":" + hex(value(n.value)) + ":" + std::to_string(n.red) + ":" + at(n.left) +
               ":" + at(n.right);
    }
    return out;
}
albw::display::LightBuffers* gLights = nullptr;   // what 'rlbuf' made, and its block
uint8_t* gLightBlock = nullptr;
std::vector<uint8_t> gTables[2];
BchShaderObject gObject;   // the made-up shader: its vertex shader's table and its geometry shader's ('rsym')
BchShaderSetUp gUniform;   // the record holding it

std::string print(BlockImage& image) {
    std::ostringstream out;
    image.print(out);
    return out.str();
}

uint32_t nameAt(const char* name) {
    for (int i = 0; i < 2; ++i) {
        const uint8_t* base = gTables[i].data();
        if (!gTables[i].empty() && reinterpret_cast<const uint8_t*>(name) >= base &&
            reinterpret_cast<const uint8_t*>(name) < base + gTables[i].size())
            return kTables3ds[i] + uint32_t(reinterpret_cast<const uint8_t*>(name) - base);
    }
    return 0;
}

std::vector<std::string>* gCalls = nullptr;
nw::lyt::GameTextBox* gBox = nullptr;   // the first game box (by address) of the last layout 'rlay' built

// Font `f`'s file: the offset of its first texture sheet's data (no layout reads it; made-up tables go there).
uint32_t sheetOffset(const nw::font::ResFont& f) {
    const uint8_t* file = f.file.bytes;
    auto le16 = [&](uint32_t o) { return uint32_t(file[o] | file[o + 1] << 8); };
    auto le32 = [&](uint32_t o) { return le16(o) | le16(o + 2) << 16; };
    uint32_t block = le16(6);
    for (uint32_t k = 0, count = le16(0x10); k < count; ++k, block += le32(block + 4))
        if (le32(block) == 0x504C4754)   // "TGLP"
            return le32(block + 0x1C);
    return 0;
}

std::vector<uint8_t> unhex(const std::string& w) {
    std::vector<uint8_t> out;
    for (size_t i = 0; i + 1 < w.size(); i += 2)
        out.push_back(uint8_t(std::stoul(w.substr(i, 2), nullptr, 16)));
    return out;
}

// "<a>.<b>...": the numbers, in hex.
std::vector<uint32_t> dotted(const std::string& w) {
    std::vector<uint32_t> out;
    std::istringstream in(w);
    for (std::string x; std::getline(in, x, '.');)
        out.push_back(uint32_t(std::stoul(x, nullptr, 16)));
    return out;
}

float fromBits(uint32_t v) {
    float f;
    std::memcpy(&f, &v, 4);
    return f;
}
std::string bitsOf(float f) {
    uint32_t v;
    std::memcpy(&v, &f, 4);
    return hex(v);
}

// nn::cfg's stereo camera read answered as 'rcfg' sets: the bytes (f + i), logged with startup_render.py's tag.
class StereoSettings final : public albw::SystemSettings {
public:
    uint32_t first = 0;
    uint8_t region() override { return 0; }
    uint8_t language() override { return 0; }
    uint8_t country() override { return 0; }
    void simpleAddress(uint8_t*) override {}
    bool eulaAgreed() override { return false; }
    bool restrictionBit5() override { return false; }
    void userName(uint8_t*) override {}
    void stereoCamera(uint8_t* out) override {
        gCalls->push_back("cs:");
        for (uint32_t i = 0; i < kStereoCameraSize; ++i)
            out[i] = uint8_t(first + i);
    }
};
StereoSettings gStereo;

void tailLogged(RenderSingleton* s) { gCalls->push_back("T" + hex(addr(s))); }

// 'rlay''s last layout, 'rldraw''s command room.
nw::lyt::Layout* gBuiltLayout = nullptr;
constexpr uint32_t kDrawCommands = 0x8000;
constexpr uint32_t kAloneCommands = 0x1000;   // 'rldrawer''s
constexpr uint32_t kTextCommands = 0x4000;   // the same for 'rtdraw'

// The maps' kinds cleared in the materials whose coordinates are still to be made, on both sides: the constructor does
// not write them, and the draw makes them again. The same for the GPU's format in a map with no texture (0x00404CF0 writes
// it for a texture's formats only): the draw sends it as it is (0x004019A8).
void clearKinds(nw::lyt::Layout& layout) {
    std::vector<nw::lyt::Pane*> todo{layout.rootPane};
    while (!todo.empty()) {
        nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        if (p->vtable3ds() == 0x006F00EC || dynamic_cast<nw::lyt::Window*>(p))
            for (uint32_t i = 0; i < p->getMaterialNum(); ++i)
                if (nw::lyt::Material* const m = p->getMaterial(i)) {
                    if (!(m->m9E & 4))
                        m->textureKinds = 0;
                    for (uint32_t k = 0; m->mem && k < m->cap.texMap(); ++k) {
                        uint8_t* const map = m->mem + nw::lyt::texmap::kSize * k;
                        if (map[9] >= 20 || (map[9] >= 12 && map[9] < 18))
                            std::memset(map + 0x1C, 0, 4);
                    }
                }
        for (nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
}

void changeMaterials(nw::lyt::Layout& layout, uint32_t change) {
    std::vector<nw::lyt::Pane*> todo{layout.rootPane};
    while (!todo.empty()) {
        nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        if (auto* const picture = dynamic_cast<nw::lyt::Picture*>(p)) {
            nw::lyt::Material* const m = picture->material;
            if (change == 1) {
                picture->material = nullptr;
            } else if (change == 0xB) {
                m->texProjected = 1;
                for (uint32_t i = 0; i < m->used.texCoordGen(); ++i)
                    m->mem[m->cap.texCoordGenAt() + 8 * i + 1] = 3;
            } else if (change <= 3 && m->used.texMap() > change - 2) {
                m->mem[0x20 * (change - 2) + 9] = 1;
            }
        }
        if (auto* const window = dynamic_cast<nw::lyt::Window*>(p)) {
            for (uint32_t i = change == 6; (change == 4 || change == 6) && i < window->frameNum; ++i)
                window->frames[i].material = nullptr;
            if (change == 5)
                window->contentMaterial = nullptr;
        }
        if (auto* const part = dynamic_cast<nw::lyt::GameParts*>(p)) {
            part->drawnByFirst = change == 7 || change == 9 ? 1 : part->drawnByFirst;
            part->drawsForOthers = change == 8 || change == 10 ? 1 : part->drawsForOthers;
        }
        for (nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
}

void giveMatrices(nw::lyt::Layout& layout, const float* matrix) {
    std::vector<nw::lyt::Pane*> todo{layout.rootPane};
    while (!todo.empty()) {
        nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        if (p->flags & 0x20)
            p->userMtx = matrix;
        for (nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
}

// What a draw makes in a material: the texture rows, whose they are and the maps' kinds.
void materialState(std::string& out, const nw::lyt::Material& m) {
    out += ";m" + hex(m.m9E) + "," + hex(m.textureKinds);
    if (!(m.m9E & 4))
        return;
    out += "," + hex(m.texRowCount) + "," + hex(m.texRowBits) + "," + hex(m.texProjected);
    for (uint32_t i = 0; i < m.used.texCoordGen(); ++i)
        out += "," + hex(m.texRow[i]);
    for (uint32_t r = 0; r < m.texRowCount; ++r)
        for (float v : m.texRows[r])
            out += "," + hex(albw_f32_bits(v));
}

// The drawer's rows and colors cleared before a draw, on both sides: nothing writes them when it is made.
void clearRows(albw::FontDrawer& d) {
    std::memset(d.vertices, 0, sizeof d.vertices);
    std::memset(d.uniforms, 0, sizeof d.uniforms);
    std::memset(d.m62C, 0, sizeof d.m62C);
}

// What a draw leaves in the panes, the draw info and the drawer: each pane's flags, alpha and matrix in the tree's
// order (a part's layout's root is under its part), the draw info's projection and pointers, the drawer's words.
std::string drawingState(const albw::Object70B800& ui, const nw::lyt::Layout& layout) {
    std::string out;
    auto f = [&](float v) { out += "," + hex(albw_f32_bits(v)); };
    std::vector<const nw::lyt::Pane*> todo{layout.rootPane};
    while (!todo.empty()) {
        const nw::lyt::Pane* const p = todo.back();
        todo.pop_back();
        out += ";p" + hex(p->flags) + "," + hex(p->globalAlpha);
        for (float v : p->mtx)
            f(v);
        if (p->vtable3ds() == 0x006F00EC && p->getMaterialNum())
            materialState(out, *p->getMaterial(0));
        if (auto* const window = dynamic_cast<const nw::lyt::Window*>(p))
            for (uint32_t i = 0; i < window->getMaterialNum(); ++i)
                if (const nw::lyt::Material* const m = window->getMaterial(i))
                    materialState(out, *m);
        if (const auto* const part = dynamic_cast<const nw::lyt::GameParts*>(p); part && (part->drawnByFirst || part->drawsForOthers)) {
            out += ";b" + hex(part->shown.num) + ":";
            for (uint32_t i = 0; i < part->shown.num; ++i)
                out += hex(part->shown.bytes[i]);
            if (const albw::PartsBatch* const batch = part->batch; batch && part->drawsForOthers) {
                out += "," + hex(uint32_t(batch->drawnNum));
                for (int32_t i = 0; i < batch->drawnNum; ++i)
                    for (float v : batch->drawn[i].away)
                        f(v);
            }
        }
        if (const auto* t = dynamic_cast<const nw::lyt::TextBox*>(p)) {
            out += ";t" + hex(t->bits);
            if (const nw::font::DispStringBuffer* const b = t->dispBuffer) {
                out += "," + hex(b->charCount) + "," + hex(b->drawn) + "," + hex(b->m07);
                if (b->drawn) {
                    out += "," + hex(b->commandCount) + "," + hex(b->colors[0]) + "," + hex(b->colors[1]);
                    for (uint32_t i = 0; i < b->commandCount; ++i)
                        out += "," + hex(b->commands[i]);
                }
            }
        }
        for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
            todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
    }
    return out + drawerState(ui);
}

// 'rtitle wdraw r' (file_way_ops.h): the list with what is under it, the layouts' matrices made first or as they are.
std::string wayDrawn(albw::FileSelectList& n, bool matrices) {
    constexpr uint32_t kListCommands = 0x40000;
    albw::Object70B800& ui = *albw::Object70B800::sInstance;
    sead::ScopedCurrentHeapSetter current(gHeap);
    auto* const buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(kListCommands, kListCommands));
    std::memset(buffer, 0, kListCommands);
    clearRows(ui.drawers20);
    for (albw::UiNode* const node : {static_cast<albw::UiNode*>(&n), static_cast<albw::UiNode*>(n.files[0]), static_cast<albw::UiNode*>(n.files[1]),
                                     static_cast<albw::UiNode*>(n.files[2])}) {
        nw::lyt::GameLayout* const layout = static_cast<albw::UiNode232540*>(node)->m1C->layout;
        clearKinds(*layout);
        if (matrices)
            layout->calculateMtx(ui.matrices, true);
    }
    std::memcpy(ui.matrices.m04, ui.m169C[2][0], sizeof ui.matrices.m04);   // 0x001150B0
    albw::gUiCommands = ui.drawers20.begin(buffer, ui.matrices, 0);
    n.draw(ui.drawers20, ui.matrices);
    const uint32_t bytes = uint32_t(ui.drawers20.end(albw::gUiCommands, ui.matrices, 0) - buffer) * 4;
    albw::gUiCommands = nullptr;
    const std::string out = ";" + hex(bytes) + "," + hex(title_ops::crc(buffer, bytes));
    sead::freeBlock(buffer);
    return out;
}
[[maybe_unused]] const bool kWayDrawn = (title_ops::gWayDrawn = wayDrawn, true);

}  // namespace

// The draw info's and the first drawer's part of drawingState.
std::string drawerState(const albw::Object70B800& ui) {
    std::string out;
    auto f = [&](float v) { out += "," + hex(albw_f32_bits(v)); };
    out += ";i" + hex(ui.matrices.mB0 ? 1 : 0) + "," + hex(ui.matrices.mC0 ? 1 : 0);
    for (float v : ui.matrices.m04)
        f(v);
    for (float v : ui.matrices.m74)
        f(v);
    out += "," + hex(ui.matrices.mBA);
    const albw::UiTextDrawer& d = ui.drawers20;
    out += ";d";
    for (uint8_t b : {d.vertexCount(), d.colorRow, d.colorRowFlushed, d.texRow, d.texRowFlushed, d.m35, d.deltas[0], d.deltas[1], d.deltas[2], d.deltas[3],
                      d.m628, d.m629, d.m62A, d.m62B})
        out += hex(b) + ".";
    for (float v : d.m38)
        f(v);
    for (float v : d.m78)
        f(v);
    for (uint32_t v : {d.calls.first ? 1u : 0u, d.m61C[0], d.m61C[1], d.m61C[2]})
        out += "," + hex(v);
    for (uint32_t v : d.m62C)
        out += "," + hex(v);
    for (uint32_t v : d.m634)
        out += "," + hex(v);
    for (float v : d.m5FC)
        f(v);
    for (const auto& row : d.vertices)
        for (float v : row)
            f(v);
    for (const auto& row : d.uniforms)
        for (float v : row)
            f(v);
    return out;
}

void clearDrawerRows(albw::Object70B800& ui) { clearRows(ui.drawers20); }

namespace {

void putLe(std::vector<uint8_t>& v, uint32_t at, uint32_t w) {
    for (int i = 0; i < 4; ++i)
        v[at + uint32_t(i)] = uint8_t(w >> (8 * i));
}

}  // namespace

namespace {

// The shadow shapes' two plane instances as their set-up leaves them ('rshw').
std::string shadowPlanes(const albw::display::ShadowShapes& s) {
    std::string out;
    for (const albw::display::ModelInstance* inst : {s.plane, s.plane2}) {
        out += ";" + hex(sead::Heap::address3dsOf(dynamic_cast<const void*>(inst))) + ":" + hex(inst->layer) + ":" +
               hex(inst->flags) + ":" + hex(inst->states->states[0].flags);
        for (int32_t i = 0; i < inst->meshes.ptrNum; ++i) {
            const auto* d = static_cast<const albw::display::MeshDraw*>(inst->meshes.ptrs[i]);
            out += "," + hex(d->keyHigh) + "/" + hex(d->layer) + "/" + hex(d->mesh07);
        }
    }
    return out;
}

// Each id of group g with model files, and its loaded files' addresses ('rgrp').
std::string groupLine(int32_t g) {
    const albw::GameTables& t = albw::gameTables();
    std::string line;
    for (uint32_t id = 0; id < albw::kActorIds; ++id) {
        const uint32_t n = t.actorModelCounts[id];
        if (!n || t.actorGroups[id] != g)
            continue;
        line += std::to_string(id) + ":";
        for (uint32_t k = 0; k < n; ++k)
            line += (k ? "," : "") + hex(addr(albw::actorProfile(id)->models[k]));
        line += ";";
    }
    return line;
}

bool gWiring = false;   // 'rpwire' is running the prepare

// What start-ups C to F made, each read as its own op reads a new one ('rcam', 'rshd', 'rgrp 0', 'rshw', 'rbuf',
// 'rmsg', 'rfont', 'rpause', 'r850'), and of the layout singleton its two words (startup_layout compares the rest); then
// what start-ups G-b and H made ('rgui 0 1', 'r70a', 'rfaders' and each fader as 'rfmk' reads it).
void wireBlocks(std::string& answer, std::string& blocks) {
    using albw::display::Holder2C3034;
    using albw::display::ShadowShapes;
    BlockImage image;
    if (Holder50450C::sInstance) {
        render_image::holder50450C(image, *Holder50450C::sInstance);
        if (const albw::Object70BB18* light = albw::Object70BB18::sInstance)   // its +0x10, the light buffers
            image.name(Holder50450C::sInstance->m10, sead::Heap::address3dsOf(light) + 0x10);
    }
    render_image::holder50450CWords(image);
    if (ShaderHolder::sInstance)
        render_image::shaderHolder(image, *ShaderHolder::sInstance);
    render_image::shaderHolderWords(image);
    render_image::cursors(image);
    // the group's files, once the shadow shapes after them are made
    answer += " " + (ShadowShapes::sInstance ? groupLine(0) : std::string("-")) + " ";
    if (ShadowShapes::sInstance) {
        render_image::shadowShapes(image, *ShadowShapes::sInstance);
        answer += shadowPlanes(*ShadowShapes::sInstance);
    }
    render_image::shadowShapesWords(image);
    if (Holder2C3034::sInstance)
        render_image::holder2C3034(image, *Holder2C3034::sInstance);
    render_image::holder2C3034Words(image);
    if (albw::MsgMgr::sInstance)
        render_image::msgMgr(image, *albw::MsgMgr::sInstance);
    render_image::msgMgrWords(image);
    blocks = print(image);
    blocks += " " + e_ops::wireBlocks();
    blocks += " " + h_ops::wireBlocks(answer);
}

}  // namespace

sead::Heap* renderHeap() { return gHeap; }
sead::TaskBase* renderTask() { return gTask; }

bool renderOp(const std::string& text, sead::GameFrameworkCtr* fw, std::vector<std::string>& calls, std::string& answer,
              std::string& blocks, std::vector<const sead::Heap*>& heaps) {
    gCalls = &calls;
    h_ops::gPauseLog.calls = &calls;
    std::stringstream in(text);
    std::string op;
    in >> op;
    if (op.size() < 2 || (op[0] != 'r' && op[0] != 'f'))
        return false;
    static const char* const kOps[] = {"rtask", "rprep", "rpwire", "rinst", "r70a", "rfaders", "rfmk", "rscene", "rsenter", "rfexec", "rfirst", "rbefore", "rent", "rfs", "rts", "rmtat", "rtpar", "rt61", "rroot", "rosel", "ros", "ropar", "ropd", "ro61", "rmk", "rvp", "rslot", "rmt", "rpos", "rtgt", "rvram",
                                       "rcur", "rhold", "rreset", "rtab", "rsym", "runi", "rfind", "rfill", "rgx",
                                       "rsing", "rcfg", "rm1c", "rcull", "rsleep", "rpskip", "rroots", "rasset", "rdata", "renv", "rsw", "rclr", "rfset", "rdef", "rlight", "rlcut", "rlbuf", "rlent", "rltab", "rcam", "rshd", "rnames", "rgrp", "rload", "rshw",
                                       "rlword", "rlbyte", "rlname", "rlredo", "rlstate", "rlblend",
                                       "rlyo", "rlyt", "rarc", "rshb", "rlytn", "rtex", "rtmax", "rtlong", "rcmp", "rmpage", "rsapp", "rltold", "rltoldlists", "rltoldfiles", "rltoldfrom", "rltolddone", "rltoldagain", "rltoldstate", "rltoldfreed", "rtred", "rattach", "rregf", "rcre", "rlay", "rfmsg", "rntext", "rlabel", "ruinfo", "rfit", "rreuse", "rdefer", "rcolor", "rring", "rkern", "rtabl", "rwrite", "rfarc", "rldraw", "rldrawg", "rldrawer", "rtdraw", "rtbox", "rtmat", "rpad", "rplace", "rldframe", "rlwmat", "rpat", "rfree",
                                       "rbot", "rvpf", "rvp0", "rstart", "rsclr", "rdpj",
                                       "rcw", "rcb", "rcs", "rcf", "rcdev", "rcup", "rcov", "rcset", "rcent", "rcnt", "rcnone", "rcgo",
                                       "rcon", "rcall", "rcp", "rcshow", "rcinst", "rcslot", "rclist", "rcrow", "rcscene", "rcf74", "rcsc", "rclink",
                                       "fgfill", "fgrand", "fgset", "fgdraw", "fgat", "fgfade", "fgend", "fgahead", "fgpoke", "fgpokes", "fgfile", "fgcount", "fgshape", "fgnofile", "fgfree", "fgtries", "fgcursors", "fgbusy", "fgheap", "fgfull", "fgemit", "fgshapes", "fgpart", "fgmake", "fgguard", "fgroom", "fgwas", "fjread", "fjplace", "fjlink", "fjstart", "fjstep", "fjone", "fjcolor", "fjput", "fjcall", "fjvalue", "fjgroup", "fjword", "fjat", "fjval", "fjentry", "fjdeaf", "fjunmade", "fjdraw", "flreal", "flword", "flset", "flemit", "flpart", "flcolor", "flalive", "fllit", "flagain", "flring", "flstep", "flview", "flglobal", "fldark", "flnumber", "flnone", "fxon", "fxset", "fxlink", "fxemit", "fxcount", "fxends", "fxspent", "fxstencil", "fxlack", "fxstate", "fxdraw", "fxunlink", "fxcall", "fxkill", "fxpool", "fxfill",
                                       "fxeye", "fxfog", "fxuse", "fxfrom", "fxhold", "fxnone", "fxplay", "fxview", "fxwrap",
                                       "rkion", "rkinode", "rkiin", "rkicur", "rkipad", "rkistate", "rkistep", "rkicalc", "rkifollow", "rkimove", "rkiset", "rkiwrap", "rksh", "rkscol", "rkv", "rkvm", "rkeset", "rkerec", "rkecap", "rkeuse", "rkestep", "rkeclear", "rkl", "rkdraw", "rkvn", "rkcalc", "rkgive", "rkseen", "rkwork",
                                       "rcmode", "rcfil", "rcplay", "rcentry", "rcfogof", "rcfog", "rcfogs", "rcblank", "rcheight", "rcpin", "rcstep", "rcgone", "rcwire", "rcents", "rcnull", "rcnum", "rchand",
                                       "rjmap", "rjnomap", "rjon", "rjp", "rjitem", "rjnums", "rjtext", "rjfile", "rjshown", "rjdemo", "rjlink", "rjgone", "rjfull", "rjrow", "rjload", "rjset", "rjkind", "rjstage", "rjleave", "rjarea", "rjfog", "rjdev", "rjgive", "rjenv", "rjfade", "rjuse", "rjheld", "rjroom", "rjheap", "rjdull", "rjsets", "rjnear", "rjlight", "rjstep", "rjdark", "rjread", "rjhas", "rjrooms", "rjfar", "rjgo", "rjplaces", "rjstart", "rjturn",
                                       "rkput", "rknull", "rkrace", "rkstep", "rkmove", "rkrend",
                                       "rqfill", "rqp", "rqview", "rqinst", "rqrow", "rqlog", "rqlut", "rqlist", "rqset", "rqent", "rqef", "rqpts", "rqmap", "rqenv", "rqgone", "rqc", "rqstep", "rqstart", "rqgive", "rqhold", "rqh", "rqent1", "rqlg", "rqig", "rqmove", "rqmix", "rqarea",
                                       "rynew", "rymake", "ryanim", "ryp", "ryf74", "ryuse", "rytext", "ryread", "ryactors", "ryactor", "rypair", "rylink", "ryhis", "ryslot", "ryeye", "ryroom", "ryfil", "rygone", "ryfull", "rycall", "ryshow", "ryplay", "ryseen", "rqrows", "rqone", "rqends", "rqlo", "rqseen",
                                       "rtop", "rfont", "rpause", "r850", "r898", "rpage", "rshow", "rff", "rgui", "rlhold", "rtypes",
                                       "rbuf", "rmsg", "rpset", "rtset", "rproj", "rcol", "rflow", "rtxt", "rtree", "rput", "ranim", "rtb", "ritem", "ritsl",
                                       "fk", "fs", "fo", "ff", "f60", "fc", "fr", "fb", "fst", "fdrop", "fhand", "fslot", "fempty", "fcl", "fpool", "fset", "ftake", "fsbusy", "fsnone", "fslist", "fsgo", "fg", "fsslot", "ficon", "fscap", "fnull", "frun", "fcall", "ftrees",
                                       "rzinit", "rzframe", "rzput", "rzslot", "rzexec", "rzto", "rzstate", "rznext", "rzask", "rzfrom", "rzsame", "rzone", "rzkind", "rzself", "rzeff", "rzfind", "rzown", "rzroot", "rzstreet", "rztext", "rzbox", "rzrel", "rzwin", "rzplace", "rzwex", "rzwto", "rzcap",
                                       "rzwslot", "rzwstep", "rzwhold", "rzwchild", "rzwtext", "rzwdraw", "rzwbase", "rzwinput", "rzwpart", "rzattach", "rzbye", "rzleft", "rzdrop", "rzcross", "rzboxgone", "rzother", "rzwgone", "rtitle",
                                       "rpl", "rown", "rwuse", "rwinit", "rwsee", "rwf", "rwmsg", "rwdo", "rwput", "rwname", "rwuser", "rwlang", "rwplay", "rwlink",
                                       "rwdone", "rwrec", "rwgive", "rwgone", "rwhide", "rwfile", "rwall"};
    bool known = false;
    for (const char* k : kOps)
        known = known || op == k;
    if (!known)
        return false;
    std::vector<std::string> words;
    for (std::string w; in >> w;)
        words.push_back(w);
    auto x = [&](size_t i) { return i < words.size() ? uint32_t(std::stoul(words[i], nullptr, 16)) : 0u; };
    sead::TaskMgr* tm = fw ? fw->taskMgr : nullptr;
    answer = "-";
    if (e_ops::op(op, words, gHeap, gTask, fw, answer, blocks))
        return true;
    if (calc_ops::op(op, words, x, gTask, answer))
        return true;
    if (draw_ops::op(op, words, x, answer))
        return true;
    if (place_ops::op(op, words, x, answer))
        return true;
    if (root_step_ops::op(op, words, x, gHeap, tm, calls, answer))
        return true;
    if (input_ops::op(op, words, x, answer))
        return true;
    if (effect_draw_ops::op(op, words, x, answer))
        return true;
    if (effect_start_ops::op(op, words, x, answer))
        return true;
    if (effect_entry_ops::op(op, words, x, answer))
        return true;
    if (effect_lit_ops::op(op, words, x, answer))
        return true;
    if (h_ops::op(op, words, x, gHeap, tm, gTask, answer, blocks))
        return true;
    if (anim_ops::op(op, words, gHeap, answer))
        return true;
    if (title_ops::op(op, words, x, gHeap, tm, answer, blocks))
        return true;
    if (touch_button_ops::op(op, words, gHeap, answer))
        return true;
    if (item_cell_ops::op(op, words, gHeap, answer))
        return true;
    if (item_slot_ops::op(op, words, gHeap, answer))
        return true;
    if (play_ui_ops::op(op, words, gHeap, tm, answer))
        return true;
    if (window_ops::op(op, words, gHeap, tm, answer))
        return true;
    if (op == "rpl" && words.at(0) == "layout") {   // the play screen's layout is what 'rldraw' draws next
        gBuiltLayout = play_screen_ops::gScreen->m1C->layout;
        answer = "-";
        return true;
    }
    if (!(op == "rpl" && words[0] == "each") && play_screen_ops::op(op, words, gHeap, tm, answer))
        return true;
    if (op[1] == 'z' && op != "rzwdraw") {
        first_ops::gStopState = tm;
        const bool done = first_ops::op(op, words, x, gHeap, tm, answer, blocks, heaps);
        first_ops::gStopState = nullptr;
        return done;
    }
    if (op[0] == 'f') {
        answer.clear();
        fade_ops::op(op, words, gHeap, tm, calls, answer);
        if (answer.empty())
            answer = "-";
        return true;
    }

    if (op == "rtask") {
        sead::Heap* heap = sead::ExpHeap::create(x(0), "TestHeap", tm->heaps[0], 1, false);
        answer = hex(heap ? heap->start : 0);
        if (heap) {
            gHeap = heap;
            sead::ScopedCurrentHeapSetter current(heap);
            sead::TaskBase::MakeArg make;
            make.heaps[0] = words.size() < 2 || x(1) ? heap : nullptr;
            sead::TaskFactoryArg arg{&make, tm, reinterpret_cast<const void*>(uintptr_t(0x1234))};
            gTask = static_cast<sead::TaskRender*>(sead::createTaskRender(&arg));
            answer += "," + hex(addr(gTask));
            BlockImage image;
            if (gTask)
                writeTask(image, *gTask);
            blocks = print(image);
        }
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "rfill") {
        const uint32_t room = gHeap->getMaxAllocatableSize(4);
        if (room > x(0))
            sead::allocFromHeap(room - x(0), gHeap, 4, room - x(0));
        answer = hex(gHeap->getMaxAllocatableSize(4));
        return true;
    }
    if (op == "rgx") {
        albw::GxAllocator::sInstance->fcramHeap = x(0) ? gHeap : nullptr;
        return true;
    }
    if (op == "rprep") {
        if (gTask)
            gTask->prepare();
        return true;
    }
    if (op == "rinst") {   // the task made TaskRender's instance (0x0014B1B0), as the root's callback does
        gTask->makeInstance();
        return true;
    }
    if (op == "rpwire") {   // the prepare; at a stop, wireStopLine answers for it (startup_cli.cpp's stop hook)
        gWiring = true;
        if (gTask)
            gTask->prepare();
        gWiring = false;
        wireBlocks(answer, blocks);
        heaps.push_back(tm->heaps[0]);
        return true;
    }
    if (op == "rdef") {   // the manager's default files (0x00505094), the task's heap current
        sead::ScopedCurrentHeapSetter current(gHeap);
        RenderMgr::loadDefaults(RenderMgr::sInstance);
        return true;
    }
    if (op == "rmk") {
        BlockImage image;
        const bool had = RenderMgr::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(RenderMgr::createInstance(nullptr)));
        }
        if (!had) {
            if (RenderMgr::sInstance)
                render_image::renderMgr(image, *RenderMgr::sInstance, *sead::ResourceMgr::sInstance);
            render_image::factories(image, *sead::ResourceMgr::sInstance, RenderMgr::sInstance);
        }
        render_image::instanceWords(image);
        blocks = print(image);
        return true;
    }
    if (op == "rvp") {
        RenderViewport* v = nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            void* block = sead::allocFromCurrentHeap(RenderViewport::k3dsSize, sizeof(RenderViewport));
            if (block) {
                const ScreenTarget* t = fw->screenTarget(int32_t(x(0)));
                RenderViewport::checkTarget(t);
                v = new (block) RenderViewport(*t, x(1) != 0);
            }
        }
        answer = hex(addr(v));
        BlockImage image;
        if (v) {
            render_image::viewport(image, *v);
            render_image::scratch(image, v->words);
            if (!v->commands && v->commandsVram && sead::HeapMgr::findContainHeap(v->commandsVram))
                image.at(v->commandsVram);   // VRAM was full: a block of main memory, nothing written in it
        }
        render_image::cursors(image);
        blocks = print(image);
        return true;
    }
    if (op == "rslot") {
        const ScreenTarget* t = fw->screenTarget(int32_t(x(0)));
        answer = !t ? "0" : t == fw->m11C ? "t" : t == fw->m120 ? "b" : "?";
        return true;
    }
    if (op == "rmt") {
        auto* trees = dynamic_cast<sead::MethodTreeMgr49A188*>(fw->methodTreeMgr);
        (x(0) ? trees->m391 : trees->m390) = uint8_t(x(1));
        return true;
    }
    if (op == "rpos") {
        gDevicePosture = uint8_t(x(0));
        return true;
    }
    if (op == "rtgt") {
        ScreenTarget* t = fw->m11C;
        float f[6];
        for (size_t i = 0; i < 6; ++i) {
            const uint32_t b = x(i);
            std::memcpy(&f[i], &b, 4);
        }
        t->m04 = f[0];
        t->m08 = f[1];
        for (int i = 0; i < 4; ++i)
            t->rect[i] = f[2 + i];
        return true;
    }
    if (op == "rvram") {
        uint32_t got;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            got = albw::GxAllocator::sInstance->allocateVram(x(0), x(1), x(2));
        }
        answer = hex(got);
        BlockImage image;
        if (got && sead::HeapMgr::findContainHeap(got))
            image.at(got);   // a block of main memory, nothing written in it
        render_image::cursors(image);
        blocks = print(image);
        return true;
    }
    if (op == "rcur") {
        albw::GxAllocator::sInstance->currentA->cursor = x(0);
        albw::GxAllocator::sInstance->currentB->cursor = x(1);
        return true;
    }
    if (op == "rhold") {
        BlockImage image;
        const bool had = Holder2330F8::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(Holder2330F8::createInstance(nullptr)));
        }
        if (Holder2330F8::sInstance && !had)
            render_image::holder(image, *Holder2330F8::sInstance, false);
        render_image::holderWords(image);
        blocks = print(image);
        return true;
    }
    if (op == "rcam") {   // the camera holder made (0x0050450C with no heap), the task's heap current
        BlockImage image;
        const bool had = Holder50450C::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(Holder50450C::createInstance(nullptr)));
        }
        if (Holder50450C::sInstance && !had)
            render_image::holder50450C(image, *Holder50450C::sInstance);
        render_image::holder50450CWords(image);
        blocks = print(image);
        return true;
    }
    if (op == "rnames") {   // the actors' names, groups and model files (game_tables.h, 0x005D0FF8's rows)
        const albw::GameTables& t = albw::gameTables();
        std::string line;
        for (uint32_t id = 0; id < 0x280; ++id) {
            line += std::to_string(id) + ":" + t.actorNames[id] + ":" + std::to_string(int(t.actorGroups[id])) + ":" +
                    std::to_string(int(t.actorModelCounts[id])) + ":";
            for (uint32_t k = 0; k < t.actorModelCounts[id]; ++k)
                line += std::string(k ? "," : "") + t.actorModelNames[t.actorModelFirst[id] + k];
            line += ";";
        }
        answer = line;
        return true;
    }
    if (op == "rshw") {   // the shadow shapes made (0x001B8DCC with no heap), the task's heap current
        using albw::display::ShadowShapes;
        BlockImage image;
        const bool had = ShadowShapes::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(ShadowShapes::createInstance(nullptr)));
        }
        if (ShadowShapes::sInstance && !had) {
            render_image::shadowShapes(image, *ShadowShapes::sInstance);
            answer += shadowPlanes(*ShadowShapes::sInstance);
        }
        render_image::shadowShapesWords(image);
        blocks = print(image);
        return true;
    }
    if (op == "rbuf") {   // the screen buffer holder made (0x002C3034 with no heap), the task's heap current
        using albw::display::Holder2C3034;
        BlockImage image;
        const bool had = Holder2C3034::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(Holder2C3034::createInstance(nullptr)));
        }
        if (Holder2C3034::sInstance && !had)
            render_image::holder2C3034(image, *Holder2C3034::sInstance);
        render_image::holder2C3034Words(image);
        render_image::cursors(image);
        blocks = print(image);
        return true;
    }
    if (op == "rpset" || op == "rtset") {   // a made-up project (message) file and its object from the task's heap
        const bool project = op == "rpset";
        const std::string bytes = words.empty() ? std::string() : words[0];
        const uint32_t n = uint32_t(bytes.size() / 2);
        void* obj = project ? sead::allocFromHeap(albw::MsgProject::k3dsSize, gHeap, 4, sizeof(albw::MsgProject))
                            : sead::allocFromHeap(albw::MsgText::k3dsSize, gHeap, 4, sizeof(albw::MsgText));
        uint8_t* at = static_cast<uint8_t*>(sead::allocFromHeap(n, gHeap, 4, n));
        for (uint32_t i = 0; at && i < n; ++i)
            at[i] = uint8_t(std::stoul(bytes.substr(2 * i, 2), nullptr, 16));
        if (obj && project)
            new (obj) albw::MsgProject;
        else if (obj)
            new (obj) albw::MsgText;
        gMadeUp = obj;
        gMadeUpData = at;
        gMadeUpSize = n;
        answer = hex(obj ? sead::Heap::address3ds(obj) : 0) + "," + hex(at ? sead::Heap::address3ds(at) : 0);
        return true;
    }
    if (op == "rproj" || op == "rtxt") {   // 0x00490724 (0x00490988) on it, the task's heap current; h: given it
        BlockImage image;
        sead::Heap* const heap = x(0) ? gHeap : nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            if (op == "rproj") {
                auto* p = static_cast<albw::MsgProject*>(gMadeUp);
                answer = hex(p->load(gMadeUpData, gMadeUpSize, heap));
                render_image::msgProject(image, *p);
            } else {
                auto* t = static_cast<albw::MsgText*>(gMadeUp);
                t->data = gMadeUpData;   // as 0x004AF2A0 sets it
                answer = hex(t->read(gMadeUpData, gMadeUpSize, heap));
                render_image::msgText(image, *t);
            }
        }
        blocks = print(image);
        return true;
    }
    if (op == "rflow") {   // the flow chart read again, the bytes given over its file's in the archive
        albw::MsgMgr* const m = albw::MsgMgr::sInstance;
        const size_t n = words[0].size() / 2;
        sead::ScopedCurrentHeapSetter current(gHeap);
        auto* bytes = const_cast<uint8_t*>(m->flowChart->data);
        for (size_t i = 0; i < n; ++i)
            bytes[i] = uint8_t(std::stoul(words[0].substr(2 * i, 2), nullptr, 16));
        m->fileCount = 0;
        m->files = nullptr;
        m->flowEntries = albw::FlowEntries();
        m->readFlowChart();
        answer = std::to_string(m->fileCount) + (m->files ? "" : "-");
        for (int32_t i = 0; i < m->fileCount; ++i) {
            const auto* name = m->files[i].name;
            answer += ";" + std::string(name ? name->buffer : "-") + "," + hex(name ? uint32_t(name->size) : 0) + "," +
                      std::to_string(m->files[i].state);
        }
        answer += ";" + treeText(m->flowEntries, [](int32_t v) { return uint32_t(v); });
        return true;
    }
    if (op == "rcol") {   // 0x0011E7CC on the last project read
        uint8_t color[4] = {0xAA, 0xAA, 0xAA, 0xAA};
        answer = hex(uint32_t(albw::lms::color(*static_cast<albw::MsgProject*>(gMadeUp)->project, int32_t(x(0)), color))) + ",";
        for (uint8_t v : color)
            answer += std::string(v < 16 ? "0" : "") + hex(v);
        return true;
    }
    if (op == "rtree") {   // a tree of kind k (0 the flow entries', 1 the message files') with n nodes
        const uint32_t n = x(0);
        void* block = sead::allocFromHeap(0x14, gHeap, 4, x(1) ? sizeof(albw::MessageTexts) : sizeof(albw::FlowEntries));
        sead::ScopedCurrentHeapSetter current(gHeap);
        if (x(1)) {
            gTextTree = new (block) albw::MessageTexts;
            gFlowTree = nullptr;
            gTextTree->makeNodes(int32_t(n));
        } else {
            gFlowTree = new (block) albw::FlowEntries;
            gTextTree = nullptr;
            gFlowTree->makeNodes(int32_t(n));
        }
        return true;
    }
    if (op == "rput") {   // key and value put in it, as 0x004AE144 and 0x004AE81C put them inline
        const sead::SafeString key(words[0].c_str());
        if (gFlowTree) {
            gFlowTree->put(key, int32_t(x(1)));
            answer = treeText(*gFlowTree, [](int32_t v) { return uint32_t(v); });
        } else {
            gTextTree->put(key, reinterpret_cast<albw::MsgText*>(uintptr_t(x(1))));
            answer = treeText(*gTextTree, [](albw::MsgText* v) { return uint32_t(reinterpret_cast<uintptr_t>(v)); });
        }
        return true;
    }
    if (op == "rmsg") {   // the message manager made (0x004AE0E0 with no heap), the task's heap current
        BlockImage image;
        const bool had = albw::MsgMgr::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(albw::MsgMgr::createInstance(nullptr)));
        }
        if (albw::MsgMgr::sInstance && !had)
            render_image::msgMgr(image, *albw::MsgMgr::sInstance);
        render_image::msgMgrWords(image);
        blocks = print(image);
        return true;
    }
    if (op == "rload") {   // one actor's model files loaded (0x0019B064), the task's heap current
        albw::ActorProfile& p = *albw::actorProfile(x(0));
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            albw::loadActorModels(p, x(1) != 0, x(2) ? gHeap : nullptr);
        }
        std::string line;
        for (uint32_t k = 0; k < albw::gameTables().actorModelCounts[p.id]; ++k)
            line += (k ? "," : "") + hex(addr(p.models[k]));
        answer = line;
        return true;
    }
    if (op == "rgrp") {   // the model files of every actor in a group loaded (0x002610A0), the task's heap current
        const int32_t g = int32_t(x(0));
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            albw::loadActorGroup(g);
        }
        answer = groupLine(g);
        return true;
    }
    if (op == "rshd") {   // the shader holder made (0x002C2574 with no heap), the task's heap current
        BlockImage image;
        const bool had = ShaderHolder::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(ShaderHolder::createInstance(nullptr)));
        }
        if (ShaderHolder::sInstance && !had)
            render_image::shaderHolder(image, *ShaderHolder::sInstance);
        render_image::shaderHolderWords(image);
        render_image::cursors(image);
        blocks = print(image);
        return true;
    }
    if (op == "rcfg") {
        gStereo.first = x(0);
        albw::setSystemSettings(&gStereo);
        return true;
    }
    if (op == "rpskip") {   // a test-only cut: the render task's prepare stood in for by a log line
        sead::TaskRoot::sMakeRenderTask = [](sead::TaskMgr*, const sead::TaskCreateArg& arg) -> sead::TaskBase* {
            std::string line = "RP:";
            for (int i = 0; i < 2; ++i)
                line += hex(addr(arg.entries[i].parentHeap)) + "," + std::to_string(int(arg.entries[i].adjust)) + ";";
            gCalls->push_back(line);
            return nullptr;
        };
        return true;
    }
    if (op == "rroots") {   // the root heap array's count alone
        sead::HeapMgr::sRootHeaps.count = int32_t(x(0));
        return true;
    }
    if (op == "rm1c") {
        if (albw::EngineSingleton::sInstance)
            albw::EngineSingleton::sInstance->m1C = x(0) ? sead::Framework1097FC::instance() : nullptr;
        return true;
    }
    if (op == "rcull") {
        if (RenderSingleton::sInstance && RenderSingleton::sInstance->culling)
            RenderSingleton::sInstance->culling->m8C = uint8_t(x(0));
        return true;
    }
    if (op == "rsleep") {
        const bool waited = albw::display::gCullingWaitGuard != 0;
        nn::os::SleepThread(int64_t(std::stoull(words.at(0), nullptr, 16)));
        BlockImage image;
        render_image::renderSingletonGlobals(image, false, !waited && albw::display::gCullingWaitGuard != 0, false);
        blocks = print(image);
        return true;
    }
    if (op == "rsing") {
        if (!x(0))
            RenderSingleton::sTail = tailLogged;
        const bool had = RenderSingleton::sInstance != nullptr;
        const bool waited = albw::display::gCullingWaitGuard != 0, read = albw::display::stereoCameraBlockRead();
        const sead::ListNode* oldLast = sead::ThreadMgr::sInstance->threads.startEnd.prev;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            answer = hex(addr(RenderSingleton::createInstance(nullptr)));
        }
        BlockImage image;
        if (RenderSingleton::sInstance && !had) {
            render_image::renderSingleton(image, *RenderSingleton::sInstance);
            writeThreadList(image, oldLast);
        }
        render_image::renderSingletonGlobals(image, RenderSingleton::sInstance && !had,
                                             !waited && albw::display::gCullingWaitGuard != 0,
                                             !read && albw::display::stereoCameraBlockRead());
        // The tail's delegate, given to the game's framework (+0x18C): the render singleton's +0x30
        if (albw::EngineSingleton* e = albw::EngineSingleton::sInstance)
            if (auto* f = dynamic_cast<albw::AppFramework*>(e->m1C); f && f->m18C) {
                RenderSingleton* const s = RenderSingleton::sInstance;
                image.at(addr(f) + 0x18C).u32(0, s && f->m18C == &s->delegate ? addr(s) + 0x30 : addr(f->m18C));
            }
        render_image::cursors(image);
        blocks = print(image);
        return true;
    }
    if (op == "rasset") {   // the asset singleton made in the task's heap (0x00272570)
        using albw::display::AssetSingleton;
        using albw::display::PostEffectHolder;
        if (x(0)) {   // its instance pointers cleared first: made anew, with the filter's holder already there
            AssetSingleton::sInstance = nullptr;
            AssetSingleton::sSingletonDisposer_ = nullptr;
        }
        const bool had = AssetSingleton::sInstance != nullptr, hadHolder = PostEffectHolder::sInstance != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            AssetSingleton* const s = AssetSingleton::createInstance(nullptr);
            answer = hex(s ? s->address3ds : 0);
        }
        BlockImage image;
        if (AssetSingleton::sInstance && !had)
            asset_image::assetSingleton(image, *AssetSingleton::sInstance);
        if (PostEffectHolder::sInstance && !hadHolder)
            asset_image::holder(image, *PostEffectHolder::sInstance);
        // the holder is asked for (0x002701E0) only once the singleton's block is had
        asset_image::globals(image, !had, !had && !hadHolder && AssetSingleton::sInstance);
        blocks = print(image);
        return true;
    }
    if (op == "rdata") {   // a made-up SceneEnv.byaml for the singleton
        using albw::display::AssetSingleton;
        AssetSingleton* const s = AssetSingleton::sInstance;
        std::string bytes = words.empty() ? std::string() : words[0];
        const uint32_t n = uint32_t(bytes.size() / 2);
        uint8_t* at = s && s->sceneEnv ? static_cast<uint8_t*>(sead::allocFromHeap(n, gHeap, 4, n)) : nullptr;
        if (at) {
            for (uint32_t i = 0; i < n; ++i)
                at[i] = uint8_t(std::stoul(bytes.substr(2 * i, 2), nullptr, 16));
            s->sceneEnv->data = at;
            s->sceneEnv->dataSize = n;
        }
        answer = hex(at ? sead::Heap::address3ds(at) : 0);
        return true;
    }
    if (op == "rclr") {   // a made-up color-set file read into the first environment's colors (0x0016A508)
        using albw::display::AssetSingleton;
        AssetSingleton* const s = AssetSingleton::sInstance;
        albw::display::SceneEnv* const env = s ? s->environments[0] : nullptr;
        std::string bytes = words.empty() ? std::string() : words[0];
        const uint32_t n = uint32_t(bytes.size() / 2);
        uint8_t* at = env ? static_cast<uint8_t*>(sead::allocFromHeap(n, gHeap, 4, n)) : nullptr;
        answer = hex(at ? sead::Heap::address3ds(at) : 0);
        if (!at)
            return true;
        for (uint32_t i = 0; i < n; ++i)
            at[i] = uint8_t(std::stoul(bytes.substr(2 * i, 2), nullptr, 16));
        env->colors.read(albw::ByamlIter(at, n));
        BlockImage image;
        asset_image::assetSingleton(image, *s);
        blocks = print(image);
        return true;
    }
    if (op == "rlcut") {   // a test-only cut: the light singleton's two lights not made
        albw::LightSingleton::sMakeLight = [](albw::LightSingleton&, int32_t i) {
            gCalls->push_back("LT:" + std::to_string(i));
        };
        return true;
    }
    if (op == "rlight") {   // the light singleton made in the task's heap (0x0016B550)
        using albw::LightSingleton;
        using albw::Object70BB18;
        if (x(0)) {
            Object70BB18::sInstance = nullptr;
            LightSingleton::sSingletonDisposer_ = nullptr;
        }
        const bool had = Object70BB18::sInstance != nullptr;
        const bool hadGuard = albw::display::gIdentityGuard != 0;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            Object70BB18* const s = Object70BB18::createInstance(nullptr);
            answer = hex(s ? s->address3ds : 0);
        }
        BlockImage image;
        if (Object70BB18::sInstance && !had) {
            light_image::singleton(image, *static_cast<LightSingleton*>(Object70BB18::sInstance));
            image.at(0x0070BB18).u32(0, Object70BB18::sInstance->address3ds);
            image.at(0x0070BB18).u32(4, Object70BB18::sInstance->address3ds);
        } else if (!had) {
            image.at(0x0070BB18).u32(0, 0);
            image.at(0x0070BB18).u32(4, 0);
        }
        if (!hadGuard && albw::display::gIdentityGuard) {
            image.at(0x007270F4).u32(0, albw::display::gIdentityGuard);
            for (uint32_t i = 0; i < 12; ++i)
                image.at(0x007AF2A4).f32(4 * i, albw::display::gIdentity[i]);
        }
        blocks = print(image);
        return true;
    }
    // The light set's record `i` (the first light's first list's copy i's source), for the pokes below.
    auto lightRecord = [&](uint32_t i) {
        const auto* const s = static_cast<albw::LightSingleton*>(albw::Object70BB18::sInstance);
        return s->lights[0]->lists[0]->at(int32_t(i))->source.record;
    };
    if (op == "rlword") {   // record i's word at `to` made its word at `from`: its bytes, and its relocation and binding
        using namespace albw::display;
        const BchWordFrom r = lightRecord(x(0));
        H3dResource& h = const_cast<H3dResource&>(*r.file);
        const BchRef to{r.at.section, r.at.offset + x(1)};
        const BchRef from{r.at.section, r.at.offset + x(2)};
        auto same = [](BchRef a, BchRef b) { return a.section == b.section && a.offset == b.offset; };
        std::vector<BchRelocation> rel;
        for (const BchRelocation& m : h.relocations)
            if (!same(m.at, to))
                rel.push_back(m);
        for (const BchRelocation& m : h.relocations)
            if (same(m.at, from))
                rel.push_back({to, m.to, m.type});
        h.relocations = rel;
        h.relocationsByPlace.clear();
        std::vector<BchBinding> bind;
        for (const BchBinding& b : h.bindings)
            if (!same(b.at, to))
                bind.push_back(b);
        for (const BchBinding& b : h.bindings)
            if (same(b.at, from)) {
                BchBinding c = b;
                c.at = to;
                bind.push_back(c);
            }
        h.bindings = bind;
        uint8_t* const t = const_cast<uint8_t*>(bchBytes(h, to, 4, 0));
        std::memcpy(t, bchBytes(h, from, 4, 0), 4);
        return true;
    }
    if (op == "rlyo") {   // the layout singleton made (0x00503BE4 with no heap), the task's heap current
        sead::ScopedCurrentHeapSetter current(gHeap);
        answer = hex(addr(albw::Object70B898::createInstance(nullptr)));
        return true;
    }
    if (op == "rlyt") {   // its set-up (0x00503A8C), the task's heap current; with c, its archive load cut
        albw::Object70B898* const o = albw::Object70B898::sInstance;
        sead::ResourceMgr* const mgr = sead::ResourceMgr::sInstance;
        const sead::ListNode* const last = mgr->factories.startEnd.prev;
        const bool drawer = !o->rectDrawer.setUpDone;
        const int32_t count = o->ring.ringCount;
        auto* const keep = albw::Object70B898::sLoadArchive;
        if (x(0))
            albw::Object70B898::sLoadArchive = [](albw::Object70B898&, int32_t, sead::Heap*) {};
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            o->setUp();
        }
        albw::Object70B898::sLoadArchive = keep;
        BlockImage image;
        layout_image::setUp(image, *o, *mgr, last, drawer);
        if (!x(0))   // Lyt_Common's load (0x00503CA4 with 2)
            layout_image::archiveLoad(image, *o, 2, count, true);
        blocks = print(image);
        return true;
    }
    if (op == "rarc") {   // archive i loaded (0x00503CA4), in the task's heap with h, else none
        albw::Object70B898* const o = albw::Object70B898::sInstance;
        const int32_t count = o->ring.ringCount;
        const bool loaded = x(0) < albw::Ring0070B898::kEntries && albw::kLayoutArchives[x(0)][0] != 0;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            o->loadArchive(int32_t(x(0)), x(1) ? gHeap : nullptr);
        }
        BlockImage image;
        layout_image::archiveLoad(image, *o, x(0), count, loaded);
        blocks = print(image);
        return true;
    }
    if (op == "rkern") {   // made up: font i of the font holder given a kerning table (its bytes), written over the
        // start of its first texture sheet's data in its file (no layout reads that), as startup_render.py's 'rkern'
        albw::GameFont* f = albw::FontHolder::sInstance->fonts[x(0)];
        uint8_t* file = f->file.bytes;
        const uint32_t sheet = sheetOffset(*f);
        for (size_t i = 0; i + 1 < words[1].size(); i += 2)
            file[sheet + i / 2] = uint8_t(std::stoul(words[1].substr(i, 2), nullptr, 16));
        f->kerningOffset = sheet;
        answer = "-";
        return true;
    }
    if (op == "rtabl") {   // made up: font i's tables, as startup_render.py's 'rtabl': bytes over its first sheet's data,
        // the words at some offsets of them made places in the file, the first width table and character map there, and
        // bytes of its information changed
        albw::GameFont* f = albw::FontHolder::sInstance->fonts[x(0)];
        uint8_t* file = f->file.bytes;
        const uint32_t sheet = sheetOffset(*f);
        const std::vector<uint8_t> blob = unhex(words[1]);
        std::copy(blob.begin(), blob.end(), file + sheet);
        auto put32 = [&](uint32_t at, uint32_t v) {
            for (uint32_t i = 0; i < 4; ++i)
                file[at + i] = uint8_t(v >> (8 * i));
        };
        for (size_t i = 2; i < words.size(); ++i) {
            const std::vector<uint32_t> v = dotted(words[i].substr(1));
            switch (words[i][0]) {
            case 'r': put32(sheet + v[0], sheet + v[1]); break;
            case 'w': put32(f->infoOffset + 0x10, v.empty() ? 0 : sheet + v[0]); break;
            case 'm': put32(f->infoOffset + 0x14, v.empty() ? 0 : sheet + v[0]); break;
            case 'i': file[f->infoOffset + v[0]] = uint8_t(v[1]); break;
            default: break;
            }
        }
        answer = "-";
        return true;
    }
    if (op == "rfarc") {   // made up: fonts got from an archive of the test's bytes, and one destroyed, as
        // startup_render.py's 'rfarc'
        const std::vector<uint8_t> bytes = unhex(words[0]);
        sead::ScopedCurrentHeapSetter current(gHeap);
        auto* data = static_cast<uint8_t*>(sead::allocFromCurrentHeap(uint32_t(bytes.size()), bytes.size()));
        std::copy(bytes.begin(), bytes.end(), data);
        auto* const r = dynamic_cast<albw::LayoutArchiveResource*>(
            albw::Object70B898::sInstance->factory.newResource_(gHeap, 0x80));
        r->create_(data, uint32_t(bytes.size()), gHeap);
        std::vector<char*> names;
        for (size_t i = 1; i < words.size(); ++i)
            names.push_back(static_cast<char*>(sead::allocFromCurrentHeap(0x100, 0x100)));
        const uint32_t before = r->accessor.fontCount;
        const void* fill = nullptr;
        bool emptied = false;
        std::vector<const nw::font::Font*> got;
        std::vector<const void*> destroyed;
        answer.clear();
        for (size_t i = 1; i < words.size(); ++i) {
            if (words[i][0] == 'f') {
                const uint32_t size = gHeap->getMaxAllocatableSize(4) - uint32_t(std::stoul(words[i].substr(1), nullptr, 16));
                fill = sead::allocFromHeap(size, gHeap, 4, size);
            } else if (words[i][0] == 'g') {
                const std::vector<uint8_t> name = unhex(words[i].substr(1));
                std::copy(name.begin(), name.end(), names[i - 1]);
                names[i - 1][name.size()] = 0;
                got.push_back(r->accessor.getFont(names[i - 1], names[i - 1] + 0x100));
                answer += (answer.empty() ? "" : ",") + hex(got.back() ? sead::Heap::address3dsOf(got.back()) : 0);
            } else if (words[i][0] == 'h') {
                const_cast<nw::font::ResFont*>(static_cast<const nw::font::ResFont*>(got.back()))->texture.handle = 1;
            } else if (words[i][0] == 'N') {
                auto* f = reinterpret_cast<nw::lyt::FontRefLink*>(r->accessor.fonts.next);
                std::memset(f->name, 'n', sizeof f->name);
                f->nameLength = sizeof f->name - 1;
            } else if (words[i][0] == 'e') {
                r->accessor.fonts.prev = r->accessor.fonts.next = &r->accessor.fonts;
                emptied = true;
            } else {
                const_cast<nw::font::Font*>(got.back())->~Font();   // its memory kept, and read below
                destroyed.push_back(got.back());
            }
        }
        BlockImage image;
        if (fill)
            image.block(fill);
        const uint32_t list = addr(r) + albw::LayoutArchiveResource::kAccessorAt + 0x24;
        auto at = [&](const nw::lyt::ListLink* l) {
            return l == &r->accessor.fonts ? list + 4 : sead::Heap::address3ds(l);
        };
        auto head = image.at(list);
        if (r->accessor.fontCount != before) {
            head.u32(0, r->accessor.fontCount);
            if (emptied)   // else the oldest is still the last
                head.u32(4, at(r->accessor.fonts.prev));
            head.u32(8, at(r->accessor.fonts.next));
        }
        std::vector<const void*> written;
        auto font = [&](const nw::font::Font* f) {
            if (!f || std::find(written.begin(), written.end(), f) != written.end())
                return;
            written.push_back(f);
            auto w = e_image::resFont(image, *static_cast<const nw::font::ResFont*>(f));
            if (std::find(destroyed.begin(), destroyed.end(), f) != destroyed.end()) {
                w.u32(0, 0x006F09A4);   // the base's, whose destructor ran last
                w.u16(0x44, static_cast<const nw::font::ResFont*>(f)->sheets);
                w.u16(0x46, uint16_t(static_cast<const nw::font::ResFont*>(f)->baseline));
            }
        };
        const nw::lyt::ListLink* l = r->accessor.fonts.next;   // the newest first
        for (uint32_t i = before; i < r->accessor.fontCount; ++i, l = l->next) {
            const auto* f = reinterpret_cast<const nw::lyt::FontRefLink*>(l);
            auto b = image.block(f);
            b.u32(0, at(f->link.prev));
            b.u32(4, at(f->link.next));
            b.bytes(8, f->name, f->nameLength + 1);
            b.u32(0x88, sead::Heap::address3dsOf(f->font));
            b.u8(0x8C, f->own);
            font(static_cast<const nw::font::Font*>(f->font));
        }
        for (const nw::font::Font* f : got)
            font(f);
        blocks = print(image);
        return true;
    }
    if (op == "rwrite") {   // made up: a text written by a text writer of the test's own, measured and its commands built
        // (startup_render.py's 'rwrite' has the words)
        using namespace nw::font;
        sead::ScopedCurrentHeapSetter current(gHeap);
        const std::vector<uint8_t> bytes = unhex(words[1]);
        int32_t length = int32_t(bytes.size() / 2) - 1;
        uint32_t room = uint32_t(length), commandBytes = 0x3000, flags = 2, m07 = 0, flushCount = 0;
        bool measure = false, shadow = false, flushed = false, again = false;
        uint32_t from = 0, vertices = 0;
        std::string without;
        std::vector<std::pair<uint32_t, uint32_t>> set;
        std::vector<std::vector<uint32_t>> changes;
        auto& drawer = albw::Object70B800::sInstance->drawers77C;
        TagProcessor* tags = &TagProcessor::defaultInstance();
        struct Fixed final : TagProcessor {   // Y<answer>
            Operation answer = kOpDefault;
            Operation process(uint16_t, PrintContext*) override { return answer; }
            Operation calcRect(Rect*, uint16_t, PrintContext*) override { return answer; }
        };
        static Fixed fixed;
        uint32_t tags3ds = 0x00725968;
        for (size_t i = 2; i < words.size(); ++i) {
            const std::string rest = words[i].substr(1);
            const std::vector<uint32_t> v = words[i][0] == 'X' ? std::vector<uint32_t>{} : dotted(rest);
            switch (words[i][0]) {
            case 'w': set.push_back({v[0], v[1]}); break;
            case 'n': room = v[0]; break;
            case 'k': commandBytes = v[0]; break;
            case 'l': length = int32_t(v[0]); break;
            case 'd': flags = v[0]; break;
            case 'm': m07 = v[0]; break;
            case 'h': changes.push_back(v); break;
            case 'v': drawer.rect.vertexAddress = v[0]; break;
            case 'F': flushed = true; flushCount = v[0]; break;
            case 'V': vertices = v[0]; break;
            case 'D': again = true; from = v[0]; break;
            case 'M': measure = true; break;
            case 'S': shadow = true; break;
            case 'G':
                tags = &gBox->tags;
                tags3ds = addr(gBox) + 0x114;
                break;
            case 'X': without = rest; break;
            case 't': {   // font i's texture object: its size, format, bytes a sheet and parameter
                TextureObject& t = albw::FontHolder::sInstance->fonts[v[0]]->texture;
                t.height = uint16_t(v[1]);
                t.width = uint16_t(v[2]);
                t.format = uint8_t(v[3]);
                t.param = v[4];
                if (v.size() > 5)
                    t.physical = v[5];
                break;
            }
            case 'c': {
                albw::GameFont* f = albw::FontHolder::sInstance->fonts[v[0]];
                (v[1] == 4 ? f->m04 : f->m05) = uint8_t(v[2]);
                break;
            }
            case 'Y':
                fixed.answer = Operation(v[0]);
                tags = &fixed;
                break;
            default: break;
            }
        }
        std::fill(std::begin(drawer.uniformsWritten), std::end(drawer.uniformsWritten), false);
        std::fill(std::begin(drawer.verticesWritten), std::end(drawer.verticesWritten), false);
        drawer.commandsBuilt = false;
        const Font* font = albw::FontHolder::sInstance->fonts[x(0)];
        auto* text = static_cast<uint16_t*>(sead::allocFromCurrentHeap(uint32_t(bytes.size()), bytes.size()));
        std::memcpy(text, bytes.data(), bytes.size());
        auto* commands = static_cast<uint32_t*>(sead::allocFromCurrentHeap(commandBytes, commandBytes));
        void* block = sead::allocFromCurrentHeap(DispStringBuffer::blockSize(room), DispStringBuffer::hostSize(room));
        if (without == "block") {
            answer = DispStringBuffer::make(nullptr, room, commands, commandBytes) ? "1" : "0";
            BlockImage image;
            image.block(text);
            image.block(commands);
            image.block(block);
            blocks = print(image);
            return true;
        }
        DispStringBuffer* buffer = DispStringBuffer::make(block, room, without == "commands" ? nullptr : commands, commandBytes);
        buffer->m07 = uint8_t(m07);
        auto* w = new (sead::allocFromCurrentHeap(0x48, sizeof(TextWriter))) TextWriter;
        const void* const fixedAt = tags == &fixed ? sead::allocFromCurrentHeap(0x28, 0x28) : nullptr;
        w->font = font;
        w->buffer = buffer;
        w->tagProcessor = tags;
        w->readLimit = text + bytes.size() / 2;
        auto apply = [&] {
            for (const auto& [off, v] : set) {
                switch (off) {
                case 0x00: w->colors[0] = v; break;
                case 0x04: w->colors[1] = v; break;
                case 0x08: w->scaleX = fromBits(v); break;
                case 0x0C: w->scaleY = fromBits(v); break;
                case 0x10: w->cursorX = fromBits(v); break;
                case 0x14: w->cursorY = fromBits(v); break;
                case 0x1C: w->fixedWidth = fromBits(v); break;
                case 0x20: w->italicRatio = fromBits(v); break;
                case 0x2D: w->useFixedWidth = uint8_t(v); break;
                case 0x30: w->widthLimit = fromBits(v); break;
                case 0x34: w->charSpace = fromBits(v); break;
                case 0x38: w->lineSpace = fromBits(v); break;
                case 0x3C: w->tabWidth = int32_t(v); break;
                case 0x40: w->drawFlag = v; break;
                default: std::fprintf(stderr, "rwrite: no writer field at %x\n", off); std::exit(2);
                }
            }
        };
        apply();
        BlockImage image;
        answer.clear();
        if (measure) {
            w->font = nullptr;   // a line's height with no font is the line spacing
            answer = bitsOf(w->lineHeight()) + ",";
            w->font = without == "font" ? nullptr : font;
            auto* rects = static_cast<uint32_t*>(sead::allocFromCurrentHeap(0x24, 0x24));
            Rect all, line;
            w->calcStringRectImpl(&all, text, length);
            answer += bitsOf(w->cursorX) + "," + bitsOf(w->cursorY) + ",";
            const uint16_t* at = text;
            const int32_t broken = w->calcLineRectImpl(&line, &at, length);
            answer += hex(uint32_t(broken)) + ",";
            auto b = image.block(rects);
            const Rect* const both[2] = {&all, &line};
            for (uint32_t k = 0; k < 2; ++k) {
                b.f32(0x10 * k, both[k]->left);
                b.f32(0x10 * k + 4, both[k]->top);
                b.f32(0x10 * k + 8, both[k]->right);
                b.f32(0x10 * k + 0xC, both[k]->bottom);
            }
            b.u32(0x20, addr(text) + uint32_t(at - text) * 2);
            w->cursorX = 0.0f;
            w->cursorY = 0.0f;
            apply();
        }
        w->startPrint();
        answer += bitsOf(w->print(text, length));
        w->endPrint();
        for (const std::vector<uint32_t>& v : changes) {   // h<i>.<color>.<color>.<sheet>.<font>
            DispChar& c = buffer->chars[v[0]];
            c.colors[0] = v[1];
            c.colors[1] = v[2];
            c.sheet = uint16_t(v[3]);
            c.texture = &albw::FontHolder::sInstance->fonts[v[4]]->texture;
        }
        ShadowParams s;
        s.colors[0] = 0x10203040;
        s.colors[1] = 0x50607080;
        s.offset[0] = 1.0f;
        s.offset[1] = 2.0f;
        s.scale[0] = 0.5f;
        s.scale[1] = 1.5f;
        s.italic = 3.75f;
        if (without == "buffer")
            w->buffer = nullptr;
        if (vertices)
            drawer.vertexCount() = uint8_t(vertices);
        drawer.buildTextCommands(without == "writer" ? nullptr : w, shadow ? &s : nullptr, uint8_t(flags));
        uint32_t written = buffer->commandCount;
        if (written) {
            ToldCheck check;
            recorder().call(commands);
            check.finish(commands, commands + written, answer);
        }
        if (again) {
            const uint32_t n = uint32_t(drawer.buildCommands(commands + from, buffer) - commands);
            answer += "," + hex(n);
            written = std::max(written, n);
        }
        if (flushed) {
            drawer.vertexCount() = uint8_t(flushCount);
            drawer.commandEnd = commands + commandBytes / 4;
            const uint32_t n = uint32_t(drawer.flush(commands) - commands);
            drawer.commandEnd = nullptr;
            answer += "," + hex(n);
            written = std::max(written, n);
        }
        image.block(text);
        auto c = image.block(commands);
        for (uint32_t i = 0; i < written; ++i)
            c.u32(4 * i, commands[i]);
        layout_build_image::dispBuffer(image, *buffer, font);
        auto o = image.block(w);
        const float fields[] = {w->scaleX, w->scaleY, w->cursorX, w->cursorY, w->cursorZ, w->fixedWidth, w->italicRatio};
        o.u32(0, w->colors[0]);
        o.u32(4, w->colors[1]);
        for (uint32_t i = 0; i < 7; ++i)
            o.f32(8 + 4 * i, fields[i]);
        o.u32(0x24, sead::Heap::address3dsOf(font));
        o.ptr(0x28, w->buffer);
        o.u8(0x2C, w->m2C);
        o.u8(0x2D, w->useFixedWidth);
        o.u8(0x2E, w->m2E);
        o.f32(0x30, w->widthLimit);
        o.f32(0x34, w->charSpace);
        o.f32(0x38, w->lineSpace);
        o.u32(0x3C, uint32_t(w->tabWidth));
        o.u32(0x40, w->drawFlag);
        if (tags == &fixed)
            tags3ds = addr(fixedAt);
        o.u32(0x44, tags3ds);
        if (fixedAt)
            image.block(fixedAt);
        if (drawer.commandsBuilt)
            game_ui_image::drawerBuild(image.at(addr(albw::Object70B800::sInstance) + 0x77C), drawer);
        blocks = print(image);
        return true;
    }
    if (op == "rdefer") {   // the byte at 0x0070B878 set
        nw::lyt::gTextBoxesDeferred = uint8_t(x(0));
        answer = "-";
        return true;
    }
    if (op == "rlabel") {   // a file's label's number (startup_render.py)
        const std::vector<uint8_t> b = unhex(words[0]), l = words[1] == "-" ? std::vector<uint8_t>() : unhex(words[1]);
        const std::string name(b.begin(), b.end()), label(l.begin(), l.end());
        const albw::MsgText* const t = albw::MsgMgr::sInstance->findTexts(sead::SafeString(name.c_str()));
        answer = hex(uint32_t(t->labelIndex(sead::SafeString(label.c_str()))));
        return true;
    }
    if (op == "rntext") {   // a file's text by its number (startup_render.py)
        const std::vector<uint8_t> b = unhex(words[0]);
        const std::string name(b.begin(), b.end());
        const albw::MsgText* const t = albw::MsgMgr::sInstance->findTexts(sead::SafeString(name.c_str()));
        const int32_t i = int32_t(x(1)), length = words.size() > 2 ? t->lengthOf(uint32_t(i)) : t->textLength(i);
        if (words.size() > 2) {
            answer = hex(uint32_t(length));
            return true;
        }
        const uint8_t* const p = t->text(i);
        answer = hex(uint32_t(length)) + ",";
        if (!p)
            answer += "-";
        for (int32_t k = 0; p && k < length + 2; ++k) {
            char two[3];
            std::snprintf(two, sizeof two, "%02x", p[k]);
            answer += two;
        }
        return true;
    }
    if (op == "rfmsg") {   // a message looked for by its file's name and its label (startup_render.py)
        sead::ScopedCurrentHeapSetter current(gHeap);
        sead::allocFromCurrentHeap(0x20, 0x20);
        const char* names[2];
        for (int i = 0; i < 2; ++i) {
            const std::vector<uint8_t> b = words[i] == "-" ? std::vector<uint8_t>() : unhex(words[i]);
            auto* s = static_cast<char*>(sead::allocFromCurrentHeap(uint32_t(b.size() + 1), b.size() + 1));
            std::copy(b.begin(), b.end(), s);
            s[b.size()] = '\0';
            names[i] = s;
        }
        const albw::MsgMgr& mgr = *albw::MsgMgr::sInstance;
        const sead::SafeString file(names[0]), label(names[1]);
        auto* const t = const_cast<albw::MsgText*>(mgr.findTexts(file));
        constexpr int32_t kUnset = int32_t(0xAAAAAAAA);
        const uint16_t unsetText = 0;
        const albw::MsgText unsetFile;
        albw::FoundMessage out;
        out.text = &unsetText;
        out.file = &unsetFile;
        out.length = out.index = kUnset;
        bool place = true;
        albw::MsgText kept;
        albw::lms::Message keptMessage;
        if (t) {
            kept = *t;
            if (t->message)
                keptMessage = *t->message;
        }
        for (size_t i = 2; i < words.size(); ++i) {
            if (words[i] == "n") {
                place = false;
                continue;
            }
            const size_t dot = words[i].find('.');
            const uint32_t at = uint32_t(std::stoul(words[i].substr(1, dot - 1), nullptr, 16));
            const uint32_t v = uint32_t(std::stoul(words[i].substr(dot + 1), nullptr, 16));
            if (words[i][0] == 'p' && at == 0)
                t->data = nullptr;
            else if (words[i][0] == 'p')
                t->textCount = int32_t(v);
            else
                t->message->txt2 = int32_t(v);
        }
        const bool got = mgr.findMessage(place ? &out : nullptr, file, label);
        if (t) {
            if (t->message)
                *t->message = keptMessage;
            *t = kept;
        }
        std::string text = out.text == &unsetText ? "u" : "0";
        if (out.text && out.text != &unsetText) {
            text.clear();
            const auto* b = reinterpret_cast<const uint8_t*>(out.text);
            for (int32_t i = 0; i < (out.length < 0 ? 0 : out.length) + 2; ++i) {
                char h[3];
                std::snprintf(h, sizeof h, "%02x", b[i]);
                text += h;
            }
        }
        auto word = [&](int32_t v) { return v == kUnset ? std::string("u") : hex(uint32_t(v)); };
        answer = hex(t ? addr(t) : 0) + "," + (got ? "1" : "0") + "," + text + "," +
                 (out.file == &unsetFile ? std::string("u") : hex(addr(out.file))) + "," + word(out.length) + "," +
                 word(out.index);
        return true;
    }
    if (op == "rfit") {   // the first game box's font narrowed to fit a text (startup_render.py)
        const std::vector<uint8_t> b = unhex(words[1]);
        std::vector<uint16_t> units(b.size() / 2);
        std::memcpy(units.data(), b.data(), b.size());
        albw::FoundMessage found;
        found.text = units.data();
        found.textEnd = units.data() + units.size();
        found.length = int32_t(b.size() - 2);
        gBox->tags.m34 = uint8_t(x(0));
        gBox->bits &= uint8_t(~4);
        gBox->narrowToFit(found);
        uint32_t size[2];
        std::memcpy(size, gBox->fontSize, sizeof size);
        answer = hex(size[0]) + "," + hex(size[1]) + "," + hex(gBox->bits);
        return true;
    }
    if (op == "ruinfo") {   // the first game box's user data set (0x003FF924)
        const std::vector<uint8_t> b = words[0] == "-" ? std::vector<uint8_t>() : unhex(words[0]);
        sead::ScopedCurrentHeapSetter current(gHeap);
        auto* s = static_cast<char*>(sead::allocFromCurrentHeap(uint32_t(b.size() + 2), b.size() + 2));
        std::copy(b.begin(), b.end(), s);
        s[b.size()] = s[b.size() + 1] = '\0';
        gBox->setUserInfo(s);
        answer.clear();
        for (const char* p = gBox->userInfo; *p; ++p) {
            char h[3];
            std::snprintf(h, sizeof h, "%02x", uint8_t(*p));
            answer += h;
        }
        if (answer.empty())
            answer = "-";
        return true;
    }
    if (op == "rcolor") {   // the message project's color x(0) (0x00582388); with x(1), the manager without its project
        albw::MsgMgr* const mgr = albw::MsgMgr::sInstance;
        albw::MsgProject* const project = mgr ? mgr->project : nullptr;
        if (words.size() > 1)
            mgr->project = nullptr;
        answer = hex(nw::lyt::projectColor(mgr, int32_t(x(0))));
        if (words.size() > 1)
            mgr->project = project;
        return true;
    }
    if (op == "rring") {   // the archive ring's head set to x(0) and the archives in it to the rest
        albw::Ring0070B898& r = albw::Object70B898::sInstance->ring;
        r.ringHead = int32_t(x(0));
        r.ringCount = int32_t(words.size()) - 1;
        for (int32_t i = 0; i < r.ringCount; ++i)
            r.ringBuffer[(r.ringHead + i) % r.ringSize] = int32_t(x(uint32_t(i) + 1));
        answer = "-";
        return true;
    }
    if (op == "rreuse") {   // made up, for the watch: startup_render.py's 'rreuse' in our heap
        uint8_t *first, *last;
        uint32_t from;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            first = static_cast<uint8_t*>(sead::allocFromCurrentHeap(0x40, 0x40));
            from = uint32_t(sead::Heap::address3ds(first));   // a block given back has none
            std::memset(first, 0, 0x40);   // 0x00110490
            albw::font::freeFirst(first);
            albw::font::freeFirst(sead::allocFromCurrentHeap(0x10, 0x10));
            last = static_cast<uint8_t*>(sead::allocFromCurrentHeap(0x40, 0x40));
        }
        answer = hex(uint32_t(sead::Heap::address3ds(last)) - from);
        // The first block's zeros, still in the last where the heap wrote nothing: its header for what was left after
        // the 0x10 block is at +0x10 to +0x1F.
        BlockImage image;
        auto b = image.block(last);
        for (uint32_t i = 0; i < 0x40; ++i)
            if (i < 0x10 || i >= 0x20)
                b.u8(i, 0);
        blocks = print(image);
        return true;
    }
    if (op == "rfree") {   // a block of 0x10 made in the task's heap and given back through 0x0040411C
        void* blk;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            blk = sead::allocFromCurrentHeap(0x10, 0x10);
        }
        albw::font::freeFirst(blk);
        answer = "-";
        return true;
    }
    if (op == "rpat") {   // bytes of "<name>.bflyt" (with a fifth word a, "<name>.bflan") in archive slot i changed where
                          // it is loaded, at an offset into it
        auto* const r = dynamic_cast<albw::LayoutArchiveResource*>(albw::Object70B898::sInstance->archives[x(0)]);
        std::string path;
        for (size_t i = 0; i + 1 < words[1].size(); i += 2)
            path.push_back(char(std::stoul(words[1].substr(i, 2), nullptr, 16)));
        const bool anim = words.size() > 4 && words[4] == "a";   // an animation, "<name>.bflan"
        path += anim ? ".bflan" : ".bflyt";
        nw::lyt::ResPtr data;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            char* name = static_cast<char*>(sead::allocFromCurrentHeap(uint32_t(path.size() + 1), path.size() + 1));
            std::memcpy(name, path.c_str(), path.size() + 1);
            data = nw::lyt::ResPtr::of(r->accessor.extractor,
                                       r->accessor.getResource(anim ? 0x616E696D : 0x626C7974, name, nullptr));
        }
        const std::string& b = words[3];
        auto* at = const_cast<uint8_t*>(data.bytes(int64_t(x(2)), uint32_t(b.size() / 2), 0));
        for (size_t i = 0; i + 1 < b.size(); i += 2)
            at[i / 2] = uint8_t(std::stoul(b.substr(i, 2), nullptr, 16));
        answer = "-";
        return true;
    }
    if (op == "rlay") {   // a game layout built (0x004045A8) from "<name>.bflyt" of archive slot i (the name's bytes);
        // with c, a control creator given, whose calls are the answer; with f<room>, the heap filled to that room first;
        // with g, the layout singleton's ring its accessor, as the game gives it (0x001673D0)
        // with s<length>.<buffer length>.<text>, a text searcher giving every box that text (its UTF-16 bytes, '-':
        // none) and those two numbers, its calls after the creator's; with p, a plain layout (NintendoWare's, whose boxes
        // have no tag processor and are not laid out as they are built); with o<lines>.<most>.<place>.<2C>.<3C>, made
        // up: after the build each game box (by address) given an owner (0x40 bytes, cleared, those fields, its text the
        // box's), then every text box's commands built (0x00405810) by the UI singleton's second drawer; after them,
        // optionally .<1E>.<1F>.<20>, the tag processor's bytes (1, 1 and 0 as the box makes it); before those, with
        // a, b, l, n and t, each text box's own calls (below)
        auto* const r = dynamic_cast<albw::LayoutArchiveResource*>(albw::Object70B898::sInstance->archives[x(0)]);
        std::string path;
        for (size_t i = 0; i + 1 < words[1].size(); i += 2)
            path.push_back(char(std::stoul(words[1].substr(i, 2), nullptr, 16)));
        path += ".bflyt";
        struct Creator : nw::lyt::ControlCreator {
            std::string calls;
            void createControl(const nw::lyt::ControlSrc& s, nw::lyt::Layout* l) override {
                char line[96];
                std::snprintf(line, sizeof line, "%s%x:%x:%x:%x:%x:%x", calls.empty() ? "" : ",", s.name.address3ds(),
                              s.paneCount, s.animCount, s.paneNames.address3ds(), s.animNames.address3ds(), addr(l));
                calls += line;
            }
        };
        const bool ring = std::find(words.begin() + 2, words.end(), "g") != words.end();
        // The test's searcher: on the original's side an object of a made-up vtable whose slot +8 is a stub the test
        // answers (startup_render.py); with m, the game's own (0x00167E48).
        struct Searcher : nw::lyt::TextSearcher {
            const uint16_t* text = nullptr;
            const uint16_t* textEnd = nullptr;
            uint32_t length = 0, bufferLength = 0;
            std::string calls;
            void searchText(nw::lyt::TextSearchResult* out, const char* id, nw::lyt::Layout* l, nw::lyt::TextBox* box,
                            nw::lyt::Layout* setLayout) override {
                char line[96];
                std::snprintf(line, sizeof line, "%s%x:%x:%x:%x:%x", calls.empty() ? "" : ",",
                              id ? sead::Heap::address3dsOf(id) : 0, addr(l), addr(box), addr(setLayout), out->maxLength);
                calls += line;
                if (!text)
                    return;
                out->text = text;
                out->textEnd = textEnd;
                out->length = length;
                out->bufferLength = bufferLength;
            }
        };
        Creator* creator = nullptr;
        Searcher* searcher = nullptr;
        albw::AppTextSearcher* own = nullptr;
        nw::lyt::ResPtr data;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            char* name = static_cast<char*>(sead::allocFromCurrentHeap(uint32_t(path.size() + 1), path.size() + 1));
            std::memcpy(name, path.c_str(), path.size() + 1);
            if (std::find(words.begin() + 2, words.end(), "c") != words.end())
                creator = new (sead::allocFromCurrentHeap(0x10, sizeof(Creator))) Creator;
            if (std::find(words.begin() + 2, words.end(), "m") != words.end())
                own = new (sead::allocFromCurrentHeap(4, sizeof(albw::AppTextSearcher))) albw::AppTextSearcher;
            for (size_t i = 2; i < words.size(); ++i) {
                if (words[i][0] != 's')
                    continue;
                searcher = new (sead::allocFromCurrentHeap(0x14, sizeof(Searcher))) Searcher;
                const std::string& w = words[i];
                const size_t d1 = w.find('.'), d2 = w.find('.', d1 + 1);
                searcher->length = uint32_t(std::stoul(w.substr(1, d1 - 1), nullptr, 16));
                searcher->bufferLength = uint32_t(std::stoul(w.substr(d1 + 1, d2 - d1 - 1), nullptr, 16));
                const std::string hex = w.substr(d2 + 1);
                if (hex != "-") {
                    const uint32_t n = uint32_t(hex.size() / 2);
                    auto* t = static_cast<uint8_t*>(sead::allocFromCurrentHeap(n, n));
                    for (uint32_t k = 0; k < n; ++k)
                        t[k] = uint8_t(std::stoul(hex.substr(2 * k, 2), nullptr, 16));
                    searcher->text = reinterpret_cast<const uint16_t*>(t);
                    searcher->textEnd = searcher->text + n / 2;
                }
            }
            data = nw::lyt::ResPtr::of(r->accessor.extractor, r->accessor.getResource(0x626C7974, name, nullptr));
        }
        // The drawer the game's boxes build their commands with: what this build writes into it is compared.
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        if (ui) {
            albw::FontDrawerBase& d = ui->drawers77C;
            std::fill(std::begin(d.uniformsWritten), std::end(d.uniformsWritten), false);
            std::fill(std::begin(d.verticesWritten), std::end(d.verticesWritten), false);
            d.commandsBuilt = false;
        }
        // Each loaded archive's fonts: the build may load one through any of them (the ring asks the oldest first).
        std::vector<std::pair<const albw::LayoutArchiveResource*, uint32_t>> fontsBefore;
        for (sead::NamedResource* a : albw::Object70B898::sInstance->archives)
            if (const auto* from = dynamic_cast<const albw::LayoutArchiveResource*>(a))
                fontsBefore.emplace_back(from, from->accessor.fontCount);
        nw::lyt::Layout* lay;
        void* fill = nullptr;   // the block filling the heap (f<room>)
        const bool plain = std::find(words.begin() + 2, words.end(), "p") != words.end();
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            void* mem = sead::allocFromCurrentHeap(nw::lyt::Layout::k3dsSize, sizeof(nw::lyt::GameLayout));
            if (plain)
                lay = new (mem) nw::lyt::Layout;
            else
                lay = new (mem) nw::lyt::GameLayout;
            for (size_t i = 2; i < words.size(); ++i) {   // f<room>: the heap filled to that room first
                if (words[i][0] != 'f')
                    continue;
                const uint32_t want = uint32_t(std::stoul(words[i].substr(1), nullptr, 16));
                const uint32_t room = gHeap->getMaxAllocatableSize(4);
                if (room > want)
                    fill = sead::allocFromHeap(room - want, gHeap, 4, room - want);
            }
            nw::lyt::ResourceAccessor* const from =
                ring ? static_cast<nw::lyt::ResourceAccessor*>(&albw::Object70B898::sInstance->ring) : &r->accessor;
            lay->build(data, from, creator, own ? static_cast<nw::lyt::TextSearcher*>(own) : searcher);
        }
        std::vector<nw::lyt::TextBox*> built;
        if (lay->rootPane)
            layout_build_image::textBoxes(*lay->rootPane, built);
        std::sort(built.begin(), built.end(), [](auto* a, auto* b) { return addr(a) < addr(b); });
        gBox = nullptr;
        for (nw::lyt::TextBox* t : built)
            if (auto* g = dynamic_cast<nw::lyt::GameTextBox*>(t); g && !gBox)
                gBox = g;
        std::vector<const void*> given;   // the strings a t<from>.<text> set
        std::string setAnswers;
        for (size_t i = 2; i < words.size(); ++i) {   // each text box's own calls, in the words' order
            const char k = words[i][0];
            if (k != 'a' && k != 'b' && k != 'l' && k != 'n' && k != 'q' && k != 't')
                continue;
            const std::string rest = words[i].substr(1);
            sead::ScopedCurrentHeapSetter current(gHeap);
            for (nw::lyt::TextBox* t : built) {
                if (k == 'a') {   // a<length>: room for a text (0x00403FE4)
                    t->allocStringBuffer(uint16_t(std::stoul(rest, nullptr, 16)));
                } else if (k == 'q') {   // q<which>.<length>: a, some of its allocations refused (a bit each, in order)
                    struct Refusing final : albw::font::Allocator {
                        albw::font::Allocator* real = albw::font::gAllocators[0];
                        uint32_t which = 0;
                        void* alloc(uint32_t size, uint32_t alignment, std::size_t hostSize) override {
                            const bool no = which & 1;
                            which >>= 1;
                            return no ? nullptr : real->alloc(size, alignment, hostSize);
                        }
                        void free(void* block) override {
                            layout_build_image::givenBack()[block] = addr(block);
                            real->free(block);
                        }
                    } refusing;
                    const std::vector<uint32_t> v = dotted(rest);
                    refusing.which = v[0];
                    albw::font::gAllocators[0] = &refusing;
                    t->allocStringBuffer(uint16_t(v[1]));
                    albw::font::gAllocators[0] = refusing.real;
                } else if (k == 'b') {   // b<bits>: its +0xF4
                    t->bits = uint8_t(std::stoul(rest, nullptr, 16));
                } else if (k == 'l') {   // l<length>: its +0xCC
                    t->bufferLength = uint16_t(std::stoul(rest, nullptr, 16));
                } else if (k == 'n') {   // n: no font
                    t->font = nullptr;
                } else {   // t<from>.<text>: characters set (0x00405A44)
                    const size_t dot = rest.find('.');
                    const std::vector<uint8_t> str = unhex(rest.substr(dot + 1));
                    auto* p = static_cast<uint8_t*>(sead::allocFromCurrentHeap(uint32_t(str.size()), str.size()));
                    std::copy(str.begin(), str.end(), p);
                    given.push_back(p);
                    const auto* u = reinterpret_cast<const uint16_t*>(p);
                    setAnswers += ";" + hex(t->TextBox::setString(u, uint16_t(std::stoul(rest.substr(0, dot), nullptr, 16)),
                                                         uint16_t(str.size() / 2), u + str.size() / 2));
                }
            }
        }
        std::vector<nw::lyt::TagOwner*> owners;
        for (size_t i = 2; i < words.size(); ++i) {   // o<lines>.<most>.<place>.<2C>.<3C>
            if (words[i][0] != 'o')
                continue;
            uint32_t f[8] = {0, 0, 0, 0, 0, 1, 1, 0};
            size_t at = 1;
            for (uint32_t k = 0; k < 8 && at != 0; ++k) {
                const size_t dot = words[i].find('.', at);
                f[k] = uint32_t(std::stoul(words[i].substr(at, dot - at), nullptr, 16));
                at = dot + 1;   // 0 after the last
            }
            for (nw::lyt::TextBox* t : built) {
                auto* g = dynamic_cast<nw::lyt::GameTextBox*>(t);
                if (!g)
                    continue;
                sead::ScopedCurrentHeapSetter current(gHeap);
                auto* ow = new (sead::allocFromCurrentHeap(0x40, sizeof(nw::lyt::TagOwner))) nw::lyt::TagOwner;
                ow->lines = uint16_t(f[0]);
                ow->maxLines = uint16_t(f[1]);
                ow->place = uint16_t(f[2]);
                ow->m2C = int8_t(f[3]);
                ow->idAfter = uint8_t(f[4]);
                ow->text = g->text;
                g->tags.owner = ow;
                g->tags.colorTags = uint8_t(f[5]);
                g->tags.sizeTags = uint8_t(f[6]);
                g->tags.altColor = uint8_t(f[7]);
                owners.push_back(ow);
            }
            for (nw::lyt::TextBox* t : built) {
                t->updateCommands(ui ? &ui->drawers77C : nullptr);
                // a game box's list now holds these commands, not the build's
                auto* g = dynamic_cast<nw::lyt::GameTextBox*>(t);
                if (g && g->commands && g->builtCommandsAt3ds == addr(g->commands) && g->dispBuffer)
                    g->builtCommands.assign(g->commands, g->commands + g->dispBuffer->commandCount);
            }
        }
        gBuiltLayout = lay;
        answer = creator && !creator->calls.empty() ? creator->calls : "-";
        if (searcher)
            answer += ";" + (searcher->calls.empty() ? std::string("-") : searcher->calls);
        answer += setAnswers;
        BlockImage image;
        for (const void* p : given)
            image.block(p);
        layout_build_image::layout(image, *lay,
                                   ring ? addr(albw::Object70B898::sInstance) + 0x54
                                        : addr(r) + albw::LayoutArchiveResource::kAccessorAt);
        // the fonts the build loaded, and their links in their accessor's list (newest first)
        for (const auto& [from, before] : fontsBefore) {
            const nw::lyt::ListLink* const list = &from->accessor.fonts;
            const uint32_t list3ds = addr(from) + albw::LayoutArchiveResource::kAccessorAt + 0x28;
            auto at = [&](const nw::lyt::ListLink* x) { return x == list ? list3ds : sead::Heap::address3ds(x); };
            const nw::lyt::ListLink* l = list->next;
            for (uint32_t i = before; i < from->accessor.fontCount; ++i, l = l->next) {
                const auto* f = reinterpret_cast<const nw::lyt::FontRefLink*>(l);
                auto b = image.block(f);
                b.u32(0, at(f->link.prev));
                b.u32(4, at(f->link.next));
                b.bytes(8, f->name, f->nameLength + 1);
                b.u32(0x88, f->font ? sead::Heap::address3dsOf(f->font) : 0);
                b.u8(0x8C, f->own);
                if (f->own && f->font)
                    e_image::resFont(image, *static_cast<const nw::font::ResFont*>(f->font));
            }
        }
        if (ui && ui->drawers77C.commandsBuilt)
            game_ui_image::drawerBuild(image.at(addr(ui) + 0x77C), ui->drawers77C);
        layout_build_image::leftInGivenBack(image, *lay);
        for (const nw::lyt::TagOwner* ow : owners)
            layout_build_image::tagOwner(image, *ow);
        if (fill)
            image.block(fill);
        blocks = print(image);
        return true;
    }
    if (op == "rzwdraw") {   // the last window's slot +0x10, between the drawer's begin and end (startup_first.py)
        constexpr uint32_t kWindowCommands = 0x18000;
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        albw::MessageWindow& w = *first_ops::gWindow;
        albw::LayoutHolder& holder = *w.m1C;
        nw::lyt::GameLayout* const layout = holder.layout;
        clearKinds(*layout);
        sead::ScopedCurrentHeapSetter current(gHeap);
        auto* const buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(kWindowCommands, kWindowCommands));
        std::memset(buffer, 0, kWindowCommands);
        clearRows(ui->drawers20);
        layout->calculateMtx(ui->matrices, true);
        std::memcpy(ui->matrices.m04, ui->m169C[2][0], sizeof ui->matrices.m04);   // 0x001150B0
        albw::gUiCommands = ui->drawers20.begin(buffer, ui->matrices, 0);
        std::vector<std::pair<albw::UiNode*, uint32_t>> kids;
        for (sead::ListNode* l = w.m48.front(); l != w.m48.end(); l = l->next) {
            albw::UiNode* const k = static_cast<albw::UiNodeLink*>(l)->owner;
            kids.push_back({k, k->m18});
            k->m18 = x(1);
        }
        const uint32_t flags = w.m18;
        const auto kept = holder.m10;
        w.m18 = x(0);
        holder.m10 = decltype(holder.m10)(x(2));
        if (x(3) == 1)
            holder.layout = nullptr;
        if (x(3) == 2)
            w.m1C = nullptr;
        static_cast<albw::UiNode&>(w).draw(ui->drawers20, ui->matrices);
        w.m1C = &holder;
        holder.layout = layout;
        holder.m10 = kept;
        w.m18 = flags;
        for (auto& k : kids)
            k.first->m18 = k.second;
        uint32_t* const at = ui->drawers20.end(albw::gUiCommands, ui->matrices, 0);
        albw::gUiCommands = nullptr;
        const uint32_t bytes = uint32_t(at - buffer) * 4;
        answer = hex(bytes) + drawingState(*ui, *layout);
        BlockImage image;
        image.block(buffer).bytes(0, buffer, bytes);
        blocks = print(image);
        return true;
    }
    // What the next commands tell our renderer, and the check of it against them when they are written (told_ops.h).
    static std::unique_ptr<ToldCheck> told;
    auto startTold = [&] { told = std::make_unique<ToldCheck>(); };
    auto endTold = [&](const uint32_t* from, const uint32_t* end) {
        std::vector<const nw::lyt::Pane*> todo{gBuiltLayout ? gBuiltLayout->rootPane : nullptr};
        while (!todo.empty()) {
            const nw::lyt::Pane* const p = todo.back();
            todo.pop_back();
            if (!p)
                continue;
            if (const auto* t = dynamic_cast<const nw::lyt::TextBox*>(p))
                if (t->dispBuffer)
                    told->list(t->dispBuffer->commands);
            for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
                todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
        }
        told->finish(from, end, answer);
        told->bytes(answer);
    };
    if (op == "rltoldfiles") {   // the lists in the model files there are (ours alone)
        answer = fileLists();
        return true;
    }
    if (op == "rltoldlists") {   // every list told of, against its words (ours alone)
        answer = checkLists();
        // the lists the start-up makes once, by name: "-" before one no one told of
        const auto named = [&](const char* name, const albw_gfx::record::Place& p) {
            if (p.bytes || p.address)
                answer += std::string(toldAt(p) ? " " : " -") + name;
        };
        const auto at = [](const uint32_t* block) { return sead::Heap::address3dsOf(block); };
        if (const auto* const r = albw::display::RenderSingleton::sInstance) {
            named("render-fixed", r->fixedListVram);
            named("render-state", r->stateListVram);
            named("render-depth", at(r->depthList.block));
            named("render-mask", at(r->maskList.block));
        }
        if (const auto* const s = albw::display::ShaderHolder::sInstance) {
            named("shaders-fixed", s->fixedList.vram);
            for (const auto& list : s->shaderLists)
                named("shader", list.vram);
        }
        if (const auto* const h = albw::display::Holder2C3034::sInstance)
            named("views-fixed", at(h->commands));
        if (const auto* const task = sead::TaskRender::sInstance)
            for (const auto* const v : {task->m1B0, task->m1B4})
                if (v)
                    named("viewport", v->commandsVram);
        if (const auto* const app = dynamic_cast<const albw::AppFramework*>(fw))
            for (const auto& screen : app->m16C)
                named("screen", static_cast<const void*>(screen.buffer));
        if (const auto* const ui = albw::Object70B800::sInstance)
            for (const auto& list : ui->m182C)
                named("interface", static_cast<const void*>(list.commands));
        if (gLights && gLights->commands)   // the last "rlbuf"'s
            named("lights", albw_ctr::le32(gLights->commands + 0x0C));
        return true;
    }
    if (op == "rltoldfrom") {   // from here on
        startTold();
        watch().calls = watch().open = 0;
        watch().kept = true;
        return true;
    }
    if (op == "rltolddone") {   // what was closed since is a frame of its own, and its settings are let go: only what is still open is left
        recorder().end_frame();
        recorder().forget_settings();
        return true;
    }
    if (op == "rltoldagain") {   // a pane and a text made, asked about twice, and made again in the same place: whether each number is another's
        // the pane's block is whatever the first archive starts with: only which pane it is counts here
        const auto& archive = dynamic_cast<albw::LayoutArchiveResource&>(*albw::Object70B898::sInstance->archives[x(0)]);
        alignas(nw::lyt::Pane) unsigned char place[sizeof(nw::lyt::Pane)];
        std::vector<std::max_align_t> text(nw::font::DispStringBuffer::hostSize(4) / sizeof(std::max_align_t) + 1);
        uint32_t panes[4], texts[4];
        for (int i = 0; i < 4; i += 2) {
            nw::lyt::Pane* const p = new (place) nw::lyt::Pane(nw::lyt::ResPtr(&archive.accessor.extractor, 0), {});
            const auto* const t = nw::font::DispStringBuffer::make(text.data(), 4, nullptr, 0);
            for (int k = 0; k < 2; ++k) {
                panes[i + k] = recorder().object(p);
                texts[i + k] = recorder().object(t);
            }
            p->~Pane();
        }
        answer = std::string(panes[0] == panes[1] && texts[0] == texts[1] ? "kept" : "lost") + (panes[2] != panes[0] ? " new" : " old") + (texts[2] != texts[0] ? " new" : " old");
        return true;
    }
    if (op == "rltoldfreed") {   // lists and bytes told of in a block, and what is left once it is let go in this way: calls not told, and the bytes (ours alone)
        using namespace albw_gfx::record;
        static const uint8_t kBytes[16] = {};
        const std::string how = words.at(0);
        auto* const gx = albw::GxAllocator::sInstance;
        sead::Heap* const heap = how == "frame" ? static_cast<sead::Heap*>(sead::FrameHeap::create(0x1000, "told", gHeap, 1, false))
                                                : sead::ExpHeap::create(0x1000, "told", gHeap, 1, false);
        const bool vram = how.compare(0, 4, "vram") == 0;
        const uint32_t cursor = vram ? (how == "vram" ? gx->currentA : gx->currentB)->cursor : 0;
        uint8_t* const block = vram ? nullptr : static_cast<uint8_t*>(heap->tryAlloc(0x40, 4, 0x40));
        const auto take = [&] { return how == "vram" ? gx->allocateVram(0x40, 0x10, 0) : gx->allocate(nn::gx::kAreaVramB, 0x105, 1, 0x40); };
        const uint32_t at = vram ? take() : sead::Heap::address3ds(block), physical = nn::gx::virtualToPhysical(at);
        // the first and the last word of it, by both kinds of place, and of the block after it nothing
        uint8_t* const after = vram ? nullptr : static_cast<uint8_t*>(heap->tryAlloc(0x40, 4, 0x40));
        std::vector<Place> places = {at, at + 0x3C};
        if (block)
            places.insert(places.end(), {Place(block), Place(block + 0x3C)});
        const Place beside = after ? Place(sead::Heap::address3ds(after)) : Place(at + 0x40);
        for (const Place& p : places) {
            tell_list_begins();
            tell_list_ends(p);
        }
        tell_list_begins();
        tell_list_ends(beside);
        tell_changed(block ? block : kBytes, physical, 0x10);
        recorder().take_changed();
        if (how == "free") {
            heap->free(block);
        } else if (how == "emptied" || how == "frame") {
            heap->freeAll();
        } else if (how == "destroyed") {
            heap->destroy();
        } else if (how == "cut") {
            heap->resizeBack(block, 0x20);
        } else if (how == "front") {
            heap->resizeFront(block, 0x20);
        } else if (vram) {
            (how == "vram" ? gx->currentA : gx->currentB)->cursor = cursor;
            take();
        } else if (how == "untold") {   // another list made there, which isn't told whole
            for (const Place& p : places) {
                tell_list_begins();
                tell_list_dropped(p);
            }
        }
        const auto missed = [](const Place& p) {
            tell_call(p);
            recorder().close();
            return recorder().end_frame().lists_not_told;
        };
        answer.clear();
        for (const Place& p : places)
            answer += missed(p) ? "missed " : "played ";
        answer += missed(beside) ? "beside missed" : "beside played";
        answer += recorder().bytes(physical) ? ", bytes" : ", no bytes";
        answer += recorder().take_changed().empty() ? "" : ", told so";
        if (how != "destroyed")
            heap->destroy();
        watch().forget_list(beside);
        return true;
    }
    if (op == "rltoldstate") {   // the screen's buffers and the depth test as told of since "rltoldfrom", "-" for what wasn't (ours alone)
        std::string same;
        told->finish(nullptr, nullptr, same);
        const albw_gfx::record::State& s = std::get<albw_gfx::record::Drawn>(told->frame.events.back()).state;
        using S = albw_gfx::record::State;
        answer = s.known[S::kColorBuffer] ? "color " + hex(s.color_buffer.address) + "." + hex(uint32_t(s.color_buffer.format)) : "-";
        answer += s.known[S::kDepthBuffer] ? " depth " + hex(s.depth_buffer.address) + "." + hex(s.depth_buffer.bits) + "." + hex(s.depth_buffer.stencil) : " -";
        answer += s.known[S::kTargetSize] ? " size " + hex(s.target_size.width) + "." + hex(s.target_size.height) : " -";
        answer += s.known[S::kDepthTest] ? " test " + hex(s.depth.on) + "." + hex(uint32_t(s.depth.pass)) + "." + hex(s.depth.write_depth) : " -";
        answer += (watch().open ? " open " + hex(watch().open) : "") + " calls " + hex(watch().calls) + "." + hex(told->frame.lists_not_told) + " settings " + hex(uint32_t(s.known.count() + s.known_rows[0].count() + s.known_rows[1].count()));
        return true;
    }
    if (op == "rltold") {   // what the last drawing told our renderer, in words; 1: each piece with the record's own number (ours alone)
        answer = told ? describe(told->frame, x(0) != 0) : "nothing";
        return true;
    }
    if (op == "rpl" && words.at(0) == "each") {   // what startup_play_screen.py says
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        albw::UiTextDrawer& d = ui->drawers20;
        const albw::PartsBatch& batch = *play_screen_ops::gScreen->hearts->fullOnes;
        nw::lyt::Picture* picture = nullptr;
        for (nw::lyt::Pane* p = batch.first; !picture; p = nw::lyt::firstChild(*p))
            picture = dynamic_cast<nw::lyt::Picture*>(p);
        uint32_t* buffer;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(0x4000, 0x4000));
        }
        std::memset(buffer, 0, 0x4000);
        startTold();
        d.vertexCount() = uint8_t(x(1));
        d.colorRow = uint8_t(x(2));
        d.colorRowFlushed = uint8_t(x(3));
        d.texRow = uint8_t(x(4));
        d.texRowFlushed = uint8_t(x(5));
        uint32_t* const at = d.pictureOfEach(buffer, *picture, batch, 0, ui->matrices);
        const uint32_t bytes = uint32_t(at - buffer) * 4;
        answer = hex(bytes);
        for (uint8_t b : {d.vertexCount(), d.colorRow, d.colorRowFlushed, d.texRow, d.texRowFlushed})
            answer += "," + hex(b);
        endTold(buffer, at);
        BlockImage image;
        image.block(buffer).bytes(0, buffer, bytes);
        blocks = print(image);
        return true;
    }
    if (op == "rldraw") {   // the layout the last 'rlay' built drawn with the interface object's first drawer and draw
        // info: the bytes of commands, then what drawingState gives; the commands. Words: 1 to force every matrix; the draw
        // info's flags (+0xC4), its scale (+0xA4) then 1.5 by 0.75; the options of the drawer's begin and end; 1 to give
        // each pane with flag 0x20 the projection's first three rows as its matrix; 1 to take the pictures' materials away, 2 or 3 to
        // give their first or second texture map the format 1, which no texture of the game has; 4 to take the windows'
        // frames' materials away, 6 all but the first's, 5 their contents'; 7 or 8 to set the parts' +0xC0 or +0xC1, 9
        // or 10 the same once the matrices are made; b to mark the pictures' materials as having projected rows, their
        // generators' kinds changed to 3, then too
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        uint32_t *buffer, *at;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(kDrawCommands, kDrawCommands));
            std::memset(buffer, 0, kDrawCommands);
            clearRows(ui->drawers20);
            startTold();
            if (words.size() > 1) {
                ui->matrices.mC4 = (ui->matrices.mC4 & ~0xFFu) | x(1);
                ui->matrices.mA4 = 1.5f;
                ui->matrices.mA8 = 0.75f;
            }
            clearKinds(*gBuiltLayout);
            if (x(4) && x(4) < 9)
                changeMaterials(*gBuiltLayout, x(4));
            if (x(3))
                giveMatrices(*gBuiltLayout, ui->m169C[2][0]);
            gBuiltLayout->calculateMtx(ui->matrices, x(0) != 0);
            if (x(4) >= 9)
                changeMaterials(*gBuiltLayout, x(4));
            std::memcpy(ui->matrices.m04, ui->m169C[2][0], sizeof ui->matrices.m04);   // 0x001150B0
            at = ui->drawers20.begin(buffer, ui->matrices, x(2));
            at = ui->drawers20.draw(at, gBuiltLayout, ui->matrices);
            at = ui->drawers20.end(at, ui->matrices, x(2));
        }
        const uint32_t bytes = uint32_t(at - buffer) * 4;
        answer = hex(bytes) + drawingState(*ui, *gBuiltLayout);
        endTold(buffer, at);
        BlockImage image;
        image.block(buffer).bytes(0, buffer, bytes);
        blocks = print(image);
        return true;
    }
    if (op == "rldframe") {   // a frame function called by itself on the last layout's first window, from counts no layout
        // leaves: the window drawn whole first, so that its settings are sent, then words the function (0 0x00402470, 1
        // 0x0040279C, 2 0x00403694, 3 0x00403A38, 4 0x00403BEC), the window's number of frames, the rectangles waiting,
        // the matrix and the texture rows in use (all of them sent), and with a seventh the texture rows a rectangle has
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        albw::UiTextDrawer& d = ui->drawers20;
        nw::lyt::Window* window = nullptr;
        std::vector<nw::lyt::Pane*> todo{gBuiltLayout->rootPane};
        while (!window) {
            nw::lyt::Pane* const p = todo.back();
            todo.pop_back();
            window = dynamic_cast<nw::lyt::Window*>(p);
            for (nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
                todo.push_back(static_cast<nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
        }
        static const uint32_t kBeside[2] = {0x403, 0x503}, kByThemselves[2] = {0xC13, 0x503};   // 0x006F8210, 0x006F8230
        static const float kCorner[2] = {-10.0f, 5.5f}, kFrame[4] = {16.0f, 12.0f, 8.0f, 20.0f};
        uint32_t *buffer, *at;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(kDrawCommands, kDrawCommands));
            std::memset(buffer, 0, kDrawCommands);
            clearRows(d);
            clearKinds(*gBuiltLayout);
            gBuiltLayout->calculateMtx(ui->matrices, false);
            startTold();
            at = d.begin(buffer, ui->matrices, 0);
            at = d.window(at, *window, ui->matrices);
            const uint8_t frames = window->frameNum;
            window->frameNum = uint8_t(x(1));
            d.vertexCount() = uint8_t(x(2));
            d.colorRow = d.colorRowFlushed = uint8_t(x(3));
            d.texRow = d.texRowFlushed = uint8_t(x(4));
            if (words.size() > 5)
                d.m61C[2] = x(5);
            const albw::Object70B800Matrices& info = ui->matrices;
            switch (x(0)) {
            case 0: at = d.borderOfOne(at, *window, info, kCorner, kFrame); break;
            case 1: at = d.borderOfFour(at, *window, info, kCorner, kFrame); break;
            case 2: at = d.sidesOfOne(at, *window, info, kCorner, kFrame, kBeside); break;
            case 3: at = d.sidesOfOne(at, *window, info, kCorner, kFrame, kByThemselves); break;
            default: at = d.sidesOfTwo(at, *window, info, kCorner, kFrame); break;
            }
            window->frameNum = frames;
            answer = hex(uint32_t(at - buffer) * 4) + "," + hex(d.vertexCount()) + "," + hex(d.colorRow) + "," + hex(d.texRow);
            at = d.end(at, ui->matrices, 0);
        }
        const uint32_t bytes = uint32_t(at - buffer) * 4;
        answer += drawingState(*ui, *gBuiltLayout);
        endTold(buffer, at);
        BlockImage image;
        image.block(buffer).bytes(0, buffer, bytes);
        blocks = print(image);
        return true;
    }
    if (op == "rlwmat") {   // each window of the last layout asked how many materials it has (slot +0x24) and for each by
        // number (slot +0x28), one past them, and 0x100 and 0x101: the numbers and the materials' addresses
        answer.clear();
        std::vector<const nw::lyt::Pane*> todo{gBuiltLayout ? gBuiltLayout->rootPane : nullptr};
        while (!todo.empty()) {
            const nw::lyt::Pane* const p = todo.back();
            todo.pop_back();
            if (dynamic_cast<const nw::lyt::Window*>(p)) {
                const uint32_t n = p->getMaterialNum();
                answer += ";" + hex(n);
                for (uint32_t i = 0; i < n + 3; ++i)
                    answer += "," + hex(addr(p->getMaterial(i <= n ? i : 0x100 + i - n - 1)));
            }
            for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
                todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
        }
        return true;
    }
    if (op == "rldrawer") {   // the first drawer alone, from counts no layout leaves it at: words the rectangles waiting,
        // the matrix rows and those sent, the texture rows and those sent, and the vertices' address, twice over: room
        // asked for (words 6 to 9: rectangles, matrix rows, texture rows, 1 to start the matrix rows again), then what
        // waits sent; and the corner colors with none given. Each part's bytes of commands, the counts after; the commands
        albw::UiTextDrawer& d = albw::Object70B800::sInstance->drawers20;
        const uint32_t addressWas = d.rect.vertexAddress;
        uint32_t* buffer;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(kAloneCommands, kAloneCommands));
        }
        std::memset(buffer, 0, kAloneCommands);
        uint32_t* at = buffer;
        startTold();
        for (uint32_t part = 0; part < 2; ++part) {
            for (uint32_t i = 0; i < 4 * (d.kVertices + d.kUniforms); ++i)
                (i < 4 * d.kVertices ? d.vertices[i / 4] : d.uniforms[i / 4 - d.kVertices])[i % 4] = float(i);
            d.vertexCount() = uint8_t(x(0));
            d.colorRow = uint8_t(x(1));
            d.colorRowFlushed = uint8_t(x(2));
            d.texRow = uint8_t(x(3));
            d.texRowFlushed = uint8_t(x(4));
            d.rect.vertexAddress = x(5);
            at = part ? d.drawIfWaiting(at) : d.reserve(at, x(6), x(7), x(8), x(9) != 0);
            answer = (part ? answer + ";" : "") + hex(uint32_t(at - buffer) * 4);
            for (uint8_t b : {d.vertexCount(), d.colorRow, d.colorRowFlushed, d.texRow, d.texRowFlushed})
                answer += "," + hex(b);
        }
        d.cornerColors(nullptr, 0x80);
        answer += ";" + hex(albw_f32_bits(d.m5FC[3]));
        d.vertexCount() = 0;
        d.rect.vertexAddress = addressWas;
        endTold(buffer, at);
        BlockImage image;
        image.block(buffer).bytes(0, buffer, uint32_t(at - buffer) * 4);
        blocks = print(image);
        return true;
    }
    // The last layout's first text box, as the panes are gone through.
    auto firstTextBox = [&] {
        std::vector<nw::lyt::Pane*> todo{gBuiltLayout->rootPane};
        while (!todo.empty()) {
            nw::lyt::Pane* const p = todo.back();
            todo.pop_back();
            if (auto* t = dynamic_cast<nw::lyt::TextBox*>(p))
                return t;
            for (const nw::lyt::ListLink* l = p->children.prev; l != &p->children; l = l->prev)
                todo.push_back(static_cast<const nw::lyt::ItemLink<nw::lyt::Pane>*>(l)->owner);
        }
        return static_cast<nw::lyt::TextBox*>(nullptr);
    };
    if (op == "rtbox") {   // that box changed: startup_render.py has the words
        nw::lyt::TextBox* const t = firstTextBox();
        for (const std::string& w : words) {
            if (w == "c")
                t->bits |= 4;
            else if (w == "l")
                t->textLength = 0;
            else if (w == "f")
                t->font = nullptr;
            else if (w == "m")
                t->material = nullptr;
            else if (w == "b")
                t->dispBuffer = nullptr;
        }
        answer = "-";
        return true;
    }
    if (op == "rtmat") {   // that box's materials: how many, and whether there is a first and a second
        const nw::lyt::TextBox* const t = firstTextBox();
        answer = hex(t->getMaterialNum()) + "," + hex(t->getMaterial(0) ? 1 : 0) + "," + hex(t->getMaterial(1) ? 1 : 0);
        return true;
    }
    if (op == "rpad") {   // zeros after a piece of commands x(0) bytes long, over ones
        sead::ScopedCurrentHeapSetter current(gHeap);
        auto* const buffer = static_cast<uint32_t*>(sead::allocFromCurrentHeap(0x10, 0x10));
        std::memset(buffer, 0xFF, 0x10);
        const uint32_t n = uint32_t(nn::gx::padList(buffer, x(0)) - buffer);
        answer = hex(4 * n);
        BlockImage image;
        image.block(buffer).bytes(0, buffer, 4 * n);
        blocks = print(image);
        return true;
    }
    if (op == "rplace") {   // where a text goes in an area (0x00569264): its position, the area's two floats, 1 to round up
        nw::lyt::TextBox* const t = firstTextBox();
        const uint8_t was = t->textPosition;
        const float area[2] = {albw_f32_from_bits(x(1)), albw_f32_from_bits(x(2))};
        float out[2];
        t->textPosition = uint8_t(x(0));
        t->placeInBox(out, area, x(3) != 0);
        t->textPosition = was;
        answer = hex(albw_f32_bits(out[0])) + "," + hex(albw_f32_bits(out[1]));
        return true;
    }
    if (op == "rtdraw") {   // a laid-out text drawn alone (0x0041F970; startup_render.py has the words)
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        albw::UiTextDrawer& d = ui->drawers20;
        nw::font::DispStringBuffer* const b = firstTextBox()->dispBuffer;
        const nw::font::DispStringBuffer was = *b;
        const float* const view = ui->m169C[2][0];
        albw::TextDrawParams p;
        p.buffer = b;
        for (uint32_t i = 0; i < 4; ++i) {
            p.black[i] = 0.125f * float(i);
            p.white[i] = 1.0f - 0.0625f * float(i);
            p.shadowBlack[i] = 0.25f * float(i);
            p.shadowWhite[i] = 0.5f + 0.1f * float(i);
        }
        uint32_t given[2];
        static albw::CommandCalls::List list;
        uint32_t times = 1;
        uint32_t *buffer, *at;
        sead::ScopedCurrentHeapSetter current(gHeap);
        buffer = at = static_cast<uint32_t*>(sead::allocFromCurrentHeap(kTextCommands, kTextCommands));
        std::memset(buffer, 0, kTextCommands);
        for (const std::string& w : words) {
            const uint32_t v = w.size() > 1 ? uint32_t(std::stoul(w.substr(1), nullptr, 16)) : 0;
            switch (w[0]) {
            case 'P': p.projection = view; break;
            case 'M': p.matrix = view; break;
            case 'S': p.second = view + 4; break;
            case 'c': given[0] = v; given[1] = ~v; p.colors = given; break;
            case 'b': p.bits = v; break;
            case 'f': b->m07 = uint8_t(v); break;
            case 'k': b->m14 = b->commands + v; break;
            case 'n': b->commands = nullptr; break;
            case 'x': b->charCount = 0; break;
            case 'X': p.buffer = nullptr; break;
            case 't': times = v; break;
            case 'a': at = buffer + v; break;
            case 'l': list = {buffer + v, buffer, buffer, nullptr, 0}; d.calls.list = &list; break;
            }
        }
        const uint32_t* const from = at;
        // Two starts the game never makes, whose words no GPU reads as commands: at an odd word, and a list called from its middle.
        const bool readable = !((at - buffer) & 1) && (!(b->m07 & 4) || b->m14 == b->commands);
        startTold();
        for (uint32_t i = 0; i < times; ++i)
            at = albw::drawText(d, at, p);
        auto place = [](const void* q) { return "," + hex(sead::Heap::address3dsOf(q)); };
        answer = hex(uint32_t(at - from) * 4) + place(d.calls.first) + place(d.calls.piece) + place(d.calls.lengthSlot);
        if (d.calls.list)
            answer += ";" + place(list.end) + place(list.start) + place(list.piece) + place(list.lengthSlot) + "," + hex(list.firstBytes);
        d.calls = {};
        b->m07 = was.m07;
        b->m14 = was.m14;
        b->commands = was.commands;
        b->charCount = was.charCount;
        answer += drawingState(*ui, *gBuiltLayout);
        if (readable)
            endTold(from, at);
        BlockImage image;
        image.block(buffer).bytes(uint32_t(from - buffer) * 4, from, uint32_t(at - from) * 4);
        blocks = print(image);
        return true;
    }
    if (op == "rldrawg") {   // what the drawing refuses: no commands, a draw info not begun, no commands to end, and a
        // layout with no panes; then drawingState
        albw::Object70B800* const ui = albw::Object70B800::sInstance;
        uint32_t word = 0;
        const bool none = !ui->drawers20.draw(nullptr, gBuiltLayout, ui->matrices);
        const bool notBegun = ui->drawers20.draw(&word, gBuiltLayout, ui->matrices) == &word;
        const bool noEnd = !ui->drawers20.end(nullptr, ui->matrices, 0);
        nw::lyt::Pane* const root = gBuiltLayout->rootPane;
        gBuiltLayout->rootPane = nullptr;
        gBuiltLayout->calculateMtx(ui->matrices, true);
        ui->matrices.mC0 = &ui->drawers20;
        const bool noPanes = ui->drawers20.draw(&word, gBuiltLayout, ui->matrices) == &word;
        ui->matrices.mC0 = nullptr;
        gBuiltLayout->rootPane = root;
        answer = hex(none) + hex(notBegun) + hex(noEnd) + hex(noPanes) + drawingState(*ui, *gBuiltLayout);
        return true;
    }
    // The layout archive resource 'rtex' and 'rtmax' work on: Lyt_Common's, or with c the last one 'rcre' made.
    static albw::LayoutArchiveResource* sMade = nullptr;
    static const uint8_t* sMadeFile = nullptr;   // what it was created from
    static uint32_t sMadeSize = 0;
    auto archiveFor = [&](uint32_t c) {
        return c ? sMade : dynamic_cast<albw::LayoutArchiveResource*>(albw::Object70B898::sInstance->archives[2]);
    };
    if (op == "rtex") {   // a texture added by name (0x0026E810); the name's bytes ("-": none); with c, to rcre's
        albw::LayoutArchiveResource* const r = archiveFor(x(1));
        std::string text;
        for (size_t i = 0; words[0] != "-" && i + 1 < words[0].size(); i += 2)
            text.push_back(char(std::stoul(words[0].substr(i, 2), nullptr, 16)));
        char* name;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            name = static_cast<char*>(sead::allocFromCurrentHeap(uint32_t(text.size() + 1), text.size() + 1));
        }
        std::memcpy(name, text.c_str(), text.size() + 1);
        const std::size_t from = r->accessor.holders.size();
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            r->accessor.addTexture(name);
        }
        BlockImage image;
        layout_image::archiveResource(image, *r, from, false, false);
        blocks = print(image);
        return true;
    }
    if (op == "rtmax") {   // the limit of the texture tree set (its +0x10); with c, rcre's
        archiveFor(x(1))->accessor.textures.most = int32_t(x(0));
        return true;
    }
    if (op == "rtlong") {   // made up: the key of the texture tree's root n L's, and a name alike as far as that is counted
        const uint32_t n = x(0);
        nw::lyt::LayoutResourceAccessor& a = archiveFor(0)->accessor;
        auto* const node = a.textures.root;
        char *key, *name;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            key = static_cast<char*>(sead::allocFromCurrentHeap(n + 1, n + 1));
            name = static_cast<char*>(sead::allocFromCurrentHeap(n + 1, n + 1));
        }
        std::memset(key, 'L', n);
        key[n] = '\0';
        std::memcpy(name, key, n + 1);
        if (n > sead::SafeString::kMaximumLength)
            name[sead::SafeString::kMaximumLength] = 'M';   // past the last character compared
        const char* const hadKey = node->key;
        auto* const hadValue = node->value;
        node->key = key;
        if (words.size() > 2 && words[2] == "s")
            name = key;
        if (words[1] == "g") {   // the name looked up (0x0026EA80)
            answer = a.getTexture(name, nullptr) == hadValue ? "1" : "0";
        } else {   // added to the tree full (0x0026E810): the node of its name takes the new texture
            const int32_t most = a.textures.most;
            a.textures.most = a.textures.count;
            {
                sead::ScopedCurrentHeapSetter current(gHeap);
                a.addTexture(name);
            }
            answer = std::string(node->value != hadValue ? "1," : "0,") + hex(uint32_t(a.textures.count));
            a.textures.most = most;
        }
        node->key = hadKey;
        node->value = hadValue;
        return true;
    }
    if (op == "rmpage") {   // a menu page made (0x00494CF8) with a name of n letters: the name it holds
        const std::string given(x(0), 'p');
        sead::ScopedCurrentHeapSetter current(gHeap);
        void* const block = sead::allocFromCurrentHeap(0x84, sizeof(albw::MenuPage));
        auto* const page = new (block) albw::MenuPage(sead::Heap::address3ds(block), nullptr,
                                                      sead::SafeString(given.c_str()));
        answer = page->name.cstr();
        return true;
    }
    if (op == "rsapp") {   // 0x00689928: a string of room d (10 or 48000) holding n letters, one of m, k of them asked
        static sead::FixedSafeString<0x10> little;
        static sead::FixedSafeString<0x48000> big, from;
        const uint32_t room = x(0), held = x(1), more = x(2);
        std::memset(from.buffer, 's', more);
        from.buffer[more] = '\0';
        auto run = [&](auto& to) {
            std::memset(to.buffer, 0, sizeof to.buffer);
            std::memset(to.buffer, 'd', held);
            const int32_t got = to.append(from, int32_t(x(3)));
            const std::string made(to.buffer, strnlen(to.buffer, sizeof to.buffer));
            answer = hex(uint32_t(got)) + "," + hex(uint32_t(made.size())) + "," +
                     made.substr(made.size() > 40 ? made.size() - 40 : 0);
        };
        if (room == 0x10)
            run(little);
        else
            run(big);
        return true;
    }
    if (op == "rcmp") {   // two keys compared (0x0069190C) up to n: 'a' alike as far as counted, 'd' apart at their
                          // second character, 's' one text
        static std::string a, b;
        a.assign(sead::SafeString::kMaximumLength + 1, 'L');
        b = a;
        if (words[0] == "d")
            b[1] = 'M';
        else
            b.back() = 'M';
        answer = std::to_string(sead::compareKeys(a.c_str(), words[0] == "s" ? a.c_str() : b.c_str(), int32_t(x(1))));
        return true;
    }
    if (op == "rtred") {   // made up: the color of the node of a key, in rtree's tree, or with c in rcre's textures'
        auto color = [&](auto& map) {
            for (int32_t i = 0; i < map.count; ++i)
                if (words[0] == map.nodes[i].keyBuffer)
                    map.nodes[i].red = uint8_t(x(1));
        };
        if (words.size() > 2)
            color(sMade->accessor.textures);
        else if (gFlowTree)
            color(*gFlowTree);
        else
            color(*gTextTree);
        return true;
    }
    if (op == "rattach") {   // rcre's accessor attached to its archive again (0x003FF1AC) with the root given
        std::string text;
        for (size_t i = 0; i + 1 < words[0].size(); i += 2)
            text.push_back(char(std::stoul(words[0].substr(i, 2), nullptr, 16)));
        {
            sead::ScopedCurrentHeapSetter current(gHeap);   // the original's side has the text in the heap
            sead::allocFromCurrentHeap(uint32_t(text.size() + 1), text.size() + 1);
        }
        answer = hex(sMade->accessor.attach(sMadeFile, sMadeSize, text.c_str()));
        BlockImage image;
        layout_image::archiveResource(image, *sMade, sMade->accessor.holders.size(), false, false);
        blocks = print(image);
        return true;
    }
    if (op == "rregf") {   // the layout archives' factory registered again (0x0048B8B8) under the name given
        sead::ResourceFactory& f = albw::Object70B898::sInstance->factory;
        sead::ResourceMgr* const mgr = sead::ResourceMgr::sInstance;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            sead::allocFromCurrentHeap(uint32_t(words[0].size() + 9), words[0].size() + 9);
        }
        mgr->registerFactory(&f, sead::SafeString(words[0].c_str()));
        answer = std::string(f.ext.cstr()) + "," + std::to_string(mgr->factories.count) + "," +
                 std::to_string(mgr->factories.startEnd.prev == &f.listNode);
        return true;
    }
    if (op == "rcre") {   // a resource made by the archive factory (0x006892D0) and created (0x0023288C) from the bytes
        // given ("-": none; "null": no archive at all), copied into the task's heap; with h, created in the task's heap;
        // with k, the heap then filled to leave k bytes
        albw::Object70B898* const o = albw::Object70B898::sInstance;
        std::vector<uint8_t> bytes;
        const bool none = words[0] == "null";
        for (size_t i = 0; !none && words[0] != "-" && i + 1 < words[0].size(); i += 2)
            bytes.push_back(uint8_t(std::stoul(words[0].substr(i, 2), nullptr, 16)));
        const uint32_t n = uint32_t(bytes.size());
        uint8_t* file = nullptr;
        if (!none) {
            sead::ScopedCurrentHeapSetter current(gHeap);
            file = static_cast<uint8_t*>(sead::allocFromCurrentHeap(n ? n : 1, n ? n : 1));
        }
        if (n)
            std::memcpy(file, bytes.data(), n);
        if (words.size() > 2) {   // as 'rfill'
            const uint32_t room = gHeap->getMaxAllocatableSize(4);
            if (room > x(2))
                sead::allocFromHeap(room - x(2), gHeap, 4, room - x(2));
        }
        sead::LoadedResource* made;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            made = o->factory.newResource_(gHeap, 0x80);
            if (made)
                made->create_(file, n, x(1) ? gHeap : nullptr);
        }
        sMade = dynamic_cast<albw::LayoutArchiveResource*>(made);
        sMadeFile = file;
        sMadeSize = n;
        answer = hex(addr(made));
        BlockImage image;
        if (sMade)
            layout_image::archiveResource(image, *sMade, 0, false, true);
        blocks = print(image);
        return true;
    }
    if (op == "rshb") {   // the font drawer set up again (0x003FDFF4) from the bytes given, copied into the task's heap
        albw::Object70B898* const o = albw::Object70B898::sInstance;
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i + 1 < words[0].size(); i += 2)
            bytes.push_back(uint8_t(std::stoul(words[0].substr(i, 2), nullptr, 16)));
        const uint32_t n = uint32_t(bytes.size());
        uint8_t* file;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            file = static_cast<uint8_t*>(sead::allocFromCurrentHeap(n, n));
        }
        std::memcpy(file, bytes.data(), n);
        o->rectDrawer.built = 0;
        o->rectDrawer.setUpDone = 0;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            o->rectDrawer.setUp(file, n);
        }
        answer = hex(addr(file));
        BlockImage image;
        layout_image::rectDrawer(image, image.block(o).sub(0xF0), o->rectDrawer);
        blocks = print(image);
        return true;
    }
    if (op == "rtypes") {
        answer.clear();
        for (uint32_t t : {0x00714C6Cu, 0x00714C8Cu, 0x00714C90u, 0x00714C94u, 0x00714C9Cu, 0x00714CA0u, 0x0070B880u, 0x0070B884u})
            answer += (answer.empty() ? "" : ",") + hex(nw::lyt::typeInfoParent3ds(t));
        return true;
    }
    if (op == "rlhold") {   // a layout holder loaded with layout n, room for one animation, animation a bound to it
        auto text = [&](const std::string& h) {
            std::string t;
            for (size_t i = 0; i + 1 < h.size(); i += 2)
                t.push_back(char(std::stoul(h.substr(i, 2), nullptr, 16)));
            return t;
        };
        const std::string name = text(words[0]), anim = words[1] == "-" ? "" : text(words[1]);
        struct NoText : nw::lyt::TextSearcher {
            void searchText(nw::lyt::TextSearchResult*, const char*, nw::lyt::Layout*, nw::lyt::TextBox*,
                            nw::lyt::Layout*) override {}
        } noText;
        albw::LayoutHolder* h = nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            if (void* block = sead::allocFromCurrentHeap(albw::LayoutHolder::k3dsSize, sizeof(albw::LayoutHolder))) {
                h = new (block) albw::LayoutHolder();   // 0x00168434
                h->load(sead::SafeString(name.c_str()), words.size() > 2 && words[2] == "s" ? &noText : nullptr);
                if (words[1] != "-") {
                    h->allocAnims(1);
                    h->bindAnim(0, sead::SafeString(anim.c_str()), nullptr);
                }
            }
        }
        answer = hex(addr(h));
        BlockImage image;
        if (h) {
            game_ui_image::layoutHolder(image, *h, game_ui_image::ring3ds());
            layout_build_image::leftInGivenBack(image, *h->layout);
        }
        blocks = print(image);
        return true;
    }
    if (op == "rgui") {   // the singleton at 0x0070B800 made (0x0012DF9C with no heap), the task's heap current
        if (x(0))
            albw::display::identityMatrix();   // 0x003E2134 first: the 3x4 identity made
        const bool had = albw::Object70B800::sInstance != nullptr;
        const bool had44 = albw::gIdentity44Guard != 0, had34 = albw::display::gIdentityGuard != 0;
        const bool read = albw::display::stereoCameraBlockRead();
        const bool localize = albw::gLocalizeGuard != 0;
        albw::Object70B898* const lay = albw::Object70B898::sInstance;
        const int32_t count = lay ? lay->ring.ringCount : 0;
        const sead::NamedResource* const archive0 = lay ? lay->archives[0] : nullptr;
        albw::Object70B800* const before = albw::Object70B800::sInstance;
        const bool loadIcon = !before || !before->m1848;
        if (before) {   // what this call takes of the rect drawer is its own
            before->drawers20.rectTaken = false;
            before->drawers77C.rectTaken = false;
        }
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            albw::Object70B800* const o = albw::Object70B800::createInstance(nullptr);
            answer = hex(addr(o));
            if (x(1)) {   // 0x0012D18C
                if (!o)
                    albw::originalFaults(0x0012D1A8, "the interface object set up through null");
                o->setUp();
            }
        }
        BlockImage image;
        if (albw::Object70B800::sInstance && !had)
            game_ui_image::singleton(image, *albw::Object70B800::sInstance);
        else if (before && x(1))
            game_ui_image::setUpPart(image, image.block(before), *before, loadIcon);
        game_ui_image::globals(image, !had, !had44 && albw::gIdentity44Guard, !had34 && albw::display::gIdentityGuard);
        if (x(1)) {
            game_ui_image::setUpGlobals(image, !localize && albw::gLocalizeGuard);
            if (lay && lay->archives[0] != archive0)   // the loading icon's archive (0x00503CA4 with 0)
                layout_image::archiveLoad(image, *lay, 0, count, true);
        }
        render_image::renderSingletonGlobals(image, false, false, !read && albw::display::stereoCameraBlockRead());
        blocks = print(image);
        return true;
    }
    if (op == "rlytn") {   // the layout archives' names and the four words 0x005A123C sets
        answer.clear();
        for (const char* n : albw::kLayoutArchives)
            answer += std::string(n) + ",";
        for (int32_t v : albw::Object70B898::sWords8A0)
            answer += hex(uint32_t(v)) + ",";
        for (uint32_t v : albw::Object70B898::sWords8A8)
            answer += hex(v) + ",";
        return true;
    }
    if (op == "rlbyte") {   // record i's byte at `off` set
        const albw::display::BchWordFrom r = lightRecord(x(0));
        const_cast<uint8_t*>(albw::display::bchBytes(*r.file, {r.at.section, r.at.offset + x(1)}, 1, 0))[0] =
            uint8_t(x(2));
        return true;
    }
    if (op == "rlname") {   // record i's name's byte k set
        const albw::display::BchWordFrom r = lightRecord(x(0));
        const albw::display::BchTarget t = albw::display::bchTarget(*r.file, r.at, 0);
        const_cast<uint8_t*>(t.host)[x(1)] = uint8_t(x(2));
        return true;
    }
    if (op == "rlredo") {   // a third light made in the task's heap (0x0026FCE8) and set up from the light set (0x0026F2F4)
        using albw::display::LightCtrl;
        auto* const s = static_cast<albw::LightSingleton*>(albw::Object70BB18::sInstance);
        BlockImage image;
        LightCtrl* light = nullptr;
        const albw::display::BchResource* const set = s->lights[0]->lists[0]->resource;
        const std::size_t bound = set->h3d->bindings.size();
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            void* const block = sead::allocFromCurrentHeap(LightCtrl::k3dsSize, sizeof(LightCtrl));
            answer = hex(block ? sead::Heap::address3ds(block) : 0);
            if (block) {
                light = new (block) LightCtrl();
                light->setUp(s->lights[0]->lists[0]->resource, nullptr);
            }
        }
        if (light) {
            light_image::light(image, *light, false, bound);
            image.at(0x0070BA40).u32(0, albw::display::gLightEffectWords[0]);
            image.at(0x0070BA40).u32(4, albw::display::gLightEffectWords[1]);
        }
        blocks = print(image);
        return true;
    }
    if (op == "rlstate") {   // light k's state handler h (0 executeSleep, 1 enterLoop, 2 enterFadeOut), its frame count and +0x71 set
        using albw::display::LightCtrl;
        auto* const s = static_cast<albw::LightSingleton*>(albw::Object70BB18::sInstance);
        LightCtrl* const light = s->lights[x(0)];
        light->state.count = x(2);
        light->m71 = uint8_t(x(3));
        void (LightCtrl::*const handlers[3])() = {&LightCtrl::executeSleep, &LightCtrl::enterLoop, &LightCtrl::enterFadeOut};
        (light->*handlers[x(1)])();
        BlockImage image;
        light_image::light(image, *light, true, 0);   // marked as 'rlight' left it: the set's records loaded with it
        blocks = print(image);
        return true;
    }
    if (op == "rlblend") {   // 0x002FF068 on a copy and a source of the given bytes (0x6C each), with `take` and t's bits
        using albw::display::LightInstance;
        void* const a = sead::allocFromHeap(LightInstance::k3dsSize, gHeap, 4, sizeof(LightInstance));
        void* const b = sead::allocFromHeap(LightInstance::k3dsSize, gHeap, 4, sizeof(LightInstance));
        LightInstance* const dst = new (a) LightInstance();
        LightInstance* const src = new (b) LightInstance();
        for (uint32_t k = 0; k < 0x6C; ++k) {
            dst->bytes[k] = uint8_t(std::stoul(words[2].substr(2 * k, 2), nullptr, 16));
            src->bytes[k] = uint8_t(std::stoul(words[3].substr(2 * k, 2), nullptr, 16));
        }
        dst->source.instance = src;
        float t;
        const uint32_t bits = x(1);
        std::memcpy(&t, &bits, 4);
        dst->fadeToward(dst->source, x(0) != 0, t);
        BlockImage image;
        light_image::blended(image, *dst);
        blocks = print(image);
        return true;
    }
    if (op == "rlbuf") {   // 0x003F9B70 on a new object of the task's heap, its block from the same heap
        using albw::display::LightBufferParams;
        LightBufferParams p;
        p.views = uint16_t(x(0));
        p.lights = uint16_t(x(1));
        p.envs = uint16_t(x(2));
        p.extra = uint16_t(x(3));
        p.commands = uint8_t(x(4));
        p.blend = uint8_t(x(5));
        p.table = uint8_t(x(6));
        p.tableFlag = uint8_t(x(7));
        const bool hadGuard = albw::display::gIdentityGuard != 0;
        void* const obj = sead::allocFromHeap(0x6C, gHeap, 4, sizeof(albw::display::LightBuffers));
        gLights = obj ? new (obj) albw::display::LightBuffers() : nullptr;
        gLightBlock = nullptr;
        if (gLights) {
            sead::ScopedCurrentHeapSetter current(gHeap);
            const uint32_t size = albw::display::lightBufferSize(p);   // 0x003FA02C
            gLightBlock = static_cast<uint8_t*>(sead::tryAllocFromCurrentHeap(size, 0x10, size));
            answer = hex(size) + "," + hex(gLightBlock ? sead::Heap::address3ds(gLightBlock) : 0);
            gLights->setUp(gLightBlock, p);
        }
        BlockImage image;
        if (gLights) {
            light_image::bufferFields(image.block(gLights), *gLights, p, gLightBlock);
            light_image::bufferBlock(image, gLightBlock, albw::display::lightBufferSize(p), p);
        }
        if (!hadGuard && albw::display::gIdentityGuard) {
            image.at(0x007270F4).u32(0, albw::display::gIdentityGuard);
            for (uint32_t i = 0; i < 12; ++i)
                image.at(0x007AF2A4).f32(4 * i, albw::display::gIdentity[i]);
        }
        blocks = print(image);
        return true;
    }
    if (op == "rlent") {   // row r's entry j of the last 'rlbuf' table given its words and flags
        uint8_t* const t = gLights->table;
        const uint32_t base = sead::Heap::address3ds(gLightBlock);
        uint8_t* const e = gLightBlock + (albw_ctr::le32(t) - base) + (x(0) << 8) + 0x20 * x(1);
        albw_ctr::putLe32(e + 0x00, x(2));
        albw_ctr::putLe32(e + 0x04, x(3));
        albw_ctr::putLe32(e + 0x08, x(4));   // the two halfwords
        albw_ctr::putLe32(e + 0x0C, x(5));
        albw_ctr::putLe32(e + 0x10, x(6));
        albw_ctr::putLe32(e + 0x14, x(7));
        albw_ctr::putLe32(e + 0x18, x(8));
        e[0x1C] = uint8_t(x(9));
        e[0x1D] = uint8_t(x(10));
        return true;
    }
    if (op == "rltab") {   // 0x003FA6B0 on the last 'rlbuf' table, with its pair `k` current
        uint8_t* const t = gLights->table;
        albw_ctr::putLe32(t + 0x48, x(0));
        albw::display::writeLightTableCommands(*gLights);
        BlockImage image;
        light_image::tableCommands(image, gLightBlock, t);
        blocks = print(image);
        return true;
    }
    if (op == "rfset") {   // the filter's set-up (0x0016CF38) on the holder's filter, the task's heap current
        using albw::display::PostEffectFilter;
        PostEffectFilter* const f = albw::display::PostEffectHolder::sInstance->filter;
        static std::string text;
        text = words[0];
        const char* const at = text == "=" ? PostEffectFilter::kMorningFogPath : text.c_str();
        if (!x(2))   // as a filter never set up, its old heap left as it was
            f->heap = nullptr;
        const bool destroys = f->heap != nullptr;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            f->setUp(sead::SafeString(at), x(1) ? gHeap : nullptr);
        }
        BlockImage image;
        asset_image::filterSetUp(image, *f, destroys);
        blocks = print(image);
        return true;
    }
    if (op == "renv" || op == "rsw") {   // 0x002715F8 or 0x00271968 on the singleton
        using albw::display::AssetSingleton;
        AssetSingleton* const s = AssetSingleton::sInstance;
        const sead::SafeString name(words.size() > 1 ? words[1].c_str() : "");
        if (op == "renv")
            s->readEnvironment(int32_t(x(0)), name);
        else
            s->readSwitchEnvironments(int32_t(x(0)), name);
        BlockImage image;
        asset_image::assetSingleton(image, *s);
        blocks = print(image);
        return true;
    }
    if (op == "rreset") {
        Holder2330F8::sInstance->reset(x(0) ? gHeap : nullptr);
        BlockImage image;
        render_image::holder(image, *Holder2330F8::sInstance, true);
        blocks = print(image);
        return true;
    }
    if (op == "rtab") {
        RenderMgr* m = RenderMgr::sInstance;
        if (!m) {
            answer = "0";
            return true;
        }
        sead::ScopedCurrentHeapSetter current(gHeap);
        const uint32_t n = x(0);
        void* t = sead::allocFromHeap(n * 4, nullptr, 4, n * sizeof(UniformRecord*));
        if (t) {
            m->uniforms = static_cast<UniformRecord**>(t);
            for (uint32_t i = 0; i < n; ++i)
                m->uniforms[i] = nullptr;
            m->uniformCount = n;
        }
        answer = hex(addr(t));
        return true;
    }
    if (op == "rsym") {
        const uint32_t i = x(0);
        std::vector<std::pair<std::string, uint32_t>> entries;
        for (size_t k = 1; k < words.size(); ++k) {
            const size_t eq = words[k].find('=');
            entries.emplace_back(words[k].substr(0, eq), uint32_t(std::stoul(words[k].substr(eq + 1), nullptr, 16)));
        }
        std::vector<uint8_t>& t = gTables[i];
        t.assign(kNamesAt, 0);
        putLe(t, 0x30, 0x40);
        putLe(t, 0x34, uint32_t(entries.size()));
        putLe(t, 0x38, kNamesAt);
        uint32_t at = 0x40;
        for (const auto& e : entries) {
            putLe(t, at, uint32_t(t.size()) - kNamesAt);   // from the start of the names
            putLe(t, at + 4, e.second);
            at += 8;
            t.insert(t.end(), e.first.begin(), e.first.end());
            t.push_back(0);
        }
        t.push_back(0);
        for (std::vector<uint8_t>& other : gTables)   // a table not written is zeros, as the original's memory there
            if (other.empty())
                other.assign(kNamesAt + 1, 0);
        nn::gr::Shader& shader = gObject.shader;
        shader.vertexIndex = 0;
        shader.geometryIndex = 1;
        shader.count = 2;
        shader.dvle[0] = gTables[0].empty() ? nullptr : gTables[0].data();
        shader.dvle[1] = gTables[1].empty() ? nullptr : gTables[1].data();
        shader.binaryEnd = gTables[0].data() + gTables[0].size();   // a record's eight slots all name table 0
        gUniform.object = &gObject;
        return true;
    }
    if (op == "runi" && words.size() > 1) {   // for shader s of the manager's default shader file
        RenderMgr* m = RenderMgr::sInstance;
        const auto* shader = dynamic_cast<const BchResource*>(m->shader);
        const BchShaderSetUp* su = &shader->h3d->shaders.at(x(1));
        UniformRecord* r;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            r = m->makeUniformRecord(x(0), su, nullptr);
        }
        answer = r ? "1" : "0";
        return true;
    }
    if (op == "runi") {
        RenderMgr* m = RenderMgr::sInstance;
        UniformRecord* r;
        {
            sead::ScopedCurrentHeapSetter current(gHeap);
            r = m->makeUniformRecord(x(0), &gUniform, nullptr);
        }
        answer = r ? "1" : "0";
        BlockImage image;
        render_image::uniformRecord(image, *r, kUniform3ds, nameAt);
        if (m->uniforms) {
            BlockImage::Writer w = image.at(addr(m->uniforms));
            for (uint32_t i = 0; i < m->uniformCount; ++i)
                w.u32(4 * i, addr(m->uniforms[i]));
        }
        blocks = print(image);
        return true;
    }
    if (op == "rfind") {
        UniformSlot slot;
        slot.table = uint8_t(x(0));
        slot.kind = uint8_t(x(1));
        const std::string name = words.size() > 2 ? words[2] : "";
        // The two made-up shaders are in blocks of their own: the binary's end is the one looked in.
        const std::vector<uint8_t>& in = gTables[slot.table == 1 ? 1 : 0];
        gObject.shader.binaryEnd = in.data() + in.size();
        const bool got = findUniform(gObject.shader, slot, name.c_str());
        const uint32_t at = nameAt(slot.name);
        const uint32_t table = kTables3ds[slot.table == 1 ? 1 : 0];
        answer = hex(got ? 1 : 0) + "," + hex(slot.first) + "," + hex(slot.last) + "," +
                 hex(slot.name ? at - table : 0xFFFFFFFFu);
        return true;
    }
    return false;
}

uint32_t sceneHeapAddress(const sead::Heap* heap) { return first_ops::sceneHeapAddress(heap); }

bool wireStopLine(uint32_t address, bool faults, std::string& answer, std::string& blocks) {
    if (sead::TaskMgr* tm = first_ops::gStopState) {   // one of startup_first.py's: the state it was reached with
        first_ops::gStopState = nullptr;
        if (play_ui_ops::gBefore)   // the original's side has that heap current after a stop
            sead::HeapMgr::setCurrentHeap_(play_ui_ops::gBefore);
        answer = (faults ? "fault@" : "notported@") + hex(address) + ";" + first_ops::state(tm);
        if (first_ops::gStopText)
            answer += std::string(";") + first_ops::gStopText;
        return true;
    }
    if (title_ops::gStopping) {
        title_ops::gStopping = false;
        sead::HeapMgr::setCurrentHeap_(title_ops::gBefore);
        answer = (faults ? "fault@" : "notported@") + hex(address) + title_ops::line();
        return true;
    }
    if (!gWiring)
        return false;
    gWiring = false;
    answer = (faults ? "fault@" : "notported@") + hex(address);
    wireBlocks(answer, blocks);
    return true;
}

}  // namespace objtest
