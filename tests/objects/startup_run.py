"""The start-up's differential test (docs/native-objects.md, "The start-up"): the original's main run in Unicorn from its start
to the framework's run (0x00101288), and our start-up (tests/objects/startup_cli.cpp), with the 3DS system calls answered the same way on both
sides; then operations on what it made. After each the answer and the state are compared: every heap of the tree (its name,
object, start and size, free and used blocks, children, disposers, the heaps its disposer and lock belong to, its flag), the
heap manager's globals and the device memory, the thread manager and the main thread, the global random generator, the
resource manager and its factories, the file-device manager and its devices, the framework's members (after main), the
graphics allocator and its VRAM regions, the resource root (its slots, VRAM slots and file devices), the two small
singletons and main's copy of the second, the display mode and VRAM flag, what main hands the run (after main), and the
system calls made, in order.

A case is (answers, ops): answers the host's {'prio', 'id', 'rom'} (the main thread's 3DS priority, its id, the RomFS work
size); ops, after 'main':
  'again'      each manager's and singleton's createInstance again, in the first root heap (0x0010DB24, 0x0010D5C8,
               0x0010C894, 0x0010C930, 0x00101E00, 0x00101E6C, 0x00101ED4, 0x00101FBC): the instances already made
  'G'          the global random generator's singleton disposer destroyed (0x0048BFF4)
  'R n' 'F n'  a heap of n bytes in the first root heap (0x0010B954), then the resource manager (0x0010C894) or the
               file-device manager (0x0010C930) made in it anew (its instance pointers cleared first)
  'M n'        both, with no heap manager meanwhile
  'T n'        the main thread made anew in such a heap (0x0010E1C8): it becomes the running thread
  'x n' 'q n'  a heap of n bytes in the first root heap, current meanwhile, and in it the graphics allocator (0x00101E00) or
  'l n' 'e n'  the resource root (0x00101E6C) or the singleton at 0x007125B0 (0x00101ED4) or at 0x00712588 (0x00101FBC)
               made anew (its instance pointers cleared first)
  'v n'        'x n' with the VRAM flag set first
  'Z'          the graphics allocator's instance pointer cleared
  'c a b'      the graphics allocator's bank A and B regions' cursors set to a and b
  'd m' 'D w'  the display mode m set (0x001060C0); 0x00103198 asked with w
  'sound again'  the sound system's start asked again (0x00103230 given 0): the instance already made
  'sound n'    a heap of n bytes in the first root heap, current meanwhile, and the sound system's start (0x00103230)
               run anew with no heap given (its instance pointers cleared first)
An operation where the original faults (reads or writes through null) ends the case: ours must stop at the same place, with
the instruction's address in its message.

The system calls, hooked at the function in the original and answered by the CLI's host table: the system tick (0x0010DA24,
counting up by 0x10000), the thread's id and priority (0x0010EAE8, 0x0010F228), nn::fs's start, the RomFS work size and mount
(0x00108010, 0x0010D0F4, 0x0010D150); on the original's side alone, with ours computing the same figures (os_memory.cpp), the
memory in use (0x001022A0) and the kernel's memory call (0x00101DC4); and the blocking queue (0x001103B0), whose size is kept
by ours. One call main makes is skipped on both sides, the framework's slot +0x98 (0x00322CF4, the GPU's memory manager):
the original's is checked to be called once, with what main gives it. The sound system's start (0x00103230) runs on both
sides, and every block it allocates and every byte it writes there is compared (tests/objects/startup_sound.py,
tests/objects/sound_image.h).
The heaps' locks return at once.
"""
import copy
import gc
import hashlib
import os
import struct
import types
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.path.insert(0, os.path.join(HERE, '..', 'differential'))
sys.path.insert(0, os.path.join(HERE, '..', '..', 'tools'))
from filled_memory import FILLED  # noqa: E402
import arm_original  # noqa: E402
import native  # noqa: E402
import build_cache  # noqa: E402
import objects_run  # noqa: E402
import block_compare  # noqa: E402
import startup_gfx  # noqa: E402
import startup_scene  # noqa: E402
import startup_make  # noqa: E402
import startup_sound  # noqa: E402
import startup_soundprep  # noqa: E402
import startup_soundcmd  # noqa: E402
import startup_audioprep  # noqa: E402
import startup_inputprep  # noqa: E402
import startup_boot  # noqa: E402
import startup_render  # noqa: E402
import startup_title  # noqa: E402
import startup_play_screen  # noqa: E402
import startup_effect  # noqa: E402
import startup_neighbor  # noqa: E402
import startup_resload  # noqa: E402
import startup_archive  # noqa: E402
import startup_frame_draw  # noqa: E402
import startup_frame_end  # noqa: E402
import startup_scene_steps  # noqa: E402
import startup_capture  # noqa: E402
import startup_mesh_draw  # noqa: E402
import startup_mesh_lights  # noqa: E402
import startup_eye_views  # noqa: E402
import startup_mesh_uniforms  # noqa: E402
import startup_shadow  # noqa: E402
import startup_own_draw  # noqa: E402
import startup_prim  # noqa: E402
import startup_romfs  # noqa: E402
import startup_byaml  # noqa: E402
import startup_enemy_death  # noqa: E402
import course_read  # noqa: E402
import stage_read  # noqa: E402
import kind_ready  # noqa: E402
import actor_make  # noqa: E402
import hit_run  # noqa: E402
import life_run  # noqa: E402
import read_ahead  # noqa: E402
import camera_read  # noqa: E402
import follow_read  # noqa: E402
import play_camera_read  # noqa: E402
import links_read  # noqa: E402
import sound_play_read  # noqa: E402
import camera_tour  # noqa: E402
import way_in  # noqa: E402
import collision_read  # noqa: E402
import link_models_read  # noqa: E402
import link_body_read  # noqa: E402
import link_motion_read  # noqa: E402
import link_move_read  # noqa: E402
import link_shown_read  # noqa: E402
import link_door_read  # noqa: E402
import link_arrives_read  # noqa: E402
import link_touch_read  # noqa: E402
import link_corner_read  # noqa: E402
import link_good_place_read  # noqa: E402
import link_safe_ground_read  # noqa: E402
import sword_hit_read  # noqa: E402
import link_made_read  # noqa: E402
import enemy_made_read  # noqa: E402
import enemy_move_read  # noqa: E402
import enemy_draw_read  # noqa: E402
import enemy_react_read  # noqa: E402
import link_frame_read  # noqa: E402
import link_step_read  # noqa: E402
import follow_step_read  # noqa: E402
import link_asks_read  # noqa: E402
import world_kind_read  # noqa: E402
import stage_made  # noqa: E402
import world_stage_read  # noqa: E402
import lead_read  # noqa: E402
import place_request  # noqa: E402
import link_events  # noqa: E402
import way_in_over  # noqa: E402
import next_room  # noqa: E402
import world_read  # noqa: E402
import gpumem_run  # noqa: E402
import ctr_kernel  # noqa: E402

ROOT = native.ROOT
GAME = ['src/game/app/app_framework.cpp', 'src/game/app/engine_singleton.cpp', 'src/game/app/game_input.cpp', 'src/game/app/game_threads.cpp', 'src/game/app/save_thread.cpp', 'src/game/app/save_data.cpp', 'src/game/app/save_handout.cpp', 'src/game/app/streetpass.cpp', 'src/game/common/crc_table.cpp', 'src/game/app/main_singletons.cpp', 'src/game/app/resource_root.cpp',
        'src/game/engine/geometry_leaves.cpp', 'src/game/common/mem_copy.cpp', 'src/game/common/not_ported.cpp', 'src/game/graphics/display.cpp', 'src/game/graphics/gpu_memory.cpp',
        'src/game/graphics/gpu_start.cpp', 'src/game/graphics/gx_allocator.cpp', 'src/game/sdk/ctr_host.cpp', 'src/game/sdk/kernel.cpp',
        'src/game/sdk/os_sync.cpp',
        'src/game/sdk/gx.cpp', 'src/game/sdk/os_memory.cpp', 'src/game/sdk/os_slider.cpp', 'src/game/sead/disposer.cpp', 'src/game/sead/exp_heap.cpp',
        'src/game/sead/file_device.cpp', 'src/game/sead/frame_heap.cpp', 'src/game/sead/unit_heap.cpp', 'src/game/sead/framework.cpp', 'src/game/sead/heap.cpp',
        'src/game/sead/list.cpp', 'src/game/sead/method_tree.cpp', 'src/game/sead/ptr_array.cpp',
        'src/game/sead/random.cpp', 'src/game/sead/resource_mgr.cpp', 'src/game/sead/archive_res.cpp', 'src/game/sead/szs_decompressor.cpp', 'src/game/common/lz_leaves.cpp', 'src/game/sead/safe_string.cpp',
        'src/game/sead/task.cpp', 'src/game/sead/task_mgr.cpp', 'src/game/sead/task_scene.cpp',
        'src/game/sead/thread.cpp',
        'src/game/common/state_mgr.cpp', 'src/game/sound/music_machines.cpp', 'src/game/sound/sound_parts.cpp', 'src/game/sound/sound_3d.cpp', 'src/game/sound/sound_commands.cpp', 'src/game/sound/music_choice.cpp', 'src/game/sound/music_machine2.cpp', 'src/game/sound/music_machine3_frames.cpp', 'src/game/sound/music_machine1_dungeons.cpp', 'src/game/sound/music_machine1_field.cpp', 'src/game/sound/sound_entries.cpp', 'src/game/sound/sound_pause.cpp', 'src/game/sound/sound_frame.cpp', 'src/game/sound/sound_frame_end.cpp', 'src/game/engine/fast_math.cpp', 'src/game/sound/scene_sound.cpp', 'src/game/common/actors.cpp', 'src/game/common/object_00709df8.cpp',
        'src/game/common/world_objects.cpp', 'src/game/common/read_ahead.cpp', 'src/game/common/room_exit.cpp', 'src/game/common/map_course.cpp', 'src/game/common/kind_ready.cpp', 'src/game/common/stage_file.cpp', 'src/game/common/stage_object.cpp', 'src/game/common/stage_entries.cpp', 'src/game/common/camera_area.cpp', 'src/game/common/play_camera.cpp', 'src/game/common/follow_view.cpp', 'src/game/common/actor_queue.cpp', 'src/game/common/entry_actor.cpp', 'src/game/common/byaml_iter.cpp',
        'src/game/common/actors_start.cpp', 'src/game/common/world_start.cpp', 'src/game/common/world_step.cpp', 'src/game/collision/collision_file.cpp', 'src/game/common/stage_lookups.cpp', 'src/game/actor/actor.cpp', 'src/game/actor/placed_actor.cpp', 'src/game/actor/area_change_clip.cpp', 'src/game/collision/shape.cpp', 'src/game/collision/collider.cpp', 'src/game/collision/collision_mgr.cpp', 'src/game/engine/sin_cos_table.cpp', 'src/game/sound/actor_sounds.cpp', 'src/game/demo/demo.cpp', 'src/game/crt/runtime_leaves.cpp', 'src/game/common/way_in_event.cpp', 'src/game/common/world_kind.cpp', 'src/game/sound/world_sound.cpp', 'src/game/player/link_models.cpp', 'src/game/player/hit_receiver.cpp', 'src/game/common/follow_parts.cpp', 'src/game/common/angle_leaves.cpp', 'src/game/common/float_leaves.cpp', 'src/game/common/follow_lead.cpp', 'src/game/common/camera_tags.cpp', 'src/game/common/way_math.cpp', 'src/game/player/player_model.cpp', 'src/game/actor/actor_shadow.cpp', 'src/game/player/player.cpp', 'src/game/player/player_host.cpp', 'src/game/common/place_request.cpp', 'src/game/common/camera_event.cpp', 'src/game/common/talk_event.cpp', 'src/game/message/talk.cpp', 'src/game/player/player_events.cpp', 'src/game/common/dungeon_map.cpp', 'src/game/player/link_motion.cpp', 'src/game/player/player_parts.cpp', 'src/game/player/player_buttons.cpp', 'src/game/player/effect_slots.cpp', 'src/game/player/state_machine.cpp', 'src/game/player/state_machine_buttons.cpp', 'src/game/player/state_machine_events.cpp', 'src/game/player/action_wait.cpp', 'src/game/player/action_items.cpp', 'src/game/player/action_door.cpp', 'src/game/player/action_stage.cpp', 'src/game/player/action_talk.cpp', 'src/game/engine/euler_angles.cpp', 'src/game/collision/file_shape.cpp', 'src/game/collision/wall_shapes.cpp', 'src/game/player/player_move.cpp', 'src/game/player/flat_link.cpp', 'src/game/collision/file_tree.cpp', 'src/game/player/link_shown.cpp', 'src/game/player/player_frame.cpp', 'src/game/collision/file_face.cpp', 'src/game/collision/line.cpp', 'src/game/player/player_door.cpp', 'src/game/collision/shape_line.cpp', 'src/game/player/link_touch.cpp', 'src/game/player/link_walk.cpp', 'src/game/sound/link_steps.cpp', 'src/game/sound/link_sounds.cpp', 'src/game/sound/step_sound.cpp', 'src/game/player/player_step.cpp', 'src/game/collision/shape_pair.cpp', 'src/game/player/link_corner.cpp', 'src/game/player/link_leap.cpp', 'src/game/sound/ground_sound.cpp', 'src/game/collision/ball.cpp', 'src/game/collision/gathered.cpp', 'src/game/player/player_balls.cpp', 'src/game/collision/moved_ball.cpp', 'src/game/collision/target.cpp', 'src/game/player/player_good_place.cpp', 'src/game/common/follow_step.cpp', 'src/game/actor/placed_sound.cpp', 'src/game/actor/placed_move.cpp', 'src/game/enemies/enemy.cpp', 'src/game/enemies/enemy_move.cpp', 'src/game/enemies/enemy_draw.cpp', 'src/game/enemies/enemy_hit.cpp', 'src/game/enemies/enemy_sight.cpp', 'src/game/enemies/enemy_frame.cpp', 'src/game/enemies/enemy_react.cpp', 'src/game/enemies/enemy_die.cpp', 'src/game/enemies/enemy_ask.cpp', 'src/game/enemies/reactions.cpp', 'src/game/enemies/reactions_blow.cpp', 'src/game/enemies/reactions_held.cpp', 'src/game/enemies/reactions_fall.cpp', 'src/game/enemies/reactions_thrown.cpp', 'src/game/enemies/reactions_shared.cpp', 'src/game/player/link_safe_ground.cpp', 'src/game/collision/near_faces.cpp', 'src/game/player/action_scene.cpp', 'src/game/player/player_scene.cpp', 'src/game/player/flat_walls.cpp', 'src/game/actor/left_things.cpp', 'src/game/common/stage_made.cpp', 'src/game/common/met_actors.cpp', 'src/game/common/world_stage.cpp', 'src/game/player/sword_hit.cpp', 'src/game/common/stage_load.cpp', 'src/game/player/action_sword.cpp', 'src/game/player/action_swim.cpp', 'src/game/player/blast.cpp', 'src/game/sound/place_music.cpp',
        'src/game/common/bit_flags.cpp', 'src/game/globals/globals.cpp',
        'src/game/sound/sound_system.cpp', 'src/game/sound/sound_effects.cpp', 'src/game/sound/sound_library.cpp',
        'src/game/sound/audio_mgr.cpp', 'src/game/sead/controller_mgr.cpp', 'src/game/sead/controller_wrapper.cpp', 'src/game/sdk/input_library.cpp', 'src/game/sdk/pad_reader.cpp', 'src/game/sdk/system_settings.cpp', 'src/game/sdk/game_coin_library.cpp', 'src/game/sdk/save_fs.cpp', 'src/game/sdk/cec.cpp',
        'src/game/sead/mathf.cpp', 'src/game/common/game_tables.cpp', 'src/game/graphics/viewport.cpp',
        'src/game/graphics/bch_file.cpp', 'src/platform/assets/bch_lists.cpp', 'src/platform/assets/bch_view.cpp', 'src/platform/gfx/combiner/combiner.cpp',
        'src/platform/gfx/record/file_lists.cpp', 'src/game/graphics/bch_model.cpp', 'src/game/graphics/model_instance.cpp', 'src/game/graphics/model_cull.cpp', 'src/game/graphics/model_pose.cpp', 'src/game/sdk/h3d_pose.cpp', 'src/game/graphics/mesh_draw.cpp', 'src/game/graphics/mesh_material.cpp', 'src/game/graphics/mesh_lights.cpp', 'src/game/graphics/mesh_uniforms.cpp', 'src/game/engine/texcoord_math.cpp', 'src/game/graphics/mesh_pairs.cpp', 'src/game/graphics/shadow.cpp', 'src/game/graphics/model_instance2.cpp', 'src/game/sdk/command_iterator.cpp', 'src/game/common/object_0070bb18.cpp', 'src/game/graphics/model_animator.cpp', 'src/game/graphics/bch_animation.cpp', 'src/game/graphics/render_mgr.cpp', 'src/game/graphics/holder_2330f8.cpp', 'src/game/graphics/holder_50450c.cpp', 'src/game/graphics/shader_holder.cpp', 'src/game/graphics/shadow_shapes.cpp', 'src/game/actor/actor_profile.cpp', 'src/game/actor/profile_file.cpp', 'src/game/graphics/render_singleton.cpp', 'src/game/graphics/scene_env.cpp', 'src/game/graphics/asset_singleton.cpp', 'src/game/graphics/render_cameras.cpp', 'src/game/graphics/camera_reset.cpp', 'src/game/graphics/camera_calc.cpp', 'src/game/graphics/calc_parts.cpp', 'src/game/graphics/light_calc.cpp', 'src/game/graphics/light_give.cpp', 'src/game/graphics/filter_calc.cpp', 'src/game/engine/projection_math.cpp', 'src/game/graphics/state_commands.cpp', 'src/game/graphics/light_buffers.cpp', 'src/game/graphics/light_ctrl.cpp', 'src/game/graphics/font_rect_drawer.cpp', 'src/game/common/object_0070b898.cpp', 'src/game/common/object_0070b800.cpp', 'src/game/common/layout_holder.cpp', 'src/game/common/message_window.cpp', 'src/game/common/object_0070b850.cpp', 'src/game/common/ui_input.cpp', 'src/game/engine/vec_leaves.cpp', 'src/game/player/player_states.cpp', 'src/game/common/object_0070a500.cpp', 'src/game/common/fader_set.cpp', 'src/game/common/fader_tasks.cpp', 'src/game/common/scene_tasks.cpp', 'src/game/common/file_select.cpp', 'src/game/common/file_select_list.cpp', 'src/game/common/numeric_leaves.cpp', 'src/game/graphics/res_font.cpp', 'src/game/graphics/font_holder.cpp', 'src/game/input/pause_menu.cpp', 'src/game/engine/camera_math.cpp', 'src/game/engine/vec_math.cpp', 'src/game/engine/fading_wave.cpp', 'src/game/engine/mtx_math.cpp', 'src/game/engine/viewport_math.cpp', 'src/game/graphics/holder_2c3034.cpp', 'src/game/message/lms.cpp', 'src/game/message/msg_mgr.cpp', 'src/game/sead/str_tree_map.cpp', 'src/game/layout/arc_extractor.cpp', 'src/game/layout/resource_accessor.cpp', 'src/game/layout/layout_resource.cpp', 'src/game/layout/pane.cpp', 'src/game/layout/material.cpp', 'src/game/layout/layout.cpp', 'src/game/layout/animation.cpp', 'src/game/layout/drawer.cpp', 'src/game/layout/drawer_picture.cpp', 'src/game/layout/drawer_text.cpp', 'src/game/layout/drawer_window.cpp', 'src/game/layout/drawer_batch.cpp', 'src/game/crt/c_string.cpp', 'src/game/layout/app_text_searcher.cpp', 'src/game/common/record_leaves.cpp', 'src/game/layout/text_box.cpp', 'src/game/graphics/text_writer.cpp', 'src/game/graphics/font_drawer.cpp', 'src/game/graphics/font_text_draw.cpp', 'src/game/graphics/color_pack.cpp', 'src/game/sdk/gx_command_call.cpp', 'src/game/graphics/area_change.cpp', 'src/game/common/file_select_room.cpp', 'src/game/common/file_select_button.cpp', 'src/game/common/ui_push_button.cpp', 'src/game/common/file_select_info.cpp', 'src/game/common/message_text.cpp', 'src/game/common/file_select_camera.cpp', 'src/game/graphics/place_light.cpp', 'src/game/graphics/area_lights.cpp', 'src/game/common/ui_touch_button.cpp', 'src/game/common/map_parts.cpp', 'src/game/common/fissure_marks.cpp', 'src/game/common/heart_row.cpp', 'src/game/common/play_screen.cpp', 'src/game/common/play_ui.cpp', 'src/game/common/energy_gauge.cpp', 'src/game/common/action_prompt.cpp', 'src/game/common/bit_count.cpp', 'src/game/common/ui_item_icon.cpp', 'src/game/common/ui_item_cell.cpp', 'src/game/common/ui_item_slot.cpp', 'src/game/graphics/fog.cpp',
        'src/game/effect/effect_system.cpp', 'src/game/effect/effect_tables.cpp', 'src/game/crt/float_to_s64.cpp',
        'src/game/effect/effect_renderer.cpp', 'src/game/effect/effect_resource.cpp', 'src/game/sdk/gx_tiling.cpp', 'src/game/sdk/gr_vertex.cpp', 'src/game/sdk/gr_shader.cpp',
        'src/game/effect/effect_holder.cpp', 'src/game/effect/effect_links.cpp', 'src/game/effect/effect_played.cpp', 'src/game/effect/effect_lit.cpp', 'src/game/effect/sound_links.cpp', 'src/game/effect/sound_play.cpp', 'src/game/sound/sound_ranges.cpp', 'src/game/sdk/rom_fs.cpp',
        'src/game/effect/effect_frame.cpp', 'src/game/effect/effect_shapes.cpp', 'src/game/effect/effect_emit.cpp', 'src/game/effect/effect_data.cpp', 'src/game/effect/effect_start.cpp',
        'src/game/effect/effect_motion.cpp', 'src/game/effect/effect_particles.cpp', 'src/game/effect/effect_plain.cpp', 'src/game/effect/effect_parts.cpp', 'src/game/effect/effect_children.cpp', 'src/game/effect/effect_full.cpp', 'src/game/effect/effect_trails.cpp',
        'src/game/sdk/gr_shader_full.cpp', 'src/game/sdk/gr_render_parts.cpp', 'src/game/sdk/gr_texture.cpp', 'src/game/sdk/h3d_model.cpp', 'src/game/sdk/h3d_animation.cpp', 'src/game/sdk/h3d_element.cpp', 'src/game/sdk/h3d_curve.cpp', 'src/game/sdk/h3d_play.cpp', 'src/game/sdk/h3d_keys.cpp',
        'src/game/graphics/primitive_renderer.cpp', 'src/game/graphics/gpu_frame.cpp',
        'src/game/graphics/primitive_util.cpp']
