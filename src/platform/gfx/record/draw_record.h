// What a game's drawing tells our renderer, in plain settings: what is set, what is drawn with it, and what each piece of a draw came from
// (docs/draw-record.md). No GPU word and no register's number is in it, and nothing here knows a game.
//
// Every setting stays until it is set again, from one draw, list and frame to the next, as on the 3DS's GPU. So each struct in "The settings"
// is what is always set together: whoever sets a part of the state says that part and nothing more (docs/draw-record.md, "Set in part").
#pragma once
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "../combiner/combiner.h"
#include "../lighting/lighting.h"
#include "../texture/texture.h"

namespace albw_gfx {
namespace record {

// ---- The settings ------------------------------------------------------------------------------------------------------------------------

enum class Compare : uint8_t { Never, Always, Equal, NotEqual, Less, LessOrEqual, Greater, GreaterOrEqual };

// What becomes of a pixel's color: mixed with what is there or combined with it bit by bit. With ShadowOutput on, neither: a shadow's depth is
// written, and this stays for when it is off again.
enum class Mixing : uint8_t { Logic, Blend };
struct ShadowOutput { bool on = false; };
enum class BlendOp : uint8_t { Add, Subtract, ReverseSubtract, Min, Max };
enum class Factor : uint8_t {
    Zero, One, Source, OneMinusSource, Target, OneMinusTarget, SourceAlpha, OneMinusSourceAlpha, TargetAlpha, OneMinusTargetAlpha,
    Constant, OneMinusConstant, ConstantAlpha, OneMinusConstantAlpha, SourceAlphaSaturated,
};
enum class LogicOp : uint8_t {
    Clear, And, AndReverse, Copy, Set, CopyInverted, Keep, Invert, Nand, Or, Nor, Xor, Equivalent, AndInverted, OrReverse, OrInverted,
};
struct BlendRule {
    BlendOp color = BlendOp::Add, alpha = BlendOp::Add;
    Factor source_color = Factor::One, target_color = Factor::Zero, source_alpha = Factor::One, target_alpha = Factor::Zero;
};
struct BlendColor { Rgba value; };
struct AlphaTest {
    bool on = false;
    Compare pass = Compare::Always;
};
struct AlphaReference { uint8_t value = 0; };

enum class StencilOp : uint8_t { Keep, Zero, Replace, Increment, Decrement, Invert, IncrementWrap, DecrementWrap };
struct StencilTest {
    bool on = false;
    Compare pass = Compare::Always;
};
struct StencilValues { uint8_t reference = 0, read_mask = 0xFF, write_mask = 0xFF; };
struct StencilOps { StencilOp fail = StencilOp::Keep, depth_fail = StencilOp::Keep, both_pass = StencilOp::Keep; };

// The depth test, and which of a pixel's parts are written.
struct DepthTest {
    bool on = false;
    Compare pass = Compare::Less;
    bool write_depth = false;
    bool write_color[4] = {true, true, true, true};   // red, green, blue, alpha
};
// Whether the target's buffers are read and written at all, whatever the tests above say.
struct ReadColor { bool on = true; };
struct WriteColor { bool on = true; };
struct ReadDepth { bool depth = true, stencil = true; };
struct WriteDepth { bool depth = true, stencil = true; };
// A pixel's depth, 0 near and 1 far: z / w * scale + offset, and all of that times w when `by_w` (so z * scale + w * offset).
struct DepthScale { float scale = -1; bool by_w = false; };
struct DepthOffset { float offset = 0; };
// How a shadow's edge fades as it is written (ShadowOutput), and how its depth is looked up in a shadow's texture.
struct ShadowFade { float scale = 0, offset = 0; };
struct ShadowLookup { float bias = 0; bool perspective = false; };

enum class Cull : uint8_t { None, CounterClockwise, Clockwise };   // which triangles are left out, as they are seen with y up

// Addresses, here and below, are where the 3DS's GPU finds something (0: nowhere). They are names, never read through: Recorder::bytes says which
// bytes of ours one stands for, and a screen's buffer has none.
//
// The buffers drawn in.
struct ColorBuffer { uint32_t address = 0; TexFormat format = TexFormat::RGBA8; };
struct DepthBuffer { uint32_t address = 0; uint8_t bits = 24; bool stencil = true; };
struct TargetSize { uint16_t width = 0, height = 0; };
struct Viewport { float x = 0, y = 0, width = 0, height = 0; };   // in pixels, from the target's bottom left corner
enum class ScissorMode : uint8_t { Off, Inside, Outside };          // which side of the rectangle is drawn
struct Scissor { ScissorMode mode = ScissorMode::Off; uint16_t left = 0, bottom = 0, right = 0, top = 0; };   // all four in it
// Whom the picture is for. A list played for both eyes gets its eye from here, not from the list.
struct View {
    enum Screen : uint8_t { Top, Bottom, Other } screen = Top;
    uint8_t eye = 0;     // 0 left (or the only one), 1 right
    uint8_t layer = 0;   // the game's number of the layer
    // The vertex shader's rows that hold where the camera is and how it sees. In-between pictures mix them with the same view's of the frame before.
    uint8_t moving_first = 0, moving_count = 0;
    bool jumped = false;   // the camera was moved at once: nothing is mixed
};

// The combiner (combiner.h has the numbers' meaning).
struct CombinerSources { uint8_t stage = 0; uint8_t color[3] = {kSrcPrevious, 0, 0}, alpha[3] = {kSrcPrevious, 0, 0}; };
struct CombinerMath {
    uint8_t stage = 0;
    uint8_t color_operand[3] = {}, alpha_operand[3] = {}, color_op = 0, alpha_op = 0, color_scale = 0, alpha_scale = 0;
};
struct CombinerConstant { uint8_t stage = 0; Rgba value; };
struct CombinerBuffer { uint8_t color_from = 0, alpha_from = 0; };   // bit n: stage n writes its color or alpha to the buffer
struct CombinerBufferColor { Rgba value; };

// The textures, by unit (0 to 2).
struct TextureUse { bool on[3] = {false, false, false}; bool third_takes_second_place = false; };   // unit 2 looks up at unit 1's coordinates
struct TextureImage {
    uint8_t unit = 0;
    uint32_t address[6] = {};   // as stored for the 3DS (texture.h), or a screen's buffer; one, or a cube's six faces: +x -x +y -y +z -z
};
struct TextureSize { uint8_t unit = 0; uint16_t width = 0, height = 0; };
struct TextureFormat { uint8_t unit = 0; TexFormat format = TexFormat::RGBA8; };
struct TextureSampling {
    enum Wrap : uint8_t { ClampToEdge, ClampToBorder, Repeat, MirroredRepeat };
    enum Mips : uint8_t { NoMips, NearestMip, LinearMip };
    enum Kind : uint8_t { Flat, Cube, Shadow, Projected, ShadowCube };   // unit 0 alone can be another than Flat
    uint8_t unit = 0;
    Kind kind = Flat;
    Wrap s = ClampToEdge, t = ClampToEdge;
    bool linear_up = false, linear_down = false;
    Mips mips = NoMips;
};
struct TextureLevels { uint8_t unit = 0; float bias = 0; uint8_t first = 0, last = 0; };
struct TextureLastLevel { uint8_t unit = 0, last = 0; };   // the last alone
struct TextureBorder { uint8_t unit = 0; Rgba color; };

// The lights (lighting.h's own terms).
struct LightingOn { bool on = false; };
struct Light { uint8_t light = 0; LightSource source; };                                     // all of it
struct LightColors { uint8_t light = 0; Color10 specular0, specular1, diffuse, ambient; };   // the colors alone
struct LightPosition { uint8_t light = 0; uint16_t position[3] = {0, 0, 0}; };               // where it is alone
struct LightSpot { uint8_t light = 0; int16_t spot[3] = {0, 0, 0}; };                        // which way it looks alone
struct LightAround { Color10 color; };
struct LightCount { uint8_t count = 1; };                          // 1 to 8; none at all is LightingOn
struct LightOrder { uint8_t light[8] = {0, 1, 2, 3, 4, 5, 6, 7}; };   // the first `count` of these
struct LightingRule { LightingConfig config; };                    // from enable_shadow to disable_lut_rb; the rest isn't looked at
struct LightingInputs { bool absolute[7] = {}; uint8_t input[7] = {}, scale[7] = {}; };   // the tables', by LutSlot
struct Step { int16_t value = 0, to_next = 0; };                   // a table's entry and what is added on the way to the next
struct LightTable { LutId table = LutId(0); std::shared_ptr<const std::vector<Step>> steps; };   // 256
// The same in two: a file's list has the steps, and which table they are for is said before it is called. They stay in the tables they were given to.
struct LightTableNext { LutId table = LutId(0); };
struct LightTableSteps { std::shared_ptr<const std::vector<Step>> steps; };

struct FogOn { bool on = false; };
struct FogDirection { bool far_first = false; };   // the table is looked up from the far end
struct FogColor { Rgba color; };                   // alpha not used
struct FogTable { std::shared_ptr<const std::vector<Step>> steps; };   // 128

// The shaders. The game's own program is named, never read: each has one of ours in its place.
struct Shader {
    uint32_t program = 0;     // Recorder::program's number; 0: none
    uint8_t vertex = 0;       // which of the program's shaders
    int8_t geometry = -1;     // -1: none
};
// Values the shaders read: rows of four numbers, numbered as the shader's own source numbers them. They are inputs of the shader like a
// vertex's, and the numbers can't be names: a layout's vertices say by number in which rows their pane's matrix is.
enum class Stage : uint8_t { Vertex, Geometry };
struct Row { float v[4] = {0, 0, 0, 0}; };
struct Rows { Stage stage = Stage::Vertex; uint8_t first = 0; std::vector<Row> rows; };   // as the game gave them: 32-bit floats
struct Switches { Stage stage = Stage::Vertex; uint16_t on = 0; };                        // bit n: switch n
struct Loop { Stage stage = Stage::Vertex; uint8_t number = 0; uint8_t times = 0, start = 0, step = 0; };   // run times + 1 times

// The vertices: what each of the shader's inputs is read from.
struct Input {
    enum From : uint8_t { Nothing, Array, Same } from = Nothing;   // Same: its InputValue for every vertex
    enum Type : uint8_t { Int8, UInt8, Int16, Float } type = Float;
    uint8_t count = 0;                // numbers in it, 1 to 4; the others are 0, 0 and 1
    uint32_t address = 0;             // the first vertex's
    uint32_t stride = 0;
};
struct Inputs { std::vector<Input> input; };                 // all of them, in the shader's order; those past the end are Nothing
struct InputValue { uint8_t input = 0; Row value; };         // read when the input is Same
struct FirstVertex { uint32_t number = 0; };                 // added to every vertex's number
enum class Shape : uint8_t { Triangles, Strip, Fan, ForGeometry };   // ForGeometry: as the geometry shader takes them; triangles with none

// ---- What a draw came from ---------------------------------------------------------------------------------------------------------------

struct Source {
    enum Kind : uint8_t { Unknown, Model, ModelShadow, Pane, Text, Particle, Primitive, Cover, Filter } kind = Unknown;
    uint32_t object = 0;   // Recorder::object's number for the instance, pane, text box or emitter: the same in every frame, and never given again
    uint32_t part = 0;     // the mesh, the letter's place in the text, or the particle's own number
};
// Whose the draws are that don't say it themselves: a model file's list draws for every instance of the model. Its fields are Piece's.
struct Whose {
    Source source;
    uint8_t moving_first = 0, moving_count = 0;
    bool jumped = false;
};

using Setting = std::variant<Mixing, ShadowOutput, BlendRule, BlendColor, LogicOp, AlphaTest, AlphaReference, StencilTest, StencilValues,
                             StencilOps, DepthTest, ReadColor, WriteColor, ReadDepth, WriteDepth, DepthScale, DepthOffset, ShadowFade,
                             ShadowLookup, Cull, ColorBuffer, DepthBuffer, TargetSize, Viewport, Scissor, View, CombinerSources, CombinerMath,
                             CombinerConstant, CombinerBuffer, CombinerBufferColor, TextureUse, TextureImage, TextureSize, TextureFormat,
                             TextureSampling, TextureLevels, TextureBorder, LightingOn, Light, LightColors, LightAround, LightCount, LightOrder,
                             LightingRule, LightingInputs, LightTable, LightTableNext,
                             LightTableSteps, FogOn, FogDirection, FogColor, FogTable, Shader, Rows, Switches, Loop,
                             Inputs, InputValue, FirstVertex, Shape, LightPosition, LightSpot, Whose, TextureLastLevel>;

// Some of a draw's vertices and where they came from. A draw has several when a game gathers things and draws them at once, as layouts do.
struct Piece {
    Source source;
    uint32_t first = 0, count = 0;            // of the draw's vertices, in the order they are drawn
    // The shader's rows that hold where it is (its matrices), which may be other rows in the next frame. In-between pictures mix these with
    // the same piece's of the frame before.
    uint8_t moving_first = 0, moving_count = 0;
    bool jumped = false;   // put somewhere else at once: not mixed
    uint16_t repeat = 0;   // filled in by end_frame: how many pieces of the same source this view had before it in this frame
};

struct Draw {
    enum Index : uint8_t { InOrder, Bytes, Halves } index = InOrder;
    uint32_t indices = 0;   // their address
    uint32_t count = 0;
    std::vector<Piece> pieces;
};

// ---- What the renderer gets --------------------------------------------------------------------------------------------------------------

// Every setting as it stands. `known` has a bit for each part that was ever set (kLight: what of a light no other part is): what a new GPU would
// hold isn't guessed.
struct State {
    enum Part : uint8_t {
        kMixing, kShadowOutput, kBlendRule, kBlendColor, kLogicOp, kAlphaTest, kAlphaReference, kStencilTest, kStencilValues, kStencilOps,
        kDepthTest, kReadColor, kWriteColor, kReadDepth, kWriteDepth, kDepthScale, kDepthOffset, kShadowFade, kShadowLookup, kCull, kColorBuffer,
        kDepthBuffer, kTargetSize, kViewport, kScissor, kView, kCombinerSources, kCombinerMath = kCombinerSources + 6,
        kCombinerConstant = kCombinerMath + 6, kCombinerBuffer = kCombinerConstant + 6, kCombinerBufferColor, kTextureUse, kTextureImage,
        kTextureSize = kTextureImage + 3, kTextureFormat = kTextureSize + 3, kTextureSampling = kTextureFormat + 3,
        kTextureLevels = kTextureSampling + 3, kTextureBorder = kTextureLevels + 3, kLightingOn = kTextureBorder + 3, kLight,
        kLightColors = kLight + 8, kLightAround = kLightColors + 8, kLightCount, kLightOrder, kLightingRule, kLightingInputs, kLightTable,
        kLightTableNext = kLightTable + 24, kFogOn, kFogDirection, kFogColor, kFogTable, kShader, kSwitches, kLoop = kSwitches + 2, kInput = kLoop + 8,
        kInputValue = kInput + 12, kFirstVertex = kInputValue + 12, kShape, kLightPosition, kLightSpot = kLightPosition + 8, kWhose = kLightSpot + 8, kTextureLastLevel,
        kParts = kTextureLastLevel + 3,
    };
    std::bitset<kParts> known;
    std::bitset<96> known_rows[2];   // by Stage

