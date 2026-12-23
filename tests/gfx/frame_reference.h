// A told frame (src/platform/gfx/record/draw_record.h) drawn without a graphics card, as the 3DS would: the game's own vertex shader in the
// interpreter (shader.h), the rasterizer (raster.h), the combiner (combiner.h), and textures and mixing here. What our renderer's pictures are
// compared with (docs/renderer.md, "The game's drawing"). It has what the interface's drawing uses, and says so when a frame asks for more.
#ifndef ALBW_TESTS_GFX_FRAME_REFERENCE_H
#define ALBW_TESTS_GFX_FRAME_REFERENCE_H

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "platform/gfx/record/draw_record.h"
#include "platform/gfx/shader/shader.h"

namespace albw_tests {

struct ReferencePicture {
    int width = 0, height = 0;
    std::vector<albw_gfx::Rgba> pixels;   // the bottom row first, as the 3DS has them
    const albw_gfx::Rgba& at(int x, int y) const { return pixels[size_t(y) * size_t(width) + size_t(x)]; }
};

struct ReferenceDepths {
    int width = 0, height = 0;
    std::vector<uint32_t> depths;     // 24 bits, 0 near
    std::vector<uint8_t> stencils;
};

class FrameReference {
public:
    // The program of a name (Recorder::program_name), or null.
    std::function<const albw_gfx::shader::Program*(const std::string& name)> program;

    void draw(const albw_gfx::record::Frame& frame, const albw_gfx::record::Recorder& recorder);
    // The picture at a physical address, or null.
    const ReferencePicture* picture(uint32_t address) const;
    // What was asked for and isn't here: with anything in it the pictures aren't what the 3DS would show.
    const std::set<std::string>& missing() const { return missing_; }
    int draws = 0;
    long pixels = 0;

private:
    void add(const albw_gfx::record::Drawn& drawn);
    void add(const albw_gfx::record::Fill& fill);
    void add(const albw_gfx::record::Copy& copy);
    void add(const albw_gfx::record::ByteCopy&) { missing_.insert("bytes copied"); }
    ReferencePicture& make(uint32_t address, int width, int height);
    ReferenceDepths& makeDepths(uint32_t address, int width, int height);

    const albw_gfx::record::Recorder* recorder_ = nullptr;
    std::map<uint32_t, ReferencePicture> pictures_;
    std::map<uint32_t, ReferenceDepths> depths_;
    std::map<std::tuple<uint32_t, int, int, int>, std::vector<uint8_t>> textures_;
    std::set<std::string> missing_;
};

}  // namespace albw_tests

#endif
