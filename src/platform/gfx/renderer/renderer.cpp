#include "renderer.h"

#include <algorithm>
#include <cstddef>
#include <cstring>
#include <utility>

namespace albw_gfx {

namespace {

constexpr SDL_GPUTextureFormat kColorFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUShaderFormat kShaderFormats = SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXIL | SDL_GPU_SHADERFORMAT_MSL;
constexpr float kPlain[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

bool inside(const Rect& r, int width, int height) {
    return r.x >= 0 && r.y >= 0 && r.width > 0 && r.height > 0 && r.width <= width - r.x && r.height <= height - r.y;
}

}  // namespace

bool Image::save_png(const std::string& path, std::string* why) const {
    bool saved = false;
    if (width > 0 && height > 0 && rgba.size() == size_t(width) * size_t(height) * 4)
        if (SDL_Surface* s = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32)) {
            for (int y = 0; y < height; ++y)
                std::memcpy(static_cast<uint8_t*>(s->pixels) + ptrdiff_t(y) * s->pitch, &rgba[size_t(y) * size_t(width) * 4], size_t(width) * 4);
            saved = SDL_SavePNG(s, path.c_str());
            SDL_DestroySurface(s);
        }
    if (!saved && why)
        *why = std::string("the picture could not be saved: ") + SDL_GetError();
    return saved;
}

std::unique_ptr<Renderer> Renderer::open(SDL_Window* window, const VideoConfig& config, NoRenderer* failed, bool debug, const BuiltShader* shaders,
                                         unsigned shader_count) {
    std::unique_ptr<Renderer> r(new Renderer);
    r->device_ = SDL_CreateGPUDevice(kShaderFormats, debug, nullptr);
    const bool no_graphics = !r->device_;
    if (no_graphics)
        r->fail("no graphics device");
    else if (r->make_shaders(shaders, shader_count) && r->start(window, config))
        return r;
    if (failed)
        *failed = {no_graphics, r->problem_};
    return nullptr;
}

bool Renderer::make_shaders(const BuiltShader* shaders, unsigned count) {
    const SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device_);
    const bool metal = formats & SDL_GPU_SHADERFORMAT_MSL, direct3d = formats & SDL_GPU_SHADERFORMAT_DXIL;
    const struct {
        const char* name;
        uint32_t samplers, numbers;
        SDL_GPUShader** to;
    } wanted[] = {{"plain_vertex", 0, 1, &vertex_}, {"plain_color", 0, 0, &color_}, {"plain_textured", 1, 0, &textured_}, {"layout_place", 0, 1, &layout_},
                  {"shape_place", 0, 1, &shape_}, {"combined", 3, 1, &combined_}};
    for (const auto& w : wanted) {
        const std::string what = std::string("the shader ") + w.name + " could not be made";
        const BuiltShader* const b = std::find_if(shaders, shaders + count, [&](const BuiltShader& s) { return std::strcmp(s.name, w.name) == 0; });
        if (b == shaders + count) {
            SDL_SetError("it is not among the built ones");
            return fail(what.c_str());
        }
        const ShaderBytes& form = metal ? b->msl : direct3d ? b->dxil : b->spirv;
        SDL_GPUShaderCreateInfo s = {};
        s.format = metal ? SDL_GPU_SHADERFORMAT_MSL : direct3d ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV;
        s.code = form.data;
        s.code_size = form.size;
        s.entrypoint = b->name;
        s.stage = b->vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
        s.num_uniform_buffers = w.numbers;
        s.num_samplers = w.samplers;
        *w.to = SDL_CreateGPUShader(device_, &s);
        if (!*w.to)
            return fail(what.c_str());
    }
    return true;
}

