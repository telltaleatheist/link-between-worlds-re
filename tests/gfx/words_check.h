// For the tests alone: a list's GPU words read into the registers they set, and those compared with what the same functions told our renderer
// (docs/draw-record.md, "What the test needs"). Nothing that ships may include this.
#ifndef ALBW_TESTS_GFX_WORDS_CHECK_H
#define ALBW_TESTS_GFX_WORDS_CHECK_H

#include <algorithm>
#include <bitset>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "../../src/game/engine/viewport_math.h"
#include "../../src/platform/gfx/record/draw_record.h"

namespace albw_tests {

// The registers as a list's words leave them, and which of their bits were ever written.
struct Registers {
    static constexpr uint32_t kCount = 0x300;
    uint32_t reg[kCount] = {}, known[kCount] = {};
    bool byIndex = false;   // how the last draw was started
    bool sampled[3] = {}, format_alone[3] = {};   // by texture unit: its sampling written since its format was, and its format written without
    // Written through one register, their number first (0x232; 0x290 and 0x2C0): a vertex's constants and the shaders' rows, by Stage. A row
    // comes as 24-bit floats or as 32-bit ones.
    struct Four { bool known = false, wide = false; uint32_t v[4] = {}; } constant[16], row[2][96];
    // The lighting tables' words, each written through 0x1C8 to 0x1CF in turn once 0x1C5 has the table and the first of them.
    std::map<uint32_t, std::map<uint32_t, uint32_t>> table;
    // The fog's in the same way: through 0xE8 to 0xEF, from the one 0xE6 names.
    std::map<uint32_t, uint32_t> fog;
};

class WordsCheck {
public:
    // Our words for a list called by its physical address: null when that many aren't there.
    std::function<const uint32_t*(uint32_t physical, uint32_t words)> find;
    // Whether a constant that no input reads is compared too. The words number it by its place among the vertex's numbers and the record by its
    // input, so once those places have changed there is nothing to compare it with: for words that set them once.
    bool compare_unread = false;
    // The registers below this are none of the picture's but marks a test's own things write, which no one tells of.
    uint32_t marks_below = 0;
    // Whether the vertices' layout is compared: not where a test has taken away the list that says it.
    bool inputs = true;

    // `n` words: a value, the register with which of its bytes are written and how many more values follow, those, and one of padding when
    // the count is odd. The values go to the registers after it, or all to the same one.
    void feed(const uint32_t* words, size_t n) {
        for (size_t i = 0; i + 1 < n;) {
            const uint32_t header = words[i + 1], more = header >> 20 & 0xFF;
            if (i + 2 + more > n) {
                say("a command of %u more values past the list's end", more);
                return;
            }
            uint32_t reg = header & 0xFFFF;
            write(reg, words[i], header >> 16 & 0xF);
            for (uint32_t k = 0; k < more; ++k)
                write(header >> 31 ? ++reg : reg, words[i + 2 + k], header >> 16 & 0xF);
            i += 2 + more + (more & 1);
            const uint32_t kick = (header & 0xFFFF) + (header >> 31 ? more : 0);
            if (kick == 0x23D)   // back to the caller, or the end
                return;
            if (kick == 0x23C) {
                const uint32_t address = registers_.reg[0x23A] << 3, bytes = registers_.reg[0x238] << 3;
                const uint32_t* const list = find ? find(address, bytes / 4) : nullptr;
                if (list)
                    feed(list, bytes / 4);
                else
                    say("a list of %u words called at %08X that no one has", bytes / 4, address);
            }
        }
    }

    // What differs between the words' draws and those of `f`, a line each. The last of `f` has none in the words: it was told only to see the
    // state at the end.
    std::vector<std::string> compare(const albw_gfx::record::Frame& f) {
        using namespace albw_gfx::record;
        std::vector<const Drawn*> drawn;
        for (const Event& e : f.events)
            if (const Drawn* d = std::get_if<Drawn>(&e))
                drawn.push_back(d);
        if (drawn.size() != draws_.size() + 1)
            say("%zu draws in the words, %zu told", draws_.size(), drawn.size() - 1);
        for (size_t i = 0; i < draws_.size() && i + 1 < drawn.size(); ++i) {
            at_ = "draw " + std::to_string(i) + ": ";
            now_ = &draws_[i];
            compareDraw(drawn[i]->draw);
            compare(drawn[i]->state);
        }
        at_.clear();
        now_ = &registers_;
        compare(drawn.back()->state);
        draws_.clear();
        if (f.lists_not_told)
            say("%u calls of a list no one told about", f.lists_not_told);
        return std::exchange(said_, {});
    }

private:
    void compareDraw(const albw_gfx::record::Draw& d) {
        using D = albw_gfx::record::Draw;
        const uint32_t* const reg = now_->reg;
        if (d.count != reg[0x228])
            say("told %u vertices, the words have %u", d.count, reg[0x228]);
        const D::Index index = !now_->byIndex ? D::InOrder : reg[0x227] >> 31 ? D::Halves : D::Bytes;
        if (d.index != index)
            say("told indices of kind %d, the words have %d", int(d.index), int(index));
        else if (index != D::InOrder && d.indices != base() + (reg[0x227] & 0x0FFFFFFF))
            say("told indices at %08X, the words have %08X", d.indices, base() + (reg[0x227] & 0x0FFFFFFF));
    }

