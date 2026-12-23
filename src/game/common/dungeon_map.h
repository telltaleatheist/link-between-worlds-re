// The map of a dungeon in the play's interface (docs/world-frame.md, "The map of a dungeon"): a picture for each floor, and over
// it one that covers what Link has not seen. The binary has no name for the class; what else it holds is not traced.
#ifndef ALBW_GAME_COMMON_DUNGEON_MAP_H
#define ALBW_GAME_COMMON_DUNGEON_MAP_H

#include <cstdint>

#include "game/sead/ptr_array.h"

namespace nw {
namespace lyt {
class Pane;
}
}  // namespace nw

namespace albw {

struct MapClip;

// A list of a map's rooms, the room for them inside.
struct MapClipList : sead::PtrArray<MapClip> {
    static constexpr int32_t kMost = 0x40;
    MapClipList() : sead::PtrArray<MapClip>() { setBuffer(kMost, buffer); }   // 0x0010B3EC
    MapClipList(const MapClipList&) = delete;
    MapClipList& operator=(const MapClipList&) = delete;

    void* buffer[kMost] = {};
};

class DungeonMap {
public:
    static constexpr int32_t kMost = 0x40;
    static constexpr uint32_t kCoverBytes = 0x8000;   // 256 by 256 with 4 bits each
    static constexpr uint32_t kCoverWords = kCoverBytes / 4;

    // A picture of the file loaded from World/Layout/MapTexture, by its name (0x18 bytes on the 3DS).
    struct Picture {
        uint32_t* pixels = nullptr;   // +0x08
        int8_t floor = 0;                   // +0x0C: below 0 for a basement
        int8_t room = 0;                    // +0x0D: MapClip's number of the room it covers
        uint8_t coversRoom = 0;             // +0x0F: it covers one room; else it is the floor itself
    };
    // A cover put together, and what of (0x110 bytes on the 3DS, made by 0x00465FE0).
    struct Cover {
        uint32_t* pixels = nullptr;                // +0x00
        sead::PtrArray<uint32_t> madeOf{};   // +0x04: the pixels of the pictures in it
        void* buffer[kMost] = {};                  // +0x10
    };

    DungeonMap();
    DungeonMap(const DungeonMap&) = delete;
    DungeonMap& operator=(const DungeonMap&) = delete;

    void roomChanged();   // 0x00467704: the floor shown covered anew
    // 0x00468030: what of `floor` is not among `seen` covered: the pixels of its rooms' pictures laid together, in whichever of
    // the two covers was not the last, or in the one that has just those already; all its rooms with no list.
    void coverRooms(const MapClipList* seen, int32_t floor);

    int8_t floorShown = 0;             // +0x12B
    const void* file = nullptr;        // +0x210: null and there is no map here
    nw::lyt::Pane* pane = nullptr;     // +0x218: the picture the cover is shown on
    Cover covers[2];                   // +0x21C
    int32_t last = 0;                  // +0x43C: the cover shown
    int32_t pictureCount = 0;          // +0x440
    const Picture* pictures = nullptr; // +0x448

private:
    Cover& cover(int32_t i) { return covers[static_cast<uint32_t>(i) < 2 ? i : 0]; }
};

}  // namespace albw

#endif
