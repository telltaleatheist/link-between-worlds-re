#include "frame_reference.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "platform/gfx/cpu_render/raster.h"

namespace albw_tests {

using namespace albw_gfx;
using namespace albw_gfx::record;

static constexpr uint32_t kFar = 0xFFFFFF;
static constexpr int kArrays = 12;   // inputs that can come from one

ReferencePicture& FrameReference::make(uint32_t address, int width, int height) {
    ReferencePicture& p = pictures_[address];
    if (p.width != width || p.height != height)
        p = {width, height, std::vector<Rgba>(size_t(width) * size_t(height))};
    return p;
}

ReferenceDepths& FrameReference::makeDepths(uint32_t address, int width, int height) {
    ReferenceDepths& d = depths_[address];
    if (d.width != width || d.height != height)
        d = {width, height, std::vector<uint32_t>(size_t(width) * size_t(height), kFar), std::vector<uint8_t>(size_t(width) * size_t(height))};
    return d;
}

const ReferencePicture* FrameReference::picture(uint32_t address) const {
    const auto it = pictures_.find(address);
    return it == pictures_.end() ? nullptr : &it->second;
}

void FrameReference::draw(const Frame& frame, const Recorder& recorder) {
    recorder_ = &recorder;
    textures_.clear();
    for (const Event& e : frame.events)
        std::visit([&](const auto& what) { add(what); }, e);
    if (frame.lists_not_told)
        missing_.insert("a list no one told of");
}

void FrameReference::add(const Fill& f) {
    if (f.depth_stencil) {
        ReferenceDepths& d = makeDepths(f.address, int(f.width), int(f.height));
        std::fill(d.depths.begin(), d.depths.end(), uint32_t(f.depth * float(kFar)));
        std::fill(d.stencils.begin(), d.stencils.end(), f.stencil);
    } else {
        ReferencePicture& p = make(f.address, int(f.width), int(f.height));
        std::fill(p.pixels.begin(), p.pixels.end(), f.value);
    }
}

void FrameReference::add(const Copy& c) {
    const ReferencePicture* const from = picture(c.from);
    if (!from || c.half_width || c.half_height || c.flip) {
        missing_.insert("a copy like this one");
        return;
    }
    const ReferencePicture kept = *from;
    ReferencePicture& to = make(c.to, c.to_width, c.to_height);
    // The rows are taken from the buffer's start: the 3DS's top row of the screen's picture on its side, which is the last here.
    for (int y = 0; y < std::min(to.height, kept.height); ++y)
        for (int x = 0; x < std::min(to.width, kept.width); ++x)
            to.pixels[size_t(to.height - 1 - y) * size_t(to.width) + size_t(x)] = kept.at(x, kept.height - 1 - y);
}

namespace {

int wrapped(int at, int size, TextureSampling::Wrap how) {
    if (how == TextureSampling::Repeat)
        return ((at % size) + size) % size;
    if (how == TextureSampling::MirroredRepeat) {
        const int twice = ((at % (2 * size)) + 2 * size) % (2 * size);
        return twice < size ? twice : 2 * size - 1 - twice;
    }
    return std::clamp(at, 0, size - 1);
}

// The decoder's first row is a texture's top, where v is 1.
Rgba looked_up(const std::vector<uint8_t>& t, int width, int height, const TextureSampling& how, float u, float v, bool linear) {
    const auto texel = [&](int x, int y) {
        const uint8_t* const p = &t[(size_t(height - 1 - wrapped(y, height, how.t)) * size_t(width) + size_t(wrapped(x, width, how.s))) * 4];
        return Rgba{p[0], p[1], p[2], p[3]};
    };
    const float x = u * float(width), y = v * float(height);
    if (!linear)
        return texel(int(std::floor(x)), int(std::floor(y)));
    const float left = std::floor(x - 0.5f), low = std::floor(y - 0.5f), right = x - 0.5f - left, up = y - 0.5f - low;
    const Rgba four[4] = {texel(int(left), int(low)), texel(int(left) + 1, int(low)), texel(int(left), int(low) + 1), texel(int(left) + 1, int(low) + 1)};
    const float share[4] = {(1 - right) * (1 - up), right * (1 - up), (1 - right) * up, right * up};
    float sum[4] = {};
    for (int i = 0; i < 4; ++i) {
        const uint8_t c[4] = {four[i].r, four[i].g, four[i].b, four[i].a};
        for (int k = 0; k < 4; ++k)
            sum[k] += share[i] * c[k];
    }
    return {uint8_t(sum[0] + 0.5f), uint8_t(sum[1] + 0.5f), uint8_t(sum[2] + 0.5f), uint8_t(sum[3] + 0.5f)};
}

bool passes(Compare rule, int a, int b) {
    switch (rule) {
    case Compare::Never: return false;
    case Compare::Equal: return a == b;
    case Compare::NotEqual: return a != b;
    case Compare::Less: return a < b;
    case Compare::LessOrEqual: return a <= b;
    case Compare::Greater: return a > b;
    case Compare::GreaterOrEqual: return a >= b;
    default: return true;
    }
}

uint8_t stenciled(StencilOp op, uint8_t there, uint8_t reference) {
    switch (op) {
    case StencilOp::Zero: return 0;
    case StencilOp::Replace: return reference;
    case StencilOp::Increment: return uint8_t(there + (there < 255));
    case StencilOp::Decrement: return uint8_t(there - (there > 0));
    case StencilOp::Invert: return uint8_t(~there);
    case StencilOp::IncrementWrap: return uint8_t(there + 1);
    case StencilOp::DecrementWrap: return uint8_t(there - 1);
    default: return there;
    }
}

struct Four { float v[4]; };
Four of(const Rgba& c) { return {{c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, c.a / 255.0f}}; }

// A factor for one of a color's parts (3: its alpha).
float factor(Factor f, int k, const Four& source, const Four& target, const Four& constant) {
    switch (f) {
    case Factor::Zero: return 0;
    case Factor::Source: return source.v[k];
    case Factor::OneMinusSource: return 1 - source.v[k];
    case Factor::Target: return target.v[k];
    case Factor::OneMinusTarget: return 1 - target.v[k];
    case Factor::SourceAlpha: return source.v[3];
    case Factor::OneMinusSourceAlpha: return 1 - source.v[3];
    case Factor::TargetAlpha: return target.v[3];
    case Factor::OneMinusTargetAlpha: return 1 - target.v[3];
    case Factor::Constant: return constant.v[k];
    case Factor::OneMinusConstant: return 1 - constant.v[k];
    case Factor::ConstantAlpha: return constant.v[3];
    case Factor::OneMinusConstantAlpha: return 1 - constant.v[3];
    case Factor::SourceAlphaSaturated: return k == 3 ? 1 : std::min(source.v[3], 1 - target.v[3]);
    default: return 1;
    }
}

float mixed(BlendOp op, float source, float sourceTimes, float target, float targetTimes) {
    switch (op) {
    case BlendOp::Subtract: return source * sourceTimes - target * targetTimes;
    case BlendOp::ReverseSubtract: return target * targetTimes - source * sourceTimes;
    case BlendOp::Min: return std::min(source, target);
    case BlendOp::Max: return std::max(source, target);
    default: return source * sourceTimes + target * targetTimes;
    }
}

}  // namespace

void FrameReference::add(const Drawn& drawn) {
    const State& s = drawn.state;
    const shader::Program* const code = program ? program(recorder_->program_name(s.shader.program)) : nullptr;
    const auto need = [&](bool has, const char* what) {
        if (!has)
            missing_.insert(what);
        return has;
    };
    const auto told = [&](int part) { return bool(s.known[size_t(part)]); };
    if (!need(code && s.shader.vertex < code->entries.size() && s.shader.geometry < 0, ("shader " + recorder_->program_name(s.shader.program)).c_str()) ||
        !need((s.shape == Shape::Triangles || s.shape == Shape::ForGeometry) && std::all_of(s.input, s.input + kArrays, [](const Input& in) { return in.from != Input::Array || in.type == Input::Float; }) &&
                  s.input[0].from == Input::Array, "vertices like these") ||
        !need(s.depth_buffer.address && s.depth_buffer.bits == 24 && s.depth_buffer.stencil, "a draw without 24 bits of depth and a stencil") ||
        !need(s.mixing == Mixing::Blend || s.logic == LogicOp::Copy || s.logic == LogicOp::Keep, "a color combined bit by bit") ||
        !need(s.scissor.mode == ScissorMode::Off || s.scissor.mode == ScissorMode::Inside, "a rectangle not drawn in") ||
        !need(!s.lighting_on && !s.fog.on && !s.shadow_output.on, "lighting, fog or a shadow") || !need(told(State::kViewport), "where in the screen"))
        return;
    ++draws;
    ReferencePicture& to = make(s.color_buffer.address, s.target_size.width, s.target_size.height);

    ReferenceDepths& depths = makeDepths(s.depth_buffer.address, s.target_size.width, s.target_size.height);

    // The shader on each vertex.
    const shader::Entry& entry = code->entries[s.shader.vertex];
    shader::Uniforms uniforms;
    for (int i = 0; i < 96; ++i)
        if (s.known_rows[0][size_t(i)])
            uniforms.set_float(i, s.rows[0][i].v);
    for (int i = 0; i < 16; ++i)
        uniforms.b[i] = s.switches[0] >> i & 1;
    uint32_t indexBytes = 0, vertexBytes[kArrays] = {};
    const uint8_t* const index = drawn.draw.index == Draw::InOrder ? nullptr : recorder_->bytes(drawn.draw.indices, &indexBytes);
    const uint8_t* vertex[kArrays] = {};
    bool all = true;
    for (int i = 0; i < kArrays; ++i)
        if (s.input[i].from == Input::Array)
            all = (vertex[i] = recorder_->bytes(s.input[i].address, &vertexBytes[i])) && all;
    if (!need(all && (drawn.draw.index == Draw::InOrder || index), "the vertices' bytes"))
        return;
    std::vector<cpu::ClipVertex> corners;
    for (uint32_t n = 0; n < drawn.draw.count; ++n) {
        const uint32_t which = (!index ? n : drawn.draw.index == Draw::Halves ? uint32_t(index[2 * n] | index[2 * n + 1] << 8) : index[n]) + s.first_vertex.number;
        shader::Vec4 in[shader::kInputs], out[shader::kOutputs];
        for (int i = 0; i < kArrays; ++i) {
            in[i].v[3] = 1;
            if (s.input[i].from == Input::Same)
                std::copy(s.input_value[i].v, s.input_value[i].v + 4, in[i].v);
            if (!vertex[i])
                continue;
            if (!need(uint64_t(which) * s.input[i].stride + 4 * s.input[i].count <= vertexBytes[i], "the vertices' bytes"))
                return;
            for (uint32_t k = 0; k < s.input[i].count; ++k) {
                std::memcpy(&in[i].v[k], vertex[i] + which * s.input[i].stride + 4 * k, 4);
                in[i].v[k] = shader::f24_round(in[i].v[k]);
            }
        }
        if (!need(shader::run(*code, entry, uniforms, in, out) == shader::Status::Ok, "a shader that ends"))
            return;
        cpu::ClipVertex v;
        for (const shader::OutputEntry& o : entry.outputs) {
            float* const at = o.type == shader::kOutPosition ? v.pos : o.type == shader::kOutColor ? v.attr + cpu::kVarColor
                                                                   : o.type == shader::kOutTexcoord0 ? v.attr + cpu::kVarTc0
                                                                   : o.type == shader::kOutTexcoord1 ? v.attr + cpu::kVarTc1
                                                                   : o.type == shader::kOutTexcoord2 ? v.attr + cpu::kVarTc2 : nullptr;
            for (int k = 0; at && k < 4; ++k)
                if (o.mask >> k & 1)
                    at[k] = out[o.reg].v[k];
        }
        for (int k = 0; k < 4; ++k)   // the 3DS has no color outside 0 to 1
            v.attr[cpu::kVarColor + k] = std::clamp(std::fabs(v.attr[cpu::kVarColor + k]), 0.0f, 1.0f);
        corners.push_back(v);
    }

    // The textures.
    struct { const std::vector<uint8_t>* rgba = nullptr; int width = 0, height = 0; } textures[3];
    std::vector<uint8_t> taken[3];   // those the GPU took of a screen, as they are now
    for (int i = 0; i < 3; ++i) {
        if (!s.texture_use.on[i] || !s.image[i].address[0])
            continue;
        textures[i].width = s.size[i].width;
        textures[i].height = s.size[i].height;
        need(s.sampling[i].s != TextureSampling::ClampToBorder && s.sampling[i].t != TextureSampling::ClampToBorder, "a texture's border");
        need(s.sampling[i].mips == TextureSampling::NoMips || s.levels[i].last == 0, "a texture's smaller sizes");
        const ReferencePicture* const from = picture(s.image[i].address[0]);
        if (from && from->width == textures[i].width && from->height == textures[i].height) {
            const bool opaque = s.format[i].format == TexFormat::RGB565 || s.format[i].format == TexFormat::RGB8;
            for (int y = from->height - 1; y >= 0; --y)   // the decoder's order
                for (int x = 0; x < from->width; ++x) {
                    const Rgba& p = from->at(x, y);
                    taken[i].insert(taken[i].end(), {p.r, p.g, p.b, opaque ? uint8_t(255) : p.a});
                }
            textures[i].rgba = &taken[i];
            continue;
        }
        std::vector<uint8_t>& t = textures_[{s.image[i].address[0], textures[i].width, textures[i].height, int(s.format[i].format)}];
        if (t.empty()) {
            uint32_t size = 0;
            const uint8_t* const bytes = recorder_->bytes(s.image[i].address[0], &size);
            t.resize(size_t(textures[i].width) * size_t(textures[i].height) * 4);
            if (!need(bytes && decode(s.format[i].format, bytes, size, uint32_t(textures[i].width), uint32_t(textures[i].height), t.data(), t.size()) == DecodeStatus::Ok,
                      "a texture"))
                return;
        }
        textures[i].rgba = &t;
    }

    cpu::Viewport view;
    view.half_width = s.viewport.width / 2;
    view.half_height = s.viewport.height / 2;
    view.corner_x = int(s.viewport.x);
    view.corner_y = int(s.viewport.y);
    view.depth_scale = s.depth_scale.scale;
    view.depth_offset = s.depth_offset.offset;
    const cpu::Cull cull = s.cull == Cull::None ? cpu::Cull::KeepAll : s.cull == Cull::CounterClockwise ? cpu::Cull::KeepClockwise : cpu::Cull::KeepCounterClockwise;
    const Four constant = of(s.blend_color.value);
    const auto put = [&](const cpu::Fragment& f) {
        if (s.scissor.mode == ScissorMode::Inside && (f.x < s.scissor.left || f.x > s.scissor.right || f.y < s.scissor.bottom || f.y > s.scissor.top))
            return;
        CombinerInputs in;
        const auto byte = [](float v) { return uint8_t(std::clamp(v, 0.0f, 1.0f) * 255 + 0.5f); };
        const float* const c = f.attr + cpu::kVarColor;
        in.primary = {byte(c[0]), byte(c[1]), byte(c[2]), byte(c[3])};
        for (int i = 0; i < 3; ++i) {
            static const int kAt[3] = {cpu::kVarTc0, cpu::kVarTc1, cpu::kVarTc2};
            const float* const uv = f.attr + kAt[i == 2 && s.texture_use.third_takes_second_place ? 1 : i];
            in.texture[i] = textures[i].rgba ? looked_up(*textures[i].rgba, textures[i].width, textures[i].height, s.sampling[i], uv[0], uv[1], s.sampling[i].linear_up)
                                             : Rgba{0, 0, 0, 255};   // a texture that's off: docs/renderer.md
        }
        const Rgba color = combine(s.combiner, in);
        if (s.alpha.on && !passes(s.alpha.pass, color.a, s.alpha_reference.value))
            return;
        const size_t where = size_t(f.y) * size_t(to.width) + size_t(f.x);
        uint8_t& stencil = depths.stencils[where];
        const auto keep = [&](StencilOp op) {
            if (s.stencil.on && s.write_depth.stencil)
                stencil = uint8_t((stencil & ~s.stencil_values.write_mask) | (stenciled(op, stencil, s.stencil_values.reference) & s.stencil_values.write_mask));
        };
        if (s.stencil.on && !passes(s.stencil.pass, s.stencil_values.reference & s.stencil_values.read_mask, stencil & s.stencil_values.read_mask))
            return keep(s.stencil_ops.fail);
        const uint32_t depth = uint32_t(std::clamp(f.depth, 0.0f, 1.0f) * float(kFar));
        if (s.depth.on && !passes(s.depth.pass, int(depth), int(depths.depths[where])))
            return keep(s.stencil_ops.depth_fail);
        keep(s.stencil_ops.both_pass);
        if (s.depth.write_depth && s.write_depth.depth)
            depths.depths[where] = depth;
        Rgba& there = to.pixels[where];
        uint8_t result[4] = {color.r, color.g, color.b, color.a};
        uint8_t before[4] = {there.r, there.g, there.b, there.a};
        if (s.mixing == Mixing::Blend) {
            const Four source = of(color), target = of(there);
            for (int k = 0; k < 4; ++k)
                result[k] = byte(mixed(k == 3 ? s.blend.alpha : s.blend.color, source.v[k], factor(k == 3 ? s.blend.source_alpha : s.blend.source_color, k, source, target, constant),
                                       target.v[k], factor(k == 3 ? s.blend.target_alpha : s.blend.target_color, k, source, target, constant)));
        } else if (s.logic == LogicOp::Keep) {
            return;
        }
        for (int k = 0; k < 4; ++k)
            if (s.depth.write_color[k] && s.write_color.on)
                before[k] = result[k];
        there = {before[0], before[1], before[2], before[3]};
        ++pixels;
    };
    for (size_t n = 0; n + 2 < corners.size(); n += 3)
        cpu::rasterize_triangle(&corners[n], view, cull, to.width, to.height, put);
}

}  // namespace albw_tests
