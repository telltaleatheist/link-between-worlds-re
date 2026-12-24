// Our side of the start-up's differential test (tests/objects/startup_run.py): one case on stdin, its first line the
// answers the host table gives ("prio P id I rom R": the main thread's 3DS priority, its id, the RomFS work size), then
// one operation per line. Each operation is answered on its own line, "answer | state", in the format startup_run.py
// reads from the original. A case whose operation stops the program (a fault of the original's, guarded) ends there,
// with the message on stderr.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <new>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "game_tables_env.h"
#include "../native/quiet_faults.h"
#include "game/common/play_camera.h"
#include "game/common/stage_object.h"
#include "game/app/app_framework.h"
#include "game/app/main_singletons.h"
#include "game/app/resource_root.h"
#include "game/graphics/display.h"
#include "game/graphics/gpu_memory.h"
#include "game/graphics/gpu_start.h"
#include "game/graphics/gx_allocator.h"
#include "game/sdk/ctr_host.h"
#include "game/sdk/gx.h"
#include "game/sdk/kernel.h"
#include "game/sdk/os_memory.h"
#include "game/sdk/os_slider.h"
#include "game/sead/frame_heap.h"
#include "game/sead/unit_heap.h"
#include "game/sead/exp_heap.h"
#include "game/sead/file_device.h"
#include "game/common/layout_holder.h"
#include "game/layout/layout.h"
#include "game/common/game_tables.h"
#include "platform/system/float_mode.h"
#include "game/sdk/input_library.h"
#include "game/sead/controller_mgr.h"
#include "game/sead/mathf.h"
#include "game/sead/heap.h"
#include "game/sead/random.h"
#include "game/sead/resource_mgr.h"
#include "game/sead/task_mgr.h"
#include "game/sead/task_scene.h"
#include "game/sead/thread.h"
#include "game/sound/audio_mgr.h"
#include "game/sound/sound_system.h"
#include "game/common/actors.h"
#include "game/common/object_00709df8.h"
#include "game/common/world_objects.h"
#include "game/demo/demo.h"
#include "game/app/engine_singleton.h"
#include "gfx_image.h"
#include "made_up_change.h"
#include "gpumem_state.h"
#include "sound_image.h"
#include "audioprep_image.h"
#include "inputprep_image.h"
#include "boot_ops.h"
#include "effect_ops.h"
#include "render_ops.h"
#include "game/common/not_ported.h"
#include "frame_draw_ops.h"
#include "frame_end_ops.h"
#include "scene_steps_ops.h"
#include "capture_ops.h"
#include "mesh_draw_ops.h"
#include "mesh_lights_ops.h"
#include "eye_views_ops.h"
#include "mesh_uniforms_ops.h"
#include "shadow_ops.h"
#include "own_draw_ops.h"
#include "prim_ops.h"
#include "resload_ops.h"
#include "byaml_ops.h"
#include "enemy_death_ops.h"
#include "course_ops.h"
#include "stage_ops.h"
#include "kind_ops.h"
#include "actor_ops.h"
#include "hit_ops.h"
#include "life_ops.h"
#include "read_ahead_ops.h"
#include "links_ops.h"
#include "world_kind_ops.h"
#include "stage_made_ops.h"
#include "world_stage_ops.h"
#include "link_body_ops.h"
#include "collision_ops.h"
#include "link_motion_ops.h"
#include "link_move_ops.h"
#include "link_shown_ops.h"
#include "link_frame_ops.h"
#include "link_door_ops.h"
#include "link_arrives_ops.h"
#include "link_touch_ops.h"
#include "link_corner_ops.h"
#include "follow_step_ops.h"
#include "link_good_place_ops.h"
#include "link_safe_ground_ops.h"
#include "sword_hit_ops.h"
#include "link_step_ops.h"
#include "link_asks_ops.h"
#include "link_made_ops.h"
#include "enemy_made_ops.h"
#include "enemy_move_ops.h"
#include "enemy_draw_ops.h"
#include "enemy_react_ops.h"
#include "link_models_ops.h"
#include "world_ops.h"
#include "game/effect/sound_links.h"
#include "game/effect/sound_play.h"
#include "game/sound/actor_sounds.h"
#include "camera_ops.h"
#include "renew.h"
#include "camera_tour_ops.h"
#include "way_in_ops.h"
#include "follow_ops.h"
#include "place_request_ops.h"
#include "link_events_ops.h"
#include "way_in_over_ops.h"
#include "next_room_ops.h"
#include "play_camera_ops.h"
#include "lead_ops.h"
#include "quiet_actor.h"
#include "archive_ops.h"
#include "made_player.h"
#include "soundprep_image.h"
#include "tasks_image.h"
#include "told_ops.h"

using sead::ExpHeap;
using sead::Heap;
using sead::HeapMgr;
using sead::IDisposer;

namespace {

constexpr uint32_t kDeviceSize = 0x3850000;     // startup_run.py's DEVICE_SIZE
constexpr uint32_t kArenaStart = 0x14100000;    // startup_run.py's ARENA_START
int32_t gPriority = 0x30;
sead::TaskBase* gKTask = nullptr;   // the last task 'ktask' made, and its kind: 'a' (audio) or 'r' (render)
char gKKind = 0;
sead::ListImpl gKList;              // the list 'klist' puts it in, its head at the 3DS address the operation gives
bool gKListed = false;
bool gKParts = false;               // the audio manager made by 'kparts'
sead::TaskRoot* gRoot = nullptr;   // the root task, once 'bcalc' made it with the run's own factory
std::vector<sead::NullFaderTask*> gExtra;   // the tasks the operations after the run made (a null one is gone or not compared)
std::map<size_t, long long> gParent;        // a task's number -> its parent's, for what 'par' said
sead::TaskBase* gCallbackTask = nullptr;
sead::TaskBase* gResultTask = nullptr;
// The test's task maker (the original's stub in startup_make.py): a NullFaderTask in the first heap of the array.
struct TestFaderTask : sead::NullFaderTask {   // Task's slots that are not ported yet return at once (see startup_make.py)
    using sead::NullFaderTask::NullFaderTask;
    void attachCalc() override {}
    void detachCalc() override {}
    void pauseCalc(bool) override {}
    void enter() override {}
};
void* nullFaderMaker(void* p) {
    const sead::TaskFactoryArg* c = static_cast<const sead::TaskFactoryArg*>(p);
    sead::Heap* heap = c->make->heaps[0];
    void* block = sead::allocFromHeap(sead::NullFaderTask::k3dsSize, heap, 4, sizeof(TestFaderTask));
    return block ? new (block) TestFaderTask(*c->make, c->mgr, sead::Heap::address3ds(block), c->parameter) : nullptr;
}
void noteCallback(sead::TaskBase* t) { gCallbackTask = t; }
void* noteCallbackMaker(void*) { return nullptr; }   // a factory of the test's that is not the NullFader maker
bool gSoundRan = false;   // the sound system's start ran in this operation
// 'popen': the state the sound library leaves once the archive is open (tests/objects/startup_soundprep.py), and its
// answers, each call logged as the original's hook logs it; 'aopen' the same for the audio manager's start
// (tests/objects/startup_audioprep.py).
std::vector<albw::sound::SoundPlayer> gPlayers;
albw::sound::AudioMgr gOwner;   // what the buses' +0x04 points at: its framework part is the sound system's
albw::sound::EffectBus gBus0, gBus1;
albw::sound::EffectBus* gBuses[2] = {&gBus0, &gBus1};
int gSoundHeap = 0;   // what the archive player's +0x144 points at
Heap* gAudioHeap = nullptr;   // the heap 'aprep' made
std::vector<std::string> gCalls;
std::string hex(uint64_t v);
uint32_t addr(const void* block);
// nn::hid as 'iprep' answers it: each call logged as startup_inputprep.py logs the original's (tests/objects/startup_inputprep.py).
struct TestInput final : albw::InputLibrary {
    int touchDevice = 0;   // what the touch panel's device is: 0x0079D0A0 on the 3DS
    int padDevice_ = 0;    // and the pad's: 0x0079D098 (0x003D55A8 is not hooked: it answers its word)
    albw::AccelerometerReader accelerometer;   // the accelerometer reader 'ac' answers
    void initialize() override { gCalls.push_back("hi:"); }
    const void* padDevice() override { return &padDevice_; }
    const void* touchPanelDevice() override {
        gCalls.push_back("td:");
        return &touchDevice;
    }
    albw::AccelerometerReader* makeAccelerometerReader() override {
        gCalls.push_back("ac:");
        return &accelerometer;
    }
    // What 'icalc' gives each frame's reads, in its order (startup_inputprep.py answers the original the same).
    uint32_t v[17] = {};
    static float f(uint32_t bits) {
        float x;
        std::memcpy(&x, &bits, 4);
        return x;
    }
    int32_t readPadEntries(const void* device, albw::PadStatus* out, int32_t count) override {
        gCalls.push_back("rp:" + hex(uint32_t(count)) + (device == &padDevice_ ? "" : ",another device"));
        if (int32_t(v[0]) > 0)
            *out = {v[1], 0, 0, int16_t(v[2]), int16_t(v[3])};
        return int32_t(v[0]);
    }
    // v4: the byte at 0x007258EB; v5: the bytes at 0x0071483A and 0x00714859 (startup_inputprep.py writes them there).
    albw::PadSystemState padSystemState() override {
        return {uint8_t(v[4]), int8_t(v[5]), int8_t(v[5] >> 8)};
    }
    bool readTouchPanel(albw::TouchPanelReader*, albw::TouchPanelStatus* out) override {
        gCalls.push_back("rt:");
        *out = {uint16_t(v[7]), uint16_t(v[8]), uint8_t(v[9])};
        return v[6] != 0;
    }
    bool readAccelerometer(albw::AccelerometerReader*, albw::AccelerometerStatus* out) override {
        gCalls.push_back("ra:");
        *out = {int16_t(v[11]), int16_t(v[12]), int16_t(v[13])};
        return v[10] != 0;
    }
    void convertAccelerometer(albw::AccelerometerReader*, float* out, int32_t count,
                              const albw::AccelerometerStatus* in) override {
        gCalls.push_back("cv:" + hex(uint32_t(count)) + "," + hex(uint16_t(in->x)) + "," + hex(uint16_t(in->y)) + "," +
                         hex(uint16_t(in->z)));
        out[0] = f(v[14]);
        out[1] = f(v[15]);
        out[2] = f(v[16]);
    }
    bool readDebugPad(void*, void*) override {
        gCalls.push_back("rd:");
        return false;
    }
} gInput;
sead::ControllerMgr* gInputTask = nullptr;   // the task 'iprep' made
bool gGameInputMade = false;                 // whether 'ymake' ran (the game's input singleton's words are written)

std::string words(const albw::sound::SystemParams& q) {
    uint32_t bytes = uint32_t(q.m1C) | uint32_t(q.m1D) << 8 | uint32_t(q.m1E) << 16 | uint32_t(q.m1F) << 24;
    std::string out;
    for (uint32_t w : {q.m00, q.m04, q.m08, q.m0C, q.m10, q.m14, q.m18, bytes, uint32_t(q.m20)})
        out += (out.empty() ? "" : ",") + hex(w);
    return out;
}
}  // namespace

namespace albw {
namespace sound {
class LibrarySound {
public:
    explicit LibrarySound(uint32_t id_) : id(id_) {}
    uint32_t id;
    uint32_t p38 = 0, p3C = 0;   // its +0x38 and +0x3C ('ssp30')
    uint32_t p30 = 0, p40 = 0, p44 = 0, volume = 0;   // its +0x30, +0x40, +0x44 and its volume now ('sfsnd')
};
}  // namespace sound
}  // namespace albw

namespace {
// startup_soundcmd.py's made-up sounds. A sound is its id.
constexpr uint32_t kSoundCmdAt = 0x20000000 + 0x6C000;
constexpr uint32_t kSave = kSoundCmdAt + 0x1680;   // the object at 0x0070B728 on the original's side (SAVE there)
std::string soundText(const albw::sound::LibrarySound* s);
uint32_t handleAddr(const albw::sound::SoundHandle* h);
uint32_t startableAddr(const albw::sound::Part10C428* p);
// The part a test took from a sound object (sound_play_ops.h): what still points into it is numbered as before.
decltype(albw::sound::Entry109994::part) gTakenPart = nullptr;
// An object of one of the sound system's pools by its slot (its place in the pool's buffer, as the pool makes its
// objects in order), as startup_soundcmd.py numbers them: ffffffff for none or an object of no slot.
template <class T>
uint32_t slotOf(const sead::ObjArray<T>& a, const T* p) {
    for (int32_t i = 0; i < a.ptrNum; ++i)
        if (a.at(i) == p)
            return uint32_t(i);
    return 0xFFFFFFFFu;
}
template <class T>
uint32_t slotAddr(const sead::ObjArray<T>& a, uint32_t i) {
    return addr(a.work) + i * T::k3dsSize;
}
std::string slotText(uint32_t slot) { return slot == 0xFFFFFFFFu ? "-" : hex(slot); }
std::string bitsText(float v) {
    uint32_t bits;
    std::memcpy(&bits, &v, 4);
    return hex(bits);
}
struct TestLibrary final : albw::sound::SoundLibrary {
    bool archive = false;
    uint32_t id = 0;
    int32_t level = 0;
    bool fx[2] = {false, false};
    // 'aopen'
    bool available = false, start3d = false;
    int32_t mode = 0;
    uint32_t ws = 0, us = 0, pm = 0, sb = 0, ua = 0, s3 = 0;
    std::string arch(bool a) const { return hex(a ? objtest::soundprep_image::kArchive : 0); }
    bool hasArchive(const albw::sound::Part10CAAC& data) override {
        gCalls.push_back("ar:" + hex(addr(&data)));
        return archive;
    }
    uint32_t itemId(const albw::sound::Part10CAAC&, const char* name) override {
        gCalls.push_back("id:" + hex(objtest::soundprep_image::kArchive) + "," + std::string(name).substr(0, 256));   // as the original's is read
        const auto own = ids.find(name);
        return own != ids.end() ? own->second : id;
    }
    // 'sid', 'slab' and 'ssnd' (startup_soundcmd.py), and the sounds made up
    std::map<std::string, uint32_t> ids;
    bool hasLabel = false;
    std::string label;
    uint32_t startResult = 0, v14 = 0, streams = 0;
    std::vector<std::unique_ptr<albw::sound::LibrarySound>> sounds;
    albw::sound::LibrarySound* newSound(uint32_t soundId);
    const char* itemLabel(const albw::sound::Part10CAAC&, uint32_t item) override {
        gCalls.push_back("lb:" + hex(objtest::soundprep_image::kArchive) + "," + hex(item));
        if (label == "=") {
            for (const auto& own : ids)
                if (own.second == item)
                    return own.first.c_str();
            return nullptr;
        }
        return hasLabel ? label.c_str() : nullptr;
    }
    uint8_t start(const char* tag, albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t item,
                  const albw::sound::SoundStartInfo* info);
    // The limit kept; this stand-in holds no sounds on an actor player, so none gives way.
    void setActorPlayerLimit(albw::sound::Part10D3B0& player, int32_t limit) override { player.m0C = uint32_t(limit); }
    uint8_t prepareSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t item,
                         const albw::sound::SoundStartInfo* info) override {
        return start("st:", actor, handle, item, info);
    }
    uint8_t startSound(albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle, uint32_t item,
                       const albw::sound::SoundStartInfo* info) override {
        return start("ss:", actor, handle, item, info);
    }
    // 'hd:<actor>,<handle>,<id>': a handle holding the sound is left so; otherwise as a start.
    uint8_t holdSound(albw::sound::Part10C428* actor, albw::sound::SoundHandle& handle, uint32_t item) override {
        gCalls.push_back("hd:" + hex(startableAddr(actor)) + "," + hex(handleAddr(&handle)) + "," + hex(item));
        if (handle.sound && handle.sound->id == item)
            return 0;
        handle.sound = startResult == 0 ? newSound(item) : nullptr;
        return uint8_t(startResult);
    }
    void setSoundD8(albw::sound::LibrarySound& sound, float value) override {
        gCalls.push_back("d8:" + soundText(&sound) + "," + bitsText(value));
    }
    void setSoundDC(albw::sound::LibrarySound& sound, uint32_t index, float value) override {
        gCalls.push_back("dc:" + soundText(&sound) + "," + hex(index) + "," + bitsText(value));
    }
    void setSoundD0(albw::sound::LibrarySound& sound, float value) override {
        gCalls.push_back("d0:" + soundText(&sound) + "," + bitsText(value));
    }
    void setAutoStop(albw::sound::LibrarySound& sound, int32_t frames) override {
        gCalls.push_back("au:" + soundText(&sound) + "," + hex(uint32_t(frames)));
    }
    float soundPart30(const albw::sound::LibrarySound& sound, uint32_t offset) override {
        const uint32_t bits = offset == 0      ? sound.p30
                              : offset == 8    ? sound.p38
                              : offset == 0x10 ? sound.p40
                              : offset == 0x14 ? sound.p44
                                               : sound.p3C;
        float v;
        std::memcpy(&v, &bits, 4);
        return v;
    }
    // startup_sound_frame.py's: once one of its ops ran, a start also logs its info's +0x0C to +0x14.
    bool frameInfo = false;
    bool empty = false, plain = false;   // 'sfput empty' and 'sfput plain'
    float soundVolume(const albw::sound::LibrarySound& sound) override {
        gCalls.push_back("cu:" + soundText(&sound));
        float v;
        std::memcpy(&v, &sound.volume, 4);
        return v;
    }
    void setSoundC8(albw::sound::LibrarySound& sound, float value) override {
        gCalls.push_back("c8:" + soundText(&sound) + "," + bitsText(value));
    }
    void setSoundCC(albw::sound::LibrarySound& sound, float value) override {
        gCalls.push_back("cc:" + soundText(&sound) + "," + bitsText(value));
    }
    void setSequenceTempo(albw::sound::LibrarySound& sound, float value) override {
        if (!plain)
            gCalls.push_back("tm:" + soundText(&sound) + "," + bitsText(value));
    }
    void streamTrack2C(albw::sound::LibrarySound& stream, uint32_t mask, float value) override {
        gCalls.push_back("t2c:" + soundText(&stream) + "," + hex(mask) + "," + bitsText(value));
    }
    void streamTrack2D(albw::sound::LibrarySound& stream, uint32_t mask, float value) override {
        gCalls.push_back("t2d:" + soundText(&stream) + "," + hex(mask) + "," + bitsText(value));
    }
    // 'sinfo p u w': the archive's word for any sound
    uint32_t userWord = 0;
    uint32_t soundUserWord(const albw::sound::Part10CAAC&, uint32_t item) override {
        gCalls.push_back("uw:" + hex(objtest::soundprep_image::kArchive) + "," + hex(item));
        return userWord;
    }
    uint32_t p30[2] = {0, 0};   // 'ssp30'
    void startPrepared(albw::sound::LibrarySound& sound) override { gCalls.push_back("sg:" + soundText(&sound)); }
    void soundCommand0A(albw::sound::LibrarySound&, uint8_t) override { albw::notPorted(0x0040D5F4); }
    uint8_t setupSound(albw::sound::Part10C428&, albw::sound::SoundHandle&, uint32_t, const albw::sound::AmbientInfo*,
                       bool, const albw::sound::SoundStartInfo*) override {
        albw::notPorted(0x0040A7EC);
    }
    albw::sound::Sound3DInfo info3DRest;   // 'sfinfo'
    int32_t info3D = -1;   // 'sinfo3': the flags, or -1 for a sound with none
    bool sound3DInfo(albw::sound::Part10B64C& player, uint32_t item, albw::sound::Sound3DInfo* out) override {
        gCalls.push_back("ar:" + hex(addr(player.part140)));
        gCalls.push_back("i3:" + hex(objtest::soundprep_image::kArchive) + "," + hex(item));
        if (info3D == -1)
            return false;
        *out = info3DRest;
        out->flags = uint32_t(info3D);
        return true;
    }
    uint32_t soundUserParamOf(albw::sound::Part10B64C&, uint32_t) override { albw::notPorted(0x00569884); }
    void soundCommand0B(albw::sound::LibrarySound& sound, uint8_t value) override {
        gCalls.push_back("cb:" + soundText(&sound) + "," + hex(value));
    }
    void setSoundE4(albw::sound::LibrarySound& sound, float value) override {
        uint32_t bits;
        std::memcpy(&bits, &value, 4);
        gCalls.push_back("e4:" + soundText(&sound) + "," + hex(bits));
    }
    std::map<const albw::sound::LibrarySound*, uint8_t> pauseStates;   // 'sostate'
    bool soundPaused(const albw::sound::LibrarySound& sound) override {
        return pauseStates[&sound] == 1 || pauseStates[&sound] == 2;
    }
    struct PauseFade { int32_t frames = 0, done = 0; };
    std::map<const albw::sound::LibrarySound*, PauseFade> pauseFades;   // 'szput fade'
    int32_t pauseFramesLeft(const albw::sound::LibrarySound& sound) override {
        const PauseFade f = pauseFades[&sound];
        return f.done >= f.frames ? 0 : f.frames - f.done;
    }
    void pauseSound(albw::sound::LibrarySound& sound, bool pause, int32_t frames) override {
        gCalls.push_back("pz:" + soundText(&sound) + "," + hex(pause ? 1 : 0) + "," + hex(uint32_t(frames)));
    }
    // 'sstream' (startup_soundcmd.py)
    bool streamRead = false;
    albw::sound::StreamInfo stream;
    bool readStreamInfo(const albw::sound::StreamSoundHandle& h, albw::sound::StreamInfo& info) override {
        gCalls.push_back("ri:" + soundText(h.sound));
        if (streamRead)
            info = stream;
        return streamRead;
    }
    uint32_t soundId(const albw::sound::LibrarySound& sound) override;
    bool soundVirtual14(albw::sound::LibrarySound& sound) override {
        gCalls.push_back("v14:" + soundText(&sound));
        return v14 != 0;
    }
    void stopSound(albw::sound::LibrarySound& sound, int32_t frames) override {
        gCalls.push_back("sp:" + soundText(&sound) + "," + hex(uint32_t(frames)));
    }
    void attachStream(albw::sound::StreamSoundHandle& h, const albw::sound::SoundHandle& from) override {
        gCalls.push_back("as:" + soundText(from.sound));
        h.sound = from.sound && streams ? from.sound : nullptr;
    }
    void setTrackVolume(albw::sound::LibrarySound& stream, uint32_t mask, float volume, int32_t frames) override {
        uint32_t bits;
        std::memcpy(&bits, &volume, 4);
        gCalls.push_back("tv:" + soundText(&stream) + "," + hex(mask) + "," + hex(bits) + "," + hex(uint32_t(frames)));
    }
    void detachStream(albw::sound::StreamSoundHandle& h) override {
        gCalls.push_back("sd:" + soundText(h.sound));
        h.sound = nullptr;
    }
    void setVolume(albw::sound::LibrarySound& sound, float volume, int32_t frames) override {
        uint32_t bits;
        std::memcpy(&bits, &volume, 4);
        gCalls.push_back("vo:" + soundText(&sound) + "," + hex(bits) + "," + hex(uint32_t(frames)));
    }
    // 'spos' (startup_soundcmd.py)
    int32_t position = 0;
    int32_t streamPosition(const albw::sound::LibrarySound& stream) override {
        gCalls.push_back("po:" + soundText(&stream));
        return position;
    }
    // 'sinfo' (startup_soundcmd.py): any sound's player id and user parameter
    uint32_t playerId = 0xFFFFFFFFu, userParam = 0;
    std::map<uint32_t, uint32_t> userParams;   // 'psup' (startup_placed_sound.py)
    uint32_t soundPlayerId(const albw::sound::Part10CAAC&, uint32_t item) override {
        gCalls.push_back("pi:" + hex(objtest::soundprep_image::kArchive) + "," + hex(item));
        return playerId;
    }
    uint32_t soundUserParam(const albw::sound::Part10CAAC&, uint32_t item) override {
        gCalls.push_back("up:" + hex(objtest::soundprep_image::kArchive) + "," + hex(item));
        const auto own = userParams.find(item);
        return own != userParams.end() ? own->second : userParam;
    }
    // 'swput' (startup_world_sound.py): whether a load works, and whether the data is loaded already
    bool loads = true, loadedAlready = false;
    bool loadData(albw::sound::Part10CAAC& data, uint32_t item) override {
        gCalls.push_back("ld:" + hex(addr(&data)) + "," + hex(item) + ",ffffffff,0,0");
        return loads;
    }
    bool dataLoaded(albw::sound::Part10CAAC& data, const char* name) override {
        gCalls.push_back("dl:" + hex(addr(&data) + 0xC) + "," + name + ",ffffffff");
        return loadedAlready;
    }
    int32_t saveHeapState(albw::sound::Part10B64C& player) override {
        gCalls.push_back("hs:" + hex(player.soundHeap == &gSoundHeap ? objtest::soundprep_image::kSoundHeap : 0));
        return level;
    }
    void loadHeapState(albw::sound::Part10B64C& player, int32_t to) override {
        gCalls.push_back("hl:" + hex(player.soundHeap == &gSoundHeap ? objtest::soundprep_image::kSoundHeap : 0) + "," +
                         hex(uint32_t(to)));
    }
    bool appendDspReverb(int32_t bus, albw::sound::DspReverb& effect, const albw::sound::DspReverbParameter* p) override;
    bool appendDspDelay(int32_t bus, albw::sound::DspDelay& effect, const albw::sound::DspDelayParameter* p) override;
    void openArchive(albw::sound::Part10CAAC& data, uint8_t kind, const albw::sound::Archive1097A4& holder,
                     sead::Heap* heap) override {
        const std::string head = "op" + hex(kind) + ":" + hex(addr(&data)) + ",";
        if (kind == 2)
            gCalls.push_back(head + hex(holder.memory) + "," + hex(heap ? heap->objectAddress3ds : 0));
        else
            gCalls.push_back(head + hex(addr(&holder) + 0x20) + "," + hex(heap ? heap->objectAddress3ds : 0) + ",1");
    }
    bool archiveAvailable(const albw::sound::Part10CAAC&) override {
        gCalls.push_back("av:" + arch(archive));
        return available;
    }
    uint32_t systemWorkSize(const albw::sound::SystemParams& q) override {
        gCalls.push_back("ws:" + words(q));
        return ws;
    }
    void startSystem(const albw::sound::SystemParams& q, void* work, uint32_t size) override {
        gCalls.push_back("ss:" + words(q) + "," + hex(addr(work)) + "," + hex(size));
    }
    uint32_t userWorkSize(const albw::sound::SystemParams& q) override {
        gCalls.push_back("us:" + words(q));
        return us;
    }
    void setUserWork(const albw::sound::SystemParams& q, void* work, uint32_t size) override {
        gCalls.push_back("uw:" + words(q) + "," + hex(addr(work)) + "," + hex(size));
    }
    void startSnd() override { gCalls.push_back("sn:"); }
    void setMasterVolume(float v) override {
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        gCalls.push_back("mv:" + hex(bits));
    }
    void snd003DE2D0(int32_t v) override { gCalls.push_back("x2d0:" + hex(uint32_t(v))); }
    int32_t sndOutputMode() override {
        gCalls.push_back("om:");
        return mode;
    }
    void setOutputMode(int32_t m) override { gCalls.push_back("so:0," + hex(uint32_t(m))); }
    void writeGlobalVariable(int32_t v, int32_t value) override { gCalls.push_back("so:" + hex(uint32_t(v)) + "," + hex(uint32_t(value))); }
    uint32_t playerMemSize(albw::sound::Part10B64C& p, bool a) override {
        gCalls.push_back("pm:" + hex(addr(&p) + 4) + "," + arch(a));
        return pm;
    }
    uint32_t streamBufferSize(albw::sound::Part10B64C& p, bool a, uint32_t v) override {
        gCalls.push_back("sb:" + hex(addr(&p) + 4) + "," + arch(a) + "," + hex(v));
        return sb;
    }
    uint32_t userAreaSize(albw::sound::Part10B64C& p, bool a, uint32_t v) override {
        gCalls.push_back("ua:" + hex(addr(&p) + 4) + "," + arch(a) + "," + hex(v));
        return ua;
    }
    void setUpPlayer(albw::sound::Part10B64C& p, const albw::sound::PlayerSetup& q) override {
        gCalls.push_back("su:" + hex(addr(&p) + 4) + "," + arch(q.archive) + "," + hex(addr(q.data)) + "," +
                         hex(addr(q.streamBuffer)) + "," + hex(q.streamSize) + "," + hex(addr(q.playerBuffer)) + "," +
                         hex(q.playerSize) + "," + hex(addr(q.userBuffer)) + "," + hex(q.userSize) + "," + hex(q.m1C));
    }
    void makeSoundHeap(albw::sound::Part10B64C& p, uint32_t size, sead::Heap* heap) override {
        gCalls.push_back("sh:" + hex(addr(&p)) + "," + hex(size) + "," + hex(heap ? heap->objectAddress3ds : 0));
        p.soundHeap = &gSoundHeap;
    }
    void stopAllSounds(albw::sound::SoundPlayer& player, int32_t frames) override;
    void pauseAllSounds(albw::sound::SoundPlayer& player, bool pause, int32_t frames) override;
    // The teardown's calls (startup_audioprep.py's 'adel' and 'aheap'): the archive player is available when the
    // archive is open and available.
    bool playerAvailable(albw::sound::Part10B64C& p) override {
        gCalls.push_back("pa:" + hex(addr(&p) + 4));
        return archive && available;
    }
    void finishPlayer(albw::sound::Part10B64C& p) override { gCalls.push_back("pf:" + hex(addr(&p) + 4)); }
    void releaseSoundHeap(albw::sound::Part10B64C& p) override {
        gCalls.push_back("rh:" + hex(p.soundHeap == &gSoundHeap ? objtest::soundprep_image::kSoundHeap : 0));
    }
    void finishSystem() override { gCalls.push_back("sf:"); }
    void finishSnd() override { gCalls.push_back("nf:"); }
    void clearEffect(int32_t bus, int32_t frames) override {
        gCalls.push_back("ce:" + hex(uint32_t(bus)) + "," + hex(uint32_t(frames)));
    }
    bool started = false, busFree[2] = {false, false};   // 'pfree' and 'atick'
    bool systemStarted() override { return started; }
    bool effectBusFree(int32_t bus) override {
        gCalls.push_back("bf:" + hex(uint32_t(bus)));
        return busFree[bus & 1];
    }
    void updatePlayer(albw::sound::Part10B64C& p) override { gCalls.push_back("up:" + hex(addr(&p) + 4)); }
    void finishSound3D(albw::sound::Part10C51C& m) override { gCalls.push_back("3f:" + hex(addr(&m))); }
    uint32_t sound3DWorkSize(albw::sound::Part10C51C& m) override {
        gCalls.push_back("3w:" + hex(addr(&m)) + "," + arch(archive));
        return s3;
    }
    bool startSound3D(albw::sound::Part10C51C& m, void* work, uint32_t size) override {
        gCalls.push_back("3s:" + hex(addr(&m)) + "," + arch(archive) + "," + hex(addr(work)) + "," + hex(size));
        return start3d;
    }
} gLibrary;
// startup_soundcmd.py's actors ('sworld', 'sactor'): slot i's actor is the original's ACTORS + i * ACTOR_SIZE.
std::vector<std::unique_ptr<albw::Actor>> gActors;
std::vector<albw::Actor*> gSlots;
albw::Object00706E20 gWorld;
uint32_t actorNumber(const albw::Actor* a) {
    for (std::size_t i = 0; i < gActors.size(); ++i)
        if (gActors[i].get() == a)
            return uint32_t(i);
    return 0xFFFFFFFFu;
}
// The save object's +0x44, with its virtual +0x2C answered as 'ssavev' sets it.
uint32_t gSaveAnswer = 0;
struct TestSave44 final : albw::Object0070B728Part44 {
    bool checkActor(const albw::Actor& actor) override {
        gCalls.push_back("sv:" + hex(actorNumber(&actor)));
        return gSaveAnswer != 0;
    }
};
// 'scred': the scene's +0x14 and its +0xF4, with tables of no handlers (CRED_X there).
constexpr uint32_t kCredX = 0x20000000 + 0x78000 + 0x1B20;
albw::Object00709DF8Part14 gCredY;
albw::Object00709DF8PartF4 gCredX;
albw::StateMgr<albw::Object00709DF8PartF4>::Func gCredEnter[16] = {};
albw::StateMgr<albw::Object00709DF8PartF4>::ExitFunc gCredExit[8] = {};
struct AllocLog : albw::GxAllocator::Observer {   // the hooks' allocate and free calls, in order, in the calls log
    void allocated(uint32_t type, uint32_t kind, uint32_t id, uint32_t size, uint32_t answer) override;
    void freed(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) override;
};
float gSizes[4] = {400.0f, 240.0f, 320.0f, 240.0f};
bool gGfxRan = false;     // the framework's slot +0x98 ran in this operation
uint32_t gThreadId = 0x20;
uint32_t gRomSize = 0x1000;
uint64_t gTick = 0;


