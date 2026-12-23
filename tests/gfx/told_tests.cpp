// What the game's builders of GPU lists tell our renderer, against the words they write (docs/draw-record.md): each is run on made-up settings,
// its words read into registers, and every register compared with the state the record comes to (words_check.h). That the words are the
// original's is the differential tests' (render_pica_commands and the like). Only settings the 3DS has are made up: with others the words run
// into one another. "caught" is the reader's own test: the same with one thing told wrongly at a time. `told_tests <name>` runs one; prints a line per failed check and "N checks, M failed".
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <tuple>
#include <type_traits>
#include <variant>

#include "../../src/game/graphics/display.h"
#include "../../src/game/graphics/mesh_draw.h"
#include "../../src/game/graphics/state_commands.h"
#include "../../src/game/graphics/viewport.h"
#include "../../src/game/sdk/gr_render_parts.h"
#include "../../src/game/sdk/gr_shader.h"
#include "../../src/game/sdk/gr_shader_full.h"
#include "../../src/game/sdk/gr_texture.h"
#include "../../src/game/sdk/gr_vertex.h"
#include "../../src/game/sdk/gx.h"
#include "../native/quiet_faults.h"
#include "words_check.h"

using namespace albw_gfx::record;
using albw::display::StateBlock;

static int g_checks = 0, g_failed = 0;

static std::mt19937 g_random(395);
static uint32_t below(uint32_t n) { return uint32_t(g_random() % n); }
static uint8_t one(uint32_t n) { return uint8_t(below(n)); }
static float number() {
    static const float kSome[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 1e-30f, -1e-30f, 1e20f, 0.25f, 0.999999f};
    return below(3) ? kSome[below(10)] : (float(below(20001)) - 10000.0f) / 997.0f;
}

template <typename... F>
struct Each : F... { using F::operator()...; };
template <typename... F>
Each(F...) -> Each<F...>;

