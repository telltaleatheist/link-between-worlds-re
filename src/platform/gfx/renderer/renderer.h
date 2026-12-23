// Our renderer's base on SDL3's GPU API (docs/renderer.md): the graphics device, the screens as pictures of our own, cleared, copied,
// drawn on, shown in the window and saved to a file. It knows nothing of a game: whoever uses it says what is drawn, in these terms.
// One thread uses a Renderer, the one that made it: SDL's main thread, when it has a window.
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "built_shaders.h"
#include "video_config.h"

namespace albw_gfx {

// A picture in memory: 8 bits each of red, green, blue and alpha, the top row first.
struct Image {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
    bool save_png(const std::string& path, std::string* why) const;   // the path is UTF-8
};

struct Vertex {
    float position[4];   // as the matrix takes it; after it, x to the right, y up and z from 0 (near) to 1, over w
    float color[4];      // 0 to 1
    float uv[2];         // 0, 0 the texture's top left corner
};

struct Rect {
    int x = 0, y = 0, width = 0, height = 0;   // from the top left corner
};

enum class Blend : uint8_t { None, Alpha };       // Alpha: the color over what is there, by its alpha
enum class Depth : uint8_t { None, LessWrites };   // LessWrites: drawn where nearer than what is there, and kept
enum class Filter : uint8_t { Nearest, Linear };

struct Clear {
    bool color = false, depth_stencil = false;
    float rgba[4] = {0, 0, 0, 0};
    float depth = 1;
    uint8_t stencil = 0;
};

// The vertex shaders of ours that draw what a game told (docs/renderer.md, "The game's shaders").
enum class VertexShader : uint8_t { Layout, Shape };
constexpr int inputs_of(VertexShader s) { return s == VertexShader::Shape ? 3 : 1; }   // four numbers each, for every vertex

// What a pixel goes through once its color is known, as SDL has it. Made with {}, so two that say the same are the same bytes.
struct PixelRules {
    SDL_GPUColorTargetBlendState blend;
    SDL_GPUDepthStencilState depth_stencil;
    SDL_GPUCullMode cull;
};

// What a picture is looked up with; two that say the same share one of the graphics card's.
struct Look {
    SDL_GPUFilter up = SDL_GPU_FILTER_NEAREST, down = SDL_GPU_FILTER_NEAREST;
    SDL_GPUSamplerAddressMode u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
};

// The numbers the shaders read (shaders/record.hlsl has the same).
struct VertexNumbers {
    float rows[96][4];
    float depth_rule[4];   // a pixel's depth is z by the first and w by the second, over w
    int32_t switches[4];   // bit n of the first: switch n
};
struct PixelNumbers {
    int32_t stages[6][4], constants[6][4], kept[4], rules[4];
};

// Some of the vertices drawn, and all it takes to draw them.
struct ShaderDraw {
    uint32_t first = 0, count = 0;   // counted in vertices of its own shader's size
    VertexShader shader = VertexShader::Layout;
    PixelRules rules = {};
    SDL_GPUViewport viewport = {0, 0, 0, 0, 0, 1};
    SDL_Rect scissor = {0, 0, 0, 0};
    float blend_color[4] = {0, 0, 0, 0};
    uint8_t stencil_reference = 0;
    struct {
        int texture = -1;   // else
        int screen = -1;    // another than the one drawn in; neither: clear black
        Look look;
    } textures[3];
    VertexNumbers vertex = {};
    PixelNumbers pixel = {};
};

// Why there is no renderer.
struct NoRenderer {
    bool no_graphics = false;   // this computer, or SDL's video driver, has no graphics device for us: a program can go on without a picture
    std::string why;            // else something of ours is broken, and this names it
};

class Renderer {
public:
    using Screen = int;    // a color picture, with depth and stencil of its own or without; -1 is none
    using Depths = int;    // depth and stencil alone, for whichever screen is drawn with them; -1 is none
    using Texture = int;   // -1 is none

    // `window` null: nothing is shown, and pictures come out by read(). Null when it can't be made, and
    // `failed` says why. Every shader is made here, so a broken one is known at once. `debug` turns on the graphics API's own checks.
    static std::unique_ptr<Renderer> open(SDL_Window* window, const VideoConfig& config, NoRenderer* failed, bool debug = false,
                                          const BuiltShader* shaders = kBuiltShaders, unsigned shader_count = kBuiltShaderCount);
    ~Renderer();
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    // The graphics API in use, as SDL names it: "metal", "vulkan", "direct3d12".
    const char* api() const;

