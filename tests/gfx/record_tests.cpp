// Tests of the record of a draw (src/platform/gfx/record; docs/draw-record.md): what is told against the frame that comes out. No game bytes.
// `record_tests <name>` runs one; prints a line per failed check and "N checks, M failed".
#include <cstdio>
#include <cstring>
#include <functional>
#include <thread>

#include "../../src/platform/gfx/record/draw_record.h"
#include "../native/quiet_faults.h"

using namespace albw_gfx;
using namespace albw_gfx::record;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond, what)                                                       \
    do {                                                                        \
        g_checks++;                                                             \
        if (!(cond)) {                                                          \
            g_failed++;                                                         \
            printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, std::string(what).c_str()); \
        }                                                                       \
    } while (0)

static Draw drawOf(uint32_t object, uint32_t part = 0) {
    Draw d;
    d.count = 3;
    d.pieces.push_back(Piece{{Source::Pane, object, part}, 0, 3});
    return d;
}

static std::vector<State> statesOf(const Frame& f) {
    std::vector<State> out;
    for (const Event& e : f.events)
        if (const Drawn* d = std::get_if<Drawn>(&e))
            out.push_back(d->state);
    return out;
}

// The state after `s` alone is told.
static State after(const Setting& s) {
    Recorder r;
    r.set(s);
    r.draw(drawOf(1));
    r.close();
    const std::vector<State> all = statesOf(r.end_frame());
    return all.empty() ? State() : all[0];
}

