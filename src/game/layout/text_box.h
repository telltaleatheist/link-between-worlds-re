// The layout's text boxes as the layout build makes them from their txt1 blocks (docs/text.md): NintendoWare's TextBox
// (0x104 bytes) and the game's own (0x14C bytes), with the game's tag processor for the message files' tags. A text is
// laid out once, when it is set: its characters are placed into the box's display buffer by the font's widths and the
// GPU commands for them built; a new text means a new layout. The binary has no type names; the classes follow
// NintendoWare's layout library, whose shapes these match.
#ifndef ALBW_GAME_LAYOUT_TEXT_BOX_H
#define ALBW_GAME_LAYOUT_TEXT_BOX_H

#include <cstdint>
#include <vector>

#include "game/graphics/text_writer.h"
#include "game/layout/pane.h"
#include "game/sead/disposer.h"

namespace albw {
struct FoundMessage;
struct FontDrawerBase;
class MsgMgr;
}

namespace nw {
namespace lyt {

// A text box (0x104 bytes; 0x00405AE0, vtable 0x006F014C).
class TextBox : public Pane {
public:
    static constexpr uint32_t k3dsSize = 0x104;

    // 0x00405AE0: the pane, then its text's colors, font, size, spacing, alignment, shadow and material from `block`
    // (or the part property's `override`), and its text: the searcher's when the build has one and it finds one, else
    // the block's own. `noCommands` is +0xF4 bit 7: the box keeps no GPU command list of its own.
    TextBox(ResPtr block, ResPtr override, const BuildArgSet& args, bool noCommands);

    uint32_t typeInfo3ds() const override { return 0x00714C9C; }   // 0x00569560
    uint32_t vtable3ds() const override { return 0x006F014C; }

    // Slot +0x54 (0x00403FE4): room for a text of `length` characters (and its 0): the text buffer, the display buffer
    // and, unless +0xF4 bit 7, the command list, from the font allocator; nothing when there is room already.
    void allocStringBuffer(uint16_t length);
    // Slot +0x58 (0x00405790): the buffers given back.
    void freeStringBuffer();
    // Slot +0x60 (0x00405A44): `length` characters of `text`
    // put at `pos`, cut to the room; how many. Nothing without a font or a buffer. `textEnd` is ours: the end of the
    // memory `text` is in (FIX (A)).
    virtual uint16_t setString(const uint16_t* text, uint16_t pos, uint16_t length, const uint16_t* textEnd);
    // Slot +0x5C (0x00405998): as much of `text`, up to its 0, as setString puts at `pos`. `textEnd` is ours, as there.
    virtual uint16_t setText(const uint16_t* text, uint16_t pos, const uint16_t* textEnd);
    // 0x00569310: the rectangle its text takes, y up from its bottom to its top; all 0 without a font.
    nw::font::Rect textRect() const;
    // Slot +0x64 (0x00405810): the text laid out into the display buffer and its commands built by `drawer`.
    void updateCommands(albw::FontDrawerBase* drawer);
    // Slot +0x68 (0x00405684): `writer` set up for this box's font, size, spacing, width limit, alignment, tag
    // processor, colors and italic ratio.
    virtual void setupWriter(nw::font::TextWriter* writer);

    void calculateMtx(MatrixContext& context, bool force) override;   // 0x00405618 (entered at the nop before it)
    bool accept(DrawVisitor& visitor) override;   // 0x0040566C
    uint8_t getMaterialNum() const override { return material ? 1 : 0; }   // 0x00569300
    Material* getMaterial(uint32_t i) const override { return i == 0 ? material : nullptr; }   // 0x00569254
    // 0x00569264: where a text goes in an `area` by its position, from the left and the top; `roundUp`: a middle
    // rounded up.
    void placeInBox(float out[2], const float area[2], bool roundUp) const;
    // 0x005694A0: the pane's matrix moved to where the text goes, y down.
    void textMatrix(float out[12]) const;