std::string hex(uint64_t v) {
    char b[24];
    std::snprintf(b, sizeof b, "%llx", static_cast<unsigned long long>(v));
    return b;
}

uint32_t addr(const void* block) { return block ? Heap::address3ds(block) : 0; }
albw::sound::LibrarySound* TestLibrary::newSound(uint32_t soundId) {
    sounds.emplace_back(new albw::sound::LibrarySound(soundId));
    sounds.back()->p38 = p30[0];
    sounds.back()->p3C = p30[1];
    return sounds.back().get();
}
uint32_t TestLibrary::soundId(const albw::sound::LibrarySound& sound) { return sound.id; }
std::string soundText(const albw::sound::LibrarySound* s) { return s ? hex(s->id) : "-"; }
// A handle's address on the original's side: a third machine's +0x0C or a pool entry's +0x20.
uint32_t handleAddr(const albw::sound::SoundHandle* h) {
    const auto& ms = albw::sound::SoundSystem::sInstance->machine2->machines;
    for (int32_t i = 0; i < ms.ptrNum; ++i)
        if (&ms.at(i)->handle == h)
            return addr(ms.work) + uint32_t(i) * albw::sound::MusicMachine3::k3dsSize + 0xC;
    const auto& es = albw::sound::SoundSystem::sInstance->pool3C->entries;
    for (int32_t i = 0; i < es.ptrNum; ++i)
        if (&es.at(i)->handle20 == h)
            return slotAddr(es, uint32_t(i)) + 0x20;
    if (const albw::Object70A500* const links = albw::Object70A500::sInstance)   // a link's entry, at its +0x44
        if (const albw::Pool48* const pool = links->pool48)
            for (int32_t i = 0; i < pool->count; ++i)
                if (&pool->entries[i].handle == h)
                    return addr(pool->entries) + 8 + 0x48 * uint32_t(i) + 0x44;
    return 0;
}
// What a sound is held or started through, by its address on the original's side: the second machine's +0x64, the
// ring (the singleton's +0x40) or a sound object's part's +0x04; 0 for none or another.
uint32_t startableAddr(const albw::sound::Part10C428* p) {
    albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
    if (!p)
        return 0;
    if (p == &sys->machine2->part64)
        return addr(sys->machine2) + 0x64;
    if (p == sys->ring40)
        return addr(sys->ring40);
    if (gTakenPart && p == &gTakenPart->part)
        return addr(gTakenPart) + 4;
    const auto& os = sys->pool38->entries;
    for (int32_t i = 0; i < os.ptrNum; ++i)
        if (os.at(i)->part && p == &os.at(i)->part->part)
            return addr(os.at(i)->part) + 4;
    return 0;
}
// The start: logged with the start info's words as the original's side reads them, and a new sound in the handle when
// it starts (none otherwise).
uint8_t TestLibrary::start(const char* tag, albw::sound::Part10C428& actor, albw::sound::SoundHandle& handle,
                           uint32_t item, const albw::sound::SoundStartInfo* info) {
    albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
    std::string text = "0";
    if (info) {
        const uint32_t w[] = {info->m00, info->m04, uint32_t(info->m08), info->m18, info->m1C, uint32_t(info->m20),
                              uint32_t(info->m24), uint32_t(info->m28), uint32_t(info->m2C), info->m30, info->m34,
                              info->m38, info->m3C, info->m3D, info->m44};
        text.clear();
        for (uint32_t v : w)
            text += (text.empty() ? "" : ".") + hex(v);
        if (frameInfo && std::string(tag) == "ss:")
            text += "/" + hex(info->m0C[0]) + "." + hex(info->m0C[1]) + "." + hex(info->m0C[2]);
    }
    (void)m2;
    gCalls.push_back(tag + hex(startableAddr(&actor)) + "," + hex(handleAddr(&handle)) + "," + hex(item) + "," + text);
    handle.sound = startResult == 0 && !empty ? newSound(item) : nullptr;
    return uint8_t(startResult);
}

// The DSP effects handed to a bus: the effect's block and its parameters (at +0x04 of the first music machine's).
bool TestLibrary::appendDspReverb(int32_t bus, albw::sound::DspReverb& effect, const albw::sound::DspReverbParameter* p) {
    const albw::sound::ReverbParams* rp = albw::sound::SoundSystem::sInstance->machine1->reverbParams;
    gCalls.push_back("fx5:" + hex(uint32_t(bus)) + "," + hex(addr(&effect)) + "," +
                     hex(p && rp && p == &rp->p ? addr(rp) + 4 : 0));
    return bus == 0 || bus == 1 ? fx[bus] : false;
}
bool TestLibrary::appendDspDelay(int32_t bus, albw::sound::DspDelay& effect, const albw::sound::DspDelayParameter* p) {
    const albw::sound::DelayParams* dp = albw::sound::SoundSystem::sInstance->machine1->delayParams;
    gCalls.push_back("fx6:" + hex(uint32_t(bus)) + "," + hex(addr(&effect)) + "," +
                     hex(p && dp && p == &dp->p ? addr(dp) + 4 : 0));
    return bus == 0 || bus == 1 ? fx[bus] : false;
}
// A sound player by its place in the test's players (startup_audioprep.py's PLAYERS).
void TestLibrary::stopAllSounds(albw::sound::SoundPlayer& player, int32_t frames) {
    gCalls.push_back("sa:" + hex(objtest::audioprep_image::kPlayers + 0x5C * uint32_t(&player - gPlayers.data())) + "," +
                     hex(uint32_t(frames)));
}
void TestLibrary::pauseAllSounds(albw::sound::SoundPlayer& player, bool pause, int32_t frames) {
    gCalls.push_back("pa:" + hex(uint32_t(&player - gPlayers.data())) + "," + hex(pause ? 1 : 0) + "," + hex(uint32_t(frames)));
}
uint32_t addrOf(const IDisposer* d) { return d ? d->objectAddress3ds : 0; }
// The heap a disposer belongs to, as the original reads it: 1 once the disposer is destroyed.
uint32_t heapOf(const IDisposer& d) { return d.destructed() ? 1 : addrOf(d.disposerHeap); }

std::string soundCmdAfter();
std::string soundActorsAfter();
std::string musicName(const std::string& spec);
// The ops on the sound entries, groups and sound objects (startup_soundcmd.py): false for any other op.
bool soundEntryOp(const std::string& op, const std::string& word, const std::string& text, std::string& answer,
                  std::string& blocks) {
    static const char* const kOps[] = {"ssp30",  "sapos",  "sobj",   "srecw", "sebyte", "sehold", "sebegin",
                                       "sring1", "segive", "setake", "sostart", "sostop", "soget", "soback",
                                       "sasnd",  "sname",  "srtake", "srdrop", "srcmd",  "sgmark", "sopause", "sounpause",
                                       "sostate", "sogone", "socount"};
    if (std::find(std::begin(kOps), std::end(kOps), op) == std::end(kOps))
        return false;
    namespace snd = albw::sound;
    snd::SoundSystem* sys = snd::SoundSystem::sInstance;
    std::stringstream in(text);
    std::string skip;
    in >> skip;
    std::vector<uint32_t> w;
    std::string name;
    if (op == "sasnd" || op == "sname") {   // the name is the second word, or the first
        unsigned long i = 0, r = 0;
        if (op == "sasnd")
            in >> std::hex >> i;
        in >> name >> std::hex >> r;
        w = {uint32_t(i), uint32_t(r)};
    } else {
        unsigned long v = 0;
        while (in >> std::hex >> v)
            w.push_back(uint32_t(v));
    }
    w.resize(std::max<std::size_t>(w.size(), 6), 0);
    auto entry = [&](uint32_t i) { return i == 0xFFFFFFFFu ? nullptr : sys->pool3C->entries.at(int32_t(i)); };
    auto object = [&](uint32_t i) { return sys->pool38->entries.at(int32_t(i)); };
    snd::Part10A464* rec = &sys->machine1->part78;
    snd::SoundHandle* m0 = &sys->machine2->machines.at(0)->handle;
    auto floatOf = [](uint32_t bits) {
        float v;
        std::memcpy(&v, &bits, 4);
        return v;
    };
    if (op == "ssp30") {   // the +0x38 and +0x3C of the sounds made from now on
        gLibrary.p30[0] = w[0];
        gLibrary.p30[1] = w[1];
        return true;
    }
    if (op == "sapos") {   // actor n's +0x3D0
        for (uint32_t i = 0; i < 3; ++i)
            gActors[w[0]]->m3D0[i] = floatOf(w[1 + i]);
        return true;
    }
    if (op == "sobj") {   // sound object n's float +0x40 or +0x44, or byte +0x48 to +0x4D
        snd::Entry109994* o = object(w[0]);
        if (w[1] == 0x40)
            o->m40 = floatOf(w[2]);
        else if (w[1] == 0x44)
            o->m44 = floatOf(w[2]);
        else
            (&o->m48)[w[1] - 0x48] = uint8_t(w[2]);
        return true;
    }
    if (op == "srecw") {   // the first machine's record's +0x14 or +0x20
        (w[0] == 0x14 ? rec->m14 : rec->m20) = w[1];
        return true;
    }
    if (op == "sebyte") {   // pool entry n's byte at +0x108 to +0x111
        snd::Entry109A64* e = entry(w[0]);
        uint8_t* bytes[] = {&e->m108, &e->m109, &e->m10A, &e->m10B, &e->m10C,
                            &e->m10D, &e->m10E, &e->m10F, &e->m110, &e->m111};
        *bytes[w[1] - 0x108] = uint8_t(w[2]);
        return true;
    }
    if (op == "sostate") {   // the pause state of the sound pool entry n holds
        gLibrary.pauseStates[entry(w[0])->handle->sound] = uint8_t(w[1]);
        return true;
    }
    if (op == "socount") {   // sound object n's count of sounds, its list left as it is
        object(w[0])->list28.count = int32_t(w[1]);
        return true;
    }
    if (op == "sogone") {   // pool entry n's handle holds none any more
        entry(w[0])->handle->sound = nullptr;
        return true;
    }
    if (op == "sehold") {   // 0x001E0090 on pool entry n through the ring
        answer = hex(entry(w[0])->hold(sys->ring40, w[1]) ? 1 : 0);
    } else if (op == "sebegin") {   // 0x001E035C on pool entry n through the ring
        answer = hex(entry(w[0])->begin(sys->ring40, w[1]) ? 1 : 0);
    } else if (op == "sring1") {   // the ring's start by id (0x0025BAE4): the entry's slot
        answer = slotText(slotOf(sys->pool3C->entries, sys->ring40->startById(w[0])));
    } else if (op == "segive") {   // 0x002DEAC8 with pool entry n
        sys->giveBackEntry(entry(w[0]));
    } else if (op == "setake") {   // 0x002DEB34: the entry's slot (alone)
        answer = slotText(slotOf(sys->pool3C->entries, sys->takeEntry()));
        return true;
    } else if (op == "sostart") {   // 0x00199C7C on sound object n with the id, the record (r), machine 0's handle (h)
        int32_t out = -1;           // and an answer word (o)
        snd::Entry109A64* e = object(w[0])->startSound(w[1], w[2] ? rec : nullptr, w[3] ? m0 : nullptr,
                                                         w[4] ? &out : nullptr);
        answer = slotText(slotOf(sys->pool3C->entries, e)) + ":" + hex(uint32_t(out));
    } else if (op == "sostop") {   // 0x0019A848 on sound object n
        object(w[0])->stopSounds();
    } else if (op == "sopause") {   // 0x0019A778 on sound object n
        snd::pauseSounds(*object(w[0]));
    } else if (op == "sounpause") {   // 0x0019A9DC on sound object n
        snd::unpauseSounds(*object(w[0]));
    } else if (op == "soget") {   // 0x00297674 with actor n (none for ffffffff): the object's slot
        answer = slotText(slotOf(sys->pool38->entries, sys->takeSoundObject(w[0] == 0xFFFFFFFFu ? nullptr
                                                                                              : gActors[w[0]].get())));
        return true;   // alone
    } else if (op == "soback") {   // 0x00297574 with sound object n
        sys->giveBackSoundObject(object(w[0]));
    } else if (op == "sasnd") {   // 0x001507D8 on actor n with the name and the record (r 1) or none
        const std::string text2 = musicName(name);
        answer = hex(snd::startActorSound(gActors[w[0]].get(), sead::SafeString(text2.c_str()), w[1] ? rec : nullptr)
                         ? 1 : 0);
    } else if (op == "sname") {   // 0x00587B50 with the name and the record (r 1) or none
        const std::string text2 = musicName(name);
        answer = hex(snd::SoundSystem::holdNamed(sys, sead::SafeString(text2.c_str()), w[1] ? rec : nullptr) ? 1 : 0);
    } else if (op == "srtake") {   // 0x0025B6A8 on the first machine's record with pool entry n (none: ffffffff)
        rec->take(entry(w[0]));
    } else if (op == "srdrop") {   // 0x0025B70C on the record
        rec->drop();
    } else if (op == "srcmd") {   // 0x0025B74C on the record with v
        rec->command0B(int8_t(uint8_t(w[0])));
    } else {   // 'sgmark': 0x003223B8 on group n with the bits
        sys->pool48->entries.at(int32_t(w[0]))->mark(w[1]);
    }
    (void)word;
    blocks = soundCmdAfter();
    return true;
}
// What a scene change writes that soundCmdAfter leaves out (startup_soundcmd.py's scene_after()).
std::string sceneSoundAfter() {
    namespace snd = albw::sound;
    snd::SoundSystem* sys = snd::SoundSystem::sInstance;
    objtest::BlockImage image;
    const uint32_t sa = sead::Heap::address3ds(sys);
    for (uint32_t i = 0; i < 4; ++i)
        image.at(sa + 0x10).u32(4 * i, uint32_t(sys->m10[i]));
    for (uint32_t i = 0; i < 7; ++i)
        image.at(sa + 0x78).u8(i, sys->m78[i]);
    image.at(sa + 0x81).u8(0, sys->m78[9]);
    const snd::MusicMachine1* m1 = sys->machine1;
    image.at(addr(m1)).u32(0, m1->state.count);
    image.at(addr(m1)).u8(4, uint8_t(m1->state.current));
    image.at(addr(m1)).u8(5, uint8_t(m1->state.previous));
    for (uint32_t i = 0; i < 4; ++i)
        image.at(addr(m1) + 0x44).u32(4 * i, uint32_t(m1->m44[i]));
    image.at(addr(m1) + 0xD8).u8(0, m1->mD8);
    image.at(addr(m1) + 0xD8).u8(1, m1->mD9);
    image.at(addr(m1) + 0xD8).u8(2, m1->mDA);
    image.at(addr(m1) + 0xD8).u8(3, m1->mDB);
    image.at(addr(sys->ring40) + 0x84).u8(0, sys->ring40->m84);
    image.at(addr(sys->ring40) + 0x84).u8(1, sys->ring40->m85);
    const auto& objects = sys->pool38->entries;
    for (int32_t i = 0; i < objects.size(); ++i)
        image.at(slotAddr(objects, i) + 0x4A).u8(0, objects.at(i)->m4A);
    std::ostringstream printed;
    image.print(printed);
    return printed.str();
}

#include "sound_frame_ops.h"
#include "sound_end_ops.h"
#include "world_sound_ops.h"
#include "placed_sound_ops.h"
#include "sound_play_ops.h"

