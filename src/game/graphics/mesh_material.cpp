// A mesh's material written for the GPU (mesh_draw.h; docs/bch.md, "A mesh's drawing"): what of it the mesh before left as it is
// wanted is not written again. Decompiled by hand.
#include <cstring>

#include "game/common/not_ported.h"
#include "game/common/object_0070bb18.h"
#include "game/graphics/drawer_told.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/light_block.h"
#include "game/graphics/light_ctrl.h"
#include "game/graphics/mesh_draw.h"
#include "game/graphics/render_mgr.h"
#include "game/graphics/render_singleton.h"
#include "game/graphics/state_commands.h"
#include "platform/ctr/le_bytes.h"

namespace albw {
namespace display {

namespace {

using albw_ctr::le16;
using albw_ctr::le32;
namespace record = albw_gfx::record;

BchRef plus(BchRef r, uint32_t off) { return {r.section, r.offset + off}; }

// A material's parameters (the entry's +0x00): `bytes` of them from `off`.
struct Parameters {
    const H3dResource& file;
    BchRef at;
    Parameters(const MaterialPlace& m, uint32_t faultAt) : Parameters(bchTarget(m.file, m.at, faultAt)) {}
    const uint8_t* bytes(uint32_t off, uint32_t n, uint32_t pc) const { return bchBytes(file, plus(at, off), n, pc); }

private:
    explicit Parameters(const BchTarget& t) : file(*t.file), at(t.ref) {}
};

void giveAll(gpu::CommandCursor& cursor, const uint32_t* words, uint32_t n, uint32_t pc) {
    std::memcpy(gpu::commandSpace(cursor.at, n, pc), words, 4 * n);
    cursor.at += 4 * n;
}
void give(gpu::CommandCursor& cursor, uint32_t value, uint32_t header, uint32_t pc) {
    const uint32_t words[2] = {value, header};
    giveAll(cursor, words, 2, pc);
}

// The row of the lights' block a lit material's state names (0x278 bytes).
struct Row {
    LightBlock block;
    uint32_t at;
    Row(const LightBuffers& lights, uint32_t number)
        : block(LightBlock::of(lights)), at(block.base3ds + uint32_t(lights.lights - lights.block) + 0x278 * number) {}
    uint8_t* bytes(uint32_t off, uint32_t n, uint32_t pc) const { return block.host(at + off, n, pc); }
};

// The commands that go with a material's lights: its parameters' own (+0xC8), its textures' (the entry's +0x10) and each
// texture's place.
void giveTextures(const MaterialPlace& material, gpu::CommandCursor& cursor, const BchMaterialState& state, uint32_t pc) {
    const Parameters p(material, pc);
    callListAt(p.file, plus(p.at, 0xC8), cursor, pc);
    callListAt(material.file, plus(material.at, 0x10), cursor, pc);
    for (int k = 0; k < 3; ++k)
        callTextureList(state, k, cursor, pc);
}

// One of the three lists 0x003FC8DC made for a shader record of `file`: where the record says it is.
void callShaderList(const H3dResource& file, BchRef record, int list, gpu::CommandCursor& cursor) {
    for (const BchShaderSetUp& s : file.shaders) {
        if (s.record.section != record.section || s.record.offset != record.offset)
            continue;
        const BchPlace& made = file.sections[kBchBlockBHeap];
        const BchPlace& b = file.sections[kBchBlockB];
        uint32_t address = (made.isSet() ? made : b).address3ds + s.start[list];
        if (made.address3ds && b.address3ds)   // 0x003FCC44: block B went to VRAM
            address = ((address - made.address3ds) & ~3u) + b.address3ds;
        if (address)
            cursor.call(address, 4 * s.words[list]);
        return;
    }
    // A record with no binary is not set up: its words are the file's, 0.
    callListAt(file, plus(record, 8 + 8 * uint32_t(list)), cursor, 0x001703F4);
}

void giveNoFog(gpu::CommandCursor& cursor, uint32_t pc) {
    give(cursor, 0, 0x000100E0, pc);
    record::tell(record::FogOn{false});
}

// Which lighting table the next steps are for.
void chooseTable(gpu::CommandCursor& cursor, uint32_t table) {
    give(cursor, table, 0x000F01C5, 0x0010E3C4);
    record::tell(record::LightTableNext{albw_gfx::LutId(table >> 8)});
}

// What an instance marks its meshes with in the stencil (inline in 0x001708A0, three times).
void giveMark(gpu::CommandCursor& cursor, uint32_t test, uint32_t keep, uint16_t read, uint16_t write) {
    uint32_t words[12] = {test, 0x000F0105, keep, 0x000F0106};
    flushColorCommands(words + 4);
    words[8] = read | 1u;
    words[9] = 0x00010114;
    words[10] = write | 1u;
    words[11] = 0x00010115;
    giveAll(cursor, words, 12, 0x00170F24);
    record::tell(record::StencilTest{(test & 1) != 0, record::Compare(test >> 4 & 7)});
    record::tell(record::StencilValues{uint8_t(test >> 16), uint8_t(test >> 24), uint8_t(test >> 8)});
    const record::StencilOp op = keep ? record::StencilOp::Replace : record::StencilOp::Keep;   // 0x222: the instance's number, whatever is there
    record::tell(record::StencilOps{op, op, op});
    record::tell(record::ReadDepth{(read & 2) != 0, true});
    record::tell(record::WriteDepth{(write & 2) != 0, true});
}

}  // namespace

uint32_t gMarkFlags = 0x00308000;

BchMaterialState& materialState(const MeshDraw& mesh, uint32_t faultAt) {
    return mesh.instance->states->states[le16(bchBytes(*mesh.meshFile, mesh.mesh, 2, faultAt))];
}

// 0x001708A0
void giveMaterial(MeshDraw& mesh, gpu::CommandCursor& cursor, bool shader) {
    RenderSingleton* const render = RenderSingleton::sInstance;
    if (!render)
        originalFaults(0x001708D8, "no render singleton: its lights read through null");
    const MaterialPlace material{*mesh.materialFile, mesh.material};
    BchMaterialState& state = materialState(mesh, 0x001708D4);
    LightBuffers& lights = *render->lights;
    if (shader)
        giveShader(material, *mesh.uniformRecord, cursor, *render, render->layerView);
    const auto* const last = dynamic_cast<const MeshDraw*>(render->lastMesh);   // its slot +0x00
    const BchMaterialState* const lastState = last ? &materialState(*last, 0x0017097C) : nullptr;

    const bool lit = state.flags & 1;
    const int32_t light = lit ? state.m20 : -1;
    if (lit && !Object70BB18::sInstance)
        originalFaults(0x0016B668, "a lit mesh with no lights made: read through null");
    const bool changed = lit && lightChanged(*Object70BB18::sInstance, uint32_t(light));
    const bool sameLight = int16_t(render->m2E) == light;
    const bool uniforms = (state.flags & 0xFE00) || state.mE4;
    // FIX (A): before a layer is chosen there are no lights' buffers, and the original reads through null (docs/fixes.md).
    const auto needLights = [&](bool wanted, uint32_t pc) {
        if (wanted && !render->lights)
            originalFaults(pc, "no lights' buffers: read through null");
    };
    const auto filled = [&](uint32_t pc) {
        needLights(lit, pc);
        return lit && *Row(lights, uint32_t(light)).bytes(0, 1, pc) & 1;   // its lights filled anew for this frame
    };
    needLights(state.flags & 0x10, 0x00565144);
    if (state.flags & 0x10)
        render->m2D = uint8_t(giveFog(material, cursor, state, lights, uint16_t(int8_t(render->m2D))));
    else
        giveNoFog(cursor, 0x00170A30);

    const Parameters parameters(material, 0x00170A40);
    const uint32_t name = bchWordAsRead(parameters.file, parameters.at, 0x00170A48);
    bool lightsGiven = false;
    if (lastState == &state) {
        render->m2C = 0;
    } else {
        if (render->m28 != name || !sameLight || (!uniforms && render->m2C)) {
            if (mesh.instance->flags & 0x2000) {
                needLights(lit, 0x00565BB8);
                giveLightsNow(material, cursor, state, lights);
                state.flags |= 0x100;
            } else {
                if (filled(0x00170DEC) || (state.flags & 0x100)) {
                    giveLights(material, cursor, state, lights);
                    state.flags &= uint16_t(~0x100);
                } else {
                    giveKeptLights(material, cursor, state, lights);
                }
                lightsGiven = true;
            }
        } else {
            if (filled(0x00170AC0))
                state.flags |= 0x100;
            giveTextures(material, cursor, state, 0x00170B0C);
        }
        if (uniforms)
            giveUniforms(material, cursor, state, render->lights);
        render->m2C = uniforms;
    }

    const uint32_t flags = mesh.instance->flags;
    if (flags & 0x40000)
        giveInstanceColors(*mesh.instance, cursor, state);
    needLights(changed && !sameLight, 0x00565928);
    if (changed && !sameLight)
        giveSpotTables(material, cursor, state, lights);
    if (lightsGiven)
        giveLightRow(cursor, state, lights);
    if (flags & gMarkFlags) {
        if (flags & 0x200000)
            giveMark(cursor, 0x8080FF11, 0x222, mesh.mA4, mesh.mA6);
        else if (flags & 0x100000)
            giveMark(cursor, 0x4040FF11, 0x222, mesh.mA4, mesh.mA6);
        else if (flags & 0x8000)
            giveMark(cursor, 0x2020FF21, 0, mesh.mA4, mesh.mA6);
    }

    MeshLinks* const links = mesh.links;
    if (!links)
        originalFaults(0x0017101C, "a mesh with no room for its links: read through null");
    if (links->m10 && links->list.count > 0) {
        MeshDrawing drawing{&cursor, &state};
        for (const sead::ListNode* n = links->list.front(); n != links->list.end();) {
            const sead::ListNode* const next = n->next;
            const MeshAttachment& attached = *static_cast<const sead::TListNode<MeshAttachment>*>(n)->data;
            if (attached.onDraw)
                attached.onDraw->invoke(drawing);
            n = next;
        }
    }
    render->m2E = uint16_t(light);
    render->m28 = name;
}

// 0x00170378
void giveShader(const MaterialPlace& material, const UniformRecord& uniforms, gpu::CommandCursor& cursor, RenderSingleton& render,
                const float* view) {
    const Parameters p(material, 0x00170394);
    const BchTarget record = bchTarget(p.file, plus(p.at, 8), 0x00170398);
    const H3dResource& file = *record.file;
    const uint8_t* const numbers = bchBytes(file, plus(record.ref, 0x20), 4, 0x001703A0);
    const uint32_t binary = bchWordAsRead(file, record.ref, 0x0017039C);
    const uint16_t vertex = le16(numbers), geometry = le16(numbers + 2);
    if (render.m14 == binary && render.m18 == vertex && render.m1A == geometry)
        return;
    // The code whole when it is another binary's; else the shader of the one there, with the mode when a geometry shader comes or goes.
    const int list = render.m14 != binary ? 0 : (geometry == 0xFFFF) != (render.m1A == 0xFFFF) ? 2 : 1;
    callShaderList(file, record.ref, list, cursor);
    render.m14 = binary;
    render.m18 = vertex;
    render.m1A = geometry;

    if (!view)
        originalFaults(0x001150CC, "a mesh drawn with no layer's view: read through null");
    const UniformSlot* const slots = uniforms.slots;
    giveMatrix(cursor, slots[1], view, 0x001704AC);
    constexpr uint32_t kOne = 0x3F800000;   // the light from below and from above, black, and up: each w first
    const uint32_t rows[3][4] = {{kOne, 0, 0, 0}, {kOne, 0, 0, 0}, {0, 0, kOne, 0}};
    for (int i = 0; i < 3; ++i) {
        const uint32_t words[6] = {slots[3 + i].first | 0x80000000u, 0x804F02C0, rows[i][0], rows[i][1], rows[i][2], rows[i][3]};
        giveAll(cursor, words, 6, 0x001704D4);
        const float row[4] = {0, i == 2 ? 1.0f : 0.0f, 0, i == 2 ? 0.0f : 1.0f};
        drawer_told::tellRows(slots[3 + i].first, row, 1);
    }
}

// 0x0016B658
bool lightChanged(const Object70BB18& lights, uint32_t number) {
    const LightColorSet& set = lights.colors284[number < 51 ? number : 0];
    return set.m00 && ((set.m00->flags & 4) || (set.m17 && lights.mFA6));
}

// 0x00565130
uint16_t giveFog(const MaterialPlace&, gpu::CommandCursor& cursor, const BchMaterialState& state, const LightBuffers& lights,
                 uint16_t last) {
    const LightBlock b = LightBlock::of(lights);
    const uint32_t at = b.base3ds + uint32_t(lights.envs - lights.block) + 0x218 * uint32_t(state.m22);
    const uint8_t* const fog = b.host(at, 6, 0x00565168);
    give(cursor, (fog[0] ? 5u : 0u) | (fog[1] ? 0x10000u : 0u), 0x000500E0, 0x00565194);
    give(cursor, le32(fog + 2) & 0x00FFFFFF, 0x000F00E1, 0x005651A0);
    record::tell(record::FogOn{fog[0] != 0});
    record::tell(record::FogDirection{fog[1] != 0});
    record::tell(record::FogColor{{fog[2], fog[3], fog[4], 0}});
    if (state.m22 != last && fog[0]) {
        std::memcpy(gpu::commandSpace(cursor.at, 0x210 / 4, 0x00110D44), b.host(at + 8, 0x210, 0x00110D44), 0x210);
        cursor.at += 0x210;
        if (state.m22 < lights.fogs.size() && lights.fogs[state.m22])
            record::tell(record::FogTable{lights.fogs[state.m22]});
    }
    return state.m22;
}

// 0x00565B8C
void giveLightsNow(const MaterialPlace& material, gpu::CommandCursor& cursor, BchMaterialState& state, LightBuffers& lights) {
    const Parameters p(material, 0x00565BF0);
    uint32_t words[0x100], *out = words;   // written here first: how many there are is known at the end
    if (state.flags & 1) {
        const Row row(lights, state.m20);
        uint8_t* const light = row.bytes(4, 0x230, 0x00565A64);
        giveLightTables(material, cursor, light);
        colorLights(material, lights, state);
        const uint8_t bits = *p.bytes(6, 1, 0x00565BF4);
        for (int i = 0; i < 5; ++i)
            light[0x18D + i] = (bits >> i) & 1;
        const uint8_t* const four = p.bytes(0xA4, 4, 0x00565C54);
        light[0x184] = four[0] & 0xF;
        light[0x185] = four[1];
        light[0x187] = four[2];
        light[0x188] = four[3];
        out = lightsCommands(light, lightingCommands(light, out, true));
    } else {
        out = lightingEnableCommands(out, true);   // 0x003CBC1C
    }
    if (state.flags & 0x20) {
        out = depthOffsetCommands(lights, out, albw_ctr::f32(p.bytes(0xC4, 4, 0x00565CAC)));
    } else {
        *out++ = 0;
        *out++ = 0x000F004E;
        record::tell(record::DepthOffset{0});
    }
    giveAll(cursor, words, uint32_t(out - words), 0x00565C84);
    giveTextures(material, cursor, state, 0x00565D14);
}

// 0x00565A10. FIX (A): for a table the material doesn't have, the original takes the bit that says how it is looked up from what
// its stack held; nothing looks in a table that isn't there, so ours always sets it.
void giveLightTables(const MaterialPlace& material, gpu::CommandCursor& cursor, const uint8_t* light) {
    const Parameters p(material, 0x00565A30);
    const uint32_t head = cursor.at;
    uint32_t* const words = gpu::commandSpace(head, 6, 0x0010E3C4);
    std::memcpy(words, p.bytes(0xA8, 0x18, 0x0010E3C4), 0x18);
    cursor.at += 0x18;
    words[2] = (words[2] & ~0x700u) | uint32_t(light[0x19C]) << 8;
    words[4] = (words[4] & ~0x700u) | uint32_t(light[0x19E]) << 8;
    static const uint32_t kTables[6] = {0, 0x100, 0x300, 0x600, 0x500, 0x400};   // 0x006A851C
    static const uint8_t kBits[6] = {1, 5, 13, 25, 21, 17};
    uint32_t whole = light[0x19D] ? 0 : 1u << 9;   // a table for both signs, or for the size alone
    for (uint32_t i = 0; i < 6; ++i) {
        const BchRef at = plus(p.at, 0x8C + 4 * i);
        uint8_t both = 0;
        if (bchIsSet(p.file, at, 0x00565A94)) {
            const BchTarget table = bchTarget(p.file, at, 0x00565A94);
            both = *bchBytes(*table.file, table.ref, 1, 0x00565AA0) & 1;
            chooseTable(cursor, kTables[i]);
            callListAt(*table.file, plus(table.ref, 4), cursor, 0x00565ACC);
        }
        whole |= both ? 0 : 1u << kBits[i];
    }
    gpu::commandSpace(head, 1, 0x00565B7C)[0] = whole;
    record::LightingInputs inputs;
    const uint32_t by = le32(p.bytes(0xB0, 4, 0x0010E3C4)), scale = le32(p.bytes(0xB8, 4, 0x0010E3C4));   // a table's four bits each
    for (uint32_t k = 0; k < 7; ++k) {
        inputs.absolute[k] = !(whole >> (4 * k + 1) & 1);
        inputs.input[k] = (k == albw_gfx::kSlotSpot ? light[0x19C] : by >> (4 * k)) & 7;
        inputs.scale[k] = (k == albw_gfx::kSlotSpot ? light[0x19E] : scale >> (4 * k)) & 7;
    }
    record::tell(inputs);
}

// 0x004CF6E0
void giveInstanceColors(const ModelInstance& instance, gpu::CommandCursor& cursor, const BchMaterialState& state) {
    if (!instance.colors)
        originalFaults(0x004CF6FC, "an instance with no colors of its own: read through null");
    static const uint16_t kStages[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};   // 0x0069C6E4
    uint32_t colors[2];
    for (int k = 0; k < 2; ++k)
        colors[k] = (le32(instance.colors->slots[k].color) & 0x00FFFFFF) | (state.m24[k] & 0xFF000000);
    for (uint32_t i = 0; i < 6; ++i) {
        const uint32_t which = (state.m08 >> (4 * i)) & 0xF;
        if (which < 2 && !(instance.flags & (which ? 0x10000 : 0x80000))) {
            give(cursor, colors[which], (kStages[i] + 3u) | 0x000F0000, which ? 0x004CF808 : 0x004CF7C8);
            record::tell(record::CombinerConstant{uint8_t(i), drawer_told::colorOf(colors[which])});
        }
    }
}

// 0x00565904
void giveSpotTables(const MaterialPlace&, gpu::CommandCursor& cursor, const BchMaterialState& state, const LightBuffers& lights) {
    const Row row(lights, state.m20);
    for (uint32_t i = 0; i < 8; ++i) {
        for (uint32_t k = 0; k < 2; ++k) {   // how a cone fades to its edge, then how a light fades with distance
            const uint32_t pc = k ? 0x005659A4 : 0x0056593C;
            if (!le32(row.bytes((k ? 0x258 : 0x238) + 4 * i, 4, pc)))
                continue;
            const size_t place = 16 * size_t(state.m20) + 8 * k + i;
            const BchWordFrom from = place < lights.tables.size() ? lights.tables[place] : BchWordFrom{};
            if (!from.file)
                originalFaults(k ? 0x005659E4 : 0x00565978, "a light's table that isn't a file's: read wherever its word points");
            const BchTarget table = bchTarget(*from.file, from.at, k ? 0x005659E4 : 0x00565978);
            chooseTable(cursor, (k ? 0x1000 : 0x800) + (i << 8));
            callListAt(*table.file, plus(table.ref, 4), cursor, k ? 0x005659E4 : 0x00565978);
        }
    }
}

// 0x003FC2F8
void giveLightRow(gpu::CommandCursor& cursor, const BchMaterialState& state, const LightBuffers& lights) {
    if (!(state.flags & 1))
        return;
    const uint8_t* const table = lights.table;
    if (!table)
        originalFaults(0x003FC308, "no light table: its list in use read through null");
    const LightBlock b = LightBlock::of(lights);
    const uint32_t lists = b.base3ds + uint32_t(table - lights.block) + 8 + 0x20 * le32(table + 0x48);
    const uint32_t entry = le32(b.host(lists, 4, 0x003FC31C)) + 4 * uint32_t(state.m20);
    const uint32_t bytes = le16(b.host(entry + 2, 2, 0x003FC320));
    if (!bytes)
        return;
    const uint32_t start = le32(b.host(lists + (table[0x4C] ? 0xC : 8), 4, 0x003FC338)) + le16(b.host(entry, 2, 0x003FC344));
    if (start)
        cursor.call(start, bytes);
}

// 0x003CBAE4
uint32_t* flushColorCommands(uint32_t* out) {
    *out++ = 1;
    *out++ = 0x000F0111;
    *out++ = 1;
    *out++ = 0x000F0110;
    return out;
}

}  // namespace display
}  // namespace albw