# The RomFS the CLI reads (src/platform/fs/rom_host.h over romfs.h and the setup kit's 3DS reader), built apart: the kit's
# headers are C++20.
KIT_SOURCES = ['extern/re-setup-kit/src/ds_dump.cpp', 'extern/re-setup-kit/src/hash.cpp', 'tests/fs/kit_names.cpp']
ROM_SOURCES = ['src/platform/fs/rom_host.cpp', 'src/platform/fs/romfs.cpp'] + KIT_SOURCES
ROM_HEADERS = ['src/platform/fs/rom_host.h', 'src/platform/fs/romfs.h', 'extern/re-setup-kit/include/rekit/ds_dump.h',
               'extern/re-setup-kit/include/rekit/hash.h', 'src/game/sdk/rom_fs.h', 'tests/objects/startup_romfs.py',
               'tests/objects/romfs_reader.py']
CLI_SOURCES = ['tests/objects/startup_cli.cpp', 'tests/objects/tasks_image.cpp', 'tests/objects/boot_ops.cpp',
               'tests/objects/render_ops.cpp', 'tests/objects/effect_ops.cpp',
               'tests/objects/resload_ops.cpp', 'tests/objects/archive_ops.cpp', 'tests/objects/prim_ops.cpp',
               'tests/objects/byaml_ops.cpp', 'tests/objects/enemy_death_ops.cpp', 'tests/objects/course_ops.cpp', 'tests/objects/stage_ops.cpp',
               'tests/objects/kind_ops.cpp', 'tests/objects/camera_ops.cpp', 'tests/objects/play_camera_ops.cpp', 'tests/objects/follow_step_ops.cpp', 'tests/objects/actor_ops.cpp', 'tests/objects/life_ops.cpp',
               'tests/objects/read_ahead_ops.cpp',
               'tests/objects/world_ops.cpp', 'tests/objects/links_ops.cpp', 'tests/objects/camera_tour_ops.cpp', 'tests/objects/way_in_ops.cpp', 'tests/objects/world_kind_ops.cpp', 'tests/objects/link_models_ops.cpp', 'tests/objects/link_body_ops.cpp', 'tests/objects/link_move_ops.cpp', 'tests/objects/link_made_ops.cpp', 'tests/objects/enemy_made_ops.cpp', 'tests/objects/hit_ops.cpp', 'tests/objects/follow_ops.cpp', 'tests/objects/lead_ops.cpp', 'src/platform/gfx/record/draw_record.cpp', 'tests/objects/place_request_ops.cpp', 'tests/objects/link_events_ops.cpp', 'tests/objects/way_in_over_ops.cpp', 'tests/objects/link_motion_ops.cpp', 'tests/objects/link_shown_ops.cpp', 'tests/objects/collision_ops.cpp', 'tests/objects/collision_hits.cpp', 'tests/objects/next_room_ops.cpp', 'tests/objects/link_frame_ops.cpp', 'tests/objects/link_door_ops.cpp', 'tests/objects/link_touch_ops.cpp', 'tests/objects/link_step_ops.cpp', 'tests/objects/link_corner_ops.cpp', 'tests/objects/link_good_place_ops.cpp', 'tests/objects/link_safe_ground_ops.cpp', 'tests/objects/collision_near.cpp', 'tests/objects/collision_flat.cpp', 'tests/objects/link_asks_ops.cpp', 'tests/objects/stage_made_ops.cpp', 'tests/objects/enemy_move_ops.cpp', 'tests/objects/enemy_draw_ops.cpp', 'tests/objects/enemy_react_ops.cpp', 'tests/objects/world_stage_ops.cpp', 'tests/objects/sword_hit_ops.cpp', 'tests/objects/link_arrives_ops.cpp', 'tests/objects/reaction_ops.cpp'] + GAME
SOURCES = CLI_SOURCES + ['tests/objects/tasks_image.h', 'tests/objects/block_image.h', 'tests/objects/renew.h', 'tests/objects/asset_image.h', 'tests/objects/bch_image.h', 'tests/objects/instance_image.h', 'src/game/sead/delegate.h', 'tests/objects/told_ops.h', 'tests/gfx/words_check.h', 'tests/gfx/file_words.h', 'src/platform/gfx/record/file_lists.h', 'src/platform/assets/bch_lists.h', 'src/platform/assets/bch_settings.h', 'src/platform/assets/bch_view.h', 'src/platform/assets/bch_model.h',
                         'tests/objects/block_compare.py', 'tests/objects/startup_run.py', 'tests/objects/build_cache.py', 'tests/native/quiet_faults.h', 'tests/objects/objects_run.py',
                         'src/game/app/app_framework.h', 'src/game/app/engine_singleton.h', 'src/game/app/game_input.h', 'src/game/app/game_threads.h', 'src/game/app/save_data.h', 'src/game/app/streetpass.h', 'src/game/common/crc_table.h', 'src/game/app/main_singletons.h',
                         'src/game/app/resource_root.h', 'src/game/common/not_ported.h', 'src/game/common/object_00709df8.h',
                         'src/game/common/world_objects.h', 'src/game/actor/actor_shadow.h', 'src/game/player/player.h', 'src/game/player/player_parts.h', 'src/game/player/player_buttons.h', 'src/game/player/player_states.h', 'src/game/player/state_machine.h', 'src/game/player/state_machine_buttons.h', 'src/game/player/state_action.h', 'src/game/player/action_wait.h', 'src/game/player/action_items.h', 'src/game/player/action_door.h', 'src/game/player/action_stage.h', 'src/game/player/action_talk.h', 'src/game/player/action_scene.h', 'src/game/common/world_start.h', 'src/game/common/world_step.h', 'src/game/collision/collision_file.h', 'src/game/graphics/calc_parts.h', 'src/game/demo/demo.h', 'src/game/crt/runtime_leaves.h', 'src/game/common/world_kind.h', 'src/game/common/stage_made.h', 'src/game/player/link_models.h', 'src/game/player/player_model.h', 'src/game/collision/file_shape.h', 'src/game/collision/file_tree.h', 'src/game/collision/file_bytes.h', 'src/game/collision/wall_shapes.h', 'src/game/graphics/fog.h', 'src/game/common/world_stage.h', 'src/game/player/action_sword.h', 'src/game/player/action_swim.h', 'src/game/player/blast.h',
                         'src/game/common/bit_flags.h', 'src/game/globals/globals.h',
                         'src/game/graphics/display.h', 'src/game/graphics/gpu_memory.h', 'src/game/graphics/gpu_start.h',
                         'src/game/graphics/gx_allocator.h', 'src/game/sdk/ctr_host.h', 'src/game/sdk/gx.h', 'src/game/sdk/gr_vertex.h', 'src/game/sdk/gr_shader.h',
                         'src/game/sdk/os_memory.h', 'src/game/sdk/os_slider.h', 'src/game/sdk/kernel.h', 'src/game/sdk/os_sync.h', 'tests/objects/ctr_kernel.py', 'src/game/sead/critical_section.h', 'src/game/sead/disposer.h',
                         'src/game/sead/exp_heap.h', 'src/game/sead/file_device.h', 'src/game/sead/frame_heap.h', 'src/game/sead/framework.h',
                         'src/game/sead/heap.h', 'src/game/sead/list.h', 'src/game/sead/ptr_array.h',
                         'src/game/sead/random.h', 'src/game/sead/resource_mgr.h', 'src/game/sead/safe_string.h',
                         'src/game/sead/method_tree.h', 'src/game/sead/singleton.h', 'src/game/sead/task.h',
                         'src/game/sead/task_mgr.h', 'src/game/sead/thread.h', 'src/game/common/state_mgr.h',
                         'src/game/sead/obj_array.h', 'src/game/sound/music_machines.h', 'src/game/sound/sound_parts.h',
                         'src/game/sound/sound_system.h', 'src/game/sound/sound_effects.h', 'src/game/sound/sound_library.h',
                         'src/game/sound/audio_mgr.h',
                         'tests/objects/sound_image.h',
                         'tests/objects/startup_sound.py', 'tests/objects/startup_scene.py', 'tests/objects/startup_soundprep.py', 'tests/objects/startup_soundcmd.py', 'tests/objects/startup_sound_frame.py', 'tests/objects/sound_frame_ops.h', 'tests/objects/startup_sound_end.py', 'tests/objects/sound_end_ops.h', 'tests/objects/startup_world_sound.py', 'tests/objects/startup_placed_sound.py', 'tests/objects/placed_sound_ops.h', 'tests/objects/world_sound_ops.h', 'src/game/engine/fast_math.h',
                         'tests/objects/startup_audioprep.py', 'tests/objects/audioprep_image.h',
                         'tests/objects/startup_boot.py', 'tests/objects/save_fs_script.py', 'tests/objects/save_fs_script.h', 'tests/objects/boot_image.h', 'tests/objects/save_image.h', 'tests/objects/boot_ops.h',
                         'src/game/sead/task_scene.h', 'src/game/sead/controller_mgr.h', 'src/game/sead/controller_wrapper.h', 'src/game/sdk/input_library.h', 'src/game/sdk/pad_reader.h', 'src/game/sdk/system_settings.h', 'src/game/sdk/game_coin_library.h', 'src/game/sdk/save_fs.h', 'src/game/sdk/cec.h',
                         'src/game/sead/mathf.h', 'src/game/common/game_tables.h', 'src/game/actor/actor_names_0x005D0FF8.inc', 'src/game/player/link_motion_names_0x005C7318.inc', 'src/platform/system/float_mode.h', 'tests/objects/game_tables_env.h', 'src/crt/arm_arith.h', 'src/crt/arm_float.h',
                         'tests/objects/startup_inputprep.py', 'tests/objects/inputprep_image.h',
                         'src/game/graphics/viewport.h', 'src/game/graphics/bch_file.h', 'src/game/graphics/bch_model.h', 'src/game/graphics/model_instance.h', 'src/game/graphics/draw_item.h', 'src/game/graphics/bch_animation.h', 'src/game/graphics/render_mgr.h', 'src/game/graphics/holder_2330f8.h', 'src/game/graphics/holder_50450c.h', 'src/game/common/object_0070b850.h', 'src/game/common/object_0070b898.h', 'src/game/graphics/res_font.h', 'src/game/graphics/font_holder.h', 'src/game/input/pause_menu.h', 'src/game/graphics/shader_holder.h', 'src/game/graphics/shadow_shapes.h', 'src/game/actor/actor_profile.h', 'src/game/graphics/scene_env.h', 'src/game/graphics/asset_singleton.h',
                         'src/game/engine/viewport_math.h', 'tests/objects/startup_calc.py', 'tests/objects/calc_ops.h', 'tests/objects/startup_calc_input.py', 'tests/objects/calc_input_ops.h', 'tests/objects/startup_calc_draw.py', 'tests/objects/calc_draw_ops.h', 'tests/objects/startup_light_calc.py', 'tests/objects/light_calc_ops.h', 'src/game/graphics/light_block.h', 'tests/objects/startup_fade.py', 'tests/objects/fade_ops.h', 'tests/objects/startup_layout_anim.py', 'tests/objects/startup_touch_button.py', 'tests/objects/touch_button_ops.h', 'tests/objects/layout_anim_ops.h', 'tests/objects/startup_first.py', 'tests/objects/first_ops.h', 'tests/objects/startup_title.py', 'tests/objects/title_ops.h', 'src/game/common/file_select.h', 'src/game/common/file_select_list.h', 'src/game/common/file_select_button.h', 'src/game/common/ui_push_button.h', 'src/game/common/ui_touch_button.h', 'src/game/common/map_parts.h', 'src/game/common/fissure_marks.h', 'tests/objects/startup_file_button.py', 'tests/objects/file_button_ops.h', 'tests/objects/file_choice_ops.h', 'tests/objects/startup_file_choice.py', 'tests/objects/startup_file_info.py', 'tests/objects/file_info_ops.h', 'src/game/common/file_select_info.h', 'tests/objects/file_button_image.h', 'tests/objects/startup_root_step.py', 'tests/objects/root_step_ops.h', 'tests/objects/startup_render.py', 'tests/objects/render_image.h', 'tests/objects/render_ops.h', 'tests/objects/e_ops.h', 'tests/objects/e_image.h', 'src/game/graphics/holder_2c3034.h', 'src/game/message/lms.h', 'src/game/message/msg_mgr.h', 'src/game/sead/str_tree_map.h', 'tests/objects/str_tree_image.h', 'src/game/graphics/text_writer.h', 'src/game/graphics/font_drawer.h', 'src/game/graphics/font_text_draw.h', 'src/game/graphics/color_pack.h', 'src/game/sdk/gx_command_call.h', 'src/game/layout/text_box.h', 'src/game/layout/pane_walk.h', 'src/game/layout/draw.h', 'tests/objects/startup_area.py', 'tests/objects/area_ops.h', 'tests/objects/startup_file_way.py', 'tests/objects/file_way_ops.h', 'tests/objects/startup_window.py', 'tests/objects/window_ops.h', 'tests/objects/startup_place_light.py', 'tests/objects/place_light_ops.h', 'tests/objects/startup_play_screen.py', 'tests/objects/startup_play_ui.py', 'tests/objects/play_ui_ops.h', 'src/game/common/play_ui.h', 'tests/objects/play_screen_ops.h', 'src/game/common/heart_row.h', 'src/game/common/play_screen.h', 'src/game/common/energy_gauge.h', 'src/game/common/action_prompt.h', 'tests/objects/startup_item_cell.py', 'tests/objects/item_cell_ops.h', 'tests/objects/startup_item_slot.py', 'tests/objects/item_slot_ops.h', 'src/game/common/ui_item_slot.h', 'src/game/common/ui_item_parts.h', 'src/game/common/ui_item_cell.h', 'src/game/common/ui_item_icon.h',
                         'src/game/effect/effect_heap.h', 'src/game/effect/effect_system.h', 'src/game/effect/effect_tables.h',
                         'src/game/effect/effect_frame.h', 'src/game/effect/effect_shapes.h', 'src/game/effect/effect_emit.h',
                         'src/game/effect/effect_motion.h', 'src/game/effect/effect_particles.h', 'src/game/effect/effect_plain.h', 'src/game/effect/effect_parts.h', 'src/game/effect/effect_children.h', 'src/game/effect/effect_full.h', 'src/game/effect/effect_trails.h',
                         'tests/objects/startup_effect_draw.py', 'tests/objects/effect_draw_ops.h', 'tests/objects/startup_effect_start.py', 'tests/objects/effect_start_ops.h', 'tests/objects/startup_effect_entry.py', 'tests/objects/effect_entry_ops.h', 'tests/objects/startup_effect_lit.py', 'tests/objects/effect_lit_ops.h', 'tests/objects/effect_visits.h', 'src/game/effect/effect_data.h',
                         'src/game/crt/float_to_s64.h', 'src/crt/game_sine.h', 'tests/objects/startup_effect.py',
                         'tests/objects/effect_ops.h',
                         'tests/objects/startup_resload.py', 'tests/objects/startup_cull.py', 'tests/objects/cull_ops.h', 'tests/objects/startup_pose.py', 'tests/objects/pose_ops.h', 'tests/objects/resload_ops.h',
                         'tests/objects/startup_neighbor.py', 'tests/objects/neighbor_ops.h', 'tests/objects/startup_anim.py', 'tests/objects/anim_ops.h',
                         'tests/objects/startup_archive.py', 'tests/objects/archive_ops.h',
                         'tests/objects/startup_prim.py', 'tests/objects/startup_shadow.py', 'tests/objects/shadow_ops.h', 'tests/objects/startup_own_draw.py', 'tests/objects/own_draw_ops.h', 'tests/objects/startup_frame_draw.py', 'tests/objects/frame_draw_ops.h', 'tests/objects/startup_frame_end.py', 'tests/objects/frame_end_ops.h', 'tests/objects/startup_mesh_draw.py', 'tests/objects/mesh_draw_ops.h', 'tests/objects/startup_mesh_lights.py', 'tests/objects/mesh_lights_ops.h', 'tests/objects/startup_mesh_uniforms.py', 'tests/objects/mesh_uniforms_ops.h', 'src/game/engine/texcoord_math.h', 'src/game/graphics/mesh_draw.h', 'tests/objects/startup_scene_steps.py', 'tests/objects/scene_steps_ops.h', 'tests/objects/startup_capture.py', 'tests/objects/capture_ops.h', 'tests/objects/startup_eye_views.py', 'tests/objects/eye_views_ops.h', 'src/game/graphics/gpu_frame.h', 'tests/objects/prim_ops.h', 'tests/objects/prim_image.h',
                         'src/game/graphics/primitive_renderer.h', 'src/game/sdk/gr_shader_full.h',
                         'src/game/sdk/gr_render_parts.h', 'src/game/sdk/gr_texture.h', 'src/game/sdk/h3d_model.h', 'src/game/sdk/h3d_pose.h', 'src/game/sdk/h3d_animation.h', 'src/game/graphics/primitive_util.h',
                         'tests/objects/play_camera_read.py', 'tests/objects/play_camera_ops.h', 'src/game/common/play_camera.h', 'src/game/common/follow_view.h', 'src/game/engine/fading_wave.h', 'tests/objects/startup_byaml.py', 'tests/objects/byaml_ops.h', 'tests/objects/course_read.py', 'tests/objects/course_ops.h', 'tests/objects/stage_read.py', 'tests/objects/stage_ops.h', 'tests/objects/kind_ready.py', 'tests/objects/kind_ops.h', 'tests/objects/camera_read.py', 'tests/objects/camera_ops.h', 'tests/objects/actor_make.py', 'tests/objects/actor_ops.h', 'tests/objects/quiet_actor.h', 'tests/objects/life_run.py', 'tests/objects/life_ops.h', 'tests/objects/read_ahead.py', 'tests/objects/read_ahead_ops.h', 'tests/objects/world_read.py', 'tests/objects/world_ops.h', 'tests/objects/world_step.py', 'tests/objects/world_step_ops.h', 'src/game/common/stage_lookups.h', 'src/game/actor/area_change_clip.h', 'src/game/collision/shape.h', 'src/game/collision/collider.h', 'src/game/collision/collision_mgr.h', 'src/game/engine/sin_cos_table.h', 'src/game/engine/mtx_math.h', 'src/game/engine/vec_math.h', 'src/game/sound/actor_sounds.h', 'src/game/sead/unit_heap.h', 'src/game/sead/delegate_event.h', 'src/game/common/camera_area.h', 'src/game/common/stage_file.h', 'src/game/common/stage_object.h', 'src/game/common/entry_actor.h', 'src/game/common/actors.h', 'src/game/common/byaml_iter.h', 'tests/objects/links_read.py', 'tests/objects/links_ops.h', 'src/game/effect/effect_links.h', 'src/game/effect/sound_links.h', 'src/game/effect/link_read.h', 'src/game/sdk/h3d_element.h', 'tests/objects/camera_tour.py', 'tests/objects/camera_tour_ops.h', 'tests/objects/way_in.py', 'tests/objects/way_in_ops.h', 'src/game/common/way_in_event.h', 'src/game/sdk/h3d_curve.h', 'src/game/sdk/h3d_play.h', 'src/game/sdk/h3d_keys.h', 'tests/objects/world_kind_read.py', 'tests/objects/world_kind_ops.h', 'tests/objects/link_models_read.py', 'tests/objects/link_models_ops.h', 'tests/objects/hit_run.py', 'tests/objects/hit_ops.h', 'src/game/player/hit_receiver.h', 'src/game/player/effect_slots.h', 'tests/objects/follow_read.py', 'tests/objects/follow_ops.h', 'src/game/common/angle_leaves.h', 'src/game/common/float_leaves.h', 'src/game/common/camera_tags.h', 'src/game/common/way_math.h', 'tests/objects/lead_read.py', 'tests/objects/lead_ops.h', 'tests/objects/link_body_read.py', 'tests/objects/link_move_read.py', 'tests/objects/link_move_ops.h', 'src/game/player/flat_link.h', 'tests/objects/link_body_ops.h', 'tests/objects/link_made_read.py', 'tests/objects/link_made_ops.h', 'tests/objects/enemy_made_read.py', 'tests/objects/enemy_made_ops.h', 'src/game/enemies/enemy.h', 'src/game/enemies/reactions.h', 'tests/objects/made_player.h', 'src/game/player/player_host.h', 'tests/objects/place_request.py', 'tests/objects/place_request_ops.h', 'src/game/common/place_request.h', 'tests/objects/link_events.py', 'tests/objects/link_events_ops.h', 'src/game/common/camera_event.h', 'src/game/common/talk_event.h', 'src/game/message/talk.h', 'src/game/player/player_events.h', 'src/game/player/player_events_order.h', 'tests/objects/way_in_over.py', 'tests/objects/way_in_over_ops.h', 'src/game/common/dungeon_map.h', 'tests/objects/link_motion_read.py', 'tests/objects/link_shown_read.py', 'tests/objects/link_motion_ops.h', 'tests/objects/link_shown_ops.h', 'src/game/player/state_machine.h', 'src/game/player/state_action.h', 'src/game/player/player_parts.h', 'src/game/player/player_buttons.h', 'src/game/player/state_machine_buttons.h', 'src/game/player/player_states.h', 'src/game/player/action_wait.h', 'src/game/player/action_items.h', 'src/game/player/action_door.h', 'src/game/player/action_stage.h', 'src/game/player/action_talk.h', 'src/game/engine/euler_angles.h', 'tests/objects/collision_read.py', 'tests/objects/collision_ops.h', 'tests/objects/collision_hits.h', 'tests/objects/collision_hits.py', 'tests/objects/next_room.py', 'tests/objects/next_room_ops.h', 'tests/objects/link_frame_read.py', 'tests/objects/link_frame_ops.h', 'tests/objects/link_door_read.py', 'tests/objects/link_door_ops.h', 'tests/objects/link_touch_read.py', 'tests/objects/link_touch_ops.h', 'src/game/player/link_touch.h', 'tests/objects/link_step_read.py', 'tests/objects/link_corner_read.py', 'tests/objects/link_good_place_read.py', 'tests/objects/link_step_ops.h', 'tests/objects/link_corner_ops.h', 'tests/objects/link_good_place_ops.h', 'src/game/player/player_step.h', 'src/game/sound/ground_sound.h', 'tests/objects/follow_step_read.py', 'tests/objects/follow_step_ops.h', 'src/game/common/follow_step.h', 'tests/objects/link_safe_ground_read.py', 'tests/objects/link_safe_ground_ops.h', 'tests/objects/collision_near.h', 'tests/objects/collision_near.py', 'tests/objects/collision_flat.h', 'tests/objects/collision_flat.py', 'tests/objects/startup_enemy_death.py', 'tests/objects/enemy_death_ops.h', 'src/game/actor/left_things.h', 'tests/objects/link_asks_read.py', 'tests/objects/link_asks_ops.h', 'tests/objects/sound_play_read.py', 'tests/objects/sound_play_ops.h', 'src/game/effect/sound_play.h', 'tests/objects/stage_made.py', 'tests/objects/stage_made_ops.h', 'tests/objects/enemy_move_read.py', 'tests/objects/enemy_move_ops.h', 'tests/objects/enemy_draw_read.py', 'tests/objects/enemy_draw_ops.h', 'tests/objects/enemy_react_read.py', 'tests/objects/enemy_react_ops.h', 'src/game/enemies/enemy_react.h', 'src/game/enemies/extra_model.h', 'tests/objects/world_stage_read.py', 'tests/objects/world_stage_ops.h', 'tests/objects/sword_hit_read.py', 'tests/objects/sword_hit_ops.h', 'src/game/player/sword_hit.h', 'src/game/player/action_sword.h', 'tests/objects/link_arrives_read.py', 'tests/objects/link_arrives_ops.h', 'tests/objects/reaction_read.py', 'tests/objects/reaction_ops.h'] + ROM_SOURCES + ROM_HEADERS

