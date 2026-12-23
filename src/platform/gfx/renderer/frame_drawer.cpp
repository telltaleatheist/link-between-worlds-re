#include "frame_drawer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <optional>

namespace albw_gfx {

using namespace record;

namespace {

// Which of our shaders stands in for one of the game's: by the program's name (its fingerprint, docs/draw-record.md) and the shader's number in it.
struct StandIn {
    const char* program;
    uint8_t vertex;
    VertexShader ours;
};
constexpr StandIn kStandIns[] = {{"babb3763b8c00e11", 0, VertexShader::Layout},    // nwfont2_RectDrawerShader
                                 {"8788d9e1e771fc47", 0, VertexShader::Shape}};   // primitive_renderer_ctr

SDL_GPUCompareOp compare_of(Compare c) {
    switch (c) {
    case Compare::Never: return SDL_GPU_COMPAREOP_NEVER;
    case Compare::Equal: return SDL_GPU_COMPAREOP_EQUAL;
    case Compare::NotEqual: return SDL_GPU_COMPAREOP_NOT_EQUAL;
    case Compare::Less: return SDL_GPU_COMPAREOP_LESS;
    case Compare::LessOrEqual: return SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    case Compare::Greater: return SDL_GPU_COMPAREOP_GREATER;
    case Compare::GreaterOrEqual: return SDL_GPU_COMPAREOP_GREATER_OR_EQUAL;
    default: return SDL_GPU_COMPAREOP_ALWAYS;
    }
}

SDL_GPUStencilOp stencil_of(StencilOp op) {
    switch (op) {
    case StencilOp::Zero: return SDL_GPU_STENCILOP_ZERO;
    case StencilOp::Replace: return SDL_GPU_STENCILOP_REPLACE;
    case StencilOp::Increment: return SDL_GPU_STENCILOP_INCREMENT_AND_CLAMP;
    case StencilOp::Decrement: return SDL_GPU_STENCILOP_DECREMENT_AND_CLAMP;
    case StencilOp::Invert: return SDL_GPU_STENCILOP_INVERT;
    case StencilOp::IncrementWrap: return SDL_GPU_STENCILOP_INCREMENT_AND_WRAP;
    case StencilOp::DecrementWrap: return SDL_GPU_STENCILOP_DECREMENT_AND_WRAP;
    default: return SDL_GPU_STENCILOP_KEEP;
    }
}

SDL_GPUBlendOp blend_of(BlendOp op) {
    switch (op) {
    case BlendOp::Subtract: return SDL_GPU_BLENDOP_SUBTRACT;
    case BlendOp::ReverseSubtract: return SDL_GPU_BLENDOP_REVERSE_SUBTRACT;
    case BlendOp::Min: return SDL_GPU_BLENDOP_MIN;
    case BlendOp::Max: return SDL_GPU_BLENDOP_MAX;
    default: return SDL_GPU_BLENDOP_ADD;
    }
}

// SDL has the constant's color alone, whose alpha it uses for alpha: a constant alpha for color is asked for by a constant of four alphas (blend_color).
SDL_GPUBlendFactor factor_of(Factor f) {
    switch (f) {
    case Factor::Zero: return SDL_GPU_BLENDFACTOR_ZERO;
    case Factor::Source: return SDL_GPU_BLENDFACTOR_SRC_COLOR;
    case Factor::OneMinusSource: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    case Factor::Target: return SDL_GPU_BLENDFACTOR_DST_COLOR;
    case Factor::OneMinusTarget: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR;
    case Factor::SourceAlpha: return SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    case Factor::OneMinusSourceAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    case Factor::TargetAlpha: return SDL_GPU_BLENDFACTOR_DST_ALPHA;
    case Factor::OneMinusTargetAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA;
    case Factor::Constant: case Factor::ConstantAlpha: return SDL_GPU_BLENDFACTOR_CONSTANT_COLOR;
    case Factor::OneMinusConstant: case Factor::OneMinusConstantAlpha: return SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR;
    case Factor::SourceAlphaSaturated: return SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE;
    default: return SDL_GPU_BLENDFACTOR_ONE;
    }
}

SDL_GPUSamplerAddressMode wrap_of(TextureSampling::Wrap w) {
    return w == TextureSampling::Repeat ? SDL_GPU_SAMPLERADDRESSMODE_REPEAT : w == TextureSampling::MirroredRepeat ? SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT
                                                                                                             : SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
}

// The combiner's settings as the pixel shader takes them (shaders/combiner.hlsli).
PixelNumbers pixel_numbers(const State& s) {
    PixelNumbers n = {};
    const auto pack = [](const uint8_t* three, uint8_t last) { return three[0] | three[1] << 4 | three[2] << 8 | last << 12; };
    const auto color = [](int32_t* to, const Rgba& c) {
        const int32_t four[4] = {c.r, c.g, c.b, c.a};
        std::copy(four, four + 4, to);
    };
    for (int i = 0; i < 6; ++i) {
        const auto& t = s.combiner.stage[i];
        n.stages[i][0] = pack(t.color_source, t.color_op);
        n.stages[i][1] = pack(t.color_operand, t.color_scale);
        n.stages[i][2] = pack(t.alpha_source, t.alpha_op);
        n.stages[i][3] = pack(t.alpha_operand, t.alpha_scale);
        color(n.constants[i], t.constant);
    }
    color(n.kept, s.combiner.buffer_color);
    n.rules[0] = s.combiner.buffer_update_color | s.combiner.buffer_update_alpha << 4;
    n.rules[1] = int32_t(s.alpha.on ? s.alpha.pass : Compare::Always);
    n.rules[2] = s.alpha_reference.value;
    n.rules[3] = s.texture_use.third_takes_second_place;
    return n;
}

}  // namespace

void FrameDrawer::draw(const Frame& frame) {
    for (const Recorder::Range& r : recorder_->take_changed())   // pictures made from what was there before
        for (auto it = textures_.begin(); it != textures_.end();) {
            const uint64_t from = std::get<0>(it->first);
            if (from < uint64_t(r.address) + r.size && r.address < from + it->second.size) {
                renderer_->forget_texture(it->second.texture);
                it = textures_.erase(it);
            } else {
                ++it;
            }
        }
    for (const Event& e : frame.events)
        std::visit([&](const auto& what) { add(what); }, e);
    flush();
    ++report_.frames;
    if (frame.lists_not_told) {
        report_.left_out += frame.lists_not_told;
        report_.why["a list no one told of"] += frame.lists_not_told;
    }
}

void FrameDrawer::flush() {
    if (!draws_.empty()) {
        if (renderer_->draw(screen_, depths_, numbers_, draws_)) {
            report_.draws += draws_.size();
        } else {
            report_.left_out += draws_.size() - 1;
            leave(renderer_->problem());
        }
    }
    draws_.clear();
    numbers_.clear();
}

void FrameDrawer::add(const Fill& f) {
    flush();
    bool done;
    if (f.depth_stencil) {
        const Renderer::Depths to = screens_->depths_at(f.address, int(f.width), int(f.height));
        done = to >= 0 && renderer_->clear_depths(to, f.depth, f.stencil);
    } else {
        Clear c;
        c.color = true;
        const float rgba[4] = {f.value.r / 255.0f, f.value.g / 255.0f, f.value.b / 255.0f, f.value.a / 255.0f};
        std::copy(rgba, rgba + 4, c.rgba);
        const Renderer::Screen to = screens_->at(f.address, int(f.width), int(f.height));
        done = to >= 0 && renderer_->clear(to, c);
    }
    if (done)
        ++report_.fills;
    else
        leave(renderer_->problem());
}

void FrameDrawer::add(const Copy& c) {
    flush();
    const ScreenBuffers::Found from = screens_->find(c.from, bits_per_texel(c.from_format) / 8);
    if (from.screen < 0)
        return leave("a picture copied from where there is no screen");
    const int across = c.half_width ? 2 : 1, down = c.half_height ? 2 : 1;
    const Renderer::Screen to = screens_->at(c.to, c.to_width, c.to_height);
    const int width = std::min<int>(c.to_width, from.width / across), height = std::min<int>(c.to_height, (from.height - from.row) / down);
    if (to < 0 || !renderer_->copy(from.screen, {0, from.row, width * across, height * down}, to, {0, 0, width, height}, c.flip,
                                   across * down > 1 ? Filter::Linear : Filter::Nearest))
        return leave(renderer_->problem());
    ++report_.copies;
}

void FrameDrawer::add(const ByteCopy&) { leave("bytes copied by the GPU"); }

// The draw's vertices, in the order they are drawn and as triangles, put after the others that wait: the shader's first `inputs`, four numbers each.
bool FrameDrawer::vertices(const State& s, const Draw& d, int inputs) {
    const uint8_t* indices = nullptr;
    const uint32_t index_bytes = d.index == Draw::Halves ? 2 : 1;
    if (d.index != Draw::InOrder) {
        uint32_t left = 0;
        indices = recorder_->bytes(d.indices, &left);
        if (!indices || left / index_bytes < d.count)
            return false;
    }
    const auto number = [&](uint32_t n) -> uint64_t {
        uint32_t v = n;
        if (indices)
            v = d.index == Draw::Halves ? uint32_t(indices[2 * n] | indices[2 * n + 1] << 8) : indices[n];
        return uint64_t(v) + s.first_vertex.number;
    };
    static const uint32_t kBytes[4] = {1, 1, 2, 4};
    const uint8_t* froms[12] = {};
    uint32_t lefts[12] = {};
    for (int i = 0; i < inputs; ++i)
        if (s.input[i].from == Input::Array)
            froms[i] = recorder_->bytes(s.input[i].address, &lefts[i]);
    const auto put_input = [&](uint32_t n, int i) {
        const Input& in = s.input[i];
        const uint32_t bytes = kBytes[in.type], left = lefts[i];
        const uint8_t* const from = froms[i];
        float v[4] = {0, 0, 0, 1};
        if (in.from == Input::Same)
            std::copy(s.input_value[i].v, s.input_value[i].v + 4, v);
        if (in.from == Input::Array) {
            const uint64_t at = number(n) * in.stride;
            if (!from || at + in.count * bytes > left)
                return false;
            for (uint32_t k = 0; k < in.count && k < 4; ++k) {
                const uint8_t* const p = from + at + k * bytes;
                int16_t half;
                switch (in.type) {
                case Input::Int8: v[k] = int8_t(*p); break;
                case Input::UInt8: v[k] = *p; break;
                case Input::Int16: std::memcpy(&half, p, 2); v[k] = half; break;
                case Input::Float: std::memcpy(&v[k], p, 4); break;
                }
            }
        }
        numbers_.insert(numbers_.end(), v, v + 4);
        return true;
    };
    const auto put = [&](uint32_t n) {
        for (int i = 0; i < inputs; ++i)
            if (!put_input(n, i))
                return false;
        return true;
    };
    if (s.shape == Shape::Triangles || s.shape == Shape::ForGeometry) {
        for (uint32_t n = 0; n < d.count / 3 * 3; ++n)
            if (!put(n))
                return false;
        return true;
    }
    for (uint32_t n = 2; n < d.count; ++n) {   // each turned the same way round
        const uint32_t a = s.shape == Shape::Fan ? 0 : n - 2 + (n & 1), b = s.shape == Shape::Fan ? n - 1 : n - 1 - (n & 1);
        if (!put(a) || !put(b) || !put(n))
            return false;
    }
    return true;
}

bool FrameDrawer::texture(const State& s, int unit, ShaderDraw* to) {
    auto& t = to->textures[unit];
    const uint32_t address = s.image[unit].address[0];
    if (!s.texture_use.on[unit] || !address)
        return true;
    const TextureSampling& how = s.sampling[unit];
    if (how.kind != TextureSampling::Flat)
        return leave("a texture that isn't flat"), false;
    if (how.s == TextureSampling::ClampToBorder || how.t == TextureSampling::ClampToBorder)
        note("a texture's border drawn as its edge");
    if (how.mips != TextureSampling::NoMips && s.levels[unit].last > 0)
        note("a texture's smaller sizes not used");
    t.look.up = how.linear_up ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    t.look.down = how.linear_down ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    t.look.u = wrap_of(how.s);
    t.look.v = wrap_of(how.t);
    const uint16_t width = s.size[unit].width, height = s.size[unit].height;
    const TexFormat format = s.format[unit].format;
    const TextureKey key(address, width, height, format);
    const auto kept = textures_.find(key);
    if (kept != textures_.end()) {
        t.texture = kept->second.texture;
        return true;
    }
    uint32_t size = 0;
    const uint8_t* const bytes = recorder_->bytes(address, &size);
    if (!bytes) {
        const ScreenBuffers::Found found = screens_->find(address, bits_per_texel(format) / 8);
        if (found.screen < 0 || found.row || found.width != width || found.height != height)
            return leave("a texture with no bytes told of"), false;
        t.screen = found.screen;
        if (format == TexFormat::RGB8 || format == TexFormat::RGB565)   // ours keeps an alpha the 3DS's picture doesn't have
            to->pixel.rules[3] |= 2 << unit;
        return true;
    }
    std::vector<uint8_t> rgba(size_t(width) * height * 4);
    const DecodeStatus status = decode(format, bytes, size, width, height, rgba.data(), rgba.size());
    if (status != DecodeStatus::Ok)
        return leave(std::string("a texture: ") + status_text(status)), false;
    t.texture = renderer_->make_texture(width, height, rgba.data());
    if (t.texture < 0)
        return leave(renderer_->problem()), false;
    textures_[key] = {t.texture, uint32_t(encoded_size(format, width, height))};
    return true;
}

void FrameDrawer::add(const Drawn& drawn) {
    const State& s = drawn.state;
    const std::string program = recorder_->program_name(s.shader.program);
    const StandIn* const ours = std::find_if(std::begin(kStandIns), std::end(kStandIns), [&](const StandIn& i) { return i.program == program && i.vertex == s.shader.vertex; });
    if (ours == std::end(kStandIns) || s.shader.geometry >= 0)
        return leave("a shader with none of ours for it: " + program + "." + std::to_string(s.shader.vertex) + (s.shader.geometry >= 0 ? " with a geometry shader" : ""));
    if (s.shadow_output.on)
        return leave("a shadow written");
    if (s.lighting_on)
        note("a pixel's lighting not drawn");
    if (s.fog.on)
        note("fog not drawn");
    if (!s.color_buffer.address || !s.target_size.width || !s.target_size.height)
        return leave("a draw with no screen");

    ShaderDraw d;
    d.shader = ours->ours;
    const int width = s.target_size.width, height = s.target_size.height;

    // The pixels: a depth or stencil test, blending and what is written.
    auto& ds = d.rules.depth_stencil;
    const bool stencil_kept = s.write_depth.stencil && s.depth_buffer.stencil;
    const bool writes_depth = s.depth.write_depth && s.write_depth.depth, writes_stencil = s.stencil.on && stencil_kept && s.stencil_values.write_mask;
    if ((s.depth.on && s.depth.pass != Compare::Always) || writes_depth) {
        ds.enable_depth_test = true;   // SDL writes no depth without one
        ds.enable_depth_write = writes_depth;
        ds.compare_op = s.depth.on ? compare_of(s.depth.pass) : SDL_GPU_COMPAREOP_ALWAYS;
    }
    if (s.stencil.on && (s.stencil.pass != Compare::Always || writes_stencil)) {
        ds.enable_stencil_test = true;
        ds.compare_mask = s.stencil_values.read_mask;
        ds.write_mask = stencil_kept ? s.stencil_values.write_mask : uint8_t(0);
        ds.front_stencil_state = {stencil_of(s.stencil_ops.fail), stencil_of(s.stencil_ops.both_pass), stencil_of(s.stencil_ops.depth_fail), compare_of(s.stencil.pass)};
        ds.back_stencil_state = ds.front_stencil_state;
        d.stencil_reference = s.stencil_values.reference;
    }
    auto& b = d.rules.blend;
    uint8_t written = 0;
    for (int k = 0; k < 4; ++k)
        written |= uint8_t(s.depth.write_color[k] && s.write_color.on ? 1 << k : 0);
    if (s.mixing == Mixing::Blend) {
        const BlendRule& r = s.blend;
        b.enable_blend = true;
        b.src_color_blendfactor = factor_of(r.source_color);
        b.dst_color_blendfactor = factor_of(r.target_color);
        b.color_blend_op = blend_of(r.color);
        b.src_alpha_blendfactor = factor_of(r.source_alpha);
        b.dst_alpha_blendfactor = factor_of(r.target_alpha);
        b.alpha_blend_op = blend_of(r.alpha);
        bool color = false, alpha = false;
        for (const Factor f : {r.source_color, r.target_color}) {
            color = color || f == Factor::Constant || f == Factor::OneMinusConstant;
            alpha = alpha || f == Factor::ConstantAlpha || f == Factor::OneMinusConstantAlpha;
        }
        if (color && alpha)
            note("a constant color and its alpha blended with at once");
        const Rgba& c = s.blend_color.value;
        const uint8_t four[4] = {alpha ? c.a : c.r, alpha ? c.a : c.g, alpha ? c.a : c.b, c.a};
        for (int k = 0; k < 4; ++k)
            d.blend_color[k] = four[k] / 255.0f;
    } else if (s.logic == LogicOp::Keep) {
        written = 0;
    } else if (s.logic != LogicOp::Copy) {
        return leave("a color combined bit by bit");
    }
    b.enable_color_write_mask = true;
    b.color_write_mask = written;
    d.rules.cull = s.cull == Cull::None ? SDL_GPU_CULLMODE_NONE : s.cull == Cull::CounterClockwise ? SDL_GPU_CULLMODE_FRONT : SDL_GPU_CULLMODE_BACK;

    // Where in the screen, from its top left.
    d.viewport = {s.viewport.x, float(height) - s.viewport.y - s.viewport.height, s.viewport.width, s.viewport.height, 0, 1};
    d.scissor = {0, 0, width, height};
    if (s.scissor.mode == ScissorMode::Outside)
        return leave("a rectangle that isn't drawn in");
    if (s.scissor.mode == ScissorMode::Inside) {
        const int left = std::min<int>(s.scissor.left, width), right = std::min(s.scissor.right + 1, width);
        const int top = std::max(height - s.scissor.top - 1, 0), low = std::clamp(height - s.scissor.bottom, 0, height);
        if (right <= left || low <= top)
            return;   // nothing of it is seen
        d.scissor = {left, top, right - left, low - top};
    }
    // The near and far ends are cut where the depth we make of z ends, which is where the 3DS cuts z itself with the usual scale of -1.
    if (s.depth_scale.by_w && ds.enable_depth_test)
        note("a depth counted by w");
    d.vertex.depth_rule[0] = s.depth_scale.scale;
    d.vertex.depth_rule[1] = s.depth_offset.offset;

    for (int i = 0; i < 96; ++i)
        std::copy(s.rows[0][i].v, s.rows[0][i].v + 4, d.vertex.rows[i]);
    d.vertex.switches[0] = s.switches[0];
    d.pixel = pixel_numbers(s);
    for (int i = 0; i < 3; ++i)
        if (!texture(s, i, &d))
            return;

    if (!screens_->has(s.color_buffer.address, s.depth_buffer.address, width, height))
        flush();   // one made anew takes the place of one that draws may wait for
    const Renderer::Screen screen = screens_->at(s.color_buffer.address, width, height);
    const Renderer::Depths depths = s.depth_buffer.address ? screens_->depths_at(s.depth_buffer.address, width, height) : -1;
    if (screen < 0 || (s.depth_buffer.address && depths < 0))
        return leave(renderer_->problem());
    if (depths < 0 && (ds.enable_depth_test || ds.enable_stencil_test))
        note("a depth or stencil test with nothing to test against");
    for (const auto& t : d.textures)
        if (t.screen == screen)
            return leave("a screen drawn in itself");
    if (screen != screen_ || depths != depths_)
        flush();
    screen_ = screen;
    depths_ = depths;
    const int inputs = inputs_of(d.shader);
    const size_t each = 4 * size_t(inputs);
    numbers_.resize((numbers_.size() + each - 1) / each * each);   // a vertex's place is counted in vertices of its size
    const size_t before = numbers_.size();
    if (!vertices(s, drawn.draw, inputs)) {
        numbers_.resize(before);
        return leave("vertices with no bytes told of");
    }
    d.first = uint32_t(before / each);
    d.count = uint32_t((numbers_.size() - before) / each);
    if (d.count)
        draws_.push_back(d);
}

}  // namespace albw_gfx