// Every number of what is told, one after another.
template <typename F>
static void numbers(Setting& s, F f) {
    const auto three = [&](auto& c) { f(c.r); f(c.g); f(c.b); };
    const auto place = [&](uint32_t& address) { f(address, 8u); };   // the words leave out an address's last 3 bits
    std::visit(Each{
        [&](ShadowOutput& v) { f(v.on); }, [&](BlendColor& v) { f(v.value.r); f(v.value.g); f(v.value.b); f(v.value.a); },
        [&](BlendRule& v) { f(v.color); f(v.alpha); f(v.source_color); f(v.target_color); f(v.source_alpha); f(v.target_alpha); },
        [&](AlphaTest& v) { f(v.on); f(v.pass); }, [&](AlphaReference& v) { f(v.value); }, [&](StencilTest& v) { f(v.on); f(v.pass); },
        [&](StencilValues& v) { f(v.reference); f(v.read_mask); f(v.write_mask); }, [&](StencilOps& v) { f(v.fail); f(v.depth_fail); f(v.both_pass); },
        [&](DepthTest& v) { f(v.on); f(v.pass); f(v.write_depth); for (bool& c : v.write_color) f(c); },
        [&](ReadColor& v) { f(v.on); }, [&](WriteColor& v) { f(v.on); }, [&](ReadDepth& v) { f(v.depth); f(v.stencil); },
        [&](WriteDepth& v) { f(v.depth); f(v.stencil); }, [&](DepthScale& v) { f(v.scale); f(v.by_w); }, [&](DepthOffset& v) { f(v.offset); },
        [&](ShadowFade& v) { f(v.scale); f(v.offset); }, [&](ShadowLookup& v) { f(v.bias); f(v.perspective); },
        [&](ColorBuffer& v) { place(v.address); f(v.format); }, [&](DepthBuffer& v) { place(v.address); f(v.bits, uint8_t(8)); f(v.stencil); },
        [&](TargetSize& v) { f(v.width); f(v.height); }, [&](Viewport& v) { f(v.x); f(v.y); f(v.width); f(v.height); },
        [&](Scissor& v) { f(v.mode); f(v.left); f(v.bottom); f(v.right); f(v.top); },
        [&](CombinerSources& v) { for (uint8_t& c : v.color) f(c); for (uint8_t& a : v.alpha) f(a); },
        [&](CombinerMath& v) {
            for (uint8_t& c : v.color_operand) f(c);
            for (uint8_t& a : v.alpha_operand) f(a);
            f(v.color_op); f(v.alpha_op); f(v.color_scale); f(v.alpha_scale);
        },
        [&](CombinerConstant& v) { f(v.value.r); f(v.value.g); f(v.value.b); f(v.value.a); }, [&](CombinerBuffer& v) { f(v.color_from); f(v.alpha_from); },
        [&](CombinerBufferColor& v) { f(v.value.r); f(v.value.g); f(v.value.b); f(v.value.a); },
        [&](TextureUse& v) { for (bool& o : v.on) f(o); f(v.third_takes_second_place); },
        [&](TextureImage& v) { for (int i = 0; i < (v.unit ? 1 : 6); ++i) place(v.address[i]); }, [&](TextureSize& v) { f(v.width); f(v.height); },
        [&](TextureFormat& v) { f(v.format); }, [&](TextureSampling& v) { f(v.kind); f(v.s); f(v.t); f(v.linear_up); f(v.linear_down); f(v.mips); },
        [&](TextureLevels& v) { f(v.bias); f(v.first); f(v.last); }, [&](TextureBorder& v) { f(v.color.r); f(v.color.g); f(v.color.b); f(v.color.a); },
        [&](TextureLastLevel& v) { f(v.last); }, [&](LightTableNext& v) { f(v.table); },
        [&](Light& v) {
            three(v.source.specular0); three(v.source.specular1); three(v.source.diffuse); three(v.source.ambient);
            for (auto& p : v.source.position) f(p);
            for (auto& p : v.source.spot) f(p);
            f(v.source.directional); f(v.source.two_sided_diffuse); f(v.source.geometric_factor0); f(v.source.geometric_factor1);
            f(v.source.dist_atten_bias); f(v.source.dist_atten_scale);
        },
        [&](LightColors& v) { three(v.specular0); three(v.specular1); three(v.diffuse); three(v.ambient); },
        [&](LightPosition& v) { for (auto& p : v.position) f(p); }, [&](LightSpot& v) { for (auto& p : v.spot) f(p); },
        [&](LightAround& v) { three(v.color); }, [&](LightOrder& v) { for (uint8_t& l : v.light) f(l); },
        [&](LightingRule& v) {
            albw_gfx::LightingConfig& c = v.config;
            for (auto* on : {&c.enable_shadow, &c.enable_primary_alpha, &c.enable_secondary_alpha, &c.shadow_primary, &c.shadow_secondary, &c.shadow_invert, &c.shadow_alpha,
                             &c.clamp_highlights, &c.disable_bump_renorm, &c.disable_lut_d0, &c.disable_lut_d1, &c.disable_lut_fr, &c.disable_lut_rr, &c.disable_lut_rg, &c.disable_lut_rb})
                f(*on);
            f(c.config); f(c.bump_selector); f(c.shadow_selector); f(c.bump_mode); f(c.disable_shadow); f(c.disable_spot_atten); f(c.disable_dist_atten);
        },
        [&](LightingInputs& v) { for (int k = 0; k < 7; ++k) { f(v.absolute[k]); f(v.input[k]); f(v.scale[k]); } },
        [&](FogTable& v) {   // of one step
            auto steps = std::make_shared<std::vector<Step>>(*v.steps);
            f(steps->at(3).value); f(steps->at(3).to_next);
            v.steps = steps;
        },
        [&](LightTableSteps& v) {   // of one step
            auto steps = std::make_shared<std::vector<Step>>(*v.steps);
            f(steps->at(3).value); f(steps->at(3).to_next);
            v.steps = steps;
        },
        [&](LightingOn& v) { f(v.on); }, [&](LightCount& v) { f(v.count, uint8_t(2)); }, [&](FogOn& v) { f(v.on); }, [&](FogDirection& v) { f(v.far_first); },
        [&](FogColor& v) { f(v.color.r); f(v.color.g); f(v.color.b); }, [&](Rows& v) { f(v.first); for (float& n : v.rows.at(0).v) f(n); },
        [&](Switches& v) { f(v.on); }, [&](Loop& v) { f(v.times); f(v.start); f(v.step); },
        [&](Inputs& v) {   // of the first that is read from the vertices
            const auto i = std::find_if(v.input.begin(), v.input.end(), [](const Input& in) { return in.from == Input::Array; });
            if (i != v.input.end()) { f(i->from); f(i->type); f(i->count); f(i->address); f(i->stride); }
        },
        [&](InputValue& v) { for (float& n : v.value.v) f(n); },
        [&](auto& v) {   // one number; and those with none that the words have
            if constexpr (std::is_enum_v<std::decay_t<decltype(v)>>)
                f(v);
        }}, s);
}
static void numbers(Draw& d, const std::function<void(uint32_t&)>& f, const std::function<void(Draw::Index&)>& kind) {
    f(d.count);
    kind(d.index);
    if (d.index != Draw::InOrder)
        f(d.indices);
}
// Another value for a number.
template <typename T>
static void change(T& v, T by = T(1)) {
    if constexpr (std::is_same_v<T, bool>)
        v = !v;
    else if constexpr (std::is_same_v<T, float>)
        v = v >= 8 && v < 9 ? 4.5f : 8.5f;
    else
        v = T(unsigned(v) ^ unsigned(by));
}
static void numbers(Draw& d, int which) {
    int n = 0;
    numbers(d, [&](uint32_t& v) { if (n++ == which) change(v); }, [&](Draw::Index& v) { if (n++ == which) change(v); });
}

// Tells a recorder all it is told but for one thing at a time: left out, or one of its numbers changed. Which ones, by how often each was tried.
class Spoiler final : public Listener {
public:
    enum How { LeftOut = -2, LeftOver = -1 };   // on settings no one had told, or after others; from 0 on: which number is changed
    struct Count { int tried = 0, caught = 0; };
    using Kind = std::tuple<size_t, int, int>;   // which of the settings (or, past them, a draw), its unit, stage or light, and how
    std::map<Kind, Count> counts;