// The ops on the sound at a scene change and the buttons' sounds (startup_soundcmd.py's SCENE_OPS).
bool sceneSoundOp(const std::string& op, const std::string& text, std::string& answer, std::string& blocks) {
    static const char* const kOps[] = {"snext", "slevels", "slevel", "sstart", "schange", "sm1st", "sinfo3", "sbutton",
                                       "spstop", "sobjs", "sering", "slcount", "srstart", "shas", "sfmt", "smto", "sguard",
                                       "schk", "sfind"};
    if (std::find(std::begin(kOps), std::end(kOps), op) == std::end(kOps))
        return false;
    namespace snd = albw::sound;
    snd::SoundSystem* sys = snd::SoundSystem::sInstance;
    std::stringstream in(text);
    std::string skip, name;
    in >> skip;
    if (op == "sguard")
        return true;
    if (op == "schk") {   // 0x00584B1C with the actor of slot k
        uint32_t k = 0;
        in >> std::hex >> k;
        answer = albw::Object0070B728::sInstance->checkActor(gSlots.at(k)) ? "1" : "0";
        return true;
    }
    if (op == "sfind") {   // 0x0052FCA4 from d slots past the first
        int d = 0;
        in >> d;
        albw::Actor** const found = gWorld.findIf(gWorld.begin + d, albw::ActorKindIs(0));
        answer = std::to_string(found - gWorld.begin);
        return true;
    }
    if (op == "shas") {   // 0x005471AC asked for the name, '-' for none
        in >> name;
        const std::string asked = name == "-" ? "" : musicName(name);
        answer = sys->soundLabelHas(sead::SafeString(asked.c_str())) ? "1" : "0";
        return true;
    }
    if (op == "sfmt") {   // 0x004994B0 ('p') or 0x0049940C ('a') on a string holding n letters, the text its format
        std::string kind, format;
        uint32_t size = 0, held = 0;
        in >> kind >> std::hex >> size >> held >> format;
        std::vector<char> chars(size, 0);
        std::memset(chars.data(), 'q', held);
        sead::FixedSafeString<2> own;
        sead::BufferedSafeString out(own);
        out.buffer = chars.data();
        out.size = int32_t(size);
        int32_t got = 0;
        if (kind == "a")
            got = out.appendWithFormat(format.c_str());
        else
            out.format(format.c_str());
        const std::string made(chars.data(), strnlen(chars.data(), size));
        answer = hex(uint32_t(got)) + "," + hex(uint32_t(made.size())) + "," +
                 made.substr(made.size() > 40 ? made.size() - 40 : 0);
        return true;
    }
    if (op == "smto") {   // a change of state made up (made_up_change.h) on one of the sound's machines
        unsigned m = 0, a = 0, b = 0;
        std::string how;
        in >> m >> std::hex >> a >> b >> how;
        auto change = [&](auto& machine, const std::function<void()>& call) {
            objtest::first_ops::changeMadeUp(machine, int8_t(a), int8_t(b), how, call);
            answer = hex(machine.count) + "," + hex(uint8_t(machine.current)) + "," + hex(uint8_t(machine.previous)) +
                     objtest::first_ops::gNotes;
        };
        if (m == 1)
            change(sys->machine1->state, {});
        else if (m == 2)
            change(sys->machine2->state, {});
        else if (m == 3)
            change(sys->machine2->machines.at(0)->state, {});
        else
            change(gCredX.state, [] { gCredX.leaveState3(); });
        return true;
    }
    if (op == "sbutton")
        in >> name;
    std::vector<uint32_t> w;
    for (unsigned long v = 0; in >> std::hex >> v;)
        w.push_back(uint32_t(v));
    w.resize(6, 0);
    if (op == "snext") {   // the scene's next room: kind and number
        albw::Object00709DF8::sInstance->next.kind = int8_t(uint8_t(w[0]));
        albw::Object00709DF8::sInstance->next.number = int32_t(w[1]);
        return true;
    }
    if (op == "slevels") {
        for (uint32_t i = 0; i < 4; ++i)
            sys->m10[i] = int32_t(w[i]);
        return true;
    }
    if (op == "sm1st") {
        sys->machine1->state.current = int8_t(uint8_t(w[0]));
        return true;
    }
    if (op == "sinfo3") {
        gLibrary.info3D = int32_t(w[0]);
        return true;
    }
    if (op == "sobjs") {
        sys->pool38->entries.ptrNum = int32_t(w[0]);
        return true;
    }
    if (op == "slcount") {
        (w[0] < 5 ? sys->machine2->lists[w[0]].count : sys->pool3C->list24.count) = int32_t(w[1]);
        return true;
    }
    if (op == "sering") {
        sead::ListNode& node = sys->pool3C->entries.at(int32_t(w[0]))->node00;
        node.prev = w[1] ? &node : nullptr;
        node.next = w[2] ? &node : nullptr;
        return true;
    }
    if (op == "srstart")
        answer = slotText(slotOf(sys->pool3C->entries, snd::Ring106FC4::start(sys->ring40, w[0])));
    else if (op == "spstop")
        sys->pool3C->stopForScene(int32_t(w[0]));
    else if (op == "slevel")
        sys->loadHeapLevel(int32_t(w[0]));
    else if (op == "sstart")
        sys->loadHeapStart();
    else if (op == "schange")
        snd::SoundSystem::sceneAsked(sys);
    else {   // sbutton name what x parent record
        alignas(nw::lyt::Pane) static unsigned char paneAt[2][sizeof(nw::lyt::Pane)];
        std::memset(paneAt, 0, sizeof(paneAt));
        nw::lyt::Pane* pane = reinterpret_cast<nw::lyt::Pane*>(paneAt[0]);
        nw::lyt::Pane* above = reinterpret_cast<nw::lyt::Pane*>(paneAt[1]);
        std::memcpy(&pane->translate[0], &w[1], 4);
        std::memcpy(&above->translate[0], &w[2], 4);
        nw::lyt::GameLayout layout;
        albw::LayoutHolder holder;
        pane->parent = w[0] >= 5 ? above : nullptr;
        layout.rootPane = w[0] >= 4 ? pane : nullptr;
        holder.layout = w[0] >= 3 ? &layout : nullptr;
        const std::string full = musicName(name);
        answer = hex(snd::SoundSystem::startOn(sys, sead::SafeString(full.c_str()), w[0] >= 2 ? &holder : nullptr,
                                               w[3] ? &sys->machine1->part78 : nullptr) ? 1 : 0);
    }
    blocks = soundCmdAfter() + " " + sceneSoundAfter();
    return true;
}

// The pool entries in use (the +0x3C pool's second list): their words as blocks (startup_soundcmd.py's
// entries_after()), and the sound objects' parts' positions.
void soundEntriesAfter(objtest::BlockImage& image) {
    albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
    const auto& es = sys->pool3C->entries;
    for (sead::ListNode* n = sys->pool3C->list24.startEnd.next; n != &sys->pool3C->list24.startEnd; n = n->next) {
        const albw::sound::Entry109A64* e = static_cast<sead::TListNode<albw::sound::Entry109A64>*>(n)->data;
        const uint32_t ea = slotAddr(es, slotOf(es, e));
        image.at(ea + 0x30).u8(0, e->m30);
        image.at(ea + 0x34).u32(0, e->m34);
        image.at(ea + 0x40).u32(0, e->m40);
        auto w = image.at(ea + 0xE0);
        const uint32_t words[] = {uint32_t(e->mE0), uint32_t(e->mE4), e->mE8, e->mEC, e->mF0, e->mF4, e->mF8, e->mFC};
        for (uint32_t i = 0; i < 8; ++i)
            w.u32(4 * i, words[i]);
        w.f32(0x20, e->m100);
        w.f32(0x24, e->m104);
        const uint8_t bytes[] = {e->m108, e->m109, e->m10A, e->m10B, e->m10C, e->m10D, e->m10E, e->m10F, e->m110, e->m111};
        for (uint32_t i = 0; i < 10; ++i)
            w.u8(0x28 + i, bytes[i]);
        auto f = image.at(ea + 0x118);
        f.f32(0, e->m118);
        for (uint32_t i = 0; i < 6; ++i)
            f.f32(4 + 4 * i, e->m11C[i]);
        f.f32(0x1C, e->m134);
        for (int32_t i = 0; i < e->ramps.ptrNum && i < 5; ++i) {   // its first five ramps
            const albw::sound::Ramp* r = e->ramps.at(i);
            auto rw = image.at(sead::Heap::address3ds(e->ramps.work) + uint32_t(i) * albw::sound::Ramp::k3dsSize + 4);
            rw.f32(0, r->value);
            rw.f32(4, r->target);
            rw.f32(8, r->step);
            rw.u32(0xC, r->frames);
        }
    }
    for (sead::ListNode* n = sys->pool38->list24.startEnd.next; n != &sys->pool38->list24.startEnd; n = n->next) {
        const albw::sound::Entry109994* o = albw::sound::Entry109994::objectOf(n);
        if (!o->part)
            continue;
        auto w = image.at(addr(o->part) + 4 + 0x68);
        for (uint32_t i = 0; i < 6; ++i)
            w.f32(4 * i, o->part->part.m68[i]);
        w.u8(0x18, o->part->part.m80);
    }
}
// No list in the summaries holds more nodes than all the pools together: a longer walk is a list that loops (a node
// pushed while still in it), a bug in the case. It ends the program (exit 95) instead of growing without end.
void walkBound(int& steps) {
    if (++steps > 0x1000) {
        std::fprintf(stderr, "startup_cli: a list in the sound summary loops\n");
        std::exit(95);
    }
}
// The lists of the entries, groups, sound objects and actors, as startup_soundcmd.py's entries_summary() gives them.
std::string soundEntriesSummary() {
    int steps = 0;   // walkBound: every list walk below
    albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
    const auto& es = sys->pool3C->entries;
    const auto& gs = sys->pool48->entries;
    const auto& os = sys->pool38->entries;
    auto members = [&steps, &es](const sead::ListImpl& l, int32_t) {   // each node is one of an entry's
        std::string out;
        for (sead::ListNode* n = l.startEnd.next; n != &l.startEnd; n = n->next) {
            walkBound(steps);
            const albw::sound::Entry109A64* e = static_cast<sead::TListNode<albw::sound::Entry109A64>*>(n)->data;
            out += (out.empty() ? "" : ".") + slotText(slotOf(es, e));
        }
        return out;
    };
    std::string out = " P=";
    bool first = true;
    for (sead::ListNode* n = sys->pool3C->list24.startEnd.next; n != &sys->pool3C->list24.startEnd; n = n->next) {
            walkBound(steps);
        const albw::sound::Entry109A64* e = static_cast<sead::TListNode<albw::sound::Entry109A64>*>(n)->data;
        const std::string handle = !e->handle ? "-" : e->handle == &e->handle20 ? "i" : hex(handleAddr(e->handle));
        const std::string record = !e->record ? "-" : e->record == &sys->machine1->part78 ? "m" : "x";
        out += (first ? "" : ",") + slotText(slotOf(es, e)) + ":" + soundText(e->handle ? e->handle->sound : nullptr) +
               ":" + handle + ":" + (e->owner ? "o" + slotText(slotOf(os, e->owner)) : "-") + ":" + record + ":" +
               hex(startableAddr(e->actor));
        first = false;
    }
    out += " G=";
    first = true;
    for (sead::ListNode* n = sys->pool48->list24.startEnd.next; n != &sys->pool48->list24.startEnd; n = n->next) {
            walkBound(steps);
        const albw::sound::Entry10A4CC* g = albw::sound::Entry10A4CC::entryOf(n);
        out += (first ? "" : ",") + slotText(slotOf(gs, g)) + ":" + hex(g->m18) + ":" + hex(uint32_t(g->m24)) + ":" +
               hex(uint32_t(g->m28)) + ":" + hex(g->m2C) + ":" + hex(g->m2E) + ":" +
               members(g->list08, g->list08.offset);
        first = false;
    }
    out += " K=" + (sys->pool48->list34 ? members(*sys->pool48->list34, sys->pool48->list34->offset) : "-");
    out += " Q=" + (sys->list44 ? members(*sys->list44, sys->list44->offset) : "-");
    out += " O=";
    first = true;
    for (sead::ListNode* n = sys->pool38->list24.startEnd.next; n != &sys->pool38->list24.startEnd; n = n->next) {
            walkBound(steps);
        const albw::sound::Entry109994* o = albw::sound::Entry109994::objectOf(n);
        out += (first ? "" : ",") + slotText(slotOf(os, o)) + ":" + hex(o->m38) + ":" + hex(uint32_t(o->m3C)) + ":" +
               hex(o->m48) + "." + hex(o->m49) + "." + hex(o->m4A) + "." + hex(o->m4B) + "." + hex(o->m4C) + "." +
               hex(o->m4D) + ":" + members(o->list28, int32_t(o->m34));
        first = false;
    }
    out += " A=";
    first = true;
    for (std::size_t i = 0; i < gActors.size(); ++i) {
        const albw::Actor* a = gActors[i].get();
        if (!a)
            continue;
        std::string objs;
        for (sead::ListNode* n = a->list3F8.startEnd.next; n != &a->list3F8.startEnd; n = n->next) {
            walkBound(steps);
            const albw::sound::Entry109994* o = static_cast<sead::TListNode<albw::sound::Entry109994>*>(n)->data;
            objs += (objs.empty() ? "" : ".") + slotText(slotOf(os, o));
        }
        out += (first ? "" : ",") + hex(uint32_t(i)) + ":" + slotText(slotOf(os, a->sound3F4)) + ":" + objs;
        first = false;
    }
    const albw::sound::Part10A464& rec = sys->machine1->part78;
    out += " M=" + slotText(slotOf(es, rec.entry)) + ":" + hex(rec.m14);
    return out;
}
// startup_soundcmd.py's after(): the words a command may change, as blocks, and the handles and lists in the calls.
// What 0x00296ACC may change, as startup_soundcmd.py's actors_after lists it.
std::string soundActorsAfter() {
    namespace snd = albw::sound;
    const snd::SoundSystem* sys = snd::SoundSystem::sInstance;
    objtest::BlockImage image;
    auto at = [](const void* p) { return sead::Heap::address3ds(p); };
    auto actor = [&](uint32_t a, const snd::Part10C428& p) {
        image.at(a + 4).u32(0, p.archive ? at(p.archive) + 4 : 0);
        for (uint32_t i = 0; i < 4; ++i)
            image.at(a + 8 + 0x10 * i + 0xC).u32(0, p.parts[i].m0C);
        const objtest::BlockImage::Writer w = image.at(a + 0x54);
        w.u8(0, p.m54);
        w.u8(1, p.m55);
    };
    auto player = [&](const snd::SoundPlayer* p) {
        return p ? objtest::soundprep_image::kPlayers + 0x5C * uint32_t(p - gPlayers.data()) : 0u;
    };
    const auto& objects = sys->pool38->entries;
    for (int32_t i = 0; i < objects.size(); ++i) {
        const snd::Part10C484& c = objects.at(i)->part->part;
        const uint32_t a = at(objects.at(i)->part) + 4;
        actor(a, c);
        const objtest::BlockImage::Writer w = image.at(a + 0x5C);
        w.u32(0, c.manager ? at(c.manager) : 0);
        w.u32(4, c.player ? at(c.player) + 4 : 0);
        const objtest::BlockImage::Writer b = image.at(a + 0x81);
        b.u8(0, c.m81);
        b.u8(1, c.m82);
    }
    const uint32_t ring = at(sys->ring40);
    actor(ring, *sys->ring40);
    image.at(ring + 0x7C).u32(0, uint32_t(sys->ring40->m7C));
    const snd::MusicMachine2* m2 = sys->machine2;
    const uint32_t ma = at(m2);
    actor(ma + 0x64, m2->part64);
    const objtest::BlockImage::Writer p = image.at(ma + 0xBC);
    p.u32(0, player(m2->player0));
    p.u32(4, player(m2->player1));
    const objtest::BlockImage::Writer ids = image.at(ma + 0x194);
    ids.u32(0, uint32_t(m2->m18C[2]));
    ids.u32(4, uint32_t(m2->m18C[3]));
    std::ostringstream line;
    image.print(line);
    return line.str();
}

std::string soundCmdAfter() {
    albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
    objtest::BlockImage image;
    const uint32_t sa = sead::Heap::address3ds(sys);
    image.at(sa + 0x74).u16(0, sys->m74);
    image.at(sa + 0x74).u16(2, sys->m76);
    image.at(sa + 0x7F).u8(0, sys->m78[7]);
    image.at(sa + 0x7F).u8(1, sys->m78[8]);
    albw::sound::MusicMachine2* m2 = sys->machine2;
    const auto& ms = m2->machines;
    const uint32_t slots = sead::Heap::address3ds(ms.work);
    std::string handles;
    for (int32_t i = 0; i < ms.ptrNum; ++i) {
        const albw::sound::MusicMachine3* x = ms.at(i);
        const uint32_t xa = slots + uint32_t(i) * albw::sound::MusicMachine3::k3dsSize;
        image.at(xa + 0x10).u8(0, x->startResult);
        image.at(xa + 0x14).u32(0, x->state.count);
        image.at(xa + 0x14).u8(4, uint8_t(x->state.current));
        image.at(xa + 0x14).u8(5, uint8_t(x->state.previous));
        auto w = image.at(xa + 0x38);
        w.u32(0, x->m38);
        w.u32(4, x->m3C);
        w.u32(8, uint32_t(x->m40));
        for (uint32_t i = 0; i < 7; ++i)
            w.u32(0xC + 4 * i, x->m44[i]);
        w.u16(0x28, x->m60);
        w.u16(0x2A, x->m62);
        for (uint32_t i = 0; i < 9; ++i)
            w.u8(0x2C + i, x->m64[i]);
        handles += (i ? "," : "") + soundText(x->handle.sound);
    }
    soundEntriesAfter(image);
    for (int32_t i = 1; i < 3; ++i) {
        const albw::sound::Node10B7D8* node = m2->nodes.at(i);
        const uint32_t na = sead::Heap::address3ds(m2->nodes.work) + uint32_t(i) * albw::sound::Node10B7D8::k3dsSize;
        image.at(na + 4).f32(0, node->value);
        image.at(na + 4).f32(4, node->target);
        image.at(na + 4).f32(8, node->step);
        image.at(na + 4).u32(0xC, node->frames);
    }
    image.at(addr(m2) + 0x128).u32(0, m2->m128);
    image.at(addr(m2) + 0x1A8).u32(0, m2->m1A8);
    image.at(addr(m2) + 0xC4).u32(0, m2->state.count);
    image.at(addr(m2) + 0xC4).u8(4, uint8_t(m2->state.current));
    image.at(addr(m2) + 0xC4).u8(5, uint8_t(m2->state.previous));
    image.at(addr(m2) + 0x1A4).u8(0, m2->m1A4);
    image.at(addr(m2) + 0x1A4).u8(1, m2->m1A5);
    auto ramp = [&image](const albw::sound::Ramp* r, uint32_t at) {
        image.at(at + 4).f32(0, r->value);
        image.at(at + 4).f32(4, r->target);
        image.at(at + 4).f32(8, r->step);
        image.at(at + 4).u32(0xC, r->frames);
    };
    if (m2->ramps.ptrNum > 1)
        ramp(m2->ramps.at(1), sead::Heap::address3ds(m2->ramps.work) + albw::sound::Ramp::k3dsSize);
    const auto& volumes = sys->part24->volumes;
    for (int32_t i : {4, 8, 9, 10})
        if (i < volumes.ptrNum)
            ramp(volumes.at(i), sead::Heap::address3ds(volumes.work) + uint32_t(i) * albw::sound::Ramp::k3dsSize);
    if (m2->ramps.ptrNum > 2)
        ramp(m2->ramps.at(2), sead::Heap::address3ds(m2->ramps.work) + 2 * albw::sound::Ramp::k3dsSize);
    const uint32_t pa = addr(sys->pool38);
    ramp(&sys->pool38->ramp5C, pa + 0x5C);
    ramp(&sys->pool38->ramp74, pa + 0x74);
    image.at(pa + 0x8C).f32(0, sys->pool38->m8C);
    image.at(pa + 0x8C).f32(4, sys->pool38->m90);
    const albw::sound::Part109D78* part18 = sys->part34->part18;
    const uint32_t qa = addr(part18);
    ramp(&part18->ramp, qa + 0x28);
    image.at(qa + 0x40).f32(0, part18->m40);
    image.at(qa + 0x40).f32(4, part18->m44);
    const albw::sound::MusicMachine1* m1 = sys->machine1;
    image.at(addr(m1) + 0x54).u32(0, m1->m54);
    for (uint32_t i = 0; i < 3; ++i)
        image.at(addr(m1) + 0x54).u32(4 + 4 * i, m1->m58[i]);
    if (const albw::Object0070B728* save = albw::Object0070B728::sInstance)
        for (uint32_t i = 0; i < 32; ++i)
            image.at(kSave + 0x48).u32(4 * i, save->flags[i]);
    if (albw::Object00709DF8::sInstance && albw::Object00709DF8::sInstance->m14) {
        image.at(kCredX + 0x10).u32(0, gCredX.state.count);
        image.at(kCredX + 0x10).u8(4, uint8_t(gCredX.state.current));
        image.at(kCredX + 0x10).u8(5, uint8_t(gCredX.state.previous));
    }
    std::string summary = "sc:h" + handles;
    for (uint32_t l = 0; l < 5; ++l) {
        summary += " L" + std::to_string(l) + "=";
        bool first = true;
        for (sead::ListNode* p = m2->lists[l].startEnd.next; p != &m2->lists[l].startEnd; p = p->next)
            for (int32_t i = 0; i < ms.ptrNum; ++i)
                if (&ms.at(i)->node == p) {
                    summary += (first ? "" : ",") + hex(uint32_t(i));
                    first = false;
                }
    }
    summary += " R=";
    sead::ListImpl& ring = sys->ring40->list58;
    for (sead::ListNode* p = ring.startEnd.next; p != &ring.startEnd; p = p->next) {
        const albw::sound::Entry109A64* e = albw::sound::Ring106FC4::entryOf(p);
        summary += (p == ring.startEnd.next ? "" : ",") + slotText(slotOf(sys->pool3C->entries, e)) + ":" +
                   soundText(e->handle->sound);
    }
    summary += soundEntriesSummary();
    gCalls.push_back(summary);
    std::ostringstream printed;
    image.print(printed);
    return printed.str();
}
// '@n' in a name: the n'th (hex) music name of the table at 0x00711EB0.
std::string musicName(const std::string& spec) {
    std::string out;
    for (std::size_t i = 0; i < spec.size(); ++i) {
        if (spec[i] == '@' && i + 1 < spec.size()) {
            out += albw::gameTables().musicNames[std::strtoul(spec.substr(i + 1, 1).c_str(), nullptr, 16)];
            ++i;
        } else if (spec[i] == '&' && i + 2 < spec.size()) {
            out += albw::gameTables().roomFieldNames[std::strtoul(spec.substr(i + 1, 2).c_str(), nullptr, 16)];
            i += 2;
        } else if (spec[i] == '$' && i + 1 < spec.size()) {
            out += albw::gameTables().roomTexts[std::strtoul(spec.substr(i + 1, 1).c_str(), nullptr, 16)];
            ++i;
        } else if (spec[i] == '#' && i + 1 < spec.size()) {
            out += albw::gameTables().machine2Names[std::strtoul(spec.substr(i + 1, 1).c_str(), nullptr, 16)];
            ++i;
        } else if (spec[i] == '!') {
            out += albw::gameTables().machine2Text;
        } else if (spec[i] == '%' && i + 1 < spec.size()) {
            out += albw::gameTables().machine1Texts[std::strtoul(spec.substr(i + 1, 1).c_str(), nullptr, 16)];
            ++i;
        } else if (spec[i] == '^' && i + 1 < spec.size()) {
            out += albw::gameTables().fieldSounds[std::strtoul(spec.substr(i + 1, 1).c_str(), nullptr, 16)];
            ++i;
        } else {
            out += spec[i];
        }
    }
    return out;
}

// The host's answers, logged in the order the game asks.
uint64_t tick() {
    gTick += albw::sdk::kStandInTickStep;
    gCalls.push_back("tick" + hex(gTick));
    return gTick;
}
// The running thread's id: the main thread's as the case gives it; a started thread's as the stand-in numbers it.
uint32_t threadIdOfHandle(uint32_t handle) { return albw::sdk::kStandInThreadId + (handle - albw::sdk::kStandInThreadHandleBase); }
uint32_t threadId() {
    gCalls.push_back("id");
    const uint32_t handle = albw::sdk::kernel::currentThreadHandle();
    return handle ? threadIdOfHandle(handle) : gThreadId;
}
int32_t priority() {
    gCalls.push_back("prio");
    return gPriority;
}
// The thread start: recorded as the original's hook (startup_run.py) records it, and answered as the stand-in does.
uint32_t startThread(const albw::sdk::ThreadStart& start) {
    static uint32_t started = 0;
    ++started;
    gCalls.push_back("thr" + hex(start.entry == &sead::Thread::threadEntry ? 0x0049BBCCu : 0u) + "," +
                     hex(addr(start.argument)) + "," + hex(start.stackTop3ds) + "," + hex(uint32_t(start.priority)) +
                     "," + hex(uint32_t(start.idealProcessor)));
    return albw::sdk::kStandInThreadHandleBase + started;
}
uint32_t threadIdOf(uint32_t handle) {
    gCalls.push_back("tid" + hex(threadIdOfHandle(handle)));
    return threadIdOfHandle(handle);
}
void AllocLog::allocated(uint32_t type, uint32_t kind, uint32_t id, uint32_t size, uint32_t answer) {
    gCalls.push_back("a" + hex(type) + "," + hex(kind) + "," + hex(id) + "," + hex(size) + "=" + hex(answer));
}
void AllocLog::freed(uint32_t type, uint32_t kind, uint32_t id, uint32_t address) {
    gCalls.push_back("f" + hex(type) + "," + hex(kind) + "," + hex(id) + "," + hex(address));
}
AllocLog gAllocLog;