    uint32_t reg(uint32_t r) const { return now_->reg[r] & now_->known[r]; }
    uint32_t base() const { return (now_->reg[0x200] & 0x1FFFFFFE) << 3; }

    void compareInputs(const albw_gfx::record::State& s) {
        using namespace albw_gfx::record;
        const uint32_t* const reg = now_->reg;
        const auto inputOf = [&](uint32_t n) { return reg[n < 8 ? 0x2BB : 0x2BC] >> (4 * (n % 8)) & 0xF; };
        // The constants that no input reads as things stand; one that is read is compared below.
        const bool numbered = now_->known[0x2BB] && now_->known[0x202];   // else each is taken for its own input's
        for (uint32_t n = 0; compare_unread && n < (numbered ? std::min((reg[0x202] >> 28) + 1, 12u) : 12u); ++n) {
            const uint32_t i = numbered ? inputOf(n) : n;
            if (i < 12 && s.input[i].from != Input::Same)
                compareFour("the constant not read of input", i, now_->constant[n], s.known[size_t(State::kInputValue) + i], s.input_value[i]);
        }
        if (!now_->known[0x201] && !now_->known[0x203]) {
            if (s.known[State::kInput])
                say("the vertices' inputs were told, and nothing of them is written");
            return;
        }
        if (!s.known[State::kInput]) {
            say("the vertices' inputs are written, and no one told");
            return;
        }
        Input want[12];
        uint32_t constantOf[12] = {};
        const uint32_t attributes = (reg[0x202] >> 28) + 1;
        for (uint32_t n = 0; n < attributes && n < 12; ++n)
            if (reg[0x202] >> (16 + n) & 1 && inputOf(n) < 12) {
                want[inputOf(n)].from = Input::Same;
                constantOf[inputOf(n)] = n;
            }
        for (uint32_t i = 0; i < 12; ++i) {
            const uint32_t* const array = reg + 0x203 + 3 * i;
            uint32_t at = 0;
            for (uint32_t k = 0; k < array[2] >> 28; ++k) {
                const uint32_t n = (k < 8 ? array[1] : array[2]) >> (4 * (k % 8)) & 0xF;
                if (n >= 12) {   // 4 to 16 bytes left out
                    at = ((at + 3) & ~3u) + 4 * (n - 11);
                    continue;
                }
                const uint32_t kind = reg[0x201 + n / 8] >> (4 * (n % 8)) & 0xF, size = (kind & 3) < 2 ? 1 : (kind & 3) == 2 ? 2 : 4;
                at = (at + size - 1) & ~(size - 1);
                if (inputOf(n) < 12)
                    want[inputOf(n)] = {Input::Array, Input::Type(kind & 3), uint8_t((kind >> 2) + 1), base() + array[0] + at, array[2] >> 16 & 0xFF};
                at += size * ((kind >> 2) + 1);
            }
        }
        for (uint32_t i = 0; i < 12; ++i) {
            const Input &a = want[i], &b = s.input[i];
            if (a.from != b.from)
                say("input %u: told from %d, the words have %d", i, int(b.from), int(a.from));
            else if (a.from == Input::Array && (a.type != b.type || a.count != b.count || a.address != b.address || a.stride != b.stride))
                say("input %u: told %d numbers of type %d at %08X, %u apart; the words have %d of %d at %08X, %u apart", i, b.count, int(b.type), b.address, b.stride,
                    a.count, int(a.type), a.address, a.stride);
            else if (a.from == Input::Same)
                compareFour("input's constant", i, now_->constant[constantOf[i]], s.known[size_t(State::kInputValue) + i], s.input_value[i]);
        }
    }

    void compareFour(const char* name, uint32_t i, const Registers::Four& four, bool told, const albw_gfx::record::Row& row) {
        if (four.known != told) {
            say(told ? "%s %u: told, and not written" : "%s %u: written, and no one told", name, i);
            return;
        }
        for (int k = 0; k < 4 && told; ++k) {
            uint32_t b;
            std::memcpy(&b, &row.v[k], 4);
            if (!four.wide)
                b = albw::viewport_f24(b);
            if (b != four.v[k])
                say("%s %u: told %08X at %d, the words have %08X", name, i, b, k, four.v[k]);
        }
    }