    // Before each run and after it: what differed goes in `said`, and the recorder gets what it should have had. True when it can't, as with rows
    // told at another number or a lighting table's steps given to another: those stay told.
    void begin(Recorder* to, std::set<std::pair<size_t, int>>* before) {
        to_ = to;
        before_ = before;
        all_.clear();
        spoiled_ = false;
    }
    bool end(std::vector<std::string>& said) {
        if (spoiled_) {
            Count& c = counts[what_];
            ++c.tried;
            c.caught += !said.empty();
            said.clear();
        }
        for (const Setting& s : all_) {
            to_->set(s);
            before_->insert({s.index(), part(s)});
        }
        to_->close();
        to_->end_frame();
        const size_t kind = std::get<0>(what_);
        return spoiled_ && !all_.empty() && ((kind == Setting(Rows()).index() && std::get<2>(what_) == 0) || kind == Setting(LightTableNext()).index());
    }
    void set(Setting s) override {
        all_.push_back(s);
        int n = 0;
        numbers(s, [&](auto&, auto...) { ++n; });
        const size_t kind = s.index();
        if (!choose(kind, part(s), n, before_->count({kind, part(s)})))
            return to_->set(std::move(s));
        const int how = std::get<2>(what_);
        if (how < 0)
            return;
        n = 0;
        numbers(s, [&](auto& v, auto... by) { if (n++ == how) change(v, by...); });
        to_->set(std::move(s));
    }
    void draw(Draw d) override {
        int n = 0;
        numbers(d, [&](uint32_t&) { ++n; }, [&](Draw::Index&) { ++n; });
        if (!choose(std::variant_size_v<Setting>, 0, n, false))
            return to_->draw(std::move(d));
        if (std::get<2>(what_) < 0)
            return;
        numbers(d, std::get<2>(what_));
        to_->draw(std::move(d));
    }
    void fill(const Fill& f) override { to_->fill(f); }
    void copy(const Copy& c) override { to_->copy(c); }
    void copy(const ByteCopy& c) override { to_->copy(c); }
    void close() override { to_->close(); }
    void begin_list() override { to_->begin_list(); }
    void end_list(Place p) override { to_->end_list(p); }
    void move_list(Place from, Place to) override { to_->move_list(from, to); }
    void forget_list(Place p) override { to_->forget_list(p); }
    void call(Place p) override { to_->call(p); }
    uint32_t object(const void* o) override { return to_->object(o); }
    void forget_object(const void* o) override { to_->forget_object(o); }
    uint32_t program(const std::string& name) override { return to_->program(name); }
    void changed(const void* bytes, uint32_t address, uint32_t size) override { to_->changed(bytes, address, size); }
    void freed(const void* bytes, size_t size) override { to_->freed(bytes, size); }
    void freed(uint32_t address, uint32_t size) override { to_->freed(address, size); }

private:
    // Which of several of a kind.
    static int part(const Setting& s) {
        return std::visit(Each{
            [](const CombinerSources& v) { return int(v.stage); }, [](const CombinerMath& v) { return int(v.stage); },
            [](const CombinerConstant& v) { return int(v.stage); }, [](const TextureImage& v) { return int(v.unit); },
            [](const TextureSize& v) { return int(v.unit); }, [](const TextureFormat& v) { return int(v.unit); },
            [](const TextureSampling& v) { return int(v.unit); }, [](const TextureLevels& v) { return int(v.unit); },
            [](const TextureBorder& v) { return int(v.unit); }, [](const TextureLastLevel& v) { return int(v.unit); }, [](const Light& v) { return int(v.light); },
            [](const LightColors& v) { return int(v.light); }, [](const LightPosition& v) { return int(v.light); }, [](const LightSpot& v) { return int(v.light); },
            [](const Rows& v) { return int(v.stage); }, [](const Switches& v) { return int(v.stage); },
            [](const Loop& v) { return 8 * int(v.stage) + v.number; }, [](const InputValue& v) { return int(v.input); }, [](const auto&) { return 0; }}, s);
    }
    bool choose(size_t kind, int part, int fields, bool before) {
        if (spoiled_ || random_() % 8)   // most are passed over, so that the last ones told get their turn too
            return false;
        Kind least{kind, part, before ? LeftOver : LeftOut};
        for (int n = 0; n < fields; ++n)
            if (counts[{kind, part, n}].tried < counts[least].tried)
                least = {kind, part, n};
        if (counts[least].tried >= 40 && random_() % 16)
            return false;
        what_ = least;
        return spoiled_ = true;
    }

    Recorder* to_ = nullptr;
    std::set<std::pair<size_t, int>>* before_ = nullptr;
    std::vector<Setting> all_;   // told in this run, as they should be
    bool spoiled_ = false;
    Kind what_;
    std::mt19937 random_{397};
};
static Spoiler* g_spoiler = nullptr;

// `build` writes from the pointer it is given and answers the end. Its words, on the registers and the state the ones before left.
struct Both {
    albw_tests::WordsCheck words;
    std::unique_ptr<Recorder> recorder = std::make_unique<Recorder>();
    std::set<std::pair<size_t, int>> before;   // the kinds told, for the spoiler
    // Starts over on a GPU with nothing set, now and then and only with the spoiler; true when it did.
    bool anew(int i) {
        if (!g_spoiler || i % 8)
            return false;
        *this = Both();
        return true;
    }
    std::vector<std::string> run(const std::function<uint32_t*(uint32_t*)>& build) {
        std::vector<uint32_t> out(4096);
        if (g_spoiler)
            g_spoiler->begin(recorder.get(), &before);
        told = g_spoiler ? static_cast<Listener*>(g_spoiler) : recorder.get();
        const uint32_t* const end = build(out.data());
        told = nullptr;
        words.feed(out.data(), size_t(end - out.data()));
        recorder->draw(Draw());
        recorder->close();
        std::vector<std::string> said = words.compare(recorder->end_frame());
        if (g_spoiler && g_spoiler->end(said))
            *this = Both();
        return said;
    }
};