    Mixing mixing = Mixing::Blend;
    ShadowOutput shadow_output;
    BlendRule blend;
    BlendColor blend_color;
    LogicOp logic = LogicOp::Copy;
    AlphaTest alpha;
    AlphaReference alpha_reference;
    StencilTest stencil;
    StencilValues stencil_values;
    StencilOps stencil_ops;
    DepthTest depth;
    ReadColor read_color;
    WriteColor write_color;
    ReadDepth read_depth;
    WriteDepth write_depth;
    DepthScale depth_scale;
    DepthOffset depth_offset;
    ShadowFade shadow_fade;
    ShadowLookup shadow_lookup;
    Cull cull = Cull::None;
    ColorBuffer color_buffer;
    DepthBuffer depth_buffer;
    TargetSize target_size;
    Viewport viewport;
    Scissor scissor;
    View view;
    CombinerConfig combiner;
    TextureUse texture_use;
    TextureImage image[3];
    TextureSize size[3];
    TextureFormat format[3];
    TextureSampling sampling[3];
    TextureLevels levels[3];
    TextureBorder border[3];
    bool lighting_on = false;
    LightingConfig lighting;
    std::shared_ptr<const std::vector<Step>> light_table[24], fog_table;
    LightTableNext light_table_next;
    FogOn fog;
    FogDirection fog_direction;
    FogColor fog_color;
    Shader shader;
    Row rows[2][96];        // by Stage
    uint16_t switches[2] = {0, 0};
    Loop loops[2][4];
    Input input[12];
    Row input_value[12];
    FirstVertex first_vertex;
    Shape shape = Shape::Triangles;
    Whose whose;
};

// What a list is called by: its bytes, or the address the game has for it when that is all there is.
struct Place {
    Place(const void* bytes) : bytes(bytes) {}
    Place(uint32_t address) : address(address) {}
    const void* bytes = nullptr;
    uint32_t address = 0;
};

// A screen's buffer filled, a picture copied, or plain bytes. They take their turn among the draws and change no setting.
struct Fill {
    uint32_t address = 0;
    uint32_t width = 0, height = 0;
    bool depth_stencil = false;   // else a color buffer
    TexFormat format = TexFormat::RGBA8;
    uint8_t depth_bits = 24;
    Rgba value;
    float depth = 1;
    uint8_t stencil = 0;
};
// A picture put in another, whose first pixels in memory are the first of the other: what is over of the larger one stays as it was, or is left out.
struct Copy {
    uint32_t from = 0, to = 0;
    uint16_t from_width = 0, from_height = 0, to_width = 0, to_height = 0;
    TexFormat from_format = TexFormat::RGBA8, to_format = TexFormat::RGBA8;
    bool flip = false;
    bool half_width = false, half_height = false;   // each pixel the middle of two, or of four
};
// `size` bytes as they are, into a buffer or out of one: read `from_line` at a time with `from_gap` left out after each, and written the same way.
// Lines of `size` with no gap: in one piece. They are pixels in the format of whichever of the two is a screen's buffer.
struct ByteCopy {
    uint32_t from = 0, to = 0;
    uint32_t size = 0, from_line = 0, from_gap = 0, to_line = 0, to_gap = 0;
};

struct Drawn {
    State state;
    Draw draw;
};
using Event = std::variant<Drawn, Fill, Copy, ByteCopy>;

struct Frame {
    std::vector<Event> events;           // as the GPU would do them
    uint32_t lists_not_told = 0;         // calls of a list no one told about: something of the picture is missing
};

// ---- Telling it --------------------------------------------------------------------------------------------------------------------------

// What a game tells, from any of its threads as long as one runs at a time.
//
// Settings, draws and calls are commands: they wait until close() is told, as the GPU gets them only when the game closes them into a piece.
// A fill or a copy isn't a command and doesn't wait, so one told with commands still open comes before them.
class Listener {
public:
    virtual void set(Setting setting) = 0;
    virtual void draw(Draw draw) = 0;
    virtual void fill(const Fill& fill) = 0;
    virtual void copy(const Copy& copy) = 0;
    virtual void copy(const ByteCopy& copy) = 0;
    virtual void close() = 0;