// Every setting lands in its own place, and is known there and nowhere else.
static void settings() {
    const auto steps = std::make_shared<const std::vector<Step>>(256);
    LightSource source;
    source.diffuse = {1, 2, 3};
    source.directional = true;
    LightingConfig rule;
    rule.config = kLightConfig5;
    rule.max_light_index = 7;
    rule.input[0] = 5;
    rule.absolute_input[0] = false;
    rule.scale[0] = 5;
    rule.light_enable[0] = 5;
    rule.global_ambient = {5, 5, 5};
    rule.light[0].directional = true;
    TextureImage image;
    image.unit = 1;
    image.address[0] = 8;
    Inputs inputs;
    inputs.input.resize(2);
    inputs.input[1].from = Input::Array;
    inputs.input[1].stride = 12;
    using S = State;
    const struct {
        const char* name;
        Setting told;
        std::vector<int> known;
        std::function<bool(const S&)> right;
    } kCases[] = {
        {"mixing", Mixing::Logic, {S::kMixing}, [](const S& s) { return s.mixing == Mixing::Logic; }},
        {"shadow output", ShadowOutput{true}, {S::kShadowOutput}, [](const S& s) { return s.shadow_output.on; }},
        {"blend rule", BlendRule{BlendOp::Max, BlendOp::Min, Factor::Target, Factor::Constant, Factor::SourceAlpha, Factor::TargetAlpha}, {S::kBlendRule},
         [](const S& s) { return s.blend.color == BlendOp::Max && s.blend.alpha == BlendOp::Min && s.blend.source_color == Factor::Target &&
                                 s.blend.target_color == Factor::Constant && s.blend.source_alpha == Factor::SourceAlpha && s.blend.target_alpha == Factor::TargetAlpha; }},
        {"blend color", BlendColor{{1, 2, 3, 4}}, {S::kBlendColor}, [](const S& s) { return s.blend_color.value == Rgba{1, 2, 3, 4}; }},
        {"logic", LogicOp::Xor, {S::kLogicOp}, [](const S& s) { return s.logic == LogicOp::Xor; }},
        {"alpha test", AlphaTest{true, Compare::Less}, {S::kAlphaTest}, [](const S& s) { return s.alpha.on && s.alpha.pass == Compare::Less; }},
        {"alpha reference", AlphaReference{9}, {S::kAlphaReference}, [](const S& s) { return s.alpha_reference.value == 9 && !s.alpha.on; }},
        {"stencil test", StencilTest{true, Compare::Equal}, {S::kStencilTest}, [](const S& s) { return s.stencil.on && s.stencil.pass == Compare::Equal; }},
        {"stencil values", StencilValues{1, 2, 3}, {S::kStencilValues},
         [](const S& s) { return s.stencil_values.reference == 1 && s.stencil_values.read_mask == 2 && s.stencil_values.write_mask == 3; }},
        {"stencil operations", StencilOps{StencilOp::Zero, StencilOp::Invert, StencilOp::Replace}, {S::kStencilOps},
         [](const S& s) { return s.stencil_ops.fail == StencilOp::Zero && s.stencil_ops.depth_fail == StencilOp::Invert && s.stencil_ops.both_pass == StencilOp::Replace; }},
        {"depth test", DepthTest{true, Compare::Greater, true, {false, true, false, true}}, {S::kDepthTest},
         [](const S& s) { return s.depth.on && s.depth.pass == Compare::Greater && s.depth.write_depth && !s.depth.write_color[0] && s.depth.write_color[1]; }},
        {"color read", ReadColor{false}, {S::kReadColor}, [](const S& s) { return !s.read_color.on && s.write_color.on; }},
        {"color written", WriteColor{false}, {S::kWriteColor}, [](const S& s) { return !s.write_color.on && s.read_color.on; }},
        {"depth read", ReadDepth{false, true}, {S::kReadDepth}, [](const S& s) { return !s.read_depth.depth && s.read_depth.stencil && s.write_depth.depth; }},
        {"depth written", WriteDepth{true, false}, {S::kWriteDepth}, [](const S& s) { return s.write_depth.depth && !s.write_depth.stencil && s.read_depth.stencil; }},
        {"depth scale", DepthScale{3, true}, {S::kDepthScale}, [](const S& s) { return s.depth_scale.scale == 3 && s.depth_scale.by_w && s.depth_offset.offset == 0; }},
        {"depth offset", DepthOffset{4}, {S::kDepthOffset}, [](const S& s) { return s.depth_offset.offset == 4 && s.depth_scale.scale == -1; }},
        {"shadow fade", ShadowFade{5, 6}, {S::kShadowFade}, [](const S& s) { return s.shadow_fade.scale == 5 && s.shadow_fade.offset == 6; }},
        {"shadow lookup", ShadowLookup{7, true}, {S::kShadowLookup}, [](const S& s) { return s.shadow_lookup.bias == 7 && s.shadow_lookup.perspective; }},
        {"cull", Cull::Clockwise, {S::kCull}, [](const S& s) { return s.cull == Cull::Clockwise; }},
        {"color buffer", ColorBuffer{0x18000000, TexFormat::RGB565}, {S::kColorBuffer},
         [](const S& s) { return s.color_buffer.address == 0x18000000 && s.color_buffer.format == TexFormat::RGB565 && !s.depth_buffer.address; }},
        {"depth buffer", DepthBuffer{0x18100000, 16, false}, {S::kDepthBuffer},
         [](const S& s) { return s.depth_buffer.address == 0x18100000 && s.depth_buffer.bits == 16 && !s.depth_buffer.stencil && !s.color_buffer.address; }},
        {"target size", TargetSize{240, 400}, {S::kTargetSize}, [](const S& s) { return s.target_size.width == 240 && s.target_size.height == 400; }},
        {"viewport", Viewport{1, 2, 3, 4}, {S::kViewport}, [](const S& s) { return s.viewport.x == 1 && s.viewport.height == 4; }},
        {"scissor", Scissor{ScissorMode::Inside, 1, 2, 3, 4}, {S::kScissor}, [](const S& s) { return s.scissor.mode == ScissorMode::Inside && s.scissor.top == 4; }},
        {"view", View{View::Bottom, 1, 2}, {S::kView}, [](const S& s) { return s.view.screen == View::Bottom && s.view.eye == 1 && s.view.layer == 2; }},
        {"combiner sources", CombinerSources{5, {3, 4, 5}, {6, 7, 8}}, {S::kCombinerSources + 5},
         [](const S& s) { return s.combiner.stage[5].color_source[2] == 5 && s.combiner.stage[5].alpha_source[0] == 6 && s.combiner.stage[4].color_source[0] == kSrcPrevious; }},
        {"combiner math", CombinerMath{1, {1, 2, 3}, {4, 5, 6}, 7, 8, 1, 2}, {S::kCombinerMath + 1},
         [](const S& s) { const TevStage& t = s.combiner.stage[1]; return t.color_operand[2] == 3 && t.alpha_operand[0] == 4 && t.color_op == 7 && t.alpha_op == 8 &&
                                                                         t.color_scale == 1 && t.alpha_scale == 2; }},
        {"combiner constant", CombinerConstant{2, {1, 2, 3, 4}}, {S::kCombinerConstant + 2}, [](const S& s) { return s.combiner.stage[2].constant == Rgba{1, 2, 3, 4}; }},
        {"combiner buffer", CombinerBuffer{3, 12}, {S::kCombinerBuffer}, [](const S& s) { return s.combiner.buffer_update_color == 3 && s.combiner.buffer_update_alpha == 12; }},
        {"combiner buffer color", CombinerBufferColor{{4, 3, 2, 1}}, {S::kCombinerBufferColor}, [](const S& s) { return s.combiner.buffer_color == Rgba{4, 3, 2, 1}; }},
        {"texture use", TextureUse{{true, false, true}, true}, {S::kTextureUse}, [](const S& s) { return s.texture_use.on[2] && !s.texture_use.on[1] && s.texture_use.third_takes_second_place; }},
        {"texture image", image, {S::kTextureImage + 1}, [](const S& s) { return s.image[1].address[0] == 8 && !s.image[0].address[0]; }},
        {"texture size", TextureSize{2, 64, 32}, {S::kTextureSize + 2}, [](const S& s) { return s.size[2].width == 64 && s.size[2].height == 32 && !s.size[1].width; }},
        {"texture format", TextureFormat{0, TexFormat::ETC1}, {S::kTextureFormat}, [](const S& s) { return s.format[0].format == TexFormat::ETC1; }},
        {"texture sampling", TextureSampling{1, TextureSampling::Flat, TextureSampling::Repeat}, {S::kTextureSampling + 1}, [](const S& s) { return s.sampling[1].s == TextureSampling::Repeat; }},
        {"texture levels", TextureLevels{2, 0.5f, 1, 3}, {S::kTextureLevels + 2, S::kTextureLastLevel + 2}, [](const S& s) { return s.levels[2].bias == 0.5f && s.levels[2].last == 3; }},
        {"texture's last level", TextureLastLevel{2, 3}, {S::kTextureLastLevel + 2}, [](const S& s) { return s.levels[2].last == 3 && s.levels[2].bias == 0 && !s.levels[1].last; }},
        {"texture border", TextureBorder{1, {9, 8, 7, 6}}, {S::kTextureBorder + 1}, [](const S& s) { return s.border[1].color == Rgba{9, 8, 7, 6}; }},
        {"lighting on", LightingOn{true}, {S::kLightingOn}, [](const S& s) { return s.lighting_on; }},
        {"light", Light{3, source}, {S::kLight + 3, S::kLightColors + 3, S::kLightPosition + 3, S::kLightSpot + 3}, [](const S& s) { return s.lighting.light[3].directional && s.lighting.light[3].diffuse.b == 3; }},
        {"light colors", LightColors{4, {1, 1, 1}, {2, 2, 2}, {3, 3, 3}, {4, 4, 4}}, {S::kLightColors + 4},
         [](const S& s) { const LightSource& l = s.lighting.light[4]; return l.specular0.r == 1 && l.specular1.r == 2 && l.diffuse.r == 3 && l.ambient.r == 4; }},
        {"light's place", LightPosition{4, {1, 2, 3}}, {S::kLightPosition + 4}, [](const S& s) { return s.lighting.light[4].position[2] == 3 && !s.lighting.light[3].position[2]; }},
        {"light's direction", LightSpot{4, {-1, 2, 3}}, {S::kLightSpot + 4}, [](const S& s) { return s.lighting.light[4].spot[0] == -1 && !s.lighting.light[4].position[0]; }},
        {"light around", LightAround{{6, 7, 8}}, {S::kLightAround}, [](const S& s) { return s.lighting.global_ambient.g == 7; }},
        {"light count", LightCount{3}, {S::kLightCount}, [](const S& s) { return s.lighting.max_light_index == 2; }},
        {"light count of none", LightCount{0}, {S::kLightCount}, [](const S& s) { return s.lighting.max_light_index == 0; }},
        {"light order", LightOrder{{7, 6, 5, 4, 3, 2, 1, 0}}, {S::kLightOrder}, [](const S& s) { return s.lighting.light_enable[0] == 7 && s.lighting.light_enable[7] == 0; }},
        {"lighting rule", LightingRule{rule}, {S::kLightingRule},
         [](const S& s) { const LightingConfig& l = s.lighting; return l.config == kLightConfig5 && l.max_light_index == 0 && l.input[0] == 0 && l.absolute_input[0] && l.scale[0] == 0 &&
                                                                        l.light_enable[0] == 0 && l.global_ambient.r == 0 && !l.light[0].directional; }},
        {"lighting inputs", LightingInputs{{true}, {1, 2}, {3, 6}}, {S::kLightingInputs},
         [](const S& s) { return s.lighting.absolute_input[0] && !s.lighting.absolute_input[1] && s.lighting.input[1] == 2 && s.lighting.scale[1] == 6; }},
        {"light table next", LightTableNext{LutId(9)}, {S::kLightTableNext}, [](const S& s) { return s.light_table_next.table == LutId(9); }},
        {"light table steps, for none", LightTableSteps{steps}, {}, [](const S& s) { return std::none_of(s.light_table, s.light_table + 24, [](const auto& t) { return t != nullptr; }); }},
        {"light table", LightTable{LutId(9), steps}, {S::kLightTable + 9}, [&](const S& s) { return s.light_table[9] == steps && !s.light_table[8]; }},
        {"fog on", FogOn{true}, {S::kFogOn}, [](const S& s) { return s.fog.on; }},
        {"fog direction", FogDirection{true}, {S::kFogDirection}, [](const S& s) { return s.fog_direction.far_first; }},
        {"fog color", FogColor{{1, 2, 3, 0}}, {S::kFogColor}, [](const S& s) { return s.fog_color.color.b == 3; }},
        {"fog table", FogTable{steps}, {S::kFogTable}, [&](const S& s) { return s.fog_table == steps; }},
        {"shader", Shader{1, 2, 3}, {S::kShader}, [](const S& s) { return s.shader.program == 1 && s.shader.vertex == 2 && s.shader.geometry == 3; }},
        {"switches", Switches{Stage::Geometry, 5}, {S::kSwitches + 1}, [](const S& s) { return s.switches[1] == 5 && s.switches[0] == 0; }},
        {"loop", Loop{Stage::Geometry, 3, 7, 1, 2}, {S::kLoop + 7}, [](const S& s) { return s.loops[1][3].times == 7 && s.loops[1][3].step == 2; }},
        {"inputs", inputs, {S::kInput, S::kInput + 1, S::kInput + 2, S::kInput + 3, S::kInput + 4, S::kInput + 5, S::kInput + 6, S::kInput + 7, S::kInput + 8, S::kInput + 9,
                            S::kInput + 10, S::kInput + 11}, [](const S& s) { return s.input[1].from == Input::Array && s.input[1].stride == 12 && s.input[2].from == Input::Nothing; }},
        {"input value", InputValue{11, {{1, 2, 3, 4}}}, {S::kInputValue + 11}, [](const S& s) { return s.input_value[11].v[3] == 4 && s.input[11].from == Input::Nothing; }},
        {"first vertex", FirstVertex{12}, {S::kFirstVertex}, [](const S& s) { return s.first_vertex.number == 12; }},
        {"shape", Shape::Fan, {S::kShape}, [](const S& s) { return s.shape == Shape::Fan; }},
        {"whose", Whose{{Source::Model, 7, 2}, 3, 4, true}, {S::kWhose},
         [](const S& s) { return s.whose.source.kind == Source::Model && s.whose.source.object == 7 && s.whose.moving_first == 3 && s.whose.moving_count == 4 && s.whose.jumped; }},
    };
    CHECK(sizeof kCases / sizeof kCases[0] == std::variant_size_v<Setting>, "every setting but the rows has a case, and the light count two");
    std::bitset<std::variant_size_v<Setting>> seen;
    for (const auto& c : kCases) {
        seen.set(c.told.index());
        const State s = after(c.told);
        std::bitset<State::kParts> want;
        for (const int k : c.known)
            want.set(size_t(k));
        CHECK(c.right(s), std::string(c.name) + ": its value");
        CHECK(s.known == want && s.known_rows[0].none() && s.known_rows[1].none(), std::string(c.name) + ": what is known");
    }
    CHECK(seen.count() == std::variant_size_v<Setting> - 1, "one case for every kind");
    Recorder r;
    r.set(LightTableNext{LutId(9)});
    r.set(LightTableSteps{steps});
    r.draw(drawOf(1));
    r.close();
    const State next = statesOf(r.end_frame()).at(0);
    CHECK(next.light_table[9] == steps && next.known[S::kLightTable + 9] && next.known.count() == 2, "a light table's steps go to the one said before");
    const State s = after(Rows{Stage::Geometry, 94, {{{1, 2, 3, 4}}, {{5, 6, 7, 8}}, {{9, 9, 9, 9}}}});
    CHECK(s.rows[1][94].v[0] == 1 && s.rows[1][95].v[3] == 8 && s.rows[0][94].v[0] == 0, "rows: their values, none past the last");
    CHECK(s.known.none() && s.known_rows[1].count() == 2 && s.known_rows[1][94] && s.known_rows[1][95] && s.known_rows[0].none(), "rows: what is known");
}