static void check(const char* what, const std::vector<std::string>& said) {
    ++g_checks;
    if (said.empty())
        return;
    ++g_failed;
    if (g_failed <= 40)
        printf("FAILED %s: %s%s\n", what, said[0].c_str(), said.size() > 1 ? (" and " + std::to_string(said.size() - 1) + " more").c_str() : "");
}

// A state block with settings the 3DS has, its parts' pointers to itself.
static StateBlock block() {
    StateBlock s;
    s.m00 = one(2);
    s.m01 = one(5);
    s.m02 = one(5);
    for (uint8_t* p : {&s.m03, &s.m04, &s.m05, &s.m06})
        *p = one(15);
    for (uint8_t* p : {&s.m07, &s.m08, &s.m09, &s.m0A})
        *p = one(256);
    s.m10 = one(2);
    s.m11 = one(16);
    s.m18 = one(4) == 0;
    s.m19 = one(2);
    s.m1C = number();
    s.m24 = number();
    s.m28 = number();
    s.m30 = one(2);
    s.m31 = one(256);
    s.m32 = one(8);
    s.m38 = one(2);
    s.m39 = below(3) ? one(256) : 0;
    s.m3C = one(8);
    s.m40 = one(256);
    s.m44 = one(256);
    for (uint8_t* p : {&s.m48, &s.m49, &s.m4A})
        *p = one(8);
    s.m50 = below(3) ? one(16) : below(2) ? 0xF : 0;
    s.m54 = one(2);
    s.m55 = one(2);
    s.m56 = one(8);
    s.m5C = one(2);
    s.m5D = one(2);
    s.m5E = one(2);
    s.m64 = below(2) ? 0.0f : number();
    s.m68 = one(2);
    s.m6C = number();
    s.m70 = number();
    s.m74 = number();
    s.m78 = below(2) ? 24 : 16;
    return s;
}

static void point(StateBlock& s) { s.m0C = s.m14 = s.m2C = s.m34 = s.m4C = s.m58 = s.m60 = s.m7C = &s; }

static void state() {
    using namespace albw::display;
    using Writer = uint32_t* (*)(const StateBlock&, uint32_t*, bool);
    const std::pair<const char*, Writer> kParts[] = {{"cull", cullCommands}, {"blend", blendCommands}, {"logic operation", logicOpCommands}, {"alpha test", alphaTestCommands},
                                                     {"stencil", stencilCommands}, {"depth", depthCommands}, {"what is written", writeMaskCommands}};
    Both all;   // one after another, so that what one leaves alone has to stay
    for (int i = 0; i < 400; ++i) {
        all.anew(i);
        StateBlock s = block();
        point(s);
        for (const auto& [name, write] : kParts) {
            const bool more = one(2);
            const auto build = [&, write = write](uint32_t* out) { return write(s, out, more); };
            Both alone;
            check(name, alone.run(build));
            check((std::string(name) + ", after others").c_str(), all.run(build));
        }
        const bool more = one(2), head = one(2);
        check("a shadow's output", all.run([&](uint32_t* out) { return depthRangeCommands(s, out, more, head); }));
        check("depth map", all.run([&](uint32_t* out) { return depthMapCommands(s, out); }));
        Both whole;
        check("a whole block", whole.run([&](uint32_t* out) { return stateBlockCommands(s, out, head); }));
        check("a whole block, after others", all.run([&](uint32_t* out) { return stateBlockCommands(s, out, head); }));
        if (i % 20 == 0)
            check("the default state, after others", all.run([&](uint32_t* out) { return stateDefaultCommands(out, head); }));
    }
    Both fresh;
    check("the default state", fresh.run([&](uint32_t* out) { return stateDefaultCommands(out, true); }));
}

static void fixed() {
    using namespace albw::display;
    Both shapes;
    for (uint32_t flag = 0; flag < 2; ++flag)
        for (uint32_t value = 0; value < 4; ++value) {
            Both b;
            check("the shape, after others", shapes.run([&](uint32_t* out) { return fixedCommands(out, flag, value); }));
            check("the shape", b.run([&](uint32_t* out) { return fixedCommands(out, flag, value); }));
        }
    for (int head = 0; head < 2; ++head) {
        Both a, b;
        check("textures off", a.run([&](uint32_t* out) { return lightingHeadCommands(out, head); }));
        check("lights off", b.run([&](uint32_t* out) { return lightingEnableCommands(out, head); }));
    }
    Both b;
    b.words.compare_unread = true;
    check("a shader's state", b.run([&](uint32_t* out) { return shaderStateCommands(out); }));
}

