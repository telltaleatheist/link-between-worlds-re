// Draws what a game told (src/platform/gfx/record/draw_record.h) with our renderer: a frame's draws, fills and copies, in their order, in the
// screens that stand for the 3DS's buffers (docs/renderer.md, "The game's drawing"). What it can't draw it leaves out, counts and names.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "../record/draw_record.h"
#include "screen_buffers.h"

namespace albw_gfx {

class FrameDrawer {
public:
    FrameDrawer(Renderer* renderer, ScreenBuffers* screens, record::Recorder* recorder) : renderer_(renderer), screens_(screens), recorder_(recorder) {}

    // Everything of the frame. The bytes its vertices and textures name are read here, so the game mustn't go on before this answers.
    void draw(const record::Frame& frame);

    struct Report {
        uint64_t frames = 0, draws = 0, fills = 0, copies = 0;   // done
        uint64_t left_out = 0;                                   // draws, fills and copies that weren't, and lists no one told of
        std::map<std::string, uint64_t> why;                     // those, and what was drawn otherwise than the 3DS would, by the reason
    };
    const Report& report() const { return report_; }

private:
    struct TextureKept { Renderer::Texture texture; uint32_t size; };
    using TextureKey = std::tuple<uint32_t, uint16_t, uint16_t, TexFormat>;   // address, width, height
    void add(const record::Drawn& drawn);
    void add(const record::Fill& fill);
    void add(const record::Copy& copy);
    void add(const record::ByteCopy& copy);
    // The draws gathered so far, all of them in one screen, given to the renderer.
    void flush();
    bool texture(const record::State& s, int unit, ShaderDraw* to);
    bool vertices(const record::State& s, const record::Draw& d, int inputs);
    void note(const std::string& why) { ++report_.why[why]; }
    void leave(const std::string& why) {
        ++report_.left_out;
        note(why);
    }

    Renderer* renderer_;
    ScreenBuffers* screens_;
    record::Recorder* recorder_;
    std::map<TextureKey, TextureKept> textures_;
    // What waits for flush.
    Renderer::Screen screen_ = -1;
    Renderer::Depths depths_ = -1;
    std::vector<float> numbers_;
    std::vector<ShaderDraw> draws_;
    Report report_;
};

}  // namespace albw_gfx