// A setting for a unit there isn't changes nothing.
static void outside() {
    const Setting kAll[] = {CombinerSources{6}, CombinerMath{6}, CombinerConstant{6}, TextureImage{3}, TextureSize{3}, TextureFormat{3}, TextureSampling{3}, TextureLevels{3}, TextureLastLevel{3}, TextureBorder{3},
                            Light{8}, LightColors{8}, LightPosition{8}, LightSpot{8}, LightTable{LutId(24)}, LightTableNext{LutId(24)}, LightTableSteps{}, Loop{Stage::Vertex, 4}, InputValue{12}};
    for (const Setting& s : kAll)
        CHECK(after(s).known.none(), "setting " + std::to_string(s.index()) + " outside its range");
    // the last of each that there is
    using S = State;
    const std::pair<Setting, int> kLast[] = {{CombinerSources{5}, S::kCombinerSources + 5}, {CombinerMath{5}, S::kCombinerMath + 5}, {CombinerConstant{5}, S::kCombinerConstant + 5},
                                             {TextureImage{2}, S::kTextureImage + 2}, {TextureSize{2}, S::kTextureSize + 2}, {TextureFormat{2}, S::kTextureFormat + 2},
                                             {TextureSampling{2}, S::kTextureSampling + 2}, {TextureLevels{2}, S::kTextureLevels + 2}, {TextureBorder{2}, S::kTextureBorder + 2}, {TextureLastLevel{2}, S::kTextureLastLevel + 2},
                                             {Light{7}, S::kLight + 7}, {LightColors{7}, S::kLightColors + 7}, {LightPosition{7}, S::kLightPosition + 7}, {LightSpot{7}, S::kLightSpot + 7}, {LightTable{LutId(23)}, S::kLightTable + 23}, {LightTableNext{LutId(23)}, S::kLightTableNext},
                                             {Loop{Stage::Geometry, 3}, S::kLoop + 7}, {InputValue{11}, S::kInputValue + 11}};
    for (const auto& [s, part] : kLast)
        CHECK(after(s).known[size_t(part)], "setting " + std::to_string(s.index()) + " at the end of its range");
}