static void combiner() {
    Both all;
    for (int i = 0; i < 400; ++i) {
        all.anew(i);
        nn::gr::Combiner c;
        for (nn::gr::CombinerStage& s : c.stages) {
            s.m00 = one(10);
            s.m09 = one(10);
            for (int k = 0; k < 3; ++k) {
                s.m04[k] = one(16);
                s.m0D[k] = one(16);
                s.m01[k] = one(14);
                s.m0A[k] = one(8);
            }
            s.m07 = one(3);
            s.m10 = one(3);
            s.m08 = one(2);
            s.m11 = one(2);
            for (uint8_t& v : s.m12)
                v = one(256);
        }
        for (uint8_t& v : c.m90)
            v = one(256);
        check("the combiner", all.run([&](uint32_t* out) { return albw::display::combinerCommands(c, out); }));
    }
}

static void textures() {
    using namespace nn::gr;
    Both all;
    for (int i = 0; i < 600; ++i) {
        all.anew(i);
        UnitSet set;
        Unit* const units[3] = {&set.first.unit, &set.second.unit, &set.others[0].unit};
        for (Unit* u : units) {
            u->m00 = 0x18000000 + below(0x600000) / 8 * 8;
            u->m04 = uint16_t(8u << below(8));
            u->m06 = uint16_t(8u << below(8));
            u->m08 = one(14);
            u->m09 = one(4);
            u->m0A = one(4);
            u->m0B = one(2);
            u->m0C = one(6);
            const float kBias[] = {0.0f, 0.5f, -0.75f, -16.0f, -20.0f, 15.99f, 16.0f, 40.0f, 1.0f / 256.0f, -1.0f / 256.0f};
            u->m10 = kBias[below(10)];
            u->m14[0] = one(8);
            u->m14[1] = one(8);
            for (int k = 2; k < 6; ++k)
                u->m14[k] = one(256);
        }
        set.first.kind = one(6);
        for (uint32_t& face : set.first.m20)
            face = 0x18000000 + below(0x600000) / 8 * 8;
        set.first.m34 = 0x18000000 + below(0x600000) / 8 * 8;
        set.second.kind = one(2);
        set.others[0].kind = one(2);
        set.others[0].m1D = one(2);
        const bool clear = one(2);
        check("the textures", all.run([&](uint32_t* out) { return writeTextureCommands(set, out, clear); }));
        check("one texture", all.run([&](uint32_t* out) {
            return i % 3 == 0 ? writeTexture0(set.first, out, clear) : i % 3 == 1 ? writeTexture1(set.second, out, clear) : writeTexture2(set.others[0], out, clear);
        }));
    }
}

// Made-up vertices: some arrays of one or several inputs, some constants, no input twice.
static void vertices() {
    using namespace nn::gr;
    static const uint32_t kBytes[16] = {1, 1, 2, 4, 2, 2, 4, 8, 3, 3, 6, 12, 4, 4, 8, 16};
    Both all;
    const auto start = [](uint32_t* out) { return albw::display::shaderStateCommands(out); };
    all.run(start);
    for (int i = 0; i < 600; ++i) {
        if (all.anew(i))
            all.run(start);
        Vertex v;
        std::vector<int> free = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
        std::shuffle(free.begin(), free.end(), g_random);
        const auto take = [&] {
            const int r = free.back();
            free.pop_back();
            return r;
        };
        for (uint32_t a = below(4), at = 0; a > 0 && free.size() > 3; --a, at += 1 + below(3)) {
            LoadArray& array = v.arrays[at];
            array.address = 0x18000000 + 16 * below(0x10000);
            const uint32_t elements = 1 + below(3);
            for (uint32_t k = 0; k < elements; ++k) {
                array.types[k] = one(16);
                array.bytes[k] = kBytes[array.types[k]];
                array.regs[k] = take();
                v.enabled[array.regs[k]] = 1;
            }
            if (below(3) == 0) {   // some bytes left out at the end
                array.types[elements] = 3;
                array.bytes[elements] = 4 * (1 + below(4));
            }
        }
        for (uint32_t c = below(4) + (free.size() == 12); c > 0 && !free.empty(); --c) {
            const int r = take();
            v.enabled[r] = 1;
            v.consts[r].set = 1;
            for (float& f : v.consts[r].values)
                f = number();
        }
        check("the inputs", all.run([&](uint32_t* out) {
            out[11] = 0;
            return v.makeEnableCommands(out);
        }));
        IndexStream stream;
        stream.address = 0x18000000 + 2 * below(0x10000);
        stream.count = 3 + below(300);
        stream.bytes = one(2);
        check("a shape", all.run([&](uint32_t* out) { return makeDrawCommands(out, stream); }));
        check("one by its indices and one in order", all.run([&](uint32_t* out) {
            out = makeDrawCommands(out, stream);
            const uint32_t inOrder[4] = {3 + below(300), 0x000F0228, 1, 0x000F022E};
            std::copy(inOrder, inOrder + 4, out);
            told->draw({Draw::InOrder, 0, inOrder[0], {}});
            return out + 4;
        }));
        check("the inputs taken back", all.run([&](uint32_t* out) { return v.makeDisableCommands(out); }));
    }
}