EXIT_NOT_PORTED, EXIT_ORIGINAL_FAULTS, EXIT_GAME_STOPPED, EXIT_ALL_THREADS_WAIT = 90, 91, 92, 94   # not_ported.h's
MAIN, STOP = 0x00100F68, 0x00101288   # the framework's run (slot +0x10), not taken
DEVICE, DEVICE_SIZE = 0x14000000, 0x3850000     # the device memory main sizes (os_memory.cpp's figures)
ROOT_MEMORY, ROOT_MEMORY_SIZE = 0x08040000, 0x20000
SHARED_PAGE = 0x1FF80000                         # the kernel's shared page: +0x40, APPMEMALLOC
SLIDER_PAGE = 0x1FF81000                         # the second one: +0x80 the 3D slider, +0x84 a byte that turns it off
EYES, EYES_WIDTH = 0x00564688, 0x0079D144        # half of (r0's +0x48 over this width), times the slider
VBLANK_WAIT, LISTS_WAIT = 0x00601900, 0x00601878   # where the GPU service's wait returns in its two loops
VBLANK_NS, LISTS_NS = 16_715_000, 1_000_000      # what each waits here: a refresh of the 3DS's screens, and 1 ms
TLS = arm_original.HEAP + 0x100                  # the main thread's thread-local block; thread n's is 0x40 * n on
TLS_STEP, MAX_THREADS = 0x40, 7
THREAD_EXIT = arm_original.RETURN + 0x100         # where a started thread's function returns to: the thread ends
NAME = arm_original.HEAP + 0x300                 # a SafeString "TestHeap"
NAME_CHARS = arm_original.HEAP + 0x310
TEXT_NAME = arm_original.HEAP + 0x340           # a SafeString over TEXT_AT, for 'N'
ARENA_AT = arm_original.HEAP + 0x400            # an Arena {start, size}, for 'S'
ARG_AT = arm_original.HEAP + 0x420              # an InitializeArg {heap size, arena}, for 'S'
TEXT_AT = arm_original.HEAP + 0x10000           # up to 0x40002 bytes
ARENA_START = 0x14100000
BX_LR = 0xE12FFF1E
HEAP_MGR_PTR, ARENA_PTR, DEVICE_PTR = 0x00715210, 0x00715214, 0x00714A30
ROOTS, INDEPENDENT, ARENA_FLAG = 0x0079E048, 0x0079E080, 0x007166B0
HEAP_TREE_LOCK = 0x0079E064                       # HeapMgr's sead::CriticalSection
THREAD_MGR, RANDOM, RESOURCE_MGR, FILE_DEVICE_MGR, FRAMEWORK = 0x00715430, 0x00715388, 0x007153D0, 0x00714F90, 0x00714FA8
GX_ALLOCATOR, RESOURCE_ROOT, SINGLETON_B0, SINGLETON_88 = 0x0070BB50, 0x00712538, 0x007125B0, 0x00712588
SINGLETON_WORD = 0x00712468 + 8                   # main's copy of the second singleton
GX_STATE, DISPLAY = 0x00715918, 0x0079CAB8        # the SDK's graphics state (+1 the VRAM flag) and display state
GFX_MEMORY = 0x00322CF4                           # the framework's slot +0x98: the GPU's memory manager
MGR = 0x0079CAB8                                   # the GPU manager's object (+0x10: started, +0x11: busy)
LINKS = arm_original.HEAP + 0x500   # 'mdet': four tree nodes
SIZES = arm_original.HEAP + 0x500                  # the two screens' sizes, for 'gfx'
SOUND = startup_sound.SOUND                       # the sound system's start
SOUND_PTR = 0x00711F50                            # its instance and disposer
IDENTITY = 0x007A96F0                             # the 3x4 identity the static initializer 0x005A8630 writes
IDENTITY44 = 0x007A9860                           # and the 4x4 identity
IDENTITY33 = 0x007A95DC                           # sead's Matrix33f::ident
VECTORS3 = 0x007A9230                             # sead's Vector3f ex, ey, ez, ones and zero, 12 bytes apart
TASK_ROOT = 0x00103C10
# The operations after the run that drive the Prepare Thread and the first task (thread_op).
THREAD_OPS = ('send', 'quit', 'wait', 'qw', 'qw20', 'state', 'tbyte', 'treq', 'tentry', 'task', 'ins', 'lock', 'unlock',
              'tryjam', 'trydq', 'tpool', 'sleep', 'lsleep', 'bcalc', 'acalc', 'cand', 'wait1', 'door', 'dcb', 'mpause', 'tns',
              'nsleep', 'vset', 'vbl', 'vq', 'rfac', 'fbyte', 'nflag', 'gframe', 'cflag', 'cnest', 'glist', 'sl3d')
LONG_RUN = 2_000_000_000
TASK_ARG = arm_original.HEAP + 0x500   # 'task': the heaps {heap, 0, 0, 0, 0, 0} and the argument {heaps, manager, 0}
# Functions ours stops at as not ported (notPorted), which an operation can reach: the original stops there too.
NOT_PORTED = [0x0049F6F4,
              0x003AA594, 0x003A9FB0, 0x003A9FF8, 0x003AA540,   # the loading fader's states' steps
              # what each race runs as it ends (world_objects.cpp)
              0x00171C1C, 0x001720D0, 0x00171F08, 0x001718C8, 0x001721F4, 0x00171D64,
              0x002FF5D0,   # the scene's part of the render task's three draws (task_scene.cpp)
              0x00494850,   # a menu's page (pause_menu.cpp)
              # what its calc calls: a menu's own input
              0x004B9704,
              0x001DD1C0,   # an actor told of an area's own light (area_change.cpp)
              0x003FA428,   # a model instance's parts that face the camera (model_cull.cpp)
              0x002FF4C0,   # a view that follows a model cleared at the frame's end (holder_2c3034.cpp)
              0x00297974,   # the StreetPass object's (streetpass.cpp)
              0x003AF0BC, 0x003AEEB4, 0x003C4950, 0x003C1FC4, 0x00429D40,
              0x002FE1B4, 0x002FE3D0, 0x002FE2DC, 0x002FE0A4, 0x0048D8CC,   # faders' own (fader_tasks.cpp), and any fader's +0x18
              0x004C5DA8,   # a message waiting to be sent read from the StreetPass box (streetpass.cpp)
              0x0010BEB4,   # a machine's change of state logged by name (state_mgr.h)
              0x00166CF4, 0x001678B8,   # an animation's shares bound, a "Localize" picture's texture (layout_holder.cpp)
              0x00402110, 0x00402B98, 0x00403848,   # drawing no layout asks for (drawer*.cpp)
              0x001E3270, 0x001E3304, 0x001E3338, 0x001E3688,   # the rupee count's steps for the item screen (play_ui.cpp)
              *startup_title.NOT_PORTED,   # the title's (file_select.cpp, save_handout.cpp)
              0x0010173C, 0x004C76D4,   # the HOME menu, POWER and the keyboard (app_framework.cpp); StreetPass after a sleep
              0x002FE724]   # the end of a frame's faders (fader_tasks.cpp)
FRAME_SLOTS = (0x00323180, 0x0032259C, 0x00322880)   # its slots +0x68, +0x78 and +0x7C, which 'gframe' answers
HOST_ENDIAN = 0x007166E0
RUN_END = 0x004A13A8                                # the run's call of slot +0x2C, where the port stops
THREAD_CREATE, TASK_FIRST = 0x00104248, 0x0049E064   # nn::os's thread start; the part that makes the first task
THREAD_HANDLE_BASE, THREAD_ID_BASE = 0xD000, 0x20    # ctr_host.h's kStandInThreadHandleBase and kStandInThreadId
EMPTY_TEXT = 0x0049E724                              # the empty text of the task manager's node (+0x130)
# What the run's objects point at in the code (by their characters), for tasks_image.cpp.
LITERALS = ['sead::RootCalc', 'sead::SysCalc', 'sead::AppCalc', 'sead::TopRootDraw', 'sead::TopSysDraw',
            'sead::TopAppDraw', 'sead::TopAppDrawFinal', 'sead::BtmRootDraw', 'sead::BtmSysDraw', 'sead::BtmAppDraw',
            'sead::BtmAppDrawFinal', 'sead::RightRootDraw', 'sead::RightSysDraw', 'sead::RightAppDraw',
            'sead::RightAppDrawFinal', 'Prepare Thread', 'NullFader', 'NullFaderTask', 'calcCore_', 'BackgroundLoad',
            'Save', 'GameCoin', 'Culling', 'Cross', 'TaskFileFormatCheck']
# Texts that follow code without a zero byte before them, and the game threads' names (in their makers' literal pools;
# "Save" is also elsewhere).
TEXT_AT_CODE = {'NullFaderTask': 0x0048E904, 'calcCore_': 0x0048E38C, 'BackgroundLoad': 0x003AE98C, 'Save': 0x0025D4E4,
                'GameCoin': 0x0034B328, 'Culling': 0x0025EE3C, 'Cross': 0x00297A6C, 'TaskFileFormatCheck': 0x0037B6B8}
# A 0x80-byte create argument copied from main's stack keeps what the stack held in its padding (the bytes after the
# first, those after each entry's three, the three after +0x78): the test leaves them out.
ARG_RESIDUE = [1, 2, 3] + [8 + 0x14 * e + 0x13 for e in range(4)] + [0x79, 0x7A, 0x7B]
TICK_STEP = 0x10000
GPU_STATE = 0x0079CAB8   # the GPU's state object: the vblank counts at +0x154 and +0x158
USING_BEFORE_DEVICE = 0x6B0000 + 0x40000 + 0x60000   # os_memory.cpp: the code's pages, the main stack, the heap

# What the port covers: (address, size) of each function ported, main to its stop; the strings after a function's code
# (named by `add rX, pc`) left out.
FUNCTIONS = [(0x00100F68, STOP - 0x00100F68),
             (0x00101E00, 100), (0x00103D30, 364), (0x00109904, 72), (0x0010AEF8, 12), (0x0010BB14, 60),
             (0x00101E6C, 92), (0x00103E9C, 0x00104108 - 0x00103E9C), (0x001066DC, 56), (0x0010B3EC, 32),
             (0x0010949C, 0x001095D0 - 0x0010949C), (0x0010B380, 64), (0x00109470, 44), (0x001063C0, 264),
             (0x0010A574, 208), (0x0010A644, 208), (0x0010A714, 128), (0x00101ED4, 152), (0x00101FBC, 172),
             (0x00104164, 52), (0x001031B4, 88), (0x00103198, 28), (0x001060C0, 68),
             (0x00102070, 84), (0x00105C64, 24), (0x001097FC, 64), (0x0010B880, 112),
             (0x0010CA4C, 96), (0x0010DA3C, 64), (0x0010BF5C, 120), (0x00103D1C, 20), (0x0010B480, 0x180),
             (0x0010CDB8, 0xA8), (0x0010DB24, 108), (0x0010E250, 68), (0x0010E1C8, 4), (0x0010E1CC, 132),
             (0x0010EFDC, 204), (0x0010F924, 52), (0x0010F8E8, 60), (0x0010F88C, 44), (0x0010D5C8, 112),
             (0x0010FD28, 116), (0x0048BFF4, 52), (0x0010C894, 100), (0x0010D3F0, 0x1B8), (0x0010C930, 284),
             (0x0010D78C, 0x148), (0x0010CAE0, 264), (0x0010D638, 340), (0x0010CEE0, 72), (0x0010CF28, 72),
             (0x00105C5C, 4), (0x00105C60, 4), (0x0010B47C, 4), (0x00103210, 16)]
# The sound system's start (0x00103230) and what it calls. Left out: the heaps' lock and unlock (0x0010C0B8, 0x0010EEE0),
# answered at once here; the SDK's lock setup (0x0010818C) and the C runtime's memcpy (0x0010E3C4), which ours replaces;
# the states' names in the builders' code (0x00106CD0, 0x00106F68, 0x0010787C, 0x0010A378) and the archive's path
# after 0x00105DBC's (0x00106010).
FUNCTIONS += [(0x00103230, 100), (0x00105DBC, 0x00106010 - 0x00105DBC), (0x001064D0, 40), (0x001064F8, 484),
              (0x00106714, 0x00106CD0 - 0x00106714), (0x00106DEC, 0x00106F68 - 0x00106DEC),
              (0x00106FC4, 84), (0x00107018, 0x0010787C - 0x00107018), (0x001078C0, 544), (0x00107AE0, 24), (0x00107AF8, 408),
              (0x00107C90, 108), (0x00107CFC, 60), (0x00107D38, 308), (0x00107E6C, 420),
              (0x001095EC, 48), (0x00109730, 40), (0x00109758, 56), (0x00109790, 20), (0x001097A4, 88),
              (0x00109994, 208), (0x00109A64, 776), (0x00109D6C, 12), (0x00109D78, 108), (0x00109DE4, 116),
              (0x00109E58, 0x0010A378 - 0x00109E58), (0x0010A464, 104), (0x0010A4CC, 168), (0x0010A794, 40), (0x0010B368, 24),
              (0x0010B3C0, 44), (0x0010B40C, 12), (0x0010B418, 100), (0x0010B64C, 136), (0x0010B6D4, 12),
              (0x0010B6E0, 196), (0x0010B7A4, 52), (0x0010B7D8, 88), (0x0010B830, 44), (0x0010B85C, 36),
              (0x0010B8F0, 64), (0x0010B930, 36), (0x0010BA78, 60), (0x0010BB50, 324), (0x0010BC94, 324),
              (0x0010BDD8, 24), (0x0010BDF0, 72), (0x0010BE38, 12), (0x0010BE44, 44), (0x0010BE70, 44),
              (0x0010BEC4, 152), (0x0010C3D8, 80), (0x0010C428, 92), (0x0010C484, 96), (0x0010C4E4, 56),
              (0x0010C51C, 112), (0x0010C58C, 96), (0x0010C5EC, 144), (0x0010C67C, 356), (0x0010C7F8, 108),
              (0x0010C864, 48), (0x0010C8F8, 16), (0x0010C908, 40), (0x0010CAAC, 52), (0x0010CF7C, 324),
              (0x0010D0C0, 44), (0x0010D370, 64), (0x0010D3B0, 32), (0x0010DEB0, 28), (0x0010DECC, 36),
              (0x0010E294, 16), (0x006916EC, 4)]
# The functions the run ported (address, size without the texts after the code): its coverage is checked by the
# startup_tasks test.
TASK_FUNCTIONS = [(0x004A12E0, 0x004A13A8 - 0x004A12E0), (0x0049CE98, 0x30), (0x0049E510, 0x210), (0x0049FA78, 0x5C),
                  (0x0049DC40, 0x0049DE2C - 0x0049DC40), (0x0049E064, 0x1C8), (0x0048FAB0, 0x40), (0x0049BEAC, 0x14C),
                  (0x0049BD4C, 0xF4), (0x00109868, 0x90), (0x0048E140, 0x224), (0x0048E8DC, 0x28),
                  (0x0049A188, 0x404), (0x0049546C, 0x1B0), (0x0049AE90, 0x24), (0x0048E8AC, 0x1C),
                  (0x001096AC, 0x70), (0x00490A18, 0xA0), (0x0049FB60, 0x64), (0x0049FBC4, 0x60)]
# The Prepare Thread and what it reaches (ALBW-127): its entry and run, the messages, quitting and waiting, the task
# manager's thread body, change of state and insertion, the heap adjustment, and nn::os's queue, semaphore and lock.
PREPARE_FUNCTIONS = [(0x0049E3C8, 328), (0x0049DA04, 472), (0x0049D0D8, 272), (0x0049F9C8, 160), (0x0049BBCC, 108),
                     (0x0049BCB8, 60), (0x0048C0EC, 48), (0x0049BC70, 72), (0x0049BE50, 76), (0x0049BC38, 12),
                     (0x0049BC44, 44), (0x0048FA94, 28), (0x0068C464, 88), (0x00676500, 48), (0x0048C11C, 40),
                     (0x0048C098, 40), (0x001103B0, 192), (0x00676328, 128), (0x0067660C, 204), (0x00676478, 136),
                     (0x006763A8, 208), (0x0067629C, 140), (0x00676530, 200), (0x003CD7B4, 180), (0x003CD868, 120),
                     (0x0010DEB0, 28), (0x0010818C, 24), (0x0010C0C0, 56), (0x0010BFD4, 40), (0x0010BFFC, 188),
                     (0x0010C160, 32), (0x0010A938, 84), (0x0048B7E4, 48), (0x0049F7D4, 100), (0x0010C0B8, 8),
                     (0x0010EEE0, 8), (0x00106388, 12), (0x0010EDBC, 16), (0x00110710, 48),
                     (0x00106394, 8)]
_exe = []
LITS = ['']   # the literals line, set by run()


def build_cli():
    """The startup CLI, built once per change of its sources, their headers, the compiler or the flags
    (tests/objects/build_cache.py): a test process that finds it built for the same files reuses it."""
    if not _exe:
        rom = [native.std_flag(), '-O2', '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'include'),
               '-I' + str(ROOT / 'extern' / 're-setup-kit' / 'third_party')]
        cli = [native.std_flag(), '-O2', '-Wall', '-Wextra', '-Wno-unused-parameter', '-fno-fast-math', '-ffp-model=strict',
               '-I' + str(ROOT / 'src'), '-I' + str(ROOT / 'tests' / 'objects')]
        units = [(str(ROOT / s), cli) for s in CLI_SOURCES] + [(str(ROOT / s), rom) for s in ROM_SOURCES]
        name = 'startup_cli.exe' if sys.platform == 'win32' else 'startup_cli'
        path, _ = build_cache.cached_build(native.build_dir(), name, native.compiler(), units, [native.std_flag()])
        _exe.append(path)
    return _exe[0]


class Fault(Exception):
    pass