    // 0x00405910: every field cleared.
    void initMembers();
    // The draw flags 0x00405684 gives the writer: the line alignment from +0xF4 (else from the text position), the
    // text position's horizontal and vertical parts.
    uint32_t drawFlags() const;

    uint16_t* text = nullptr;               // +0xA4: the text buffer (bufferLength characters)
    ResPtr textId;                          // +0xA8: the block's text ID, when it has one
    uint32_t colors[2] = {};                // +0xAC: top and bottom
    const nw::font::Font* font = nullptr;   // +0xB4
    float fontSize[2] = {};                 // +0xB8
    float lineSpace = 0.0f;                 // +0xC0
    float charSpace = 0.0f;                 // +0xC4
    nw::font::TagProcessor* tagProcessor = nullptr;   // +0xC8: null for the default
    uint16_t bufferLength = 0;              // +0xCC: with the 0
    uint16_t textLength = 0;                // +0xCE
    uint8_t textPosition = 0;               // +0xD0: horizontal in bits 0-1, vertical in bits 2-3
    float italicRatio = 0.0f;               // +0xD4
    float shadowOffset[2] = {};             // +0xD8
    float shadowScale[2] = {};              // +0xE0
    uint32_t shadowColors[2] = {};          // +0xE8: bytes, 0x000000FF after 0x00405910
    float shadowItalic = 0.0f;              // +0xF0
    uint8_t bits = 0;                       // +0xF4: line alignment (0-1: none, left, center, right), the text
                                            // changed (2), a shadow (3), its two flags (4, 5), the width limit (6),
                                            // no command list (7)
    Material* material = nullptr;           // +0xF8: null when there was no room
    nw::font::DispStringBuffer* dispBuffer = nullptr;   // +0xFC
    uint32_t* commands = nullptr;           // +0x100: unwritten until 0x00403FE4 runs
    uint32_t commandBytes = 0;              // ours: the command list's size
    bool commandsSet = false;               // ours: +0x100 written (it is not cleared by 0x00405910)
};

class GameTextBox;

// What a game tag processor's owner (+0x14) is to the tags: an object that shows a text line by line (its class is not
// ported; only the fields the tags and the newline read are here). In a layout's text boxes there is none.
struct TagOwner {
    // 0x00178D58: a line more shown; once there are as many as the most, +0x2B set and +0x22 moved back to the last
    // newline of the text before it (from +0x22 down to 1).
    void newLine();
    // 0x0017A4F8 (group 1's tag 8): with no ID yet and +0x3D at +0x3C or more, the ID `id`; +0x3D one more.
    void tag8(uint16_t id);

    const uint16_t* text = nullptr;   // +0x08
    uint16_t place = 0;               // +0x22
    uint8_t m2B = 0;                  // +0x2B
    int8_t m2C = 0;                   // +0x2C: when set, the box's pen starts the processor's +0x30 lower
    uint16_t lines = 0;               // +0x32
    uint16_t maxLines = 0;            // +0x34
    uint16_t id = 0;                  // +0x3A
    uint8_t idAfter = 0;              // +0x3C
    uint8_t idCount = 0;              // +0x3D
};

// The game's tag processor (0x38 bytes; 0x002CB6D8, vtable 0x006DC714, a disposer at +4): newline and tab as the
// default's, and the message files' tags (0x0E with a group, a type and parameters, 0x0F to end one): a color from the
// message project's table, a size change and a pen move (docs/text.md, "Tags").
class GameTagProcessor : public nw::font::TagProcessor {
public:
    // 0x002CB6D8; `address3ds` is the object's own.
    GameTagProcessor(GameTextBox* box_, TagOwner* owner_, uint32_t address3ds);

    // Slot +0x0C (0x002CB3B0).
    nw::font::Operation process(uint16_t code, nw::font::PrintContext* context) override;
    // Slot +0x10 (0x002CB4D8).
    nw::font::Operation calcRect(nw::font::Rect* rect, uint16_t code, nw::font::PrintContext* context) override;
    // 0x002CB1A4: the tag at `tag` (its 0x0E) applied to the writer.
    void processTag(nw::font::PrintContext* context, const uint16_t* tag);