// Settings stay: from draw to draw and from frame to frame.
static void stay() {
    Recorder r;
    r.set(AlphaReference{1});
    r.draw(drawOf(1));
    r.set(AlphaReference{2});
    r.set(FirstVertex{3});
    r.draw(drawOf(2));
    r.close();
    std::vector<State> s = statesOf(r.end_frame());
    CHECK(s.size() == 2 && s[0].alpha_reference.value == 1 && !s[0].known[State::kFirstVertex], "the first draw has what was set before it");
    CHECK(s.size() == 2 && s[1].alpha_reference.value == 2 && s[1].first_vertex.number == 3, "the second what came after");
    r.draw(drawOf(1));
    r.close();
    s = statesOf(r.end_frame());
    CHECK(s.size() == 1 && s[0].alpha_reference.value == 2 && s[0].first_vertex.number == 3, "the next frame starts from there");
    CHECK(r.end_frame().events.empty(), "a frame's draws aren't in the next");
}

// Lists made once: what they set, inside one another, called twice, made again, moved, let go, and by either name.
static void lists() {
    Recorder r;
    int a = 0, b = 0, moved = 0;
    r.begin_list();
    r.set(AlphaReference{5});
    r.draw(drawOf(1));
    r.begin_list();   // made while the other is open
    r.set(FirstVertex{7});
    r.end_list(uint32_t(0x18001000));
    r.call(uint32_t(0x18001000));
    r.end_list(&a);
    CHECK(r.end_frame().events.empty(), "a list made isn't drawn");
    r.set(FirstVertex{1});
    r.call(&a);
    r.draw(drawOf(2));
    r.call(&a);
    r.close();
    Frame f = r.end_frame();
    std::vector<State> s = statesOf(f);
    CHECK(s.size() == 3 && f.lists_not_told == 0, "three draws");
    CHECK(s.size() == 3 && s[0].first_vertex.number == 1 && s[0].alpha_reference.value == 5, "the list's draw has what stood before the call");
    CHECK(s.size() == 3 && s[1].first_vertex.number == 7 && s[1].alpha_reference.value == 5, "what the list and the one in it set stays");
    CHECK(s.size() == 3 && s[2].first_vertex.number == 7, "the same list again, on what stands now");

    r.call(&a);
    r.close();
    r.begin_list();
    r.set(AlphaReference{6});
    r.draw(drawOf(1));
    r.end_list(&a);
    s = statesOf(r.end_frame());
    CHECK(s.size() == 1 && s[0].alpha_reference.value == 6, "a list made again before the frame's end counts as it is then");

    r.move_list(&a, &moved);
    r.call(&moved);
    r.call(&a);
    r.close();
    f = r.end_frame();
    CHECK(statesOf(f).size() == 1 && f.lists_not_told == 1, "a moved list is called at its new place only");
    r.forget_list(&moved);
    r.call(&moved);
    r.call(&b);
    r.call(uint32_t(0x18009000));
    r.close();
    CHECK(r.end_frame().lists_not_told == 3, "lists no one told about, and one let go, are counted");
    r.begin_list();
    r.draw(drawOf(1));
    r.call(&b);
    r.end_list(&b);
    r.call(&b);
    r.close();
    f = r.end_frame();
    CHECK(statesOf(f).size() == 1 && f.lists_not_told == 1, "a list that calls itself ends");
    r.end_list(&b);   // none is being made
    r.call(&b);
    r.close();
    CHECK(statesOf(r.end_frame()).size() == 1, "an end without a beginning changes no list");
}