    void compare(const albw_gfx::record::State& s) {
        using namespace albw_gfx::record;
        using S = State;
        std::fill(std::begin(mapped_), std::end(mapped_), 0);
        compared_.reset();
        const auto bits = [](float f) { uint32_t u; std::memcpy(&u, &f, 4); return u; };
        const auto f24 = [&](float f) { return albw::viewport_f24(bits(f)); };
        const auto rgba = [](const albw_gfx::Rgba& c) { return uint32_t(c.r) | uint32_t(c.g) << 8 | uint32_t(c.b) << 16 | uint32_t(c.a) << 24; };
        const auto part = [&](const char* name, uint32_t reg, uint32_t mask, int known, uint32_t value) {
            compared_.set(size_t(known));
            field(name, reg, mask, s.known[size_t(known)], value);
        };

        part("cull", 0x40, 3, S::kCull, uint32_t(s.cull));
        part("depth scale", 0x4D, 0xFFFFFF, S::kDepthScale, f24(s.depth_scale.scale));
        part("depth by w", 0x6D, 1, S::kDepthScale, !s.depth_scale.by_w);
        part("depth offset", 0x4E, 0xFFFFFF, S::kDepthOffset, f24(s.depth_offset.offset));

        part("texture use", 0x80, 0x2007, S::kTextureUse, uint32_t(s.texture_use.on[0]) | uint32_t(s.texture_use.on[1]) << 1 | uint32_t(s.texture_use.on[2]) << 2 |
                                                              uint32_t(s.texture_use.third_takes_second_place) << 13);
        part("shadow lookup", 0x8B, 0xFFFFFF, S::kShadowLookup, uint32_t(!s.shadow_lookup.perspective) | uint32_t(s.shadow_lookup.bias * 16777216.0f));
        part("lighting on", 0x8F, 1, S::kLightingOn, s.lighting_on);
        part("lighting on (its other place)", 0x1C6, 1, S::kLightingOn, !s.lighting_on);
        part("light count", 0x1C2, 7, S::kLightCount, s.lighting.max_light_index);
        compareLights(s, part);

        static const uint32_t kStage[6] = {0xC0, 0xC8, 0xD0, 0xD8, 0xF0, 0xF8};
        for (int i = 0; i < 6; ++i) {
            const albw_gfx::TevStage& t = s.combiner.stage[i];
            const auto three = [](const uint8_t v[3]) { return uint32_t(v[0]) | uint32_t(v[1]) << 4 | uint32_t(v[2]) << 8; };
            part("combiner sources", kStage[i], 0x0FFF0FFF, S::kCombinerSources + i, three(t.color_source) | three(t.alpha_source) << 16);
            part("combiner operands", kStage[i] + 1, 0x00777FFF, S::kCombinerMath + i, three(t.color_operand) | three(t.alpha_operand) << 12);
            part("combiner operations", kStage[i] + 2, 0x000F000F, S::kCombinerMath + i, t.color_op | uint32_t(t.alpha_op) << 16);
            part("combiner constant", kStage[i] + 3, 0xFFFFFFFF, S::kCombinerConstant + i, rgba(t.constant));
            part("combiner scales", kStage[i] + 4, 0x00030003, S::kCombinerMath + i, t.color_scale | uint32_t(t.alpha_scale) << 16);
        }
        part("fog on", 0xE0, 7, S::kFogOn, s.fog.on ? 5 : 0);
        part("combiner buffer", 0xE0, 0xFF00, S::kCombinerBuffer, uint32_t(s.combiner.buffer_update_color) << 8 | uint32_t(s.combiner.buffer_update_alpha) << 12);
        part("fog direction", 0xE0, 0x10000, S::kFogDirection, uint32_t(s.fog_direction.far_first) << 16);
        part("fog color", 0xE1, 0xFFFFFF, S::kFogColor, rgba(s.fog_color.color) & 0xFFFFFF);
        compareFogTable(s);
        part("combiner buffer color", 0xFD, 0xFFFFFFFF, S::kCombinerBufferColor, rgba(s.combiner.buffer_color));

        part("shadow output", 0x100, 3, S::kShadowOutput, s.shadow_output.on ? 3 : 0);
        part("mixing", 0x100, 0x100, S::kMixing, uint32_t(s.mixing) << 8);
        part("blend rule", 0x101, 0xFFFF0707, S::kBlendRule, uint32_t(s.blend.color) | uint32_t(s.blend.alpha) << 8 | uint32_t(s.blend.source_color) << 16 |
                                                                 uint32_t(s.blend.target_color) << 20 | uint32_t(s.blend.source_alpha) << 24 | uint32_t(s.blend.target_alpha) << 28);
        part("logic operation", 0x102, 0xF, S::kLogicOp, uint32_t(s.logic));
        part("blend color", 0x103, 0xFFFFFFFF, S::kBlendColor, rgba(s.blend_color.value));
        part("alpha test", 0x104, 0x71, S::kAlphaTest, uint32_t(s.alpha.on) | uint32_t(s.alpha.pass) << 4);
        part("alpha reference", 0x104, 0xFF00, S::kAlphaReference, uint32_t(s.alpha_reference.value) << 8);
        part("stencil test", 0x105, 0x71, S::kStencilTest, uint32_t(s.stencil.on) | uint32_t(s.stencil.pass) << 4);
        part("stencil values", 0x105, 0xFFFFFF00, S::kStencilValues, uint32_t(s.stencil_values.write_mask) << 8 | uint32_t(s.stencil_values.reference) << 16 |
                                                                         uint32_t(s.stencil_values.read_mask) << 24);
        part("stencil operations", 0x106, 0x777, S::kStencilOps, uint32_t(s.stencil_ops.fail) | uint32_t(s.stencil_ops.depth_fail) << 4 | uint32_t(s.stencil_ops.both_pass) << 8);
        uint32_t depth = uint32_t(s.depth.on) | uint32_t(s.depth.pass) << 4 | uint32_t(s.depth.write_depth) << 12;
        for (int i = 0; i < 4; ++i)
            depth |= uint32_t(s.depth.write_color[i]) << (8 + i);
        part("depth test", 0x107, 0x1F71, S::kDepthTest, depth);
        part("color read", 0x112, 0xF, S::kReadColor, s.read_color.on ? 0xF : 0);
        part("color written", 0x113, 0xF, S::kWriteColor, s.write_color.on ? 0xF : 0);
        part("depth read", 0x114, 3, S::kReadDepth, uint32_t(s.read_depth.stencil) | uint32_t(s.read_depth.depth) << 1);
        part("depth written", 0x115, 3, S::kWriteDepth, uint32_t(s.write_depth.stencil) | uint32_t(s.write_depth.depth) << 1);
        part("shadow fade", 0x130, 0xFFFFFFFF, S::kShadowFade, f16(s.shadow_fade.offset) | uint32_t(f16(s.shadow_fade.scale)) << 16);

        for (int u = 0; u < 3; ++u) {
            static const uint32_t kUnit[3] = {0x81, 0x91, 0x99};
            const uint32_t r = kUnit[u], format = u ? r + 5 : 0x8E;
            const TextureSampling& t = s.sampling[u];
            const bool off = u == 0 && now_->reg[0x83] >> 28 == 5;   // the kind the game gives a unit that is off
            const bool cube = t.kind == TextureSampling::Cube || t.kind == TextureSampling::ShadowCube;
            part("texture's border", r, 0xFFFFFFFF, S::kTextureBorder + u, rgba(s.border[u].color));
            part("texture's size", r + 1, 0x07FF07FF, S::kTextureSize + u, uint32_t(s.size[u].width) << 16 | s.size[u].height);
            part("texture's sampling", r + 2, u ? 0x01007706 : 0x71007706, S::kTextureSampling + u,
                 uint32_t(t.linear_up) << 1 | uint32_t(t.linear_down) << 2 | uint32_t(t.t) << 8 | uint32_t(t.s) << 12 |
                     uint32_t(t.mips == TextureSampling::LinearMip) << 24 | (off ? 5 : uint32_t(t.kind)) << 28);
            // ETC1 has a bit with the sampling too, which stays as it was where another texture is put in the unit and the sampling left as it is.
            const bool etc1 = s.format[u].format == albw_gfx::TexFormat::ETC1;
            if (now_->format_alone[u])
                mapped_[r + 2] |= 0x30;
            else
                field("texture's format, with its sampling", r + 2, 0x30, s.known[S::kTextureFormat + u] && (etc1 || (now_->known[r + 2] & 0x30)), etc1 ? 0x20 : 0);
            if (u && t.kind != TextureSampling::Flat)
                say("texture %d: told kind %d, and it can only be flat", u, int(t.kind));
            if (u == 0)
                part("shadow's texture", r + 2, 0x100000, S::kTextureSampling, uint32_t(t.kind == TextureSampling::Shadow || t.kind == TextureSampling::ShadowCube) << 20);
            part("texture's levels", r + 3, 0x0F001FFF, S::kTextureLevels + u, (uint32_t(int32_t(s.levels[u].bias * 256.0f)) & 0x1FFF) |
                                                                                    uint32_t(s.levels[u].first) << 24);
            part("texture's last level", r + 3, 0x000F0000, S::kTextureLastLevel + u, uint32_t(s.levels[u].last) << 16);
            part("texture's address", r + 4, 0x0FFFFFFF, S::kTextureImage + u, s.image[u].address[0] >> 3);
            part("texture's format", format, 0xF, S::kTextureFormat + u, uint32_t(s.format[u].format));
            for (uint32_t face = 1; face < 6 && u == 0; ++face) {
                if (cube)
                    part("cube's face", r + 4 + face, 0x3FFFFF, S::kTextureImage, s.image[0].address[face] >> 3);
                else
                    mapped_[r + 4 + face] = 0xFFFFFFFF;
            }
        }

        part("viewport's width", 0x41, 0xFFFFFF, S::kViewport, f24(s.viewport.width * 0.5f));
        part("viewport's height", 0x43, 0xFFFFFF, S::kViewport, f24(s.viewport.height * 0.5f));
        part("one over the width", 0x42, 0xFFFFFFFF, S::kViewport, albw::viewport_f31(bits(2.0f / s.viewport.width)) << 1);
        part("one over the height", 0x44, 0xFFFFFFFF, S::kViewport, albw::viewport_f31(bits(2.0f / s.viewport.height)) << 1);
        part("viewport's place", 0x68, 0xFFFFFFFF, S::kViewport, (uint32_t(int32_t(s.viewport.x)) & 0xFFFF) | uint32_t(int32_t(s.viewport.y)) << 16);
        part("scissor", 0x65, 3, S::kScissor, s.scissor.mode == ScissorMode::Off ? 0 : s.scissor.mode == ScissorMode::Outside ? 1 : 3);
        part("scissor's start", 0x66, 0xFFFFFFFF, S::kScissor, s.scissor.left | uint32_t(s.scissor.bottom) << 16);
        part("scissor's end", 0x67, 0xFFFFFFFF, S::kScissor, s.scissor.right | uint32_t(s.scissor.top) << 16);
        part("color buffer", 0x11D, 0x0FFFFFFF, S::kColorBuffer, s.color_buffer.address >> 3);
        part("color buffer's format", 0x117, 0x00070003, S::kColorBuffer, uint32_t(s.color_buffer.format) << 16 | (uint32_t(s.color_buffer.format) == 0 ? 2 : 0));
        part("depth buffer", 0x11C, 0x0FFFFFFF, S::kDepthBuffer, s.depth_buffer.address >> 3);
        part("depth buffer's format", 0x116, 3, S::kDepthBuffer, s.depth_buffer.bits == 16 ? 0 : s.depth_buffer.stencil ? 3 : 2);
        for (const uint32_t r : {0x11Eu, 0x6Eu})
            part("screen's size", r, 0x003FF7FF, S::kTargetSize, s.target_size.width | uint32_t(s.target_size.height - 1) << 12);

        part("which lighting table is next", 0x1C5, 0x1F00, S::kLightTableNext, uint32_t(s.light_table_next.table) << 8);
        for (uint32_t t = 0; t < 24; ++t) {
            const auto written = now_->table.find(t);
            const bool told = s.known[size_t(S::kLightTable) + t] && s.light_table[t];
            compared_.set(size_t(S::kLightTable) + t);
            if (told != (written != now_->table.end()))
                say(told ? "lighting table %u: told, and not written" : "lighting table %u: written, and no one told", t);
            else if (told && (written->second.size() != 256 || s.light_table[t]->size() != 256))
                say("lighting table %u: %zu steps told, the words have %zu", t, s.light_table[t]->size(), written->second.size());
            else if (told)
                for (uint32_t i = 0; i < 256; ++i) {
                    const uint32_t w = written->second.count(i) ? written->second.at(i) : 0;
                    const Step step = (*s.light_table[t])[i];
                    const int size = int(w >> 12 & 0x7FF), next = w >> 23 & 1 ? -size : size;
                    if (step.value != int(w & 0xFFF) || step.to_next != next || w >> 24) {
                        say("lighting table %u: step %u told as %d and %d, the words have %08X", t, i, step.value, step.to_next, w);
                        break;
                    }
                }
        }

        part("first vertex", 0x22A, 0xFFFFFFFF, S::kFirstVertex, s.first_vertex.number);
        part("shape", 0x25E, 0x300, S::kShape, uint32_t(s.shape) << 8);
        if (inputs)
            compareInputs(s);
        for (int stage = 0; stage < 2; ++stage) {
            const uint32_t switches = stage ? 0x280 : 0x2B0;
            part(stage ? "geometry shader's switches" : "switches", switches, 0xFFFF, S::kSwitches + stage, s.switches[stage]);
            for (uint32_t i = 0; i < 4; ++i) {
                const Loop& l = s.loops[stage][i];
                part(stage ? "geometry shader's loop" : "loop", switches + 1 + i, 0xFFFFFF, S::kLoop + 4 * stage + int(i), l.times | uint32_t(l.start) << 8 | uint32_t(l.step) << 16);
            }
            for (uint32_t i = 0; i < 96; ++i)
                compareFour(stage ? "geometry shader's row" : "row", i, now_->row[stage][i], s.known_rows[stage][i], s.rows[stage][i]);
        }
        const bool shader = now_->known[0x2BA] != 0;
        if (shader != s.known[S::kShader])
            say(shader ? "a shader is set, and no one told" : "a shader was told, and none is set");
        else if (shader) {   // which one isn't in the words, but the same one told is the same start and outputs each time
            std::vector<uint32_t> follows = {reg(0x2BA), s.shader.geometry < 0 ? 0 : reg(0x28A)};
            for (uint32_t r = 0x4F; r <= 0x56; ++r)
                follows.push_back(reg(r));
            const auto before = shaders_.try_emplace({s.shader.program, s.shader.vertex, s.shader.geometry}, follows).first;
            if (before->second != follows)
                say("shader %u, %u: told, and the words have another than when it was told before", s.shader.program, s.shader.vertex);
        }

        for (uint32_t r = marks_below; r < Registers::kCount; ++r) {
            const uint32_t handled = mapped_[r] | leftOut(r), always = everywhere(r);
            if (now_->known[r] && !handled)
                say("register %03X is written with %08X, and this reader doesn't know it", r, now_->reg[r]);
            else if (const uint32_t rest = now_->reg[r] & now_->known[r] & ~handled)
                say("register %03X has %08X that no one told of", r, rest);
            if (now_->known[r] & always & ~now_->reg[r])
                say("register %03X has %08X, without the %08X every list has", r, now_->reg[r], always);
        }
        // The inputs and the shader are compared above. The view and whose the draws are is in no word.
        for (const int k : {int(S::kView), int(S::kShader), int(S::kWhose)})
            compared_.set(size_t(k));
        for (size_t k = 0; k < 12; ++k)
            compared_.set(S::kInput + k).set(S::kInputValue + k);
        for (size_t k = 0; k < S::kParts; ++k)
            if (s.known[k] && !compared_[k])
                say("setting %zu of State::Part was told, and this reader doesn't know it", k);
    }

