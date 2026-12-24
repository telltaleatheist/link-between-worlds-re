cmake_minimum_required(VERSION 3.20)
project(albw_native LANGUAGES C CXX)

# The native build of the game: a program (src/app) and a library built from upstream's matched sources
# (shared/native_sources.txt, made by tools/native_sources.py). docs/build-native.md says what compiles.
# The one C++ standard of every build: the test builds read it from here too (tools/cxx_standard.py).
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# Game arithmetic rounds each multiply and add separately, as the 3DS's VFP does (docs/arm-arithmetic.md): no fused multiply-add, no fast math,
# in every target.
if(MSVC)
  add_compile_options(/fp:precise)
else()
  add_compile_options(-ffp-contract=off -fno-fast-math)
endif()
set(CMAKE_C_STANDARD 99)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(SDL3 CONFIG REQUIRED)

# The controller and keyboard input (src/platform/input): the 3DS pad state from SDL3 gamepads and the keyboard, with
# a TOML config. Not called by the game yet. Its tests (tests/input) run through tools/test_ledger.py; the target below
# builds the same program by hand.
add_library(albw_input STATIC src/platform/input/toml_lite.cpp src/platform/input/input_config.cpp
                              src/platform/input/pad_input.cpp src/platform/input/stick_repeat.cpp)