// Commands wait to be closed; a clear or a copy doesn't.
static void order() {
    Recorder r;
    const auto kinds = [](const Frame& f) {
        std::string out;
        for (const Event& e : f.events)
            out += "dfcb"[e.index()];
        return out;
    };
    Fill fill;
    fill.stencil = 3;
    r.draw(drawOf(1));
    r.close();
    r.set(AlphaReference{4});
    r.draw(drawOf(2));
    r.fill(fill);
    r.copy(Copy{1, 2});
    r.close();
    r.copy(ByteCopy{1, 2, 16, 16, 0, 16, 0});
    r.draw(drawOf(3));
    Frame f = r.end_frame();
    CHECK(kinds(f) == "dfcdb", "a clear told with a draw still open comes before it: " + kinds(f));
    CHECK(f.events.size() == 5 && std::get<Fill>(f.events[1]).stencil == 3 && std::get<Copy>(f.events[2]).to == 2 && std::get<ByteCopy>(f.events[4]).size == 16, "with their values");
    f = r.end_frame();
    CHECK(f.events.empty(), "what is still open waits");
    r.close();
    f = r.end_frame();
    CHECK(kinds(f) == "d" && statesOf(f)[0].alpha_reference.value == 4, "and comes when it is closed");
    int list = 0;
    r.begin_list();
    r.draw(drawOf(1));
    r.fill(fill);
    r.end_list(&list);
    r.call(&list);
    r.close();
    CHECK(kinds(r.end_frame()) == "fd", "the same in a list");
}

