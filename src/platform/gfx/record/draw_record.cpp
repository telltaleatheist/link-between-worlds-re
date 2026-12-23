// What a game's drawing tells our renderer, kept in order and made into a frame (draw_record.h; docs/draw-record.md).
#include "draw_record.h"

#include <algorithm>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <tuple>

namespace albw_gfx {
namespace record {

namespace {

void know(State& s, int part) { s.known.set(size_t(part)); }

void apply(State& s, const Mixing& v) { s.mixing = v; know(s, State::kMixing); }
void apply(State& s, const ShadowOutput& v) { s.shadow_output = v; know(s, State::kShadowOutput); }
void apply(State& s, const BlendRule& v) { s.blend = v; know(s, State::kBlendRule); }
void apply(State& s, const BlendColor& v) { s.blend_color = v; know(s, State::kBlendColor); }
void apply(State& s, const LogicOp& v) { s.logic = v; know(s, State::kLogicOp); }
void apply(State& s, const AlphaTest& v) { s.alpha = v; know(s, State::kAlphaTest); }
void apply(State& s, const AlphaReference& v) { s.alpha_reference = v; know(s, State::kAlphaReference); }
void apply(State& s, const StencilTest& v) { s.stencil = v; know(s, State::kStencilTest); }
void apply(State& s, const StencilValues& v) { s.stencil_values = v; know(s, State::kStencilValues); }
void apply(State& s, const StencilOps& v) { s.stencil_ops = v; know(s, State::kStencilOps); }
void apply(State& s, const DepthTest& v) { s.depth = v; know(s, State::kDepthTest); }
void apply(State& s, const ReadColor& v) { s.read_color = v; know(s, State::kReadColor); }
void apply(State& s, const WriteColor& v) { s.write_color = v; know(s, State::kWriteColor); }
void apply(State& s, const ReadDepth& v) { s.read_depth = v; know(s, State::kReadDepth); }
void apply(State& s, const WriteDepth& v) { s.write_depth = v; know(s, State::kWriteDepth); }
void apply(State& s, const DepthScale& v) { s.depth_scale = v; know(s, State::kDepthScale); }
void apply(State& s, const DepthOffset& v) { s.depth_offset = v; know(s, State::kDepthOffset); }
void apply(State& s, const ShadowFade& v) { s.shadow_fade = v; know(s, State::kShadowFade); }
void apply(State& s, const ShadowLookup& v) { s.shadow_lookup = v; know(s, State::kShadowLookup); }
void apply(State& s, const Cull& v) { s.cull = v; know(s, State::kCull); }
void apply(State& s, const ColorBuffer& v) { s.color_buffer = v; know(s, State::kColorBuffer); }
void apply(State& s, const DepthBuffer& v) { s.depth_buffer = v; know(s, State::kDepthBuffer); }
void apply(State& s, const TargetSize& v) { s.target_size = v; know(s, State::kTargetSize); }
void apply(State& s, const Viewport& v) { s.viewport = v; know(s, State::kViewport); }
void apply(State& s, const Scissor& v) { s.scissor = v; know(s, State::kScissor); }
void apply(State& s, const View& v) { s.view = v; know(s, State::kView); }

void apply(State& s, const CombinerSources& v) {
    TevStage& to = s.combiner.stage[v.stage];
    std::copy(v.color, v.color + 3, to.color_source);
    std::copy(v.alpha, v.alpha + 3, to.alpha_source);
    know(s, State::kCombinerSources + v.stage);
}
void apply(State& s, const CombinerMath& v) {
    TevStage& to = s.combiner.stage[v.stage];
    std::copy(v.color_operand, v.color_operand + 3, to.color_operand);
    std::copy(v.alpha_operand, v.alpha_operand + 3, to.alpha_operand);
    to.color_op = v.color_op;
    to.alpha_op = v.alpha_op;
    to.color_scale = v.color_scale;
    to.alpha_scale = v.alpha_scale;
    know(s, State::kCombinerMath + v.stage);
}
void apply(State& s, const CombinerConstant& v) {
    s.combiner.stage[v.stage].constant = v.value;
    know(s, State::kCombinerConstant + v.stage);
}
void apply(State& s, const CombinerBuffer& v) {
    s.combiner.buffer_update_color = v.color_from;
    s.combiner.buffer_update_alpha = v.alpha_from;
    know(s, State::kCombinerBuffer);
}
void apply(State& s, const CombinerBufferColor& v) { s.combiner.buffer_color = v.value; know(s, State::kCombinerBufferColor); }

void apply(State& s, const TextureUse& v) { s.texture_use = v; know(s, State::kTextureUse); }
void apply(State& s, const TextureImage& v) { s.image[v.unit] = v; know(s, State::kTextureImage + v.unit); }
void apply(State& s, const TextureSize& v) { s.size[v.unit] = v; know(s, State::kTextureSize + v.unit); }
void apply(State& s, const TextureFormat& v) { s.format[v.unit] = v; know(s, State::kTextureFormat + v.unit); }
void apply(State& s, const TextureSampling& v) { s.sampling[v.unit] = v; know(s, State::kTextureSampling + v.unit); }
void apply(State& s, const TextureLevels& v) {
    s.levels[v.unit] = v;
    know(s, State::kTextureLevels + v.unit);
    know(s, State::kTextureLastLevel + v.unit);
}
void apply(State& s, const TextureLastLevel& v) {
    s.levels[v.unit].last = v.last;
    know(s, State::kTextureLastLevel + v.unit);
}
void apply(State& s, const TextureBorder& v) { s.border[v.unit] = v; know(s, State::kTextureBorder + v.unit); }

void apply(State& s, const LightingOn& v) { s.lighting_on = v.on; know(s, State::kLightingOn); }
void apply(State& s, const LightColors& v) {
    LightSource& to = s.lighting.light[v.light];
    to.specular0 = v.specular0;
    to.specular1 = v.specular1;
    to.diffuse = v.diffuse;
    to.ambient = v.ambient;
    know(s, State::kLightColors + v.light);
}
void apply(State& s, const Light& v) {
    s.lighting.light[v.light] = v.source;
    for (const int part : {State::kLight, State::kLightColors, State::kLightPosition, State::kLightSpot})
        know(s, part + v.light);
}
void apply(State& s, const LightPosition& v) {
    std::copy(v.position, v.position + 3, s.lighting.light[v.light].position);
    know(s, State::kLightPosition + v.light);
}
void apply(State& s, const LightSpot& v) {
    std::copy(v.spot, v.spot + 3, s.lighting.light[v.light].spot);
    know(s, State::kLightSpot + v.light);
}
void apply(State& s, const LightAround& v) { s.lighting.global_ambient = v.color; know(s, State::kLightAround); }
void apply(State& s, const LightCount& v) { s.lighting.max_light_index = uint8_t(v.count ? v.count - 1 : 0); know(s, State::kLightCount); }
void apply(State& s, const LightOrder& v) { std::copy(v.light, v.light + 8, s.lighting.light_enable); know(s, State::kLightOrder); }
void apply(State& s, const LightingRule& v) {
    LightingConfig next = v.config;
    const LightingConfig& now = s.lighting;
    std::copy(now.light, now.light + 8, next.light);
    next.global_ambient = now.global_ambient;
    next.max_light_index = now.max_light_index;
    std::copy(now.light_enable, now.light_enable + 8, next.light_enable);
    std::copy(now.absolute_input, now.absolute_input + 7, next.absolute_input);
    std::copy(now.input, now.input + 7, next.input);
    std::copy(now.scale, now.scale + 7, next.scale);
    s.lighting = next;
    know(s, State::kLightingRule);
}
void apply(State& s, const LightingInputs& v) {
    std::copy(v.absolute, v.absolute + 7, s.lighting.absolute_input);
    std::copy(v.input, v.input + 7, s.lighting.input);
    std::copy(v.scale, v.scale + 7, s.lighting.scale);
    know(s, State::kLightingInputs);
}
void apply(State& s, const LightTable& v) { s.light_table[v.table] = v.steps; know(s, State::kLightTable + int(v.table)); }
void apply(State& s, const LightTableNext& v) { s.light_table_next = v; know(s, State::kLightTableNext); }
void apply(State& s, const LightTableSteps& v) {   // for no table when no one said which
    if (s.known[State::kLightTableNext])
        apply(s, LightTable{s.light_table_next.table, v.steps});
}

void apply(State& s, const FogOn& v) { s.fog = v; know(s, State::kFogOn); }
void apply(State& s, const FogDirection& v) { s.fog_direction = v; know(s, State::kFogDirection); }
void apply(State& s, const FogColor& v) { s.fog_color = v; know(s, State::kFogColor); }
void apply(State& s, const FogTable& v) { s.fog_table = v.steps; know(s, State::kFogTable); }

void apply(State& s, const Shader& v) { s.shader = v; know(s, State::kShader); }
void apply(State& s, const Rows& v) {
    for (size_t i = 0; i < v.rows.size() && v.first + i < 96; ++i) {
        s.rows[int(v.stage)][v.first + i] = v.rows[i];
        s.known_rows[int(v.stage)].set(v.first + i);
    }
}
void apply(State& s, const Switches& v) { s.switches[int(v.stage)] = v.on; know(s, State::kSwitches + int(v.stage)); }
void apply(State& s, const Loop& v) { s.loops[int(v.stage)][v.number] = v; know(s, State::kLoop + 4 * int(v.stage) + v.number); }

void apply(State& s, const Inputs& v) {
    for (size_t i = 0; i < 12; ++i) {
        s.input[i] = i < v.input.size() ? v.input[i] : Input();
        know(s, State::kInput + int(i));
    }
}
void apply(State& s, const InputValue& v) { s.input_value[v.input] = v.value; know(s, State::kInputValue + v.input); }
void apply(State& s, const FirstVertex& v) { s.first_vertex = v; know(s, State::kFirstVertex); }
void apply(State& s, const Shape& v) { s.shape = v; know(s, State::kShape); }
void apply(State& s, const Whose& v) { s.whose = v; know(s, State::kWhose); }

// A setting for a unit, stage, light, table or input there isn't is left out.
template <typename T>
bool fits(const T&) { return true; }
bool fits(const CombinerSources& v) { return v.stage < 6; }
bool fits(const CombinerMath& v) { return v.stage < 6; }
bool fits(const CombinerConstant& v) { return v.stage < 6; }
bool fits(const TextureImage& v) { return v.unit < 3; }
bool fits(const TextureSize& v) { return v.unit < 3; }
bool fits(const TextureFormat& v) { return v.unit < 3; }
bool fits(const TextureSampling& v) { return v.unit < 3; }
bool fits(const TextureLevels& v) { return v.unit < 3; }
bool fits(const TextureLastLevel& v) { return v.unit < 3; }
bool fits(const TextureBorder& v) { return v.unit < 3; }
bool fits(const Light& v) { return v.light < 8; }
bool fits(const LightColors& v) { return v.light < 8; }
bool fits(const LightPosition& v) { return v.light < 8; }
bool fits(const LightSpot& v) { return v.light < 8; }
bool fits(const LightTable& v) { return v.table < 24; }
bool fits(const LightTableNext& v) { return v.table < 24; }
bool fits(const Loop& v) { return v.number < 4; }
bool fits(const InputValue& v) { return v.input < 12; }

struct Before {
    bool operator()(const Place& a, const Place& b) const {
        return a.address != b.address ? a.address < b.address : std::less<const void*>()(a.bytes, b.bytes);
    }
};

}  // namespace

struct Recorder::Kept {
    // A list, or the frame: what the game closed, and the commands it hasn't.
    struct Commands {
        std::vector<Told> closed, open;
        void close() {
            std::move(open.begin(), open.end(), std::back_inserter(closed));
            open.clear();
        }
    };
    using List = std::shared_ptr<const std::vector<Told>>;