target_include_directories(albw_input PUBLIC src/platform/input)
target_link_libraries(albw_input PUBLIC SDL3::SDL3)
add_executable(input_tests EXCLUDE_FROM_ALL tests/input/input_tests.cpp)
target_include_directories(input_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(input_tests PRIVATE albw_input)

# The game's clock (src/platform/clock): 1/60 s logic steps owed from the host's clock, the refresh signal once per
# step, the 3DS tick from game time (docs/clock.md); the frame's wait takes the steps (step_wait.h). It reads its
# config with the input module's TOML reader.
add_library(albw_clock STATIC src/platform/clock/game_clock.cpp src/platform/clock/step_wait.cpp)
target_include_directories(albw_clock PUBLIC src/platform/clock)
target_link_libraries(albw_clock PUBLIC albw_input)
add_executable(clock_tests EXCLUDE_FROM_ALL tests/clock/clock_tests.cpp)
target_include_directories(clock_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(clock_tests PRIVATE albw_clock)

# The one settings file (src/platform/settings) and the string table (src/platform/text); docs/config.md. Not called by
# the game yet.
# Play Coins and the StreetPass mailbox (src/platform/system; docs/play-coins.md, docs/streetpass.md).
add_library(albw_system STATIC src/platform/system/console_settings.cpp src/platform/system/play_coins.cpp src/platform/system/game_coins.cpp src/platform/system/streetpass_box.cpp src/platform/system/streetpass_service.cpp src/platform/system/shadow_links.cpp src/platform/system/save_progress.cpp src/game/streetpass/bounty_rule.cpp)
target_include_directories(albw_system PUBLIC src/platform/system)
target_link_libraries(albw_system PUBLIC albw_input albw_fs albw_text)
# Runtime layouts and menu focus navigation (src/platform/assets/layout, src/platform/ui; docs/touch-screen.md). Not called by the game yet.
add_library(albw_layout STATIC src/platform/assets/layout.cpp src/platform/assets/layout_anim.cpp)
target_include_directories(albw_layout PUBLIC src/platform/assets)
add_library(albw_ui STATIC src/platform/ui/focus_nav.cpp src/platform/ui/page_targets.cpp src/platform/ui/page_states.cpp
    src/platform/ui/menu.cpp src/platform/ui/layout_raster.cpp src/platform/ui/hud.cpp src/platform/ui/hud_draw.cpp src/platform/ui/map_view.cpp)
target_include_directories(albw_ui PUBLIC src/platform/ui)
target_link_libraries(albw_ui PUBLIC albw_layout albw_input)
# Our renderer's base on SDL3's GPU API (src/platform/gfx/renderer; docs/renderer.md). Its shaders are built ahead of time by tools/build_shaders.py.
add_library(albw_renderer STATIC src/platform/gfx/renderer/renderer.cpp src/platform/gfx/renderer/built_shaders.cpp
    src/platform/gfx/renderer/screen_buffers.cpp src/platform/gfx/renderer/frame_drawer.cpp src/platform/gfx/renderer/video_config.cpp)
target_include_directories(albw_renderer PUBLIC src/platform/gfx/renderer)
target_link_libraries(albw_renderer PUBLIC albw_input albw_record albw_texture SDL3::SDL3)
add_executable(renderer_tests EXCLUDE_FROM_ALL tests/gfx/renderer_tests.cpp src/platform/gfx/cpu_render/raster.cpp)
target_include_directories(renderer_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(renderer_tests PRIVATE albw_renderer)
add_library(albw_settings STATIC src/platform/settings/settings.cpp)
target_include_directories(albw_settings PUBLIC src/platform/settings)
target_link_libraries(albw_settings PUBLIC albw_input albw_clock albw_audio albw_fs albw_system albw_renderer)
add_executable(settings_tests EXCLUDE_FROM_ALL tests/settings/settings_tests.cpp)
target_include_directories(settings_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(settings_tests PRIVATE albw_settings)
add_library(albw_text STATIC src/platform/text/string_table.cpp)
target_include_directories(albw_text PUBLIC src/platform/text)
target_link_libraries(albw_text PUBLIC SDL3::SDL3)
add_executable(text_tests EXCLUDE_FROM_ALL tests/text/text_tests.cpp)
target_include_directories(text_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(text_tests PRIVATE albw_text)

# The game's files from the player's dump (a RomFS reader, nothing extracted) and the per-user folders
# (src/platform/fs; docs/romfs.md, docs/folders.md). The game's file devices read through rom_host (docs/file-devices.md).
# The setup kit's 3DS reader (extern/re-setup-kit, a submodule): only the kit pieces albw_fs links are built.
if(NOT EXISTS "${CMAKE_SOURCE_DIR}/extern/re-setup-kit/CMakeLists.txt")
  message(FATAL_ERROR "extern/re-setup-kit is empty: run git submodule update --init")
endif()
# Its setup screen (docs/setup.md) is drawn with our look, not the kit's own.
set(REKIT_FAMILY_THEME "${CMAKE_SOURCE_DIR}/shared/setup/theme.json" CACHE FILEPATH "The setup screen's look")
add_subdirectory(extern/re-setup-kit EXCLUDE_FROM_ALL)
# The kit's core calls one function of its disc module, which it doesn't say; the two need each other. Nothing here reads a disc.
target_link_libraries(rekit_core INTERFACE rekit_disc)
add_library(albw_fs STATIC src/platform/fs/data_files.cpp src/platform/fs/romfs.cpp src/platform/fs/folders.cpp src/platform/fs/game_files.cpp
            src/platform/fs/yaz0.cpp src/platform/fs/sarc.cpp
            src/platform/fs/mods_config.cpp src/platform/fs/save_store.cpp src/platform/fs/game_save_fs.cpp src/platform/fs/rom_host.cpp
            src/platform/fs/sha1.cpp src/platform/fs/code_bin.cpp)
target_include_directories(albw_fs PUBLIC src/platform/fs)
target_link_libraries(albw_fs PUBLIC albw_input rekit_3ds SDL3::SDL3)
target_compile_features(albw_fs PUBLIC cxx_std_20)   # the kit's headers are C++20
add_executable(fs_tests EXCLUDE_FROM_ALL tests/fs/fs_tests.cpp)
target_include_directories(fs_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(fs_tests PRIVATE albw_fs)

# The game's textures decoded to RGBA8 (src/platform/gfx/texture; docs/texture.md). No GPU code, not called by the game yet.
add_library(albw_texture STATIC src/platform/gfx/texture/texture.cpp)
target_include_directories(albw_texture PUBLIC src/platform/gfx/texture)
add_executable(texture_tests EXCLUDE_FROM_ALL tests/gfx/texture_tests.cpp)
target_include_directories(texture_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(texture_tests PRIVATE albw_texture albw_fs)

# The PICA200 texture combiner as exact integer math on one pixel (src/platform/gfx/combiner; docs/combiner.md). No GPU code, not called by the game yet.
add_library(albw_combiner STATIC src/platform/gfx/combiner/combiner.cpp)
target_include_directories(albw_combiner PUBLIC src/platform/gfx/combiner)
add_executable(combiner_tests EXCLUDE_FROM_ALL tests/gfx/combiner_tests.cpp)
target_include_directories(combiner_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(combiner_tests PRIVATE albw_combiner)

# What a game's drawing tells our renderer (src/platform/gfx/record; docs/draw-record.md). No GPU code. The game's code tells a Listener alone
# (draw_record.h); the renderer and the tests link this.
add_library(albw_record STATIC src/platform/gfx/record/draw_record.cpp src/platform/gfx/record/file_lists.cpp)
target_include_directories(albw_record PUBLIC src/platform/gfx/record)
target_link_libraries(albw_record PRIVATE albw_assets)   # the model files' own lists
add_executable(record_tests EXCLUDE_FROM_ALL tests/gfx/record_tests.cpp)
target_include_directories(record_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(record_tests PRIVATE albw_record)
add_executable(file_lists_tests EXCLUDE_FROM_ALL tests/gfx/file_lists_tests.cpp src/game/engine/viewport_math.cpp)   # the model files' own lists, against their words
target_include_directories(file_lists_tests PRIVATE ${CMAKE_SOURCE_DIR} src)
target_link_libraries(file_lists_tests PRIVATE albw_record albw_fs)

# The PICA200 fragment lighting as a CPU reference (src/platform/gfx/lighting; docs/lighting.md). No GPU code, not called by the game yet.
add_library(albw_lighting STATIC src/platform/gfx/lighting/lighting.cpp)
target_include_directories(albw_lighting PUBLIC src/platform/gfx/lighting)
add_executable(lighting_tests EXCLUDE_FROM_ALL tests/gfx/lighting_tests.cpp)
target_include_directories(lighting_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(lighting_tests PRIVATE albw_lighting)

# The PICA200 vertex shader as a CPU reference (src/platform/gfx/shader; docs/shader.md): the DVLB reader, the interpreter, the disassembler.
add_library(albw_shader STATIC src/platform/gfx/shader/shader_float24.cpp src/platform/gfx/shader/shader_binary.cpp src/platform/gfx/shader/shader_run.cpp
            src/platform/gfx/shader/shader_disasm.cpp)
target_include_directories(albw_shader PUBLIC src/platform/gfx/shader)
add_executable(shader_tests EXCLUDE_FROM_ALL tests/gfx/shader_tests.cpp)
target_include_directories(shader_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(shader_tests PRIVATE albw_shader)

# The texture files' headers read (src/platform/assets; docs/texture-files.md): BFLIM footers, CTPK packs, BCH texture lists.
add_library(albw_assets STATIC src/platform/assets/texture_info.cpp src/platform/assets/lim.cpp src/platform/assets/ctpk.cpp
            src/platform/assets/bch.cpp src/platform/assets/bch_view.cpp src/platform/assets/bch_lists.cpp src/platform/assets/bch_material.cpp src/platform/assets/bch_model.cpp src/platform/assets/bch_anim.cpp src/platform/assets/font.cpp src/platform/assets/font_layout.cpp src/platform/assets/message.cpp src/platform/assets/message_text.cpp src/platform/assets/message_project.cpp src/platform/assets/region.cpp)
target_include_directories(albw_assets PUBLIC src/platform/assets)
target_link_libraries(albw_assets PUBLIC albw_texture albw_combiner)
add_executable(texture_files_tests EXCLUDE_FROM_ALL tests/assets/texture_files_tests.cpp)
target_include_directories(texture_files_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(texture_files_tests PRIVATE albw_assets albw_fs)
add_executable(material_tests EXCLUDE_FROM_ALL tests/assets/material_tests.cpp)
target_include_directories(material_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(material_tests PRIVATE albw_assets)
add_executable(model_tests EXCLUDE_FROM_ALL tests/assets/model_tests.cpp)
target_include_directories(model_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(model_tests PRIVATE albw_assets)

add_executable(anim_tests EXCLUDE_FROM_ALL tests/assets/anim_tests.cpp)
target_include_directories(anim_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(anim_tests PRIVATE albw_assets)
add_executable(font_tests EXCLUDE_FROM_ALL tests/assets/font_tests.cpp)
target_include_directories(font_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(font_tests PRIVATE albw_assets albw_fs)
add_executable(region_tests EXCLUDE_FROM_ALL tests/assets/region_tests.cpp)
target_include_directories(region_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(region_tests PRIVATE albw_assets)
add_executable(message_tests EXCLUDE_FROM_ALL tests/assets/message_tests.cpp)
target_include_directories(message_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(message_tests PRIVATE albw_assets albw_fs)

# The CPU layout renderer (src/platform/ui/layout_raster; docs/layout-raster.md): the touch screen's pages drawn into an image. Not called by the game yet.
target_link_libraries(albw_ui PUBLIC albw_assets albw_texture albw_combiner)
add_executable(layout_raster_tests EXCLUDE_FROM_ALL tests/ui/layout_raster_tests.cpp)
target_include_directories(layout_raster_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(layout_raster_tests PRIVATE albw_ui)

# The game's tables read from the player's code.bin (src/game/common/game_tables.h), shared by the game and the platform
# layer, with the program's deliberate stops (not_ported.h).
add_library(albw_tables STATIC src/game/common/game_tables.cpp src/game/common/entry_actor.cpp src/game/common/room_exit.cpp src/game/common/not_ported.cpp)
target_include_directories(albw_tables PUBLIC src)

# Sound out of the speakers (src/platform/audio): the DSP's mixed frames through an SDL3 stream, the cadence in game time,
# the buffer policy (docs/audio.md). Not called by the game yet.
add_library(albw_audio STATIC src/platform/audio/audio_config.cpp src/platform/audio/frame_queue.cpp
            src/platform/audio/audio_output.cpp src/platform/audio/mixer/adpcm.cpp src/platform/audio/mixer/effects.cpp src/platform/audio/mixer/mixer.cpp
            src/platform/audio/ctr_wave.cpp src/platform/audio/csar.cpp src/platform/audio/sound_player.cpp
            src/platform/audio/ctr_bank.cpp src/platform/audio/ctr_seq.cpp src/platform/audio/sequencer.cpp src/platform/audio/seq_math.cpp)
target_include_directories(albw_audio PUBLIC src/platform/audio src/platform/audio/mixer)
target_link_libraries(albw_audio PUBLIC albw_input albw_tables SDL3::SDL3)
add_executable(audio_tests EXCLUDE_FROM_ALL tests/audio/audio_tests.cpp)
target_include_directories(audio_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(audio_tests PRIVATE albw_audio albw_clock)
add_executable(mixer_tests EXCLUDE_FROM_ALL tests/audio/mixer_tests.cpp)
target_include_directories(mixer_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(mixer_tests PRIVATE albw_audio)

# A room drawn on the CPU (src/platform/gfx/cpu_render; docs/scene.md): the stage's static models and Link through the game's camera. Not called by the game.
add_library(albw_scene STATIC src/platform/gfx/cpu_render/cpu_render.cpp src/platform/gfx/cpu_render/raster.cpp src/platform/gfx/cpu_render/game_camera.cpp
            src/platform/gfx/cpu_render/scene.cpp src/game/engine/texcoord_math.cpp src/game/engine/projection_math.cpp
            src/game/engine/camera_math.cpp src/game/engine/vec_math.cpp src/game/engine/mtx_math.cpp src/game/engine/viewport_math.cpp)
target_include_directories(albw_scene PUBLIC src/platform/gfx/cpu_render PRIVATE ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(albw_scene PUBLIC albw_assets albw_lighting albw_shader albw_combiner albw_texture)

# The viewer (src/apps/viewer): the touch screen's pages and the game's music from the player's own dump, in one SDL3 window, with a headless mode
# for tests. Build it with: cmake --build build --target albw_viewer. docs/viewer.md.
add_library(albw_viewer_core STATIC src/apps/viewer/viewer.cpp src/apps/viewer/viewer_app.cpp src/apps/viewer/scene_load.cpp src/apps/viewer/map_load.cpp src/apps/viewer/stage_places.cpp src/apps/viewer/message_sets.cpp src/apps/viewer/game_side.cpp)
target_include_directories(albw_viewer_core PUBLIC src/apps/viewer)
target_link_libraries(albw_viewer_core PUBLIC albw_game_audio albw_ui albw_scene albw_assets albw_fs albw_audio albw_clock albw_input albw_settings albw_text SDL3::SDL3)
add_executable(albw_viewer EXCLUDE_FROM_ALL src/apps/viewer/main.cpp)
target_link_libraries(albw_viewer PRIVATE albw_viewer_core)
add_executable(viewer_tests EXCLUDE_FROM_ALL tests/viewer/viewer_tests.cpp tests/viewer/dump_maker.cpp tests/viewer/sound_maker.cpp tests/viewer/msbt_maker.cpp tests/viewer/byaml_maker.cpp tests/viewer/model_maker.cpp)
target_include_directories(viewer_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(viewer_tests PRIVATE albw_viewer_core)

# The game's start-up, decompiled by hand onto native classes (docs/native-objects.md, "The start-up"), and the host's
# answers to the 3DS system calls it makes (src/platform/ctr).
add_library(albw_startup STATIC src/game/app/app_framework.cpp src/game/app/engine_singleton.cpp src/game/app/game_input.cpp src/game/app/game_threads.cpp src/game/app/save_thread.cpp src/game/app/save_data.cpp src/game/app/save_handout.cpp src/game/app/streetpass.cpp src/game/common/crc_table.cpp src/game/app/main_singletons.cpp
    src/game/app/resource_root.cpp src/game/common/mem_copy.cpp src/game/graphics/gpu_memory.cpp
    src/game/graphics/gpu_frame.cpp src/game/graphics/gpu_start.cpp src/game/graphics/display.cpp src/game/graphics/gx_allocator.cpp
    src/game/graphics/viewport.cpp src/game/graphics/bch_file.cpp src/game/graphics/bch_model.cpp src/game/graphics/model_instance.cpp src/game/graphics/model_cull.cpp src/game/graphics/mesh_draw.cpp src/game/graphics/mesh_material.cpp src/game/graphics/mesh_lights.cpp src/game/graphics/mesh_uniforms.cpp src/game/engine/texcoord_math.cpp src/game/graphics/mesh_pairs.cpp src/game/graphics/shadow.cpp src/game/graphics/model_instance2.cpp src/game/graphics/model_animator.cpp src/game/graphics/bch_animation.cpp src/game/graphics/render_mgr.cpp src/game/graphics/holder_2330f8.cpp src/game/graphics/holder_50450c.cpp src/game/graphics/shader_holder.cpp src/game/graphics/shadow_shapes.cpp src/game/actor/actor_profile.cpp src/game/actor/profile_file.cpp src/game/graphics/render_singleton.cpp src/game/graphics/scene_env.cpp src/game/graphics/asset_singleton.cpp src/game/graphics/render_cameras.cpp src/game/graphics/camera_reset.cpp src/game/graphics/camera_calc.cpp src/game/graphics/calc_parts.cpp src/game/graphics/light_calc.cpp src/game/graphics/area_change.cpp src/game/graphics/filter_calc.cpp src/game/engine/projection_math.cpp src/game/graphics/state_commands.cpp src/game/graphics/light_buffers.cpp src/game/graphics/light_ctrl.cpp src/game/graphics/light_give.cpp src/game/graphics/font_rect_drawer.cpp src/game/engine/camera_math.cpp src/game/engine/vec_math.cpp src/game/engine/fading_wave.cpp src/game/engine/mtx_math.cpp src/game/engine/viewport_math.cpp src/game/player/effect_slots.cpp src/game/player/player_parts.cpp src/game/player/player_states.cpp src/game/player/state_machine.cpp src/game/player/action_wait.cpp src/game/player/action_items.cpp src/game/player/action_door.cpp src/game/player/action_stage.cpp src/game/player/action_talk.cpp src/game/player/action_scene.cpp src/game/player/action_sword.cpp src/game/player/action_swim.cpp src/game/player/blast.cpp src/game/player/player_scene.cpp src/game/player/player_buttons.cpp src/game/player/state_machine_buttons.cpp src/game/common/float_leaves.cpp src/game/common/record_leaves.cpp src/game/engine/euler_angles.cpp src/game/engine/vec_leaves.cpp src/game/graphics/holder_2c3034.cpp src/game/message/lms.cpp src/game/message/msg_mgr.cpp src/game/sead/str_tree_map.cpp src/game/layout/arc_extractor.cpp src/game/layout/resource_accessor.cpp src/game/layout/layout_resource.cpp src/game/layout/pane.cpp src/game/layout/material.cpp src/game/layout/layout.cpp src/game/layout/animation.cpp src/game/layout/drawer.cpp src/game/layout/drawer_picture.cpp src/game/layout/drawer_text.cpp src/game/layout/drawer_batch.cpp src/game/layout/drawer_window.cpp src/game/crt/c_string.cpp src/game/layout/app_text_searcher.cpp src/game/layout/text_box.cpp src/game/graphics/model_pose.cpp src/game/sdk/h3d_pose.cpp src/game/graphics/place_light.cpp src/game/graphics/area_lights.cpp src/game/player/player_events.cpp src/game/player/state_machine_events.cpp src/game/graphics/fog.cpp
    src/game/effect/effect_system.cpp src/game/effect/effect_tables.cpp src/game/crt/float_to_s64.cpp
    src/game/effect/effect_frame.cpp src/game/effect/effect_shapes.cpp src/game/effect/effect_emit.cpp src/game/effect/effect_data.cpp src/game/effect/effect_start.cpp src/game/effect/effect_lit.cpp src/game/effect/effect_motion.cpp src/game/effect/effect_particles.cpp src/game/effect/effect_plain.cpp src/game/effect/effect_parts.cpp src/game/effect/effect_children.cpp src/game/effect/effect_full.cpp src/game/effect/effect_trails.cpp
    src/game/effect/effect_holder.cpp src/game/effect/effect_renderer.cpp src/game/effect/effect_resource.cpp src/game/sdk/gx_tiling.cpp src/game/sdk/gr_vertex.cpp src/game/sdk/command_iterator.cpp src/game/sdk/gr_shader.cpp src/game/sdk/gr_shader_full.cpp src/game/sdk/gr_render_parts.cpp src/game/sdk/gr_texture.cpp src/game/sdk/h3d_model.cpp src/game/sdk/h3d_animation.cpp src/game/graphics/primitive_renderer.cpp src/game/graphics/primitive_util.cpp src/game/effect/effect_links.cpp src/game/effect/effect_played.cpp src/game/effect/sound_links.cpp src/game/effect/sound_play.cpp src/game/sdk/h3d_element.cpp src/game/sdk/h3d_curve.cpp src/game/sdk/h3d_play.cpp src/game/sdk/h3d_keys.cpp
    src/game/sdk/ctr_host.cpp src/game/sdk/kernel.cpp src/game/sdk/os_sync.cpp src/game/sdk/gx.cpp src/game/sdk/os_memory.cpp src/game/sdk/os_slider.cpp
    src/game/sead/disposer.cpp
    src/game/sead/exp_heap.cpp src/game/sead/file_device.cpp src/game/sead/frame_heap.cpp src/game/sead/unit_heap.cpp src/game/sead/framework.cpp src/game/sead/heap.cpp
    src/game/sead/list.cpp src/game/sead/method_tree.cpp src/game/sead/ptr_array.cpp src/game/sead/random.cpp
    src/game/sead/resource_mgr.cpp src/game/sead/archive_res.cpp src/game/sead/szs_decompressor.cpp src/game/common/lz_leaves.cpp src/game/sead/safe_string.cpp src/game/sead/task.cpp src/game/sead/task_mgr.cpp src/game/sead/task_scene.cpp src/game/sead/controller_mgr.cpp src/game/sead/controller_wrapper.cpp src/game/sead/mathf.cpp
    src/game/sead/thread.cpp src/game/common/state_mgr.cpp src/game/sound/music_machines.cpp
    src/game/sound/audio_mgr.cpp src/game/sound/cpu_effects.cpp src/game/sound/sound_effects.cpp src/game/sound/sound_library.cpp src/game/sdk/input_library.cpp src/game/sdk/pad_reader.cpp src/game/sdk/system_settings.cpp src/game/sdk/game_coin_library.cpp src/game/sdk/save_fs.cpp src/game/sdk/cec.cpp src/game/sdk/rom_fs.cpp
    src/game/sound/sound_parts.cpp src/game/sound/sound_3d.cpp src/game/sound/sound_commands.cpp src/game/sound/music_choice.cpp src/game/sound/music_machine2.cpp src/game/sound/music_machine3_frames.cpp src/game/sound/music_machine1_dungeons.cpp src/game/sound/music_machine1_field.cpp src/game/sound/sound_entries.cpp src/game/sound/sound_pause.cpp src/game/sound/sound_frame.cpp src/game/sound/sound_frame_end.cpp src/game/engine/fast_math.cpp src/game/sound/scene_sound.cpp src/game/common/actors.cpp src/game/common/object_00709df8.cpp src/game/common/object_0070bb18.cpp src/game/common/object_0070b850.cpp src/game/common/ui_input.cpp src/game/common/object_0070a500.cpp src/game/common/fader_set.cpp src/game/common/fader_tasks.cpp src/game/common/scene_tasks.cpp src/game/common/file_select.cpp src/game/common/file_select_room.cpp src/game/common/file_select_list.cpp src/game/common/numeric_leaves.cpp src/game/common/object_0070b898.cpp src/game/common/object_0070b800.cpp src/game/common/layout_holder.cpp src/game/graphics/res_font.cpp src/game/graphics/font_holder.cpp src/game/input/pause_menu.cpp src/game/common/world_objects.cpp src/game/common/read_ahead.cpp src/game/common/map_course.cpp src/game/common/kind_ready.cpp src/game/common/stage_file.cpp src/game/common/stage_object.cpp src/game/common/stage_entries.cpp src/game/common/camera_area.cpp src/game/common/play_camera.cpp src/game/common/follow_view.cpp src/game/common/actor_queue.cpp src/game/common/actors_start.cpp src/game/common/stage_lookups.cpp src/game/actor/actor.cpp src/game/actor/area_change_clip.cpp src/game/collision/shape.cpp src/game/collision/collider.cpp src/game/collision/collision_mgr.cpp src/game/engine/sin_cos_table.cpp src/game/sound/actor_sounds.cpp src/game/common/byaml_iter.cpp src/game/common/bit_flags.cpp src/game/globals/globals.cpp src/game/demo/demo.cpp src/game/crt/runtime_leaves.cpp src/game/sound/sound_ranges.cpp src/game/sound/sound_system.cpp src/game/graphics/text_writer.cpp src/game/graphics/font_drawer.cpp src/game/graphics/font_text_draw.cpp src/game/graphics/color_pack.cpp src/game/sdk/gx_command_call.cpp src/game/common/message_window.cpp src/game/common/world_start.cpp src/game/common/world_step.cpp src/game/collision/collision_file.cpp src/game/common/file_select_button.cpp src/game/common/ui_push_button.cpp src/game/common/file_select_info.cpp src/game/common/message_text.cpp src/game/common/file_select_camera.cpp src/game/common/way_in_event.cpp src/game/common/world_kind.cpp src/game/sound/world_sound.cpp src/game/player/link_models.cpp src/game/engine/geometry_leaves.cpp src/game/player/hit_receiver.cpp src/game/common/follow_parts.cpp src/game/common/angle_leaves.cpp src/game/common/follow_lead.cpp src/game/common/camera_tags.cpp src/game/common/way_math.cpp src/game/player/player_model.cpp src/game/actor/actor_shadow.cpp src/game/player/player.cpp src/game/player/player_host.cpp src/game/common/place_request.cpp src/game/common/camera_event.cpp src/game/common/talk_event.cpp src/game/message/talk.cpp src/game/common/dungeon_map.cpp src/game/common/ui_touch_button.cpp src/game/common/map_parts.cpp src/game/common/fissure_marks.cpp src/game/common/heart_row.cpp src/game/common/play_screen.cpp src/game/player/link_motion.cpp src/game/collision/file_shape.cpp src/game/collision/wall_shapes.cpp src/game/player/player_move.cpp src/game/player/flat_link.cpp src/game/common/energy_gauge.cpp src/game/common/action_prompt.cpp src/game/collision/file_tree.cpp src/game/player/link_shown.cpp src/game/common/bit_count.cpp src/game/common/ui_item_icon.cpp src/game/common/ui_item_cell.cpp src/game/player/player_frame.cpp src/game/common/ui_item_slot.cpp src/game/collision/file_face.cpp src/game/collision/line.cpp src/game/player/player_door.cpp src/game/collision/shape_line.cpp src/game/player/link_touch.cpp src/game/player/link_walk.cpp src/game/sound/link_steps.cpp src/game/sound/link_sounds.cpp src/game/sound/step_sound.cpp src/game/player/player_step.cpp src/game/collision/shape_pair.cpp src/game/player/link_corner.cpp src/game/player/link_leap.cpp src/game/sound/ground_sound.cpp src/game/collision/ball.cpp src/game/collision/gathered.cpp src/game/player/player_balls.cpp src/game/collision/moved_ball.cpp src/game/collision/target.cpp src/game/player/player_good_place.cpp src/game/common/follow_step.cpp src/game/actor/placed_sound.cpp src/game/player/link_safe_ground.cpp src/game/collision/near_faces.cpp
    src/game/actor/placed_actor.cpp src/game/actor/placed_move.cpp src/game/enemies/enemy.cpp src/game/enemies/enemy_move.cpp src/game/enemies/enemy_draw.cpp src/game/enemies/enemy_hit.cpp src/game/enemies/enemy_sight.cpp src/game/enemies/enemy_frame.cpp src/game/enemies/enemy_react.cpp src/game/enemies/enemy_die.cpp src/game/enemies/enemy_ask.cpp src/game/enemies/reactions.cpp src/game/enemies/reactions_blow.cpp src/game/enemies/reactions_held.cpp src/game/enemies/reactions_fall.cpp src/game/enemies/reactions_thrown.cpp src/game/enemies/reactions_shared.cpp src/game/player/flat_walls.cpp src/game/actor/left_things.cpp src/game/common/stage_made.cpp src/game/common/met_actors.cpp src/game/common/world_stage.cpp src/game/player/sword_hit.cpp src/game/common/stage_load.cpp src/game/sound/place_music.cpp src/game/common/play_ui.cpp
    src/platform/ctr/ctr_host.cpp)
target_include_directories(albw_startup PUBLIC src)
find_package(Threads REQUIRED)   # the game's threads (src/game/sdk/kernel.cpp)
target_link_libraries(albw_startup PUBLIC albw_clock albw_tables albw_record Threads::Threads)
add_executable(told_tests EXCLUDE_FROM_ALL tests/gfx/told_tests.cpp)   # what the builders of GPU lists tell the record, against their words
target_include_directories(told_tests PRIVATE ${CMAKE_SOURCE_DIR})
target_link_libraries(told_tests PRIVATE albw_startup)
# What the game told, drawn by our renderer and by the CPU reference, in the start-up's own test program (tests/objects/picture_ops.cpp).
file(GLOB startup_ops CONFIGURE_DEPENDS tests/objects/*_ops.cpp)
add_executable(picture_tests EXCLUDE_FROM_ALL tests/objects/startup_cli.cpp tests/objects/tasks_image.cpp ${startup_ops} tests/gfx/frame_reference.cpp)
target_include_directories(picture_tests PRIVATE ${CMAKE_SOURCE_DIR} src tests/objects)
target_link_libraries(picture_tests PRIVATE albw_startup albw_renderer albw_ui albw_scene albw_fs)
# The game's sound library on the PC (src/platform/audio/game_sound_library.h): the game's side and the audio layer.
add_library(albw_game_audio STATIC src/platform/audio/game_sound_library.cpp)
target_include_directories(albw_game_audio PUBLIC src src/platform/audio)
target_link_libraries(albw_game_audio PUBLIC albw_startup albw_audio)
# The game's nn::hid on the PC (src/platform/input/game_input_library.h): the game's pad read over PadInput.
add_library(albw_game_input STATIC src/platform/input/game_input_library.cpp)
target_include_directories(albw_game_input PUBLIC src src/platform/input)
target_link_libraries(albw_game_input PUBLIC albw_startup albw_input)
set(ALBW_VERSION "0.0.0-dev" CACHE STRING "The program's version, as --version and --status say it")
add_executable(albw_native src/app/main.cpp src/app/player_files.cpp src/app/game_copy.cpp src/app/setup.cpp src/app/start_options.cpp)
target_compile_definitions(albw_native PRIVATE ALBW_VERSION="${ALBW_VERSION}")
if(MSVC)   # paths are UTF-8 everywhere in the program: the process's code page too
  target_sources(albw_native PRIVATE extern/re-setup-kit/tools/update_demo/utf8.manifest)
endif()
target_link_libraries(albw_native PRIVATE rekit_sdl_core albw_game_audio albw_game_input albw_settings albw_system albw_fs albw_text SDL3::SDL3)

# Upstream's tree (albw-decomp-ai, a pinned submodule: docs/upstream.md). The paths in the shared/ tables are relative to it.
set(ALBW_UPSTREAM "${CMAKE_SOURCE_DIR}/extern/albw-decomp-ai" CACHE PATH "The folder holding upstream's tree (albw-decomp-ai)")
if(NOT EXISTS "${ALBW_UPSTREAM}/functions.json")
  message(STATUS "albw_game is not configured: upstream's tree is not at ${ALBW_UPSTREAM} (git submodule update --init extern/albw-decomp-ai)")
  return()
endif()
# Every source compiles on its own, so one failure hides no other (run ninja with -k 0).
file(STRINGS shared/native_sources.txt lines REGEX "^[^#]")
set(game_sources "")
foreach(line IN LISTS lines)
  string(REGEX REPLACE "\t.*$" "" path "${line}")
  list(APPEND game_sources "${ALBW_UPSTREAM}/${path}")
endforeach()
# Functions ported by hand in our tree for their arithmetic (shared/hand_ported.tsv): upstream's source for each is left out.
file(STRINGS shared/hand_ported.tsv hand_lines REGEX "^[0-9A-F]")
foreach(line IN LISTS hand_lines)
  string(REPLACE "\t" ";" fields "${line}")
  list(GET fields 2 replaced)            # the upstream_source column
  list(REMOVE_ITEM game_sources "${ALBW_UPSTREAM}/${replaced}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/hand_ported.tsv)
# And the ones our own code took over since (shared/replaced_by_ours.tsv, generated): one copy of each function is built.
file(STRINGS shared/replaced_by_ours.tsv replaced_lines REGEX "^[0-9A-F]+\t[^\t]*\tyes\t")
set(replaced_sources "")
foreach(line IN LISTS replaced_lines)
  string(REPLACE "\t" ";" fields "${line}")
  list(GET fields 1 replaced)            # the upstream_source column
  list(APPEND replaced_sources "${ALBW_UPSTREAM}/${replaced}")
endforeach()
if(replaced_sources)
  list(REMOVE_ITEM game_sources ${replaced_sources})
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/replaced_by_ours.tsv)
# Not in the default build: about 550 of upstream's sources fail on purpose until the 64-bit plan (docs/build-native.md), so a
# plain `ninja` builds the program and the tests, and this is built by name: ninja -k 0 albw_game.
add_library(albw_game OBJECT EXCLUDE_FROM_ALL ${game_sources})
# Sources whose #include names a header that is not beside them: the folders to search, found by compiling
# (tools/native_headers.py, shared/native_includes.tsv).
file(STRINGS shared/native_includes.tsv include_lines REGEX "^[^#]")
foreach(line IN LISTS include_lines)
  string(REPLACE "\t" ";" fields "${line}")
  list(POP_FRONT fields src)
  set(opts "")
  foreach(dir IN LISTS fields)
    list(APPEND opts -iquote "${ALBW_UPSTREAM}/${dir}")
  endforeach()
  set_source_files_properties("${ALBW_UPSTREAM}/${src}" PROPERTIES COMPILE_OPTIONS "${opts}")
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/native_includes.tsv)
# A few upstream .c files are C++ (they say extern "C"); armcc was told so by the build that made them.
foreach(src IN LISTS game_sources)
  if(src MATCHES "\\.c$")
    file(STRINGS "${src}" cxx_hit REGEX "extern \"C\"" LIMIT_COUNT 1)
    if(cxx_hit)
      set_source_files_properties("${src}" PROPERTIES LANGUAGE CXX)
    endif()
  endif()
endforeach()
# armcc's keywords (src/crt/armcc_compat.h, force-included here only) and one textual fix the compiler has no switch for
# (tools/native_cc.py). -fms-extensions: hex numbers such as 0x8e-0xf lex as three tokens, as armcc read them, and
# __declspec / __forceinline are accepted.
set_target_properties(albw_game PROPERTIES CXX_COMPILER_LAUNCHER "${CMAKE_SOURCE_DIR}/tools/native_cc.py"
                                           C_COMPILER_LAUNCHER "${CMAKE_SOURCE_DIR}/tools/native_cc.py")
target_include_directories(albw_game PRIVATE src/crt "${ALBW_UPSTREAM}/shared/include")
# The flags that decide what the code computes are in shared/game_flags.txt, which the tests building upstream's sources read too.
file(STRINGS shared/game_flags.txt game_flags REGEX "^-")
target_compile_options(albw_game PRIVATE ${game_flags} -include ${CMAKE_SOURCE_DIR}/src/crt/armcc_compat.h -ferror-limit=20)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/game_flags.txt)
# Warnings: all off, then the two that matter. -fms-extensions turns clang's error for a pointer cast to a smaller
# integer (the 3DS's 32-bit pointers kept in a u32) into a warning; it is an error here, so it fails the build instead
# of truncating a pointer at run time. The reverse cast (an integer widened to a pointer) is a warning, not yet an error.
target_compile_options(albw_game PRIVATE -Wno-everything -Werror=pointer-to-int-cast -Wint-to-pointer-cast)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS shared/native_sources.txt)
