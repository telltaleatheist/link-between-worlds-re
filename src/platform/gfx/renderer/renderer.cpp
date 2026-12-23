#include "renderer.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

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
        uint32_t samplers;
        SDL_GPUShader** to;
    } wanted[] = {{"plain_vertex", 0, &vertex_}, {"plain_color", 0, &color_}, {"plain_textured", 1, &textured_}};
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
        s.num_uniform_buffers = b->vertex ? 1 : 0;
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
    for (SDL_GPUShader* const s : {vertex_, color_, textured_})
        SDL_ReleaseGPUShader(device_, s);
    for (const ScreenParts& s : screens_) {
        SDL_ReleaseGPUTexture(device_, s.color);
        SDL_ReleaseGPUTexture(device_, s.depth);
    }
    for (SDL_GPUTexture* const t : textures_)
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

Renderer::Screen Renderer::make_screen(int width, int height) {
    SDL_GPUTextureCreateInfo t = {};
    t.type = SDL_GPU_TEXTURETYPE_2D;
    t.format = kColorFormat;
    t.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    t.width = uint32_t(std::max(width, 0));
    t.height = uint32_t(std::max(height, 0));
    t.layer_count_or_depth = t.num_levels = 1;
    ScreenParts s = {SDL_CreateGPUTexture(device_, &t), nullptr, width, height};
    t.format = depth_format_;
    t.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    if (s.color)
        s.depth = SDL_CreateGPUTexture(device_, &t);
    if (!s.depth) {
        fail("no room for a screen");
        SDL_ReleaseGPUTexture(device_, s.color);
        return -1;
    }
    screens_.push_back(s);
    // A new picture holds whatever was in its memory.
    Clear all;
    all.color = all.depth_stencil = true;
    return clear(Screen(screens_.size()) - 1, all) ? Screen(screens_.size()) - 1 : -1;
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
    textures_.push_back(texture);
    return Texture(textures_.size()) - 1;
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
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(c, &color, 1, &depth);
    if (!pass)
        return fail("a screen could not be cleared");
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
bool Renderer::upload(const std::vector<Vertex>& triangles) {
    const uint32_t bytes = uint32_t(triangles.size() * sizeof(Vertex));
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
    std::memcpy(at, triangles.data(), bytes);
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
    SDL_GPUTexture* const picture = texture < 0 ? nullptr : textures_.at(size_t(texture));
    SDL_GPUGraphicsPipeline* const pipe = pipeline(false, picture != nullptr, blend, depth);
    if (!pipe || !commands() || !upload(triangles))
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
    if (!pipe || !upload(v))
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
    if (screen == to) {
        SDL_SetError("it is the same screen");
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