    // Where what the calling thread tells goes.
    Commands& at() {
        const auto it = making.find(std::this_thread::get_id());
        return it == making.end() ? frame : it->second.back();
    }

    void play(const std::vector<Told>& told, Frame& out) {
        for (const Told& t : told)
            std::visit([&](const auto& v) { play(v, out); }, t);
    }
    void play(const Setting& v, Frame&) {
        std::visit([&](const auto& s) {
            if (fits(s))
                apply(state, s);
        }, v);
    }
    void play(const Draw& v, Frame& out) {
        out.events.emplace_back(Drawn{state, v});
        for (Piece& p : std::get<Drawn>(out.events.back()).draw.pieces) {
            if (p.source.kind == Source::Unknown) {
                p.source = state.whose.source;
                p.moving_first = state.whose.moving_first;
                p.moving_count = state.whose.moving_count;
                p.jumped = state.whose.jumped;
            }
            p.repeat = seen[{state.view.screen, state.view.eye, state.view.layer, p.source.kind, p.source.object, p.source.part}]++;
        }
    }
    void play(const Fill& v, Frame& out) { out.events.emplace_back(v); }
    void play(const Copy& v, Frame& out) { out.events.emplace_back(v); }
    void play(const ByteCopy& v, Frame& out) { out.events.emplace_back(v); }
    void play(const Call& v, Frame& out) {
        const auto it = lists.find(v.list);
        if (it == lists.end() || !playing.insert(v.list).second) {   // one that calls itself would never end
            ++out.lists_not_told;
            return;
        }
        const List list = it->second;
        play(*list, out);
        playing.erase(v.list);
    }