// What a draw came from: numbers that stay, are never given again, and count what is drawn more than once.
static void sources() {
    Recorder r;
    int pane = 0, other = 0;
    const uint32_t first = r.object(&pane), second = r.object(&other);
    CHECK(first && second && first != second && r.object(&pane) == first, "a number for each, the same when asked again");
    r.forget_object(&pane);
    const uint32_t third = r.object(&pane);
    CHECK(third != first && third != second && r.object(&other) == second, "another number for what is made at the same address later");
    CHECK(r.program("a") == 1 && r.program("b") == 2 && r.program("a") == 1 && r.program_name(2) == "b" && r.program_name(0).empty() && r.program_name(9).empty(), "programs by name");

    const auto repeats = [&](const Frame& f) {
        std::string out;
        for (const Event& e : f.events)
            for (const Piece& p : std::get<Drawn>(e).draw.pieces)
                out += char('0' + p.repeat);
        return out;
    };
    for (int frame = 0; frame < 2; ++frame) {
        r.set(View{View::Top, 0, 0});
        Draw d = drawOf(7);
        d.pieces.push_back(Piece{{Source::Pane, 8, 0}});
        d.pieces.push_back(Piece{{Source::Pane, 7, 1}});
        r.draw(d);
        std::swap(d.pieces[0], d.pieces[1]);   // gathered with the other pane first
        r.draw(d);
        d.pieces[0].source.kind = Source::Text;
        d.pieces.resize(1);
        r.draw(d);
        for (const View v : {View{View::Top, 1, 0}, View{View::Top, 1, 1}, View{View::Bottom, 1, 1}}) {
            r.set(v);
            r.draw(drawOf(7));
        }
        r.close();
        const std::string got = repeats(r.end_frame());
        CHECK(got == "0001110000", "counted for each piece by its source and view, from 0 in every frame: " + got);
    }

    // A list drawn for one thing after another: whose it is, is said before each call.
    int list = 0;
    Draw d = drawOf(1);
    d.pieces = {Piece(), Piece{{Source::Pane, 8, 0}}};
    r.begin_list();
    r.draw(d);
    r.end_list(&list);
    r.set(View{});
    for (const uint32_t object : {5u, 6u, 5u}) {
        r.set(Whose{{Source::Model, object, 2}, 3, uint8_t(object), object == 6});
        r.call(&list);
    }
    r.close();
    const Frame f = r.end_frame();
    CHECK(f.events.size() == 3, "drawn three times");
    for (size_t i = 0; i < f.events.size(); ++i) {
        const std::vector<Piece>& p = std::get<Drawn>(f.events[i]).draw.pieces;
        const uint32_t object = i == 1 ? 6 : 5;
        CHECK(p[0].source.kind == Source::Model && p[0].source.object == object && p[0].source.part == 2 && p[0].moving_first == 3 && p[0].moving_count == object &&
                  p[0].jumped == (i == 1) && p[0].repeat == (i == 2),
              "the piece that doesn't say whose it is has the one said last");
        CHECK(p[1].source.kind == Source::Pane && p[1].source.object == 8 && !p[1].moving_count && p[1].repeat == i, "the other its own");
    }
}