void fsInit() { gCalls.push_back("fsinit"); }
uint32_t romSize(int32_t f, int32_t d, bool cache) {
    gCalls.push_back("romsize" + hex(uint32_t(f)) + "," + hex(uint32_t(d)) + "," + hex(cache ? 1 : 0));
    return gRomSize;
}
int32_t mountRom(int32_t f, int32_t d, void* work, uint32_t size, bool cache) {
    gCalls.push_back("mount" + hex(uint32_t(f)) + "," + hex(uint32_t(d)) + "," + hex(addr(work)) + "," + hex(size) +
                     "," + hex(cache ? 1 : 0));
    return 0;
}

std::string blockList(const sead::ListImpl& list) {
    std::string out;
    const sead::ListNode* prev = list.end();
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        if (node->prev != prev)
            out += (out.empty() ? "" : "/") + std::string("badprev");
        const auto* b = static_cast<const sead::ExpHeapMemBlock*>(node);
        out += (out.empty() ? "" : "/") + hex(b->address) + "," + hex(b->size) + "," + hex(b->offset);
        prev = node;
    }
    return out;
}

template <class T>
std::string addressList(const sead::ListImpl& list) {
    std::string out;
    const sead::ListNode* prev = list.end();
    for (const sead::ListNode* node = list.front(); node != list.end(); node = node->next) {
        if (node->prev != prev)
            out += (out.empty() ? "" : "/") + std::string("badprev");
        out += (out.empty() ? "" : "/") + hex(static_cast<const sead::TListNode<T>*>(node)->data->objectAddress3ds);
        prev = node;
    }
    return out;
}

std::string heapLine(const Heap* h) {
    std::string own;   // a frame heap's two ends, or an ExpHeap's lists
    if (const auto* f = dynamic_cast<const sead::FrameHeap*>(h)) {
        own = ":Z" + hex(f->head) + "," + hex(f->tail);
    } else if (const auto* u = dynamic_cast<const sead::UnitHeap*>(h)) {   // its words, and its free units from the first
        own = ":N" + hex(u->unitSize) + "," + hex(u->firstUnit) + "," + hex(u->unitBytes) + "," + hex(u->freeBytes) + ":";
        for (auto at = u->freeUnits.rbegin(); at != u->freeUnits.rend(); ++at)
            own += (at == u->freeUnits.rbegin() ? "" : "/") + hex(*at);
    } else {
        const auto* e = static_cast<const ExpHeap*>(h);
        own = ":" + hex(uint32_t(e->freeList.count)) + ":" + hex(uint32_t(e->useList.count)) + ":F" +
              blockList(e->freeList) + ":U" + blockList(e->useList);
    }
    return std::string(h->name) + "@" + hex(h->objectAddress3ds) + ":" + hex(h->start) + ":" + hex(h->size) + own + ":K" + hex(uint32_t(h->children.count)) + "," +
           addressList<Heap>(h->children) + ":D" + hex(uint32_t(h->disposers.count)) + "," +
           addressList<IDisposer>(h->disposers) + ":" + hex(addrOf(h->disposerHeap)) + ":" +
           hex(addrOf(h->cs.disposerHeap)) + ":" + hex(h->flag);
}

void tree(const Heap* h, std::vector<std::string>& out) {
    out.push_back(heapLine(h));
    for (const sead::ListNode* n = h->children.front(); n != h->children.end(); n = n->next)
        tree(static_cast<const sead::TListNode<Heap>*>(n)->data, out);
}

std::string array(const sead::HeapArray& a) {
    std::string out = std::to_string(a.count) + ":";
    for (int32_t i = 0; i < a.count && i < 8; ++i)
        out += (i ? "," : "") + hex(addrOf(a.items[i]));
    return out;
}

std::string str(const char* s) { return s; }

std::string threads() {
    const sead::ThreadMgr* m = sead::ThreadMgr::sInstance;
    if (!m)
        return "T-";
    std::string out = "T" + hex(addr(m)) + "," + hex(addrOf(sead::ThreadMgr::sSingletonDisposer_)) + "," +
                      hex(addrOf(m->singletonDisposer.disposerHeap)) + "," + hex(uint32_t(m->threads.count)) + "," +
                      hex(addrOf(m->mainThread)) + "," + hex(addrOf(m->getCurrentThread()));
    const sead::MainThread* t = m->mainThread;
    if (t)
        out += " M" + hex(t->objectAddress3ds) + "," + hex(addrOf(t->disposerHeap)) + "," + str(t->name.cstr()) +
               "," + hex(addr(t->messageQueue.buffer)) + "," + hex(t->messageQueue.queue.capacity) + "," +
               hex(t->stackSize) + "," + hex(t->listNode.prev ? 1u : 0u) + "," + hex(t->listNode.next ? 1u : 0u) + "," + hex(addrOf(t->listNode.data)) + "," + hex(t->listNode.list ? 1u : 0u) +
               "," + hex(addrOf(t->currentHeap)) + "," + hex(t->m6C) + "," + hex(uint32_t(t->m70)) + "," +
               hex(t->threadId) + "," + hex(t->m78) + "," + hex(t->osThread) + "," + hex(t->stack3ds) + "," +
               hex(uint32_t(t->priority)) + "," + hex(uint32_t(t->m88));
    return out;
}

std::string random() {
    const sead::GlobalRandom* r = sead::GlobalRandom::sInstance;
    std::string out = "R" + hex(addr(r)) + "," + hex(addrOf(sead::GlobalRandom::sSingletonDisposer_));
    if (r)
        out += "," + hex(heapOf(r->singletonDisposer)) + "," + hex(r->state[0]) + "," +
               hex(r->state[1]) + "," + hex(r->state[2]) + "," + hex(r->state[3]);
    return out;
}

std::string resources() {
    const sead::ResourceMgr* m = sead::ResourceMgr::sInstance;
    std::string out = "S" + hex(addr(m)) + "," + hex(addrOf(sead::ResourceMgr::sSingletonDisposer_));
    if (!m)
        return out;
    out += "," + hex(addrOf(m->singletonDisposer.disposerHeap)) + "," + hex(uint32_t(m->factories.count)) + "," +
           addressList<sead::ResourceFactory>(m->factories) + "," + hex(uint32_t(m->list1C.count)) + "," +
           hex(uint32_t(m->decompressors.count)) + "," + hex(addrOf(m->defaultFactory));
    for (const sead::ListNode* n = m->factories.front(); n != m->factories.end(); n = n->next) {
        const auto* node = static_cast<const sead::TListMember<sead::ResourceFactory>*>(n);
        const sead::ResourceFactory* f = node->data;
        out += " f" + hex(f->objectAddress3ds) + "," + hex(addrOf(f->disposerHeap)) + ",'" + f->ext.cstr() + "'," +
               hex(node->list == &m->factories ? addr(m) + 0x10 : 1);
    }
    return out;
}

std::string device(const sead::FileDevice* d, const sead::FileDeviceMgr* m, uint32_t m50, uint32_t m54) {
    return " d" + hex(d->objectAddress3ds) + "," + hex(addrOf(d->disposerHeap)) + ",'" + d->driveName.cstr() + "'," +
           hex(d->permission) + "," +
           hex(d->listNode.list ? (d->listNode.list == &m->devices ? addr(m) + 0x10 : 1) : 0) + "," + hex(m50) + "," +
           hex(m54);
}

std::string devices() {
    const sead::FileDeviceMgr* m = sead::FileDeviceMgr::sInstance;
    std::string out = "D" + hex(addr(m)) + "," + hex(addrOf(sead::FileDeviceMgr::sSingletonDisposer_));
    if (!m)
        return out;
    out += "," + hex(addrOf(m->singletonDisposer.disposerHeap)) + "," + hex(uint32_t(m->devices.count)) + "," +
           addressList<sead::FileDevice>(m->devices) + "," + hex(addrOf(m->defaultDevice)) + "," +
           hex(addrOf(m->mainDevice)) + "," + hex(addr(m->romWorkMemory));
    if (const sead::MainFileDevice* d = m->mainDevice) {
        out += device(d, m, addrOf(d->fileDevice), 0);
        if (const sead::CtrFileDevice* c = d->fileDevice)
            out += device(c, m, c->lastResult, c->m54);
    }
    return out;
}

std::string screens(const sead::ScreenSetup& s, uint32_t at) {
    auto self = [&](const sead::ScreenSetup* p) { return hex(p == &s ? at : 1); };
    auto f = [](float v) {
        uint32_t b;
        std::memcpy(&b, &v, 4);
        return hex(b);
    };
    return hex(s.m00) + "," + hex(s.m04) + "," + hex(s.m05) + "," + hex(uint32_t(s.m08)) + "," + hex(uint32_t(s.m0C)) +
           "," + f(s.m10) + "," + f(s.m14) + "," + f(s.m18) + "," + f(s.m1C) + "," + self(s.m20) + "," + hex(s.m24) +
           "," + hex(s.m28) + "," + hex(uint32_t(s.m2C)) + "," + hex(uint32_t(s.m30)) + "," + f(s.m34) + "," +
           hex(s.m38) + "," + self(s.m3C) + "," + hex(uint32_t(s.m40)) + "," + hex(uint32_t(s.m44));
}

// What the GPU service and the register layer would do (startup_run.py's stand-ins log the same calls)
class TestDriver final : public albw::gpu::GpuDriver {
public:
    bool gspOk = true;
    bool startGsp() override { return gspOk; }
    void sendRecords() override { gCalls.push_back("S"); }
    uint32_t readRegister(uint32_t reg) override {
        gCalls.push_back("R" + hex(reg));
        return 0;
    }
    void flush(uint32_t address, uint32_t size) override { gCalls.push_back("G" + hex(address) + "," + hex(size)); }
    void showLcds() override { gCalls.push_back("L"); }
    void lockQueue() override { gCalls.push_back("K"); }
    void unlockQueue() override { gCalls.push_back("U"); }
    void flushDataCache(const void*, uint32_t address, uint32_t size) override {
        gCalls.push_back("Q" + hex(address) + "," + hex(size));
    }
    void waitForGpu() override {
        if (objtest::frame_end_ops::gBusyWaits)
            --objtest::frame_end_ops::gBusyWaits;
        else
            State_clearBusy();
        if (timed)
            albw::sdk::kernel::sleepThread(1000000);   // startup_run.py's LISTS_NS
    }
    void waitForRefresh() override {
        objtest::frame_end_ops::countRefresh();
        albw::sdk::kernel::sleepThread(16715000);   // its VBLANK_NS
    }
    void showPicture(const Picture& p) override {
        gCalls.push_back("I" + hex(p.screen) + "," + hex(p.buffer) + "," + hex(p.left) + "," + hex(p.right) + "," +
                         hex(p.stride) + "," + hex(p.format) + "," + hex(p.buffer));
    }
    bool timed = false;   // the wait for the GPU takes time: not in its manager's start, which runs before any thread
    void applyScreen(const sead::ScreenSetup& screen) override { gCalls.push_back("A" + screens(screen, 0)); }
    void uploadToVram(const void* src, uint32_t dst, uint32_t size) override {
        objtest::keepVram(src, dst, size);
        std::string bytes;
        for (uint32_t i = 0; i < size; ++i) {
            char b[4];
            std::snprintf(b, sizeof b, "%02x", static_cast<const uint8_t*>(src)[i]);
            bytes += b;
        }
        gCalls.push_back("V" + hex(dst) + "," + hex(size) + "," + bytes);
    }
    void applyRenderState(const albw::display::RenderStateObject& r) override {
        objtest::BlockImage image;
        objtest::gfx_image::renderState(image, r);
        std::ostringstream line;
        image.print(line);
        gCalls.push_back("P" + line.str());
    }
} gDriver;

std::string framework(const albw::AppFramework* fw) {
    if (!fw)
        return "W-";
    const uint32_t at = addr(fw);
    auto safe = [](const sead::SafeString& s) { return hex(s.cstr() == sead::SafeString::cNullChar ? 0x006A8AFC : 1); };
    std::string out = "W" + hex(at) + ":" + hex(fw->m04) + "," + hex(fw->m08) + "," + hex(fw->m0C) + "," +
                      hex(fw->list10.front() == fw->list10.end() && fw->list10.back() == fw->list10.end() ? at + 0x10
                                                                                                          : 1) +
                      "," + hex(uint32_t(fw->list10.count)) + "," + hex(addr(fw->taskMgr)) + "," + hex(addr(fw->methodTreeMgr)) + "," +
                      hex(addrOf(fw->methodTreeHeap)) + "," + hex(fw->m28) + "," + safe(fw->s2C) + "," + safe(fw->s34) + "," +
                      safe(fw->s3C) + "," + hex(fw->m44) + "," +
                      hex(fw->m48 == &sead::GameFramework::callback10D3D0 ? 0x0010D3D0 : 1) + "," + hex(fw->m4C) + ":";
    const sead::GameFrameworkCtr::CreateArg& a = fw->createArg;
    auto f = [](float v) {
        uint32_t b;
        std::memcpy(&b, &v, 4);
        return hex(b);
    };
    out += hex(uint32_t(a.m00)) + "," + hex(uint32_t(a.m04)) + "," + hex(uint32_t(a.m08)) + "," + hex(uint32_t(a.m0C)) +
           "," + hex(a.m10) + "," + hex(a.m14) + "," + hex(a.m18) + "," + hex(a.m1C) + "," + hex(a.m20) + "," +
           f(a.m24) + "," + f(a.m28) + "," + f(a.m2C) + "," + f(a.m30) + "," + hex(a.m34) + "," + hex(a.m38) + "," +
           hex(addr(a.allocator)) + "," + hex(a.m40) + "," + hex(a.m44) + "," + hex(a.m48) + "," + hex(a.m4C);
    out += ":" + hex(fw->mA0) + "," + hex(fw->mA8) + "," + hex(fw->mAC) + "," + hex(fw->tickB0) + "," +
           hex(fw->tickB8) + "," + hex(fw->mC0) + ":" + screens(fw->screens, at + 0xD4) + ":" + hex(addr(fw->m11C)) + "," +
           hex(addr(fw->m120)) + "," + hex(fw->m124) + "," + hex(fw->m148) + "," + hex(fw->m14C) + "," + hex(fw->tick150) +
           "," + hex(fw->m158) + "," + hex(addr(sead::Framework1097FC::instance())) + "," + hex(uint32_t(fw->m168));
    for (const auto& p : fw->m16C)
        out += "," + hex(p.m00) + "," + hex(p.m04) + "," + hex(addr(p.buffer));
    out += "," + hex(fw->m188) + "," + hex(fw->m189) + "," + hex(fw->m18A) + "," + hex(fw->m18B) + "," +
           hex(addr(fw->m18C)) + "," + hex(fw->m190);
    for (uint32_t w : fw->blocks128)
        out += "," + hex(w);
    for (uint32_t w : fw->buffers130)
        out += "," + hex(w);
    for (uint32_t w : fw->buffers13C)
        out += "," + hex(w);
    for (uint32_t w : fw->buffers15C)
        out += "," + hex(w);
    out += "," + hex(fw->block184);
    return out;
}

std::string region(const albw::VramRegion* r) {
    if (!r)
        return "-";
    return hex(addr(r)) + ":" + hex(r->base) + "," + hex(r->size) + "," + hex(r->cursor) + "," + hex(r->mark) + "," +
           hex(r->bank);
}

std::string allocator() {
    const albw::GxAllocator* a = albw::GxAllocator::sInstance;
    std::string out = "A" + hex(addr(a)) + "," + hex(addrOf(albw::GxAllocator::sSingletonDisposer_));
    if (a)
        out += "," + hex(a->m04) + "," + hex(heapOf(a->singletonDisposer)) + "," + region(a->vramA) + "," +
               region(a->vramB) + "," + hex(addr(a->currentA)) + "," + hex(addr(a->currentB)) + "," +
               hex(addrOf(a->fcramHeap));
    return out;
}

// An array as the original holds it: its counts, then where its buffer is (`own` when it is the one at `ownAt`).
std::string ptrArray(const sead::PtrArrayImpl& p, const void* own, uint32_t ownAt) {
    return hex(uint32_t(p.ptrNum)) + "," + hex(uint32_t(p.ptrNumMax)) + "," +
           hex(p.ptrs && static_cast<const void*>(p.ptrs) == own ? ownAt : addr(p.ptrs));
}

std::string slot(const albw::ResourceSlot& s, uint32_t at, bool scene) {
    return " s" + hex(scene ? objtest::sceneHeapAddress(s.heap) : addrOf(s.heap)) + "," + hex(objtest::loadThreadReads() ? 0 : addrOf(s.subHeap)) + "," + hex(addrOf(s.archiveHeap)) + "," + ptrArray(s.resources, s.buffer, at + 0x18);
}

std::string vramSlots(const albw::VramSlots* v) {
    if (!v)
        return " v-";
    std::string out = " v" + hex(addr(v));
    for (const albw::VramSlot& s : v->slots)
        out += ";" + region(s.a) + "," + region(s.b) + "," + hex(uint32_t(s.m08)) + "," + hex(s.m0C) + "," + hex(s.m0D);
    return out + ";" + hex(uint32_t(v->current));
}

std::string anyDevice(const sead::AnyFileDevice* d) {
    if (!d)
        return " a-";
    std::string out = " a" + hex(d->objectAddress3ds) + "," + hex(addrOf(d->disposerHeap)) + ",'" + d->driveName.cstr() +
                      "'," + hex(d->permission) + "," + hex(d->listNode.list ? 1 : 0) + "," +
                      ptrArray(d->devices, nullptr, 0) + "," + hex(addrOf(d->found));
    for (int32_t i = 0; i < d->devices.size(); ++i) {
        const sead::FileDevice* c = d->devices.at(i);
        const sead::CtrFileDevice* ctr = dynamic_cast<const sead::CtrFileDevice*>(c);   // the only kind it holds
        out += c ? " c" + hex(c->objectAddress3ds) + "," + hex(addrOf(c->disposerHeap)) + ",'" + c->driveName.cstr() +
                       "'," + hex(c->permission) + "," + hex(c->listNode.list ? 1 : 0) + "," +
                       hex(ctr ? ctr->lastResult : 0) + "," + hex(ctr ? ctr->m54 : 0)
                 : std::string(" c0");
    }
    return out;
}

std::string resourceRoot() {
    const albw::ResourceRoot* r = albw::ResourceRoot::sInstance;
    std::string out = "Q" + hex(addr(r)) + "," + hex(addrOf(albw::ResourceRoot::sSingletonDisposer_));
    if (!r)
        return out;
    const uint32_t at = addr(r);
    out += "," + hex(heapOf(r->singletonDisposer));
    const albw::ResourceSlot* all[10] = {&r->slots[0], &r->slots[1], &r->slots[2], &r->slots[3], &r->slots[4],
                                         &r->slots[5], &r->slots[6], &r->m1628, &r->m1950, &r->m1C78};
    uint32_t current = addr(r->currentResources);
    for (int i = 0; i < 10; ++i) {
        out += slot(*all[i], at + 0x10 + uint32_t(i) * 0x328, i >= 7 || i == 0);
        if (r->currentResources == &all[i]->resources)
            current = at + 0x10 + uint32_t(i) * 0x328 + 0xC;
    }
    out += " r" + hex(r->m1FA0) + "," + hex(uint32_t(r->current)) + "," + hex(addrOf(r->currentHeap)) + "," +
           hex(current) + "," + hex(addr(r->vramSlots)) + "," + hex(heapOf(r->cs)) + "," + hex(addr(r->anyDevice));
    for (const albw::ArchiveRecord* record : r->records)
        out += "," + hex(objtest::resloadRecordAddress(record) ? objtest::resloadRecordAddress(record) : addr(record));
    return out + vramSlots(r->vramSlots) + anyDevice(r->anyDevice);
}

std::string emptyList(const sead::ListImpl& l) {
    return l.front() == l.end() && l.back() == l.end() && l.count == 0 ? "e" : "x";
}

std::string singletons() {
    const albw::Singleton007125B0* s = albw::Singleton007125B0::sInstance;
    std::string out = "L" + hex(addr(s)) + "," + hex(addrOf(albw::Singleton007125B0::sSingletonDisposer_));
    if (s)
        out += "," + hex(heapOf(s->singletonDisposer)) + "," + emptyList(s->list10) + "," + hex(uint32_t(s->nodeOffset1C)) +
               "," + emptyList(s->list20) + "," + hex(uint32_t(s->nodeOffset2C)) + "," + hex(heapOf(s->cs));
    const albw::Singleton00712588* e = albw::Singleton00712588::sInstance;
    out += " E" + hex(addr(e)) + "," + hex(addrOf(albw::Singleton00712588::sSingletonDisposer_));
    if (e) {
        out += "," + hex(heapOf(e->singletonDisposer)) + "," + hex(e->m10) + "," +
               hex(uint32_t(e->m14[0]) | uint32_t(e->m14[1]) << 8 | uint32_t(e->m14[2]) << 16 |
                   uint32_t(e->m14[3]) << 24) +
               "," + ptrArray(e->array18, e->buffer24, addr(e) + 0x24);
        for (void* p : e->buffer24)
            out += "," + hex(addr(p));
        out += "," + hex(e->m34) + "," + hex(uint32_t(e->event38.state)) + "," + hex(uint32_t(e->event38.lock));
    }
    return out + "," + hex(addr(albw::gSingleton00712588At00712470));
}

std::string display() {
    return "X" + hex(nn::gx::sDisplay.topWidth) + "," + hex(nn::gx::sDisplay.mode) + "," +
           hex(uint32_t(uint8_t(nn::gx::sVramFlag))) + "," + hex(nn::gx::sDisplay.m00) + "," + hex(nn::gx::sDisplay.m04) +
           "," + hex(nn::gx::sDisplay.m0C);
}

std::string state(const std::vector<const Heap*>& heaps, const albw::AppFramework* fw) {
    std::vector<std::string> lines;
    for (const Heap* h : heaps)
        tree(h, lines);
    std::string out;
    for (const std::string& l : lines)
        out += l + " | ";
    const sead::Arena* arena = HeapMgr::sArena;
    out += "G" + std::to_string(HeapMgr::sInstance ? 1 : 0) + "," +
           (arena ? hex(arena->start) + "," + hex(arena->size) : std::string("-")) + "," +
           std::to_string(sead::Arena::sInitialized ? 1 : 0) + "," + array(HeapMgr::sRootHeaps) + "," +
           array(HeapMgr::sIndependentHeaps) + "," + hex(nn::os::GetDeviceMemoryAddress()) + "," +
           hex(nn::os::GetDeviceMemorySize());
    out += " | " + threads() + " | " + random() + " | " + resources() + " | " + devices() + " | " + framework(fw);
    out += " | " + allocator() + " | " + resourceRoot() + " | " + singletons() + " | " + display();
    out += " | Y" + gpumem_state::state(false);
    // What the sound system's start made, when it ran in this operation (tests/objects/sound_image.h)
    out += " | S";
    if (gSoundRan) {
        objtest::BlockImage image;
        objtest::sound_image::write(image);
        std::ostringstream line;
        image.print(line);
        out += line.str();
        gSoundRan = false;
    } else {
        out += "-";
    }
    // What the framework's slot +0x98 made, when it ran in this operation (tests/objects/gfx_image.h)
    out += " | G";
    if (gGfxRan && fw) {
        objtest::BlockImage image;
        objtest::gfx_image::write(image, *fw);
        std::ostringstream line;
        image.print(line);
        out += line.str();
        gGfxRan = false;
    } else {
        out += "-";
    }
    out += " | C";
    for (size_t i = 0; i < gCalls.size(); ++i)
        out += (i ? ";" : "") + gCalls[i];
    gCalls.clear();
    return out;
}

Heap* root() { return HeapMgr::sRootHeaps.count > 0 ? HeapMgr::sRootHeaps.items[0] : nullptr; }

}  // namespace