    sead::IDisposer disposer;               // +0x04
    TagOwner* owner = nullptr;              // +0x14: null in a layout's boxes
    uint32_t savedColor = 0xFF000000;       // +0x18: the writer's color before the first tag changed it
    uint8_t colorSaved = 0;                 // +0x1C
    uint8_t scaleSaved = 0;                 // +0x1D
    uint8_t colorTags = 1;                  // +0x1E: group 1's color tags taken
    uint8_t sizeTags = 1;                   // +0x1F: size tags taken
    uint8_t altColor = 0;                   // +0x20: group 1's tag 0xC gives color 11 rather than 9
    float savedScale[2] = {1.0f, 1.0f};     // +0x24
    GameTextBox* box = nullptr;             // +0x2C
    float penDrop = 0.0f;                   // +0x30: added to the pen's start when the owner's +0x2C is set
    uint8_t m34 = 0;                        // +0x34: cleared by the game box; set by its user data "AutoScale"
};

// The game's text box (0x14C bytes; 0x0012F4D4, vtable 0x006C6380): the text box, the pen's start, the font size kept,
// and its tag processor; its text laid out once as it is built, into the second drawer of the singleton at 0x0070B800.
class GameTextBox : public TextBox {
public:
    static constexpr uint32_t k3dsSize = 0x14C;

    // 0x0012F4D4; `address3ds` is the box's own.
    GameTextBox(ResPtr block, ResPtr override, const BuildArgSet& args, uint32_t address3ds);

    uint32_t typeInfo3ds() const override { return 0x0070B880; }   // 0x0051E5AC
    uint32_t vtable3ds() const override { return 0x006C6380; }
    // Slot +0x68 (0x0012F0A0): the text box's set-up, the pen at +0x104 and +0x108 (plus the tag processor's +0x30
    // when its owner's byte +0x2C is set, 0x00545248).
    void setupWriter(nw::font::TextWriter* writer) override;
    // Slot +0x60 (0x0012F464): with "AutoScale", its font narrowed first to fit the text given; and the text laid out anew
    // at the next draw.
    uint16_t setString(const uint16_t* text, uint16_t pos, uint16_t length, const uint16_t* textEnd) override;
    // Slot +0x5C (0x0012F388): the same with setText.
    uint16_t setText(const uint16_t* text, uint16_t pos, const uint16_t* textEnd) override;
    // 0x0012F1DC: the box's user data gone through for "RubyMode", "RubyColor" and "AutoScale"; the first two do nothing,
    // the third sets +0x148.
    void readUserData();

    // 0x0012F0E0, through 0x0012F08C: when `found` is wider than the box, the font narrowed to fit it, to four fifths of
    // the width it was made with at the least, in hundredths; else back to that width. Nothing without "AutoScale".
    void narrowToFit(const albw::FoundMessage& found);

    float penStart[2] = {};                 // +0x104
    float keptFontSize[2] = {};             // +0x10C
    GameTagProcessor tags;                  // +0x114
    // Ours, for the tests: the list the build wrote into (its 3DS address and its commands), given back after; the
    // list made after it in the same place holds them on the 3DS.
    uint32_t builtCommandsAt3ds = 0;
    std::vector<uint32_t> builtCommands;
    uint32_t builtOrder = 0;   // which list given back this was, counting from the program's start
};

// 0x00582388: the message project's color `index` (its bytes red, green, blue, alpha), 0x000000FF read as a word when
// there is no project or no such color.
uint32_t projectColor(const albw::MsgMgr* mgr, int32_t index);

// 0x0070B878: a byte the game's boxes take as +0xF4 bit 7 and that keeps them from laying their text out as they are
// built; 0 unless something sets it (nothing ported does).
extern uint8_t gTextBoxesDeferred;

}  // namespace lyt
}  // namespace nw

#endif