bool Renderer::start(SDL_Window* window, const VideoConfig& config) {
    // SDL promises one of the two (docs/drawing-to-screen.md); 24 bits is what the 3DS has.
    for (const SDL_GPUTextureFormat f : {SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT, SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT})
        if (depth_format_ == SDL_GPU_TEXTUREFORMAT_INVALID &&
            SDL_GPUTextureSupportsFormat(device_, f, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
            depth_format_ = f;
    if (depth_format_ == SDL_GPU_TEXTUREFORMAT_INVALID)
        return fail("no depth format with a stencil");
    for (const Filter f : {Filter::Nearest, Filter::Linear}) {
        SDL_GPUSamplerCreateInfo s = {};
        s.min_filter = s.mag_filter = f == Filter::Linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
        s.address_mode_u = s.address_mode_v = s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        samplers_[int(f)] = SDL_CreateGPUSampler(device_, &s);
        if (!samplers_[int(f)])
            return fail("no sampler");
    }
    if (window) {
        if (!SDL_ClaimWindowForGPUDevice(device_, window))
            return fail("the window can't show the graphics card's pictures");
        window_ = window;
        const SDL_GPUPresentMode at_once =
            SDL_WindowSupportsGPUPresentMode(device_, window, SDL_GPU_PRESENTMODE_MAILBOX) ? SDL_GPU_PRESENTMODE_MAILBOX
            : SDL_WindowSupportsGPUPresentMode(device_, window, SDL_GPU_PRESENTMODE_IMMEDIATE) ? SDL_GPU_PRESENTMODE_IMMEDIATE
                                                                                            : SDL_GPU_PRESENTMODE_VSYNC;
        if (!config.vsync && !SDL_SetGPUSwapchainParameters(device_, window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, at_once))
            return fail("the window's refresh could not be set");
    }
    return true;
}

Renderer::~Renderer() {
    if (!device_)
        return;
    if (commands_)
        SDL_SubmitGPUCommandBuffer(commands_);
    SDL_WaitForGPUIdle(device_);
    for (const PipelineKept& p : pipelines_)
        SDL_ReleaseGPUGraphicsPipeline(device_, p.pipe);
    for (const RulesKept& p : rules_)
        SDL_ReleaseGPUGraphicsPipeline(device_, p.pipe);
    for (const LookKept& l : looks_)
        SDL_ReleaseGPUSampler(device_, l.sampler);
    for (SDL_GPUShader* const s : {vertex_, color_, textured_, layout_, shape_, combined_})
        SDL_ReleaseGPUShader(device_, s);
    for (const ScreenParts& s : screens_) {
        SDL_ReleaseGPUTexture(device_, s.color);
        SDL_ReleaseGPUTexture(device_, s.depth);
    }
    for (const auto* all : {&textures_, &depths_})
        for (SDL_GPUTexture* const t : *all)
            SDL_ReleaseGPUTexture(device_, t);
    for (SDL_GPUSampler* const s : samplers_)
        SDL_ReleaseGPUSampler(device_, s);
    SDL_ReleaseGPUBuffer(device_, vertices_);
    SDL_ReleaseGPUTransferBuffer(device_, vertices_up_);
    if (window_)
        SDL_ReleaseWindowFromGPUDevice(device_, window_);
    SDL_DestroyGPUDevice(device_);
}

bool Renderer::fail(const char* what) {
    problem_ = std::string(what) + ": " + SDL_GetError();
    return false;
}

const char* Renderer::api() const { return SDL_GetGPUDeviceDriver(device_); }

SDL_GPUCommandBuffer* Renderer::commands() {
    if (!commands_) {
        commands_ = SDL_AcquireGPUCommandBuffer(device_);
        if (!commands_)
            fail("no command buffer");
    }
    return commands_;
}

bool Renderer::send() {
    if (!commands_)
        return true;
    SDL_GPUCommandBuffer* const c = commands_;
    commands_ = nullptr;
    return SDL_SubmitGPUCommandBuffer(c) || fail("the graphics card did not take its work");
}

namespace {

// A place for one more: one that was let go, or a new one at the end.
template <typename T, typename Free>
int room_for(std::vector<T>& all, Free is_free) {
    const auto it = std::find_if(all.begin(), all.end(), is_free);
    if (it != all.end())
        return int(it - all.begin());
    all.push_back({});
    return int(all.size()) - 1;
}
bool gone(const SDL_GPUTexture* t) { return !t; }

}  // namespace

SDL_GPUTexture* Renderer::make_depth_texture(int width, int height) {
    SDL_GPUTextureCreateInfo t = {};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = depth_format_;
    t.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    t.width = uint32_t(std::max(width, 0));
    t.height = uint32_t(std::max(height, 0));
    t.layer_count_or_depth = t.num_levels = 1;
    return SDL_CreateGPUTexture(device_, &t);
}

Renderer::Depths Renderer::make_depths(int width, int height) {
    SDL_GPUTexture* const t = make_depth_texture(width, height);
    if (!t) {
        fail("no room for depths");
        return -1;
    }
    const Depths made = room_for(depths_, gone);
    depths_[size_t(made)] = t;
    return clear_depths(made, 1, 0) ? made : -1;
}

void Renderer::forget_screen(Screen screen) {
    ScreenParts& s = screens_.at(size_t(screen));
    SDL_ReleaseGPUTexture(device_, s.color);
    SDL_ReleaseGPUTexture(device_, s.depth);
    s = {};
}

void Renderer::forget_depths(Depths depths) {
    SDL_ReleaseGPUTexture(device_, std::exchange(depths_.at(size_t(depths)), nullptr));
}

void Renderer::forget_texture(Texture texture) {
    SDL_ReleaseGPUTexture(device_, std::exchange(textures_.at(size_t(texture)), nullptr));
}

Renderer::Screen Renderer::make_screen(int width, int height, bool with_depths) {
    SDL_GPUTextureCreateInfo t = {};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = kColorFormat;
    t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width = uint32_t(std::max(width, 0));
    t.height = uint32_t(std::max(height, 0));
    t.layer_count_or_depth = t.num_levels = 1;
    ScreenParts s = {SDL_CreateGPUTexture(device_, &t), nullptr, width, height};
    if (s.color && with_depths)
        s.depth = make_depth_texture(width, height);
    if (!s.color || (with_depths && !s.depth)) {
        fail("no room for a screen");
        SDL_ReleaseGPUTexture(device_, s.color);
        return -1;
    }
    const Screen made = room_for(screens_, [](const ScreenParts& p) { return !p.color; });
    screens_[size_t(made)] = s;
    // A new picture holds whatever was in its memory.
    Clear all;
    all.color = all.depth_stencil = true;
    return clear(made, all) ? made : -1;
}

Renderer::Texture Renderer::make_texture(int width, int height, const uint8_t* rgba) {
    SDL_GPUCommandBuffer* const c = commands();
    if (!c)
        return -1;
    SDL_GPUTextureCreateInfo t = {};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = kColorFormat;
    t.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width = uint32_t(std::max(width, 0));
    t.height = uint32_t(std::max(height, 0));
    t.layer_count_or_depth = t.num_levels = 1;
    const uint32_t bytes = t.width * t.height * 4;
    SDL_GPUTransferBufferCreateInfo b = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, bytes, 0};
    SDL_GPUTexture* const texture = SDL_CreateGPUTexture(device_, &t);
    SDL_GPUTransferBuffer* const up = texture ? SDL_CreateGPUTransferBuffer(device_, &b) : nullptr;
    void* const at = up ? SDL_MapGPUTransferBuffer(device_, up, false) : nullptr;
    if (!at) {
        fail("no room for a texture");
        SDL_ReleaseGPUTexture(device_, texture);
        SDL_ReleaseGPUTransferBuffer(device_, up);
        return -1;
    }
    std::memcpy(at, rgba, bytes);
    SDL_UnmapGPUTransferBuffer(device_, up);
    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(c);
    const SDL_GPUTextureTransferInfo from = {up, 0, t.width, t.height};
    const SDL_GPUTextureRegion to = {texture, 0, 0, 0, 0, 0, t.width, t.height, 1};
    SDL_UploadToGPUTexture(pass, &from, &to, false);
    SDL_EndGPUCopyPass(pass);
    SDL_ReleaseGPUTransferBuffer(device_, up);   // kept by SDL until the copy is done
    const Texture made = room_for(textures_, gone);
    textures_[size_t(made)] = texture;
    return made;
}

bool Renderer::clear(Screen screen, const Clear& what) {
    SDL_GPUCommandBuffer* const c = commands();
    if (!c)
        return false;
    const ScreenParts& s = screens_.at(size_t(screen));
    SDL_GPUColorTargetInfo color = {};
    color.texture = s.color;
    color.clear_color = {what.rgba[0], what.rgba[1], what.rgba[2], what.rgba[3]};
    color.load_op = what.color ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo depth = {};
    depth.texture = s.depth;
    depth.clear_depth = what.depth;
    depth.clear_stencil = what.stencil;
    depth.load_op = depth.stencil_load_op = what.depth_stencil ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    depth.store_op = depth.stencil_store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(c, &color, 1, s.depth ? &depth : nullptr);
    if (!pass)
        return fail("a screen could not be cleared");
    SDL_EndGPURenderPass(pass);
    return true;
}

bool Renderer::clear_depths(Depths depths, float depth, uint8_t stencil) {
    SDL_GPUCommandBuffer* const c = commands();
    if (!c)
        return false;
    SDL_GPUDepthStencilTargetInfo d = {};
    d.texture = depths_.at(size_t(depths));
    d.clear_depth = depth;
    d.clear_stencil = stencil;
    d.load_op = d.stencil_load_op = SDL_GPU_LOADOP_CLEAR;
    d.store_op = d.stencil_store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(c, nullptr, 0, &d);
    if (!pass)
        return fail("depths could not be cleared");
    SDL_EndGPURenderPass(pass);
    return true;
}

SDL_GPUGraphicsPipeline* Renderer::pipeline(bool on_window, bool textured, Blend blend, Depth depth) {
    for (const PipelineKept& p : pipelines_)
        if (p.on_window == on_window && p.textured == textured && p.blend == blend && p.depth == depth)
            return p.pipe;
    const SDL_GPUVertexBufferDescription buffer = {0, sizeof(Vertex), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    const SDL_GPUVertexAttribute attributes[3] = {{0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, position)},
                                                  {1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(Vertex, color)},
                                                  {2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(Vertex, uv)}};
    SDL_GPUColorTargetDescription target = {};
    target.format = on_window ? SDL_GetGPUSwapchainTextureFormat(device_, window_) : kColorFormat;
    if (blend == Blend::Alpha) {
        target.blend_state.enable_blend = true;
        target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
        target.blend_state.color_blend_op = target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    }
    SDL_GPUGraphicsPipelineCreateInfo p = {};
    p.vertex_shader = vertex_;
    p.fragment_shader = textured ? textured_ : color_;
    p.vertex_input_state = {&buffer, 1, attributes, 3};
    p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    p.rasterizer_state.enable_depth_clip = true;
    if (depth == Depth::LessWrites) {
        p.depth_stencil_state.enable_depth_test = p.depth_stencil_state.enable_depth_write = true;
        p.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
    }
    p.target_info.color_target_descriptions = &target;
    p.target_info.num_color_targets = 1;
    p.target_info.has_depth_stencil_target = !on_window;
    p.target_info.depth_stencil_format = on_window ? SDL_GPU_TEXTUREFORMAT_INVALID : depth_format_;
    SDL_GPUGraphicsPipeline* const pipe = SDL_CreateGPUGraphicsPipeline(device_, &p);
    if (pipe)
        pipelines_.push_back({on_window, textured, blend, depth, pipe});
    else
        fail("a way of drawing could not be made");
    return pipe;
}

// The vertices sent ahead of the draw that uses them. The upload is written to at once, so each time it is SDL's next one and an earlier draw keeps its
// own; the copy into the buffer is done in its turn among the draws.
bool Renderer::upload(const void* vertices, size_t size) {
    const uint32_t bytes = uint32_t(size);
    if (bytes > vertices_size_) {
        SDL_ReleaseGPUBuffer(device_, vertices_);
        SDL_ReleaseGPUTransferBuffer(device_, vertices_up_);
        vertices_size_ = std::max<uint32_t>(bytes, 0x10000);
        const SDL_GPUBufferCreateInfo b = {SDL_GPU_BUFFERUSAGE_VERTEX, vertices_size_, 0};
        const SDL_GPUTransferBufferCreateInfo u = {SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, vertices_size_, 0};
        vertices_ = SDL_CreateGPUBuffer(device_, &b);
        vertices_up_ = SDL_CreateGPUTransferBuffer(device_, &u);
    }
    void* const at = vertices_ && vertices_up_ ? SDL_MapGPUTransferBuffer(device_, vertices_up_, true) : nullptr;
    if (!at) {
        vertices_size_ = 0;
        return fail("no room for the vertices");
    }
    std::memcpy(at, vertices, bytes);
    SDL_UnmapGPUTransferBuffer(device_, vertices_up_);
    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands_);
    const SDL_GPUTransferBufferLocation from = {vertices_up_, 0};
    const SDL_GPUBufferRegion to = {vertices_, 0, bytes};
    SDL_UploadToGPUBuffer(pass, &from, &to, false);
    SDL_EndGPUCopyPass(pass);
    return true;
}