    std::mutex lock;
    Commands frame;
    std::map<std::thread::id, std::vector<Commands>> making;
    std::map<Place, List, Before> lists;
    std::set<Place, Before> playing;
    std::map<std::tuple<uint8_t, uint8_t, uint8_t, uint8_t, uint32_t, uint32_t>, uint16_t> seen;
    State state;
    std::map<const void*, uint32_t> objects;
    uint32_t last_object = 0;
    std::vector<std::string> programs{std::string()};
    std::vector<Range> changed;
    struct Bytes { const uint8_t* at; uint32_t size; };
    std::map<uint32_t, Bytes> memory;   // by address; none overlap
    std::set<std::pair<const uint8_t*, uint32_t>> places;   // the same by where the bytes are, with their address

    void put(uint32_t address, Bytes b) {
        memory[address] = b;
        places.insert({b.at, address});
    }
    // What the addresses from `address` to `end` stood for gives way, but for what stands out at either side. Whether there was any.
    bool letGo(uint32_t address, uint64_t end) {
        auto it = memory.upper_bound(address);
        if (it != memory.begin())
            --it;
        bool any = false;
        while (it != memory.end() && it->first < end) {
            const uint32_t from = it->first;
            const Bytes old = it->second;
            const uint64_t to = uint64_t(from) + old.size;
            if (to <= address) {
                ++it;
                continue;
            }
            any = true;
            it = memory.erase(it);
            places.erase({old.at, from});
            if (from < address)
                put(from, {old.at, address - from});
            if (to > end)
                put(uint32_t(end), {old.at + (end - from), uint32_t(to - end)});
        }
        return any;
    }
};

using Guard = std::lock_guard<std::mutex>;

Recorder::Recorder() : kept_(std::make_shared<Kept>()) {}

void Recorder::set(Setting setting) {
    const Guard g(kept_->lock);
    kept_->at().open.emplace_back(std::move(setting));
}

void Recorder::draw(Draw draw) {
    const Guard g(kept_->lock);
    kept_->at().open.emplace_back(std::move(draw));
}

void Recorder::fill(const Fill& fill) {
    const Guard g(kept_->lock);
    kept_->at().closed.emplace_back(fill);
}

void Recorder::copy(const Copy& copy) {
    const Guard g(kept_->lock);
    kept_->at().closed.emplace_back(copy);
}

void Recorder::copy(const ByteCopy& copy) {
    const Guard g(kept_->lock);
    kept_->at().closed.emplace_back(copy);
}

void Recorder::close() {
    const Guard g(kept_->lock);
    kept_->at().close();
}

void Recorder::begin_list() {
    const Guard g(kept_->lock);
    kept_->making[std::this_thread::get_id()].emplace_back();
}

void Recorder::end_list(Place list) {
    const Guard g(kept_->lock);
    const auto it = kept_->making.find(std::this_thread::get_id());
    if (it == kept_->making.end())
        return;
    Kept::Commands made = std::move(it->second.back());
    it->second.pop_back();
    if (it->second.empty())
        kept_->making.erase(it);
    made.close();
    kept_->lists[list] = std::make_shared<const std::vector<Told>>(std::move(made.closed));
}

void Recorder::move_list(Place from, Place to) {
    const Guard g(kept_->lock);
    const auto it = kept_->lists.find(from);
    if (it == kept_->lists.end())
        return;
    const Kept::List list = it->second;
    kept_->lists.erase(it);
    kept_->lists[to] = list;
}

void Recorder::forget_list(Place list) {
    const Guard g(kept_->lock);
    kept_->lists.erase(list);
}

void Recorder::call(Place list) {
    const Guard g(kept_->lock);
    kept_->at().open.emplace_back(Call{list});
}

uint32_t Recorder::object(const void* object) {
    const Guard g(kept_->lock);
    uint32_t& number = kept_->objects[object];
    if (!number)
        number = ++kept_->last_object;
    return number;
}

void Recorder::forget_object(const void* object) {
    const Guard g(kept_->lock);
    kept_->objects.erase(object);
}

uint32_t Recorder::program(const std::string& name) {
    const Guard g(kept_->lock);
    std::vector<std::string>& p = kept_->programs;
    const size_t at = size_t(std::find(p.begin() + 1, p.end(), name) - p.begin());
    if (at == p.size())
        p.push_back(name);
    return uint32_t(at);
}

std::string Recorder::program_name(uint32_t program) const {
    const Guard g(kept_->lock);
    return program < kept_->programs.size() ? kept_->programs[program] : std::string();
}

void Recorder::changed(const void* bytes, uint32_t address, uint32_t size) {
    const uint64_t end = uint64_t(address) + size;
    if (!size || end > 0x100000000u)
        return;
    const Guard g(kept_->lock);
    kept_->changed.push_back({address, size});
    kept_->letGo(address, end);
    const uint8_t* const at = static_cast<const uint8_t*>(bytes);
    kept_->put(address, {at, size});
}

void Recorder::freed(const void* bytes, size_t size) {
    if (!size)
        return;
    const uint8_t* const from = static_cast<const uint8_t*>(bytes);
    const uint8_t* const to = from + size;
    const Guard g(kept_->lock);
    kept_->lists.erase(kept_->lists.lower_bound(Place(from)), kept_->lists.lower_bound(Place(to)));
    kept_->objects.erase(kept_->objects.lower_bound(from), kept_->objects.lower_bound(to));
    // The bytes of an address were told of whole, so none begin before the block they are in.
    auto& places = kept_->places;
    for (auto it = places.lower_bound({from, 0}); it != places.end() && it->first < to; it = places.erase(it)) {
        const auto m = kept_->memory.find(it->second);
        kept_->changed.push_back({m->first, m->second.size});
        kept_->memory.erase(m);
    }
}

void Recorder::freed(uint32_t address, uint32_t size) {
    const uint64_t end = uint64_t(address) + size;
    if (!size)
        return;
    const Guard g(kept_->lock);
    auto& lists = kept_->lists;   // those with an address come after those without
    lists.erase(lists.lower_bound(Place(std::max(address, 1u))), end > 0xFFFFFFFFu ? lists.end() : lists.lower_bound(Place(uint32_t(end))));
    if (kept_->letGo(address, end))
        kept_->changed.push_back({address, size});
}

std::vector<Recorder::Range> Recorder::take_changed() {
    const Guard g(kept_->lock);
    return std::exchange(kept_->changed, {});
}

const uint8_t* Recorder::bytes(uint32_t address, uint32_t* size) const {
    const Guard g(kept_->lock);
    auto it = kept_->memory.upper_bound(address);
    const bool found = it != kept_->memory.begin() && (--it, address - it->first < it->second.size);
    if (size)
        *size = found ? it->second.size - (address - it->first) : 0;
    return found ? it->second.at + (address - it->first) : nullptr;
}

void Recorder::forget_settings() {
    const Guard g(kept_->lock);
    kept_->state = State();
}

Frame Recorder::end_frame() {
    const Guard g(kept_->lock);
    Frame out;
    kept_->seen.clear();
    kept_->play(std::exchange(kept_->frame.closed, {}), out);
    return out;
}

}  // namespace record
}  // namespace albw_gfx