// Each thread's list is its own.
static void threads() {
    Recorder r;
    int mine = 0, others = 0;
    r.begin_list();
    r.set(AlphaReference{1});
    std::thread([&] {
        r.set(FirstVertex{9});   // no list of its own is open: the frame's
        r.begin_list();
        r.set(AlphaReference{2});
        r.draw(drawOf(2));
        r.end_list(&others);
    }).join();
    r.draw(drawOf(1));
    r.end_list(&mine);
    r.draw(drawOf(3));
    r.call(&others);
    r.call(&mine);
    r.close();
    const std::vector<State> s = statesOf(r.end_frame());
    CHECK(s.size() == 3 && s[0].first_vertex.number == 9 && !s[0].known[State::kAlphaReference], "what the other thread told with no list open is the frame's");
    CHECK(s.size() == 3 && s[1].alpha_reference.value == 2 && s[2].alpha_reference.value == 1, "each list has its own thread's settings");
}

static void changes() {
    Recorder r;
    const uint8_t a[64] = {}, b[64] = {};
    const auto at = [&](uint32_t address) {   // which bytes an address stands for, and how many follow
        uint32_t left = 99;
        const uint8_t* const p = r.bytes(address, &left);
        const std::string n = std::to_string(left);
        return !p ? "none " + n : p >= a && p < a + 64 ? "a" + std::to_string(p - a) + " " + n : p >= b && p < b + 64 ? "b" + std::to_string(p - b) + " " + n : "?";
    };
    CHECK(at(100) == "none 0", "nothing told yet");
    r.changed(a, 100, 64);
    CHECK(at(100) == "a0 64" && at(163) == "a63 1" && at(164) == "none 0" && at(99) == "none 0", "the bytes and their ends: " + at(163));
    r.changed(b, 110, 10);
    CHECK(at(109) == "a9 1" && at(110) == "b0 10" && at(119) == "b9 1" && at(120) == "a20 44", "written over in the middle: " + at(109) + ", " + at(120));
    r.changed(b, 90, 25);
    CHECK(at(90) == "b0 25" && at(114) == "b24 1" && at(115) == "b5 5" && at(120) == "a20 44", "over a whole piece and the start of the next: " + at(115));
    r.changed(a, 164, 8);
    CHECK(at(163) == "a63 1" && at(164) == "a0 8", "one right after another takes nothing");
    r.changed(b, 80, 0);
    r.changed(b, 0xFFFFFFF0u, 17);
    CHECK(at(80) == "none 0" && at(0xFFFFFFF0u) == "none 0", "nothing, and past the end of memory");
    r.changed(b, 0xFFFFFFF0u, 16);
    CHECK(at(0xFFFFFFFFu) == "b15 1", "up to the end of memory");
    const auto c = r.take_changed();
    CHECK(c.size() == 5 && c[1].address == 110 && c[1].size == 10, "what was written");
    CHECK(r.take_changed().empty(), "once");
    told = nullptr;
    tell(AlphaReference{1});   // no one listens
    told = &r;
    tell(AlphaReference{2});
    told = nullptr;
    r.draw(drawOf(1));
    r.close();
    const std::vector<State> s = statesOf(r.end_frame());
    CHECK(s.size() == 1 && s[0].alpha_reference.value == 2, "told through the recorder in use");
}