    // What each answers when the graphics API refuses: -1 or false, and problem() says why.
    Screen make_screen(int width, int height, bool with_depths = true);
    Depths make_depths(int width, int height);
    Texture make_texture(int width, int height, const uint8_t* rgba);
    // Let go once what was asked for with it is done; its number may be given to another.
    void forget_screen(Screen screen);
    void forget_depths(Depths depths);
    void forget_texture(Texture texture);
    bool clear(Screen screen, const Clear& what);
    bool clear_depths(Depths depths, float depth, uint8_t stencil);
    // Triangles, three vertices each, through `matrix` (its rows one after another), with `texture` times their color when there is one.
    bool draw(Screen screen, const std::vector<Vertex>& triangles, const float matrix[16], Texture texture = -1, Filter filter = Filter::Nearest,
              Blend blend = Blend::None, Depth depth = Depth::None);
    // `draws` one after another through our shaders, each on vertices of as many numbers as its own takes. `depths` as large as the screen, or none.
    bool draw(Screen screen, Depths depths, const std::vector<float>& vertices, const std::vector<ShaderDraw>& draws);
    // Colors only, stretched to fit; `flip` turns them upside down. The two screens differ.
    bool copy(Screen from, const Rect& source, Screen to, const Rect& target, bool flip, Filter filter);
    // The screen's colors, once everything asked for before is done.
    bool read(Screen screen, Image* out);
    // Shows the screen in the window, as large as fits, the rest black; `turned` for a picture lying on its side as the 3DS keeps its own (its
    // rows run from the left of what is seen to the right, each from the bottom up). True when it was shown: a window that has no picture free
    // (hidden, or the last ones still waiting for the refresh) is left as it is, and nothing waits for it.
    bool show(Screen screen, bool turned);
    // The same into another screen, for a picture of what the window would show.
    bool show_in(Screen screen, Screen to, bool turned);
    // Sends what was asked for so far to the graphics card. show() and read() do it themselves.
    bool send();

    const std::string& problem() const { return problem_; }

private:
    struct ScreenParts {
        SDL_GPUTexture* color;   // null: let go
        SDL_GPUTexture* depth;   // null: none of its own
        int width, height;
    };
    Renderer() = default;
    bool start(SDL_Window* window, const VideoConfig& config);
    bool make_shaders(const BuiltShader* shaders, unsigned count);
    bool fail(const char* what);   // problem() from SDL's error; false
    SDL_GPUCommandBuffer* commands();
    // `on_window`: for the window's own picture, which has no depth.
    SDL_GPUGraphicsPipeline* pipeline(bool on_window, bool textured, Blend blend, Depth depth);
    SDL_GPUGraphicsPipeline* pipeline(VertexShader shader, const PixelRules& rules, bool with_depths);
    SDL_GPUSampler* sampler(const Look& look);
    SDL_GPUTexture* make_depth_texture(int width, int height);
    bool upload(const void* vertices, size_t bytes);
    bool fit(Screen screen, bool turned, SDL_GPUTexture* to, SDL_GPUTexture* to_depth, uint32_t width, uint32_t height);
    bool draw_in(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* pipe, uint32_t vertices, const float matrix[16], SDL_GPUTexture* texture,
                 Filter filter);

    struct PipelineKept {
        bool on_window, textured;
        Blend blend;
        Depth depth;
        SDL_GPUGraphicsPipeline* pipe;
    };
    struct RulesKept {
        VertexShader shader;
        PixelRules rules;
        bool with_depths;
        SDL_GPUGraphicsPipeline* pipe;
    };
    struct LookKept {
        Look look;
        SDL_GPUSampler* sampler;
    };
    SDL_GPUDevice* device_ = nullptr;
    SDL_Window* window_ = nullptr;
    SDL_GPUCommandBuffer* commands_ = nullptr;
    SDL_GPUTextureFormat depth_format_ = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUShader *vertex_ = nullptr, *color_ = nullptr, *textured_ = nullptr, *layout_ = nullptr, *shape_ = nullptr, *combined_ = nullptr;
    SDL_GPUSampler* samplers_[2] = {nullptr, nullptr};   // by Filter
    SDL_GPUBuffer* vertices_ = nullptr;
    SDL_GPUTransferBuffer* vertices_up_ = nullptr;
    uint32_t vertices_size_ = 0;
    std::vector<ScreenParts> screens_;
    std::vector<SDL_GPUTexture*> textures_, depths_;   // null: let go
    std::vector<PipelineKept> pipelines_;
    std::vector<RulesKept> rules_;
    std::vector<LookKept> looks_;
    Texture nothing_ = -1;   // what a texture that is off gives: one opaque black pixel (docs/renderer.md)
    std::string problem_;
};

}  // namespace albw_gfx
