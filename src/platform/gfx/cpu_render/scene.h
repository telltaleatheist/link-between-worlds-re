// A room drawn on the CPU: the stage's static models placed where the stage says, Link standing in it, drawn through the game's
// camera by the CPU renderer into one picture (docs/scene.md). Presentation: the placement of Link and the camera's eye are ours, not the game's
// (nothing here claims to be what the game does). No game byte is in this code: the player's own files come in as bytes.
//
// What is chosen to be drawn is a pure function of what the stage places (choose_room_models); drawing takes the model files, their textures and the
// shader programs from the caller; SceneCache keeps the finished picture so it is drawn once.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "../../assets/bch_anim.h"
#include "cpu_render.h"

namespace albw_gfx {
namespace cpu {

// ---- choosing ----------------------------------------------------------------------------------------------------------------------

// A thing a stage places.
struct ScenePlacement {
    std::string name;               // the actor's NME, empty with none: the model is MapActor/<name>.bch
    float scale[3], rotation[3], position[3];
};

struct SceneChoice {
    std::vector<ScenePlacement> models;      // the stage's actors whose model the archive holds, in the stage's order
    int skipped_unnamed = 0;                 // actors with no name (or the name "Invalid"): their models are not placed
    int skipped_no_model = 0;                // named actors the archive holds no MapActor model for
    std::vector<std::string> skipped_names;  // those names, each once
};

// Those of a stage's actors that are static room models: named, and `has_model(name)` says the archive holds the model for that name.
// Everything else is counted and left out (docs/scene.md says which kinds were skipped).
SceneChoice choose_room_models(const std::vector<ScenePlacement>& placed, const std::function<bool(const std::string& name)>& has_model);

// ---- drawing -----------------------------------------------------------------------------------------------------------------------

// One model file to draw: its bytes, which model of the file, where it stands (scale, euler rotation, translation).
struct SceneModel {
    std::string label;
    std::shared_ptr<const std::vector<uint8_t>> file;
    int model_index = 0;
    bool use_rest_pose = false;              // a skinned model (Link): drawn in its bind pose
    float scale[3] = {1, 1, 1}, rotation[3] = {0, 0, 0}, position[3] = {0, 0, 0};
};

struct SceneAssets {
    // A texture by the name a material gives. Null when the player's files do not hold it.
    std::function<const Texture*(const std::string& name)> texture;
    // The vertex shader of a material's shader name ("2@DefaultShader-s2-nl") and its entry; null when there is none.
    std::function<const shader::Program*(const std::string& ref, int* entry)> shader;
};

struct SceneCamera {
    float target[3] = {0, 0, 0};
    float pitch = 0.95f;                     // radians above the ground, looking down at the target
    float yaw = 0.0f;                        // radians around the up axis: 0 puts the eye on the +z side of the target
    float distance = 20.0f;
};

struct SceneResult {
    int width = 0, height = 0;               // the picture: 400 by 240
    std::vector<uint8_t> rgba;               // row 0 the top
    int meshes_drawn = 0, meshes_skipped = 0;
    long fragments = 0;
    float bounds_min[3] = {0, 0, 0}, bounds_max[3] = {0, 0, 0};   // of the room's models (not Link), when any had vertices
    bool have_bounds = false;
    std::vector<std::string> notes;          // what could not be drawn and why, each once
};

// The box round every vertex of `model` of `file` after the placement: false when it has none.
bool scene_model_bounds(const SceneModel& m, float lo[3], float hi[3]);

// The floor under (x, z) in the models' triangles: the lowest upward-facing surface a vertical line through that point meets. False when it
// meets none.
bool scene_floor_height(const std::vector<SceneModel>& models, float x, float z, float* y);

// Draws `models` through the game's camera (make_game_camera: its projection and quarter turn, turned back to landscape) looking at the camera's
// target, into a 400 by 240 picture. The eye is ours (docs/scene.md). False when no mesh drew; *out then holds the clear color and the notes.
bool render_scene(const std::vector<SceneModel>& models, const SceneAssets& assets, const SceneCamera& camera, SceneResult* out);

// ---- keeping the picture ------------------------------------------------------------------------------------------------------------

// The finished picture of the scene, drawn when the key changes and reused otherwise.
class SceneCache {
public:
    // Returns the picture for `key`, calling `render` first when `key` is not the one held (a render that failed is not tried again for the same key).
    // Null when render failed.
    const SceneResult* get(const std::string& key, const std::function<bool(SceneResult*)>& render);
    int renders() const { return renders_; }
    void clear() { key_.clear(); tried_ = false; ok_ = false; }
private:
    std::string key_;
    SceneResult result_;
    bool tried_ = false, ok_ = false;
    int renders_ = 0;
};

}  // namespace cpu
}  // namespace albw_gfx
