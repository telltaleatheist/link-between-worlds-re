#include "file_lists.h"

#include "../../assets/bch_lists.h"
#include "draw_record.h"

namespace albw_gfx {
namespace record {

class FileLists {
public:
    struct Table {
        uint32_t at;
        const char* not_known;
        std::shared_ptr<const std::vector<Step>> steps;
    };
    albw_assets::BchLists lists;
    std::vector<Table> tables;   // the lighting tables, shared with every telling
};

namespace {

using namespace albw_assets;

Rgba color(uint32_t w) { return {uint8_t(w), uint8_t(w >> 8), uint8_t(w >> 16), uint8_t(w >> 24)}; }

void tell_rows(const std::vector<NumberedRow>& rows) {
    for (const NumberedRow& r : rows)
        tell(Rows{Stage::Vertex, r.number, {Row{{r.v[0], r.v[1], r.v[2], r.v[3]}}}});
}

void tell_list(const SurfaceList& l, const FilePlaces&) {
    const SurfaceSettings& m = l.settings;
    tell_rows(l.rows);
    tell(Cull(m.cull));
    for (uint8_t i = 0; i < 6; ++i) {
        const TevStage& t = m.combiner.stage[i];
        tell(CombinerSources{i, {t.color_source[0], t.color_source[1], t.color_source[2]}, {t.alpha_source[0], t.alpha_source[1], t.alpha_source[2]}});
        tell(CombinerMath{i, {t.color_operand[0], t.color_operand[1], t.color_operand[2]}, {t.alpha_operand[0], t.alpha_operand[1], t.alpha_operand[2]},
                          t.color_op, t.alpha_op, t.color_scale, t.alpha_scale});
        tell(CombinerConstant{i, t.constant});
    }
    tell(CombinerBuffer{m.combiner.buffer_update_color, m.combiner.buffer_update_alpha});
    tell(CombinerBufferColor{m.combiner.buffer_color});
    tell(ShadowOutput{false});
    tell(m.blend_enable ? Mixing::Blend : Mixing::Logic);
    tell(BlendRule{BlendOp(m.blend_equation_rgb), BlendOp(m.blend_equation_alpha), Factor(m.blend_src_rgb), Factor(m.blend_dst_rgb),
                   Factor(m.blend_src_alpha), Factor(m.blend_dst_alpha)});
    if (l.has_logic_op)
        tell(LogicOp(m.logic_op));
    if (l.has_blend_color)
        tell(BlendColor{color(m.blend_color)});
    tell(AlphaTest{m.alpha_test, Compare(m.alpha_func)});
    tell(AlphaReference{m.alpha_ref});
    tell(StencilTest{m.stencil_test, Compare(m.stencil_func)});
    tell(StencilValues{m.stencil_ref, m.stencil_mask, m.stencil_write_mask});
    tell(StencilOps{StencilOp(m.stencil_fail), StencilOp(m.stencil_zfail), StencilOp(m.stencil_zpass)});
    const uint8_t written = m.color_write_mask;
    tell(DepthTest{m.depth_test, Compare(m.depth_func), m.depth_write, {(written & 1) != 0, (written & 2) != 0, (written & 4) != 0, (written & 8) != 0}});
    tell(ReadColor{m.framebuffer_access[0] != 0});
    tell(WriteColor{m.framebuffer_access[1] != 0});
    tell(ReadDepth{(m.framebuffer_access[2] & 2) != 0, (m.framebuffer_access[2] & 1) != 0});
    tell(WriteDepth{(m.framebuffer_access[3] & 2) != 0, (m.framebuffer_access[3] & 1) != 0});
}

void tell_list(const TexturesList& l, const FilePlaces&) {
    tell(TextureUse{{l.on[0], l.on[1], l.on[2]}, l.second_place_for_third});
    for (uint8_t i = 0; i < l.units.size(); ++i) {
        const TexturesList::Unit& u = l.units[i];
        tell(TextureBorder{i, {}});
        tell(TextureSize{i, 0, 0});
        tell(TextureFormat{i, u.format});
        tell(TextureSampling{i, TextureSampling::Kind(u.kind), TextureSampling::Wrap(u.s), TextureSampling::Wrap(u.t), false, false, TextureSampling::NearestMip});
        tell(TextureLevels{i});
        tell(TextureImage{i, {}});
    }
}

uint32_t address(const InData& d, const FilePlaces& places) { return (d.ext ? places.data_ext : places.data) + d.offset; }

void tell_list(const TextureList& l, const FilePlaces& places) {
    tell(TextureSize{l.unit, l.width, l.height});
    tell(TextureLastLevel{l.unit, l.last_level});
    tell(TextureImage{l.unit, {address(l.image, places)}});
    tell(TextureFormat{l.unit, l.format});
}

void tell_list(const InputsList& l, const FilePlaces& places) {
    tell_rows(l.inputs.rows);
    Inputs inputs;
    inputs.input.resize(12);
    for (const Attribute& a : l.inputs.attributes) {
        Input& in = inputs.input[a.semantic];
        if (a.fixed)
            in.from = Input::Same;
        else if (a.in_buffer)
            in = {Input::Array, Input::Type(a.type), a.components, address(l.vertices, places) + a.offset, l.inputs.buffers[0].stride};
    }
    tell(inputs);
    for (const NumberedRow& f : l.inputs.fixed)
        tell(InputValue{l.inputs.attributes[f.number].semantic, Row{{f.v[0], f.v[1], f.v[2], f.v[3]}}});
}

void tell_list(const InputsEndList& l, const FilePlaces&) {
    Inputs inputs;
    inputs.input.resize(12);
    for (const uint8_t semantic : l.still_fixed)
        inputs.input[semantic].from = Input::Same;
    tell(inputs);
    for (const NumberedRow& f : l.values)
        tell(InputValue{f.number, Row{{f.v[0], f.v[1], f.v[2], f.v[3]}}});
}

void tell_list(const IndicesList& l, const FilePlaces& places) {
    tell(Switches{Stage::Vertex, l.draw.switches});
    Piece all;   // whose mesh it is, no list says
    all.count = l.draw.count;
    if (told)
        told->draw({l.draw.halves ? Draw::Halves : Draw::Bytes, address(l.indices, places), l.draw.count, {all}});
}

void tell_list(const FileLists::Table& t, const FilePlaces&) { tell(LightTableSteps{t.steps}); }

template <typename F>
void each(const FileLists& l, F f) {
    const auto all = [&](const auto& lists) {
        for (const auto& list : lists)
            f(list);
    };
    all(l.lists.surfaces);
    all(l.lists.textures);
    all(l.lists.inputs);
    all(l.lists.ends);
    all(l.lists.indices);
    all(l.tables);
    all(l.lists.units);
}

}  // namespace

std::shared_ptr<const FileLists> read_file_lists(const uint8_t* file, size_t size) {
    auto l = std::make_shared<FileLists>();
    if (!bch_read_lists(file, size, &l->lists))
        return nullptr;
    for (const LightTableList& t : l->lists.light_tables) {
        auto steps = std::make_shared<std::vector<Step>>();
        for (const LightTableList::Step& s : t.steps)
            steps->push_back({s.value, s.to_next});
        l->tables.push_back({t.at, t.not_known, std::move(steps)});
    }
    l->lists.light_tables = {};
    return l;
}

void tell_file_lists(const FileLists& lists, const FilePlaces& places) {
    if (!told)
        return;
    each(lists, [&](const auto& l) {
        const Place place(places.lists + l.at);
        if (l.not_known) {
            told->forget_list(place);
            return;
        }
        tell_list_begins();
        tell_list(l, places);
        tell_list_ends(place);
    });
}

std::vector<std::pair<uint32_t, const char*>> places_of(const FileLists& lists) {
    std::vector<std::pair<uint32_t, const char*>> out;
    each(lists, [&](const auto& l) { out.push_back({l.at, l.not_known}); });
    return out;
}

}  // namespace record
}  // namespace albw_gfx