class _Original:
    """The original's side: its memory as at start-up, the hooks, and the state as startup_cli.cpp prints it."""

    def __init__(self, o, code):
        from unicorn import UC_HOOK_CODE, UC_HOOK_INTR
        from unicorn import arm_const as A
        self.o, self.uc, self.A, self.code = o, o.uc, A, code
        self.calls, self.skipped = [], []
        self.gsp_ok = True
        self.console, self.refreshes, self.busy_waits = [0, 0, 0, 0], [], 0   # startup_frame_end.py's 'feask' and 'fewaits'
        self.sizes = [400.0, 240.0, 320.0, 240.0]
        self.answers = {}
        self.tick = 0
        handlers = {0x0010DA24: self.on_tick, 0x0010EAE8: self.on_thread_id, 0x0010F228: self.on_priority,
                    0x00108010: self.on_fs_init, 0x0010D0F4: self.on_rom_size,
                    0x0010D150: self.on_mount, 0x001022A0: self.on_using,
                    0x00101DC4: self.on_control_memory, 0x0010A98C: self.on_panic, THREAD_CREATE: self.on_thread_create,
                    0x003E31E4: self.on_gsp_zero, 0x003E3B9C: self.on_gsp_one, 0x003E3C74: self.on_gsp_zero,
                    0x003E3C28: self.on_gsp_nop, 0x003E3B68: self.on_gsp_nop, 0x006019B4: self.on_gsp_nop,
                    0x003E336C: self.on_gsp_wait, 0x003E3F00: self.on_gsp_lock, 0x003E3F10: self.on_gsp_unlock,
                    0x0060226C: self.on_gsp_send, 0x003E35DC: self.on_gsp_flush_cache, 0x00108AA4: self.on_gsp_black, 0x003E34D8: self.on_gsp_picture,
                    0x003E46A4: self.on_home, 0x00105804: self.on_forget_home, 0x003E5120: self.on_power,
                    0x00104F68: self.on_sleep_asked, 0x00104A2C: self.on_answer_sleep, 0x004995A4: self.on_unported, 0x00499590: self.on_unported}
        self.patched = {a: o.read(a, 4) for a in handlers}
        for a in handlers:
            o.write(a, struct.pack('<I', BX_LR))
        self.hooks = [self.uc.hook_add(UC_HOOK_CODE, self._wrap(h), None, a, a) for a, h in handlers.items() if h]
        self.hooks.append(self.uc.hook_add(UC_HOOK_INTR, self.on_interrupt))
        self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._wrap(self.on_alloc_log), None, 0x001B7C24, 0x001B7C24))
        self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._wrap(self.on_free_log), None, 0x001B79E8, 0x001B79E8))
        self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._wrap(self.on_clear), None, 0x00110490, 0x00110490))
        self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._wrap(self.on_task_first), None, TASK_FIRST, TASK_FIRST))
        self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._wrap(self.on_halt), None, 0x0010C1B8, 0x0010C1B8))
        self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._wrap(self.on_thread_exit), None, THREAD_EXIT,
                                           THREAD_EXIT))
        for a in FRAME_SLOTS:
            self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._frame_slot, None, a, a))
        for a in NOT_PORTED:
            self.hooks.append(self.uc.hook_add(UC_HOOK_CODE, self._not_ported, None, a, a))
        self.kernel = ctr_kernel.Kernel(self.uc, TLS)
        self.run_watch, self.run_pieces, self.extra_tasks, self.make = None, [], [], None
        self.nostop = False
        self.past_stops = False   # startup_frames.py: the original runs on past NOT_PORTED, its services answered
        self.frame158 = None
        self.until = set()
        self.fw3ds, self.bl, self.created = 0, '', 0
        self.mapped = []
        for at, size in ((DEVICE, DEVICE_SIZE), (ROOT_MEMORY, ROOT_MEMORY_SIZE), (SHARED_PAGE, 0x1000),
                         (SLIDER_PAGE, 0x1000)):
            self.map(at, size)
        self.saved = o.data_as_loaded   # as loaded, never what another test in this process left in the shared emulator
        self.zeros = bytes(DEVICE_SIZE)
        self.sound = startup_sound.SoundStart(o, self.u32, ROOTS, DEVICE, DEVICE_SIZE)
        self.scene = startup_scene.SceneOps(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS)
        self.prep = startup_soundprep.SoundPrep(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.neighbor = startup_neighbor.Neighbor(self)
        self.scmd = startup_soundcmd.SoundCommands(self, Fault)
        self.aprep = startup_audioprep.AudioPrep(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.iprep = startup_inputprep.InputPrep(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS,
                                                 startup_scene.CTX, startup_scene.MAKE)
        self.boot = startup_boot.Boot(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.render = startup_render.RenderOps(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.effect = startup_effect.EffectOps(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.rom = startup_romfs.RomHooks(self, Fault)
        self.resload = startup_resload.ResLoad(self, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.archive = startup_archive.Archive(self, Fault)
        self.frame_draw = startup_frame_draw.FrameDrawOps(self)
        self.frame_end = startup_frame_end.FrameEndOps(self)
        self.scene_steps = startup_scene_steps.SceneStepsOps(self)
        self.capture = startup_capture.CaptureOps(self)
        self.eye_views = startup_eye_views.EyeViewsOps(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE)
        self.mesh_draw = startup_mesh_draw.MeshDrawOps(self)
        self.mesh_lights = startup_mesh_lights.MeshLightsOps(self)
        self.mesh_uniforms = startup_mesh_uniforms.MeshUniformsOps(self)
        self.shadow = startup_shadow.ShadowOps(self)
        self.own_draw = startup_own_draw.OwnDrawOps(self)
        self.prim = startup_prim.PrimOps(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE, ROOTS, Fault)
        self.byaml = startup_byaml.ByamlOps(self, HEAP_MGR_PTR)
        self.enemy_death = startup_enemy_death.EnemyDeathOps(self)
        self.course = course_read.CourseOps(self, NAME, HEAP_MGR_PTR, DEVICE, DEVICE_SIZE)
        self.stage = stage_read.StageOps(self)
        self.kinds = kind_ready.KindOps(self, HEAP_MGR_PTR)
        self.cameras = camera_read.CameraOps(self)
        self.play_camera = play_camera_read.PlayCameraOps(self)
        self.camera_tour = camera_tour.CameraTourOps(self)
        self.way_in = way_in.WayInOps(self)
        self.follow = follow_read.FollowOps(self)
        self.lead = lead_read.LeadOps(self)
        self.place_request = place_request.PlaceRequestOps(self)
        self.link_events = link_events.LinkEventsOps(self)
        self.way_in_over = way_in_over.WayInOverOps(self)
        self.next_room = next_room.NextRoomOps(self)
        self.actors = actor_make.ActorOps(self)
        self.life = life_run.LifeOps(self)
        self.hit = hit_run.HitOps(self)
        self.world = world_read.WorldOps(self)
        self.ahead = read_ahead.ReadAheadOps(self)
        self.links = links_read.LinksOps(self)
        self.sound_play = sound_play_read.SoundPlayOps(self)
        self.world_kind = world_kind_read.WorldKindOps(self)
        self.stage_made = stage_made.StageMadeOps(self)
        self.world_stage = world_stage_read.WorldStageOps(self)
        self.link_models = link_models_read.LinkModelsOps(self)
        self.collision = collision_read.CollisionOps(self)
        self.link_body = link_body_read.LinkBodyOps(self, DEVICE, DEVICE_SIZE)
        self.link_motion = link_motion_read.LinkMotionOps(self)
        self.link_move = link_move_read.LinkMoveOps(self, DEVICE, DEVICE_SIZE)
        self.link_made = link_made_read.LinkMadeOps(self)
        self.enemy_made = enemy_made_read.EnemyMadeOps(self)
        self.enemy_move = enemy_move_read.EnemyMoveOps(self)
        self.enemy_draw = enemy_draw_read.EnemyDrawOps(self)
        self.enemy_react = enemy_react_read.EnemyReactOps(self)
        self.link_shown = link_shown_read.LinkShownOps(self)
        self.link_frame = link_frame_read.LinkFrameOps(self)
        self.link_door = link_door_read.LinkDoorOps(self, Fault)
        self.link_arrives = link_arrives_read.LinkArrivesOps(self)
        self.link_touch = link_touch_read.LinkTouchOps(self)
        self.link_step = link_step_read.LinkStepOps(self)
        self.follow_step = follow_step_read.FollowStepOps(self)
        self.link_asks = link_asks_read.LinkAsksOps(self)
        self.link_corner = link_corner_read.LinkCornerOps(self)
        self.link_good_place = link_good_place_read.LinkGoodPlaceOps(self)
        self.link_safe_ground = link_safe_ground_read.LinkSafeGroundOps(self)
        self.sword_hit = sword_hit_read.SwordHitOps(self)
        self.gfx = startup_gfx.GfxStart(o, self.u32, ROOTS, DEVICE, DEVICE_SIZE, lambda text: self.calls.append(text),
                                        startup_sound.heaps)
        self.gfx.screens = self.screens
        self.gpu = gpumem_run._Original(o)
        self.uc.ctl_flush_tb()

    def map(self, at, size):   # the pages not mapped yet (an earlier test in this process may have mapped some)
        regions = list(self.uc.mem_regions())
        page = at
        while page < at + size:
            if any(b <= page <= e for b, e, _ in regions):
                page += 0x1000
                continue
            end = page
            while end < at + size and not any(b <= end <= e for b, e, _ in regions):
                end += 0x1000
            self.uc.mem_map(page, end - page)
            self.mapped.append((page, end - page))
            page = end

    def close(self):
        self.gfx.close()
        self.sound.close()
        self._end_run_watch()
        self.scene.close()
        self.prep.close()
        self.scmd.close()
        self.aprep.close()
        self.iprep.close()
        self.boot.close()
        self.render.close()
        self.effect.close()
        self.resload.close()
        self.prim.close()
        self.rom.close()
        for h in self.hooks:
            self.uc.hook_del(h)
        for a, v in self.patched.items():
            self.o.write(a, v)
        self.o.write(arm_original.DATA, self.saved)
        for at, size in self.mapped:
            self.uc.mem_unmap(at, size)
        self.uc.ctl_flush_tb()

    def _wrap(self, handler):
        def hook(uc, pc, size, user):
            handler()
        return hook

    def reg(self, i):
        return self.uc.reg_read(self.A.UC_ARM_REG_R0 + i)

    def ret(self, v):
        self.uc.reg_write(self.A.UC_ARM_REG_R0, v & 0xFFFFFFFF)

    def stack(self, i):
        return self.u32(self.uc.reg_read(self.A.UC_ARM_REG_SP) + 4 * i)

    # --- the hooked calls ---
    def on_tick(self):
        self.tick += TICK_STEP
        self.calls.append('tick%x' % self.tick)
        self.o.write(self.reg(0), struct.pack('<Q', self.tick))

    def on_thread_id(self):
        handle = self.reg(1)
        if handle == 0xFFFF8000:   # the running thread
            self.calls.append('id')
            me = self.kernel.current.handle
            self.put(self.reg(0), THREAD_ID_BASE + me - THREAD_HANDLE_BASE if me else self.answers['id'])
        else:   # a thread the game made: ctr_host.h's stand-in numbers them
            tid = THREAD_ID_BASE + handle - THREAD_HANDLE_BASE
            self.calls.append('tid%x' % tid)
            self.put(self.reg(0), tid)
        self.ret(0)

    def on_thread_create(self):   # (the object for the handle, params, entry, argument, [stack top, priority, processor])
        A = self.A
        self.created += 1
        if self.created > MAX_THREADS:
            raise Fault('more threads than the test gives thread-local blocks')
        entry, argument = self.reg(2), self.u32(self.reg(3))
        top, priority = self.stack(0), self.stack(1)
        self.calls.append('thr%x,%x,%x,%x,%x' % (entry, argument, top, priority, self.stack(2)))
        handle, handle_at = THREAD_HANDLE_BASE + self.created, self.reg(0)
        # Returned (the hooked instruction is skipped once the pc is written), then the kernel may switch. The handle
        # is stored once the caller has the core again, as nn::os's start stores it after the call (0x00104314).
        self.uc.reg_write(A.UC_ARM_REG_PC, self.uc.reg_read(A.UC_ARM_REG_LR))
        self.ret(0)
        made = self.kernel.create(entry, argument, top, kernel_priority(self.code, priority), handle,
                                  TLS + TLS_STEP * self.created, THREAD_EXIT, self.uc.reg_read(A.UC_ARM_REG_CPSR),
                                  self.o.fpscr, then=lambda: self.put(handle_at, handle))
        if made is None:
            self.ret(ctr_kernel.RESULT_PRIORITY_REFUSED)

    def on_thread_exit(self):
        self.kernel.thread_exit()

    def _frame_slot(self, uc, pc, size, user):   # 'gframe': the frame's slots answered
        if self.frame158 is None:
            return
        fw = self.u32(FRAMEWORK)
        self.calls.append('F%x,%x,%x,%x' % (pc, self.o.read(fw + 0x158, 1)[0], self.u32(self.u32(MGR + 0x9C)),
                                            self.u32(self.u32(0x00715160) + 0x14)))
        if pc == 0x00322880:
            self.o.write(fw + 0x158, bytes([self.frame158]))
        uc.reg_write(self.A.UC_ARM_REG_PC, uc.reg_read(self.A.UC_ARM_REG_LR))

    def _not_ported(self, uc, pc, size, user):
        if pc in self.until:   # the test's call ends here (call_until())
            return
        if self.nostop and pc in startup_make.TASK_SLOTS:   # patched to return at once (make_op)
            return
        if self.past_stops:
            return
        raise Fault('notported@%x' % pc)

    def on_task_first(self):   # the frame below the stack pointer is what the first task copies three words of
        sp = self.uc.reg_read(self.A.UC_ARM_REG_SP)
        self.o.write(sp - 0x100, bytes(0x100))

    def on_priority(self):
        self.calls.append('prio')
        self.put(self.reg(0), self.answers['prio'])
        self.ret(0)

    def on_fs_init(self):
        self.calls.append('fsinit')

    def on_rom_size(self):
        self.calls.append('romsize%x,%x,%x' % (self.reg(0), self.reg(1), self.reg(2) & 0xFF))
        self.ret(self.answers['rom'])

    def on_mount(self):
        self.calls.append('mount%x,%x,%x,%x,%x' % (self.reg(0), self.reg(1), self.reg(2), self.reg(3),
                                                   self.stack(0) & 0xFF))
        self.ret(0)

    def on_gfx_memory(self):   # (framework, "GraphicSystem", the top screen's size, the bottom's, 0 on the stack)
        f = lambda a: struct.unpack('<f', self.o.read(a, 4))[0]   # noqa: E731
        self.skipped.append('gfx%x,%x,%g,%g,%g,%g,%x' % (self.reg(0), self.reg(1), f(self.reg(2)), f(self.reg(2) + 4),
                                                         f(self.reg(3)), f(self.reg(3) + 4), self.stack(0)))

    # The GPU service and the register layer, which ours has as the GpuDriver (docs/fixes.md): they answer as a working GPU
    # would and the ones that ours calls once are logged as the CLI's driver logs them.
    def on_alloc_log(self):   # the graphics allocator's allocate (0x001B7C24): its arguments now, its answer on return
        from unicorn import UC_HOOK_CODE
        text = 'a%x,%x,%x,%x' % (self.reg(1), self.reg(2), self.reg(3), self.stack(0))
        back = self.uc.reg_read(self.A.UC_ARM_REG_LR)
        once = []

        def done(uc, pc, size, user):
            self.calls.append('%s=%x' % (text, self.reg(0)))
            uc.hook_del(once[0])
        once.append(self.uc.hook_add(UC_HOOK_CODE, done, None, back, back))

    def on_free_log(self):   # its free (0x001B79E8)
        self.calls.append('f%x,%x,%x,%x' % (self.reg(1), self.reg(2), self.reg(3), self.stack(0)))

    def on_clear(self):   # the memory clear (0x00110490): on the 3DS an address below the data is the code (read-only) or unmapped
        if self.reg(0) < 0x00710000:
            raise Fault('fault@1104a8')

    def on_unported(self):   # the unused memory hooks' own code (0x004995A4, 0x00499590): ours stops there
        raise Fault('unported@%x' % self.uc.reg_read(self.A.UC_ARM_REG_PC))

    def on_gsp_zero(self):
        self.ret(0)

    def on_gsp_one(self):   # the GPU service starts, unless the case says it does not
        self.ret(1 if self.gsp_ok else 0)

    def on_gsp_nop(self):
        pass

    def on_gsp_wait(self):
        """0x003E336C, the wait for the GPU's next interrupt, by the loop it is called from: both screens' refresh counted
        after VBLANK_NS (0x0060188C), or the lists processed, the busy byte cleared, after LISTS_NS (0x006017F0). The
        other threads run meanwhile. The manager's start (0x0060132C) runs before any other thread: no time passes."""
        back = self.uc.reg_read(self.A.UC_ARM_REG_LR)
        if back == VBLANK_WAIT:
            which = self.refreshes.pop(0) if self.refreshes else 3
            if which == 0xF:
                raise Fault('stuck: every game thread waits, for a refresh no screen counts')
            for at in [GPU_STATE + 0x154 + 4 * i for i in (0, 1) if which >> i & 1]:
                self.put(at, (self.u32(at) + 1) % 0x7FFFFFFF)   # as 0x006020AC and 0x006020F0 count
        else:
            if self.busy_waits:
                self.busy_waits -= 1
            else:
                self.o.write(MGR + 0x11, b'\0')
            if back != LISTS_WAIT:
                return
        self.uc.reg_write(self.A.UC_ARM_REG_PC, back)
        self.kernel.wait(VBLANK_NS if back == VBLANK_WAIT else LISTS_NS)

    def on_gsp_lock(self):
        self.calls.append('K')

    def on_gsp_unlock(self):
        self.calls.append('U')

    def on_gsp_send(self):
        self.calls.append('S')

    def on_gsp_black(self):   # 0x00108AA4 (the GSP's SetLcdForceBlack), given 0: the LCDs shown
        self.calls.append('L' if self.reg(1) == 0 else 'L%x' % self.reg(1))

    def on_gsp_picture(self):   # 0x003E34D8: a screen's next picture
        self.calls.append('I%x,%x,%x,%x,%x,%x,%x' % (self.reg(0), self.reg(1), self.reg(2), self.reg(3), self.stack(0),
                                                     self.stack(1), self.stack(2)))

    def on_home(self):
        self.ret(self.console[0])

    def on_forget_home(self):
        self.calls.append('home-')

    def on_power(self):
        self.ret(self.console[1])

    def on_sleep_asked(self):   # the second answer from the second time on
        self.ret(self.console[2])
        self.console[2] = self.console[3]

    def on_answer_sleep(self):
        self.calls.append('sleep%x' % self.reg(0))

    def on_gsp_flush_cache(self):   # 0x003E35DC (the GSP's FlushDataCache): the address and size
        self.calls.append('Q%x,%x' % (self.reg(0), self.reg(1)))

    def on_using(self):
        self.ret(USING_BEFORE_DEVICE + self.u32(DEVICE_PTR + 4))

    def on_control_memory(self):   # (out, address, address2, size, operation, permissions): the linear block's start
        if self.stack(0) == 0x10003:
            self.put(self.reg(0), DEVICE)
        self.ret(0)

    def on_panic(self):
        raise Fault('panic 0x%x' % self.reg(0))

    def on_halt(self):   # 0x0010C1B8 ends in svc 0x3C (Break): the original stops here, named by the call
        if self.past_stops:   # on past it, as past every call to the system: the services' answers are stand-ins
            return
        raise Fault('fault@%x' % (self.uc.reg_read(self.A.UC_ARM_REG_LR) - 4))

    def on_interrupt(self, uc, number, user):
        pc = uc.reg_read(self.A.UC_ARM_REG_PC)
        if self.u32(pc - 4) & 0xFFFFFF == 0x28:   # GetSystemTick inline (0x0019B020): the hooked 0x0010DA24's counter
            self.tick += TICK_STEP
            self.calls.append('tick%x' % self.tick)
            uc.reg_write(self.A.UC_ARM_REG_R0, self.tick & 0xFFFFFFFF)
            uc.reg_write(self.A.UC_ARM_REG_R1, self.tick >> 32)
            return
        try:
            if self.kernel.svc(self.u32(pc - 4) & 0xFFFFFF):
                return
        except ctr_kernel.Stuck as e:
            raise Fault('stuck: %s' % e) from e
        if self.past_stops:   # a service or kernel call the tests do not model: done, with zeros
            self.ret(0)
            uc.reg_write(self.A.UC_ARM_REG_R1, 0)
            return
        self.calls.append('svc@%x' % pc)
        uc.emu_stop()

    # --- memory ---
    def u32(self, a):
        return self.o.read_u32(a)

    def u8(self, a):
        return self.o.read(a, 1)[0]

    def u64(self, a):
        return struct.unpack('<Q', self.o.read(a, 8))[0]

    def put(self, a, v):
        self.o.write(a, struct.pack('<I', v & 0xFFFFFFFF))

    def cstr(self, a):
        out = b''
        while len(out) < 256:
            c = self.o.read(a + len(out), 1)
            if c == b'\0':
                break
            out += c
        return out.decode('latin-1')

    def fresh(self, answers):
        """The memory as the 3DS loads the game, with the static initializers main relies on run."""
        o = self.o
        o.write(arm_original.DATA, self.saved)
        o.write(DEVICE, self.zeros)   # all of it: the resource root's heap puts the tests' heaps past 26 MB
        o.write(ROOT_MEMORY, bytes(ROOT_MEMORY_SIZE))
        o.write(SHARED_PAGE, bytes(0x1000))
        self.put(SHARED_PAGE + 0x40, 0x04000000)
        o.write(SLIDER_PAGE, bytes(0x1000))
        o.write(TLS, bytes(TLS_STEP * (MAX_THREADS + 1)))
        o.write(NAME, struct.pack('<II', 0x006F5988, NAME_CHARS))
        o.write(NAME_CHARS, b'TestHeap\0')
        self.uc.reg_write(self.A.UC_ARM_REG_C13_C0_3, TLS)
        # 0x005AEBDC: the heap manager's globals; 0x005CB7A0: sead's string constants and two words beside them.
        o.write(HEAP_MGR_PTR, struct.pack('<8I', 0, 0, 0x006F75FC, 0, 0xFFFFFFFF, 0xFFFFFFFF, 0, 0))
        o.write(ROOTS, struct.pack('<7I', 0, 4, ROOTS + 0xC, 0, 0, 0, 0))
        o.write(INDEPENDENT, struct.pack('<7I', 0, 4, INDEPENDENT + 0xC, 0, 0, 0, 0))
        o.write(0x00715368, struct.pack('<4I', 0xFFFFFFFF, 0xFFFFFFFF, 0, 0))
        o.write(0x00725974, struct.pack('<4I', 0x006F5988, 0x005CB814, 0x006F599C, 0x006A8B52))
        o.write(IDENTITY, struct.pack('<12f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0))
        # 0x005A86AC to 0x005A86D0: sead's 3x3 identity
        o.write(IDENTITY33, struct.pack('<9f', 1, 0, 0, 0, 1, 0, 0, 0, 1))
        # 0x005A8780: sead's 4x4 identity; 0x005A8D70 to 0x005A8DC4: its vectors ex, ey, ez, ones (0x007A9254)
        # and zero
        o.write(IDENTITY44, struct.pack('<16f', 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1))
        o.write(VECTORS3, struct.pack('<15f', 1, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0))
        # 0x007166E0: sead's host byte order, little (1), as the C library's start-up sets it (the tests do not run that).
        o.write(HOST_ENDIAN, b'\x01')
        self.sound.abandon()
        self.gfx.abandon()
        self.render.reset()
        self.effect.reset()
        self.resload.reset()
        self.neighbor.reset()
        self.archive.reset()
        self.prim.reset()
        self.rom.reset()
        self.scene.reset()
        self.prep.reset()
        self.scmd.reset()
        self.aprep.reset()
        self.iprep.reset()
        self.boot.reset()
        self.gsp_ok = True
        self.console, self.refreshes, self.busy_waits = [0, 0, 0, 0], [], 0   # startup_frame_end.py's 'feask' and 'fewaits'
        self.sizes = [400.0, 240.0, 320.0, 240.0]
        self._end_run_watch()
        self.kernel = ctr_kernel.Kernel(self.uc, TLS)
        # The heap tree's lock, as the static initializer before main makes it (0x005AEC6C calls its constructor)
        self.call(0x0010B830, [HEAP_TREE_LOCK])
        # The system tick's rate and the words beside it (0x005B95F4): the framework's wait sleeps 10 ms of it
        self.call(0x005B95F4, [])
        # The scene environments' keys (0x005C4138: sead::SafeStrings from 0x0070BC78 on) and the post-effect filter's
        # color with the words beside it (0x005AB0E0): stores only
        self.call(0x005C4138, [])
        self.call(0x005AB0E0, [])
        # The lights' sixteen effect names (0x005C3F70: sead::SafeStrings at 0x0070BA58) and the words before them; it
        # ends by registering their destructor (0x005902C0), as 0x005C4138 does
        self.call(0x005C3F70, [])
        # The layout archives' names (0x005A123C: sead::SafeStrings at 0x0074F5C0) and the four words after the layout
        # singleton's (0x0070B8A0); it ends by registering their destructor (0x005902C0)
        self.call(0x005A123C, [])
        # The start-up D holder's statics (0x005CDB6C: 0x0070BBE0 to 0x0070BBF7, the screen's 240 by 400): stores only
        self.call(0x005CDB6C, [])
        # The attribute buffers' base (0x005A3960: 0x007149BC from VRAM bank A's start, the VRAM flag still 0)
        self.call(0x005A3960, [])
        # The statics TaskRender's prepare reads from start-up C on (startup_render.prepare_statics)
        import startup_render
        startup_render.prepare_statics(self)
        self.answers = answers
        self.calls, self.skipped, self.tick = [], [], 0
        self.created, self.bl = 0, ''

    # --- running ---
    def run_main(self):
        A, uc = self.A, self.uc
        for i in range(13):
            uc.reg_write(A.UC_ARM_REG_R0 + i, 0)
        uc.reg_write(A.UC_ARM_REG_SP, arm_original.STACK_TOP - 0x100)
        uc.reg_write(A.UC_ARM_REG_LR, arm_original.RETURN)
        uc.reg_write(A.UC_ARM_REG_FPSCR, self.o.fpscr)
        try:
            uc.emu_start(MAIN, STOP, count=5_000_000)
        except Exception as e:   # noqa: BLE001
            raise Fault('fault@%x' % uc.reg_read(A.UC_ARM_REG_PC)) from e
        pc = uc.reg_read(A.UC_ARM_REG_PC)
        if pc != STOP:
            raise Fault('stopped@%x' % pc)

    def call_until(self, addr, stop, ints):
        """A call of `addr` that ends on reaching `stop` (the pc goes to the return sentinel there, the frames left
        as they are): whether it got there, and r0."""
        from unicorn import UC_HOOK_CODE
        reached = []

        def at_stop(uc, pc, size, user):
            reached.append(pc)
            uc.reg_write(self.A.UC_ARM_REG_PC, arm_original.RETURN)

        h = self.uc.hook_add(UC_HOOK_CODE, at_stop, None, stop, stop)
        self.until.add(stop)
        try:
            r0 = self.call(addr, ints)
        finally:
            self.until.discard(stop)
            self.uc.hook_del(h)
        return bool(reached), r0

    def call(self, addr, ints, floats=(), budget=2_000_000):
        if self.kernel.current is not self.kernel.main:
            raise Fault('a call made while the main thread does not hold the core')
        try:
            return self.o.call(addr, ints, floats, max_instructions=budget)[0]
        except RuntimeError as e:
            pc = self.uc.reg_read(self.A.UC_ARM_REG_PC)
            if 'did not return' in str(e):   # the budget used up: the test's limit, not the original faulting
                raise Fault('instruction budget (%d) used up at pc %x' % (budget, pc)) from e
            raise Fault('fault@%x' % pc) from e

    def run_call(self, fw):
        """What main hands the run at its call: the framework, the first root heap, the two arguments on its stack."""
        A, u = self.A, self.u32
        sp = self.uc.reg_read(A.UC_ARM_REG_SP)
        r = [self.reg(i) for i in range(4)]
        arg, arg2 = sp + 0x60, sp + 0x10
        out = '%x,%x,%s,%s' % (fw if r[0] == fw else 1, r[1], 'a' if r[2] == arg else '%x' % r[2],
                               'b' if r[3] == arg2 else '%x' % r[3])
        words = ['%x' % self.u8(arg), '%x' % u(arg + 4)]
        for e in range(4):
            at = arg + 8 + 0x14 * e
            words += ['%x' % u(at + 4 * i) for i in range(4)] + ['%x' % self.u8(at + 0x10 + i) for i in range(3)]
        words += ['%x' % u(arg + 0x58 + 4 * i) for i in range(7)]
        words += ['%x' % u(arg + 0x74), '%x' % self.u8(arg + 0x78), '%x' % u(arg + 0x7C), '%x' % u(arg2),
                  '%x' % u(arg2 + 4)]
        return out + ':' + ','.join(words)

    def roots(self):
        return [self.u32(self.u32(ROOTS + 8) + 4 * i) for i in range(min(self.u32(ROOTS), 4))]

    def heap_list(self, h, out):
        out.append(h)
        head, node = h + 0x28, self.u32(h + 0x2C)
        while node != head and len(out) < 100:
            self.heap_list(node - 0x38, out)
            node = self.u32(node + 4)
        return out

    def used(self):
        out = {}
        for r in self.roots():
            for h in self.heap_list(r, []):
                out[h] = set(block_compare.used_blocks(self.u32, h))
        return out

    def do_run(self):
        """The framework's run, from its call at main's end to the call of its slot +0x2C: the original's blocks it
        allocated and the bytes it wrote there are what tasks_image.cpp's writers are compared with."""
        fw = self.u32(FRAMEWORK)
        before = self.used()
        watch = block_compare.BlockWatch(self.uc, [(DEVICE, DEVICE_SIZE), (ROOT_MEMORY, ROOT_MEMORY_SIZE)])
        watch.start()
        try:
            self.uc.emu_start(STOP, RUN_END, count=20_000_000)
        except Fault:
            watch.stop()
            raise
        except Exception as e:   # noqa: BLE001
            watch.stop()
            raise Fault('fault@%x' % self.uc.reg_read(self.A.UC_ARM_REG_PC)) from e
        pc = self.uc.reg_read(self.A.UC_ARM_REG_PC)
        if pc != RUN_END:
            watch.stop()
            raise Fault('stopped@%x' % pc)
        after = self.used()
        new = set()
        for h, blocks in after.items():
            new |= blocks - before.get(h, set())
        for h in after:
            if h not in before:   # a heap the run made: its object is in the block of its parent holding it
                new = {b for b in new if not b[0] <= h < b[0] + b[1]}
        tm = self.u32(fw + 0x1C)
        pool = self.u32(tm + 0x8C)
        buffer = self.u32(pool + 0x10)
        for base, off in ((tm, 0x98), (buffer, 4)):   # the copies of main's stack
            for r in ARG_RESIDUE:
                watch.written.discard(base + off + r)
        watch.written.difference_update(range(tm + 0x124, tm + 0x128))
        pieces = sorted(new) + [(fw + 0x1C, 12), (self.u32(THREAD_MGR) + 0x14, 12)]
        # The watch goes on: each later operation's line is the run's blocks as they are then.
        self.run_watch, self.run_pieces = watch, pieces
        self.bl = self.run_line()
        return '-', self.roots(), True

    def slider(self, bits, off):
        self.put(SLIDER_PAGE + 0x80, bits)
        self.o.write(SLIDER_PAGE + 0x84, bytes([off]))

    def eyes(self):
        """The slider as 0x00564688 reads it, its bits: given +0x48 of 2 over a width of 1, it returns the slider itself."""
        at, width = arm_original.STACK_TOP - 0x600, self.o.read(EYES_WIDTH, 4)
        self.o.write(at + 0x48, struct.pack('<f', 2))
        self.o.write(EYES_WIDTH, struct.pack('<f', 1))
        self.call(EYES, [at])
        self.o.write(EYES_WIDTH, width)
        self.o.write(at + 0x48, bytes(4))
        return self.uc.reg_read(self.A.UC_ARM_REG_S0)

    def root(self):
        return self.u32(self.u32(ROOTS + 8)) if self.u32(ROOTS) else 0

    def run_line(self):
        """The run's blocks as they are now. A started thread's stack is left out: the frames it leaves there are the
        3DS's (ours runs on a host stack)."""
        tm = self.u32(self.u32(FRAMEWORK) + 0x1C)
        t = self.u32(tm + 0x24)
        if t and self.u32(t + 0x80):
            self.run_watch.written.difference_update(range(self.u32(t + 0x80), self.u32(t + 0x80) + self.u32(t + 0x54)))
        return block_compare.blocks_line(self.o, self.run_watch, self.run_pieces)

    def make_op(self, kind, rest):
        """After the run: tasks made and killed through the task manager (startup_make.py)."""
        if not self.run_watch:
            raise Fault('a make operation before the run')
        if not self.make:
            self.make = startup_make.Make(self)
            self.nostop = True
            for a in startup_make.TASK_SLOTS:   # Task's own slots return at once: ours do too in the test's task class
                self.patched.setdefault(a, self.o.read(a, 4))
                self.o.write(a, struct.pack('<I', BX_LR))
            self.uc.ctl_flush_tb()
        self.make.stubs()
        tm = self.u32(self.u32(FRAMEWORK) + 0x1C)
        tasks = [self.u32(tm + 0x28)] + self.extra_tasks
        got = self.make.op(kind, rest, tm, tasks)
        answer, gone = got if isinstance(got, tuple) else (got, [])
        for t in gone:   # their heaps destroyed, the tasks with them
            block = self.extra_tasks[t - 1]
            self.run_pieces.remove((block, 0x1EC))
            self.extra_tasks[t - 1] = 0
        if self.make.added:
            self.extra_tasks.append(self.make.added)
            self.run_pieces.append((self.make.added, 0x1EC))
        elif kind in ('tcreate', 'tmake') and self.make.got:
            self.extra_tasks.append(0)   # a task made that the test does not compare (its number is kept)
        if kind in ('tcreate', 'tmake') and self.make.got:
            self.make.parent[len(self.extra_tasks)] = int(startup_make.Make.pairs(self.make, rest).get('par', '0'), 16)
        self.bl = self.run_line()
        return answer, self.roots(), False

    def thread_op(self, kind, args):
        """After the run: the Prepare Thread and the first task driven, and the run's blocks as they are then."""
        if not self.run_watch:
            raise Fault('a thread operation before the run')
        tm = self.u32(self.u32(FRAMEWORK) + 0x1C)
        t = self.u32(tm + 0x24)
        tasks = [self.u32(tm + 0x28)] + self.extra_tasks
        request = self.u32(self.u32(tm + 0x8C) + 4) - 0x94   # the first request of the pool's list
        answer = '-'
        if kind == 'send':     # slot +0x0C: message, block type
            answer = '%x' % self.call(0x0048C0EC, [t, args[0], args[1]])
        elif kind == 'quit':   # slot +0x18: at the front or not
            self.call(0x0049BC70, [t, args[0]])
        elif kind == 'wait':   # slot +0x1C
            self.call(0x0049BE50, [t])
        elif kind == 'qw':     # slot +0x24
            self.call(0x0049BC44, [t, args[0]])
        elif kind == 'qw20':   # slot +0x20
            self.call(0x0049BC38, [t, args[0]])
        elif kind == 'state':  # 0x0049DA04 on task k (0 the first task, then those 'task' made)
            answer = '%x' % self.call(0x0049DA04, [tm, tasks[args[1] if len(args) > 1 else 0], args[0]])
        elif kind == 'tbyte':  # a byte of task k set
            self.o.write(tasks[args[2] if len(args) > 2 else 0] + args[0], bytes([args[1]]))
        elif kind == 'treq':   # the first request's task set to task k, as 0x0049CEC8 sets a request's
            self.put(request, tasks[args[0] if args else 0])
        elif kind == 'tpool':  # the count of the pool's list of requests set
            self.put(self.u32(tm + 0x8C) + 8, args[0])
        elif kind == 'sleep':    # the main thread sleeps n nanoseconds (0x00106394, svc 0x0A; 0 a yield)
            self.call(0x00106394, [args[0] & 0xFFFFFFFF, args[0] >> 32])
        elif kind == 'lsleep':   # the same with room for a long run on the other threads (the root task's prepare
            # unpacks the boot archives: some 13 instructions a byte)
            self.call(0x00106394, [args[0] & 0xFFFFFFFF, args[0] >> 32], budget=LONG_RUN)
        elif kind == 'lock':     # the manager's lock taken by the main thread, and kept
            self.call(0x0010C0B8, [tm + 4])
        elif kind == 'unlock':
            self.call(0x0010EEE0, [tm + 4])
        elif kind == 'tryjam':   # the thread's queue (+0x20): a message at the front, not waiting
            answer = '%x' % self.call(0x00676478, [t + 0x20, args[0]])
        elif kind == 'trydq':    # the thread's queue: a message taken, not waiting
            got = self.call(0x0067629C, [t + 0x20, TASK_ARG + 0x40])
            answer = '%x' % self.u32(TASK_ARG + 0x40) if got else '-'
        elif kind == 'ins':    # 0x0049D0D8: task k into the manager's list l
            self.call(0x0049D0D8, [tm, tm + 0x2C + 0xC * args[0], tasks[args[1]]])
        elif kind == 'task':   # another NullFaderTask (0x0048E8DC) in the manager's heap, its priority (+0x61) p
            heap = self.u32(tm + 0x74 + 4 * self.u32(tm + 0x88))
            self.o.write(TASK_ARG, struct.pack('<6I', heap, 0, 0, 0, 0, 0))
            self.o.write(TASK_ARG + 0x20, struct.pack('<3I', TASK_ARG, tm, 0))
            block = self.call(0x0010CF28, [0x1EC, heap, 4])
            if not block:
                raise Fault('no room for another task')
            self.call(0x0048E8DC, [block, TASK_ARG + 0x20])
            self.o.write(block + 0x61, bytes([args[0]]))
            self.extra_tasks.append(block)
            self.run_pieces.append((block, 0x1EC))
            answer = '%x' % block
        elif kind == 'bcalc':    # the task manager's beforeCalc (0x0049D1E8); a task it makes is numbered and compared
            pending = struct.unpack('<i', self.o.read(self.u32(tm + 0x8C) + 8, 4))[0] > 0 and not self.u32(request)
            root = pending and self.u32(request + 8) == TASK_ROOT   # the root task (0x110 bytes) or the test's maker's
            self.o.write(arm_original.STACK_TOP - 0x600, bytes(0x500))   # see FRAME below
            self.call(0x0049D1E8, [tm])
            if pending and self.u32(request):
                self.extra_tasks.append(self.u32(request))
                self.run_pieces.append((self.u32(request), 0x110 if root else 0x1EC))
        elif kind == 'acalc':    # its afterCalc (0x0049D8E0); the tasks it killed leave the compared blocks
            self.call(0x0049D8E0, [tm])
            for i, task in enumerate(self.extra_tasks):
                if task and self.o.read(task + 0x60, 1)[0] == 7:
                    self.run_pieces.remove((task, 0x1EC))
                    self.extra_tasks[i] = 0
                    if self.u32(tm + 0x94) == task:   # the manager keeps the dead task's address: ours has no 3DS name for it
                        self.run_watch.written.difference_update(range(tm + 0x94, tm + 0x98))
        elif kind == 'cand':     # 0x0049D060 on task k
            answer = '%x' % self.call(0x0049D060, [tm, tasks[args[0]]])
        elif kind == 'wait1':    # the framework's slot +0x58 (0x0048E7E4): the wait for the first task
            self.o.write(arm_original.STACK_TOP - 0x600, bytes(0x500))   # see FRAME below
            pending = struct.unpack('<i', self.o.read(self.u32(tm + 0x8C) + 8, 4))[0] > 0 and not self.u32(request)
            self.call(0x0048E7E4, [self.u32(FRAMEWORK)])
            # the first task, numbered and compared: given back to the manager's +0x94, or still the request's
            first = self.u32(tm + 0x94) or (self.u32(request) if pending else 0)
            if first and first not in self.extra_tasks:
                self.extra_tasks.append(first)
                self.run_pieces.append((first, 0x1EC))
        elif kind == 'cflag':    # the pause flag (+0x44) of the calc tree's node n (RootCalc, SysCalc, AppCalc)
            self.put(self.u32(self.u32(FRAMEWORK) + 0x20) + 0x20 + 0x50 * args[0] + 0x44, args[1])
        elif kind == 'cnest':    # AppCalc, then TopSysDraw, moved under SysCalc (0x00490A18)
            trees = self.u32(self.u32(FRAMEWORK) + 0x20)
            self.call(0x00490A18, [trees + 0x70, trees + 0xC0])
            self.call(0x00490A18, [trees + 0x70, trees + 0x160])
        elif kind == 'glist':    # the GPU manager's list started (0x00601390) with no current block
            kept = self.u32(MGR + 0x9C)
            self.put(MGR + 0x9C, 0)
            self.put(MGR + 0xA0, 0)
            self.o.write(MGR + 0x12, b'\0')
            self.call(0x00601390, [])
            self.put(MGR + 0x9C, kept)
            answer = '%d,%x,%x' % (self.u32(MGR + 0xA0) != 0, self.o.read(MGR + 0x11, 1)[0], self.o.read(MGR + 0x12, 1)[0])
        elif kind == 'gframe':   # one whole frame (0x00322460), its three slots answered: the framework's
            # +0x28, +0x14C, what slot +0x7C leaves at +0x158, +0x124; the frame's block's next record to send, records
            # and mode (the first F: left as they are); the GPU manager busy; the graphics library running
            fw, v = self.u32(FRAMEWORK), args + [0] * (9 - len(args))
            self.o.write(fw + 0x28, bytes([v[0]]))
            self.put(fw + 0x14C, v[1])
            self.put(fw + 0x124, v[3])
            if v[4] != 0xF:
                self.call(0x005FF418, [self.u32(fw + 0x128 + 4 * self.u32(fw + 0x148))])
                block = self.u32(MGR + 0x9C)
                for at, w in ((0x28, v[4]), (0x20, v[5]), (0x2C, v[6])):
                    self.put(block + at, w)
            self.o.write(MGR + 0x11, bytes([v[7], 0]))
            self.put(MGR + 0xA0, 0)
            self.o.write(GX_STATE, bytes([v[8]]))
            self.o.write(arm_original.STACK_TOP - 0x600, bytes(0x500))   # see FRAME below
            self.frame158 = v[2]
            try:
                self.call(0x00322460, [fw])
            finally:
                self.frame158 = None
            of = lambda at: self.u32(self.u32(at)) if self.u32(at) else 0
            b = lambda at: self.o.read(at, 1)[0]
            answer = '%x,%x,%x,%x,%x,%x,%x,%x,%x' % (b(fw + 0x28), self.u32(fw + 0x124), self.u32(fw + 0x148),
                                                     self.u32(fw + 0x14C), b(fw + 0x158), of(MGR + 0x9C), of(MGR + 0xA0),
                                                     b(MGR + 0x11), b(MGR + 0x12))
        elif kind == 'door':     # its slot +0x2C (0x00496678): the wait, then the loop, to the game's frame
            # FRAME: a task beforeCalc makes copies words 2 and 3 of its heaps from 0x0049D1EC's frame, never written
            # there (docs/fixes.md, 0x0049D4A8): the stack is zeroed first, as ours are zero.
            self.o.write(arm_original.STACK_TOP - 0x600, bytes(0x500))
            self.call(0x00496678, [self.u32(FRAMEWORK)], budget=LONG_RUN)   # the root task's prepare runs in it
        elif kind == 'dcb':      # the framework's callback (0x0010D3D0) given a flag: the display state's lock
            self.call(0x0010D3D0, [args[0]])
            ds = self.u32(0x00715160)   # the lock's count, and whether it has an owner
            answer = '%x,%d' % (self.u32(ds + 0x14), self.u32(ds + 0x10) != 0)
        elif kind == 'mpause':   # the method tree manager's slot +0x18 (0x004953F8)
            self.call(0x004953F8, [self.u32(self.u32(FRAMEWORK) + 0x20), args[0]])
        elif kind == 'tns':      # 0x0049BCF4 on a span of ticks (lo, hi): the nanoseconds it hands nn::os's sleep
            got = []
            def at_sleep(uc, pc, size, user):
                got.append(self.reg(0) | self.reg(1) << 32)   # then straight back to the caller
                self.uc.reg_write(self.A.UC_ARM_REG_PC, self.uc.reg_read(self.A.UC_ARM_REG_LR))
            from unicorn import UC_HOOK_CODE
            h = self.uc.hook_add(UC_HOOK_CODE, at_sleep, None, 0x00104338, 0x00104338)
            try:
                self.call(0x0049BCF4, [args[0], args[1]])
            finally:
                self.uc.hook_del(h)
            answer = '%x' % got[0] if got else '-'
        elif kind == 'nsleep':   # nn::os's sleep (0x00104338) of n nanoseconds (lo, hi)
            self.call(0x00104338, [args[0], args[1] if len(args) > 1 else 0])
        elif kind == 'vset':     # the GPU state's two vblank counts (+0x154, +0x158)
            self.put(GPU_STATE + 0x154, args[0])
            self.put(GPU_STATE + 0x158, args[1])
        elif kind == 'sl3d':     # the 3D slider's page set (the float's bits, the byte), then the slider the cameras use
            self.slider(*args[:2])
            answer = '%x' % self.eyes()
        elif kind == 'vbl':      # a screen's vblank counted (0x006020AC, 0x006020F0)
            self.call(0x006020F0 if args[0] else 0x006020AC, [])
            answer = '%x,%x' % (self.u32(GPU_STATE + 0x154), self.u32(GPU_STATE + 0x158))
        elif kind == 'vq':       # the count asked for (0x005FF6E4)
            answer = '%x' % self.call(0x005FF6E4, [args[0]])
        elif kind == 'nflag':    # the pause flag of the task manager's method tree node (+0x130, its +0x44)
            self.put(tm + 0x174, args[0])
        elif kind == 'fbyte':    # a byte of the framework set
            self.o.write(self.u32(FRAMEWORK) + args[0], bytes([args[1]]))
        elif kind == 'rfac':     # the first request's factory: the test's NullFader maker (startup_make.py)
            if not self.make:
                self.make = startup_make.Make(self)
                self.nostop = True
                for a in startup_make.TASK_SLOTS:
                    self.patched.setdefault(a, self.o.read(a, 4))
                    self.o.write(a, struct.pack('<I', BX_LR))
                self.uc.ctl_flush_tb()
                self.make.stubs()
            self.put(request + 8, self.make.maker)
        elif kind == 'tentry':   # the first request's heap entry i asks for an adjustment, after a block of n bytes
            entry = request + 4 + 8 + 0x14 * args[0]
            self.o.write(entry + 0x10, b'\x01')
            self.put(entry + 0xC, args[1])
        self.bl = self.run_line()
        return answer, self.roots(), False

    def _end_run_watch(self):
        if self.run_watch:
            self.run_watch.stop()
        self.run_watch, self.run_pieces, self.extra_tasks, self.make = None, [], [], None

    def op(self, op):
        """One operation: its answer and the heaps whose trees the state lists (and whether the framework goes in)."""
        if op.startswith('rzq '):   # another op, its blocks not compared (startup_first.py)
            got = self.op(op[4:])
            self.bl = ''
            return got
        kind, _, rest = op.partition(' ')
        n = int(rest, 16) if rest and (kind in 'RFMTnxvqledD' or kind == 'mdet' or kind == 'sound' and rest != 'again') else 0
        if kind == 'main':
            try:
                self.run_main()
            except Fault:
                self.sound.abandon()
                raise
            fw = self.u32(FRAMEWORK)
            heaps = [self.u32(self.u32(ROOTS + 8) + 4 * i) for i in range(min(self.u32(ROOTS), 4))]
            return self.run_call(fw), heaps, True
        if kind == 'sound' and rest == 'again':
            got = self.call(SOUND, [0])
            self.sound.abandon()   # it returns the instance at once: nothing made or written to compare
            return '%x' % got, [], False
        if kind == 'sound':
            heap = self.call(0x0010B954, [n, NAME, self.root(), 1, 0])
            answer = '%x' % (self.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = self.u32(HEAP_MGR_PTR)
                prev = self.call(0x0010983C, [mgr, heap])
                self.o.write(SOUND_PTR, bytes(8))
                try:
                    got = self.call(SOUND, [0])
                except Fault:
                    self.sound.abandon()
                    raise
                self.sound.finish()
                answer += ',%x' % got
                self.call(0x0010983C, [mgr, prev])
            return answer, [self.root()], False
        if kind[0] == 'k' and kind != 'kind':   # the tasks the root task's factories make (startup_scene.py)
            return self.scene.op(kind, rest)
        if kind in ('popen', 'pprep', 'pvol', 'pbusy', 'pparam', 'pfx', 'pattach', 'prelease', 'pappend',
                    'phand', 'pfree', 'pput', 'pset', 'pnod', 'pcalc'):   # startup_soundprep.py
            return self.prep.op(kind, rest)
        if kind in startup_render.OPS:   # startup_render.py
            return self.render.op(kind, rest)
        if kind in startup_effect.OPS:   # startup_effect.py
            return self.effect.op(kind, rest)
        if kind in startup_resload.OPS:   # startup_resload.py
            return self.resload.op(kind, rest)
        if kind in startup_neighbor.OPS:   # startup_neighbor.py
            return self.neighbor.op(kind, rest)
        if kind in startup_enemy_death.OPS:   # startup_enemy_death.py
            return self.enemy_death.op(kind, rest)
        if kind in startup_byaml.OPS:   # startup_byaml.py
            return self.byaml.op(kind, rest)
        if kind in course_read.OPS:   # course_read.py
            return self.course.op(kind, rest)
        if kind in stage_read.OPS:   # stage_read.py
            return self.stage.op(kind, rest)
        if kind in kind_ready.OPS:   # kind_ready.py
            return self.kinds.op(kind, rest)
        if kind in camera_read.OPS:   # camera_read.py
            return self.cameras.op(kind, rest)
        if kind in follow_read.OPS:   # follow_read.py
            return self.follow.op(kind, rest)
        if kind in play_camera_read.OPS:   # play_camera_read.py
            return self.play_camera.op(kind, rest)
        if kind in camera_tour.OPS:   # camera_tour.py
            return self.camera_tour.op(kind, rest)
        if kind in way_in.OPS:   # way_in.py
            return self.way_in.op(kind, rest)
        if kind in lead_read.OPS:   # lead_read.py
            return self.lead.op(kind, rest)
        if kind in place_request.OPS:   # place_request.py
            return self.place_request.op(kind, rest)
        if kind in link_events.OPS:   # link_events.py
            return self.link_events.op(kind, rest)
        if kind in way_in_over.OPS:   # way_in_over.py
            return self.way_in_over.op(kind, rest)
        if kind in next_room.OPS:   # next_room.py
            return self.next_room.op(kind, rest)
        if kind in actor_make.OPS:   # actor_make.py
            return self.actors.op(kind, rest)
        if kind in life_run.OPS:   # life_run.py
            return self.life.op(kind, rest)
        if kind in read_ahead.OPS:   # read_ahead.py
            return self.ahead.op(kind, rest)
        if kind in sound_play_read.OPS:   # sound_play_read.py
            return self.sound_play.op(kind, rest)
        if kind in links_read.OPS:   # links_read.py
            return self.links.op(kind, rest)
        if kind in hit_run.OPS:   # hit_run.py
            return self.hit.op(kind, rest)
        if kind in world_read.OPS:   # world_read.py
            return self.world.op(kind, rest)
        if kind in world_kind_read.OPS:   # world_kind_read.py
            return self.world_kind.op(kind, rest)
        if kind in stage_made.OPS:   # stage_made.py
            return self.stage_made.op(kind, rest)
        if kind in world_stage_read.OPS:   # world_stage_read.py
            return self.world_stage.op(kind, rest)
        if kind in link_made_read.OPS:   # link_made_read.py
            return self.link_made.op(kind, rest)
        if kind in enemy_made_read.OPS:   # enemy_made_read.py
            return self.enemy_made.op(kind, rest)
        if kind in enemy_move_read.OPS:   # enemy_move_read.py
            return self.enemy_move.op(kind, rest)
        if kind in enemy_draw_read.OPS:   # enemy_draw_read.py
            return self.enemy_draw.op(kind, rest)
        if kind in enemy_react_read.OPS:   # enemy_react_read.py
            return self.enemy_react.op(kind, rest)
        if kind in link_frame_read.OPS:   # link_frame_read.py
            return self.link_frame.op(kind, rest)
        if kind in follow_step_read.OPS:   # follow_step_read.py
            return self.follow_step.op(kind, rest)
        if kind in link_step_read.OPS:   # link_step_read.py
            return self.link_step.op(kind, rest)
        if kind in link_asks_read.OPS:   # link_asks_read.py
            return self.link_asks.op(kind, rest)
        if kind in link_body_read.OPS:   # link_body_read.py
            return self.link_body.op(kind, rest)
        if kind in link_motion_read.OPS:   # link_motion_read.py
            return self.link_motion.op(kind, rest)
        if kind in link_move_read.OPS:   # link_move_read.py
            return self.link_move.op(kind, rest)
        if kind in link_shown_read.OPS:   # link_shown_read.py
            return self.link_shown.op(kind, rest)
        if kind in link_door_read.OPS:   # link_door_read.py
            return self.link_door.op(kind, rest)
        if kind in link_arrives_read.OPS:   # link_arrives_read.py
            return self.link_arrives.op(kind, rest)
        if kind in link_touch_read.OPS:   # link_touch_read.py
            return self.link_touch.op(kind, rest)
        if kind in link_corner_read.OPS:   # link_corner_read.py
            return self.link_corner.op(kind, rest)
        if kind in link_good_place_read.OPS:   # link_good_place_read.py
            return self.link_good_place.op(kind, rest)
        if kind in sword_hit_read.OPS:   # sword_hit_read.py
            return self.sword_hit.op(kind, rest)
        if kind in link_safe_ground_read.OPS:   # link_safe_ground_read.py
            return self.link_safe_ground.op(kind, rest)
        if kind in collision_read.OPS:   # collision_read.py
            return self.collision.op(kind, rest)
        if kind in link_models_read.OPS:   # link_models_read.py
            return self.link_models.op(kind, rest)
        if kind in startup_archive.OPS:   # startup_archive.py
            return self.archive.op(kind, rest)
        if kind in startup_frame_draw.OPS:   # startup_frame_draw.py
            return self.frame_draw.op(kind, rest)
        if kind in startup_frame_end.OPS:   # startup_frame_end.py
            return self.frame_end.op(kind, rest)
        if kind in startup_scene_steps.OPS:   # startup_scene_steps.py
            return self.scene_steps.op(kind, rest)
        if kind in startup_capture.OPS:   # startup_capture.py
            return self.capture.op(kind, rest)
        if kind in startup_eye_views.OPS:   # startup_eye_views.py
            return self.eye_views.op(kind, rest)
        if kind in startup_shadow.OPS:   # startup_shadow.py
            return self.shadow.op(kind, rest)
        if kind in startup_own_draw.OPS:   # startup_own_draw.py
            return self.own_draw.op(kind, rest)
        if kind in startup_mesh_draw.OPS:   # startup_mesh_draw.py
            return self.mesh_draw.op(kind, rest)
        if kind in startup_mesh_lights.OPS:   # startup_mesh_lights.py
            return self.mesh_lights.op(kind, rest)
        if kind in startup_mesh_uniforms.OPS:   # startup_mesh_uniforms.py
            return self.mesh_uniforms.op(kind, rest)
        if kind in startup_prim.OPS:   # startup_prim.py
            return self.prim.op(kind, rest)
        if kind in startup_soundcmd.OPS:   # startup_soundcmd.py
            return self.scmd.op(kind, rest)
        if kind in ('aopen', 'aset', 'aprep', 'afade', 'aslot', 'adel', 'aheap', 'abus', 'atick'):   # startup_audioprep.py
            return self.aprep.op(kind, rest)
        if kind in ('ihook', 'iprep', 'idel', 'icalc', 'istick', 'ibound', 'itkey', 'irep', 'iclamp', 'iatan', 'ymake', 'ybuf', 'yen', 'yreg',
                    'ydel', 'ysize'):   # startup_inputprep.py
            return self.iprep.op(kind, rest)
        if kind in ('bsing', 'bdel', 'bheap', 'bsave', 'bsagain', 'bsdel', 'brand', 'bcfg', 'bcfgset', 'bcoinset', 'bprep', 'bwake', 'bresume', 'bquit', 'bsend', 'bsleep', 'bask', 'bspend', 'bunpark', 'bbusy', 'bcoin', 'btdel', 'btfree', 'bsv', 'bsopen', 'bsstep', 'bdelfile', 'bcopyfile', 'bsfill', 'bsput', 'bfs', 'bfinfo', 'bfpoke', 'bfcrc', 'bftrunc', 'bfdel', 'bfsum', 'bcec', 'bev', 'binv', 'bfake', 'brec', 'bagain', 'bcur', 'bany0', 'bmake', 'bnomgr', 'bperm0', 'bsplit', 'bfind', 'bunreg', 'blis', 'bjoin', 'bjoined', 'brecf', 'brfind', 'bslot', 'bincl', 'bfind2', 'bdelold'):   # startup_boot.py
            return self.boot.op(kind, rest)
        if kind == 'noalloc':   # the framework's creation argument without the graphics allocator
            self.put(self.u32(FRAMEWORK) + 0x8C, 0)
            return '-', [], False
        if kind == 'gsize':   # the two screens' sizes for the next 'gfx' runs: width and height of each
            self.sizes = [float(int(x)) for x in rest.split()]
            return '-', [], False
        if kind == 'vflag':   # the VRAM flag (0x00715919) set
            self.o.write(GX_STATE + 1, b'\1')
            return '-', [], False
        if kind == 'mdet':   # a made-up tree node taken out (0x0049FB60): its previous sibling there (1), parent (2), next (4)
            at = [LINKS + 0x10 * i for i in range(4)]   # the node, its parent, its next and its previous sibling
            links = [[at[1] if n & 2 else 0, 0, at[2] if n & 4 else 0, at[3] if n & 1 else 0], [0, at[0], 0, 0],
                     [0, 0, 0, at[0]], [0, 0, at[0], 0]]
            self.o.write(LINKS, struct.pack('<16I', *sum(links, [])))
            self.call(0x0049FB60, [LINKS])
            words = struct.unpack('<16I', self.o.read(LINKS, 0x40))
            return ''.join('%d' % at.index(w) if w else '-' for w in words), [], False
        if kind == 'gsp':   # whether the GPU service starts
            self.gsp_ok = int(rest, 16) != 0
            return '-', [], False
        if kind in ('gfx', 'gfxagain'):   # ('gfxagain': the manager still started) a heap of n bytes for "GraphicSystem", and the framework's slot +0x98 run anew
            n = int(rest, 16)
            heap = self.call(0x0010B954, [n, NAME, self.root(), 1, 0])
            answer = '%x' % (self.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr, g, fw = self.u32(HEAP_MGR_PTR), self.u32(GX_ALLOCATOR), self.u32(FRAMEWORK)
                prev = self.call(0x0010983C, [mgr, heap])
                self.put(g + 0x28, heap)
                if kind == 'gfx':
                    self.o.write(MGR + 0x10, b'\0')
                self.o.write(SIZES, struct.pack('<4f', *self.sizes))
                try:
                    self.call(GFX_MEMORY, [fw, heap, SIZES, SIZES + 8])
                except Fault:
                    self.gfx.abandon()
                    raise
                self.gfx.finish()
                self.put(g + 0x28, 0)
                self.call(0x0010983C, [mgr, prev])
            return answer, [self.root()], True
        if kind == 'a2':   # the run's second argument, on main's stack: the Prepare Thread's stack size and priority
            sp = self.uc.reg_read(self.A.UC_ARM_REG_SP)
            a, _, b = rest.partition(' ')
            self.put(sp + 0x10, int(a, 16))
            self.put(sp + 0x14, int(b, 16))
            return '-', [], False
        if kind == 'run':
            return self.do_run()
        if kind in startup_make.OPS:
            return self.make_op(kind, rest)
        if kind in THREAD_OPS:
            return self.thread_op(kind, [int(w, 16) for w in rest.split()])
        if kind == 'd':
            self.call(0x001060C0, [n])
            return '-', [], False
        if kind == 'D':
            self.call(0x00103198, [self.u32(FRAMEWORK), n])
            return '-', [], False
        if kind == 'Z':
            self.put(GX_ALLOCATOR, 0)
            return '-', [], False
        if kind == 'c':
            a, _, b = rest.partition(' ')
            g = self.u32(GX_ALLOCATOR)
            self.put(self.u32(g + 0x18) + 8, int(a, 16))
            self.put(self.u32(g + 0x1C) + 8, int(b, 16))
            return '-', [], False
        if kind in 'xvqle':
            heap = self.call(0x0010B954, [n, NAME, self.root(), 1, 0])
            answer = '%x' % (self.u32(heap + 0x1C) if heap else 0)
            if heap:
                mgr = self.u32(HEAP_MGR_PTR)
                prev = self.call(0x0010983C, [mgr, heap])
                if kind == 'v':
                    self.o.write(GX_STATE + 1, b'\1')
                at, make = {'x': (GX_ALLOCATOR, 0x00101E00), 'v': (GX_ALLOCATOR, 0x00101E00),
                            'q': (RESOURCE_ROOT, 0x00101E6C), 'l': (SINGLETON_B0, 0x00101ED4),
                            'e': (SINGLETON_88, 0x00101FBC)}[kind]
                self.o.write(at, bytes(8))
                answer += ',%x' % self.call(make, [heap])
                self.call(0x0010983C, [mgr, prev])
            return answer, [self.root()], False
        if kind == 'again':
            root = self.root()
            got = [self.call(a, [root]) for a in (0x0010DB24, 0x0010D5C8, 0x0010C894, 0x0010C930, 0x00101E00,
                                                  0x00101E6C, 0x00101ED4, 0x00101FBC)]
            return ','.join('%x' % g for g in got), [], False
        if kind == 'G':
            self.call(0x0048BFF4, [self.u32(RANDOM + 4)])
            return '-', [self.root()], False
        if kind == 'g':
            r = self.u32(RANDOM)
            self.put(RANDOM + 4, 0)
            self.call(0x0048BFF4, [r + 0x10])
            return '-', [self.root()], False
        if kind == 'S':
            size, _, arena = rest.partition(' ')
            self.o.write(DEVICE_PTR, struct.pack('<II', DEVICE, DEVICE_SIZE))
            self.o.write(ARENA_AT, struct.pack('<II', ARENA_START, int(arena, 16) if arena else 0))
            self.o.write(ARG_AT, struct.pack('<II', int(size, 16), ARENA_AT if arena and int(arena, 16) else 0))
            self.call(0x0010B480, [ARG_AT])
            heaps = [self.u32(self.u32(ROOTS + 8) + 4 * i) for i in range(min(self.u32(ROOTS), 4))]
            return '-', heaps, False
        if kind == 'n':
            got = [self.call(a, [n, 0, 4]) for a in (0x0010CF28, 0x0010CEE0)]
            mgr = self.u32(HEAP_MGR_PTR)
            prev = self.call(0x0010983C, [mgr, self.root()])
            got += [self.call(a, [n, 0, 4]) for a in (0x0010CF28, 0x0010CEE0)]
            self.call(0x0010983C, [mgr, prev])
            return ','.join('%x' % g for g in got), [self.root()], False
        if kind == 'N':
            text = b'' if rest == 'empty' else b'a' * 0x40001 if rest == 'huge' else rest.encode()
            self.o.write(TEXT_AT, text + b'\0')
            self.o.write(TEXT_NAME, struct.pack('<II', 0x006F5988, TEXT_AT))
            mgr = self.u32(FILE_DEVICE_MGR)
            self.call(0x0010D638, [mgr, self.u32(mgr + 0x20), TEXT_NAME])
            return '-', [], False
        heap = self.call(0x0010B954, [n, NAME, self.root(), 1, 0])
        answer = '%x' % (self.u32(heap + 0x1C) if heap else 0)
        if heap and kind == 'M':
            self.put(HEAP_MGR_PTR, 0)
        if heap and kind in ('R', 'M'):
            self.o.write(RESOURCE_MGR, bytes(8))
            answer += ',%x' % self.call(0x0010C894, [heap])
        if heap and kind in ('F', 'M'):
            self.o.write(FILE_DEVICE_MGR, bytes(8))
            answer += ',%x' % self.call(0x0010C930, [heap])
        if heap and kind == 'M':
            self.put(HEAP_MGR_PTR, 0x00715218)
        if heap and kind == 'T':
            mgr = self.u32(THREAD_MGR)
            self.call(0x0010E1C8, [mgr, heap])
            answer += ',%x' % self.u32(mgr + 0x20)
        return answer, [self.root()], False

    # --- the state, as startup_cli.cpp prints it ---
    def nodes(self, head, off):
        node, prev, items = self.u32(head + 4), head, []
        while node != head and len(items) < 20000:
            if self.u32(node) != prev:
                items.append('badprev')
            items.append('%x' % ((node - off) & 0xFFFFFFFF))
            prev, node = node, self.u32(node + 4)
        return '/'.join(items)

    def blocks(self, head):
        node, prev, items = self.u32(head + 4), head, []
        while node != head and len(items) < 20000:
            if self.u32(node) != prev:
                items.append('badprev')
            items.append('%x,%x,%x' % (node, self.u32(node + 8), self.u32(node + 0xC)))
            prev, node = node, self.u32(node + 4)
        return '/'.join(items)

    def tree(self, h, out):
        u = self.u32
        if u(h) == startup_render.FRAME_HEAP_VTABLE:   # its two ends: it keeps no list of its blocks
            own = 'Z%x,%x' % (u(h + 0x74), u(h + 0x78))
        elif u(h) == startup_render.UNIT_HEAP_VTABLE:   # its words, and its free units from the first
            unit, units = u(h + 0x84), []
            while unit and len(units) < 20000:
                units.append('%x' % unit)
                unit = u(unit)
            own = 'N%x,%x,%x,%x:%s' % (u(h + 0x74), u(h + 0x78), u(h + 0x7C), u(h + 0x80), '/'.join(units))
        else:
            own = '%x:%x:F%s:U%s' % (u(h + 0x80), u(h + 0x90), self.blocks(h + 0x78), self.blocks(h + 0x88))
        out.append('%s@%x:%x:%x:%s:K%x,%s:D%x,%s:%x:%x:%x' % (
            self.cstr(u(h + 0x14)), h, u(h + 0x1C), u(h + 0x20), own, u(h + 0x30), self.nodes(h + 0x28, 0x38), u(h + 0x48), self.nodes(h + 0x40, 8),
            u(h + 4), u(h + 0x58), u(h + 0x70)))
        node = u(h + 0x2C)
        while node != h + 0x28:
            self.tree(node - 0x38, out)
            node = u(node + 4)

    def array(self, at):
        n = self.u32(at)
        return '%d:%s' % (n, ','.join('%x' % self.u32(self.u32(at + 8) + 4 * i) for i in range(min(n, 8))))

    def threads(self):
        u = self.u32
        m = u(THREAD_MGR)
        if not m:
            return 'T-'
        out = 'T%x,%x,%x,%x,%x,%x' % (m, u(THREAD_MGR + 4), u(m + 8), u(m + 0x1C), u(m + 0x20),
                                      u(TLS + 4 * u(m + 0x24)))
        t = u(m + 0x20)
        if t:
            out += ' M%x,%x,%s,%x,%x,%s' % (t, u(t + 4), self.cstr(u(t + 0x14)), u(t + 0x1C), u(t + 0x40),
                                           ','.join('%x' % (self.u8(t + off) if off == 0x6C else u(t + off))
                                                    for off in range(0x54, 0x8C, 4)))
        return out

    def random(self):
        u = self.u32
        r = u(RANDOM)
        out = 'R%x,%x' % (r, u(RANDOM + 4))
        if r:
            out += ',%x,%x,%x,%x,%x' % (u(r + 0x14), u(r), u(r + 4), u(r + 8), u(r + 0xC))
        return out

    def resources(self):
        u = self.u32
        m = u(RESOURCE_MGR)
        out = 'S%x,%x' % (m, u(RESOURCE_MGR + 4))
        if not m:
            return out
        out += ',%x,%x,%s,%x,%x,%x' % (u(m + 4), u(m + 0x18), self.nodes(m + 0x10, 0x10), u(m + 0x24), u(m + 0x30),
                                       u(m + 0x34))
        node = u(m + 0x14)
        while node != m + 0x10:
            f = node - 0x10
            out += " f%x,%x,'%s',%x" % (f, u(f + 4), self.cstr(u(f + 0x24)), u(f + 0x1C))
            node = u(node + 4)
        return out

    def device(self, d, m50, m54):
        u = self.u32
        return " d%x,%x,'%s',%x,%x,%x,%x" % (d, u(d + 4), self.cstr(u(d + 0x24)), self.u8(d + 0x4C), u(d + 0x1C), m50,
                                            m54)

    def devices(self):
        u = self.u32
        m = u(FILE_DEVICE_MGR)
        out = 'D%x,%x' % (m, u(FILE_DEVICE_MGR + 4))
        if not m:
            return out
        out += ',%x,%x,%s,%x,%x,%x' % (u(m + 4), u(m + 0x18), self.nodes(m + 0x10, 0x10), u(m + 0x1C), u(m + 0x20),
                                       u(m + 0x24))
        d = u(m + 0x20)
        if d:
            c = u(d + 0x50)
            out += self.device(d, c, 0)
            if c:
                out += self.device(c, u(c + 0x50), self.u8(c + 0x54))
        return out

    def screens(self, s):
        u = self.u32
        return ','.join([
            '%x' % u(s), '%x' % self.u8(s + 4), '%x' % self.u8(s + 5), '%x' % u(s + 8), '%x' % u(s + 0xC)]
            + ['%x' % u(s + off) for off in (0x10, 0x14, 0x18, 0x1C)]
            + ['%x' % (s if u(s + 0x20) == s else 1), '%x' % u(s + 0x24), '%x' % self.u8(s + 0x28), '%x' % u(s + 0x2C),
               '%x' % u(s + 0x30), '%x' % u(s + 0x34), '%x' % self.u8(s + 0x38),
               '%x' % (s if u(s + 0x3C) == s else 1), '%x' % u(s + 0x40), '%x' % u(s + 0x44)])

    def framework(self, fw):
        if not fw:
            return 'W-'
        u, b = self.u32, self.u8

        def safe(off):
            return '%x' % (0x006A8AFC if u(fw + off) == 0x006F5988 and u(fw + off + 4) == 0x006A8AFC else 1)
        empty = u(fw + 0x10) == fw + 0x10 and u(fw + 0x14) == fw + 0x10
        head = [b(fw + 4), u(fw + 8), u(fw + 0xC), fw + 0x10 if empty else 1, u(fw + 0x18), u(fw + 0x1C),
                u(fw + 0x20), u(fw + 0x24), b(fw + 0x28)]
        out = 'W%x:%s,%s,%s,%s,%x,%x,%x:' % (fw, ','.join('%x' % v for v in head), safe(0x2C), safe(0x34), safe(0x3C),
                                             u(fw + 0x44), 0x0010D3D0 if u(fw + 0x48) == 0x0010D3D0 else 1,
                                             u(fw + 0x4C))
        out += ','.join('%x' % u(fw + 0x50 + 4 * i) for i in range(20))
        out += ':%x,%x,%x,%x,%x,%x:' % (u(fw + 0xA0), u(fw + 0xA8), u(fw + 0xAC), self.u64(fw + 0xB0),
                                        self.u64(fw + 0xB8), u(fw + 0xC0))
        out += self.screens(fw + 0xD4)
        tail = [u(fw + 0x11C), u(fw + 0x120), u(fw + 0x124), u(fw + 0x148), u(fw + 0x14C), self.u64(fw + 0x150),
                b(fw + 0x158), u(FRAMEWORK), u(fw + 0x168)] + [u(fw + 0x16C + 4 * i) for i in range(6)] + \
               [b(fw + 0x188), b(fw + 0x189), b(fw + 0x18A), b(fw + 0x18B), u(fw + 0x18C), b(fw + 0x190)] + \
               [u(fw + 0x128 + 4 * i) for i in range(8)] + [u(fw + 0x15C + 4 * i) for i in range(3)] + [u(fw + 0x184)]
        return out + ':' + ','.join('%x' % v for v in tail)

    def region(self, r):
        u = self.u32
        return '-' if not r else '%x:%x,%x,%x,%x,%x' % (r, u(r), u(r + 4), u(r + 8), u(r + 0xC), self.u8(r + 0x10))

    def allocator(self):
        u = self.u32
        a = u(GX_ALLOCATOR)
        out = 'A%x,%x' % (a, u(GX_ALLOCATOR + 4))
        if a:
            out += ',%x,%x,%s,%s,%x,%x,%x' % (self.u8(a + 4), u(a + 0xC), self.region(u(a + 0x18)),
                                              self.region(u(a + 0x1C)), u(a + 0x20), u(a + 0x24), u(a + 0x28))
        return out

    def ptr_array(self, at, own):
        u = self.u32
        return '%x,%x,%x' % (u(at), u(at + 4), u(at + 8))

    def resource_root(self):
        u, b = self.u32, self.u8
        r = u(RESOURCE_ROOT)
        out = 'Q%x,%x' % (r, u(RESOURCE_ROOT + 4))
        if not r:
            return out
        out += ',%x' % u(r + 4)
        reading = self.ahead.reading()
        for i in range(10):
            s = r + 0x10 + 0x328 * i
            out += ' s%x,%x,%x,%s' % (u(s), 0 if reading else u(s + 4), u(s + 8), self.ptr_array(s + 0xC, s + 0x18))
        v, d = u(r + 0x1FB0), u(r + 0x1FD0)
        out += ' r%x,%x,%x,%x,%x,%x,%x' % (u(r + 0x1FA0), u(r + 0x1FA4), u(r + 0x1FA8), u(r + 0x1FAC), v,
                                           u(r + 0x1FB4 + 4), d)
        out += ''.join(',%x' % u(r + 0x1FD4 + 4 * i) for i in range(7))
        if v:
            out += ' v%x' % v
            for i in range(7):
                s = v + 0x10 * i
                out += ';%s,%s,%x,%x,%x' % (self.region(u(s)), self.region(u(s + 4)), u(s + 8), b(s + 0xC), b(s + 0xD))
            out += ';%x' % u(v + 0x70)
        else:
            out += ' v-'
        if not d:
            return out + ' a-'
        out += " a%x,%x,'%s',%x,%x,%s,%x" % (d, u(d + 4), self.cstr(u(d + 0x24)), b(d + 0x4C), 1 if u(d + 0x1C) else 0,
                                             self.ptr_array(d + 0x50, 0), u(d + 0x5C))
        for i in range(u(d + 0x50)):
            c = u(u(d + 0x58) + 4 * i)
            out += " c%x,%x,'%s',%x,%x,%x,%x" % (c, u(c + 4), self.cstr(u(c + 0x24)), b(c + 0x4C),
                                                 1 if u(c + 0x1C) else 0, u(c + 0x50), b(c + 0x54)) if c else ' c0'
        return out

    def empty_list(self, at):
        u = self.u32
        return 'e' if u(at) == at and u(at + 4) == at and u(at + 8) == 0 else 'x'

    def singletons(self):
        u = self.u32
        s = u(SINGLETON_B0)
        out = 'L%x,%x' % (s, u(SINGLETON_B0 + 4))
        if s:
            out += ',%x,%s,%x,%s,%x,%x' % (u(s + 4), self.empty_list(s + 0x10), u(s + 0x1C), self.empty_list(s + 0x20),
                                           u(s + 0x2C), u(s + 0x34))
        e = u(SINGLETON_88)
        out += ' E%x,%x' % (e, u(SINGLETON_88 + 4))
        if e:
            out += ',%x,%x,%x,%s' % (u(e + 4), u(e + 0x10), u(e + 0x14), self.ptr_array(e + 0x18, e + 0x24))
            out += ''.join(',%x' % u(e + 0x24 + 4 * i) for i in range(4))
            out += ',%x,%x,%x' % (u(e + 0x34), u(e + 0x38), u(e + 0x3C))
        return out + ',%x' % u(SINGLETON_WORD)

    def display(self):
        return 'X%x,%x,%x,%x,%x,%x' % (self.u32(DISPLAY + 8), self.u32(DISPLAY + 0x164), self.u8(GX_STATE + 1),
                                       self.u32(DISPLAY), self.u32(DISPLAY + 4), self.u32(DISPLAY + 0xC))

    def state(self, heaps, with_framework):
        lines = []
        for h in heaps:
            self.tree(h, lines)
        u = self.u32
        arena = u(ARENA_PTR)
        g = 'G%d,%s,%d,%s,%s,%x,%x' % (1 if u(HEAP_MGR_PTR) else 0,
                                       '%x,%x' % (u(arena), u(arena + 4)) if arena else '-', self.u8(ARENA_FLAG),
                                       self.array(ROOTS), self.array(INDEPENDENT), u(DEVICE_PTR), u(DEVICE_PTR + 4))
        extra = [' BL ' + self.bl] if self.bl else []
        self.bl = ''
        parts = lines + [g, self.threads(), self.random(), self.resources(), self.devices(),
                         self.framework(u(FRAMEWORK) if with_framework else 0), self.allocator(),
                         self.resource_root(), self.singletons(), self.display(), 'Y' + self.gpu.state(False),
                         'S' + (self.sound.take() or '-'), 'G' + (self.gfx.take() or '-'), 'C' + ';'.join(self.calls)]
        self.calls = []
        return ' | '.join(parts) + (' |' + extra[0] if extra else '')


def literals_line(code):
    """The 3DS address of each text the run's objects point at, for tasks_image.cpp: found in the original's code."""
    items = ['%x:' % EMPTY_TEXT]
    for text in LITERALS:
        at = TEXT_AT_CODE[text] if text in TEXT_AT_CODE else 0x100000 + 1 + code.find(b'\0' + text.encode() + b'\0')
        items.append('%x:%s' % (at, text.encode().hex()))
    # Then where each thread's thread-local block is, which a held lock names as its owner.
    return 'lits ' + ' '.join(items) + '\n' + 'tls %x %x %x\n' % (TLS, TLS_STEP, THREAD_HANDLE_BASE)


def sound_short_sizes(answers):
    """The heap sizes for 'sound n' one word short of each block the sound system's start allocates, read from the
    original's own run in a heap big enough: each block's end less the heap's start, less 4; then the size that holds
    them all."""
    o = arm_original.original()
    orig = _Original(o, arm_original.code_bin_path().read_bytes())
    try:
        orig.fresh(answers)
        orig.op('main')
        answer, _, _ = orig.op('sound 20000')
        start = int(answer.split(',')[0], 16)
        heap = [h for h in startup_sound.heaps(orig.u32, ROOTS) if orig.u32(h + 0x1C) == start][0]
        ends = [at + size - start for at, size in block_compare.used_blocks(orig.u32, heap)]
    finally:
        orig.close()
    return [end - 4 for end in ends] + [ends[-1]]


def gfx_short_sizes(answers, ops=()):
    """The heap sizes for 'gfx n' one word short of each main-memory block the framework's slot +0x98 asks the graphics
    allocator for (0x001B7C24), the ones freed again included, read from the original's own run in a heap big enough
    (after `ops`): each block's end less the heap's start, less 4; then the size that holds them all."""
    from unicorn import UC_HOOK_CODE
    o = arm_original.original()
    orig = _Original(o, arm_original.code_bin_path().read_bytes())
    ends, hooks = [], []
    try:
        orig.fresh(answers)
        orig.op('main')
        for op in ops:
            orig.op(op)

        def on_alloc(uc, pc, size, user):
            if pc == 0x001B7C24:
                if orig.reg(1) != 0x10000:
                    return
                asked = orig.stack(0)
            else:   # the heap's own allocations (0x0010CEE0, 0x0010CF28): size, heap, alignment
                asked = orig.reg(0)
            back = uc.reg_read(orig.A.UC_ARM_REG_LR)
            def on_back(uc2, pc2, size2, user2):
                if orig.reg(0):
                    ends.append((orig.reg(0), asked))
                uc2.hook_del(once[0])
            once = [uc.hook_add(UC_HOOK_CODE, on_back, None, back, back)]
        hooks += [o.uc.hook_add(UC_HOOK_CODE, on_alloc, None, a, a) for a in (0x001B7C24, 0x0010CEE0, 0x0010CF28)]
        answer, _, _ = orig.op('gfx 400000')
        start = int(answer.split(',')[0], 16)
    finally:
        for h in hooks:
            o.uc.hook_del(h)
        orig.close()
    low = sorted({at + size - start for at, size in ends})
    return [end - 4 for end in low] + [low[-1]]


def _sound_part(line):
    """A state line without its sound part ('S...', before the graphics part and the calls), and that part without its
    'S'; and the graphics part ('G...') apart, without its 'G'."""
    head, sep, calls = line.rpartition(' | C')
    head, _, gfx = head.rpartition(' | G')
    rest, _, sound = head.rpartition(' | S')
    return rest + sep + calls, sound, gfx


def header(answers):
    return 'prio %x id %x rom %x\n' % (answers['prio'], answers['id'], answers['rom']) + LITS[0]


_PRIORITY_UC = []


def kernel_priority(code, priority):
    """nn::os's mapping of the game's thread priority to the kernel's, run as the original's own instructions
    (0x001042B8 to 0x001042F0, inside the thread start the test hooks whole) in an emulator of its own."""
    from unicorn import arm_const as A
    if not _PRIORITY_UC:
        uc = arm_original.Emulator()
        uc.mem_map(0x00104000, 0x1000)
        uc.mem_write(0x00104000, code[0x4000:0x5000])
        uc.mem_map(0x00200000, 0x1000)   # its stack: one word written
        _PRIORITY_UC.append(uc)
    uc = _PRIORITY_UC[0]
    uc.reg_write(A.UC_ARM_REG_SP, 0x00200800)
    uc.reg_write(A.UC_ARM_REG_R5, priority & 0xFFFFFFFF)
    uc.emu_start(0x001042B8, 0x001042F0, count=1000)
    r0 = uc.reg_read(A.UC_ARM_REG_R0)
    return r0 - (1 << 32) if r0 >> 31 else r0


def _same_stop(fault, code, stderr):
    """Whether ours stopped as the original did: a fault at the same address, the same function not ported, or every
    game thread waiting for ever."""
    kind, _, at = fault.partition('@')
    if kind == 'fault':
        return code == EXIT_ORIGINAL_FAULTS and ('the original faults at 0x%08X' % int(at, 16)) in stderr
    if kind in ('notported', 'unported'):
        return code == EXIT_NOT_PORTED and ('function at 0x%08X is not ported' % int(at, 16)) in stderr
    if fault.startswith(('panic ', 'fatal ')):   # the game's own stops (0x0010A98C, 0x0010AC24) with the same result
        return code == EXIT_GAME_STOPPED and ('(result 0x%08X)' % int(fault.split()[1], 16)) in stderr
    if fault.startswith('stuck: every game thread'):
        return code == EXIT_ALL_THREADS_WAIT
    return False


SNAPSHOT_CHECKS = 1   # cases per test also run as a boot in a brand-new Uc: those with the fewest ops, the later first
SNAPSHOTS_KEPT = 2    # booted states kept at once (one per answers in use), about 80 MB each


class _Hook:
    """A Unicorn hook as the test side holds it: what it hooks, and its live handle. A restore that brings a deleted hook
    back gives it a new handle but keeps this object, so whoever holds it can still delete it."""
    __slots__ = ('args', 'real', 'what')

    def __init__(self, args, real):
        htype, callback = args[0], args[1]
        rng = args[3:5] if len(args) > 4 else args[3:]
        self.args, self.real = args, real
        self.what = 'hook:%s:%s:%s' % (htype, getattr(callback, '__qualname__', type(callback).__name__),
                                       ','.join('%x' % v for v in rng))


class _Hooks:
    """Unicorn's hooks are not in its memory or context: this table, put on the instance in place of hook_add and
    hook_del, keeps which are live so a snapshot can record them and a restore put them back."""
    __slots__ = ('uc', 'add', 'delete', 'live')

    def __init__(self, uc):
        self.uc, self.add, self.delete, self.live = uc, uc.hook_add, uc.hook_del, {}

        def hook_add(*args, **kw):
            assert not kw, 'hooks are added with positional arguments only (%s)' % sorted(kw)
            h = _Hook(args, self.add(*args))
            self.live[id(h)] = h
            return h

        def hook_del(h):
            if isinstance(h, _Hook):
                self.delete(h.real)
                self.live.pop(id(h), None)
            else:
                self.delete(h)
        uc.hook_add, uc.hook_del, uc.hooks_table = hook_add, hook_del, self

    def put_back(self, live):
        """Delete the hooks added since `live` was recorded, and add back those deleted since."""
        for k, h in list(self.live.items()):
            if k not in live:
                self.delete(h.real)
                del self.live[k]
        for k, h in live.items():
            if k not in self.live:
                h.real = self.add(*h.args)
                self.live[k] = h


def _hooks(uc):
    return getattr(uc, 'hooks_table', None) or _Hooks(uc)


# Read-only inputs, kept by identity in a snapshot: never copied or restored. The RomFS reader of the player's dump
# holds the open file, seeks before every read (romfs_reader.RomFs._read) and changes nothing after it is made.
_INPUTS = (startup_romfs.romfs_reader.RomFs,)
_KEPT = _INPUTS + (arm_original.Emulator,)   # and the emulator, whose memory and registers a snapshot keeps itself


_FILES = {}   # a module's __file__ -> the folder it is in, resolved


def _module_dir(m):
    """The folder a module's file is in, resolved: a module imported through tests/differential/../objects (as the test
    modules put it on the path) is in tests/objects all the same."""
    f = getattr(m, '__file__', None)
    if not f:
        return None
    if f not in _FILES:
        _FILES[f] = os.path.dirname(os.path.realpath(f))
    return _FILES[f]


def _in_folder(m, folder):
    d = _module_dir(m)
    return d is not None and (d == folder or d.startswith(folder + os.sep))


_TESTS = os.path.realpath(str(native.ROOT / 'tests'))
_OBJECTS = os.path.realpath(str(native.ROOT / 'tests' / 'objects'))


def _is_test_side(x):
    """An object of a class defined under tests/: the original's side keeps its state in these (the kernel, the hooks'
    owners)."""
    return (_in_folder(sys.modules.get(type(x).__module__), _TESTS) and hasattr(x, '__dict__') and not isinstance(x, type)
            and not isinstance(x, _KEPT))


def _reachable(root):
    """(the test-side objects reachable from root, the objects deepcopy must leave as they are): walked through
    attributes, containers, bound methods and closures. Unicorn, modules, functions and classes are kept by identity,
    never copied; so a closure holding a mutable container is refused, since its copy and the closure's would part."""
    helpers, atoms, seen, todo = [], [], set(), [root]
    while todo:
        x = todo.pop()
        if id(x) in seen:
            continue
        seen.add(id(x))
        if isinstance(x, dict):
            todo.extend(x.keys())
            todo.extend(x.values())
        elif isinstance(x, (list, tuple, set, frozenset)):
            todo.extend(x)
        elif isinstance(x, types.MethodType):
            atoms.append(x)
            todo.append(x.__self__)
        elif _is_test_side(x):
            helpers.append(x)
            todo.extend(x.__dict__.values())
        elif isinstance(x, types.FunctionType):
            atoms.append(x)
            for cell in x.__closure__ or ():
                held = cell.cell_contents
                if isinstance(held, (list, dict, set, bytearray)):
                    raise TypeError('%s holds a %s in its closure: the snapshot cannot restore it'
                                    % (x.__qualname__, type(held).__name__))
                todo.append(held)
        elif isinstance(x, (types.ModuleType, types.BuiltinFunctionType, type, _Hook) + _KEPT) or \
                type(x).__module__.split('.')[0] in ('unicorn', '_ctypes', 'ctypes'):
            atoms.append(x)
    return helpers, atoms


class _Snapshot:
    """The original's side as main left it: Unicorn's memory and registers, and the state of every test-side object.
    A restore writes them back in place, so the hooks, bound to those objects, see the restored state."""

    def __init__(self, orig, A):
        uc = orig.uc
        self.A = A
        self.py = _py_state(orig)
        self.regs = _regs(uc, A)
        self.modules = _state_modules()
        self.helpers, atoms = _reachable([orig] + [_module_vars(m) for m in self.modules])
        if not any(vars(m) is globals() for m in self.modules):   # a tests/objects module not matched to its folder
            raise RuntimeError('the snapshot does not keep the globals of %s' % __file__)
        if not any(h is orig for h in self.helpers):   # a copy of this module outside sys.modules: nothing would restore
            raise RuntimeError('the snapshot finds no test-side state: %s is not the module %r in sys.modules'
                               % (type(orig).__module__, type(orig).__module__))
        self.pin = {id(x): x for x in self.helpers + atoms}
        self.pin[id(uc)] = uc
        # One copy of it all, so two objects (or an object and a module) that share a list still share it restored.
        try:
            self.state = copy.deepcopy(([h.__dict__ for h in self.helpers], [_module_vars(m) for m in self.modules]),
                                       dict(self.pin))
        except TypeError as e:   # an OS resource or the like: a read-only input goes in _INPUTS, anything else is state
            raise TypeError('the snapshot cannot copy the test side\'s state (%s): a read-only input belongs in '
                            '_INPUTS' % e) from e
        self.hooks = dict(_hooks(uc).live)
        self.context = uc.context_save()
        self.memory = [(b, bytes(uc.mem_read(b, e - b + 1))) for b, e, _ in uc.mem_regions()]

    def restore(self, orig):
        uc = orig.uc
        kept = {b: len(data) for b, data in self.memory}
        for b, e, _ in list(uc.mem_regions()):   # pages a case mapped after main (the control-memory hook) go
            if kept.get(b) != e - b + 1:
                uc.mem_unmap(b, e - b + 1)
                if b in kept:
                    uc.mem_map(b, kept[b])
        there = {b for b, _, _ in uc.mem_regions()}
        for b, size in kept.items():   # pages the kept ops mapped, gone since another state was restored
            if b not in there:
                uc.mem_map(b, size)
        for b, data in self.memory:
            uc.mem_write(b, data)
        uc.context_restore(self.context)
        uc.ctl_flush_tb()   # code a case wrote (the tests' stubs) is not run as translated before
        _hooks(uc).put_back(self.hooks)
        objects, modules = copy.deepcopy(self.state, dict(self.pin))
        for h, saved in zip(self.helpers, objects):
            h.__dict__.clear()
            h.__dict__.update(saved)
        for m, saved in zip(self.modules, modules):
            for k in [k for k in _module_vars(m) if k not in saved]:
                delattr(m, k)
            for k, v in saved.items():
                setattr(m, k, v)

    def differs(self, orig):
        """What of the state now is not what the snapshot recorded: [] when the restore gave it all back."""
        uc = orig.uc
        out = [] if [b for b, _ in self.memory] == [b for b, _, _ in uc.mem_regions()] else ['the mapped regions']
        out += ['memory at %x' % b for b, data in self.memory if uc.mem_read(b, len(data)) != data]
        out += [] if _regs(uc, self.A) == self.regs else ['the registers']
        out += [] if set(_hooks(uc).live) == set(self.hooks) else ['the live hooks']
        now = _py_state(orig)
        if now != self.py:
            x, y = next((x, y) for x, y in zip(self.py.split('\n') + [''], now.split('\n') + ['']) if x != y)
            at = next((k for k in range(min(len(x), len(y))) if x[k] != y[k]), min(len(x), len(y)))
            out.append('the test side: booted %r, restored %r' % (x[max(0, at - 80):at + 80], y[max(0, at - 80):at + 80]))
        return out


def _state_modules():
    """The modules the original's side keeps state in: tests/objects and arm_original."""
    return [m for _, m in sorted(sys.modules.items()) if _in_folder(m, _OBJECTS) or m is arm_original]


def _module_vars(m):
    """A module's state: its globals but its code (modules, functions, classes) and this file's hash cache."""
    return {k: v for k, v in vars(m).items() if not k.startswith('__') and k not in ('_BYTES_HASHED', '_FILES')
            and not isinstance(v, (types.ModuleType, types.FunctionType, type))}


_BYTES_HASHED = {}   # id -> (the bytes, kept so the id is not reused; its hash): bytes cannot change, hashed once


def _bytes_text(x):
    if isinstance(x, bytearray):
        return 'b%d:%s' % (len(x), hashlib.sha256(x).hexdigest()[:16])
    got = _BYTES_HASHED.get(id(x))
    if got is None or got[0] is not x:
        got = _BYTES_HASHED[id(x)] = (x, 'b%d:%s' % (len(x), hashlib.sha256(x).hexdigest()[:16]))
    return got[1]


def _py_state(root, skip=()):
    """The test side's state as text: every test-side object reachable from root, its attributes in a fixed order
    (another object by the order it was first met), and the globals of the modules the original's side runs in
    (tests/objects and arm_original). Two runs that leave the same state give the same text, whatever the objects'
    addresses."""
    order, out, todo = {id(root): 0}, [], [('#0', root)]

    def text(x):
        if isinstance(x, (bool, int, float, str, type(None))):
            return repr(x)
        if isinstance(x, (bytes, bytearray)):
            return _bytes_text(x)
        if isinstance(x, (list, tuple)):
            return '[' + ','.join(text(v) for v in x) + ']'
        if isinstance(x, dict):
            return '{' + ','.join(sorted(text(k) + ':' + text(v) for k, v in x.items())) + '}'
        if isinstance(x, (set, frozenset)):
            return '{' + ','.join(sorted(text(v) for v in x)) + '}'
        if isinstance(x, types.MethodType):
            return 'm:%s@%s' % (x.__func__.__qualname__, text(x.__self__))
        if isinstance(x, _Hook):
            return x.what
        if _is_test_side(x):
            if id(x) not in order:
                order[id(x)] = len(order)
                todo.append(('#%d' % order[id(x)], x))
            return '#%d' % order[id(x)]
        return '<%s>' % type(x).__name__

    while todo:
        label, x = todo.pop(0)
        out.append(label + '=' + (text(x.__dict__) if _is_test_side(x) else text(x)))
    for mod in _state_modules():
        out.append(mod.__name__ + ':' + text(_module_vars(mod)))
    skip = {id(h) for h in skip}
    out.append('hooks:' + ','.join(sorted(h.what for k, h in _hooks(root.uc).live.items() if k not in skip)))
    return '\n'.join(out)


def _regs(uc, A):
    """The registers a case can leave changed: the core ones, the VFP's and the thread-local pointer."""
    return [uc.reg_read(r) for r in [A.UC_ARM_REG_R0 + i for i in range(13)] + [A.UC_ARM_REG_D0 + i for i in range(32)] +
            [A.UC_ARM_REG_SP, A.UC_ARM_REG_LR, A.UC_ARM_REG_PC, A.UC_ARM_REG_CPSR, A.UC_ARM_REG_FPSCR,
             A.UC_ARM_REG_C13_C0_3]]


def _digest(uc, A, orig, skip=()):
    """What a case leaves, compared between its fresh and snapshot runs: each mapped page hashed, the registers, and the
    test side's state line by line."""
    pages = {}
    for b, e, _ in sorted(uc.mem_regions()):
        data = uc.mem_read(b, e - b + 1)
        for at in range(0, len(data), 0x1000):
            pages[b + at] = hashlib.sha256(data[at:at + 0x1000]).digest()
    return {'pages': pages, 'regs': _regs(uc, A), 'py': _py_state(orig, skip).split('\n')}


def _digest_differs(a, b):
    """The first few differences between two digests, as text: [] when they are the same."""
    out = []
    pages = sorted(set(a['pages']) | set(b['pages']))
    bad = [p for p in pages if a['pages'].get(p) != b['pages'].get(p)]
    if bad:
        out.append('%d pages (%s)' % (len(bad), ', '.join('%x' % p for p in bad[:8])))
    if a['regs'] != b['regs']:
        out.append('registers %s' % [i for i, (x, y) in enumerate(zip(a['regs'], b['regs'])) if x != y])
    lines = [(x, y) for x, y in zip(a['py'], b['py']) if x != y]
    if lines or len(a['py']) != len(b['py']):
        x, y = lines[0] if lines else ('', '')
        at = next((k for k in range(min(len(x), len(y))) if x[k] != y[k]), 0)
        out.append('%d test-side lines; first: %s ... snapshot %r, fresh %r'
                   % (len(lines), x[:x.find('=') + 1 or 40][:40], x[max(0, at - 80):at + 80], y[max(0, at - 80):at + 80]))
    return out


def stop_line(orig, lines):
    """An op that reads what was made up to a stop (startup_render 'rpwire') leaves its line for the stop: added as
    ours prints it from the stop's hook (startup_cli.cpp, before it exits)."""
    line = getattr(orig, 'stop_line', None)
    if line:
        orig.stop_line = None
        orig.bl = line[1]
        lines.append(line[0] + ' | ' + orig.state([], None))


OURS_SECS = 600   # the longest one case may take on our side


class OursHangs(Exception):
    """Our side of a case did not end in OURS_SECS."""


def ours(exe, head, ops, what):
    """Our program run on one case. One that does not end is stopped, and the test with it (the next cases would most
    likely hang too), naming the op it was in: the program prints an op's line as soon as it is done."""
    try:
        return subprocess.run([exe], input=head + ''.join(op + '\n' for op in ops), capture_output=True, text=True,
                              env=dict(os.environ, **FILLED), timeout=OURS_SECS)
    except subprocess.TimeoutExpired as e:
        out = e.stdout or b''   # bytes, whatever text= says
        n = out.count(b'\n' if isinstance(out, bytes) else '\n')
        at = 'in op %d %r' % (n, ops[n]) if n < len(ops) else 'after its last op'
        raise OursHangs('%s: our side did not end in %g s and was stopped, %s' % (what, OURS_SECS, at)) from None


def run(c, name, cases, waive=(), functions=None, dead=(), start=()):
    """cases: [(answers, ops)] or [(answers, ops, stop)], `stop` where the original must stop ('notported@<hex>',
    'fault@<hex>', or None for no stop at all), or 'ours@<hex>': the original runs on and ours stops at its last op with
    originalFaults naming <hex> (a FIX (A) stop where the original reads on past our data). Ops after a fault are
    dropped. Coverage of FUNCTIONS is checked over all of them; `dead`: waived too, as what no input can make the original
    do, so a case that does one fails. `start`: ops most cases begin with: the state after them is kept too, and the
    cases that begin with them go on from it; or a list of such lists, the cases of each one after another."""
    from unicorn import UC_HOOK_CODE
    from unicorn import arm_const as A
    # A Uc of its own, not the one the process shares: its first state is a brand-new boot's, with nothing run before.
    o = arm_original.Original()
    code = arm_original.code_bin_path().read_bytes()
    seen = {}

    def on_code(uc_, pc, sz, user):
        w = struct.unpack_from('<I', code, pc - 0x100000)[0]
        e = seen.setdefault(pc, [0, 0, 0])
        e[0] += 1
        cc = w >> 28
        if cc < 14:
            cpsr = uc_.reg_read(A.UC_ARM_REG_CPSR)
            if objects_run._cond(cc, bool(cpsr >> 31 & 1), bool(cpsr >> 30 & 1), bool(cpsr >> 29 & 1),
                                 bool(cpsr >> 28 & 1)):
                e[1] += 1
            else:
                e[2] += 1

    LITS[0] = literals_line(code)
    _hooks(o.uc)   # before any hook of this run, so the snapshots know every one
    orig = _Original(o, code)
    functions = FUNCTIONS if functions is None else functions
    cover = [o.uc.hook_add(UC_HOOK_CODE, on_code, None, a, a + n - 1) for a, n in functions]
    o.uc.ctl_flush_tb()
    startup_romfs.romfs()   # the dump's reader made now, so every state from here on has it
    pristine = _Snapshot(orig, A)   # nothing run yet: every boot starts from here
    exe = str(build_cli())

    def compare(i, answers, done, lines, fault):
        # Each case is compared as soon as the original's side of it is done, and its lines dropped: a case's lines
        # carry its blocks and heaps as text (1 to 2 MB for the default shader's), and keeping every case's until the
        # end grew with the number of cases (#893).
        ours_stop = len(cases[i]) > 2 and (cases[i][2] or '').startswith('ours@')
        if len(cases[i]) > 2:
            c.check(fault == (None if ours_stop else cases[i][2]),
                    '%s case %d: the original stopped at %s, not %s' % (name, i, fault, cases[i][2]))
        r = ours(exe, header(answers), done, '%s case %d' % (name, i))
        got = r.stdout.splitlines()
        if ours_stop and len(got) == len(lines) and got[-1].startswith(tuple('fault@' + cases[i][2].partition('@')[2] + end for end in ';|')):
            got.pop()   # the state at our stop: the original ran on, so there is nothing to compare it with
        what = '%s case %d (%s; %s)' % (name, i, header(answers).splitlines()[0], ' '.join(done[-3:]))
        for j, (w, g) in enumerate(zip(lines, got)):
            w, _, w_blocks = w.partition(' | BL ')   # the blocks: values and marks compared (block_compare.py)
            g, _, g_blocks = g.partition(' | BL ')
            if w_blocks or g_blocks:
                block_compare.compare(c, '%s: op %d %r: the blocks' % (what, j, done[j]), w_blocks, g_blocks)
            w, ws, wg = _sound_part(w)
            g, gs, gg = _sound_part(g)
            if wg != '-' or gg != '-':
                block_compare.compare(c, '%s: op %d %r, the GPU start' % (what, j, done[j]), wg, gg)
            if (ws == '-') != (gs == '-'):
                c.check(False, '%s: op %d %r: the sound start ran on %s side only' % (what, j, done[j],
                                                                                     'the original\'s' if gs == '-'
                                                                                     else 'our'))
                break
            if ws != '-':
                block_compare.compare(c, '%s: op %d %r, the sound start' % (what, j, done[j]), ws, gs)
            if w != g:
                at = next((k for k in range(min(len(w), len(g))) if w[k] != g[k]), min(len(w), len(g)))
                c.check(False, '%s: op %d %r, from character %d: original ...%s; ours ...%s'
                        % (what, j, done[j], at, w[max(0, at - 300):at + 300], g[max(0, at - 300):at + 300]))
                break
        else:
            c.check(ours_stop or len(got) >= len(lines), '%s: ours answered %d of %d' % (what, len(got), len(lines)))
        if ours_stop:   # ours answers every op but the last, where it stops
            at = cases[i][2].partition('@')[2]
            c.check(len(got) == len(lines) - 1 and _same_stop('fault@' + at, r.returncode, r.stderr),
                    '%s: ours must stop at its last op (FIX (A) at 0x%s); exit %d, %d lines for %d: %s'
                    % (what, at, r.returncode, len(got), len(lines), r.stderr.strip()[-300:]))
        elif fault:
            ok = _same_stop(fault, r.returncode, r.stderr)
            c.check(ok, '%s: the original stopped (%s); ours: exit %d, %s' % (what, fault, r.returncode,
                                                                              r.stderr.strip()[-300:]))
        else:
            c.check(r.returncode == 0 and len(got) == len(lines),
                    '%s: ours exit %d, %d lines for %d: %s' % (what, r.returncode, len(got), len(lines),
                                                               r.stderr.strip()[-300:]))

    def play(ops, lines, done):
        """The ops on from where the original's side is: their lines added, and the stop if one faults."""
        for op in ops:
            done.append(op)
            try:
                answer, heaps, fw = orig.op(op)
            except Fault as e:
                stop_line(orig, lines)
                return str(e)
            lines.append(answer + ' | ' + orig.state(heaps, fw))
        return None

    def reference(answers, ops):
        """The case as a boot in a brand-new Uc gives it, with the modules' globals as before any boot: (lines, stop,
        ops done, digest)."""
        pristine.restore(orig)   # the modules' globals as this run found them; orig is restored again before its use
        o2 = arm_original.Original()
        _hooks(o2.uc)
        r = _Original(o2, code)
        try:
            r.fresh(answers)
            r_lines, r_done = [], []
            r_fault = None
            for op in ['main'] + list(ops):
                r_done.append(op)
                try:
                    answer, heaps, fw = r.op(op)
                except Fault as e:
                    stop_line(r, r_lines)
                    r_fault = str(e)
                    break
                r_lines.append(answer + ' | ' + r.state(heaps, fw))
            return r_lines, r_fault, r_done, _digest(o2.uc, A, r)
        finally:
            r.close()
            del r, o2
            gc.collect()

    # main runs once per answers: from the state before any boot, then kept and restored for each later case that boots
    # with the same answers (main is about 3.5 s of Unicorn; most of a startup test was booting it again). Each restore
    # must give back exactly the state its snapshot recorded; and SNAPSHOT_CHECKS of the cases run from a snapshot also
    # run as a boot in a brand-new Uc, where the two must leave the same lines, stop, memory, registers and test-side
    # state. They are the cases with the fewest ops (a reference reruns the whole case), the later first: a restore
    # after more cases has more to undo. The snapshot is after main and `start` for a case that begins with `start`.
    starts = [list(start)] if start and isinstance(start[0], str) else [list(b) for b in start]

    def first_ops(case):
        return next((b for b in starts if b and list(case[1][:len(b)]) == b), [])

    seen_keys, from_snapshot = set(), []
    for i, case in enumerate(cases):
        if case[1] and case[1][0].startswith('S'):
            continue
        key = repr((sorted(case[0].items()), first_ops(case)))
        if key in seen_keys:
            from_snapshot.append((len(case[1]), -i))
        seen_keys.add(key)
    guarded = {-i for _, i in sorted(from_snapshot)[:SNAPSHOT_CHECKS]}
    snapshots = {}
    try:
        for i, case in enumerate(cases):
            answers, ops = case[0], case[1]
            if ops and ops[0].startswith('S'):
                pristine.restore(orig)
                orig.fresh(answers)
                lines, done = [], []
                fault = play(list(ops), lines, done)
                compare(i, answers, done, lines, fault)
                continue
            begin = first_ops(case)
            key, ops = repr((sorted(answers.items()), begin)), ops[len(begin):]
            if key not in snapshots:
                pristine.restore(orig)
                orig.fresh(answers)
                lines, done = [], []
                fault = play(['main'] + begin, lines, done)
                while len(snapshots) >= SNAPSHOTS_KEPT:
                    del snapshots[next(iter(snapshots))]
                snapshots[key] = (list(lines), list(done), fault, None if fault else _Snapshot(orig, A))
                if not fault:
                    fault = play(list(ops), lines, done)
                compare(i, answers, done, lines, fault)
                continue
            main_lines, main_done, main_fault, snap = snapshots[key]
            lines, done = list(main_lines), list(main_done)
            if main_fault:
                compare(i, answers, done, lines, main_fault)
                continue
            snap.restore(orig)
            wrong = snap.differs(orig)
            c.check(not wrong, '%s case %d: the restored state is not the booted state: %s'
                    % (name, i, ', '.join(wrong)))
            fault = play(list(ops), lines, done)
            if i in guarded:
                after = _digest(orig.uc, A, orig, cover)
                r_lines, r_fault, r_done, r_after = reference(answers, begin + list(ops))
                apart = _digest_differs(after, r_after)
                j = next((j for j, (x, y) in enumerate(zip(lines, r_lines)) if x != y), None)
                if j is not None:
                    x, y = lines[j], r_lines[j]
                    at = next(k for k in range(min(len(x), len(y)) + 1) if k == min(len(x), len(y)) or x[k] != y[k])
                    apart.append('op %d %r from character %d: snapshot ...%s; brand-new ...%s'
                                 % (j, done[j], at, x[max(0, at - 100):at + 100], y[max(0, at - 100):at + 100]))
                same = (r_lines, r_fault, r_done) == (lines, fault, done) and not apart
                c.check(same, '%s case %d: run from the booted snapshot, it differs from a boot in a brand-new Uc '
                        '(lines %s, stop %s, memory, registers and test-side state %s)'
                        % (name, i, 'same' if r_lines == lines else 'differ',
                           'same' if r_fault == fault else '%s vs %s' % (fault, r_fault),
                           '; '.join(apart) or 'same'))
            compare(i, answers, done, lines, fault)
            del lines
    finally:
        for h in cover:
            o.uc.hook_del(h)
        orig.close()
        snapshots.clear()
        del pristine
        _BYTES_HASHED.clear()
    waived = set(waive) | set(dead)
    apart = ['%08X' % a for a, k in dead if not any(f <= a < f + n for f, n in functions)]
    c.check(not apart, '%s: waived as dead outside the functions watched: %s' % (name, ', '.join(apart)))
    alive = ['%08X %s' % (a, k) for a, k in dead if seen.get(a, [0, 0, 0])[('run', 'held', 'failed').index(k)]]
    c.check(not alive, '%s: waived as dead, but not: %s' % (name, '; '.join(alive)))
    missing = []
    for a, n in functions:
        lits = objects_run._literal_words(code, a, a + n)
        for pc in range(a, a + n, 4):
            if pc in lits:
                continue
            e = seen.get(pc)
            w = struct.unpack_from('<I', code, pc - 0x100000)[0]
            if not e:
                if (pc, 'run') not in waived:
                    missing.append('%08X never ran' % pc)
                continue
            if (w >> 28) < 14:     # 15: BLX to an address, unconditional
                if not e[1] and (pc, 'held') not in waived:
                    missing.append('%08X condition never held' % pc)
                if not e[2] and (pc, 'failed') not in waived:
                    missing.append('%08X condition never failed' % pc)
    c.check(not missing, '%s: not covered: %s' % (name, '; '.join(missing)))
