cmake_minimum_required(VERSION 3.30)
project(earthsiege2_cpp VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
# Sources use ordinary headers. Module scanning adds unnecessary compile flags
# that prevent ccache from caching GCC translation units.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
include(cmake/platform_dependencies.cmake)
add_library(earthsiege2_core
  src/media/mission_audio.cpp
  src/media/audio_mixer.cpp
  src/simulation/preferences.cpp
  src/render/cockpit_motion.cpp
  src/render/alert_panel.cpp
  src/simulation/alert_panel.cpp
  src/render/preferences_panel.cpp
  src/render/damage_detail.cpp
  src/render/heads_down_display.cpp
  src/render/panel_lifecycle.cpp
  src/render/heads_down_state.cpp
  src/resources/cockpit.cpp
  src/render/cockpit_messages.cpp
  src/render/navigation_map.cpp
  src/render/flash_comm.cpp
  src/render/mfd_display.cpp
  src/render/missile_camera.cpp
  src/render/mission_camera.cpp
  src/render/mfd_status.cpp
  src/resources/paper_doll.cpp
  src/render/gunsight.cpp
  src/render/hud_target.cpp
  src/render/cockpit_renderer.cpp
  src/render/cockpit_instruments.cpp
  src/render/ui_primitives.cpp
  src/simulation/speech_timeline.cpp
  src/render/training_text.cpp
  src/render/squad_communications.cpp
  src/simulation/squad_radio.cpp
  src/simulation/message_port.cpp
  src/simulation/squad_commands.cpp
  src/simulation/fire_chain.cpp
  src/resources/effects.cpp
  src/render/effect_lighting.cpp
  src/simulation/mission_effects.cpp
  src/simulation/effect_motion.cpp
  src/simulation/mission_results.cpp
  src/simulation/combat_scoring.cpp
  src/simulation/drop_pod.cpp
  src/simulation/mission_drop_pods.cpp
  src/simulation/mission_logic.cpp
  src/simulation/mission_rules.cpp
  src/simulation/mission_ordnance.cpp
  src/simulation/mission_combat.cpp
  src/simulation/mission_structures.cpp
  src/simulation/ground_vehicle.cpp
  src/simulation/structure_weapons.cpp
  src/simulation/structure_health.cpp
  src/simulation/mission_pilot.cpp
  src/simulation/torso.cpp
  src/simulation/herc_combat.cpp
  src/simulation/mission_motion.cpp
  src/simulation/walking_actor.cpp
  src/simulation/object_impact.cpp
  src/render/mission_visuals.cpp
  src/render/beam_renderer.cpp
  src/simulation/beams.cpp
  src/simulation/herc_impact.cpp
  src/simulation/hit_delivery.cpp
  src/simulation/projectile_motion.cpp
  src/simulation/firing.cpp
  src/simulation/systems.cpp
  src/simulation/herc_health.cpp
  src/resources/projectiles.cpp
  src/simulation/weapons.cpp
  src/resources/damage.cpp
  src/simulation/damage.cpp
  src/simulation/mission_herc_ai.cpp
  src/simulation/mission_aircraft.cpp
  src/simulation/mission_runtime.cpp
  src/simulation/herc_policy.cpp
  src/simulation/behaviour.cpp
  src/simulation/sensors.cpp
  src/simulation/sound_catalog.cpp
  src/simulation/view_chain.cpp
  src/simulation/view_camera.cpp
  src/simulation/targeting_pod.cpp
  src/simulation/targeting.cpp
  src/simulation/tactics.cpp
  src/simulation/navigation.cpp
  src/simulation/avoidance.cpp
  src/resources/collision.cpp
  src/simulation/collision_geometry.cpp
  src/resources/replay.cpp
  src/simulation/walk_contacts.cpp
  src/simulation/footsteps.cpp
  src/simulation/walking.cpp
  src/simulation/aircraft_motion.cpp
  src/simulation/flight.cpp src/simulation/flyer_control.cpp
  src/simulation/locomotion.cpp
  src/simulation/joystick_input.cpp
  src/simulation/demo_playback.cpp
  src/simulation/developer_controls.cpp
  src/simulation/device_input.cpp
  src/simulation/mission_tick.cpp
  src/shell/presentation.cpp
  src/shell/hangar_art.cpp
  src/shell/hangar_screen.cpp
  src/shell/crew_screen.cpp
  src/shell/weapons_screen.cpp
  src/shell/repair_screen.cpp
  src/shell/build_screen.cpp
  src/shell/armory_screen.cpp
  src/shell/chrome.cpp
  src/shell/frontend.cpp
  src/shell/mission_map.cpp
  src/shell/mission_screen.cpp
  src/shell/debrief_screen.cpp
  src/shell/save_screen.cpp
  src/campaign/crew.cpp
  src/campaign/career.cpp
  src/campaign/economy.cpp
  src/campaign/debrief.cpp
  src/campaign/practice.cpp
  src/resources/save_game.cpp
  src/resources/campaign_catalog.cpp
  src/render/bitmap_raster.cpp
  src/render/distance_shading.cpp
  src/render/scene_renderer.cpp
  src/render/scene_order.cpp
  src/render/terrain_renderer.cpp
  src/render/terrain_region.cpp
  src/render/environment.cpp
  src/render/framebuffer.cpp
  src/render/model_bounds.cpp
  src/render/model_renderer.cpp
  src/render/model_lighting.cpp
  src/render/model_traversal.cpp
  src/render/projection.cpp
  src/render/gouraud_raster.cpp
  src/render/line_raster.cpp
  src/render/polygon_raster.cpp
  src/render/texture_raster.cpp
  src/render/scene_textures.cpp
  src/render/texture_atlas.cpp
  src/resources/archive.cpp
  src/resources/artwork.cpp
  src/resources/binary_reader.cpp
  src/resources/mission.cpp
  src/resources/mission_compiler.cpp
  src/resources/squad.cpp
  src/resources/structures.cpp
  src/resources/world.cpp
  src/resources/herc.cpp
  src/resources/model.cpp
  src/simulation/animation_thread.cpp
  src/simulation/mission_scene.cpp
  src/simulation/terrain_ray.cpp
  src/simulation/terrain.cpp
  src/simulation/herc_model.cpp
  src/simulation/model_instance.cpp
  src/simulation/fixed_math.cpp
  src/simulation/model_math.cpp
  src/simulation/random_state.cpp
  src/resources/resource_store.cpp
  src/resources/strings.cpp
)
target_include_directories(earthsiege2_core PUBLIC src)
target_compile_options(earthsiege2_core PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic>)
add_executable(earthsiege2 src/main.cpp src/platform/window.cpp src/platform/mission_preview.cpp src/platform/mission_window.cpp src/platform/mission_alert.cpp src/platform/mission_preferences.cpp src/platform/joystick.cpp)
target_link_libraries(earthsiege2 PRIVATE earthsiege2_core glfw OpenGL::GL pcm_device)
target_compile_definitions(earthsiege2 PRIVATE ES2_DEFAULT_DATA="${CMAKE_CURRENT_SOURCE_DIR}/assets/game" ES2_DEFAULT_MANUAL="${CMAKE_CURRENT_SOURCE_DIR}/assets/manual/index.html")
find_package(PkgConfig REQUIRED)
pkg_check_modules(FFMPEG REQUIRED IMPORTED_TARGET libavformat libavcodec libavutil libswscale libswresample)
add_library(earthsiege2_media src/media/movie.cpp src/media/music.cpp)
find_package(Threads REQUIRED)
target_link_libraries(earthsiege2_media PRIVATE Threads::Threads)
target_include_directories(earthsiege2_media PUBLIC src)
target_link_libraries(earthsiege2_media PRIVATE PkgConfig::FFMPEG)
target_compile_options(earthsiege2_media PRIVATE $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall;-Wextra;-Wpedantic>)
target_sources(earthsiege2 PRIVATE src/platform/audio_output.cpp src/platform/shell_runtime.cpp src/platform/paths.cpp)
target_link_libraries(earthsiege2 PRIVATE earthsiege2_media)
if(WIN32)
  target_link_libraries(earthsiege2 PRIVATE shell32)
endif()
include(CTest)
if(BUILD_TESTING)
  add_executable(model_lights_test tests/model_lights_test.cpp)
  target_link_libraries(model_lights_test PRIVATE earthsiege2_core)
  add_test(NAME model_lights COMMAND model_lights_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/model-lights.bin")
  add_executable(ground_shapes_test tests/ground_shapes_test.cpp)
  target_link_libraries(ground_shapes_test PRIVATE earthsiege2_core)
  add_test(NAME ground_shapes COMMAND ground_shapes_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ground-shapes.bin")
  add_executable(demo_trace tests/demo_trace.cpp src/platform/window.cpp src/platform/mission_window.cpp src/platform/mission_alert.cpp src/platform/mission_preferences.cpp src/platform/joystick.cpp src/platform/audio_output.cpp)
  target_link_libraries(demo_trace PRIVATE earthsiege2_core earthsiege2_media glfw OpenGL::GL pcm_device)
  add_test(NAME original_demos COMMAND demo_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-demos.bin")
  set_tests_properties(original_demos PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_executable(cockpit_trace tests/cockpit_trace.cpp src/platform/window.cpp src/platform/mission_window.cpp src/platform/mission_alert.cpp src/platform/mission_preferences.cpp src/platform/joystick.cpp src/platform/audio_output.cpp)
  target_link_libraries(cockpit_trace PRIVATE earthsiege2_core earthsiege2_media glfw OpenGL::GL pcm_device)
  add_test(NAME original_cockpit COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/cockpit-frames.bin")
  add_test(NAME original_campaign_datalink_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-datalink-frames.bin")
  set_tests_properties(original_campaign_datalink_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_campaign_return_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-return-frames.bin")
  set_tests_properties(original_campaign_return_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_campaign_lander_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-lander-frames.bin")
  add_test(NAME original_campaign_upload_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-upload-frames.bin")
  set_tests_properties(original_campaign_upload_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_escort_options_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/escort-options-frames.bin")
  set_tests_properties(original_escort_options_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_alpha_defence_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/alpha-defence-frames.bin")
  set_tests_properties(original_alpha_defence_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_tactical_controls_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/tactical-controls-frames.bin")
  set_tests_properties(original_tactical_controls_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_alpha_refit_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/alpha-refit-frames.bin")
  set_tests_properties(original_alpha_refit_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_omicron_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/omicron-frames.bin")
  set_tests_properties(original_omicron_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_scanner_repeater_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/scanner-repeater-frames.bin")
  set_tests_properties(original_scanner_repeater_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_chapter_transfer_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/chapter-transfer-frames.bin")
  set_tests_properties(original_chapter_transfer_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_escort_success_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/escort-success-frames.bin")
  set_tests_properties(original_campaign_lander_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  set_tests_properties(original_escort_success_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_squad_slides COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/squad-slides.bin")
  set_tests_properties(original_squad_slides PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_campaign_finale_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-finale-frames.bin")
  set_tests_properties(original_campaign_finale_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_campaign_rescue_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-rescue-frames.bin")
  set_tests_properties(original_campaign_rescue_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_hard_night_escort_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hard-night-escort-frames.bin")
  set_tests_properties(original_hard_night_escort_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_campaign_recovery_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-recovery-frames.bin")
  set_tests_properties(original_campaign_recovery_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_campaign_continuation_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-continuation-frames.bin")
  set_tests_properties(original_campaign_continuation_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_patrol_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/patrol-frames.bin")
  set_tests_properties(original_patrol_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_test(NAME original_deployment_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/deployment-frames.bin")
  set_tests_properties(original_deployment_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 90)
  add_test(NAME original_late_campaign_frames COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/late-campaign-frames.bin")
  set_tests_properties(original_late_campaign_frames PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 90)
  add_test(NAME original_death_camera COMMAND cockpit_trace "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/death-camera-frames.bin")
  set_tests_properties(original_death_camera PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 90)
  add_test(NAME original_effect_pools COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-effects.bin")
  set_tests_properties(original_effect_pools PROPERTIES TIMEOUT 90)
  set_tests_properties(original_cockpit PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 90)
  add_executable(player_objectives_test tests/player_objectives_test.cpp)
  target_link_libraries(player_objectives_test PRIVATE earthsiege2_core)
  add_test(NAME player_objectives COMMAND player_objectives_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/player-objectives.bin")
  add_executable(cockpit_composition_test tests/cockpit_composition_test.cpp)
  target_link_libraries(cockpit_composition_test PRIVATE earthsiege2_core)
  add_test(NAME cockpit_composition COMMAND cockpit_composition_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/cockpit-composition.bin")
  add_executable(cockpit_motion_test tests/cockpit_motion_test.cpp)
  target_link_libraries(cockpit_motion_test PRIVATE earthsiege2_core)
  add_test(NAME cockpit_motion COMMAND cockpit_motion_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/cockpit-motion.bin")
  add_executable(demo_window_test tests/demo_window_test.cpp src/platform/window.cpp src/platform/mission_alert.cpp src/platform/mission_preferences.cpp)
  target_link_libraries(demo_window_test PRIVATE earthsiege2_core glfw OpenGL::GL pcm_device)
  add_test(NAME demo_dialogs COMMAND demo_window_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  set_tests_properties(demo_dialogs PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 30)
  foreach(demo RANGE 1 3)
    add_test(NAME recorded_demo_${demo} COMMAND earthsiege2 --demo "${CMAKE_CURRENT_SOURCE_DIR}/assets/game/TAPES/DEMO${demo}.TAP" --no-audio --frames 10000 --save-dir "${CMAKE_CURRENT_BINARY_DIR}/demo-${demo}-saves")
    set_tests_properties(recorded_demo_${demo} PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 180)
  endforeach()
  add_test(NAME paced_demo COMMAND earthsiege2 --demo 3 --paced --no-audio --frames 3 --save-dir "${CMAKE_CURRENT_BINARY_DIR}/paced-demo-saves")
  set_tests_properties(paced_demo PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 30)
  add_executable(demo_playback_test tests/demo_playback_test.cpp)
  target_link_libraries(demo_playback_test PRIVATE earthsiege2_core)
  add_test(NAME demo_playback COMMAND demo_playback_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(developer_controls_test tests/developer_controls_test.cpp)
  target_link_libraries(developer_controls_test PRIVATE earthsiege2_core)
  add_test(NAME developer_controls COMMAND developer_controls_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/developer-controls.bin")
  add_executable(developer_live_test tests/developer_live_test.cpp src/platform/window.cpp src/platform/mission_window.cpp src/platform/mission_alert.cpp src/platform/mission_preferences.cpp src/platform/joystick.cpp src/platform/audio_output.cpp)
  target_link_libraries(developer_live_test PRIVATE earthsiege2_core earthsiege2_media glfw OpenGL::GL pcm_device)
  add_test(NAME developer_live COMMAND developer_live_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  set_tests_properties(developer_live PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1")
  add_executable(mission_camera_test tests/mission_camera_test.cpp)
  target_link_libraries(mission_camera_test PRIVATE earthsiege2_core)
  add_test(NAME mission_camera COMMAND mission_camera_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin" "${CMAKE_CURRENT_BINARY_DIR}/camera-captures")
  add_executable(joystick_devices_test tests/joystick_devices_test.cpp src/platform/joystick.cpp)
  target_link_libraries(joystick_devices_test PRIVATE earthsiege2_core glfw OpenGL::GL pcm_device)
  add_test(NAME joystick_devices COMMAND joystick_devices_test)
  set_tests_properties(joystick_devices PROPERTIES ENVIRONMENT "EARTHSIEGE2_IGNORE_JOYSTICKS=1")
  add_executable(preferences_window_test tests/preferences_window_test.cpp src/platform/joystick.cpp src/platform/window.cpp src/platform/mission_preferences.cpp)
  target_link_libraries(preferences_window_test PRIVATE earthsiege2_core glfw OpenGL::GL pcm_device)
  add_test(NAME preferences_window COMMAND preferences_window_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_BINARY_DIR}/preferences-window")
  set_tests_properties(preferences_window PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1")
  add_executable(joystick_input_test tests/joystick_input_test.cpp)
  target_link_libraries(joystick_input_test PRIVATE earthsiege2_core)
  add_test(NAME joystick_input COMMAND joystick_input_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/joystick.bin")
  add_executable(alert_panel_test tests/alert_panel_test.cpp)
  target_link_libraries(alert_panel_test PRIVATE earthsiege2_core)
  add_test(NAME alert_panel COMMAND alert_panel_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/alerts.bin")
  add_executable(preferences_test tests/preferences_test.cpp)
  target_link_libraries(preferences_test PRIVATE earthsiege2_core)
  add_test(NAME original_preferences COMMAND preferences_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/preferences.bin")
  add_executable(music_test tests/music_test.cpp)
  target_link_libraries(music_test PRIVATE earthsiege2_core earthsiege2_media)
  add_test(NAME music COMMAND music_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game/CD" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/music.txt" "${CMAKE_CURRENT_BINARY_DIR}/music-test")
  add_executable(sound_camera_test tests/sound_camera_test.cpp src/platform/window.cpp src/platform/mission_window.cpp src/platform/mission_alert.cpp src/platform/mission_preferences.cpp src/platform/joystick.cpp src/platform/audio_output.cpp)
  target_link_libraries(sound_camera_test PRIVATE earthsiege2_core earthsiege2_media glfw OpenGL::GL pcm_device)
  add_test(NAME original_sound_camera COMMAND sound_camera_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/sound-camera.bin")
  set_tests_properties(original_sound_camera PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 60)
  add_test(NAME original_sound_patrol COMMAND sound_camera_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/sound-patrol.bin")
  set_tests_properties(original_sound_patrol PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 600)
  add_test(NAME original_link_sound COMMAND sound_camera_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/link-sound.bin")
  set_tests_properties(original_link_sound PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1" TIMEOUT 300)
  add_executable(mission_audio_test tests/mission_audio_test.cpp)
  target_link_libraries(mission_audio_test PRIVATE earthsiege2_core)
  add_test(NAME mission_audio COMMAND mission_audio_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/speech-slots.bin")
  add_executable(audio_mixer_test tests/audio_mixer_test.cpp)
  target_link_libraries(audio_mixer_test PRIVATE earthsiege2_core)
  add_test(NAME audio_mixer COMMAND audio_mixer_test)
  add_executable(sound_catalog_test tests/sound_catalog_test.cpp)
  target_link_libraries(sound_catalog_test PRIVATE earthsiege2_core)
  add_test(NAME sound_catalog COMMAND sound_catalog_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/sound.bin")
  add_executable(view_chain_test tests/view_chain_test.cpp)
  target_link_libraries(view_chain_test PRIVATE earthsiege2_core)
  add_test(NAME view_chain COMMAND view_chain_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/view-chain.bin")
  add_executable(view_camera_test tests/view_camera_test.cpp)
  target_link_libraries(view_camera_test PRIVATE earthsiege2_core)
  add_test(NAME view_camera COMMAND view_camera_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/external-camera.bin")
  add_executable(pod_highlight_test tests/pod_highlight_test.cpp)
  target_link_libraries(pod_highlight_test PRIVATE earthsiege2_core)
  add_test(NAME pod_highlight COMMAND pod_highlight_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/pod-highlight.bin")
  add_executable(mission_targeting_pod_test tests/mission_targeting_pod_test.cpp)
  target_link_libraries(mission_targeting_pod_test PRIVATE earthsiege2_core)
  add_test(NAME mission_targeting_pod COMMAND mission_targeting_pod_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin" "${CMAKE_CURRENT_BINARY_DIR}/pod-captures")
  add_executable(targeting_pod_test tests/targeting_pod_test.cpp)
  target_link_libraries(targeting_pod_test PRIVATE earthsiege2_core)
  add_test(NAME targeting_pod COMMAND targeting_pod_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/targeting-pod.bin)
  add_executable(panel_lifecycle_test tests/panel_lifecycle_test.cpp)
  target_link_libraries(panel_lifecycle_test PRIVATE earthsiege2_core)
  add_test(NAME panel_lifecycle COMMAND panel_lifecycle_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/panel-lifecycle.bin)

  add_executable(heads_down_markers_test tests/heads_down_markers_test.cpp)
  target_link_libraries(heads_down_markers_test PRIVATE earthsiege2_core)
  add_test(NAME heads_down_markers COMMAND heads_down_markers_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hdd-markers.bin")
  add_executable(heads_down_paint_test tests/heads_down_paint_test.cpp)
  target_link_libraries(heads_down_paint_test PRIVATE earthsiege2_core)
  add_test(NAME heads_down_paint COMMAND heads_down_paint_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hdd-paint.bin")
  add_executable(heads_down_live_test tests/heads_down_live_test.cpp)
  target_link_libraries(heads_down_live_test PRIVATE earthsiege2_core)
  add_test(NAME heads_down_live COMMAND heads_down_live_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin" "${CMAKE_CURRENT_BINARY_DIR}/hdd-captures")
  add_executable(heads_down_state_test tests/heads_down_state_test.cpp)
  target_link_libraries(heads_down_state_test PRIVATE earthsiege2_core)
  add_test(NAME heads_down_state COMMAND heads_down_state_test ${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hdd-state.bin)
  add_executable(fire_pool_test tests/fire_pool_test.cpp)
  target_link_libraries(fire_pool_test PRIVATE earthsiege2_core)
  add_test(NAME fire_pool COMMAND fire_pool_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/fire-pool.bin")
  add_executable(mission_effects_test tests/mission_effects_test.cpp)
  target_link_libraries(mission_effects_test PRIVATE earthsiege2_core)
  add_test(NAME mission_effects COMMAND mission_effects_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(effect_lighting_test tests/effect_lighting_test.cpp)
  target_link_libraries(effect_lighting_test PRIVATE earthsiege2_core)
  add_test(NAME effect_lighting COMMAND effect_lighting_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/effect-lights.bin")
  add_executable(effect_spawns_test tests/effect_spawns_test.cpp)
  target_link_libraries(effect_spawns_test PRIVATE earthsiege2_core)
  add_test(NAME effect_spawns COMMAND effect_spawns_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/effect-spawns.bin" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/weapon-debris.bin")
  add_executable(effect_motion_test tests/effect_motion_test.cpp)
  target_link_libraries(effect_motion_test PRIVATE earthsiege2_core)
  add_test(NAME effect_motion COMMAND effect_motion_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/effect-motion.bin")
  add_executable(mount_loss_test tests/mount_loss_test.cpp)
  target_link_libraries(mount_loss_test PRIVATE earthsiege2_core)
  add_test(NAME mount_loss COMMAND mount_loss_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mount-loss.bin")
  add_executable(combat_scoring_test tests/combat_scoring_test.cpp)
  target_link_libraries(combat_scoring_test PRIVATE earthsiege2_core)
  add_test(NAME combat_scoring COMMAND combat_scoring_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/combat-scoring.bin")
  add_executable(mission_results_test tests/mission_results_test.cpp)
  target_link_libraries(mission_results_test PRIVATE earthsiege2_core)
  add_test(NAME mission_results COMMAND mission_results_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-results.bin")
  add_executable(turbo_test tests/turbo_test.cpp)
  target_link_libraries(turbo_test PRIVATE earthsiege2_core)
  add_test(NAME turbo COMMAND turbo_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/turbo.bin")
  add_executable(fire_chain_test tests/fire_chain_test.cpp)
  target_link_libraries(fire_chain_test PRIVATE earthsiege2_core)
  add_test(NAME fire_chain COMMAND fire_chain_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/fire-chain.bin")
  add_executable(instruments_test tests/instruments_test.cpp)
  target_link_libraries(instruments_test PRIVATE earthsiege2_core)
  add_test(NAME instruments COMMAND instruments_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/instruments.bin")
  add_executable(keyboard_axes_test tests/keyboard_axes_test.cpp)
  target_link_libraries(keyboard_axes_test PRIVATE earthsiege2_core)
  add_test(NAME keyboard_axes COMMAND keyboard_axes_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/keyboard-axes.bin")
  add_executable(flash_comm_test tests/flash_comm_test.cpp)
  target_link_libraries(flash_comm_test PRIVATE earthsiege2_core)
  add_test(NAME flash_comm COMMAND flash_comm_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/flash-comm.bin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(mission_samples_test tests/mission_samples_test.cpp src/platform/audio_output.cpp)
  target_link_libraries(mission_samples_test PRIVATE earthsiege2_core glfw OpenGL::GL pcm_device)
  add_test(NAME mission_samples COMMAND mission_samples_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(message_paint_test tests/message_paint_test.cpp)
  target_link_libraries(message_paint_test PRIVATE earthsiege2_core)
  add_test(NAME message_paint COMMAND message_paint_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/message-paint.bin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(speech_timeline_test tests/speech_timeline_test.cpp)
  target_link_libraries(speech_timeline_test PRIVATE earthsiege2_core)
  add_test(NAME speech_timeline COMMAND speech_timeline_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/speech-timeline.bin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(training_text_test tests/training_text_test.cpp)
  target_link_libraries(training_text_test PRIVATE earthsiege2_core)
  add_test(NAME training_text COMMAND training_text_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/training-text.bin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(squad_communications_test tests/squad_communications_test.cpp)
  target_link_libraries(squad_communications_test PRIVATE earthsiege2_core)
  add_test(NAME squad_communications COMMAND squad_communications_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin" "${CMAKE_CURRENT_BINARY_DIR}/radio-captures")
  add_executable(pilot_paint_test tests/pilot_paint_test.cpp)
  target_link_libraries(pilot_paint_test PRIVATE earthsiege2_core)
  add_test(NAME pilot_paint COMMAND pilot_paint_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/pilot-paint.bin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(squad_radio_test tests/squad_radio_test.cpp)
  target_link_libraries(squad_radio_test PRIVATE earthsiege2_core)
  add_test(NAME squad_radio COMMAND squad_radio_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/squad-radio.bin")
  add_executable(message_port_test tests/message_port_test.cpp)
  target_link_libraries(message_port_test PRIVATE earthsiege2_core)
  add_test(NAME message_port COMMAND message_port_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/message-port.bin")
  add_executable(squad_commands_test tests/squad_commands_test.cpp)
  target_link_libraries(squad_commands_test PRIVATE earthsiege2_core)
  add_test(NAME squad_commands COMMAND squad_commands_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/squad-commands.bin")
  add_executable(navigation_map_test tests/navigation_map_test.cpp)
  target_link_libraries(navigation_map_test PRIVATE earthsiege2_core)
  add_test(NAME navigation_map COMMAND navigation_map_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/navigation-map.bin")
  add_executable(mfd_live_test tests/mfd_live_test.cpp)
  target_link_libraries(mfd_live_test PRIVATE earthsiege2_core)
  add_test(NAME mfd_live COMMAND mfd_live_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin" "${CMAKE_CURRENT_BINARY_DIR}/mfd-captures")
  add_test(NAME missile_scenes COMMAND scene_frame_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/missile-scenes.bin" --missile)
  add_executable(untextured_terrain_test tests/untextured_terrain_test.cpp)
  target_link_libraries(untextured_terrain_test PRIVATE earthsiege2_core)
  add_test(NAME untextured_terrain COMMAND untextured_terrain_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/untextured-terrain.bin")
  add_executable(mission_missile_test tests/mission_missile_test.cpp)
  target_link_libraries(mission_missile_test PRIVATE earthsiege2_core)
  add_test(NAME mission_missile COMMAND mission_missile_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin" "${CMAKE_CURRENT_BINARY_DIR}/missile-captures")
  add_executable(missile_camera_test tests/missile_camera_test.cpp)
  target_link_libraries(missile_camera_test PRIVATE earthsiege2_core)
  add_test(NAME missile_camera COMMAND missile_camera_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/missile-camera.bin")
  add_executable(mfd_status_test tests/mfd_status_test.cpp)
  target_link_libraries(mfd_status_test PRIVATE earthsiege2_core)
  add_test(NAME mfd_status COMMAND mfd_status_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mfd-status.bin")
  add_executable(gunsight_test tests/gunsight_test.cpp)
  target_link_libraries(gunsight_test PRIVATE earthsiege2_core)
  add_test(NAME gunsight COMMAND gunsight_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/gunsight.bin")
  add_executable(hud_target_test tests/hud_target_test.cpp)
  target_link_libraries(hud_target_test PRIVATE earthsiege2_core)
  add_test(NAME hud_target COMMAND hud_target_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hud-target.bin")
  add_executable(cockpit_test tests/cockpit_test.cpp)
  target_link_libraries(cockpit_test PRIVATE earthsiege2_core)
  add_test(NAME cockpit COMMAND cockpit_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/cockpit-gauges.bin")
  add_executable(drop_pod_test tests/drop_pod_test.cpp)
  target_link_libraries(drop_pod_test PRIVATE earthsiege2_core)
  add_test(NAME drop_pods COMMAND drop_pod_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/drop-pods.bin")
  add_executable(mission_rules_test tests/mission_rules_test.cpp)
  target_link_libraries(mission_rules_test PRIVATE earthsiege2_core)
  add_test(NAME mission_rules COMMAND mission_rules_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-rules.bin" "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(mission_combat_test tests/mission_combat_test.cpp)
  target_link_libraries(mission_combat_test PRIVATE earthsiege2_core)
  add_test(NAME mission_combat COMMAND mission_combat_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(mission_structures_test tests/mission_structures_test.cpp)
  target_link_libraries(mission_structures_test PRIVATE earthsiege2_core)
  add_test(NAME mission_structures COMMAND mission_structures_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(vehicle_routes_test tests/vehicle_routes_test.cpp)
  target_link_libraries(vehicle_routes_test PRIVATE earthsiege2_core)
  add_test(NAME vehicle_routes COMMAND vehicle_routes_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/vehicle-routes.bin" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/vehicle-contacts.bin")
  add_executable(structure_weapons_test tests/structure_weapons_test.cpp)
  target_link_libraries(structure_weapons_test PRIVATE earthsiege2_core)
  add_test(NAME structure_weapons COMMAND structure_weapons_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/structure-weapons.bin")
  add_executable(structure_health_test tests/structure_health_test.cpp)
  target_link_libraries(structure_health_test PRIVATE earthsiege2_core)
  add_test(NAME structure_health COMMAND structure_health_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/structure-health.bin")
  add_executable(flyer_control_test tests/flyer_control_test.cpp)
  target_link_libraries(flyer_control_test PRIVATE earthsiege2_core)
  add_test(NAME flyer_control COMMAND flyer_control_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/flyer-control.bin")
  add_executable(ramming_test tests/ramming_test.cpp)
  target_link_libraries(ramming_test PRIVATE earthsiege2_core)
  add_test(NAME ramming COMMAND ramming_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ramming.bin")
  add_executable(rating_test tests/rating_test.cpp)
  target_link_libraries(rating_test PRIVATE earthsiege2_core)
  add_test(NAME rating COMMAND rating_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/rating.bin")
  add_executable(aim_test tests/aim_test.cpp)
  target_link_libraries(aim_test PRIVATE earthsiege2_core)
  add_test(NAME aim COMMAND aim_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/aim.bin")
  add_executable(torso_test tests/torso_test.cpp)
  target_link_libraries(torso_test PRIVATE earthsiege2_core)
  add_test(NAME torso COMMAND torso_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/torso.bin")
  add_executable(initial_health_test tests/initial_health_test.cpp)
  target_link_libraries(initial_health_test PRIVATE earthsiege2_core)
  add_test(NAME initial_health COMMAND initial_health_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/initial-health.bin")
  add_executable(mission_motion_test tests/mission_motion_test.cpp)
  target_link_libraries(mission_motion_test PRIVATE earthsiege2_core)
  add_test(NAME mission_motion COMMAND mission_motion_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(walking_actor_test tests/walking_actor_test.cpp)
  target_link_libraries(walking_actor_test PRIVATE earthsiege2_core)
  add_test(NAME joined_walking COMMAND walking_actor_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/walking-actor.bin")
  add_executable(object_impact_test tests/object_impact_test.cpp)
  target_link_libraries(object_impact_test PRIVATE earthsiege2_core)
  add_test(NAME object_impact COMMAND object_impact_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/other-impacts.bin")
  add_executable(beam_renderer_test tests/beam_renderer_test.cpp)
  target_link_libraries(beam_renderer_test PRIVATE earthsiege2_core)
  add_test(NAME beam_ribbons COMMAND beam_renderer_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/beam-ribbons.bin")
  add_executable(beams_test tests/beams_test.cpp)
  target_link_libraries(beams_test PRIVATE earthsiege2_core)
  add_test(NAME beams COMMAND beams_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/beams.bin")
  add_executable(herc_impact_test tests/herc_impact_test.cpp)
  target_link_libraries(herc_impact_test PRIVATE earthsiege2_core)
  add_test(NAME herc_impact COMMAND herc_impact_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/impacts.bin")
  add_executable(hit_delivery_test tests/hit_delivery_test.cpp)
  target_link_libraries(hit_delivery_test PRIVATE earthsiege2_core)
  add_test(NAME hit_delivery COMMAND hit_delivery_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hits.bin")
  add_executable(projectile_motion_test tests/projectile_motion_test.cpp)
  target_link_libraries(projectile_motion_test PRIVATE earthsiege2_core)
  add_test(NAME projectile_motion COMMAND projectile_motion_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/projectile-motion.bin")
  add_executable(firing_test tests/firing_test.cpp)
  target_link_libraries(firing_test PRIVATE earthsiege2_core)
  add_test(NAME firing COMMAND firing_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/firing.bin" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/firing-speed.bin")
  add_executable(systems_test tests/systems_test.cpp)
  target_link_libraries(systems_test PRIVATE earthsiege2_core)
  add_test(NAME power_and_locks COMMAND systems_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/systems.bin")
  add_executable(herc_health_test tests/herc_health_test.cpp)
  target_link_libraries(herc_health_test PRIVATE earthsiege2_core)
  add_test(NAME herc_health COMMAND herc_health_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/herc-health.bin")
  add_executable(weapons_test tests/weapons_test.cpp)
  target_link_libraries(weapons_test PRIVATE earthsiege2_core)
  add_test(NAME weapon_decisions COMMAND weapons_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/weapons.bin")
  add_executable(damage_test tests/damage_test.cpp)
  target_link_libraries(damage_test PRIVATE earthsiege2_core)
  add_test(NAME component_damage COMMAND damage_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/damage.bin")
  add_executable(firing_line_test tests/firing_line_test.cpp)
  target_link_libraries(firing_line_test PRIVATE earthsiege2_core)
  add_test(NAME firing_line COMMAND firing_line_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/firing-line.bin")
  add_executable(energy_gauge_test tests/energy_gauge_test.cpp)
  target_link_libraries(energy_gauge_test PRIVATE earthsiege2_core)
  add_test(NAME energy_gauge COMMAND energy_gauge_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/energy-gauge.bin")
  add_executable(structure_collision_state_test tests/structure_collision_state_test.cpp)
  target_link_libraries(structure_collision_state_test PRIVATE earthsiege2_core)
  add_test(NAME structure_collision_state COMMAND structure_collision_state_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/structure-collision-state.bin")
  add_executable(original_mission_test tests/original_mission_test.cpp)
  target_link_libraries(original_mission_test PRIVATE earthsiege2_core)
  add_test(NAME original_mission COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-missions.bin")
  add_test(NAME original_training COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-training.bin")
  add_test(NAME original_outcomes COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-outcomes.bin")
  add_test(NAME original_defence COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-defence.bin")
  add_test(NAME original_campaign_datalink COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-datalink.bin")
  set_tests_properties(original_campaign_datalink PROPERTIES TIMEOUT 300)
  add_test(NAME original_campaign_return COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-return.bin")
  set_tests_properties(original_campaign_return PROPERTIES TIMEOUT 300)
  add_test(NAME original_campaign_lander COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-lander.bin")
  add_test(NAME original_campaign_upload COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-upload.bin")
  set_tests_properties(original_campaign_upload PROPERTIES TIMEOUT 600)
  add_test(NAME original_escort_options COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-escort-options.bin")
  set_tests_properties(original_escort_options PROPERTIES TIMEOUT 600)
  add_test(NAME original_alpha_defence COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-alpha-defence.bin")
  set_tests_properties(original_alpha_defence PROPERTIES TIMEOUT 600)
  add_test(NAME original_alpha_prefix COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-alpha-prefix.bin")
  set_tests_properties(original_alpha_prefix PROPERTIES TIMEOUT 600)
  add_test(NAME original_alpha_refit COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-alpha-refit.bin")
  set_tests_properties(original_alpha_refit PROPERTIES TIMEOUT 600)
  add_test(NAME original_omicron COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-omicron.bin")
  set_tests_properties(original_omicron PROPERTIES TIMEOUT 600)
  add_test(NAME original_omicron_return COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-omicron-return.bin")
  set_tests_properties(original_omicron_return PROPERTIES TIMEOUT 600)
  add_test(NAME original_alpha_victory_prefix COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-alpha-victory.bin")
  set_tests_properties(original_alpha_victory_prefix PROPERTIES TIMEOUT 600)
  add_test(NAME original_chapter_transfer COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-chapter-transfer.bin")
  set_tests_properties(original_chapter_transfer PROPERTIES TIMEOUT 600)
  add_test(NAME original_escort_success COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-escort-success.bin")
  set_tests_properties(original_campaign_lander PROPERTIES TIMEOUT 300)
  set_tests_properties(original_escort_success PROPERTIES TIMEOUT 600)
  add_test(NAME original_campaign_link COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-link.bin")
  set_tests_properties(original_campaign_link PROPERTIES TIMEOUT 300)
  add_test(NAME original_mixed_clock COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-mixed-clock.bin")
  set_tests_properties(original_mixed_clock PROPERTIES TIMEOUT 300)
  add_test(NAME original_finale_win COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-finale-win.bin")
  set_tests_properties(original_finale_win PROPERTIES TIMEOUT 300)
  add_test(NAME original_campaign_finale COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-finale.bin")
  set_tests_properties(original_campaign_finale PROPERTIES TIMEOUT 300)
  add_test(NAME original_campaign_rescue COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-rescue.bin")
  set_tests_properties(original_campaign_rescue PROPERTIES TIMEOUT 300)
  add_test(NAME original_hard_night_escort COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-hard-night-escort.bin")
  set_tests_properties(original_hard_night_escort PROPERTIES TIMEOUT 300)
  add_test(NAME original_campaign_recovery COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-recovery.bin")
  set_tests_properties(original_campaign_recovery PROPERTIES TIMEOUT 300)
  add_test(NAME original_campaign_continuation COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-campaign-continuation.bin")
  add_test(NAME original_patrol COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-patrol.bin")
  add_test(NAME original_deployment COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-deployment.bin")
  add_test(NAME original_late_campaign COMMAND original_mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/original-late-campaign.bin")
  add_executable(mission_trace tests/mission_trace.cpp)
  target_link_libraries(mission_trace PRIVATE earthsiege2_core)
  add_executable(mission_data_link_test tests/mission_data_link_test.cpp)
  target_link_libraries(mission_data_link_test PRIVATE earthsiege2_core)
  add_test(NAME mission_data_link COMMAND mission_data_link_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game")
  add_executable(mission_runtime_test tests/mission_runtime_test.cpp)
  target_link_libraries(mission_runtime_test PRIVATE earthsiege2_core)
  add_test(NAME mission_runtime COMMAND mission_runtime_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(training_options_test tests/training_options_test.cpp)
  target_link_libraries(training_options_test PRIVATE earthsiege2_core)
  add_test(NAME training_options COMMAND training_options_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(mission_ai_test tests/mission_ai_test.cpp)
  target_link_libraries(mission_ai_test PRIVATE earthsiege2_core)
  add_test(NAME mission_ai COMMAND mission_ai_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/mission-motion.bin")
  add_executable(herc_policy_test tests/herc_policy_test.cpp)
  target_link_libraries(herc_policy_test PRIVATE earthsiege2_core)
  add_test(NAME herc_policy COMMAND herc_policy_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/herc-policy.bin")
  add_executable(behaviour_test tests/behaviour_test.cpp)
  target_link_libraries(behaviour_test PRIVATE earthsiege2_core)
  add_test(NAME ai_dispatch COMMAND behaviour_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/behaviour.bin")
  add_executable(sensors_test tests/sensors_test.cpp)
  target_link_libraries(sensors_test PRIVATE earthsiege2_core)
  add_test(NAME detection COMMAND sensors_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/sensors.bin")
  add_executable(tactics_test tests/tactics_test.cpp)
  target_link_libraries(tactics_test PRIVATE earthsiege2_core)
  add_test(NAME tactical_decisions COMMAND tactics_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/tactics.bin")
  add_executable(targeting_test tests/targeting_test.cpp)
  target_link_libraries(targeting_test PRIVATE earthsiege2_core)
  add_test(NAME targeting COMMAND targeting_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/targeting.bin")
  add_executable(navigation_test tests/navigation_test.cpp)
  target_link_libraries(navigation_test PRIVATE earthsiege2_core)
  add_test(NAME navigation COMMAND navigation_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/navigation.bin")
  add_executable(avoidance_test tests/avoidance_test.cpp)
  target_link_libraries(avoidance_test PRIVATE earthsiege2_core)
  add_test(NAME obstacle_avoidance COMMAND avoidance_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/avoidance.bin")
  add_executable(gait_conditions_test tests/gait_conditions_test.cpp)
  target_link_libraries(gait_conditions_test PRIVATE earthsiege2_core)
  add_test(NAME gait_conditions COMMAND gait_conditions_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/gait-conditions.bin")
  add_executable(aircraft_motion_test tests/aircraft_motion_test.cpp)
  target_link_libraries(aircraft_motion_test PRIVATE earthsiege2_core)
  add_test(NAME aircraft_motion COMMAND aircraft_motion_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/aircraft-motion.bin")
  add_executable(flight_test tests/flight_test.cpp)
  target_link_libraries(flight_test PRIVATE earthsiege2_core)
  add_test(NAME flight_dynamics COMMAND flight_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/flight.bin")
  add_executable(collision_test tests/collision_test.cpp)
  target_link_libraries(collision_test PRIVATE earthsiege2_core)
  add_test(NAME collision_geometry COMMAND collision_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/collision.bin")
  add_executable(terrain_ray_test tests/terrain_ray_test.cpp)
  target_link_libraries(terrain_ray_test PRIVATE earthsiege2_core)
  add_test(NAME terrain_rays COMMAND terrain_ray_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/terrain-rays.bin")
  add_executable(contacts_test tests/contacts_test.cpp)
  target_link_libraries(contacts_test PRIVATE earthsiege2_core)
  add_test(NAME walking_contacts COMMAND contacts_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/contacts.bin")
  add_executable(feet_test tests/feet_test.cpp)
  target_link_libraries(feet_test PRIVATE earthsiege2_core)
  add_test(NAME footsteps COMMAND feet_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/feet.bin")
  add_executable(walking_test tests/walking_test.cpp)
  target_link_libraries(walking_test PRIVATE earthsiege2_core)
  add_test(NAME walking_recovery COMMAND walking_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/walking.bin")
  add_executable(gait_test tests/gait_test.cpp)
  target_link_libraries(gait_test PRIVATE earthsiege2_core)
  add_test(NAME walking_gaits COMMAND gait_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/gaits.bin")
  add_test(NAME pivot_stops COMMAND gait_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/pivot-stops.bin")
  add_executable(throttle_test tests/throttle_test.cpp)
  target_link_libraries(throttle_test PRIVATE earthsiege2_core)
  add_test(NAME chassis_controls COMMAND throttle_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/throttles.bin")
  add_executable(input_test tests/input_test.cpp)
  target_link_libraries(input_test PRIVATE earthsiege2_core)
  add_test(NAME replay_inputs COMMAND input_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game/TAPES" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/inputs.bin")
  add_executable(tick_test tests/tick_test.cpp)
  target_link_libraries(tick_test PRIVATE earthsiege2_core)
  add_test(NAME mission_tick_order COMMAND tick_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ticks.bin")
  add_executable(movie_test tests/movie_test.cpp)
  target_link_libraries(movie_test PRIVATE earthsiege2_core earthsiege2_media)
  add_test(NAME movie_decoding COMMAND movie_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game/AVI" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/movies.txt")
  add_executable(hangar_test tests/hangar_test.cpp)
  target_link_libraries(hangar_test PRIVATE earthsiege2_core)
  add_test(NAME hangar_accounting COMMAND hangar_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/hangar.bin")
  add_test(NAME played_campaign_loadouts COMMAND hangar_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-loadouts.bin")
  add_executable(mission_return_test tests/mission_return_test.cpp)
  target_link_libraries(mission_return_test PRIVATE earthsiege2_core)
  add_test(NAME mission_return COMMAND mission_return_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_BINARY_DIR}/mission-return")
  add_executable(shell_flow_test tests/shell_flow_test.cpp)
  target_link_libraries(shell_flow_test PRIVATE earthsiege2_core)
  add_test(NAME shell_flow COMMAND shell_flow_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_BINARY_DIR}/shell-flow")
  add_executable(shell_paint_test tests/shell_paint_test.cpp)
  target_link_libraries(shell_paint_test PRIVATE earthsiege2_core)
  add_test(NAME shell_paints COMMAND shell_paint_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/shell-paint.bin")
  add_executable(campaign_journey_test tests/campaign_journey_test.cpp)
  target_link_libraries(campaign_journey_test PRIVATE earthsiege2_core)
  add_test(NAME campaign_journeys COMMAND campaign_journey_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-journeys.bin")
  add_executable(played_debrief_test tests/played_debrief_test.cpp)
  target_link_libraries(played_debrief_test PRIVATE earthsiege2_core)
  add_test(NAME played_debriefs COMMAND played_debrief_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/played-debriefs.bin")
  add_executable(debrief_test tests/debrief_test.cpp)
  target_link_libraries(debrief_test PRIVATE earthsiege2_core)
  add_test(NAME debrief_accounting COMMAND debrief_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/debrief-accounting.bin")
  add_executable(campaign_rules_test tests/campaign_rules_test.cpp)
  target_link_libraries(campaign_rules_test PRIVATE earthsiege2_core)
  add_test(NAME campaign_rules COMMAND campaign_rules_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign-rules.bin")
  add_executable(campaign_test tests/campaign_test.cpp)
  target_link_libraries(campaign_test PRIVATE earthsiege2_core)
  add_test(NAME campaign COMMAND campaign_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/campaign.bin")
  add_executable(scene_frame_test tests/scene_frame_test.cpp)
  target_link_libraries(scene_frame_test PRIVATE earthsiege2_core)
  add_test(NAME assembled_frames COMMAND scene_frame_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/scene-frames.bin")
  add_executable(distance_shading_test tests/distance_shading_test.cpp)
  target_link_libraries(distance_shading_test PRIVATE earthsiege2_core)
  add_test(NAME distance_shading COMMAND distance_shading_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/distance-bands.bin")
  add_executable(scene_order_test tests/scene_order_test.cpp)
  target_link_libraries(scene_order_test PRIVATE earthsiege2_core)
  add_test(NAME scene_order COMMAND scene_order_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/scene-order.bin")
  add_executable(scene_test tests/scene_test.cpp)
  target_link_libraries(scene_test PRIVATE earthsiege2_core)
  add_test(NAME mission_scenes COMMAND scene_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/scenes.bin")
  add_executable(ground_test tests/ground_test.cpp)
  target_link_libraries(ground_test PRIVATE earthsiege2_core)
  add_test(NAME ground_frames COMMAND ground_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/ground.bin")
  add_executable(region_test tests/region_test.cpp)
  target_link_libraries(region_test PRIVATE earthsiege2_core)
  add_test(NAME terrain_regions COMMAND region_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/regions.bin")
  add_executable(environment_test tests/environment_test.cpp)
  target_link_libraries(environment_test PRIVATE earthsiege2_core)
  add_test(NAME environment COMMAND environment_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/environment.bin")
  add_executable(terrain_test tests/terrain_test.cpp)
  target_link_libraries(terrain_test PRIVATE earthsiege2_core)
  add_test(NAME terrain_generation COMMAND terrain_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/terrain.bin")
  add_executable(actor_test tests/actor_test.cpp)
  target_link_libraries(actor_test PRIVATE earthsiege2_core)
  add_test(NAME equipped_actor_frames COMMAND actor_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/actors.bin")
  add_executable(model_test tests/model_test.cpp)
  target_link_libraries(model_test PRIVATE earthsiege2_core)
  add_test(NAME model_frames COMMAND model_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/models.bin")
  add_executable(model_bounds_test tests/model_bounds_test.cpp)
  target_link_libraries(model_bounds_test PRIVATE earthsiege2_core)
  add_test(NAME model_bounds COMMAND model_bounds_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/model-bounds.bin")
  add_executable(scene_texture_test tests/scene_texture_test.cpp)
  target_link_libraries(scene_texture_test PRIVATE earthsiege2_core)
  add_test(NAME scene_textures COMMAND scene_texture_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/scene-textures.bin")
  add_executable(atlas_test tests/atlas_test.cpp)
  target_link_libraries(atlas_test PRIVATE earthsiege2_core)
  add_test(NAME texture_atlas COMMAND atlas_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/atlas.bin")
  add_executable(animation_test tests/animation_test.cpp)
  target_link_libraries(animation_test PRIVATE earthsiege2_core)
  add_test(NAME animation COMMAND animation_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/animation.bin")
  add_executable(raster_test tests/raster_test.cpp)
  target_link_libraries(raster_test PRIVATE earthsiege2_core)
  add_test(NAME indexed_raster COMMAND raster_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/raster.bin")
  add_executable(mission_test tests/mission_test.cpp)
  target_link_libraries(mission_test PRIVATE earthsiege2_core)
  add_test(NAME mission_compiler COMMAND mission_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/missions.bin" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/debriefs.bin")
  add_executable(math_test tests/math_test.cpp)
  target_link_libraries(math_test PRIVATE earthsiege2_core)
  add_test(NAME integer_math COMMAND math_test "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/math.bin")
  add_executable(resource_test tests/resource_test.cpp)
  target_link_libraries(resource_test PRIVATE earthsiege2_core)
  add_test(NAME resources COMMAND resource_test "${CMAKE_CURRENT_SOURCE_DIR}/assets/game" "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/resources.tsv")
  add_test(NAME window_smoke COMMAND earthsiege2 --frames 2 --save-dir "${CMAKE_CURRENT_BINARY_DIR}/window-smoke-saves" --screenshot "${CMAKE_CURRENT_BINARY_DIR}/window.ppm")
  set_tests_properties(window_smoke PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1")
  add_executable(platform_test tests/platform_test.cpp src/platform/window.cpp src/platform/paths.cpp src/platform/joystick.cpp)
  target_link_libraries(platform_test PRIVATE earthsiege2_core glfw OpenGL::GL)
  if(WIN32)
    target_link_libraries(platform_test PRIVATE shell32)
  endif()
  add_test(NAME platform_state COMMAND platform_test)
  set_tests_properties(platform_state PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=1")
  option(EARTHSIEGE2_TEST_WINDOW "Test GLFW/OpenGL presentation and input on a real display" OFF)
  if(EARTHSIEGE2_TEST_WINDOW)
    add_executable(platform_window_test tests/platform_window_test.cpp src/platform/window.cpp)
    target_link_libraries(platform_window_test PRIVATE earthsiege2_core glfw OpenGL::GL)
    add_test(NAME platform_window COMMAND platform_window_test)
    set_tests_properties(platform_window PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=0;EARTHSIEGE2_IGNORE_JOYSTICKS=1" TIMEOUT 30)
  endif()
  add_executable(wave_test tests/wave_test.cpp src/platform/audio_output.cpp)
  target_link_libraries(wave_test PRIVATE earthsiege2_core pcm_device)
  add_test(NAME wave_decode COMMAND wave_test)
  option(EARTHSIEGE2_TEST_AUDIO_DEVICE "Test miniaudio callbacks using an available audio device" OFF)
  if(EARTHSIEGE2_TEST_AUDIO_DEVICE)
    add_executable(audio_device_test tests/audio_device_test.cpp src/platform/audio_output.cpp)
    target_link_libraries(audio_device_test PRIVATE earthsiege2_core pcm_device)
    add_test(NAME audio_device COMMAND audio_device_test)
    set_tests_properties(audio_device PROPERTIES ENVIRONMENT "EARTHSIEGE2_HEADLESS=0" TIMEOUT 10)
  endif()
endif()