    // A list made once and called later. What this thread tells from begin_list on goes in the list, not in the frame, until end_list says where
    // the game keeps it: its bytes or its 3DS address, whichever it calls it by. Lists may be made inside one another. A list told again at
    // the same place replaces the old one, which is also how a change to one is told.
    virtual void begin_list() = 0;
    virtual void end_list(Place list) = 0;
    // The list moved to another place, or let go.
    virtual void move_list(Place from, Place to) = 0;
    virtual void forget_list(Place list) = 0;
    // The list's draws and settings are done here; what it sets stays set after it. It is looked up when the frame ends, as the GPU reads a list
    // when it gets to it: one made anew in between is the one that counts.
    virtual void call(Place list) = 0;

    // A number for something that is drawn, the same until forget_object. One made later at the same address gets another.
    virtual uint32_t object(const void* object) = 0;
    virtual void forget_object(const void* object) = 0;
    // A number for a shader program, by its name.
    virtual uint32_t program(const std::string& name) = 0;

    // `size` bytes of ours that the GPU finds at `address` from now on: told where the game flushes its cache or copies them to the GPU's memory.
    // What was made from the bytes there before (vertices, a texture) is made again.
    virtual void changed(const void* bytes, uint32_t address, uint32_t size) = 0;
    // `size` bytes that are given back or handed out anew: what was told of them is forgotten, by where they are in our memory (lists, objects,
    // the bytes an address stands for) or by their 3DS address (lists, and the address itself).
    virtual void freed(const void* bytes, size_t size) = 0;
    virtual void freed(uint32_t address, uint32_t size) = 0;

protected:
    ~Listener() = default;
};

// Keeps what is told, in order, and makes it into a Frame when the frame ends.
class Recorder final : public Listener {
public:
    Recorder();
    void set(Setting setting) override;
    void draw(Draw draw) override;
    void fill(const Fill& fill) override;
    void copy(const Copy& copy) override;
    void copy(const ByteCopy& copy) override;
    void close() override;
    void begin_list() override;
    void end_list(Place list) override;
    void move_list(Place from, Place to) override;
    void forget_list(Place list) override;
    void call(Place list) override;
    uint32_t object(const void* object) override;
    void forget_object(const void* object) override;
    uint32_t program(const std::string& name) override;
    void changed(const void* bytes, uint32_t address, uint32_t size) override;
    void freed(const void* bytes, size_t size) override;
    void freed(uint32_t address, uint32_t size) override;

