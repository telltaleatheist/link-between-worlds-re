// The layout's panes as the layout build makes them from a layout file's pane blocks (docs/startup-world.md, "Start-up
// G-a"): the pane (pan1, 0xA4 bytes), the picture (pic1, 0xC0), the bounding box (bnd1, 0xA4), the part (prt1: the
// base's 0xB0 and the game's own 0xC4), each from the font allocator. The binary has no type names; the classes follow
// NintendoWare's layout library (Pane, Picture, Bounding, Parts), whose shapes these match.
#ifndef ALBW_GAME_LAYOUT_PANE_H
#define ALBW_GAME_LAYOUT_PANE_H

#include <cstdint>

#include "game/layout/res_ptr.h"
#include "game/layout/resource_accessor.h"

namespace albw {
class PartsBatch;
}

namespace nw {
namespace lyt {

struct DrawVisitor;
struct MatrixContext;

class Layout;
class Material;

// A link of a ring list that knows the object holding it (the original finds the object from the link's offset).
template <class T>
struct ItemLink : ListLink {
    explicit ItemLink(T* owner_) : ListLink(nullptr), owner(owner_) {}
    T* owner;
};
class Pane;
class ControlCreator;
class TextBox;

// What a text search gives (0x10 bytes on 0x00405AE0's stack): the text (null for none), its length (0: up to its
// 0), the buffer's length wanted (0: the text's), and the box's longest text (0xFFFFFFFF unless the box's block has
// +0x5E bit 1).
struct TextSearchResult {
    const uint16_t* text = nullptr;   // +0x00
    uint32_t length = 0;              // +0x04: its low halfword is used
    uint32_t bufferLength = 0;        // +0x08
    uint32_t maxLength = 0xFFFFFFFF;  // +0x0C
    const uint16_t* textEnd = nullptr;   // ours: the end of the memory the text is in, past which a read stops
};

// The object a layout's build is given (+0x14 of the build's arguments) that finds each text box's text by its text
// ID. The game always passes one (0x0016753C: the caller's, or the message files' lookup, app_text_searcher.h);
// docs/text.md.
class TextSearcher {
public:
    virtual ~TextSearcher() = default;
    // Slot +0x08: the text for the box `box` named `textId` in `layout` (`setLayout` the layout its blocks are from).
    virtual void searchText(TextSearchResult* out, const char* textId, Layout* layout, TextBox* box,
                            Layout* setLayout) = 0;
};

// The blocks of the layout file being built that its panes take their materials and textures from (0x14 bytes on the
// build's stack): its txl1, fnl1 and mat1, its accessor and its layout.
struct ResBlockSet {
    ResPtr textureList;                       // +0x00
    ResPtr fontList;                          // +0x04
    ResPtr materialList;                      // +0x08
    ResourceAccessor* accessor = nullptr;  // +0x0C
    Layout* layout = nullptr;                 // +0x10
};

// What a pane is built with (0x34 bytes on the build's stack, from +4).
struct BuildArgSet {
    uint32_t magnify[2] = {};                 // +0x00: floats, as their bits
    uint32_t partsSize[2] = {};               // +0x08: floats, as their bits (the part layout's lyt1 +0x14)
    ControlCreator* controlCreator = nullptr; // +0x10
    TextSearcher* searcher = nullptr;         // +0x14: passed on from the caller to the text boxes
    Layout* layout = nullptr;                 // +0x18
    ResBlockSet* resBlockSet = nullptr;       // +0x1C
    ResBlockSet* overrideResBlockSet = nullptr;   // +0x20: the part's, in a part's layout
    uint16_t overrideUsage = 0;               // +0x24: the part property's byte +0x18
    uint16_t overrideBasicUsage = 0;          // +0x26: the part property's byte +0x19
    ResPtr overrideBasicInfo;                 // +0x28: the part property's basic data
    Pane* parentPane = nullptr;               // +0x2C
    ResPtr userData;                          // +0x30: the usd1 block after the pane's, or the property's
};

// The word a type information holds, its parent's (0 for none), as the static initializers set them: the picture's
// (0x005AEB54), the part's (0x005A3984), the bounding box's (0x005B9410), the text box's (0x005AEB6C) and the window's
// (0x005A851C) are the pane's; the game's text box's and part's (0x005C3EA0) are those two's; the pane's (0x0059F778) is 0.
uint32_t typeInfoParent3ds(uint32_t typeInfo);
// Whether the type information `typeInfo` is `base` or has it among its parents.
bool isDerivedFrom(uint32_t typeInfo, uint32_t base);

// A pane (0xA4 bytes; 0x00400254, vtable 0x006EFF40).
class Pane {
public:
    static constexpr uint32_t k3dsSize = 0xA4;
    static constexpr uint32_t kTypeInfo = 0x00714C8C;   // what slot +0x08 gives (0x00568B4C)