    template <typename Part>
    void compareLights(const albw_gfx::record::State& s, const Part& part) {
        using S = albw_gfx::record::State;
        const albw_gfx::LightingConfig& c = s.lighting;
        for (int i = 0; i < 8; ++i) {
            const albw_gfx::LightSource& l = c.light[i];
            const uint32_t r = 0x140 + 0x10 * uint32_t(i);
            const albw_gfx::Color10* const colors[4] = {&l.specular0, &l.specular1, &l.diffuse, &l.ambient};
            for (uint32_t k = 0; k < 4; ++k)
                part("light's color", r + k, 0x3FFFFFFF, S::kLightColors + i, colors[k]->to_word());
            part("light's position", r + 4, 0xFFFFFFFF, S::kLightPosition + i, l.position[0] | uint32_t(l.position[1]) << 16);
            part("light's position", r + 5, 0xFFFF, S::kLightPosition + i, l.position[2]);
            part("light's direction", r + 6, 0x1FFF1FFF, S::kLightSpot + i, (uint32_t(l.spot[0]) & 0x1FFF) | (uint32_t(l.spot[1]) & 0x1FFF) << 16);
            part("light's direction", r + 7, 0x1FFF, S::kLightSpot + i, uint32_t(l.spot[2]) & 0x1FFF);
            part("light's kind", r + 9, 0xF, S::kLight + i, uint32_t(l.directional) | uint32_t(l.two_sided_diffuse) << 1 | uint32_t(l.geometric_factor0) << 2 |
                                                                uint32_t(l.geometric_factor1) << 3);
            part("light's fading", r + 0xA, 0xFFFFF, S::kLight + i, l.dist_atten_bias);
            part("light's fading", r + 0xB, 0xFFFFF, S::kLight + i, l.dist_atten_scale);
        }
        part("light around", 0x1C0, 0x3FFFFFFF, S::kLightAround, c.global_ambient.to_word());
        part("lighting rule", 0x1C3, 0x7BCF00FD, S::kLightingRule,
             uint32_t(c.enable_shadow) | uint32_t(c.enable_primary_alpha) << 2 | uint32_t(c.enable_secondary_alpha) << 3 | uint32_t(c.config) << 4 |
                 uint32_t(c.shadow_primary) << 16 | uint32_t(c.shadow_secondary) << 17 | uint32_t(c.shadow_invert) << 18 | uint32_t(c.shadow_alpha) << 19 |
                 uint32_t(c.bump_selector) << 22 | uint32_t(c.shadow_selector) << 24 | uint32_t(c.clamp_highlights) << 27 | uint32_t(c.bump_mode) << 28 |
                 uint32_t(c.disable_bump_renorm) << 30);
        part("what the lights leave out", 0x1C4, 0xFF7BFFFF, S::kLightingRule,
             uint32_t(c.disable_shadow) | uint32_t(c.disable_spot_atten) << 8 | uint32_t(c.disable_lut_d0) << 16 | uint32_t(c.disable_lut_d1) << 17 |
                 uint32_t(c.disable_lut_fr) << 19 | uint32_t(c.disable_lut_rr) << 20 | uint32_t(c.disable_lut_rg) << 21 | uint32_t(c.disable_lut_rb) << 22 |
                 uint32_t(c.disable_dist_atten) << 24);
        uint32_t signs = 0, inputs = 0, scales = 0, order = 0;
        for (int k = 0; k < 7; ++k) {
            signs |= uint32_t(!c.absolute_input[k]) << (4 * k + 1);
            inputs |= uint32_t(c.input[k]) << (4 * k);
            scales |= uint32_t(c.scale[k]) << (4 * k);
        }
        for (int k = 0; k < 8; ++k)
            order |= uint32_t(c.light_enable[k]) << (4 * k);
        part("lighting tables' signs", 0x1D0, 0x02222222, S::kLightingInputs, signs);
        part("lighting tables' inputs", 0x1D1, 0x07777777, S::kLightingInputs, inputs);
        part("lighting tables' scales", 0x1D2, 0x07777777, S::kLightingInputs, scales);
        part("lights' order", 0x1D9, 0x77777777, S::kLightOrder, order);
    }