// A made-up binary: `count` shaders, the last a geometry shader when `geometry`, with constants of every kind.
static std::vector<uint8_t> binary(uint32_t count, bool geometry) {
    std::vector<uint8_t> b(8 + 4 * count);
    const auto put = [&](size_t at, uint32_t v) { std::memcpy(&b[at], &v, 4); };
    put(0, 0x424C5644);
    put(4, count);
    const size_t dvlp = b.size();
    const uint32_t code = 40 + below(600), descriptors = 1 + below(40);
    b.resize(dvlp + 0x28 + 4 * code + 8 * descriptors);
    put(dvlp + 8, 0x28);
    put(dvlp + 0xC, code);
    put(dvlp + 0x10, 0x28 + 4 * code);
    put(dvlp + 0x14, descriptors);
    for (size_t at = dvlp + 0x28; at < b.size(); at += 4)
        put(at, g_random());
    for (uint32_t i = 0; i < count; ++i) {
        const size_t d = b.size();
        put(8 + 4 * i, uint32_t(d));
        const uint32_t constants = below(20), outputs = 1 + below(5);
        b.resize(d + 0x40 + 0x14 * constants + 8 * outputs);
        const bool isGeometry = geometry && i == count - 1;
        b[d + 6] = isGeometry;
        put(d + 8, below(code));
        b[d + 0x14] = isGeometry ? one(3) : 0;
        put(d + 0x18, 0x40);
        put(d + 0x1C, constants);
        put(d + 0x28, 0x40 + 0x14 * constants);
        put(d + 0x2C, outputs);
        for (uint32_t c = 0; c < constants; ++c) {
            const size_t e = d + 0x40 + 0x14 * c;
            const uint32_t kind = below(4) ? 2 : below(2);
            const uint32_t reg = kind == 2 ? below(96) : kind == 1 ? below(4) : below(16);
            put(e, kind | reg << 16);
            for (int k = 0; k < 4; ++k)
                put(e + 4 + 4 * k, kind == 2 ? (below(5) ? g_random() & 0xFFFFFF : 0) : kind == 1 && k < 3 ? below(256) : kind == 0 && k == 0 ? below(2) : 0);
        }
        for (uint32_t o = 0; o < outputs; ++o) {
            put(d + 0x40 + 0x14 * constants + 8 * o, below(7) | o << 16);
            put(d + 0x40 + 0x14 * constants + 8 * o + 4, 1 + below(15));
        }
    }
    return b;
}

static void shaders() {
    using namespace nn::gr;
    Both all;
    for (int i = 0; i < 150; ++i) {
        all.anew(i);
        const bool geometry = one(2);
        const uint32_t count = 1 + geometry + below(3);
        const std::vector<uint8_t> b = binary(count, geometry);
        const int32_t vertex = int32_t(below(count - geometry)), last = geometry && below(3) ? int32_t(count - 1) : -1;
        nn::gr::Shader small;
        std::vector<uint32_t> work(small.workBytes(b.data(), b.size()) / 4);
        nn::gr::Shader shader;
        shader.setUp(b.data(), b.size(), vertex, last, work.data(), work.size());
        check("a shader and its code", all.run([&](uint32_t* out) { return shader.writeFullCommands(out); }));
        const bool mode = one(2);
        check("a shader", all.run([&](uint32_t* out) { return shader.writeShaderCommands(out, mode); }));
        const auto full = std::make_unique<FullShader>();
        full->setUp(b.data(), uint32_t(b.size()), vertex, last);
        const auto put = [](const std::vector<uint32_t>& words, uint32_t* out) { return std::copy(words.begin(), words.end(), out); };
        check("the larger object's shader and its code", all.run([&](uint32_t* out) {
            std::vector<uint32_t> words;
            full->makeFullCommand(words);
            return put(words, out);
        }));
        check("the larger object's shader", all.run([&](uint32_t* out) {
            std::vector<uint32_t> words;
            full->makeShaderCommand(words, mode);
            return put(words, out);
        }));
    }
}

static void screens() {
    using namespace albw::display;
    Both all;
    for (int i = 0; i < 400; ++i) {
        all.anew(i);
        albw::display::Scissor s;
        s.enabled = one(2);
        s.x = int32_t(below(300)) - 40;
        s.y = int32_t(below(500)) - 40;
        s.w = int32_t(below(300));
        s.h = int32_t(below(500));
        s.limitX = 0xF0;
        s.limitY = 0x190;
        check("the scissor", all.run([&](uint32_t* out) { return scissorCommands(s, out); }));
        const uint32_t rect[4] = {below(100), below(100), 1 + below(400), 1 + below(400)};
        check("the viewport", all.run([&](uint32_t* out) {
            albw::viewport_commands(reinterpret_cast<const uint8_t*>(rect), out);
            return out + 10;
        }));
        sead::ScreenSetup screen;
        screen.m00 = 0x1F000000 + 16 * below(0x10000);
        screen.m04 = decltype(screen.m04)(below(2) ? 0 : 2 + below(3));
        screen.m24 = 0x1F000000 + 16 * below(0x10000);
        screen.m28 = decltype(screen.m28)(below(3) ? 3 : below(2) ? 2 : 0);
        screen.m40 = decltype(screen.m40)(8 * (1 + below(60)));
        screen.m44 = decltype(screen.m44)(8 * (1 + below(60)));
        const uint32_t flags = below(8);
        const bool first = one(2);
        check("the screen's buffers", all.run([&](uint32_t* out) { return writeScreenCommands(screen, out, flags, first); }));
    }
}

