#include "game/layout/text_box.h"

#include <cstring>
#include <new>

#include "crt/arm_float.h"
#include "game/common/mem_copy.h"
#include "game/common/not_ported.h"
#include "game/common/object_0070b800.h"
#include "game/graphics/font_drawer.h"
#include "game/graphics/font_holder.h"
#include "game/graphics/font_rect_drawer.h"
#include "game/layout/layout.h"
#include "game/layout/material.h"
#include "game/message/msg_mgr.h"
#include "game/sead/heap.h"

namespace nw {
namespace lyt {

uint8_t gTextBoxesDeferred = 0;

namespace {

// The halfword count `res`'s halfword at `off` gives (its bytes over two, less the 0 when there are any).
uint32_t lengthAt(ResPtr res, int64_t off, uint32_t reader) {
    uint32_t n = res.u16(off, reader) >> 1;
    if (n)
        n -= 1;
    return n;
}

// A color as the layout file has it (four bytes: red, green, blue, alpha).
uint32_t colorAt(ResPtr res, int64_t off, uint32_t reader) { return res.u32(off, reader); }

}  // namespace

// 0x00582388
uint32_t projectColor(const albw::MsgMgr* mgr, int32_t index) {
    if (index < 0)
        return 0xFF000000;
    if (!mgr)   // FIX (A): the original reads the manager's +0x18 through null
        albw::originalFaults(0x00582390, "a message color with no message manager at 0x0070D7D0");
    const albw::MsgProject* p = mgr->project;
    if (!p || !(p->colorCount > index))
        return 0xFF000000;
    const uint32_t c = p->colors[index];   // 0xRRGGBBAA
    return c << 24 | (c & 0xFF00) << 8 | (c >> 8 & 0xFF00) | c >> 24;
}

// 0x00405910
void TextBox::initMembers() {
    text = nullptr;
    textId = ResPtr();
    bufferLength = 0;
    textLength = 0;
    font = nullptr;
    fontSize[0] = fontSize[1] = 0.0f;
    textPosition = 0;
    lineSpace = 0.0f;
    charSpace = 0.0f;
    tagProcessor = nullptr;
    dispBuffer = nullptr;
    italicRatio = 0.0f;
    shadowOffset[0] = shadowOffset[1] = 0.0f;
    shadowScale[0] = shadowScale[1] = 1.0f;
    shadowColors[0] = shadowColors[1] = 0xFF000000;   // the bytes 0, 0, 0, 0xFF
    shadowItalic = 0.0f;
    bits = 0;
}

// 0x00405AE0
TextBox::TextBox(ResPtr block, ResPtr override, const BuildArgSet& args, bool noCommands) : Pane(block, args) {
    // The colors are 0xFFFFFFFF (0x00100118 over 0x003E6760) and the size 0.0 until 0x00405910 clears them again.
    colors[0] = colors[1] = 0xFFFFFFFF;
    shadowColors[0] = shadowColors[1] = 0xFFFFFFFF;
    ResPtr res = block;                       // r4: the block the settings come from
    ResPtr textRes;                           // r8: the block the text comes from
    const ResBlockSet* fontSet;               // sb: the blocks the font and material are named in
    const ResBlockSet* searchSet;             // fp: the one whose layout the searcher is given
    if (override) {
        searchSet = args.overrideResBlockSet;
        textRes = override;
        if (args.overrideUsage & 1) {
            fontSet = args.resBlockSet;
        } else {
            fontSet = args.overrideResBlockSet;
            res = override;
        }
    } else {
        fontSet = args.resBlockSet;
        textRes = block;
        searchSet = fontSet;
    }
    initMembers();   // 0x00405910
    const bool shadow = res.u8(0x5E, 0x00405B74) & 1;
    const uint32_t blockLength = lengthAt(res, 0x54, 0x00405B78);
    const uint32_t ownLength = lengthAt(textRes, 0x56, 0x00405B84);
    colors[0] = colorAt(res, 0x68, 0x00405BA4);
    colors[1] = colorAt(res, 0x6C, 0x00405BA4);
    fontSize[0] = res.f32(0x70, 0x00405BF4);
    fontSize[1] = res.f32(0x74, 0x00405C00);
    textPosition = res.u8(0x5C, 0x00405C08);
    bits = uint8_t((bits & ~3) | (res.u8(0x5D, 0x00405C14) & 3));
    charSpace = res.f32(0x78, 0x00405C30);
    lineSpace = res.f32(0x7C, 0x00405C3C);
    italicRatio = res.f32(0x60, 0x00405C44);
    bits = uint8_t((bits & ~8) | (shadow ? 8 : 0));
    shadowOffset[0] = res.f32(0x84, 0x00405C50);
    shadowOffset[1] = res.f32(0x88, 0x00405C50);
    shadowScale[0] = res.f32(0x8C, 0x00405C58);
    shadowScale[1] = res.f32(0x90, 0x00405C58);
    shadowColors[0] = colorAt(res, 0x94, 0x00405C60);
    shadowColors[1] = colorAt(res, 0x98, 0x00405CA4);
    shadowItalic = res.f32(0x9C, 0x00405CE4);
    const uint8_t b5E = res.u8(0x5E, 0x00405CEC);
    bits = uint8_t((bits & ~0x10) | (b5E & 4) << 2);
    bits = uint8_t((bits & ~0x20) | (b5E & 8) << 2 | 0x40);
    bits = uint8_t((bits & ~0x80) | (noCommands ? 0x80 : 0));

    if (!fontSet)   // FIX (A): the original reads the set's font list through null
        albw::originalFaults(0x00405D28, "a text box built with no block set");
    const ResPtr fonts = fontSet->fontList + 0xC;
    const ResPtr fontName = fonts + int32_t(fonts.u32(4 * int64_t(res.u16(0x5A, 0x00405D2C)), 0x00405D34));
    if (!fontSet->accessor)   // FIX (A): the original calls through a null accessor
        albw::originalFaults(0x00405D40, "a text box built with no resource accessor");
    font = fontSet->accessor->getFont(fontName.text(0, 0x00405D48), fontName.textEnd());   // slot +0x10

    const ResPtr materials = fontSet->materialList;
    const ResPtr material_ = materials + int32_t(materials.u32(0xC + 4 * int64_t(res.u16(0x58, 0x00405D54)),
                                                               0x00405D5C));
    void* mem = albw::font::allocateFirst(Material::k3dsSize, 4, sizeof(Material));   // 0x00404138
    material = mem ? new (mem) Material(material_, *fontSet) : nullptr;               // 0x004066B4

    if (const uint32_t at = textRes.u32(0x80, 0x00405D94))
        textId = textRes + int32_t(at);

    if (TextSearcher* searcher = args.searcher) {
        TextSearchResult out;
        if (res.u8(0x5E, 0x00405DC8) & 2)
            out.maxLength = blockLength;
        if (!searchSet)   // FIX (A): the original reads the set's layout through null
            albw::originalFaults(0x00405DD8, "a text box searched with no block set");
        const char* id = textId ? textId.text(0, 0x00405DE8) : nullptr;
        searcher->searchText(&out, id, args.layout, this, searchSet->layout);   // slot +0x08
        if (out.text) {
            uint16_t length = uint16_t(out.length);
            if (!length) {   // up to the text's 0
                uint32_t n = 0;
                for (const uint16_t* p = out.text;; ++p, ++n) {
                    if (out.textEnd && p >= out.textEnd)   // FIX (A): the original reads on
                        albw::originalFaults(0x00405E20, "a searched text with no 0 before its memory's end");
                    if (!*p)
                        break;
                }
                length = uint16_t(n);
            }
            allocStringBuffer(out.bufferLength ? uint16_t(out.bufferLength) : length);   // slot +0x54
            if (text)
                setString(out.text, 0, length, out.textEnd);   // 0x00405A44
            return;
        }
    }
    allocStringBuffer(uint16_t(blockLength < ownLength ? ownLength : blockLength));   // slot +0x54
    if (ownLength && text) {
        const ResPtr own = textRes + int32_t(textRes.u32(0x64, 0x00405EC8));
        const auto* p = reinterpret_cast<const uint16_t*>(own.bytes(0, 2 * ownLength, 0x00405AA0));
        setString(p, 0, uint16_t(ownLength), p + ownLength);   // 0x00405A44
    }
}

// 0x00403FE4
void TextBox::allocStringBuffer(uint16_t length) {
    if (!length)
        return;
    const uint32_t room = uint32_t(length) + 1;
    if (room <= bufferLength)
        return;
    freeStringBuffer();   // slot +0x58
    const uint32_t blockBytes = nw::font::DispStringBuffer::blockSize(length);   // 0x0041E728
    const uint32_t cmdBytes = (bits & 0x80) ? 0 : nw::font::DispStringBuffer::commandBufferSize(length);   // 0x0041E710
    auto* t = static_cast<uint16_t*>(albw::font::allocateFirst(room * 2, 4, room * 2));
    if (t)
        for (uint32_t i = 0; i < room; ++i)
            t[i] = 0;
    void* block = albw::font::allocateFirst(blockBytes, 4, nw::font::DispStringBuffer::hostSize(length));
    uint32_t* cmd = (bits & 0x80) ? nullptr : static_cast<uint32_t*>(albw::font::allocateFirst(cmdBytes, 0x10, cmdBytes));
    commands = cmd;
    commandBytes = cmdBytes;
    commandsSet = true;
    if (t && block && ((bits & 0x80) || cmd)) {
        text = t;
        bufferLength = uint16_t(room);
        dispBuffer = nw::font::DispStringBuffer::make(block, length, cmd, cmdBytes);   // 0x0041E6F0
        return;
    }
    // What was had is given back; +0x100 keeps the command list's address after it is (0x00404114 falls into
    // 0x0040411C).
    if (t)
        albw::font::freeFirst(t);
    if (block)
        albw::font::freeFirst(block);
    if (cmd)
        albw::font::freeFirst(cmd);
}

// 0x00405790
void TextBox::freeStringBuffer() {
    if (!text)
        return;
    albw::font::freeFirst(dispBuffer);
    if (commands)
        albw::font::freeFirst(commands);
    if (text)
        albw::font::freeFirst(text);
    dispBuffer = nullptr;
    text = nullptr;
    bufferLength = 0;
    textLength = 0;
}

// 0x00405A44
uint16_t TextBox::setString(const uint16_t* str, uint16_t pos, uint16_t length, const uint16_t* strEnd) {
    if (!font || !text)
        return 0;
    const uint32_t max = bufferLength ? uint32_t(uint16_t(bufferLength - 1)) : 0;
    if (!(pos < max))
        return 0;
    uint32_t n = length;
    if (max - pos < n)
        n = max - pos;
    if (strEnd && str + n > strEnd)   // FIX (A): the original copies on past the text's memory
        albw::originalFaults(0x00405AA0, "a text set from past the end of its memory");
    albw::mem_cpy(text + pos, str, n * 2);
    textLength = text[0] ? uint16_t(pos + n) : 0;
    text[textLength] = 0;
    bits |= 4;
    return uint16_t(n);
}

// 0x00405998
uint16_t TextBox::setText(const uint16_t* str, uint16_t pos, const uint16_t* strEnd) {
    uint32_t n = 0;
    while (!strEnd || str + n < strEnd) {
        if (!str[n])
            return TextBox::setString(str, pos, uint16_t(n), strEnd);
        ++n;
    }
    albw::originalFaults(0x00405998, "a text with no end in its memory");   // FIX (A)
}

// 0x00569310
nw::font::Rect TextBox::textRect() const {
    nw::font::Rect out;
    if (!font)
        return out;
    nw::font::TextWriter writer;   // 0x006806AC
    writer.font = font;
    writer.setFontSize(fontSize[0], fontSize[1]);   // 0x0041E694
    writer.lineSpace = lineSpace;
    writer.charSpace = charSpace;
    writer.widthLimit = (bits & 0x40) ? size[0] : 3.402823466e38f;
    if (tagProcessor)
        writer.tagProcessor = tagProcessor;
    nw::font::Rect taken;
    writer.calcStringRect(&taken, text, textLength);   // 0x00691454
    const float area[2] = {taken.right - taken.left, taken.bottom - taken.top};
    float corner[2], inBox[2], inText[2];
    cornerFromOrigin(corner);          // 0x00568B68
    placeInBox(inBox, size, false);    // 0x00569264
    placeInBox(inText, area, true);
    out.left = albw_f32_canon((inBox[0] - inText[0]) + corner[0]);
    out.top = albw_f32_canon(corner[1] - (inBox[1] - inText[1]));
    out.right = albw_f32_canon(out.left + area[0]);
    out.bottom = albw_f32_canon(out.top - area[1]);
    return out;
}

// 0x00405684
void TextBox::setupWriter(nw::font::TextWriter* writer) {
    writer->cursorX = 0.0f;
    writer->cursorY = 0.0f;
    writer->font = font;
    if (font) {
        writer->setFontSize(fontSize[0], fontSize[1]);   // 0x0041E694
        writer->lineSpace = lineSpace;
        writer->charSpace = charSpace;
        writer->widthLimit = (bits & 0x40) ? size[0] : 3.402823466e38f;
    }
    if (tagProcessor)
        writer->tagProcessor = tagProcessor;
    writer->drawFlag = drawFlags();
    writer->colors[0] = colors[0];
    writer->colors[1] = colors[1];
    writer->italicRatio = italicRatio;
}

// 0x00405684's flags: the line alignment of +0xF4 (1 left, 2 center, 3 right), or with none the horizontal text
// position's (center for 0, right for 2, left otherwise); then the horizontal position's (0x10 for 0, 0x20 for 2) and
// the vertical's (0x100 for 0, 0x200 for 2).
uint32_t TextBox::drawFlags() const {
    using W = nw::font::TextWriter;
    const uint32_t h = textPosition & 3;
    const uint32_t v = (textPosition >> 2) & 3;
    uint32_t f = 0;
    switch (bits & 3) {
    case 1: f = 0; break;
    case 2: f = W::kLineCenter; break;
    case 3: f = W::kLineRight; break;
    default: f = h == 0 ? W::kLineCenter : h == 2 ? W::kLineRight : 0; break;
    }
    if (h == 0)
        f |= W::kCenter;
    else if (h == 2)
        f |= W::kRight;
    if (v == 0)
        f |= W::kMiddle;
    else if (v == 2)
        f |= W::kBottom;
    return f;
}

// 0x00405810
void TextBox::updateCommands(albw::FontDrawerBase* drawer) {
    nw::font::TextWriter writer;   // 0x006806AC
    setupWriter(&writer);          // slot +0x68
    writer.buffer = dispBuffer;
    writer.readLimit = text ? text + bufferLength : nullptr;
    writer.startPrint();                  // 0x0041E61C
    writer.print(text, textLength);       // 0x006800B0
    writer.endPrint();                    // 0x0041E744
    const uint8_t flags = uint8_t(((bits & 0x10) ? 1 : 0) | ((bits & 0x20) ? 0 : 2));
    if (bits & 8) {
        nw::font::ShadowParams shadow;
        shadow.colors[0] = shadowColors[0];
        shadow.colors[1] = shadowColors[1];
        shadow.offset[0] = shadowOffset[0];
        shadow.offset[1] = shadowOffset[1];
        shadow.scale[0] = shadowScale[0];
        shadow.scale[1] = shadowScale[1];
        shadow.italic = shadowItalic * fontSize[0];
        if (!drawer)   // FIX (A): the original reads the drawer's vtable through null
            albw::originalFaults(0x004058D0, "a text box's commands built with no drawer");
        drawer->buildTextCommands(&writer, &shadow, flags);   // slot +0x18
    } else {
        if (!drawer)   // FIX (A): as above
            albw::originalFaults(0x004058E4, "a text box's commands built with no drawer");
        drawer->buildTextCommands(&writer, nullptr, flags);   // slot +0x18
    }
}

// 0x00178D58
void TagOwner::newLine() {
    lines = uint16_t(lines + 1);
    if (maxLines > lines)
        return;
    m2B = 1;
    for (uint32_t i = place; i != 0; --i) {
        if (text[i] == 10) {
            place = uint16_t(i);
            return;
        }
    }
}

// 0x0017A4F8
void TagOwner::tag8(uint16_t id_) {
    const uint8_t c = idCount;
    if (id == 0 && c >= idAfter)
        id = id_;
    idCount = uint8_t(c + 1);
}

// 0x002CB6D8 (the base's constructor 0x00680960 first)
GameTagProcessor::GameTagProcessor(GameTextBox* box_, TagOwner* owner_, uint32_t address3ds)
    : disposer(nullptr, sead::IDisposer::HeapNullOption::CurrentHeap, address3ds + 4), owner(owner_), box(box_) {}

// The halfword at `off` of the tag at `tag`. FIX (A): one past the text's buffer stops at `site`.
static uint16_t tagHalf(const nw::font::PrintContext* context, const uint16_t* tag, uint32_t off, uint32_t site) {
    const auto* t = reinterpret_cast<const uint8_t*>(tag) + off;
    const uint16_t* const limit = context->writer->readLimit;
    if (limit && reinterpret_cast<const uint16_t*>(t + 2) > limit)
        albw::originalFaults(site, "a tag read past the text's buffer");
    return uint16_t(t[0] | t[1] << 8);
}

// 0x002CB3B0
nw::font::Operation GameTagProcessor::process(uint16_t code, nw::font::PrintContext* context) {
    if (code == 9)   // 0x002CB430 is the base's tab (0x00680708)
        return TagProcessor::process(code, context);
    if (code == 10) {   // 0x002CB3F8 is the base's newline, then the owner told
        TagProcessor::process(code, context);
        if (owner)
            owner->newLine();   // 0x00178D58
        return nw::font::kOpNextLine;
    }
    const uint16_t* tag = context->str - 1;
    if (*tag == 0x0E) {
        const auto* t = reinterpret_cast<const uint8_t*>(tag);
        context->str = reinterpret_cast<const uint16_t*>(t + 8 + tagHalf(context, tag, 6, 0x002CB498));
        processTag(context, tag);   // 0x002CB1A4
    } else if (*tag == 0x0F) {
        context->str = tag + 3;
        processTag(context, tag);   // 0x002CB1A4
    }
    return nw::font::kOpDefault;
}

// 0x002CB4D8
nw::font::Operation GameTagProcessor::calcRect(nw::font::Rect* rect, uint16_t code, nw::font::PrintContext* context) {
    if (code == 9 || code == 10)   // the base's (0x006807B0), instruction for instruction
        return TagProcessor::calcRect(rect, code, context);
    const uint16_t* tag = context->str - 1;
    if (*tag == 0x0E) {
        const auto* t = reinterpret_cast<const uint8_t*>(tag);
        context->str = reinterpret_cast<const uint16_t*>(t + 8 + tagHalf(context, tag, 6, 0x002CB6A8));
    } else if (*tag == 0x0F) {
        context->str = tag + 3;
    }
    return nw::font::kOpDefault;
}

// 0x002CB1A4: `tag` is the tag's start (its 0x0E or 0x0F), then its group, its type, and for a 0x0E its parameters'
// size and parameters (from +8). An end tag (0x0F) has no parameters: what is read at +8 is the second
// character after it (the first is at +6).
void GameTagProcessor::processTag(nw::font::PrintContext* context, const uint16_t* tag) {
    const albw::MsgMgr* mgr = albw::MsgMgr::sInstance;
    nw::font::TextWriter* w = context->writer;
    auto param = [&](uint32_t off) { return tagHalf(context, tag, off, 0x002CB220); };
    auto setColor = [&](uint32_t c) {
        w->colors[0] = c;
        w->colors[1] = c;
    };
    auto saveColor = [&] {
        if (!colorSaved) {
            savedColor = w->colors[0];
            colorSaved = 1;
        }
    };
    const uint16_t group = tagHalf(context, tag, 2, 0x002CB1B0);
    if (group == 0) {
        const uint16_t type = tagHalf(context, tag, 4, 0x002CB1CC);
        if (type == 2) {   // the size, as a percentage: below 100 is 0.9, above it 1.3
            if (!sizeTags)
                return;
            if (!scaleSaved) {
                savedScale[0] = w->scaleX;
                savedScale[1] = w->scaleY;
                scaleSaved = 1;
            }
            const uint16_t p = param(8);
            float s = 1.0f;
            if (p < 100)
                s = 0.9f;
            if (p > 100)
                s = 1.3f;
            w->scaleX = savedScale[0] * s;
            w->scaleY = savedScale[1] * s;
        } else if (type == 3) {   // the color: one of the project's first 12, or back to the one saved
            const uint16_t p = param(8);
            if (p < 12) {
                saveColor();
                setColor(projectColor(mgr, p));   // 0x00582388
            } else {
                setColor(savedColor);
            }
        }
        return;
    }
    if (group != 1 || !owner)
        return;
    const uint16_t type = tagHalf(context, tag, 4, 0x002CB2B0);
    if (type == 8) {
        owner->tag8(param(8));   // 0x0017A4F8
    } else if (type == 0xC) {
        if (!colorTags)
            return;
        saveColor();
        setColor(projectColor(mgr, altColor ? 11 : 9));   // 0x00582388
    } else if (type == 0xD) {
        if (colorTags)
            setColor(savedColor);
    } else if (type == 0x11) {   // the pen moved to the two parameters
        const int16_t x = int16_t(param(8));
        const int16_t y = int16_t(param(10));
        w->cursorX = float(x);
        w->cursorY = float(y);
    }
}

// 0x0012F4D4
GameTextBox::GameTextBox(ResPtr block, ResPtr override, const BuildArgSet& args, uint32_t address3ds)
    : TextBox(block, override, args, int8_t(gTextBoxesDeferred) & 1), tags(this, nullptr, address3ds + 0x114) {
    if (tagProcessor != &tags) {
        bits |= 4;
        tagProcessor = &tags;
    }
    keptFontSize[0] = fontSize[0];
    keptFontSize[1] = fontSize[1];
    if (gTextBoxesDeferred || userInfo[0] == '!' || (block.u8(0x5E, 0x0012F57C) & 2))
        return;
    albw::Object70B800* ui = albw::Object70B800::sInstance;
    updateCommands(ui ? &ui->drawers77C : nullptr);   // 0x00405810
    const uint32_t count = dispBuffer->commandCount;
    if (!count)
        return;
    // The list is made as long as the commands just built, which are not kept: the draw builds them again.
    builtCommandsAt3ds = commands ? sead::Heap::address3dsOf(commands) : 0;
    if (commands)
        builtCommands.assign(commands, commands + count);
    static uint32_t given;
    builtOrder = ++given;
    albw::font::freeFirst(commands);   // 0x0040411C
    commands = static_cast<uint32_t*>(albw::font::allocateFirst(count << 2, 0x10, std::size_t(count) << 2));
    commandBytes = count << 2;
    dispBuffer->commands = commands;
    dispBuffer->commandWords = count;
    dispBuffer->commandBytes = count << 2;
    dispBuffer->drawn = 0;
}

// 0x0012F0A0
void GameTextBox::setupWriter(nw::font::TextWriter* writer) {
    TextBox::setupWriter(writer);   // 0x00405684
    float y = penStart[1];
    if (tags.owner && tags.owner->m2C)   // 0x00545248
        y = tags.penDrop + y;
    writer->cursorX = penStart[0];
    writer->cursorY = y;
}

// 0x0012F1DC. The names are three SafeStrings made on the first call (0x0074F5A8, guard 0x0070B87C); its second argument,
// the layout, is not read.
void GameTextBox::readUserData() {
    static const char* const kNames[] = {"RubyMode", "RubyColor", "AutoScale"};
    if (!userData)
        return;
    const int32_t count = userData.u16(8, 0x00568B44);   // 0x00568B3C
    const ResPtr entries = userData + 0xC;               // 0x00568B58
    for (int32_t i = 0; i < count; ++i) {
        const ResPtr entry = entries + 0xC * i;
        const uint32_t nameAt = entry.u32(0, 0x0012F27C);
        const ResPtr entryName = nameAt ? entry + int32_t(nameAt) : ResPtr();   // FIX (A): read through null
        for (int32_t k = 0; k < 3; ++k) {
            int32_t c = 0;
            uint8_t in = 0;
            while ((in = entryName.u8(c, 0x0012F2E4)) == uint8_t(kNames[k][c]) && in)
                ++c;
            if (in != uint8_t(kNames[k][c]))
                continue;
            if (k == 2)
                tags.m34 = 1;
            break;
        }
    }
}

namespace {

// 0x00583678: how much of `width` the message's widest line takes by `font`'s advances (the game's first font with none);
// -1 with no text. A tag takes no width, and a line feed adds its own character's to the line after it.
float widthTaken(const albw::FoundMessage& found, const nw::font::Font* font, float width) {
    if (!found.text)
        return -1.0f;
    const albw::FontHolder* const fonts = albw::FontHolder::sInstance;
    if (!fonts)   // FIX (A)
        albw::originalFaults(0x005836B0, "a message measured with no font holder: read through null");
    if (!font)
        font = fonts->fonts[0];
    const auto* const start = reinterpret_cast<const uint8_t*>(found.text);
    const auto* const end = reinterpret_cast<const uint8_t*>(found.textEnd);
    const auto unitAt = [end](const uint8_t* p, uint32_t reader) {
        if (end - p < 2)   // FIX (A): the original reads on
            albw::originalFaults(reader, "a message measured past the end of its file");
        uint16_t v;
        std::memcpy(&v, p, 2);
        return v;
    };
    float line = 0.0f, widest = 0.0f;
    const uint8_t* p = start;
    for (;;) {
        const uint16_t c = unitAt(p, 0x005836B8);
        if (!c || uint32_t(found.length) <= uint32_t(p - start))
            break;
        if (c == 0xA) {
            if (widest < line)
                widest = line;
            line = 0.0f;
        }
        if (c == 0xE || c == 0xF) {
            p += c == 0xE ? 8 + unitAt(p + 6, 0x0058371C) : 6;
            continue;
        }
        if (!font)   // FIX (A)
            albw::originalFaults(0x00583760, "a message measured with no font: read through null");
        line = float(font->getCharWidth(c)) + line;   // slot +0x3C
        p += 2;
    }
    if (widest < line)
        widest = line;
    return albw_f32_canon(widest / width);
}

}  // namespace

// 0x0012F0E0. The two tests against 1 and 0.8 are of the numbers' bits, as whole numbers, so no number counts as wide.
void GameTextBox::narrowToFit(const albw::FoundMessage& found) {
    if (!tags.m34)   // 0x0012F08C
        return;
    float width = keptFontSize[0];
    const float taken = widthTaken(found, font, size[0] * scale[0]);
    if (int32_t(albw_f32_bits(taken)) > 0x3F800000) {
        float share = albw_f32_canon(1.0f / taken);
        if (int32_t(albw_f32_bits(share)) < 0x3F4CCCCD)
            share = 0.8f;
        const float hundredths = keptFontSize[0] * share * 100.0f;
        int32_t n = albw_f32_to_s32(hundredths);
        if (float(n) != hundredths && !(hundredths >= 0.0f))   // rounded down
            n = int32_t(uint32_t(n) - 1u);
        width = float(n) * 0.01f;
    }
    if (fontSize[0] == width && fontSize[1] == keptFontSize[1])
        return;
    bits |= 4;
    fontSize[0] = width;
    fontSize[1] = keptFontSize[1];
}

// 0x0012F464
uint16_t GameTextBox::setString(const uint16_t* str, uint16_t pos, uint16_t length, const uint16_t* strEnd) {
    albw::FoundMessage given;
    given.text = str + pos;
    given.length = 2 * length;
    given.textEnd = strEnd;
    narrowToFit(given);
    const uint16_t n = TextBox::setString(str, pos, length, strEnd);   // 0x00405A44
    if (!dispBuffer)   // FIX (A)
        albw::originalFaults(0x0012F4C8, "a text set in a box with no display buffer");
    dispBuffer->drawn = 0;
    return n;
}

// 0x0012F388. What "AutoScale" measures is the text from `pos` on; no more than 0x40000 characters are counted.
uint16_t GameTextBox::setText(const uint16_t* str, uint16_t pos, const uint16_t* strEnd) {
    if (tags.m34) {
        albw::FoundMessage given;
        given.text = str + pos;
        uint32_t n = 0;
        while (n <= 0x40000 && (!strEnd || given.text + n < strEnd) && given.text[n])
            ++n;
        given.length = 2 * uint16_t(n <= 0x40000 ? n : 0);
        given.textEnd = strEnd;
        narrowToFit(given);
    }
    const uint16_t n = TextBox::setText(str, pos, strEnd);   // 0x00405998
    if (!dispBuffer)   // FIX (A)
        albw::originalFaults(0x0012F450, "a text set in a box with no display buffer");
    dispBuffer->drawn = 0;
    return n;
}

}  // namespace lyt
}  // namespace nw