    void compareFogTable(const albw_gfx::record::State& s) {
        compared_.set(size_t(albw_gfx::record::State::kFogTable));
        const auto& told = s.fog_table;
        if (bool(told) != !now_->fog.empty()) {
            say(told ? "the fog's table: told, and not written" : "the fog's table: written, and no one told");
            return;
        }
        if (told && (told->size() != 128 || now_->fog.size() != 128)) {
            say("the fog's table: %zu steps told, the words have %zu", told->size(), now_->fog.size());
            return;
        }
        for (uint32_t i = 0; told && i < 128; ++i) {   // 11 bits of the value above 13 of the step to the next, with its sign
            const uint32_t w = now_->fog.count(i) ? now_->fog.at(i) : 0;
            const albw_gfx::record::Step step = (*told)[i];
            if (w != ((uint32_t(step.value) & 0x7FF) << 13 | (uint32_t(step.to_next) & 0x1FFF))) {
                say("the fog's table: step %u told as %d and %d, the words have %08X", i, step.value, step.to_next, w);
                return;
            }
        }
    }

    void write(uint32_t reg, uint32_t value, uint32_t bytes) {
        Registers& to = registers_;
        if (reg >= Registers::kCount) {
            say("no register %X", reg);
            return;
        }
        uint32_t mask = 0;
        for (int i = 0; i < 4; ++i)
            mask |= bytes >> i & 1 ? 0xFFu << (8 * i) : 0;
        if (!mask)
            return;
        to.reg[reg] = (to.reg[reg] & ~mask) | (value & mask);
        to.known[reg] |= mask;
        for (int u = 0; u < 3; ++u) {
            static const uint32_t kSampling[3] = {0x83, 0x93, 0x9B}, kFormat[3] = {0x8E, 0x96, 0x9E};
            if (reg == kSampling[u])
                to.sampled[u] = true;
            if (reg == kFormat[u])
                to.format_alone[u] = !std::exchange(to.sampled[u], false);
        }
        if (reg == 0x22E || reg == 0x22F) {
            to.byIndex = reg == 0x22F;
            draws_.push_back(to);
        }
        if (reg >= 0x1C8 && reg <= 0x1CF) {
            const uint32_t table = to.reg[0x1C5] >> 8 & 0x1F;
            if (!to.known[0x1C5] || table >= 24)
                say("a step of a lighting table, and no table is chosen");
            else
                to.table[table][to.reg[0x1C5] & 0xFF] = value;
            to.reg[0x1C5] = (to.reg[0x1C5] & ~0xFFu) | ((to.reg[0x1C5] + 1) & 0xFF);
        }
        if (reg >= 0xE8 && reg <= 0xEF) {
            if (!to.known[0xE6])
                say("a step of the fog's table, and none is chosen");
            else
                to.fog[to.reg[0xE6] & 0x7F] = value;
            to.reg[0xE6] = (to.reg[0xE6] & ~0x7Fu) | ((to.reg[0xE6] + 1) & 0x7F);
        }
        const bool geometry = reg < 0x2C0;
        const uint32_t first = reg >= 0x232 && reg <= 0x235 ? 0x232 : reg >= 0x290 && reg <= 0x298 ? 0x290 : reg >= 0x2C0 && reg <= 0x2C8 ? 0x2C0 : 0;
        if (!first)
            return;
        if (reg == first) {
            gathered_.clear();
            next_ = value & 0xFF;
            wide_ = first != 0x232 && value >> 31;
            return;
        }
        gathered_.push_back(value);
        if (gathered_.size() < (wide_ ? 4u : 3u))
            return;
        const std::vector<uint32_t> g = std::exchange(gathered_, {});
        Registers::Four four;
        four.known = true;
        four.wide = wide_;
        if (wide_) {
            for (int i = 0; i < 4; ++i)
                four.v[i] = g[3 - i];
        } else {
            four.v[3] = g[0] >> 8;
            four.v[2] = (g[0] & 0xFF) << 16 | g[1] >> 16;
            four.v[1] = (g[1] & 0xFFFF) << 8 | g[2] >> 24;
            four.v[0] = g[2] & 0xFFFFFF;
        }
        if (first == 0x232 && next_ < 16)
            to.constant[next_] = four;
        else if (first != 0x232 && next_ < 96)
            to.row[geometry][next_] = four;
        else
            say("a constant numbered %u", next_);
        ++next_;
    }