// The lighting tables, by words of our own: the game has no builder of them, only lists in its files.
static void tables() {
    Both all;
    for (int i = 0; i < 100; ++i) {
        all.anew(i);
        check("a lighting table", all.run([&](uint32_t* out) {
            static const albw_gfx::LutId kTables[] = {albw_gfx::kLutD0, albw_gfx::kLutD1, albw_gfx::kLutFresnel, albw_gfx::kLutReflectB, albw_gfx::kLutReflectG, albw_gfx::kLutReflectR,
                                                      albw_gfx::LutId(8 + below(8)), albw_gfx::LutId(16 + below(8))};
            const albw_gfx::LutId table = kTables[below(8)];
            tell(LightTableNext{table});
            *out++ = uint32_t(table) << 8;
            *out++ = 0xF01C5;
            auto steps = std::make_shared<std::vector<Step>>();
            for (uint32_t k = 0; k < 256; ++k) {
                const int size = int(below(0x800)), value = int(below(0x1000));
                const bool down = one(2);
                steps->push_back({int16_t(value), int16_t(down ? -size : size)});
                *out++ = uint32_t(value) | uint32_t(size) << 12 | uint32_t(down) << 23;
                if (k % 128 == 0)
                    *out++ = 0x07FF01C8;
                else if (k % 128 == 127)
                    *out++ = 0;
            }
            tell(LightTableSteps{steps});
            return out;
        }));
    }
}

// The lights as a material's list writes them (mesh_lights.cpp), then parts of them alone.
static void lights() {
    using namespace albw::display;
    Both all;
    for (int i = 0; i < 300; ++i) {
        all.anew(i);
        std::vector<uint8_t> light(0x1B0);
        const auto word = [&](size_t at, uint32_t v) { std::memcpy(&light[at], &v, 4); };
        for (size_t k = 0; k < 3; ++k)
            light[k] = one(256);
        const bool none = below(3) == 0;
        for (uint32_t k = 0; k < 8; ++k) {
            const size_t at = 4 + 0x2C * k;
            light[at] = uint8_t(k);
            for (size_t b = 1; b < 4; ++b)
                light[at + b] = one(2);
            for (size_t b = 4; b < 16; ++b)
                light[at + b] = one(256);
            word(at + 0x10, g_random());
            word(at + 0x14, below(0x10000));
            light[at + 0x18] = one(2);
            word(at + 0x1C, below(0x100000));
            word(at + 0x20, below(0x100000));
            word(at + 0x24, below(0x2000) | below(0x2000) << 16);
            word(at + 0x28, below(0x2000));
            for (const size_t on : {0x164, 0x16C, 0x174, 0x17C})
                light[on + k] = one(2);
            if (none)
                light[0x164 + k] = 0;
        }
        light[0x184] = one(16);
        for (size_t at = 0x185; at < 0x189; ++at)
            light[at] = one(4);
        for (size_t at = 0x189; at < 0x192; ++at)
            light[at] = one(2);
        const bool head = one(2);
        check("the lights' rule", all.run([&](uint32_t* out) { return lightingCommands(light.data(), out, head); }));
        check("the lights", all.run([&](uint32_t* out) { return lightsCommands(light.data(), out); }));
        const uint8_t which = one(8);
        uint8_t* const part = &light[4 + 0x2C * which];
        for (size_t b = 4; b < 16; ++b)
            part[b] = one(256);
        check("a light's colors alone", all.run([&](uint32_t* out) { return lightColorCommands(part, out); }));
        // The rest by words of our own: the game writes them as part of more.
        check("where a light is", all.run([&](uint32_t* out) {
            const uint16_t at[3] = {uint16_t(g_random()), uint16_t(g_random()), uint16_t(g_random())};
            tell(LightPosition{which, {at[0], at[1], at[2]}});
            out[0] = at[0] | uint32_t(at[1]) << 16;
            out[1] = 0x801F0144 + 0x10u * which;
            out[2] = at[2];
            out[3] = 0;
            return out + 4;
        }));
        check("which way a light looks", all.run([&](uint32_t* out) {
            const int to[3] = {int(below(0x2000)) - 0x1000, int(below(0x2000)) - 0x1000, int(below(0x2000)) - 0x1000};
            tell(LightSpot{which, {int16_t(to[0]), int16_t(to[1]), int16_t(to[2])}});
            out[0] = (uint32_t(to[0]) & 0x1FFF) | (uint32_t(to[1]) & 0x1FFF) << 16;
            out[1] = 0x801F0146 + 0x10u * which;
            out[2] = uint32_t(to[2]) & 0x1FFF;
            out[3] = 0;
            return out + 4;
        }));
        check("what each lighting table is looked up by", all.run([&](uint32_t* out) {
            LightingInputs v;
            uint32_t words[3] = {};
            for (int k = 0; k < 7; ++k) {
                v.absolute[k] = one(2);
                v.input[k] = decltype(v.input[k] + 0)(one(6));
                v.scale[k] = one(8);
                words[0] |= uint32_t(!v.absolute[k]) << (4 * k + 1);
                words[1] |= uint32_t(v.input[k]) << (4 * k);
                words[2] |= uint32_t(v.scale[k]) << (4 * k);
            }
            tell(v);
            for (uint32_t k = 0; k < 3; ++k) {
                *out++ = words[k];
                *out++ = 0xF01D0 + k;
            }
            return out;
        }));
        check("a texture's last level alone", all.run([&](uint32_t* out) {
            const uint8_t unit = one(3), last = one(8);
            tell(TextureLastLevel{unit, last});
            out[0] = uint32_t(last) << 16;
            out[1] = 0x40000 | (unit == 0 ? 0x84 : unit == 1 ? 0x94 : 0x9C);
            return out + 2;
        }));
    }
}

