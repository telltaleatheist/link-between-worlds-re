// Puts a room together from the player's own files for the viewer's --scene mode: the stage's static models (MapActor/<name>.bch in the stage's
// archive), their textures, the vertex shaders, and Link's model, then draws it once through the CPU renderer (docs/scene.md). Presentation only.
#pragma once
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "bch.h"
#include "scene.h"
#include "sarc.h"

namespace albw_viewer {

struct SceneReport {
    std::vector<std::string> notes;           // what was left out or could not be drawn, in plain words
    int placed_actors = 0;                    // stage actors whose model was placed
    int models_drawn = 0;                     // models (a file may hold several) handed to the renderer
    int skipped_unnamed = 0, skipped_no_model = 0;
    std::vector<std::string> skipped_names;
    bool link_drawn = false;
    std::string link_where;                   // "the center of the room's floor" and so on: where Link stands and why
    std::string room_name;                    // the placed model the camera is centered on
};

class SceneLoader {
public:
    // `read_all` reads a file of the player's copy (mods first) by path: "World/Byaml/X_stage.byaml", "Archive/X.szs".
    typedef std::function<bool(const std::string& path, std::vector<uint8_t>* out)> ReadFn;
    explicit SceneLoader(ReadFn read_all) : read_(std::move(read_all)) {}

    // Draws `stage`'s room number `room` (0 is the first placed model: the camera and Link are put on it). False when nothing could be drawn;
    // *rep says why.
    bool render(const std::string& stage, int room, albw_gfx::cpu::SceneResult* out, SceneReport* rep);

private:
    struct TexSource {
        std::shared_ptr<const std::vector<uint8_t>> file;
        albw_assets::BchInfo info;
    };
    bool load_archive(const std::string& path, std::shared_ptr<albw_fs::Sarc>* out);
    void add_texture_sources(const std::shared_ptr<albw_fs::Sarc>& sarc);
    void add_texture_source(std::shared_ptr<const std::vector<uint8_t>> file);
    const albw_gfx::cpu::Texture* find_texture(const std::string& name);
    const albw_gfx::shader::Program* find_shader(const std::string& ref, int* entry);
    bool load_shader_bank();

    ReadFn read_;
    std::vector<TexSource> sources_;
    std::map<std::string, std::pair<size_t, size_t>> texture_index_;   // name -> source, texture
    std::map<std::string, albw_gfx::cpu::Texture> decoded_;
    std::shared_ptr<const std::vector<uint8_t>> shader_file_;
    albw_assets::BchModels shader_models_;
    bool shader_tried_ = false;
    std::map<std::string, std::unique_ptr<albw_gfx::shader::Program>> programs_;
};

}  // namespace albw_viewer