    // Bits that set nothing of the picture, follow from something else or are left out of the record.
    static uint32_t leftOut(uint32_t r) {
        switch (r) {
        case 0x10:              // the list's end
        case 0x47:              // the extra clipping plane
        case 0x62: case 0x118:  // the early depth test
        case 0x110: case 0x111: // the screen's buffers' cache
        case 0x11B:             // which way the buffers are tiled
        case 0x238: case 0x239: case 0x23A: case 0x23B: case 0x23C: case 0x23D:   // a list called, or this one's end
        case 0x245: case 0x25F: case 0x231: case 0x22E: case 0x22F: case 0x227: case 0x228:   // a draw's own
        case 0x2B9: case 0x2BB: case 0x2BC: case 0x242:   // the inputs: compareInputs
            return 0xFFFFFFFF;
        case 0x1C8: case 0x1C9: case 0x1CA: case 0x1CB: case 0x1CC: case 0x1CD: case 0x1CE: case 0x1CF:   // the lighting tables, compared as such
            return 0xFFFFFFFF;
        case 0xE6: case 0xE8: case 0xE9: case 0xEA: case 0xEB: case 0xEC: case 0xED: case 0xEE: case 0xEF:   // the fog's, as well
            return 0xFFFFFFFF;
        case 0x148: case 0x158: case 0x168: case 0x178: case 0x188: case 0x198: case 0x1A8: case 0x1B8:   // no meaning known
            return 0xFFFFFFFF;
        case 0x80: return 0x00011000;                    // textures looked up at all, and their cache emptied
        case 0x83: case 0x93: case 0x9B: return 1;       // no meaning known
        case 0x6D: case 0x40: return 0;
        case 0x25E: return 0x0100000F;                   // how many outputs the shader has; the strip's start
        // The rest of what goes with a shader and follows from it: its code, where it starts, its outputs and what they are.
        case 0x4F: case 0x50: case 0x51: case 0x52: case 0x53: case 0x54: case 0x55: case 0x56: case 0x64: case 0x6F: case 0x229: case 0x244:
        case 0x24A: case 0x251: case 0x252: case 0x253: case 0x254: case 0x289: case 0x28A: case 0x28B: case 0x28C: case 0x28D: case 0x2BA:
        case 0x2BD: case 0x28F: case 0x2BF:
            return 0xFFFFFFFF;
        default:
            return (r >= 0x200 && r <= 0x226) || (r >= 0x232 && r <= 0x235) || (r >= 0x290 && r <= 0x2A9) || (r >= 0x2C0 && r <= 0x2DD) ? 0xFFFFFFFF : everywhere(r);
        }
    }
    // Bits with no setting of their own that are on in every list.
    static uint32_t everywhere(uint32_t r) {
        return r == 0x1C3 ? 0x80000400 : r == 0x1C4 ? 0x00040000 : r == 0x100 ? 0x00E40000 : r == 0x11E || r == 0x6E ? 0x01000000 : r == 0x280 || r == 0x2B0 ? 0x7FFF0000 : 0;
    }