    // 0x00400254: from the pane block `block` (its name, base position and flags), its translation, rotation, scale,
    // size, alpha and user name from `block` or, where the part property overrides them, from `args`'s.
    Pane(ResPtr block, const BuildArgSet& args);
    Pane(const Pane&) = delete;
    Pane& operator=(const Pane&) = delete;
    virtual ~Pane() = default;

    // Slot +0x08: the class's type information, as its 3DS address.
    virtual uint32_t typeInfo3ds() const { return kTypeInfo; }
    // Slot +0x4C (0x00400074): this pane when its name is `name`, else the first found under its children.
    virtual Pane* findPaneByNameChild(const char* name, const char* nameEnd);
    // The vtable word the original stores.
    virtual uint32_t vtable3ds() const { return 0x006EFF40; }
    // Slot +0x24: the pane's materials (the base's 0x00568B34: none).
    virtual uint8_t getMaterialNum() const;
    // Slot +0x28: its material `i` (the base's 0x00568A60: null).
    virtual Material* getMaterial(uint32_t i) const;

    // Slot +0x2C (0x003FFEA8; no class overrides it): as slot +0x4C, the children searched only when `recursive`.
    Pane* findPaneByName(const char* name, const char* nameEnd, bool recursive);
    // Slot +0x30 (0x003FFF48; the window's is its own, 0x00405024): its material named `name` (up to 28 characters
    // of the file's text), else with `recursive` the first found under its children (their slot +0x50, not ported);
    // null when none.
    virtual Material* findMaterialByName(ResPtr name, bool recursive) const;
    // Slot +0x40 (0x003FF964; the game's part's is its own): its alpha and matrix from its parent's, when it or a parent
    // changed (flag 0x10) or with `force`, then its children's.
    virtual void calculateMtx(MatrixContext& context, bool force);
    bool startMtx(const MatrixContext& context, bool force);
    void setGlobalAlpha(const MatrixContext& context);
    bool placeMtx(const MatrixContext& context, bool force, const uint32_t (&readsParent)[4]);
    // 0x00568B68: the upper left corner, from the origin (+0x47).
    void cornerFromOrigin(float out[2]) const;
    // Slot +0x44 (0x003FFE90): what `visitor` draws for its class.
    virtual bool accept(DrawVisitor& visitor);
    // Slot +0x18 (0x003FFF2C; no class overrides it): an animated color's byte: the alpha for 0x10, else slot +0x20.
    void setColorElement(uint8_t type, uint8_t value);
    // Slot +0x20: byte `type` of the corners' colors (the base's 0x00400018: nothing).
    virtual void setVtxColorElement(uint8_t, uint8_t) {}
    // 0x003FF898: `child` put last among the children, this its parent, its flag 0x10 set.
    void appendChild(Pane* child);
    // 0x003FFE34: the same, put first.
    void prependChild(Pane* child);
    // 0x003FF8D0: `child` put just before the child `before`, this its parent, its flag 0x10 set.
    void insertChild(Pane* before, Pane* child);
    // 0x003FF904: `child` taken out of the children, with no parent then.
    void removeChild(Pane* child);