    std::string program_name(uint32_t program) const;
    // What was told of with changed() since the last time this was asked, and what was freed of it.
    struct Range { uint32_t address = 0, size = 0; };
    std::vector<Range> take_changed();
    // The bytes at an address, and how many follow it; null and 0 for a place no one told about.
    const uint8_t* bytes(uint32_t address, uint32_t* size = nullptr) const;

    // Every setting as if no one had told it yet, as with a new GPU. The lists, objects, programs and bytes stay.
    void forget_settings();

    // Everything closed since the last one, the calls followed. What is still open and the settings go on into the next frame. The bytes that
    // Input, TextureImage, Draw and ByteCopy name are read after this and before the game goes on.
    Frame end_frame();

private:
    struct Call { Place list; };
    using Told = std::variant<Setting, Draw, Fill, Copy, ByteCopy, Call>;
    struct Kept;
    std::shared_ptr<Kept> kept_;
};

// Whom the game's code tells, or no one. Game code knows a Listener alone, so what runs it without a renderer needs no Recorder.
inline Listener* told = nullptr;
template <typename T>
void tell(const T& setting) {
    if (told)
        told->set(setting);
}
// The same for a list being made, one called or copied in, and bytes the GPU can read.
inline void tell_list_begins() {
    if (told)
        told->begin_list();
}
inline void tell_list_ends(Place list) {
    if (told)
        told->end_list(list);
}
// A list whose words aren't all told: what was is let go, and any list there was at its place, so that a call of it counts in lists_not_told.
inline void tell_list_dropped(Place list) {
    if (!told)
        return;
    told->end_list(list);
    told->forget_list(list);
}
inline void tell_list_moved(Place from, Place to) {
    if (told)
        told->move_list(from, to);
}
inline void tell_call(Place list) {
    if (told)
        told->call(list);
}
inline void tell_changed(const void* bytes, uint32_t address, uint32_t size) {
    if (told)
        told->changed(bytes, address, size);
}
inline void tell_freed(const void* bytes, size_t size) {
    if (told)
        told->freed(bytes, size);
}
inline void tell_freed(uint32_t address, uint32_t size) {
    if (told)
        told->freed(address, size);
}

}  // namespace record
}  // namespace albw_gfx