    void field(const char* name, uint32_t reg, uint32_t mask, bool told, uint32_t value) {
        mapped_[reg] |= mask;
        const uint32_t known = now_->known[reg] & mask;
        if (known && known != mask)
            say("%s: only %08X of %08X in register %03X was written", name, known, mask, reg);
        else if ((known != 0) != told)
            say(told ? "%s: told, and register %03X isn't written" : "%s: register %03X is written, and no one told", name, reg);
        else if (told && (now_->reg[reg] & mask) != (value & mask))
            say("%s: told %08X, register %03X has %08X", name, value & mask, reg, now_->reg[reg] & mask);
    }

    // The 16-bit float: 1 bit of sign, 5 of exponent, 10 of mantissa, cut; too small is 0.
    static uint16_t f16(float f) {
        uint32_t b;
        std::memcpy(&b, &f, 4);
        const uint32_t sign = b >> 31 << 15;
        const int32_t exponent = int32_t(b >> 23 & 0xFF) - 112;
        return uint16_t(!(b << 1) || exponent < 0 ? sign : sign | uint32_t(exponent) << 10 | (b >> 13 & 0x3FF));
    }

    void say(const char* format, ...) {
        char line[240];
        va_list args;
        va_start(args, format);
        std::vsnprintf(line, sizeof line, format, args);
        va_end(args);
        said_.push_back(at_ + line);
    }

    Registers registers_;
    std::vector<Registers> draws_;   // at each draw
    std::map<std::tuple<uint32_t, int, int>, std::vector<uint32_t>> shaders_;   // told so far (program, vertex, geometry), and what follows from each
    const Registers* now_ = &registers_;
    std::vector<uint32_t> gathered_;   // of the row being written, whose number is next_
    uint32_t next_ = 0;
    bool wide_ = false;
    uint32_t mapped_[Registers::kCount] = {};
    std::bitset<albw_gfx::record::State::kParts> compared_;
    std::string at_;
    std::vector<std::string> said_;
};

}  // namespace albw_tests

#endif