    ItemLink<Pane> link{this};     // +0x04
    Pane* parent = nullptr;        // +0x0C
    uint32_t childCount = 0;       // +0x10
    ListLink children;             // +0x14: walked by +0x00 (0x003FFEE4)
    float translate[3] = {};       // +0x1C
    float rotate[3] = {};          // +0x28
    float scale[2] = {};           // +0x34
    float size[2] = {};            // +0x3C
    uint8_t flags = 0;             // +0x44
    uint8_t alpha = 0;             // +0x45
    uint8_t globalAlpha = 0;       // +0x46
    uint8_t basePosition = 0;      // +0x47
    float mtx[12] = {};            // +0x48: the 3x4 identity (0x004001B4)
    const float* userMtx = nullptr;   // +0x78: the matrix flag 0x20 takes whole
    ResPtr userData;               // +0x7C
    char name[0x19];               // +0x80: written up to its 0
    char userInfo[9];              // +0x99: written up to its 0
    uint32_t nameLength = 0;       // ours: the bytes copied before the name's 0
    uint32_t userInfoLength = 0;   // ours

    // 0x003FF924: the user data's text replaced by `text`, its first 8 characters at most.
    void setUserInfo(const char* text);

private:
    void init();   // 0x004001B4
};

// The texture coordinates of a picture (8 bytes; 0x00407524): its room, its count, and four corners of two floats
// each per set, from the font allocator.
struct TexCoordAry {
    uint8_t cap = 0;               // +0x00
    uint8_t num = 0;               // +0x01
    uint32_t (*coords)[8] = nullptr;   // +0x04: floats, as their bits

    // 0x004074A4: room for `n` sets (0x20 bytes each), when there is less.
    void reserve(uint8_t n);
    // 0x004073FC: the first `n` sets of `src` copied, the count raised to `n`.
    void copy(ResPtr src, uint8_t n);
};

// A picture (0xC0 bytes; 0x004054E4, vtable 0x006F00EC).
class Picture : public Pane {
public:
    static constexpr uint32_t k3dsSize = 0xC0;
    // 0x004054E4: the pane, then its four vertex colors, its texture coordinates (at most 3 sets) and its material,
    // from `override` when given (the part property's), else from `block`.
    Picture(ResPtr block, ResPtr override, const BuildArgSet& args);

    uint32_t typeInfo3ds() const override { return 0x00714C94; }   // 0x00569248
    uint32_t vtable3ds() const override { return 0x006F00EC; }
    bool accept(DrawVisitor& visitor) override;   // 0x004054B4
    // 0x00569238: one when it has its material.
    uint8_t getMaterialNum() const override { return material ? 1 : 0; }
    // 0x00569228: its material for 0, null for any other.
    Material* getMaterial(uint32_t i) const override { return i == 0 ? material : nullptr; }
    void setVtxColorElement(uint8_t type, uint8_t value) override;   // 0x004054CC

    Material* material = nullptr;  // +0xA4: null when there was no room
    uint32_t vtxColors[4] = {};    // +0xA8: 0x003E6760 each, then the block's
    TexCoordAry texCoords;         // +0xB8
};

// One of a window's frames (8 bytes): how its texture is flipped, and its material.
struct WindowFrame {
    uint8_t textureFlip = 0;       // +0x00
    Material* material = nullptr;  // +0x04: null when there was no room
};

// A window (0xD8 bytes; 0x00405138, vtable 0x006F0090): a content (its vertex colors, texture coordinates and
// material) and up to 255 frames around it, each with its material (docs/layout-raster.md, "Window constructor").
class Window : public Pane {
public:
    static constexpr uint32_t k3dsSize = 0xD8;
    // 0x00405138: the pane, then from `override` when given (the part property's), else from `block`: the kind,
    // flags, inflation and frame sizes, the content and the frames.
    Window(ResPtr block, ResPtr override, const BuildArgSet& args);