// The fog's table, by words of our own: its numbers' maker is the original's (0x00564B90).
static void fog() {
    Both all;
    for (int i = 0; i < 200; ++i) {
        all.anew(i);
        check("the fog", all.run([&](uint32_t* out) {
            auto steps = std::make_shared<std::vector<Step>>();
            *out++ = 0;
            *out++ = 0xF00E6;
            for (uint32_t k = 0; k < 128; ++k) {
                const int value = int(below(0x800)), next = int(below(0x2000)) - 0x1000;
                steps->push_back({int16_t(value), int16_t(next)});
                *out++ = uint32_t(value) << 13 | (uint32_t(next) & 0x1FFF);
                if (k == 0)
                    *out++ = 0x07FF00E8;
            }
            *out++ = 0;
            tell(FogTable{steps});
            return out;
        }));
    }
}

// One word written, or one thing told, that the other side doesn't have or the reader doesn't know: each has to be said, a 0 too.
static void unknown() {
    const auto said = [](const std::vector<std::string>& s, const char* what) { return s.size() == 1 && s[0].find(what) != std::string::npos; };
    const auto one = [](uint32_t reg, uint32_t value, auto... tells) {
        Both b;
        return b.run([&](uint32_t* out) {
            (tell(tells), ...);
            out[0] = value;
            out[1] = 0xF0000 | reg;
            return out + 2;
        });
    };
    const auto expect = [](bool ok, const char* what) { check(what, ok ? std::vector<std::string>() : std::vector<std::string>{"not said"}); };
    for (const uint32_t reg : {0x48u, 0xA8u, 0x1C7u}) {   // the extra clipping plane's numbers, a made-up texture's color, one with no meaning known
        expect(said(one(reg, 0), "doesn't know it"), "a register the reader doesn't know, with 0");
        expect(said(one(reg, 5), "doesn't know it"), "a register the reader doesn't know");
    }
    expect(said(one(0x1C8, 0), "no table is chosen"), "a lighting table's step for no table");
    expect(said(one(0xE8, 0), "none is chosen"), "a step of the fog's table for none");
    expect(one(0x22A, 7, FirstVertex{7}).empty(), "the first vertex");
    expect(said(one(0x22A, 7, FirstVertex{3}), "first vertex"), "another first vertex");
    expect(said(one(0x22A, 0), "no one told"), "a first vertex of 0 that no one told of");
    expect(one(0x10, 0, View()).empty(), "a view, which is in no word");
    expect(one(0x10, 0, Whose()).empty(), "nor is whose the draws are");
    for (const Setting& s : {Setting(LightPosition()), Setting(LightSpot()), Setting(LightAround()), Setting(LightOrder())})
        expect(!one(0x10, 0, s).empty(), "a light's setting told that is in no word");
    expect(said(one(0x10, 0, Cull::CounterClockwise), "isn't written"), "a setting told that is in no word");
    expect(said(one(0x40, 5, Cull::CounterClockwise), "no one told of"), "a bit that no one told of");
    expect(said(one(0x2B0, 0, Switches()), "every list has"), "a bit that every list has, left out");
    expect(one(0x2B0, 0x7FFF0000, Switches()).empty(), "and there");
}

// Whether the reader sees what it is for: every kind of setting the builders tell, left out, left over from the one before, and each of its
// numbers wrong, one at a time.
static void caught() {
    Spoiler spoiler;
    g_spoiler = &spoiler;
    for (int pass = 0; pass < 4; ++pass)
        for (const auto run : {state, fixed, combiner, textures, vertices, shaders, screens, tables, lights, fog})
            for (int i = 0; i < (run == fixed ? 100 : run == shaders ? 5 : run == combiner ? 8 : run == lights ? 4 : 1); ++i)   // those that tell the fewest times, more often
                run();
    g_spoiler = nullptr;
    std::set<size_t> kinds;
    for (const auto& [what, count] : spoiler.counts) {
        const auto [kind, part, how] = what;
        kinds.insert(kind);
        const std::string name = "Setting's kind " + std::to_string(kind) + ", part " + std::to_string(part) +
                                 (how == Spoiler::LeftOut ? ", left out" : how == Spoiler::LeftOver ? ", left over" : ", number " + std::to_string(how) + " wrong");
        check(name.c_str(), count.caught ? std::vector<std::string>() : std::vector<std::string>{"not seen in " + std::to_string(count.tried) + " tries"});
    }
    check("the kinds told", kinds.size() >= 60 ? std::vector<std::string>() : std::vector<std::string>{"only " + std::to_string(kinds.size())});
}

int main(int argc, char** argv) {
    albw_test::installQuietFaults();
    const std::map<std::string, void (*)()> kTests = {{"state", state}, {"fixed", fixed}, {"combiner", combiner}, {"textures", textures},
                                                       {"vertices", vertices}, {"shaders", shaders}, {"screens", screens}, {"tables", tables}, {"lights", lights}, {"fog", fog}, {"unknown", unknown}, {"caught", caught}};
    const auto it = kTests.find(argc > 1 ? argv[1] : "");
    if (it != kTests.end())
        it->second();
    printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed || !g_checks ? 1 : 0;
}