bool Renderer::draw_in(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* pipe, uint32_t vertices, const float matrix[16], SDL_GPUTexture* texture,
                       Filter filter) {
    if (!pass)
        return fail("nothing could be drawn");
    SDL_BindGPUGraphicsPipeline(pass, pipe);
    const SDL_GPUBufferBinding buffer = {vertices_, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
    if (texture) {
        const SDL_GPUTextureSamplerBinding t = {texture, samplers_[int(filter)]};
        SDL_BindGPUFragmentSamplers(pass, 0, &t, 1);
    }
    SDL_PushGPUVertexUniformData(commands_, 0, matrix, 16 * sizeof(float));
    SDL_DrawGPUPrimitives(pass, vertices, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    return true;
}

bool Renderer::draw(Screen screen, const std::vector<Vertex>& triangles, const float matrix[16], Texture texture, Filter filter, Blend blend,
                    Depth depth) {
    if (triangles.empty())
        return true;
    const ScreenParts& s = screens_.at(size_t(screen));
    if (!s.depth) {
        SDL_SetError("the screen has no depth of its own");
        return fail("nothing could be drawn");
    }
    SDL_GPUTexture* const picture = texture < 0 ? nullptr : textures_.at(size_t(texture));
    SDL_GPUGraphicsPipeline* const pipe = pipeline(false, picture != nullptr, blend, depth);
    if (!pipe || !commands() || !upload(triangles.data(), triangles.size() * sizeof(Vertex)))
        return false;
    SDL_GPUColorTargetInfo color = {};
    color.texture = s.color;
    color.load_op = SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo d = {};
    d.texture = s.depth;
    d.load_op = d.stencil_load_op = SDL_GPU_LOADOP_LOAD;
    d.store_op = d.stencil_store_op = SDL_GPU_STOREOP_STORE;
    return draw_in(SDL_BeginGPURenderPass(commands_, &color, 1, &d), pipe, uint32_t(triangles.size()), matrix, picture, filter);
}

SDL_GPUGraphicsPipeline* Renderer::pipeline(VertexShader shader, const PixelRules& rules, bool with_depths) {
    for (const RulesKept& p : rules_)
        if (p.shader == shader && p.with_depths == with_depths && std::memcmp(&p.rules, &rules, sizeof rules) == 0)
            return p.pipe;
    const uint32_t inputs = uint32_t(inputs_of(shader)), four = 4 * sizeof(float);
    const SDL_GPUVertexBufferDescription buffer = {0, inputs * four, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0};
    SDL_GPUVertexAttribute numbers[3];
    for (uint32_t i = 0; i < inputs; ++i)
        numbers[i] = {i, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, i * four};
    SDL_GPUColorTargetDescription target = {};
    target.format = kColorFormat;
    target.blend_state = rules.blend;
    SDL_GPUGraphicsPipelineCreateInfo p = {};
    p.vertex_shader = shader == VertexShader::Shape ? shape_ : layout_;
    p.fragment_shader = combined_;
    p.vertex_input_state = {&buffer, 1, numbers, inputs};
    p.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    p.rasterizer_state.enable_depth_clip = true;
    p.rasterizer_state.cull_mode = rules.cull;
    p.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    if (with_depths)
        p.depth_stencil_state = rules.depth_stencil;
    p.target_info.color_target_descriptions = &target;
    p.target_info.num_color_targets = 1;
    p.target_info.has_depth_stencil_target = with_depths;
    p.target_info.depth_stencil_format = with_depths ? depth_format_ : SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUGraphicsPipeline* const pipe = SDL_CreateGPUGraphicsPipeline(device_, &p);
    if (!pipe) {
        fail("a way of drawing could not be made");
        return nullptr;
    }
    RulesKept kept = {shader, {}, with_depths, pipe};
    std::memcpy(&kept.rules, &rules, sizeof rules);   // the bytes between the fields too
    rules_.push_back(kept);
    return pipe;
}

SDL_GPUSampler* Renderer::sampler(const Look& look) {
    for (const LookKept& l : looks_)
        if (l.look.up == look.up && l.look.down == look.down && l.look.u == look.u && l.look.v == look.v)
            return l.sampler;
    SDL_GPUSamplerCreateInfo s = {};
    s.mag_filter = look.up;
    s.min_filter = look.down;
    s.address_mode_u = look.u;
    s.address_mode_v = look.v;
    s.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    SDL_GPUSampler* const made = SDL_CreateGPUSampler(device_, &s);
    if (made)
        looks_.push_back({look, made});
    else
        fail("no sampler");
    return made;
}

bool Renderer::draw(Screen screen, Depths depths, const std::vector<float>& vertices, const std::vector<ShaderDraw>& draws) {
    if (draws.empty())
        return true;
    const uint8_t black[4] = {0, 0, 0, 255};
    if (nothing_ < 0)
        nothing_ = make_texture(1, 1, black);
    const ScreenParts& s = screens_.at(size_t(screen));
    if (nothing_ < 0 || !commands() || !upload(vertices.data(), vertices.size() * sizeof(float)))
        return false;
    // What each needs, made before the pass starts: a pass once begun has to be ended.
    struct Ready {
        SDL_GPUGraphicsPipeline* pipe;
        SDL_GPUTextureSamplerBinding textures[3];
    };
    std::vector<Ready> ready;
    for (const ShaderDraw& d : draws) {
        Ready r = {pipeline(d.shader, d.rules, depths >= 0), {}};
        if (!r.pipe)
            return false;
        for (int i = 0; i < 3; ++i) {
            const auto& t = d.textures[i];
            r.textures[i].texture = t.screen >= 0 ? screens_.at(size_t(t.screen)).color : textures_.at(size_t(t.texture >= 0 ? t.texture : nothing_));
            r.textures[i].sampler = sampler(t.look);
            if (!r.textures[i].sampler)
                return false;
            if (!r.textures[i].texture || t.screen == screen) {
                SDL_SetError("a texture that was let go, or the screen itself");
                return fail("nothing could be drawn");
            }
        }
        ready.push_back(r);
    }
    SDL_GPUColorTargetInfo color = {};
    color.texture = s.color;
    color.load_op = SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo d = {};
    d.texture = depths >= 0 ? depths_.at(size_t(depths)) : nullptr;
    d.load_op = d.stencil_load_op = SDL_GPU_LOADOP_LOAD;
    d.store_op = d.stencil_store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands_, &color, 1, d.texture ? &d : nullptr);
    if (!pass)
        return fail("nothing could be drawn");
    const SDL_GPUBufferBinding buffer = {vertices_, 0};
    SDL_BindGPUVertexBuffers(pass, 0, &buffer, 1);
    for (size_t i = 0; i < draws.size(); ++i) {
        const ShaderDraw& w = draws[i];
        SDL_BindGPUGraphicsPipeline(pass, ready[i].pipe);
        SDL_BindGPUFragmentSamplers(pass, 0, ready[i].textures, 3);
        SDL_SetGPUViewport(pass, &w.viewport);
        SDL_SetGPUScissor(pass, &w.scissor);
        SDL_SetGPUBlendConstants(pass, {w.blend_color[0], w.blend_color[1], w.blend_color[2], w.blend_color[3]});
        SDL_SetGPUStencilReference(pass, w.stencil_reference);
        SDL_PushGPUVertexUniformData(commands_, 0, &w.vertex, sizeof w.vertex);
        SDL_PushGPUFragmentUniformData(commands_, 0, &w.pixel, sizeof w.pixel);
        SDL_DrawGPUPrimitives(pass, w.count, 1, w.first, 0);
    }
    SDL_EndGPURenderPass(pass);
    return true;
}

bool Renderer::copy(Screen from, const Rect& source, Screen to, const Rect& target, bool flip, Filter filter) {
    const ScreenParts &a = screens_.at(size_t(from)), &b = screens_.at(size_t(to));
    if (from == to || !inside(source, a.width, a.height) || !inside(target, b.width, b.height)) {
        SDL_SetError("the same screen, or a piece outside it");
        return fail("a screen could not be copied");
    }
    if (!commands())
        return false;
    SDL_GPUBlitInfo blit = {};
    blit.source = {a.color, 0, 0, uint32_t(source.x), uint32_t(source.y), uint32_t(source.width), uint32_t(source.height)};
    blit.destination = {b.color, 0, 0, uint32_t(target.x), uint32_t(target.y), uint32_t(target.width), uint32_t(target.height)};
    blit.load_op = SDL_GPU_LOADOP_LOAD;
    blit.flip_mode = flip ? SDL_FLIP_VERTICAL : SDL_FLIP_NONE;
    blit.filter = filter == Filter::Linear ? SDL_GPU_FILTER_LINEAR : SDL_GPU_FILTER_NEAREST;
    SDL_BlitGPUTexture(commands_, &blit);
    return true;
}

bool Renderer::read(Screen screen, Image* out) {
    const ScreenParts& s = screens_.at(size_t(screen));
    if (!commands())
        return false;
    const uint32_t bytes = uint32_t(s.width) * uint32_t(s.height) * 4;
    const SDL_GPUTransferBufferCreateInfo b = {SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD, bytes, 0};
    SDL_GPUTransferBuffer* const down = SDL_CreateGPUTransferBuffer(device_, &b);
    if (!down)
        return fail("no room to read a screen");
    SDL_GPUCopyPass* const pass = SDL_BeginGPUCopyPass(commands_);
    const SDL_GPUTextureRegion from = {s.color, 0, 0, 0, 0, 0, uint32_t(s.width), uint32_t(s.height), 1};
    const SDL_GPUTextureTransferInfo to = {down, 0, uint32_t(s.width), uint32_t(s.height)};
    SDL_DownloadFromGPUTexture(pass, &from, &to);
    SDL_EndGPUCopyPass(pass);
    SDL_GPUFence* fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands_);
    commands_ = nullptr;
    const void* const at = fence && SDL_WaitForGPUFences(device_, true, &fence, 1) ? SDL_MapGPUTransferBuffer(device_, down, false) : nullptr;
    if (at) {
        out->width = s.width;
        out->height = s.height;
        out->rgba.assign(static_cast<const uint8_t*>(at), static_cast<const uint8_t*>(at) + bytes);
        SDL_UnmapGPUTransferBuffer(device_, down);
    } else {
        fail("a screen could not be read");
    }
    if (fence)
        SDL_ReleaseGPUFence(device_, fence);
    SDL_ReleaseGPUTransferBuffer(device_, down);
    return at != nullptr;
}