    uint32_t typeInfo3ds() const override { return 0x00714CA0; }   // 0x0056921C
    uint32_t vtable3ds() const override { return 0x006F0090; }
    bool accept(DrawVisitor& visitor) override;   // 0x0040500C
    // 0x0056920C: the content's material and one per frame.
    uint8_t getMaterialNum() const override { return uint8_t(frameNum + 1); }
    // 0x005691D4: 0 the content's material, i the frame i - 1's (as a byte), null past the frames.
    Material* getMaterial(uint32_t i) const override;
    // 0x00405024: the content's, then the frames', then with `recursive` its children's (their slot +0x30).
    Material* findMaterialByName(ResPtr name, bool recursive) const override;
    void setVtxColorElement(uint8_t type, uint8_t value) override;   // 0x00405120

    uint16_t inflation[4] = {};    // +0xA4: left, right, top (unsigned) and bottom (signed), as the file's
    uint16_t frameSize[4] = {};    // +0xAC
    uint32_t contentColors[4] = {};    // +0xB4: 0x003E6760 each, then the content's
    TexCoordAry texCoords;         // +0xC4
    uint8_t kind = 0;              // +0xCC: the file's flags' bits 2 and 3
    uint8_t frameNum = 0;          // +0xCD: 0 when there was no room for the frames
    uint8_t windowFlags = 0;       // +0xCE
    WindowFrame* frames = nullptr; // +0xD0
    Material* contentMaterial = nullptr;   // +0xD4: null when there was no room
};

// A bounding box (0xA4 bytes; 0x00405F04, vtable 0x006F01C0): the pane alone.
class Bounding : public Pane {
public:
    Bounding(ResPtr block, const BuildArgSet& args) : Pane(block, args) {}
    uint32_t typeInfo3ds() const override { return 0x00714C6C; }   // 0x0056956C
    uint32_t vtable3ds() const override { return 0x006F01C0; }
    bool accept(DrawVisitor& visitor) override;   // 0x00405EEC
};

// A part (0xB0 bytes; 0x0040071C, vtable 0x006EFFAC): a pane that holds another layout.
class Parts : public Pane {
public:
    static constexpr uint32_t k3dsSize = 0xB0;
    static constexpr uint32_t kTypeInfo = 0x00714C90;   // 0x00568BCC
    Parts(ResPtr block, const BuildArgSet& args) : Pane(block, args) {}

    uint32_t typeInfo3ds() const override { return kTypeInfo; }
    // 0x0040064C: this part when its name is `name`; its own children are not searched.
    Pane* findPaneByNameChild(const char* name, const char* nameEnd) override;
    uint32_t vtable3ds() const override { return 0x006EFFAC; }
    bool accept(DrawVisitor& visitor) override;   // 0x00400634

    ItemLink<Parts> partsLink{this};   // +0xA4: in the layout's list of parts (+0x28)
    Layout* layout = nullptr;      // +0xAC: the layout it holds
};

// The game's part (0xC4 bytes; 0x0026E7D4, vtable 0x006D77FC). Its type information is its own (0x0053AB58 gives
// 0x0070B884, under Parts'), and the size's walk up the parents (0x00400254) asks for Parts' alone, so it goes past it.
class GameParts : public Parts {
public:
    static constexpr uint32_t k3dsSize = 0xC4;
    GameParts(ResPtr block, const BuildArgSet& args) : Parts(block, args) {}

    uint32_t typeInfo3ds() const override { return 0x0070B884; }
    uint32_t vtable3ds() const override { return 0x006D77FC; }
    void calculateMtx(MatrixContext& context, bool force) override;   // 0x0026E1B0

    // 0x0026E6DC: room for `shown`: a byte for this pane and one for each under it, from the current heap; as it was with no room.
    void roomForShown();

    // A part drawn together with others that hold the same layout (docs/game-menus.md, "How the hearts move").
    albw::PartsBatch* batch = nullptr;         // +0xB0: the one it is in
    struct Shown {
        uint32_t num = 0, max = 0;      // +0x00
        uint8_t* bytes = nullptr;       // +0x08: whether each pane shows, with all above it in the part, in the tree's order
    };
    Shown shown;                   // +0xB4
    uint8_t drawnByFirst = 0;      // +0xC0: it is drawn by the first of its batch
    uint8_t drawsForOthers = 0;    // +0xC1: it is that first one
};

}  // namespace lyt
}  // namespace nw

#endif