// Memory given back: what was told of it is gone, and nothing beside it.
static void freed() {
    Recorder r;
    const uint8_t block[64] = {}, other[8] = {};
    const auto told = [&] {
        std::vector<Place> all;
        for (const int i : {0, 16, 63})
            all.push_back(Place(block + i));
        all.push_back(Place(other));
        for (const uint32_t a : {0x1000u, 0x1010u, 0x103Fu, 0x1040u})
            all.push_back(Place(a));
        for (const Place& p : all) {
            r.begin_list();
            r.end_list(p);
        }
        r.changed(block, 0x2000, 64);
        r.changed(other, 0x2010, 8);   // in the middle of the first
        r.changed(block + 8, 0x3000, 8);
        r.take_changed();
        return all;
    };
    const auto left = [&](const std::vector<Place>& all) {   // a list that is played: 1
        std::string out;
        for (const Place& p : all) {
            r.call(p);
            r.close();
            out += r.end_frame().lists_not_told ? '0' : '1';
        }
        for (const uint32_t a : {0x2000u, 0x2010u, 0x2018u, 0x3000u})
            out += r.bytes(a) ? '1' : '0';
        return out;
    };
    std::vector<Place> all = told();
    const uint32_t first = r.object(block + 1), second = r.object(other);
    CHECK(left(all) == "111111111111", "all told: " + left(all));
    r.freed(block, 0);
    r.freed(0x1000u, 0);
    CHECK(left(all) == "111111111111" && r.take_changed().empty(), "nothing freed: " + left(all));
    r.freed(block, 64);
    CHECK(left(all) == "000111110100", "our bytes freed: " + left(all));
    CHECK(r.object(block + 1) != first && r.object(other) == second, "what is drawn from there next is another");
    const auto c = r.take_changed();
    CHECK(c.size() == 3, "and what was made from the bytes is told of");
    all = told();
    r.freed(0x1010u, 0x30);
    CHECK(left(all) == "111110011111", "addresses freed: " + left(all));
    r.freed(0x2004u, 0x10);
    CHECK(left(all) == "111110011011", "in the middle of the bytes: " + left(all));
    CHECK(r.bytes(0x2003) && !r.bytes(0x2004) && !r.bytes(0x2013) && r.bytes(0x2014) == other + 4 && r.take_changed().size() == 1, "their edges");
    r.freed(0u, 0xFFFFFFFFu);
    CHECK(left(all) == "111100000000", "every address: " + left(all));
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    static const struct {
        const char* name;
        void (*run)();
    } kTests[] = {{"settings", settings}, {"outside", outside}, {"stay", stay}, {"lists", lists}, {"order", order}, {"sources", sources}, {"threads", threads}, {"changes", changes}, {"freed", freed}};
    for (const auto& t : kTests)
        if (argc > 1 && !strcmp(argv[1], t.name))
            t.run();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !g_checks ? 1 : 0;
}