// At a stop inside 'rpwire', its line: what the prepare made up to it (render_ops.h), then the state as after any op.
void wireStop(uint32_t address, bool faults) {
    std::string answer, blocks;
    if (objtest::wireStopLine(address, faults, answer, blocks) || objtest::followStepStopLine(address, answer, blocks) ||
        objtest::playCameraStopLine(answer, blocks))
        std::cout << answer << " | " << state({}, nullptr) << (blocks.empty() ? "" : " | BL " + blocks) << "\n"
                  << std::flush;
}

int main() {
    albw_test::installQuietFaults();
    albw::setStopHook(wireStop);
    albw_gfx::record::told = &objtest::watch();
    // The game's code runs in the 3DS's float mode, on this thread and any the kernel starts, as the program's main and
    // platform host set it (src/app/main.cpp, src/platform/ctr/ctr_host.cpp).
    albw::enter_game_float_mode(nullptr);
    albw::sdk::kernel::setThreadSetup([] { albw::enter_game_float_mode(nullptr); });
    albw_test::loadGameTablesFromEnv();   // the game's tables, from the player's code.bin
    std::string text;
    std::getline(std::cin, text);
    {
        std::stringstream words(text);
        std::string w;
        long long v;
        while (words >> w >> std::hex >> v) {
            if (w == "prio")
                gPriority = int32_t(v);
            else if (w == "id")
                gThreadId = uint32_t(v);
            else if (w == "rom")
                gRomSize = uint32_t(v);
        }
    }
    if (std::cin.peek() == 'l') {   // "lits addr:hexText ...": the 3DS addresses of the texts the objects point at
        std::getline(std::cin, text);
        std::stringstream lits(text);
        std::string item;
        lits >> item;
        std::map<std::string, uint32_t> literals;
        while (lits >> item) {
            const size_t colon = item.find(':');
            std::string chars;
            for (size_t i = colon + 1; i + 1 < item.size(); i += 2)
                chars += static_cast<char>(std::strtol(item.substr(i, 2).c_str(), nullptr, 16));
            literals[chars] = static_cast<uint32_t>(std::strtoul(item.substr(0, colon).c_str(), nullptr, 16));
        }
        objtest::setLiterals(literals);
        std::getline(std::cin, text);   // "tls base step handleBase": each thread's thread-local block
        std::stringstream tls(text);
        std::string word0;
        uint32_t base = 0, step = 0, handleBase = 0;
        tls >> word0 >> std::hex >> base >> step >> handleBase;
        objtest::setThreadLocal(base, step, handleBase);
        objtest::setTestFactory(nullFaderMaker, 0x203FF140);   // startup_make.py's stub: slot 5 of the scratch code
    }
    albw::sdk::Host host = {tick, threadId, priority, fsInit, romSize, mountRom, startThread, threadIdOf};
    objtest::frame_end_ops::setConsole(host, gCalls);
    albw::sdk::installHost(host);
    objtest::installTestRom(&gCalls);   // the dump's RomFS, as startup_romfs.py answers the original's
    albw::GxAllocator::observer = &gAllocLog;
    albw::AppFramework* fw = nullptr;
    static albw::StartUp made;   // what main made; the run's arguments stay here for it
    while (std::getline(std::cin, text)) {
        const bool quiet = text.rfind("rzq ", 0) == 0;   // another op, its blocks not compared (startup_first.py)
        if (quiet)
            text.erase(0, 4);
        std::string blocks;
        std::stringstream words(text);
        std::string op, word;
        long long n = 0, m = 0, k = 0;
        words >> op >> word;
        n = std::strtoll(word.c_str(), nullptr, 16);
        words >> std::hex >> m >> k;
        std::string answer = "-";
        std::vector<const Heap*> heaps;
        if (objtest::bootOp(text, root(), gCalls, answer, blocks, heaps)) {
            // the engine singleton and the boot records (tests/objects/startup_boot.py)
        } else if (objtest::renderOp(text, fw, gCalls, answer, blocks, heaps)) {
            // the render task's prepare (tests/objects/startup_render.py)
        } else if (objtest::effectOp(text, fw, gCalls, answer, blocks, heaps)) {
            // the effect system (tests/objects/startup_effect.py)
        } else if (objtest::primOp(text, fw, gCalls, answer, blocks, heaps)) {
            // the primitive renderer (tests/objects/startup_prim.py)
        } else if (objtest::resloadOp(text, answer, blocks)) {
            // the resource root's load (tests/objects/startup_resload.py)
        } else if (objtest::neighborOp(text, root(), answer, blocks, heaps)) {
            // a field's neighbor (tests/objects/startup_neighbor.py)
        } else if (objtest::enemyDeathOp(text, answer)) {
            // an enemy dies and leaves something (tests/objects/startup_enemy_death.py)
        } else if (objtest::byamlOp(text, answer, root())) {
            // the game's BYAML reader and Mapdata's read (tests/objects/startup_byaml.py)
            if (op == "mread")
                heaps.push_back(root());
        } else if (objtest::courseOp(text, fw && fw->taskMgr ? fw->taskMgr->heaps[0] : root(), gCalls, answer, blocks, heaps)) {
            // a course's file and message set (tests/objects/course_read.py)
        } else if (objtest::stageOp(text, gCalls, answer, blocks, heaps)) {
            // a stage file's rails and entries (tests/objects/stage_read.py)
        } else if (objtest::kindOp(text, root(), answer, heaps)) {
            // a world, a set of caves or a dungeon made ready (tests/objects/kind_ready.py)
        } else if (objtest::cameraOp(text, answer, blocks, heaps)) {
            // the rooms' camera areas (tests/objects/camera_read.py)
        } else if (objtest::followOp(text, answer, blocks, heaps)) {
            // the parts of the view that follows Link (tests/objects/follow_read.py)
        } else if (objtest::followStepOp(text, answer, blocks, heaps)) {
            // the frame of that view (tests/objects/follow_step_read.py)
        } else if (objtest::playCameraOp(text, answer, blocks, heaps)) {
            // the play camera (tests/objects/play_camera_read.py)
        } else if (objtest::cameraTourOp(text, answer)) {
            // the title's camera (tests/objects/camera_tour.py)
        } else if (objtest::wayInOp(text, answer, blocks, heaps)) {
            // the event of a way in (tests/objects/way_in.py)
        } else if (objtest::leadOp(text, answer, blocks, heaps)) {
            // how far ahead the camera looks (tests/objects/lead_read.py)
        } else if (objtest::placeRequestOp(text, answer, blocks, heaps)) {
            // another place asked for (tests/objects/place_request.py)
        } else if (objtest::linkEventsOp(text, answer, blocks, heaps)) {
            // Link's seven events (tests/objects/link_events.py)
        } else if (objtest::wayInOverOp(text, answer, blocks, heaps)) {
            // its end, the other rooms and the map of a dungeon (tests/objects/way_in_over.py)
        } else if (objtest::nextRoomOp(text, answer, blocks, heaps)) {
            // Link walks into the next room (tests/objects/next_room.py)
        } else if (objtest::actorOp(text, answer, blocks, heaps)) {
            // the actors made and run (tests/objects/actor_make.py)
        } else if (objtest::lifeOp(text, answer, blocks, heaps)) {
            // the actors' object made by the game's code, and actors of the ported classes (tests/objects/life_run.py)
        } else if (objtest::readAheadOp(text, root(), answer, blocks, heaps)) {
            // the field beyond an edge read ahead (tests/objects/read_ahead.py)
        } else if (objtest::linksOp(text, answer, blocks, heaps)) {
            // the links to effects and sounds (tests/objects/links_read.py)
        } else if (objtest::hitOp(text, answer, blocks, heaps)) {
            // what can hit Link (tests/objects/hit_run.py)
        } else if (objtest::worldOp(text, fw, answer, blocks, heaps)) {
            // the world made and ended (tests/objects/world_read.py)
        } else if (objtest::worldKindOp(text, fw, answer, blocks, heaps)) {
            // a kind of place made ready and dropped (tests/objects/world_kind_read.py)
        } else if (objtest::stageMadeOp(text, answer, blocks, heaps)) {
            // a place coming into being (tests/objects/stage_made.py)
        } else if (objtest::worldStageOp(text, fw, answer, blocks, heaps)) {
            // a stage made ready and dropped (tests/objects/world_stage_read.py)
        } else if (objtest::linkMadeOp(text, answer, blocks, heaps)) {
            // Link made (tests/objects/link_made_read.py)
        } else if (objtest::enemyMadeOp(text, answer, blocks, heaps)) {
            // an enemy made (tests/objects/enemy_made_read.py)
        } else if (objtest::enemyMoveOp(text, answer, blocks, heaps)) {
            // an enemy moved (tests/objects/enemy_move_read.py)
        } else if (objtest::enemyDrawOp(text, answer, blocks, heaps)) {
            // an enemy drawn (tests/objects/enemy_draw_read.py)
        } else if (objtest::enemyReactOp(text, answer, blocks, heaps)) {
            // which reaction a hit gives it (tests/objects/enemy_react_read.py)
        } else if (objtest::linkFrameOp(text, answer, blocks, heaps)) {
            // his own frame (tests/objects/link_frame_read.py)
        } else if (objtest::linkStepOp(text, answer, blocks, heaps)) {
            // his own step (tests/objects/link_step_read.py)
        } else if (objtest::linkAsksOp(text, answer, blocks, heaps)) {
            // his whole frame, with what the game gives his machine (tests/objects/link_asks_read.py)
        } else if (objtest::linkBodyOp(text, answer, blocks, heaps)) {
            // Link's drawn model (tests/objects/link_body_read.py)
        } else if (objtest::linkMotionOp(text, answer, blocks, heaps)) {
            // what plays it (tests/objects/link_motion_read.py)
        } else if (objtest::linkMoveOp(text, answer, blocks, heaps)) {
            // how he stands and moves (tests/objects/link_move_read.py)
        } else if (objtest::linkShownOp(text, answer, blocks, heaps)) {
            // what of him is shown (tests/objects/link_shown_read.py)
        } else if (objtest::linkDoorOp(text, answer, blocks, heaps)) {
            // how he comes in at a door (tests/objects/link_door_read.py)
        } else if (objtest::linkArrivesOp(text, answer, blocks, heaps)) {
            // his models as a stage is made ready (tests/objects/link_arrives_read.py)
        } else if (objtest::linkTouchOp(text, answer, blocks, heaps)) {
            // what he meets (tests/objects/link_touch_read.py)
        } else if (objtest::linkCornerOp(text, answer, blocks, heaps)) {
            // round a corner, his head, the ground's sound (tests/objects/link_corner_read.py)
        } else if (objtest::linkGoodPlaceOp(text, answer, blocks, heaps)) {
            // where he last stood well (tests/objects/link_good_place_read.py)
        } else if (objtest::swordHitOp(text, answer, blocks, heaps)) {
            // what his sword touches (tests/objects/sword_hit_read.py)
        } else if (objtest::linkSafeGroundOp(text, answer, blocks, heaps)) {
            // back to safe ground (tests/objects/link_safe_ground_read.py)
        } else if (objtest::collisionOp(text, answer, blocks, heaps)) {
            // the collision's start and its files (tests/objects/collision_read.py)
        } else if (objtest::linkModelsOp(text, answer, blocks, heaps)) {
            // Link's models and motions (tests/objects/link_models_read.py)
        } else if (objtest::archiveOp(text, root(), answer, heaps)) {
            // the boot records' archives (tests/objects/startup_archive.py)
        } else if (op == "S") {   // sead's start-up alone: n bytes of device memory for the root heap, or an arena of m bytes
            static sead::Arena arena;
            nn::os::SetDeviceMemorySize(kDeviceSize);
            sead::Framework::InitializeArg arg;
            arg.heapSize = uint32_t(n);
            if (m) {
                arena.start = kArenaStart;
                arena.size = uint32_t(m);
                arg.arena = &arena;
            }
            sead::GameFramework::initialize(arg);
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (op == "n") {   // operator new and new[] with no heap given: with no current heap, then the root
            // One statement for each call: the operands of a + have no order, and a Windows compiler takes them right to left.
            const std::string first = hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n))));
            const std::string second = hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n))));
            answer = first + "," + second;
            Heap* prev = HeapMgr::setCurrentHeap_(root());
            const std::string third = hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n))));
            const std::string fourth = hex(addr(sead::allocFromHeap(uint32_t(n), nullptr, 4, size_t(n))));
            answer += "," + third + "," + fourth;
            HeapMgr::setCurrentHeap_(prev);
            heaps.push_back(root());
        } else if (op == "N") {   // the main device mounted again under a name
            static std::string name;
            name = word == "empty" ? std::string() : word == "huge" ? std::string(0x40001, 'a') : word;
            sead::FileDeviceMgr* mgr = sead::FileDeviceMgr::sInstance;
            mgr->mount(mgr->mainDevice, sead::SafeString(name.c_str()));
        } else if (op == "ktask") {
            const void* parameter = reinterpret_cast<const void*>(uintptr_t(0x1234));
            {
                std::stringstream again(text);
                std::string skip, which;
                unsigned long size = 0, given = 0;
                again >> skip >> which >> std::hex >> size;
                if (again >> given)
                    parameter = reinterpret_cast<const void*>(uintptr_t(given));
            }   // a heap of m bytes in the first root heap, current meanwhile, and the factory of the
            // audio task ('a') or of the render task ('r') run in it (tests/objects/startup_scene.py)
            Heap* heap = ExpHeap::create(uint32_t(m), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            gKTask = nullptr;
            gKListed = false;
            objtest::setTestList(nullptr, 0);
            if (heap) {
                sead::ScopedCurrentHeapSetter current(heap);
                sead::TaskBase::MakeArg make;
                make.heaps[0] = heap;
                sead::TaskFactoryArg arg{&make, nullptr, parameter};
                void* got = word == "a" ? sead::createAudioTask(&arg) : sead::createTaskRender(&arg);
                gKTask = static_cast<sead::TaskBase*>(got);
                objtest::setRootTask(gKTask);
                gKKind = word[0];
                answer += "," + hex(addr(got));
                objtest::BlockImage image;
                if (got && gKKind == 'a')
                    objtest::writeTask(image, *static_cast<sead::AudioTask*>(got));
                else if (got)
                    objtest::writeTask(image, *static_cast<sead::TaskRender*>(got));
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
            heaps.push_back(root());
        } else if (op == "kparts") {   // the audio manager made in a heap of n bytes in the first root heap
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? addr(albw::sound::AudioMgr::createInstance(heap)) : 0);
            gKParts = true;
            heaps.push_back(root());
        } else if (op[0] == 'k' && !gKTask) {   // no task made (the heap was too small): nothing to do
        } else if (op[0] == 'k') {   // what the last task is put through, and the words that change
            sead::AudioTask* audio = gKKind == 'a' ? static_cast<sead::AudioTask*>(gKTask) : nullptr;
            sead::TaskRender* render = gKKind == 'r' ? static_cast<sead::TaskRender*>(gKTask) : nullptr;
            if (op == "kinst") {
                if (audio)
                    audio->makeInstance();
                else
                    render->makeInstance();
            } else if (op == "klist") {
                objtest::setTestList(&gKList, uint32_t(n));
                gKList.pushBackMember(&gKTask->mgrNode);
                gKListed = true;
            } else if (op == "kkid") {
                if (render) {
                    render->node0.attachChild(&render->node1);
                    render->node0.attachChild(&render->node2);
                    render->node1.attachChild(&render->node3);
                }
            } else if (op == "kkid2") {
                if (render) {
                    render->node0.attachChild(&render->node3);
                    render->node0.attachChild(&render->node2);
                    render->node3.attachChild(&render->node1);
                }
            } else if (op == "kkid4") {
                if (render) {
                    render->node3.attachChild(&render->node1);
                    render->node1.attachChild(&render->node2);
                    render->node1.attachChild(&render->node0);
                }
            } else if (op == "kkid5") {
                if (render) {
                    render->node3.attachChild(&render->node1);
                    render->node3.attachChild(&render->node2);
                }
            } else if (op == "kkid3") {
                if (render) {
                    render->node0.attachChild(&render->node3);
                    render->node3.attachChild(&render->node1);
                    render->node1.attachChild(&render->node2);
                }
            } else if (op == "knode") {
                if (render) {
                    sead::MethodTreeNode* nodes[] = {&render->node0, &render->node1, &render->node2, &render->node3};
                    nodes[n & 3]->~MethodTreeNode();
                }
            } else if (op == "kdel") {
                gKTask->~TaskBase();
            }
            const sead::MethodTreeNode* audioNodes[] = {audio ? &audio->node : nullptr};
            const sead::MethodTreeNode* renderNodes[] = {render ? &render->node0 : nullptr, render ? &render->node1 : nullptr,
                                                          render ? &render->node2 : nullptr, render ? &render->node3 : nullptr};
            objtest::BlockImage image;
            objtest::writeTaskLinks(image, *gKTask, audio ? audioNodes : renderNodes, audio ? 1 : 4);
            if (gKParts) {
                const auto* d = albw::sound::AudioMgr::sSingletonDisposer_;
                image.at(0x007165A0).u32(0, addr(albw::sound::AudioMgr::sInstance));
                image.at(0x007165A0).u32(4, d ? d->objectAddress3ds : 0);
            }
            image.at(0x00714E58).u32(0, addr(sead::AudioTask::sInstance));
            image.at(0x00712F70).u32(0, addr(sead::TaskRender::sInstance));
            image.at(addr(gKTask) + (audio ? 0xBC : 0x1AC)).u8(0, audio ? audio->isInstance : render->isInstance);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
        } else if (op == "g") {   // the random generator's disposer destroyed when it is not the singleton's
            sead::GlobalRandom* r = sead::GlobalRandom::sInstance;
            sead::GlobalRandom::sSingletonDisposer_ = nullptr;
            r->singletonDisposer.~SingletonDisposer<sead::GlobalRandom>();
            heaps.push_back(root());
        } else if (op == "sound" && word == "again") {   // the sound system's start asked again: its instance
            answer = hex(addr(albw::sound::SoundSystem::createInstance(nullptr)));
        } else if (op == "sound") {   // a heap of n bytes in the first root heap, current meanwhile, and the sound
            // system's start run anew with no heap given (its instance pointers cleared first)
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                sead::ScopedCurrentHeapSetter current(heap);
                albw::sound::SoundSystem::sInstance = nullptr;
                albw::sound::SoundSystem::sSingletonDisposer_ = nullptr;
                gSoundRan = true;
                answer += "," + hex(addr(albw::sound::SoundSystem::createInstance(nullptr)));
            }
            heaps.push_back(root());
        } else if (op == "senter") {   // the root task's enter, its first call logged (startup_soundcmd.py), then the
            // words 'sactors' gives
            sead::TaskRoot::sStartFirstScene = [](albw::EngineSingleton* engine) {
                gCalls.push_back("fs:" + hex(sead::Heap::address3ds(engine)));
            };
            gRoot->enter();
            blocks = soundActorsAfter();
        } else if (op == "sactors") {   // the sound system's actors set up (startup_soundcmd.py), then the words that
            // may change
            albw::sound::SoundSystem::sInstance->setUpActors();
            blocks = soundActorsAfter();
        } else if (op == "scmd") {   // a sound command run through the dispatcher (startup_soundcmd.py), then the
            // words the commands may change, and the handles and lists in the calls
            albw::sound::SoundSystem::sInstance->runCommand(uint32_t(n), int32_t(uint32_t(m)));
            blocks = soundCmdAfter();
        } else if (op == "smove") {   // third machine n moved to the end of the second machine's list m
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            albw::sound::MusicMachine3* x = m2->machines.at(int32_t(n));
            for (sead::OffsetList& l : m2->lists)
                for (sead::ListNode* p = l.startEnd.next; p != &l.startEnd; p = p->next)
                    if (p == &x->node) {
                        l.erase(&x->node);
                        break;
                    }
            m2->lists[m].pushBack(&x->node);
        } else if (op == "sm3") {   // third machine n's word, halfword or byte at m set to k
            albw::sound::MusicMachine3* x = albw::sound::SoundSystem::sInstance->machine2->machines.at(int32_t(n));
            if (m == 0x38)
                x->m38 = uint32_t(k);
            else if (m == 0x3C)
                x->m3C = uint32_t(k);
            else if (m == 0x40)
                x->m40 = int32_t(uint32_t(k));
            else if (m < 0x60)
                x->m44[(m - 0x44) / 4] = uint32_t(k);
            else if (m == 0x60)
                x->m60 = uint16_t(k);
            else if (m == 0x62)
                x->m62 = uint16_t(k);
            else
                x->m64[m - 0x64] = uint8_t(k);
        } else if (op == "sm3h") {   // third machine n's handle given a new sound with the id m
            albw::sound::MusicMachine3* x = albw::sound::SoundSystem::sInstance->machine2->machines.at(int32_t(n));
            x->handle.sound = gLibrary.newSound(uint32_t(m));
        } else if (op == "sring") {   // the ring's +0x84 (and +0x85)
            albw::sound::Ring106FC4* ring = albw::sound::SoundSystem::sInstance->ring40;
            ring->m84 = uint8_t(n);
            std::stringstream again(text);
            std::string skip;
            unsigned long v84 = 0, v85 = 0;
            if (again >> skip >> std::hex >> v84 >> v85)
                ring->m85 = uint8_t(v85);
        } else if (op == "sringl") {   // a pool entry taken and put at the end of the ring's list at +0x58
            std::stringstream again(text);
            std::string skip;
            unsigned long h = 0, soundId = 0, e0 = 0, e4 = 0, b = 0;
            again >> skip >> std::hex >> h >> soundId >> e0 >> e4 >> b;
            albw::sound::Entry109A64* e = albw::sound::SoundSystem::sInstance->takeEntry();
            e->handle = &e->handle20;
            e->mE0 = int32_t(uint32_t(e0));
            e->mE4 = int32_t(uint32_t(e4));
            e->m109 = uint8_t(b);
            e->handle20.sound = h ? gLibrary.newSound(uint32_t(soundId)) : nullptr;
            albw::sound::SoundSystem::sInstance->ring40->list58.pushBack(&e->node00);
        } else if (op == "sid") {   // the archive's item named `word` given the id m
            gLibrary.ids[musicName(word)] = uint32_t(m);
        } else if (op == "slab") {   // the archive's label for any item, none for '-'
            gLibrary.hasLabel = word != "-";
            gLibrary.label = musicName(word);
        } else if (op == "ssys") {   // the sound system's byte at n set to m (in its +0x78 bytes)
            albw::sound::SoundSystem::sInstance->m78[n - 0x78] = uint8_t(m);
        } else if (op == "sm3s") {   // third machine n started with the id m and the frames k on the second's actor
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            answer = hex(m2->machines.at(int32_t(n))->start(m2->part64, uint32_t(m), int32_t(uint32_t(k))) ? 1 : 0);
            blocks = soundCmdAfter();
        } else if (op == "sm2p") {   // the second machine's play by name with the name at 0x00711FB0: the machine's index
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            const albw::sound::MusicMachine3* got =
                m2->playByName(sead::SafeString(albw::gameTables().soundName00711FB0));
            answer = "-";
            for (int32_t i = 0; i < m2->machines.size(); ++i)
                if (m2->machines.at(i) == got)
                    answer = hex(uint32_t(i));
            blocks = soundCmdAfter();
        } else if (op == "sm2q" || op == "sm2i") {   // the second machine's play by name or by id: the machine's index
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            const albw::sound::MusicMachine3* got = nullptr;
            if (op == "sm2q") {
                std::stringstream again(text);
                std::string skip, name;
                unsigned long f = 0, a = 0, b = 0;
                again >> skip >> name >> std::hex >> f >> a >> b;
                const std::string full = musicName(name);
                got = m2->play(sead::SafeString(full.c_str()), int32_t(uint32_t(f)), int32_t(uint32_t(a)),
                               int32_t(uint32_t(b)));
            } else {
                got = m2->playId(uint32_t(n), int32_t(uint32_t(m)));
            }
            answer = "-";
            for (int32_t i = 0; i < m2->machines.size(); ++i)
                if (m2->machines.at(i) == got)
                    answer = hex(uint32_t(i));
            blocks = soundCmdAfter();
        } else if (op == "sm2x") {   // the second machine's stop by id n, frames m, only the held ones when k
            albw::sound::SoundSystem::sInstance->machine2->stopPlaying(uint32_t(n), int32_t(uint32_t(m)),
                                                                        int32_t(uint32_t(k)));
            blocks = soundCmdAfter();
        } else if (op == "sm3n" || op == "sm3w" || op == "sm3c" || op == "sm3e") {   // third machine n's calls
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            albw::sound::MusicMachine3* x = m2->machines.at(int32_t(n));
            if (op == "sm3n") {
                answer = hex(uint8_t(x->startNow(m2->part64, uint32_t(m))));
            } else if (op == "sm3w") {
                x->startOrWait(int32_t(uint32_t(m)));
            } else if (op == "sm3c") {
                x->chooseState(uint32_t(m));
            } else {
                float v;
                const uint32_t bits = uint32_t(m);
                std::memcpy(&v, &bits, 4);
                x->setSoundE4(v);
            }
            blocks = soundCmdAfter();
        } else if (op == "sm3st") {   // third machine n's state changed to m
            albw::sound::SoundSystem::sInstance->machine2->machines.at(int32_t(n))->state.changeState(int32_t(m));
            blocks = soundCmdAfter();
        } else if (op == "sm2w") {   // the second machine's +0x1A4 (a byte), +0x128 or +0x1A8, or a count alone
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            if (n == 0x1A4)
                m2->m1A4 = uint8_t(m);
            else if (n == 0x1A5)
                m2->m1A5 = uint8_t(m);
            else if (n == 0x128)
                m2->m128 = uint32_t(m);
            else if (n == 0x164)
                m2->nodes.ptrNum = int32_t(m);
            else if (n < 0x64)
                m2->lists[(n - 0x1C) / 0x10].count = int32_t(m);
            else
                m2->m1A8 = uint32_t(m);
        } else if (op == "sbit") {   // the first machine's setBit
            albw::sound::SoundSystem::sInstance->machine1->setBit(int32_t(uint32_t(n)));
            blocks = soundCmdAfter();
        } else if (op == "sdemo") {   // the demo made (1) or none
            static albw::Demo* demo = new albw::Demo();
            albw::Demo::sInstance = n ? demo : nullptr;
        } else if (op == "ssave") {   // the object at 0x0070B728 with +0x44 n, or none (ffffffff)
            static albw::Object0070B728 save;
            static TestSave44 part44;
            objtest::renew(save);
            save.m44 = n != 0 ? &part44 : nullptr;
            albw::Object0070B728::sInstance = uint32_t(n) == 0xFFFFFFFFu ? nullptr : &save;
        } else if (op == "srace") {   // the object at 0x0070D858: +0x70, +0x2C0 (lo, hi) and +0x2C8, or none
            std::stringstream again(text);
            std::string skip;
            unsigned long b = 0, lo = 0, hi = 0, v = 0;
            again >> skip >> std::hex >> b >> lo >> hi >> v;
            static albw::Object0070D858 race;
            race.m70 = uint8_t(b);
            race.m2C0 = int64_t((uint64_t(hi) << 32) | uint32_t(lo));
            race.m2C8 = uint32_t(v);
            albw::Object0070D858::sInstance = uint32_t(b) == 0xFFFFFFFFu ? nullptr : &race;
        } else if (op == "slink") {   // the object at 0x0070FB60: none (0), no +0x28 (1), +0x28's +4 the float m (2)
            static albw::Object0070FB60 link;
            static albw::player::WallWay part;
            const uint32_t bits = uint32_t(m);
            std::memcpy(&part.m04, &bits, 4);
            link.m28 = n == 2 ? &part : nullptr;
            link.m10 = nullptr;
            link.m14 = nullptr;
            link.m1C = nullptr;
            link.m2C = nullptr;
            albw::Object0070FB60::sInstance = n ? &link : nullptr;
        } else if (op == "sstream") {   // the stream's info: read or not, then its words
            std::stringstream again(text);
            std::string skip;
            unsigned long ok = 0, l = 0, a = 0, b = 0, c = 0;
            again >> skip >> std::hex >> ok >> l >> a >> b >> c;
            gLibrary.streamRead = ok != 0;
            gLibrary.stream.loop = int8_t(uint8_t(l));
            gLibrary.stream.m04 = uint32_t(a);
            gLibrary.stream.m08 = uint32_t(b);
            gLibrary.stream.m0C = uint32_t(c);
        } else if (op == "snode") {   // the second machine's second node's value, as the float with bits n
            float v;
            const uint32_t bits = uint32_t(n);
            std::memcpy(&v, &bits, 4);
            albw::sound::SoundSystem::sInstance->machine2->nodes.at(1)->value = v;
        } else if (op == "ssnd") {   // a start's result, the virtual +0x14's answer, and whether sounds are streams
            gLibrary.startResult = uint32_t(n);
            gLibrary.v14 = uint32_t(m);
            gLibrary.streams = uint32_t(k);
        } else if (op == "sscene") {   // the object at 0x00709DF8 with +0x18 the byte n, or none (ffffffff)
            static albw::Object00709DF8 scene;
            objtest::renew(scene);
            scene.room.kind = int8_t(uint8_t(n));
            scene.room.number = int32_t(uint32_t(m));   // 'sscene k n a': the number and +0x20 (0 when not given)
            scene.room.m08 = int16_t(uint16_t(k));
            albw::Object00709DF8::sInstance = uint32_t(n) == 0xFFFFFFFFu ? nullptr : &scene;
        } else if (op == "smap") {   // the object at 0x0070C8E0: kind n's +0x00, count and rows (when r) by group
            static albw::Object0070C8E0 map;
            static albw::MapRow rows[8];
            std::stringstream again(text);
            std::string skip;
            unsigned long kind = 0, first = 0, count = 0, r = 0, g = 0;
            const bool none = !(again >> skip >> std::hex >> kind >> first >> count >> r);
            objtest::renew(map);
            for (albw::MapRow& row : rows)
                row = albw::MapRow();
            for (uint32_t i = 0; i < 8 && again >> g; ++i)
                rows[i].group = uint32_t(g);
            albw::MapKind& rowsOf = map.kinds[kind < 0x40 ? kind : 2];
            rowsOf.m00 = int32_t(uint32_t(first));
            rowsOf.count = uint32_t(count);
            rowsOf.rows = r ? rows : nullptr;
            albw::Object0070C8E0::sInstance = none ? nullptr : &map;
        } else if (op == "sflag") {   // the flag n set (m 1) or cleared in the object at 0x0070B728
            albw::Object0070B728::sInstance->setFlag(uint32_t(n), m != 0);
        } else if (op == "spool") {   // an entry at the end of the pool's (+0x3C) second list, with a handle
            std::stringstream again(text);
            std::string skip;
            unsigned long h = 0, soundId = 0, e0 = 0, b = 0;
            again >> skip >> std::hex >> h >> soundId >> e0 >> b;
            albw::sound::Entry109A64* e = albw::sound::SoundSystem::sInstance->takeEntry();
            e->handle = &e->handle20;
            e->mE0 = int32_t(uint32_t(e0));
            e->m109 = uint8_t(b);
            e->handle20.sound = h ? gLibrary.newSound(uint32_t(soundId)) : nullptr;
        } else if (op == "slinkk") {   // Link's +0x10 with its +0x40C's +0x28 n, or none (ffffffff)
            static albw::player::Player& part10 = *::new albw::player::Player;   // never taken out: his end tells the sound system
            part10.part40C.m28[0] = int32_t(uint32_t(n));
            albw::Object0070FB60::sInstance->m10 = uint32_t(n) == 0xFFFFFFFFu ? nullptr : &part10;
        } else if (op == "sroomm") {   // the room's music chosen with the flag n (into no string when m is 1)
            sead::FixedSafeString<64> name;
            sead::BufferedSafeString buffered(name);
            const bool chosen = m == 1 ? albw::sound::chooseRoomMusic(nullptr, albw::Object00709DF8::sInstance->room,
                                                                      int32_t(uint32_t(n)))
                                       : albw::sound::MusicMachine1::roomMusic(buffered, int32_t(uint32_t(n)));
            answer = hex(chosen ? 1 : 0) + ":" + name.cstr();
            blocks = soundCmdAfter();
        } else if (op == "sm2h") {   // the second machine's function at n called alone
            albw::sound::MusicMachine2* m2 = albw::sound::SoundSystem::sInstance->machine2;
            answer = "-";
            switch (uint32_t(n)) {
            case 0x00295ABC: m2->execute00295ABC(); break;
            case 0x00296434: m2->execute00296434(); break;
            case 0x002960B4: m2->call002960B4(); break;
            case 0x0029699C: m2->call0029699C(); break;
            case 0x002968E0: m2->call002968E0(); break;
            case 0x00296844: m2->call00296844(); break;
            case 0x00540988: answer = hex(m2->busy() ? 1 : 0); break;
            default:
                std::fprintf(stderr, "startup_cli: sm2h: not one of the second machine's functions\n");
                return 2;
            }
            blocks = soundCmdAfter();
        } else if (op == "sm2st") {   // the second machine's state changed to n
            albw::sound::SoundSystem::sInstance->machine2->state.changeState(int32_t(uint32_t(n)));
            blocks = soundCmdAfter();
        } else if (op == "sm2s") {   // 0x0058791C with the name
            answer = hex(albw::sound::SoundSystem::sInstance->soundPlays(sead::SafeString(musicName(word).c_str())) ? 1 : 0);
        } else if (op == "slinkd") {   // Link's +0x10 with its byte +0x598 n
            static albw::player::Player& part10 = *::new albw::player::Player;   // never taken out: his end tells the sound system
            part10.m598 = uint8_t(n);
            albw::Object0070FB60::sInstance->m10 = &part10;
        } else if (op == "sdark") {   // the dark field's rule for the room of 'sscene'
            albw::player::StateMachineHost& host = albw::player::gameHost();
            answer = hex(host.call58843C(host.object711F50(), &albw::Object00709DF8::sInstance->room) != 0);
        } else if (op == "sfield") {   // the music of the room of 'sscene' over n frames, with the flag m
            albw::player::StateMachineHost& host = albw::player::gameHost();
            host.call4EC4FC(host.object711F50(), int32_t(uint32_t(n)), int32_t(uint32_t(m)));
            blocks = soundCmdAfter();
        } else if (op == "sworld") {   // the object at 0x00706E20 with no actors, or none (ffffffff)
            gActors.clear();
            gSlots.clear();
            gSlots.reserve(8);
            gWorld.begin = gWorld.end = gSlots.data();
            albw::Object00706E20::sInstance = uint32_t(n) == 0xFFFFFFFFu ? nullptr : &gWorld;
        } else if (op == "sactor") {   // an actor in the next slot: its class, kind, +0x2D7, +0x2E0 and +0x2CC
            std::stringstream again(text);
            std::string skip;
            unsigned long y = 0, kind = 0, d7 = 0, e0 = 0, cc = 0;
            std::string kindText;
            again >> skip >> std::hex >> y >> kindText >> d7 >> e0 >> cc;
            const albw::GameTables& t = albw::gameTables();
            kind = kindText == "ka" ? t.actorKind00693814 : kindText == "kb" ? t.actorKind00693810
                 : kindText == "kz" ? t.actorKind00693700 : std::strtoul(kindText.c_str(), nullptr, 16);
            static albw::ActorProfile infos[8];
            if (y == 2) {
                gActors.emplace_back();
                gSlots.push_back(nullptr);
            } else {
                std::unique_ptr<albw::Actor> a;
                if (y)
                    a = std::make_unique<objtest::QuietActor<albw::Actor006F64F4>>();
                else
                    a = std::make_unique<objtest::QuietActor<>>();
                albw::ActorProfile& info = infos[gActors.size()];
                info.id = uint32_t(kind);
                a->profile = &info;
                a->m2D7 = uint8_t(d7);
                a->m2E0 = uint32_t(e0);
                a->m2CC = uint32_t(cc);
                a->list3F8.offset = 0x20;   // the sound objects' node20 (startup_soundcmd.py's 'sactor')
                gSlots.push_back(a.get());
                gActors.push_back(std::move(a));
            }
            gWorld.begin = gSlots.data();
            gWorld.end = gSlots.data() + gSlots.size();
        } else if (op == "ssavev") {   // what the save object's virtual +0x2C answers
            gSaveAnswer = uint32_t(n);
        } else if (op == "slinkh") {   // Link's +0x1C with +0x04 the float of bits n, +0x00 of m and +0x08 of k
            static float part[3];
            const uint32_t bits[3] = {uint32_t(m), uint32_t(n), uint32_t(k)};
            std::memcpy(part, bits, sizeof part);
            albw::Object0070FB60::sInstance->m1C = part;
        } else if (op == "slinkc") {   // Link's +0x2C with its word n
            static uint32_t part;
            part = uint32_t(n);
            albw::Object0070FB60::sInstance->m2C = &part;
        } else if (op == "scred") {   // the scene's +0x14: its +0xF4 in state n of 8 with +0x169 m, or none
            if (uint32_t(n) == 0xFFFFFFFFu) {
                albw::Object00709DF8::sInstance->m14 = nullptr;
            } else {
                gCredX.state.count = 0;
                gCredX.state.previous = -1;
                gCredX.state.owner = &gCredX;
                gCredX.state.stateCount = 8;
                gCredX.state.enter = gCredEnter;
                gCredX.state.execute = gCredEnter + 8;
                gCredX.state.exit = gCredExit;
                gCredX.state.current = int8_t(uint8_t(n));
                gCredX.m169 = uint8_t(m);
                gCredY.mF4 = &gCredX;
                albw::Object00709DF8::sInstance->m14 = &gCredY;
            }
        } else if (op == "spos") {   // where the stream plays
            gLibrary.position = int32_t(uint32_t(n));
        } else if (op == "sm1w") {   // the first machine's word at n (+0x3C, +0x44 to +0x54, +0xD8's bytes)
            albw::sound::MusicMachine1* m1 = albw::sound::SoundSystem::sInstance->machine1;
            if (n == 0x3C) {
                m1->m3C = uint32_t(m);
            } else if (n >= 0x44 && n <= 0x50) {
                m1->m44[(n - 0x44) / 4] = int32_t(uint32_t(m));
            } else if (n == 0x54) {
                m1->m54 = uint32_t(m);
            } else if (n == 0xD8) {
                m1->mD8 = uint8_t(m);
                m1->mD9 = uint8_t(m >> 8);
                m1->mDA = uint8_t(m >> 16);
                m1->mDB = uint8_t(m >> 24);
            } else {
                std::fprintf(stderr, "startup_cli: sm1w: no word at 0x%lx\n", n);
                return 2;
            }
        } else if (op == "sm1x") {   // the first machine's dungeon, field or special-place handler at n
            albw::sound::MusicMachine1* m1 = albw::sound::SoundSystem::sInstance->machine1;
            switch (uint32_t(n)) {
            case 0x00259388: m1->execute00259388(); break;
            case 0x00259460: m1->execute00259460(); break;
            case 0x00259800: m1->execute00259800(); break;
            case 0x00259850: m1->execute00259850(); break;
            case 0x00259C6C: m1->execute00259C6C(); break;
            case 0x0025A374: m1->execute0025A374(); break;
            case 0x0025A460: m1->execute0025A460(); break;
            case 0x0025A56C: m1->execute0025A56C(); break;
            case 0x0025A878: m1->execute0025A878(); break;
            case 0x0025AC00: m1->execute0025AC00(); break;
            case 0x0025AE8C: m1->exit0025AE8C(0); break;
            case 0x0025AEE8: m1->enter0025AEE8(); break;
            case 0x00259D28: m1->execute00259D28(); break;
            case 0x0025A258: m1->execute0025A258(); break;
            case 0x00259E44: m1->execute00259E44(); break;
            case 0x0025A668: m1->execute0025A668(); break;
            case 0x0025A4B0: m1->execute0025A4B0(); break;
            default:
                std::fprintf(stderr, "startup_cli: sm1x: not one of the first machine's dungeon handlers\n");
                return 2;
            }
            blocks = soundCmdAfter();
        } else if (op == "slink14") {   // Link's +0x14 with +0x42 n, or none (ffffffff)
            static objtest::MadeMachine part14;
            part14.renew().current = int16_t(uint16_t(n));
            albw::Object0070FB60::sInstance->m14 = uint32_t(n) == 0xFFFFFFFFu ? nullptr : &part14.get();
        } else if (op == "smap1") {   // the object at 0x0070C8E0 with every flag clear: no +0x40 (0), kind 0x3F (1), with
                                      // its four rows and the first current (2)
            static albw::Object0070C8E0 map1;
            static albw::MapRow rows40[4];
            objtest::renew(map1);
            for (albw::MapRow& row : rows40)
                row = albw::MapRow();
            albw::MapKind& current = map1.kinds[0x3F];
            map1.m40 = n ? &current : nullptr;
            if (n == 2) {
                current.count = 4;
                current.rows = rows40;
                current.m10 = rows40;
            }
            static albw::MapRow rows1[8];
            for (albw::MapRow& row : rows1)
                row = albw::MapRow();
            std::stringstream again(text);
            std::string skip;
            unsigned long p = 0, kind = 0, first = 0, count = 0, g = 0;
            if (again >> skip >> std::hex >> p >> kind >> first >> count) {
                for (uint32_t i = 0; i < 8 && again >> g; ++i)
                    rows1[i].group = uint32_t(g);
                albw::MapKind& rowsOf = map1.kinds[kind < 0x40 ? kind : 2];
                rowsOf.m00 = int32_t(uint32_t(first));
                rowsOf.count = uint32_t(count);
                rowsOf.rows = rows1;
            }
            albw::Object0070C8E0::sInstance = uint32_t(n) == 0xFFFFFFFFu ? nullptr : &map1;
        } else if (op == "smapb") {   // flag m of the set n
            albw::Object0070C8E0* map1 = albw::Object0070C8E0::sInstance;
            if (n == 1) {   // the current row's +0x1C, reaching the next rows as the setter does
                map1->m40->setFlag(uint32_t(m), true);
            } else {
                uint32_t* set = n == 0 ? map1->m76A4 : n == 2 ? map1->m40->bits11C + 8 : map1->m40->bits11C;
                set[uint32_t(m) >> 5] |= 1u << (uint32_t(m) & 31);
            }
        } else if (op == "sflagset") {   // 0x001BB754 on the object's +0x40 with the flag n, set (m 1) or cleared
            albw::Object0070C8E0::sInstance->m40->setFlag(uint32_t(n), m != 0);
        } else if (op == "sflagof") {   // 0x005822A0 with the flag n and the bank m
            answer = hex(albw::Object0070C8E0::sInstance->flagOf(uint32_t(n), uint32_t(m)) ? 1 : 0);
        } else if (op == "srec") {   // the first machine's record given pool entry n, or none
            albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
            sys->machine1->part78.entry = uint32_t(n) == 0xFFFFFFFFu ? nullptr : sys->pool3C->entries.at(int32_t(n));
        } else if (op == "sentv") {   // pool entry n's +0x100 (bits m), +0x108 k and +0x110
            std::stringstream again(text);
            std::string skip;
            unsigned long e = 0, v = 0, a = 0, b = 0;
            again >> skip >> std::hex >> e >> v >> a >> b;
            albw::sound::Entry109A64* x = albw::sound::SoundSystem::sInstance->pool3C->entries.at(int32_t(e));
            const uint32_t bits = uint32_t(v);
            std::memcpy(&x->m100, &bits, 4);
            x->m108 = uint8_t(a);
            x->m110 = uint8_t(b);
        } else if (sound_frame_ops::op(op, text, answer, blocks)) {
            // the sound system's work at the start of its frame (startup_sound_frame.py)
        } else if (sound_end_ops::op(op, text, answer, blocks)) {
            // and at its end (startup_sound_end.py)
        } else if (placed_sound_ops::op(op, text, answer, blocks)) {
            // a placed actor's sounds by name (startup_placed_sound.py)
        } else if (sound_play_ops::op(op, text, answer, blocks)) {
            // a link's sounds started, stepped and stopped (sound_play_read.py)
        } else if (world_sound_ops::op(op, text, answer, blocks)) {
            // what the world tells the sound (startup_world_sound.py)
        } else if (sceneSoundOp(op, text, answer, blocks)) {
            // the sound at a scene change (startup_soundcmd.py)
        } else if (soundEntryOp(op, word, text, answer, blocks)) {
            // the sound entries, groups and sound objects (startup_soundcmd.py)
        } else if (op == "sp24") {   // the archive player's byte +0x148
            albw::sound::SoundSystem::sInstance->part24->m148 = uint8_t(n);
        } else if (op == "saudion") {   // the audio manager's archive player set to null (startup_soundcmd.py)
            albw::sound::AudioMgr::sInstance->player = nullptr;
        } else if (op == "ssysn") {   // the sound system's pointer at n set to null (startup_soundcmd.py)
            albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
            switch (n) {
            case 0x24: sys->part24 = nullptr; break;
            case 0x30: sys->part30 = nullptr; break;
            case 0x34: sys->part34 = nullptr; break;
            case 0x38: sys->pool38 = nullptr; break;
            case 0x3C: sys->pool3C = nullptr; break;
            case 0x40: sys->ring40 = nullptr; break;
            case 0x4C: sys->machine2 = nullptr; break;
            default: return 2;
            }
        } else if (op == "ssysw") {   // the sound system's word at n: +0x58, whether Link is there; +0x60 to +0x68
            static objtest::Bare<albw::player::Player> link;
            if (n == 0x58)
                albw::sound::SoundSystem::sInstance->player = m ? &link.get() : nullptr;
            else if (n >= 0x60 && n <= 0x68)
                albw::sound::SoundSystem::sInstance->m60[(n - 0x60) / 4] = uint32_t(m);
            else
                return 2;
        } else if (op == "sm3x" || op == "sm3l") {   // third machine n's handler at m, or its 0x002589F8 (m, k)
            albw::sound::MusicMachine3* x = albw::sound::SoundSystem::sInstance->machine2->machines.at(int32_t(n));
            if (op == "sm3l") {
                x->checkLoop(int32_t(uint32_t(m)), int32_t(uint32_t(k)));
            } else {
                switch (uint32_t(m)) {
                case 0x00257A68: x->execute00257A68(); break;
                case 0x0025808C: x->execute0025808C(); break;
                case 0x002587A8: x->execute002587A8(); break;
                case 0x002583E4: x->execute002583E4(); break;
                case 0x0025915C: x->execute0025915C(); break;
                case 0x002585A0: x->execute002585A0(); break;
                case 0x0025862C: x->execute0025862C(); break;
                case 0x00258890: x->execute00258890(); break;
                case 0x00258B6C: x->execute00258B6C(); break;
                default:
                    std::fprintf(stderr, "startup_cli: sm3x: not one of the third machine's handlers\n");
                    return 2;
                }
            }
            blocks = soundCmdAfter();
        } else if (op == "seng") {   // the engine singleton's byte +0x25
            albw::EngineSingleton::sInstance->m25 = uint8_t(n);
        } else if (op == "sinfo") {   // the archive's answers for any sound: its player id, user parameter and word
            gLibrary.playerId = uint32_t(n);
            gLibrary.userParam = uint32_t(m);
            gLibrary.userWord = uint32_t(k);
        } else if (op == "popen") {   // the opened archive's state made up, and the library's answers
            std::stringstream again(text);
            std::string skip;
            unsigned long p = 0, archive = 0, item = 0, level = 0, f0 = 0, f1 = 0, b0 = 0, b1 = 0;
            again >> skip >> std::hex >> p >> archive >> item >> level >> f0 >> f1 >> b0 >> b1;
            gLibrary.archive = archive != 0;
            gLibrary.id = uint32_t(item);
            gLibrary.level = int32_t(uint32_t(level));
            gLibrary.fx[0] = f0 != 0;
            gLibrary.fx[1] = f1 != 0;
            albw::sound::setSoundLibrary(&gLibrary);
            albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
            gPlayers.assign(p, albw::sound::SoundPlayer());
            sys->part24->playerCount = uint32_t(p);
            sys->part24->players = gPlayers.data();
            sys->part24->soundHeap = &gSoundHeap;
            sys->part30->buses = gBuses;
            gOwner.framework = sys->part20;
            const unsigned long busy[2] = {b0, b1};
            for (int b = 0; b < 2; ++b) {
                albw::sound::EffectBus* bus = gBuses[b];
                bus->owner = &gOwner;
                bus->busId = int8_t(b);
                bus->waiting.offset = bus->running.offset = bus->leaving.offset = 0x10;
                bus->leaving.count = busy[b] == 1 ? 1 : 0;
                bus->m3C = busy[b] == 2 ? 1 : 0;
            }
        } else if (op == "aopen") {   // the library's answers for the audio manager's start
            std::stringstream again(text);
            std::string skip;
            unsigned long v[10] = {};
            again >> skip >> std::hex;
            for (unsigned long& x : v)
                again >> x;
            gLibrary.archive = v[0] != 0;
            gLibrary.available = v[1] != 0;
            gLibrary.mode = int32_t(uint32_t(v[2]));
            gLibrary.ws = uint32_t(v[3]);
            gLibrary.us = uint32_t(v[4]);
            gLibrary.pm = uint32_t(v[5]);
            gLibrary.sb = uint32_t(v[6]);
            gLibrary.ua = uint32_t(v[7]);
            gLibrary.s3 = uint32_t(v[8]);
            gLibrary.start3d = v[9] != 0;
            albw::sound::setSoundLibrary(&gLibrary);
        } else if (op == "abus") {   // the bus part's bus n: its running list's count set to m
            albw::sound::SoundSystem::sInstance->part30->buses[n]->running.count = int32_t(m);
        } else if (op == "aset") {   // a member of the sound system's objects, by object and 3DS offset
            std::stringstream again(text);
            std::string skip, which;
            unsigned long off = 0, v = 0;
            again >> skip >> which >> std::hex >> off >> v;
            albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
            const uint32_t w = uint32_t(v);
            float f;
            std::memcpy(&f, &w, 4);
            if (which == "f" && off == 0x5C) {
                sys->part20->userWorkOnly = uint8_t(w);
            } else if (which == "p" && off == 0x168) {
                sys->part24->m168 = uint8_t(w);
            } else if (which == "f" && off == 0x8) {
                sys->part20->m08 = w;
            } else if (which == "h") {
                albw::sound::Archive1097A4* h = sys->archive;
                switch (off) {
                case 0x4: h->kind = uint8_t(w); break;
                case 0x8: h->heap = w ? root() : nullptr; break;
                case 0xC: h->soundHeapSize = w; break;
                case 0x10: h->extra = w; break;
                case 0x14: h->scale = f; break;
                case 0x18: h->m18 = w; break;
                case 0x1C: h->m1C = w; break;
                default: h->memory = w; break;
                }
            } else if (which == "b") {
                if (off == 0x18)
                    sys->part30->buses = nullptr;
                else
                    sys->part30->busCount = int32_t(w);
            } else if (which == "m") {   // the audio manager's started byte
                albw::sound::AudioMgr::sInstance->started = uint8_t(w);
            } else if (which == "l") {
                albw::sound::Links109758* l = sys->links;
                if (off == 0x1C)
                    l->list14.count = 0;   // the members left in place, as the original's word
                else if (off == 0x4)
                    l->framework = nullptr;
                else if (off == 0x8)
                    l->third = nullptr;
                else if (off == 0xC)
                    l->player = nullptr;
                else
                    l->holder = nullptr;
            } else if (which == "p") {
                gPlayers.assign(w, albw::sound::SoundPlayer());
                sys->part24->playerCount = w;
                sys->part24->players = gPlayers.data();
            }
        } else if (op == "aprep") {   // a heap of n bytes in the first root heap, current meanwhile, and the prepare
            // for a task whose word is the list object (m 1) or null
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                gAudioHeap = heap;
                albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
                const objtest::audioprep_image::Blocks before = objtest::audioprep_image::live();
                {
                    sead::ScopedCurrentHeapSetter current(heap);
                    albw::sound::AudioMgr::prepareTask(m ? sys->links : nullptr);
                }
                objtest::BlockImage image;
                objtest::audioprep_image::write(image, gPlayers, &gSoundHeap, before);
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
            heaps.push_back(root());
        } else if (op == "ihook") {   // nn::hid answered by the test's input library from now on
            albw::setInputLibrary(&gInput);
        } else if (op == "iprep") {   // a heap of n bytes in the first root heap, current meanwhile: the input task
            // made in it by its factory, the request's callback, and its prepare (tests/objects/startup_inputprep.py)
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                albw::setInputLibrary(&gInput);
                sead::ScopedCurrentHeapSetter current(heap);
                sead::TaskBase::MakeArg make;
                make.heaps[0] = heap;
                sead::TaskFactoryArg arg{&make, nullptr, nullptr};
                gInputTask = static_cast<sead::ControllerMgr*>(sead::createControllerMgr(&arg));
                answer += "," + hex(addr(gInputTask));
                if (gInputTask) {
                    sead::ControllerMgr::makeInstance(gInputTask);
                    gInputTask->prepare();
                    objtest::BlockImage image;
                    objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_, gGameInputMade);
                    std::ostringstream printed;
                    image.print(printed);
                    blocks = printed.str();
                }
            }
            heaps.push_back(root());
        } else if (op == "icalc" || op == "istick" || op == "ibound" || op == "itkey" || op == "irep") {
            // 'icalc n v0..v16': n frames of the task's method with the reads' answers; 'istick lx ly rx ry prev hold
            // release': the controller's derived bits with stick directions on; 'ibound x0 y0 x1 y1 flag': its pointer's
            // bound and flag bits set; 'irep d p': every pad bit's repeat delay and pulse (tests/objects/startup_inputprep.py)
            std::stringstream again(text);
            std::string skip;
            again >> skip >> std::hex;
            uint32_t x[18] = {};
            for (uint32_t& one : x)
                again >> one;
            if (gInputTask && gInputTask->controllers.ptrNum > 0) {
                sead::ControllerBase& b = gInputTask->controllers.at(0)->base;
                if (op == "icalc") {
                    std::memcpy(gInput.v, x + 1, sizeof(gInput.v));
                    for (uint32_t i = 0; i < x[0]; ++i)
                        gInputTask->slot58();
                } else if (op == "istick") {
                    b.leftStickCrossStartBit = 0x14;   // as 0x00489C30 gives them
                    b.rightStickCrossStartBit = 0x18;
                    b.leftStick[0] = TestInput::f(x[0]);
                    b.leftStick[1] = TestInput::f(x[1]);
                    b.rightStick[0] = TestInput::f(x[2]);
                    b.rightStick[1] = TestInput::f(x[3]);
                    b.leftStickHoldThreshold = b.rightStickHoldThreshold = TestInput::f(x[5]);
                    b.leftStickReleaseThreshold = b.rightStickReleaseThreshold = TestInput::f(x[6]);
                    b.updateDerivativeParams(x[4], false);
                } else if (op == "itkey") {   // made up: the touch key's pad bit
                    b.touchKeyBit = int32_t(x[0]);
                } else if (op == "irep") {   // as sead's setPadRepeat leaves them
                    for (int i = 0; i < 32; ++i) {
                        b.padRepeatDelays[i] = uint8_t(x[0]);
                        b.padRepeatPulses[i] = uint8_t(x[1]);
                    }
                } else {
                    for (int i = 0; i < 4; ++i)
                        b.pointerBound[i] = TestInput::f(x[i]);
                    b.pointerFlag |= x[4];
                }
                objtest::BlockImage image;
                objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_, gGameInputMade);
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
        } else if (op == "iclamp") {
            // 'iclamp min0 min1 min2 max0 max1 max2 mode range scale radius speed last change': the pad reader's clamp
            // set (the floats as bits), as a game that changed it would leave it: the blocks
            std::stringstream again(text);
            std::string skip;
            again >> skip >> std::hex;
            uint32_t x[13] = {};
            for (uint32_t& one : x)
                again >> one;
            if (gInputTask) {
                sead::CtrDevice* d = static_cast<sead::CtrDevice*>(gInputTask->getControlDevice(2));
                albw::StickClamp& k = d->padReaderAt14.clamp;
                for (int i = 0; i < 3; ++i) {
                    k.minimum[i] = int16_t(x[i]);
                    k.maximum[i] = int16_t(x[3 + i]);
                }
                k.mode = uint8_t(x[6]);
                k.range = int16_t(x[7]);
                k.scale = TestInput::f(x[8]);
                k.radius = TestInput::f(x[9]);
                k.speed = TestInput::f(x[10]);
                k.lastLength = TestInput::f(x[11]);
                k.lastChange = TestInput::f(x[12]);
                objtest::BlockImage image;
                objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_, gGameInputMade);
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
        } else if (op == "iatan") {   // sead's atan (0x004905E0) of the float with these bits
            answer = hex(sead::atanIdx(TestInput::f(uint32_t(n))));
        } else if (op == "idel") {   // the last input task destroyed (slot 0, its block not freed): the instance word
            if (gInputTask)
                gInputTask->~ControllerMgr();
            objtest::BlockImage image;
            image.at(objtest::inputprep_image::kInstance)
                .u32(0, sead::ControllerMgr::sInstance ? addr(sead::ControllerMgr::sInstance) : 0);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
            gInputTask = nullptr;
        } else if (op == "ymake" || op == "ybuf") {
            // 'ymake n': a heap of n bytes in the first root heap, current meanwhile: the game's input singleton made
            // (0x0019AB64 with no heap); 'ybuf n': a heap of n bytes, and the singleton's buffer made in it (0x0019ACC8).
            // Then the input task's blocks and the singleton (tests/objects/startup_inputprep.py)
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                if (op == "ymake") {
                    gGameInputMade = true;
                    sead::ScopedCurrentHeapSetter current(heap);
                    answer += "," + hex(addr(albw::GameInput::createInstance(nullptr)));
                } else if (albw::GameInput::sInstance) {
                    albw::GameInput::sInstance->prepareBuffer(heap);
                }
                if (gInputTask) {
                    objtest::BlockImage image;
                    objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_, gGameInputMade);
                    std::ostringstream printed;
                    image.print(printed);
                    blocks = printed.str();
                }
            }
            heaps.push_back(root());
        } else if (op == "yen" || op == "yreg") {
            // 'yen i v': the singleton's wrapper i enabled or not (its byte at +0x144, as sead's setEnable leaves it);
            // 'yreg i c': wrapper i registered again with the input task's first controller (0x004981A4), copying its
            // repeat settings when c is not 0. Then the blocks
            std::stringstream again(text);
            std::string skip;
            uint32_t i = 0, v = 0;
            again >> skip >> std::hex >> i >> v;
            if (albw::GameInput::sInstance && gInputTask && i < uint32_t(albw::GameInput::kWrappers)) {
                sead::ControllerWrapper* w = albw::GameInput::sInstance->wrapper(int32_t(i));
                if (op == "yen")
                    w->isEnable = uint8_t(v);
                else
                    w->registerWith(gInputTask->controllers.at(0), v != 0);
                objtest::BlockImage image;
                objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_, gGameInputMade);
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
        } else if (op == "ysize") {   // the settings' +0x10, +0x1C, +0x20, +0x22 set, then their size with a and b
            std::stringstream again(text);
            std::string skip;
            uint32_t x[6] = {};
            again >> skip >> std::hex;
            for (uint32_t& one : x)
                again >> one;
            if (albw::GameInput* g = albw::GameInput::sInstance) {
                g->settings.m10 = x[0];
                g->settings.m1C = x[1];
                g->settings.m20 = uint16_t(x[2]);
                g->settings.m22 = uint16_t(x[3]);
                answer = hex(g->settings.bufferSize(x[4] != 0, x[5] != 0));
                if (gInputTask) {
                    objtest::BlockImage image;
                    objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_, gGameInputMade);
                    std::ostringstream printed;
                    image.print(printed);
                    blocks = printed.str();
                }
            }
        } else if (op == "ydel") {   // the singleton's disposer destroyed (0x0019ABC8; its block not freed): the two words
            if (albw::GameInput::sSingletonDisposer_)
                albw::GameInput::sSingletonDisposer_->~SingletonDisposer();
            objtest::BlockImage image;
            if (gInputTask)
                objtest::inputprep_image::write(image, *gInputTask, &gInput.touchDevice, &gInput.padDevice_);
            objtest::inputprep_image::gameInputWords(image);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
        } else if (op == "afade" || op == "aslot" || op == "adel" || op == "aheap") {
            std::stringstream again(text);
            std::string skip;
            unsigned long v[6] = {};
            again >> skip >> std::hex;
            for (unsigned long& x : v)
                again >> x;
            albw::sound::AudioMgr* mgr = albw::sound::AudioMgr::sInstance;
            albw::sound::Part493EAC* third = mgr ? mgr->third : nullptr;
            objtest::BlockImage image;
            if (op == "afade") {   // the fade set, the third part's +0x08 and +0x09 set, and its update run
                albw::sound::Fade007A3AAC& g = albw::sound::gFade007A3AAC;
                const uint32_t bits[2] = {uint32_t(v[0]), uint32_t(v[1])};
                std::memcpy(&g.from, &bits[0], 4);
                std::memcpy(&g.to, &bits[1], 4);
                g.frames = int32_t(uint32_t(v[2]));
                g.frame = int32_t(uint32_t(v[3]));
                third->m08 = uint8_t(v[4]);
                third->state = uint8_t(v[5]);
                third->update();
                image.at(addr(third) + 8).u8(0, third->m08);
                image.at(addr(third) + 8).u8(1, third->state);
            } else if (op == "aslot") {   // the third part's +0x08 set and its slot +0x14 asked
                third->m08 = uint8_t(v[0]);
                answer = hex(third->slot14() ? 1 : 0);
            } else {   // the manager deleted, directly or through its heap, its started byte set first
                if (mgr)
                    mgr->started = uint8_t(v[0]);
                if (op == "adel")
                    albw::sound::AudioMgr::deleteInstance();
                else
                    gAudioHeap->destroy();
                const auto* d = albw::sound::AudioMgr::sSingletonDisposer_;
                image.at(0x007165A0).u32(0, addr(albw::sound::AudioMgr::sInstance));
                image.at(0x007165A0).u32(4, d ? d->objectAddress3ds : 0);
                heaps.push_back(root());
            }
            if (op != "aslot") {
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
        } else if (op == "pprep") {   // a heap of n bytes in the first root heap, current meanwhile, and the prepare
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                const bool first = albw::sound::SoundSystem::sInstance->m78[0] == 0;
                {
                    sead::ScopedCurrentHeapSetter current(heap);
                    albw::sound::SoundSystem::sInstance->prepare();
                }
                objtest::BlockImage image;
                objtest::soundprep_image::write(image, gPlayers, gBuses, first);
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
            heaps.push_back(root());
        } else if (op == "pbusy") {   // aux bus n busy (m 1: an effect being taken off; 2: its flag) or free
            albw::sound::EffectBus* bus = gBuses[n & 1];
            bus->leaving.count = m == 1 ? 1 : 0;
            bus->m3C = m == 2 ? 1 : 0;
        } else if (op == "pfree") {   // the library's answers: each aux bus free, the sound system running
            gLibrary.busFree[0] = n != 0;
            gLibrary.busFree[1] = m != 0;
            gLibrary.started = k != 0;
        } else if (op == "pput") {   // holder n, out of the list the prepare put it in, put at the end of bus m's list k (0 waiting, 1 running, 2 being taken off)
            albw::sound::MusicMachine1* m1 = albw::sound::SoundSystem::sInstance->machine1;
            albw::sound::EffectBus* bus = gBuses[m & 1];
            sead::ListNode* node = &(n ? m1->delay : m1->reverb)->node;
            if (node->next)   // running since the prepare, on the bus of its own number
                gBuses[n & 1]->running.erase(node);
            (k == 0 ? bus->waiting : k == 1 ? bus->running : bus->leaving).pushBack(node);
        } else if (op == "pnod") {   // the n'th volume ramp with no delegate
            albw::sound::SoundSystem::sInstance->part24->volumes.at(int32_t(n))->onDone = nullptr;
        } else if (op == "pset") {   // the n'th volume ramp set to the float with bits m over k frames
            float v;
            const uint32_t bits = uint32_t(m);
            std::memcpy(&v, &bits, 4);
            albw::sound::SoundSystem::sInstance->part24->volumes.at(int32_t(n))->set(v, uint32_t(k));
        } else if (op == "pcalc" || op == "atick") {   // a frame of the aux buses (n 0), the archive player (n 1), or
            // the audio manager through its task
            albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
            if (op == "atick") {
                gLibrary.started = n != 0;
                gLibrary.busFree[0] = m != 0;
                gLibrary.busFree[1] = k != 0;
                albw::sound::AudioMgr::calcTask();
            } else if (n) {
                sys->part24->calc();
            } else {
                sys->part30->calc();
            }
            if (op == "pcalc") {
                objtest::BlockImage image;
                objtest::soundprep_image::objects(image, gBuses);
                objtest::soundprep_image::ramps(image, *sys->part24);
                objtest::soundprep_image::volumes(image, gPlayers);
                std::ostringstream printed;
                image.print(printed);
                blocks = printed.str();
            }
        } else if (op == "pparam") {   // a member of the first music machine's reverb (n 0) or delay (1) parameters,
            // by its 3DS offset m, set to k
            albw::sound::MusicMachine1* m1 = albw::sound::SoundSystem::sInstance->machine1;
            const uint32_t v = uint32_t(k);
            float f;
            std::memcpy(&f, &v, 4);
            if (n == 0) {
                albw::sound::DspReverbParameter& p = m1->reverbParams->p;
                switch (m) {
                case 0x4: p.earlyMs = v; break;
                case 0x8: p.fusedMs = v; break;
                case 0xC: p.preDelayMs = v; break;
                case 0x10: p.coloration = f; break;
                case 0x14: p.damping = f; break;
                case 0x18: p.filterSizes = v ? albw::gameTables().filterSizes : nullptr; break;
                case 0x1C: p.earlyGain = f; break;
                case 0x20: p.fusedGain = f; break;
                default: p.highPass = uint8_t(v); break;
                }
            } else {
                albw::sound::DspDelayParameter& p = m1->delayParams->p;
                switch (m) {
                case 0x4: p.delayMs = v; break;
                case 0x8: p.feedback = f; break;
                case 0xC: p.damping = f; break;
                default: p.surround = uint8_t(v); break;
                }
            }
        } else if (op == "pfx" || op == "pattach" || op == "prelease" || op == "pappend" || op == "phand") {
            // an effect function alone on the first music machine's holder n (0 the reverb's, 1 the delay's, 2 none),
            // with a heap of the last number's bytes made in the first root heap (0: the machine's effects heap)
            albw::sound::SoundSystem* sys = albw::sound::SoundSystem::sInstance;
            albw::sound::MusicMachine1* m1 = sys->machine1;
            albw::sound::EffectHolder* holder = n == 2 ? nullptr : n ? m1->delay : m1->reverb;
            long long size = op == "pappend" ? k : 0;
            int32_t pk = 0;
            if (op == "pfx") {
                std::stringstream again(text);
                std::string skip;
                unsigned long h = 0, kind = 0, p = 0, z = 0;
                again >> skip >> std::hex >> h >> kind >> p >> z;
                m = static_cast<long long>(kind);
                pk = int32_t(p);
                size = static_cast<long long>(z);
            }
            Heap* heap = nullptr;
            if (op == "pfx" || op == "pappend")
                heap = size ? ExpHeap::create(uint32_t(size), "TestHeap", root(), 1, false) : m1->fxHeap;
            bool r = false;
            if (op == "pfx") {
                const albw::sound::EffectParams* params =
                    pk == 5 ? static_cast<const albw::sound::EffectParams*>(m1->reverbParams)
                            : pk == 6 ? static_cast<const albw::sound::EffectParams*>(m1->delayParams) : nullptr;
                r = albw::sound::makeEffect(*holder, int32_t(m), params, heap);
            } else if (op == "pattach") {
                r = holder->attachBuffer();
            } else if (op == "prelease") {
                holder->releaseBuffer();
            } else if (op == "phand") {
                r = sys->part20->appendEffect(int8_t(m), holder);
            } else {
                r = sys->appendEffect(int32_t(m), holder, heap);
            }
            answer = hex(r ? 1 : 0);
            objtest::BlockImage image;
            objtest::soundprep_image::objects(image, gBuses);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
            heaps.push_back(root());
        } else if (op == "pvol") {   // the k'th volume ramp set at once to the float with bits m
            albw::sound::Part107C90* p = albw::sound::SoundSystem::sInstance->part24;
            if (uint32_t(n) < uint32_t(p->volumes.size())) {
                float v;
                const uint32_t bits = uint32_t(m);
                std::memcpy(&v, &bits, 4);
                if (albw::sound::Ramp* r = p->volumes.at(int32_t(n)))
                    r->set(v, 0);
            }
            objtest::BlockImage image;
            objtest::soundprep_image::volumes(image, gPlayers);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
        } else if (op == "main") {
            gSoundRan = true;
            gGfxRan = true;
            albw::gpu::State::instance().driver = &gDriver;
            made = albw::runStartUp();
            fw = made.framework;
            // What main hands the run: the framework, the first root heap and its two arguments, as startup_run.py
            // reads them at the call
            const albw::RunArg& a = made.runArg;
            answer = hex(addr(fw)) + "," + hex(addrOf(root())) + ",a,b:" + hex(a.m00) + "," +
                     hex(a.factory == albw::createTaskRoot ? 0x00103C10 : 1);
            for (const sead::TaskCreateArgEntry& e : a.entries) {
                for (uint32_t w : {uint32_t(e.parentHeap ? 1 : 0), e.size, e.reserve, e.adjustSize})
                    answer += "," + hex(w);
                for (uint8_t c : {e.adjust, e.fromTop, e.none})
                    answer += "," + hex(c);
            }
            for (uint32_t w : {uint32_t(a.heapIndex), uint32_t(a.parent ? 1 : 0), uint32_t(reinterpret_cast<uintptr_t>(a.parameter)), uint32_t(a.fader ? 1 : 0), uint32_t(a.from ? 1 : 0),
                               uint32_t(a.result ? 1 : 0), uint32_t(a.linked ? 1 : 0)})
                answer += "," + hex(w);
            answer += "," + hex(uint32_t(a.m74)) + "," + hex(a.m78) + "," + hex(a.callback ? 1 : 0) + "," + hex(made.runArg2.m00) +
                      "," + hex(uint32_t(made.runArg2.m04));
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (op == "gsize") {   // the two screens' sizes for the next "gfx" runs
            std::istringstream in(text.substr(5));
            for (int i = 0; i < 4; ++i) {
                int v = 0;
                in >> v;
                gSizes[i] = float(v);
            }
        } else if (op == "vflag") {   // the VRAM flag set
            nn::gx::sVramFlag = 1;
        } else if (op == "noalloc") {   // the framework's creation argument without the graphics allocator
            fw->createArg.allocator = nullptr;
        } else if (op == "mdet") {   // a made-up tree node taken out (startup_run.py)
            sead::TreeNode t[4];   // the node, its parent, its next and its previous sibling
            t[0].parent = n & 2 ? &t[1] : nullptr;
            t[0].next = n & 4 ? &t[2] : nullptr;
            t[0].prev = n & 1 ? &t[3] : nullptr;
            t[1].child = t[2].prev = t[3].next = &t[0];
            t[0].detachSubTree();
            answer.clear();
            for (const sead::TreeNode& one : t)
                for (const sead::TreeNode* p : {one.parent, one.child, one.next, one.prev})
                    answer += p ? std::to_string(p - t) : std::string("-");
        } else if (op == "gsp") {   // whether the GPU service starts
            gDriver.gspOk = n != 0;
        } else if (op == "gfx" || op == "gfxagain") {   // a heap of n bytes for "GraphicSystem", and the framework's slot +0x98 run anew
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                sead::ScopedCurrentHeapSetter current(heap);
                albw::GxAllocator::sInstance->fcramHeap = heap;
                if (op == "gfx")
                    albw::gpu::State::instance().started = 0;
                gGfxRan = true;
                fw->initGraphics(heap, gSizes, gSizes + 2);
                albw::GxAllocator::sInstance->fcramHeap = nullptr;
            }
            heaps.push_back(root());
        } else if (op == "a2") {   // the run's second argument set: stack size and priority
            made.runArg2.m00 = uint32_t(n);
            made.runArg2.m04 = int32_t(m);
        } else if (op == "run") {   // the framework's run (0x00101288), to its slot +0x2C
            albw::startFramework(made);
            objtest::BlockImage image;
            objtest::writeRun(image, *fw);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (objtest::frame_draw_ops::op(text, *fw, gCalls,
                       [](const albw::display::ScreenTarget& t) { return screens(t.setup, addr(&t) + 0x1C); }, answer)) {
        } else if (objtest::scene_steps_ops::op(text, *fw, gCalls,
                       [](const albw::display::ScreenTarget& t) { return screens(t.setup, addr(&t) + 0x1C); }, answer)) {
        } else if (objtest::eye_views_ops::op(text, *fw,
                       [](const albw::display::ScreenTarget& t) { return screens(t.setup, addr(&t) + 0x1C); }, answer, blocks, heaps)) {
        } else if (objtest::capture_ops::op(text, *fw,
                       [](const albw::display::ScreenTarget& t) { return screens(t.setup, addr(&t) + 0x1C); }, answer)) {
        } else if (objtest::shadow_ops::op(text, answer)) {
        } else if (objtest::own_draw_ops::op(text, gCalls, answer)) {
        } else if (objtest::mesh_draw_ops::op(text, gCalls, answer)) {
        } else if (objtest::mesh_lights_ops::op(text, gCalls, answer)) {
        } else if (objtest::mesh_uniforms_ops::op(text, answer)) {
        } else if (text.compare(0, 2, "fe") == 0) {
            gDriver.timed = true;
            objtest::frame_end_ops::op(text, *fw, gCalls, answer);
        } else if (op == "send" || op == "quit" || op == "wait" || op == "qw" || op == "qw20" || op == "state" ||
                   op == "tbyte" || op == "treq" || op == "tentry" || op == "task" || op == "ins" || op == "lock" || op == "unlock" ||
                   op == "tryjam" || op == "trydq" || op == "tpool" || op == "sleep" || op == "lsleep" || op == "bcalc" || op == "acalc" ||
                   op == "cand" || op == "wait1" || op == "door" || op == "dcb" || op == "mpause" || op == "tns" ||
                   op == "nsleep" || op == "vset" || op == "sl3d" || op == "vbl" || op == "vq" || op == "rfac" ||
                   op == "fbyte" || op == "nflag" || op == "gframe" || op == "cflag" || op == "cnest" || op == "glist") {
            // After the run: the Prepare Thread and the first task driven (startup_run.py's thread_op)
            sead::TaskMgr* tm = fw->taskMgr;
            sead::DelegateThread* t = tm->prepareThread;
            auto taskAt = [&](long long i) { return i == 0 ? tm->nullFader : gExtra[size_t(i - 1)]; };
            sead::TaskCreateRequest* request = reinterpret_cast<sead::TaskCreateRequest*>(
                reinterpret_cast<char*>(tm->pool->requests.front()) - offsetof(sead::TaskCreateRequest, node));
            if (op == "send")
                answer = hex(t->sendMessage(n, sead::MessageQueue::BlockType(m)) ? 1 : 0);
            else if (op == "quit")
                t->quit(n != 0);
            else if (op == "wait")
                t->waitDone();
            else if (op == "qw")
                t->quitAndWaitDone(n != 0);
            else if (op == "qw20")
                t->quitAndWaitDoneThroughSlot24(n != 0);
            else if (op == "state")
                answer = hex(tm->changeTaskState(taskAt(m), int32_t(n)) ? 1 : 0);
            else if (op == "tbyte" && n == 0x60)
                taskAt(k)->m60 = uint8_t(m);
            else if (op == "tbyte" && n == 0x61)
                taskAt(k)->m61 = uint8_t(m);
            else if (op == "treq")
                request->task = taskAt(n);
            else if (op == "tpool")
                tm->pool->requests.count = int32_t(n);
            else if (op == "tbyte" && n >= 0x54 && n < 0x58)
                taskAt(k)->made.heapAdjusted[n - 0x54] = uint8_t(m);
            else if (op == "tbyte" && n == 0x58)
                taskAt(k)->made.heapIndex = int32_t(m);
            else if (op == "tbyte" && n == 0x30)
                taskAt(k)->m30 = (taskAt(k)->m30 & ~0xFFu) | uint32_t(m & 0xFF);
            else if (op == "bcalc") {   // a task it makes is numbered and compared
                const bool pending = tm->pool->requests.count > 0 && !request->task;
                tm->beforeCalc();
                if (pending && request->task) {
                    if (request->arg.factory == albw::createTaskRoot) {   // the root task: numbered, written apart
                        gRoot = static_cast<sead::TaskRoot*>(request->task);
                        gExtra.push_back(nullptr);
                    } else {
                        gExtra.push_back(static_cast<sead::NullFaderTask*>(request->task));
                    }
                }
            }
            else if (op == "acalc") {
                // The tasks it will kill: list 5's, and list 2's asked to die that may (canDestroy only locks and reads).
                std::vector<sead::TaskBase*> dying;
                for (sead::ListNode* e = tm->lists[5].front(); e != tm->lists[5].end(); e = e->next)
                    dying.push_back(static_cast<sead::TListMember<sead::TaskBase>*>(e)->data);
                for (sead::ListNode* e = tm->lists[2].front(); e != tm->lists[2].end(); e = e->next) {
                    sead::TaskBase* t3 = static_cast<sead::TListMember<sead::TaskBase>*>(e)->data;
                    if ((t3->m30 & 2) && tm->canDestroy(t3))
                        dying.push_back(t3);
                }
                tm->afterCalc();
                for (sead::NullFaderTask*& e : gExtra)
                    for (sead::TaskBase* d : dying)
                        if (e && static_cast<sead::TaskBase*>(e) == d)
                            e = nullptr;
            } else if (op == "nflag")
                tm->node130.pauseFlag = uint32_t(n);
            else if (op == "fbyte" && n == 0x28)
                fw->m28 = uint8_t(m);
            else if (op == "cand")
                answer = hex(tm->canDestroy(taskAt(n)) ? 1 : 0);
            else if (op == "wait1") {
                const bool pending = tm->pool->requests.count > 0 && !request->task;
                fw->waitForFirstTask();
                // the first task, numbered and compared: given back to the manager's +0x94, or still the request's
                auto* first = static_cast<sead::NullFaderTask*>(tm->m94 ? tm->m94 : pending ? request->task : nullptr);
                if (first && std::find(gExtra.begin(), gExtra.end(), first) == gExtra.end())
                    gExtra.push_back(first);
            }
            else if (op == "cflag") {
                auto* trees = static_cast<sead::MethodTreeMgr49546C*>(fw->methodTreeMgr);
                (n == 0 ? trees->rootCalc : n == 1 ? trees->sysCalc : trees->appCalc).pauseFlag = uint32_t(m);
            } else if (op == "cnest") {
                auto* trees = static_cast<sead::MethodTreeMgr49546C*>(fw->methodTreeMgr);
                trees->sysCalc.attachChild(&trees->appCalc);
                trees->sysCalc.attachChild(&trees->topSysDraw);
            } else if (op == "glist") {
                albw::gpu::State& g = albw::gpu::State::instance();
                albw::gpu::BlockNode* const kept = g.current;
                g.current = nullptr;
                g.listBlock = nullptr;
                g.m12 = 0;
                albw::gpu::startList();
                g.current = kept;
                answer = std::string(g.listBlock ? "1" : "0") + "," + hex(g.m11) + "," + hex(g.m12);
            }
            else if (op == "gframe") {   // startup_run.py's thread_op says what the words are
                albw::gpu::State& g = albw::gpu::State::instance();
                static uint8_t left158;
                std::istringstream more(text.substr(6));
                long long v[9] = {};
                more >> std::hex;
                for (long long& w : v)
                    more >> w;
                fw->m28 = uint8_t(v[0]);
                fw->m14C = uint32_t(v[1]);
                left158 = uint8_t(v[2]);
                fw->m124 = uint32_t(v[3]);
                if (v[4] != 0xF) {
                    albw::gpu::selectBlock(fw->blocks128[fw->m148]);
                    g.current->recordIndex = uint32_t(v[4]);
                    g.current->recordCount = uint32_t(v[5]);
                    g.current->mode = uint32_t(v[6]);
                }
                g.m11 = uint8_t(v[7]);
                g.m12 = 0;
                g.listBlock = nullptr;
                auto kept = albw::AppFramework::sFrameSlot;
                albw::AppFramework::sFrameSlot = [](albw::AppFramework* f, uint32_t at) {
                    gCalls.push_back("F" + hex(at) + "," + hex(f->m158) + "," + hex(albw::gpu::State::instance().current->id) +
                                     "," + hex(uint32_t(albw::display::DisplayState::sInstance->count)));
                    if (at == 0x00322880)
                        f->m158 = left158;
                };
                fw->frame();
                albw::AppFramework::sFrameSlot = kept;
                answer = hex(fw->m28) + "," + hex(fw->m124) + "," + hex(fw->m148) + "," + hex(fw->m14C) + "," + hex(fw->m158) +
                         "," + hex(g.current->id) + "," + hex(g.listBlock ? g.listBlock->id : 0) + "," + hex(g.m11) + "," +
                         hex(g.m12);
            }
            else if (op == "door")
                fw->runLoop();
            else if (op == "dcb") {   // the lock's count, and whether it has an owner
                sead::GameFramework::callback10D3D0(int32_t(n));
                const albw::display::DisplayState* ds = albw::display::DisplayState::sInstance;
                answer = hex(uint32_t(ds->count)) + "," + (ds->owner ? "1" : "0");
            }
            else if (op == "mpause")
                fw->methodTreeMgr->pauseAll(n != 0);
            else if (op == "tns") {
                const int64_t ticks = int64_t(uint64_t(n) | uint64_t(m) << 32);
                answer = hex(uint64_t(nn::os::TickSpanToNanoseconds(ticks)));
            } else if (op == "nsleep")
                nn::os::Sleep(int64_t(uint64_t(n) | uint64_t(m) << 32));
            else if (op == "vset") {
                albw::gpu::State::instance().vblanks[0] = int32_t(n);
                albw::gpu::State::instance().vblanks[1] = int32_t(m);
            } else if (op == "sl3d") {   // the 3D slider's page set, then the slider the cameras use
                const uint32_t bits = uint32_t(n);
                std::memcpy(&nn::os::sliderPage().slider, &bits, 4);
                nn::os::sliderPage().off = uint8_t(m);
                const float slider = nn::os::Get3DSlider();
                uint32_t out;
                std::memcpy(&out, &slider, 4);
                answer = hex(out);
            } else if (op == "vbl") {
                albw::gpu::countVBlank(n ? 1 : 0);
                answer = hex(uint32_t(albw::gpu::State::instance().vblanks[0])) + "," +
                         hex(uint32_t(albw::gpu::State::instance().vblanks[1]));
            } else if (op == "vq")
                answer = hex(uint32_t(albw::gpu::vblankCount(uint32_t(n))));
            else if (op == "rfac")
                request->arg.factory = nullFaderMaker;
            else if (op == "sleep" || op == "lsleep")
                nn::os::SleepThread(int64_t(n));
            else if (op == "lock")
                tm->cs.lock();
            else if (op == "unlock")
                tm->cs.unlock();
            else if (op == "tryjam")
                answer = hex(t->messageQueue.queue.TryJam(intptr_t(n)) ? 1 : 0);
            else if (op == "trydq") {
                intptr_t got = 0;
                answer = t->messageQueue.queue.TryDequeue(&got) ? hex(uint32_t(got)) : "-";
            } else if (op == "ins")
                tm->insertTask(tm->lists[n], taskAt(m));
            else if (op == "task") {   // another NullFaderTask in the manager's heap, its priority n
                Heap* heap = tm->heaps[tm->heapIndex];
                sead::TaskBase::MakeArg made;
                made.heaps[0] = heap;
                void* block = sead::allocFromHeap(sead::NullFaderTask::k3dsSize, heap, 4, sizeof(sead::NullFaderTask));
                if (!block) {
                    std::fprintf(stderr, "startup_cli: no room for another task\n");
                    return 2;
                }
                sead::NullFaderTask* t2 = new (block) sead::NullFaderTask(made, tm, Heap::address3ds(block));
                t2->m61 = uint8_t(n);
                gExtra.push_back(t2);
                answer = hex(addr(block));
            }
            else if (op == "tentry") {
                request->arg.entries[n].adjust = 1;
                request->arg.entries[n].adjustSize = uint32_t(m);
            } else {
                std::fprintf(stderr, "startup_cli: tbyte at an offset it does not know\n");
                return 2;
            }
            objtest::BlockImage image;
            objtest::writeRun(image, *fw);
            for (const sead::NullFaderTask* e : gExtra)
                if (e)
                    objtest::writeTask(image, *e);
            if (gRoot)
                objtest::writeTask(image, *gRoot);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (op == "tcreate" || op == "theaps" || op == "tmake" || op == "tfill" || op == "tkill" ||
                   op == "tdestroy" || op == "tadj" || op == "targ2" || op == "mtctr" || op == "mttry") {
            // After the run: tasks made and killed through the task manager (startup_make.py's operations)
            sead::TaskMgr* tm = fw->taskMgr;
            std::map<std::string, long long> kv;
            std::vector<std::string> keys;
            std::stringstream rest(text);
            std::string item;
            rest >> item;
            const bool keyed = op == "tcreate" || op == "theaps" || op == "tmake" || op == "tfill";
            while (rest >> item) {
                const size_t eq = item.find('=');
                if (eq != std::string::npos) {
                    keys.push_back(item.substr(0, eq));
                    kv[item.substr(0, eq)] = std::strtoll(item.substr(eq + 1).c_str(), nullptr, 16);
                    if (item.size() > eq + 1 && (item[eq + 1] == 'r' || item[eq + 1] == 'n' || item[eq + 1] == 'a' || item[eq + 1] == 'm' || item[eq + 1] == 's'))
                        kv[item.substr(0, eq)] = item[eq + 1];   // the letters stand for themselves
                }
            }
            auto has = [&](const char* key) { return kv.count(key) != 0; };
            auto getw = [&](const std::string& key, long long dflt) { return kv.count(key) ? kv[key] : dflt; };
            auto taskAt = [&](long long i) -> sead::TaskBase* { return i == 0 ? tm->nullFader : gExtra[size_t(i - 1)]; };
            auto heapOf = [&](long long key) -> sead::Heap* {
                return key == 'r' ? root() : key == 'm' ? tm->heaps[0] : key == 's' ? tm->heaps[1] : nullptr;
            };
            sead::TaskCreateArg arg;
            sead::TaskBase::MakeArg madeArg;
            if (keyed) {
                arg.m00 = uint8_t(getw("kind", 0));
                const long long fac = getw("fac", '0');
                arg.factory = fac == 'n' ? nullFaderMaker : fac == 'a' ? sead::createAudioTask
                              : fac == 'r' ? sead::createTaskRender : nullptr;
                for (int i = 0; i < 4; ++i) {
                    const std::string e = "e" + std::to_string(i);
                    sead::TaskCreateArgEntry& en = arg.entries[i];
                    en.parentHeap = heapOf(getw(e + "p", 0));
                    en.size = uint32_t(getw(e + "s", 0));
                    en.reserve = uint32_t(getw(e + "r", 0));
                    if (has((e + "f").c_str()) && en.parentHeap)   // the parent's room plus the signed difference given
                        en.reserve = en.parentHeap->getMaxAllocatableSize(4) + uint32_t(getw(e + "f", 0));
                    en.adjustSize = uint32_t(getw(e + "d", 0));
                    en.adjust = uint8_t(getw(e + "a", 0));
                    en.fromTop = uint8_t(getw(e + "t", 0));
                    en.none = uint8_t(getw(e + "n", 0));
                }
                arg.heapIndex = int32_t(getw("idx", 0));
                const long long par = getw("par", 0);
                arg.parent = par ? taskAt(par) : nullptr;
                arg.parameter = getw("prm", 0) == 'n' ? static_cast<const void*>(tm->nullFader)
                                : reinterpret_cast<const void*>(uintptr_t(getw("prm", 0)));
                arg.m78 = uint8_t(getw("prio", 1));
                arg.callback = getw("cb", 0) ? noteCallback : nullptr;
                arg.result = getw("res", 0) ? &gResultTask : nullptr;
                arg.linked = has("lnk") ? &static_cast<sead::Task*>(taskAt(getw("lnk", 0)))->holder : nullptr;   // task i's holder
                for (int i = 0; i < 4; ++i)
                    madeArg.heaps[i] = heapOf(getw("h" + std::to_string(i), 0));
                madeArg.heapIndex = int32_t(getw("ix", 0));
                gCallbackTask = gResultTask = nullptr;
            }
            (void)has;
            auto fmtBytes = [](const uint8_t* b, int count) {
                std::string out;
                char two[4];
                for (int i = 0; i < count; ++i) {
                    std::snprintf(two, sizeof two, "%02x", b[i]);
                    out += two;
                }
                return out;
            };
            auto dumpArg = [&](const sead::TaskCreateArg& a) {
                std::string out = fmtBytes(&a.m00, 1) + (a.factory == nullFaderMaker ? " n" : a.factory ? " x" : " 0");
                for (const sead::TaskCreateArgEntry& e : a.entries) {
                    const uint8_t flags[3] = {e.adjust, e.fromTop, e.none};
                    out += " " + hex(e.parentHeap ? 1 : 0) + " " + hex(e.size) + " " + hex(e.reserve) + " " + hex(e.adjustSize) +
                           " " + fmtBytes(flags, 3);
                }
                return out + " " + hex(uint32_t(a.heapIndex)) + " " + hex(a.parameter && reinterpret_cast<uintptr_t>(a.parameter) >= 0x100000 ? addr(a.parameter) : uint32_t(reinterpret_cast<uintptr_t>(a.parameter))) +
                       " " + hex(uint32_t(a.m74)) + " " + fmtBytes(&a.m78, 1);
            };
            auto taskAnswer = [&](sead::TaskBase* t) {
                if (!t)
                    return hex(0) + " cb" + hex(addr(gCallbackTask)) + " r" + hex(addr(gResultTask));
                return hex(addr(t)) + " cb" + hex(addr(gCallbackTask)) + " r" + hex(addr(gResultTask));
            };
            auto remember = [&](sead::TaskBase* t) {
                if (!t)
                    return;
                gExtra.push_back(getw("fac", '0') == 'n' ? static_cast<sead::NullFaderTask*>(t) : nullptr);
                gParent[gExtra.size()] = getw("par", 0);
            };
            if (op == "tcreate") {
                sead::TaskBase* t = tm->createTask(arg);
                answer = taskAnswer(t);
                remember(t);
            } else if (op == "tmake") {
                if (getw("own", 0))
                    tm->makeTaskHeaps(madeArg, arg);   // its heaps made first, as 0x0049D4A8 does
                sead::TaskBase* t = tm->makeTask(arg, madeArg);
                answer = taskAnswer(t);
                remember(t);
            } else if (op == "theaps") {
                tm->makeTaskHeaps(madeArg, arg);
                answer.clear();
                for (int i = 0; i < 4; ++i)
                    answer += (i ? " " : "") + hex(madeArg.heaps[i] ? madeArg.heaps[i]->objectAddress3ds : 0);
                answer += " ix" + hex(uint32_t(madeArg.heapIndex));
            } else if (op == "tfill") {
                albw::sound::SoundSystem::sInstance->presetTaskArg(arg);
                answer = dumpArg(arg);
            } else if (op == "targ2") {
                std::stringstream nums(text);
                std::string o2;
                long long kind = 0, fac = 0;
                nums >> o2 >> std::hex >> kind >> fac;
                albw::ScenePartArg a(uint8_t(kind), fac == 1 ? nullFaderMaker : fac ? noteCallbackMaker : nullptr);
                answer = dumpArg(a);
            } else if (op == "tadj") {
                taskAt(n)->adjustAllHeaps();
            } else if (op == "mtctr") {
                fw->methodTreeMgr->cs.cs.counter = int32_t(n);
            } else if (op == "mttry") {
                answer = hex(fw->methodTreeMgr->cs.cs.TryEnter() ? 1 : 0);
            } else {   // tkill, tdestroy
                const nn::os::CriticalSection& lock = fw->methodTreeMgr->cs.cs;
                const bool taken = op == "tkill" || lock.counter > 0 || lock.owner;
                std::vector<size_t> gone;
                if (taken) {
                    std::vector<size_t> todo = {size_t(n)};
                    while (!todo.empty()) {
                        const size_t t = todo.back();
                        todo.pop_back();
                        if (gExtra[t - 1] && gExtra[t - 1]->made.heaps[gExtra[t - 1]->made.heapIndex] && gExtra[t - 1]->m60 != 7)
                            gone.push_back(t);
                        for (const auto& p : gParent)
                            if (size_t(p.second) == t)
                                todo.push_back(p.first);
                    }
                }
                if (op == "tkill")
                    tm->killTask(taskAt(n));
                else
                    tm->destroyTask(taskAt(n));
                for (size_t t : gone)
                    gExtra[t - 1] = nullptr;
            }
            objtest::BlockImage image;
            objtest::writeRun(image, *fw);
            for (const sead::NullFaderTask* e : gExtra)
                if (e)
                    objtest::writeTask(image, *e);
            if (gRoot)
                objtest::writeTask(image, *gRoot);
            std::ostringstream printed;
            image.print(printed);
            blocks = printed.str();
            for (int32_t i = 0; i < HeapMgr::sRootHeaps.count; ++i)
                heaps.push_back(HeapMgr::sRootHeaps.items[i]);
        } else if (op == "again") {
            const std::string t = hex(addr(sead::ThreadMgr::createInstance(root())));
            const std::string g = hex(addr(sead::GlobalRandom::createInstance(root())));
            const std::string r = hex(addr(sead::ResourceMgr::createInstance(root())));
            const std::string f = hex(addr(sead::FileDeviceMgr::createInstance(root())));
            const std::string gx = hex(addr(albw::GxAllocator::createInstance(root())));
            const std::string rr = hex(addr(albw::ResourceRoot::createInstance(root())));
            const std::string s7 = hex(addr(albw::Singleton007125B0::createInstance(root())));
            const std::string s8 = hex(addr(albw::Singleton00712588::createInstance(root())));
            answer = t + "," + g + "," + r + "," + f + "," + gx + "," + rr + "," + s7 + "," + s8;
        } else if (op == "G") {
            sead::GlobalRandom::sSingletonDisposer_->~SingletonDisposer<sead::GlobalRandom>();
            heaps.push_back(root());
        } else if (op == "d") {   // the top screen's display mode set (0x001060C0)
            nn::gx::setDisplayMode(uint32_t(n));
        } else if (op == "D") {   // 0x00103198 with true or false
            albw::AppFramework::selectDisplayMode(n != 0);
        } else if (op == "Z") {   // no graphics allocator
            albw::GxAllocator::sInstance = nullptr;
        } else if (op == "c") {   // the allocator's two regions' cursors set
            albw::GxAllocator::sInstance->vramA->cursor = uint32_t(n);
            albw::GxAllocator::sInstance->vramB->cursor = uint32_t(m);
        } else if (op == "x" || op == "v" || op == "q" || op == "l" || op == "e") {
            // A heap of n bytes in the first root heap, current meanwhile, and the object made anew in it (with the
            // VRAM flag set first for 'v')
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            if (heap) {
                sead::ScopedCurrentHeapSetter current(heap);
                if (op == "x" || op == "v") {
                    if (op == "v")
                        nn::gx::sVramFlag = 1;
                    albw::GxAllocator::sInstance = nullptr;
                    albw::GxAllocator::sSingletonDisposer_ = nullptr;
                    answer += "," + hex(addr(albw::GxAllocator::createInstance(heap)));
                } else if (op == "q") {
                    albw::ResourceRoot::sInstance = nullptr;
                    albw::ResourceRoot::sSingletonDisposer_ = nullptr;
                    answer += "," + hex(addr(albw::ResourceRoot::createInstance(heap)));
                } else if (op == "l") {
                    albw::Singleton007125B0::sInstance = nullptr;
                    albw::Singleton007125B0::sSingletonDisposer_ = nullptr;
                    answer += "," + hex(addr(albw::Singleton007125B0::createInstance(heap)));
                } else {
                    albw::Singleton00712588::sInstance = nullptr;
                    albw::Singleton00712588::sSingletonDisposer_ = nullptr;
                    answer += "," + hex(addr(albw::Singleton00712588::createInstance(heap)));
                }
            }
            heaps.push_back(root());
        } else {   // R, F, M, T: a heap of n bytes in the first root heap, then the managers made in it
            Heap* heap = ExpHeap::create(uint32_t(n), "TestHeap", root(), 1, false);
            answer = hex(heap ? heap->start : 0);
            const bool resources = op == "R" || op == "M";
            const bool files = op == "F" || op == "M";
            if (heap && op == "M")
                HeapMgr::sInstance = nullptr;
            if (heap && resources) {
                sead::ResourceMgr::sInstance = nullptr;
                sead::ResourceMgr::sSingletonDisposer_ = nullptr;
                answer += "," + hex(addr(sead::ResourceMgr::createInstance(heap)));
            }
            if (heap && files) {
                sead::FileDeviceMgr::sInstance = nullptr;
                sead::FileDeviceMgr::sSingletonDisposer_ = nullptr;
                answer += "," + hex(addr(sead::FileDeviceMgr::createInstance(heap)));
            }
            if (heap && op == "M")
                HeapMgr::sInstance = &HeapMgr::sHeapMgr;
            if (heap && op == "T") {
                sead::ThreadMgr::sInstance->initMainThread(heap);
                answer += "," + hex(addrOf(sead::ThreadMgr::sInstance->mainThread));
            }
            heaps.push_back(root());
        }
        std::cout << answer << " | " << state(heaps, op == "main" || op == "run" || op == "gfx" || op == "gfxagain" ? fw : nullptr)
                  << (blocks.empty() || quiet ? "" : " | BL " + blocks) << "\n" << std::flush;
    }
    return 0;
}