// The screen as large as fits in `width` by `height`, the rest black.
bool Renderer::fit(Screen screen, bool turned, SDL_GPUTexture* to, SDL_GPUTexture* to_depth, uint32_t width, uint32_t height) {
    const ScreenParts& s = screens_.at(size_t(screen));
    SDL_GPUGraphicsPipeline* const pipe = pipeline(!to_depth, true, Blend::None, Depth::None);
    const float across = float(turned ? s.height : s.width), down = float(turned ? s.width : s.height);
    const float scale = std::min(float(width) / across, float(height) / down);
    const float x = across * scale / float(width), y = down * scale / float(height);
    // The four corners as they are seen, left to right and top to bottom, and where each is in the screen's own picture.
    std::vector<Vertex> v;
    for (const int k : {0, 1, 2, 2, 1, 3}) {
        const float right = float(k & 1), low = float(k >> 1);
        v.push_back({{right * 2 * x - x, y - low * 2 * y, 0, 1}, {1, 1, 1, 1}, {turned ? 1 - low : right, turned ? right : low}});
    }
    if (!pipe || !upload(v.data(), v.size() * sizeof(Vertex)))
        return false;
    SDL_GPUColorTargetInfo color = {};
    color.texture = to;
    color.clear_color = {0, 0, 0, 1};
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo depth = {};
    depth.texture = to_depth;
    depth.load_op = depth.stencil_load_op = SDL_GPU_LOADOP_LOAD;
    depth.store_op = depth.stencil_store_op = SDL_GPU_STOREOP_STORE;
    return draw_in(SDL_BeginGPURenderPass(commands_, &color, 1, to_depth ? &depth : nullptr), pipe, uint32_t(v.size()), kPlain, s.color, Filter::Linear);
}

bool Renderer::show_in(Screen screen, Screen to, bool turned) {
    const ScreenParts& t = screens_.at(size_t(to));
    if (screen == to || !t.depth) {
        SDL_SetError("it is the same screen, or has no depth of its own");
        return fail("a screen could not be shown in another");
    }
    return commands() && fit(screen, turned, t.color, t.depth, uint32_t(t.width), uint32_t(t.height));
}

bool Renderer::show(Screen screen, bool turned) {
    if (!window_ || !commands())
        return false;
    SDL_GPUTexture* picture = nullptr;
    uint32_t width = 0, height = 0;
    if (!SDL_AcquireGPUSwapchainTexture(commands_, window_, &picture, &width, &height))
        return fail("the window has no picture");
    const bool drawn = picture && fit(screen, turned, picture, nullptr, width, height);
    return send() && drawn;
}

}  // namespace albw_gfx
